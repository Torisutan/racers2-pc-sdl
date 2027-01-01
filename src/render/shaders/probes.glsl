// Light probes: points of the world that know how much light comes from where. They stand in grids around the camera, each three times as wide as the one before. A place takes the
// light of the eight around it that it can see (Majercik, Guertin, Nowrouzezahrai, McGuire: "Dynamic Diffuse Global Illumination with Ray-Traced Irradiance Fields", 2019).
const int PROBE_GRIDS = 4;                  // LightProbes.h knows these
const ivec3 PROBES = ivec3(24, 12, 24);     // in each grid
const int PROBE_WAYS = 8;                   // the distances are kept for so many times so many directions
#include "paint.glsl"
const uint PROBE_INSIDE = 0x80000000u;      // it stands inside of something

struct sProbe {
    uint light[6];                          // two numbers in each: the average, then times x, y, z of where it comes from
    uint cell;                              // GetCellKey
    uint state;                             // how often it has looked around, 0 = never, + 256 * how much of what it sees is not the sky (65535 = all), or PROBE_INSIDE
    uint away[PROBE_WAYS * PROBE_WAYS];     // how far it is that way: the average, and of the squares
};
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer ProbeData { sProbe all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Probes {        // sProbeValues, LightProbes.cpp
    uvec2 data, rays;                       // `rays`: of ProbeRays in probes.comp, what those of this picture have found
    uvec2 lamps, list;                      // `list`: of ProbeList in probes.comp
    uint  numLamps;
    uint  number;                           // of the picture
    vec3  skyFrom;                          // the middle of the painted sky: the camera
    vec3  horizon;                          // the light of the sky then
    int   forget;                           // it is another world: all of them begin anew
    ivec3 corners[PROBE_GRIDS];             // of each grid, counted in its own steps
    float steps[PROBE_GRIDS];
    uint  slower;                           // so many times fewer probes look around in each picture
};

int FindProbe(int grid, ivec3 cell)         // where it is in `data`. The grid moves with the camera, but a probe stays in its place
{
    const ivec3 at = cell - PROBES * ivec3(floor(vec3(cell) / vec3(PROBES)));
    return (((grid * PROBES.z + at.z) * PROBES.y + at.y) * PROBES.x + at.x);
}

uint GetCellKey(ivec3 cell) { return uint(cell.x & 1023) | uint(cell.y & 1023) << 10 | uint(cell.z & 1023) << 20; }

// Directions on a square: the eight sides of an octahedron, unfolded
vec2 Fold(vec3 way)
{
    const vec2 at = way.xz / (abs(way.x) + abs(way.y) + abs(way.z));
    return way.y >= 0.0 ? at : (1.0 - abs(at.yx)) * mix(vec2(-1.0), vec2(1.0), greaterThanEqual(at, vec2(0.0)));
}
vec3 Unfold(vec2 at)
{
    vec3 way = vec3(at.x, 1.0 - abs(at.x) - abs(at.y), at.y);
    if (way.y < 0.0)
        way.xz = (1.0 - abs(way.zx)) * mix(vec2(-1.0), vec2(1.0), greaterThanEqual(way.xz, vec2(0.0)));
    return normalize(way);
}

struct sProbeLight { vec3 all, x, y, z; float closed; };       // `closed`: how much of what is around is not the sky
struct sPackedLight { uint light[6], closed; };     // as in sProbe
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer ProbeLights { sPackedLight all[]; };       // for each pixel of a picture of half the size, see around.comp

sProbeLight UnpackLight(uint light[6], float closed)
{
    const vec2 a = unpackHalf2x16(light[0]), b = unpackHalf2x16(light[1]), c = unpackHalf2x16(light[2]), d = unpackHalf2x16(light[3]), e = unpackHalf2x16(light[4]), f = unpackHalf2x16(light[5]);
    return sProbeLight(vec3(a, b.x), vec3(b.y, c), vec3(d, e.x), vec3(e.y, f), closed);
}

sProbeLight Unpack(sPackedLight packed_) { return UnpackLight(packed_.light, uintBitsToFloat(packed_.closed)); }

uint[6] PackLight(sProbeLight light)
{
    return uint[](packHalf2x16(light.all.xy), packHalf2x16(vec2(light.all.z, light.x.x)), packHalf2x16(light.x.yz), packHalf2x16(light.y.xy), packHalf2x16(vec2(light.y.z, light.z.x)),
                  packHalf2x16(light.z.yz));
}

// Light that falls on a matt surface which faces `normal`, 1 = white is white. Hazel: "Reconstructing Diffuse Lighting from Spherical Harmonic Data", 2017: never below 0, unlike the plain sum
vec3 GetFrom(sProbeLight light, vec3 normal)
{
    vec3 result;
    for (int i = 0; i < 3; i++) {
        const float all = light.all[i];
        const vec3 way = vec3(light.x[i], light.y[i], light.z[i]);
        const float size = length(way);
        if (all <= 1.0e-6 || size <= 1.0e-6) {
            result[i] = max(all, 0.0);
            continue;
        }
        const float part = min(size / all, 0.999), q = 0.5 + 0.5 * dot(way / size, normal), p = 1.0 + 2.0 * part, a = (1.0 - part) / (1.0 + part);
        result[i] = all * (a + (1.0 - a) * (p + 1.0) * pow(max(q, 0.0), p));
    }
    return result;
}

// Of one grid. `sure`: 0 = none of its probes can see the place
sProbeLight GetGridLight(Probes probes, int grid, vec3 place, vec3 normal, vec3 toEye, out float sure)
{
    const float size = probes.steps[grid];
    const vec3 from = place + (normal * 0.25 + toEye * 0.1) * size;     // away from the surface, or it would hide itself
    const vec3 at = from / size, corner = floor(at), part = at - corner;
    ProbeData data = ProbeData(probes.data);
    sProbeLight light = sProbeLight(vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), 0.0);
    float all = 0.0;
    for (int i = 0; i < 8; i++) {
        const ivec3 side = ivec3(i, i >> 1, i >> 2) & 1, cell = ivec3(corner) + side;
        const int probe = FindProbe(grid, cell);
        const uint state = data.all[probe].state;
        if (state == 0 || (state & PROBE_INSIDE) != 0 || data.all[probe].cell != GetCellKey(cell))
            continue;
        const vec3 stands = vec3(cell) * size, toProbe = stands - place, toPlace = from - stands;
        const vec3 near = mix(1.0 - part, part, vec3(side));
        const float faces = dot(toProbe, normal) / max(length(toProbe), 1.0e-6) * 0.5 + 0.5;
        float weight = faces * faces + 0.05;
        // Chebyshev: how likely is it that nothing stands between, from the average distance that way and how much it varies
        const float away = length(toPlace);
        const vec2 spot = (Fold(toPlace / max(away, 1.0e-6)) * 0.5 + 0.5) * float(PROBE_WAYS) - 0.5, first = floor(spot), between = spot - first;
        vec2 seen = vec2(0.0);
        for (int j = 0; j < 4; j++) {
            const ivec2 more = ivec2(j, j >> 1) & 1;
            ivec2 one = ivec2(first) + more;
            if (one.x < 0 || one.x >= PROBE_WAYS)       // over the edge, where the unfolded sides meet again
                one = ivec2(clamp(one.x, 0, PROBE_WAYS - 1), PROBE_WAYS - 1 - one.y);
            if (one.y < 0 || one.y >= PROBE_WAYS)
                one = ivec2(PROBE_WAYS - 1 - one.x, clamp(one.y, 0, PROBE_WAYS - 1));
            one = clamp(one, ivec2(0), ivec2(PROBE_WAYS - 1));
            const vec2 share = mix(1.0 - between, between, vec2(more));
            seen += unpackHalf2x16(data.all[probe].away[one.y * PROBE_WAYS + one.x]) * (share.x * share.y);
        }
        const float reached = away / size;              // the distances are counted in steps
        if (reached > seen.x) {
            const float varies = abs(seen.y - seen.x * seen.x) + 0.001, over = reached - seen.x, chance = varies / (varies + over * over);
            weight *= max(chance * chance * chance, 0.0);
        }
        weight = max(weight, 1.0e-6);
        if (weight < 0.2)
            weight *= weight * weight * 25.0;           // a little light through a wall is seen in the dark
        weight *= near.x * near.y * near.z;
        const sProbeLight its = UnpackLight(data.all[probe].light, float(state >> 8 & 0xffff) / 65535.0);
        light.all += its.all * weight;
        light.x += its.x * weight;
        light.y += its.y * weight;
        light.z += its.z * weight;
        light.closed += its.closed * weight;
        all += weight;
    }
    sure = smoothstep(0.0, 0.01, all);
    const float share = 1.0 / max(all, 1.0e-12);
    return sProbeLight(light.all * share, light.x * share, light.y * share, light.z * share, light.closed * share);
}

// The finest grid that has the place, and between two of them something of both
sProbeLight ReadProbes(uvec2 from, vec3 place, vec3 normal, vec3 toEye)
{
    Probes probes = Probes(from);
    sProbeLight light = sProbeLight(vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), 0.0);
    float left = 1.0;
    for (int grid = 0; grid < PROBE_GRIDS && left > 0.01; grid++) {
        const vec3 at = place / probes.steps[grid] - vec3(probes.corners[grid]), inside = min(at, vec3(PROBES - 1) - at);
        float part = clamp(min(inside.x, min(inside.y, inside.z)) * 0.5 - 0.5, 0.0, 1.0);
        if (part <= 0.0)
            continue;
        float sure;
        const sProbeLight here = GetGridLight(probes, grid, place, normal, toEye, sure);
        part *= sure * left;
        if (part <= 0.0)
            continue;
        light.all += here.all * part;
        light.x += here.x * part;
        light.y += here.y * part;
        light.z += here.z * part;
        light.closed += here.closed * part;
        left -= part;
    }
    if (left > 0.99)
        return sProbeLight(probes.horizon, vec3(0.0), vec3(0.0), vec3(0.0), 0.0);
    const float share = 1.0 / (1.0 - left);
    return sProbeLight(light.all * share, light.x * share, light.y * share, light.z * share, light.closed * share);
}

// What a matt surface gets, and throws back with its colour. `painted`: the light that somebody painted on it
vec3 GetProbeLight(uvec2 from, vec3 place, vec3 normal, vec3 toEye, vec3 painted)
{
    const sProbeLight light = ReadProbes(from, place, normal, toEye);
    return GetFrom(light, normal) + painted * light.closed;
}
