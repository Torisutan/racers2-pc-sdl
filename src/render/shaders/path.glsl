// What a path of light meets, and the light of the sun and the lamps there. For paths.comp and probes.comp, after hit.glsl, layers.glsl, solid.glsl and mirror.glsl.
// IS_WHITE: a test, see paths.comp.
#include "paint.glsl"
struct sLamp {                  // cReference::sLamp. A ball that shines, or the sun
    vec3  place;                // of the sun: the direction to it
    float radius;               // of the sun: as if it were 1 away
    vec3  light;                // so bright is white that faces it, 1 away; the sun: anywhere
    float range;                // it does not reach further. 0 = it is the sun
    vec3  direction;            // of a spotlight
    vec3  cone;                 // cosine of the angle where it begins to fade, and where it ends, and how. y -2 = it shines to all sides
};
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Lamps { sLamp all[]; };

// Everything by chance comes from the pixel and the number of the path, so the same picture is the same again.
// Jarzynski, Olano: "Hash Functions for GPU Rendering", 2020 (pcg4d)
uvec4 chance;
#ifdef EVEN
#include "even.glsl"
int even = -1;          // the next number comes from GetEven and is for this use. -1 = it has nothing to do with those of the neighbours
#endif
vec2 GetChance()
{
#ifdef EVEN
    if (even >= 0)
        return GetEven(chance.xy, chance.z, even++);
#endif
    chance.w++;
    uvec4 v = chance * 1664525u + 1013904223u;
    v += v.yzxy * v.wxyz;
    v ^= v >> 16;
    v += v.yzxy * v.wxyz;
    return vec2(v.xy >> 8) / 16777216.0;        // never 1
}

float Most(vec3 light) { return max(light.r, max(light.g, light.b)); }

// What a ray meets: a matt thing, under a clear layer that mirrors, or metal, which has nothing matt.
struct sPlace {
    vec3 light;                 // its own
    vec3 colour;                // how much of the light that gets here it throws back
    vec3 through;               // how much of the light from behind comes through
    vec3 painted;               // light that somebody painted, thrown back: see PAINTED
    sMirror mirror;             // what it mirrors comes on top of `colour`; `all` 0 = nothing
    vec3 at, normal, facing;    // `facing`: of the triangle. Both to where the ray comes from
    bool isBack;                // it is seen from its other side: from below the ground, or from inside a thing
};
vec4 Read(uint picture, uint number, sTexel texel)
{
    return textureGrad(sampler2D(pictures[nonuniformEXT(picture)], samplers[nonuniformEXT(number)]), texel.place, texel.right, texel.down);
}
const float WHITE_LIGHT = 0.5;
sPlace GetPlace(sHit hit, vec3 from, vec3 way, vec3 wayRight, vec3 wayDown)
{
    const bool isWhite = IS_WHITE;
    const sThing thing = Things(things).all[hit.thing];
    const sObject object = Objects(objects).all[GetObject(thing, hit.triangle)];
    const sMaterial surface = Materials(materials).all[object.material];
    Points points = Points(object.points);
    const uvec3 corners = GetCorners(thing, object.size, hit.triangle);
    const sTriangle triangle = GetTriangle(points, object.position, object.world, corners);
    const vec3 parts = vec3(1.0 - hit.at.x - hit.at.y, hit.at);
    const sTexel texel = GetTexel(points, object.place, corners, triangle, hit.at, from, wayRight, wayDown);
    sPlace place;
    place.at = triangle.start + triangle.second * hit.at.x + triangle.third * hit.at.y;
    place.facing = cross(triangle.second, triangle.third);
    place.facing *= (dot(place.facing, way) > 0.0 ? -1.0 : 1.0) / max(length(place.facing), 1.0e-20);
    place.normal = place.facing;
    place.isBack = surface.numLayers != 0 && place.facing.y < 0.0;
    place.mirror = sMirror(vec3(0.0), 1.0, vec3(1.0), vec3(0.0));
    place.painted = vec3(0.0);
    if (object.normal != NOTHING) {
        const vec3 normal = mat3(GetVector(points, corners.x + object.normal), GetVector(points, corners.y + object.normal), GetVector(points, corners.z + object.normal)) * parts;
        const mat3 turn = mat3(object.world), across = mat3(cross(turn[1], turn[2]), cross(turn[2], turn[0]), cross(turn[0], turn[1]));     // as in object.vert
        const vec3 turned = across * normal * sign(dot(turn[0], across[0]));
        const float size = length(turned);
        if (size > 1.0e-6) {
            place.normal = turned * ((dot(turned, place.facing) < 0.0 ? -1.0 : 1.0) / size);
            place.isBack = dot(turned, place.facing) < 0.0;
        }
    }
    vec4 painted = vec4(1.0);
    if (object.colour != NOTHING)
        painted = mat3x4(GetColour(points, corners.x + object.colour), GetColour(points, corners.y + object.colour), GetColour(points, corners.z + object.colour)) * parts;
    if (surface.numLayers != 0) {
        vec3 picture = vec3(0.0);
        for (uint i = 0; i < surface.numLayers; i++)
            picture += Read(surface.layers[i], 4, texel).rgb * painted.bgra[i];
        place.light = place.through = vec3(0.0);
        place.colour = isWhite ? vec3(1.0) : clamp(picture * ToLinear(clamp(surface.diffuse.rgb, 0.0, 1.0)), 0.0, 1.0);
        return place;
    }
    const vec4 picture = Read(surface.picture, surface.pictureSampler, texel);
    const float alpha = GetAlpha(surface, object.numLights, picture.a, painted.a);
    if (surface.blend != 0 && alpha < surface.leastAlpha) {
        place.light = place.colour = vec3(0.0);
        place.through = vec3(1.0);
        return place;
    }
    // Light that somebody painted into the vertices is not the colour of the thing. Here the light is found, not painted.
    const bool hasLight = surface.sun == 1 || surface.sun == 2;
    const vec3 own = object.numLights < 0 ? painted.rgb : hasLight ? surface.diffuse.rgb : mix(surface.diffuse, painted, surface.ambient.w).rgb;
    const vec3 colour = isWhite ? vec3(1.0) : picture.rgb * ToLinear(clamp(own, 0.0, 1.0));
    const sMix parted = GetMix(surface, colour, alpha);
    const vec3 there = surface.blend == 0 ? vec3(1.0) : GetPart(surface.blend, colour, alpha);
    if (object.numLights < 0 || (surface.blend != 0 && ((surface.blend >> 3) & 7) == 1)) {      // it has its final colour, or is nothing but light itself
        place.light = parted.light;
        place.colour = vec3(0.0);
    } else {
        place.light = picture.rgb * (ToLinear(clamp(surface.glow.rgb, 0.0, 1.0)) + max(surface.shines, 0.0)) * there;
        place.colour = clamp(parted.light, 0.0, 1.0);
        if (hasLight && surface.blend == 0 && !isWhite)
            place.painted = place.colour * ToLinear(clamp(surface.glow.a * painted.rgb, 0.0, 1.0)) * PAINTED;
    }
    place.through = parted.through;
    if (isWhite) {
        place.light = vec3(0.0);
        place.colour = vec3(surface.blend == 0 ? 1.0 : clamp(alpha, 0.0, 1.0));
        place.through = 1.0 - place.colour;
    }
    if (surface.polish > 0.0 && object.numLights >= 0) {
        const float up = dot(place.normal, -way);
        if (up < 0.002)                 // turned away from who sees it, which only a normal between those of the corners can be
            place.normal = normalize(place.normal - way * (0.002 - up));
        // Where a picture leaves a hole there is nothing that mirrors, but glass does, however clear it is.
        const float cover = surface.blend == 0 ? 1.0 : clamp(4.0 * picture.a, 0.0, 1.0);
        place.mirror = GetMirror(mix(vec3(surface.straight), clamp(colour, 0.0, 1.0), surface.metal), 1.0 - surface.polish, max(dot(place.normal, -way), 0.002));
        place.mirror.more *= cover;
        place.mirror.all *= cover;
        place.colour *= (1.0 - surface.metal) * (1.0 - place.mirror.all);
        place.painted *= (1.0 - surface.metal) * (1.0 - place.mirror.all);
        place.through *= 1.0 - place.mirror.all;
    }
    return place;
}

// A ray that is not of the camera sees a little wider the further it gets, as nobody sees the grain of a texture in the light it throws.
const float WIDE = 0.05;
void Widen(vec3 way, float wide, out vec3 wayRight, out vec3 wayDown)
{
    const vec3 side = normalize(abs(way.x) > 0.5 ? vec3(way.y, -way.x, 0.0) : vec3(0.0, way.z, -way.y));
    wayRight = way + side * wide;
    wayDown = way + cross(way, side) * wide;
}

// How much of a light gets here. In what order it goes through clear things does not matter.
vec3 GetOpen(vec3 from, vec3 toSun, float away)
{
    vec3 wayRight, wayDown;
    Widen(toSun, WIDE, wayRight, wayDown);
    float distance;
    if (FindSolid(FIRST_MET, from, 0.0, toSun, wayRight, wayDown, away, distance).thing != NOTHING)
        return vec3(0.0);
    vec3 through = vec3(1.0);
    StartRay(ASK_ALL, 4, from, 0.0, toSun, away);
    while (NextMet()) {
        const sHit hit = sHit(GetMetThing(false), GetMetTriangle(false), GetMetPlace(false));
        through *= GetPlace(hit, from, toSun, wayRight, wayDown).through;
    }
    return through;
}

// How bright a lamp makes what faces it, and the way to its middle. The lamps of 2001 faded with the distance, real ones with its square.
const float LAMP_NEAR = 2.0;            // so near it stands in its own housing, which does not count
vec3 GetLamp(sLamp lamp, vec3 from, out vec3 way, out float away)
{
    way = lamp.place;
    away = 1.0e9;
    if (lamp.range == 0.0)
        return lamp.light;
    way -= from;
    away = max(length(way), 1.0e-4);
    way /= away;
    if (away >= lamp.range)
        return vec3(0.0);
    const float far = away / lamp.range, fade = 1.0 - far * far * far * far;
    float strength = fade * fade / max(away * away, lamp.radius * lamp.radius);
    const float middle = -dot(way, lamp.direction);
    if (middle <= lamp.cone.y)
        return vec3(0.0);
    if (middle < lamp.cone.x)
        strength *= pow((middle - lamp.cone.y) / (lamp.cone.x - lamp.cone.y), lamp.cone.z);
    return lamp.light * strength;
}

// What comes straight from the sun and the lamps: one of them by chance, the brighter it is here the more often, and a place on it by chance.
vec3 GetDirect(sPlace place, vec3 from, vec3 toEye, uvec2 lamps, uint numLamps)
{
    vec3 way, light = vec3(0.0), toLamp = vec3(0.0);
    float away, distance = 0.0, all = 0.0, share = 0.0, wide = 0.0, chosen = GetChance().x;
    for (uint i = 0; i < numLamps; i++) {
        const sLamp lamp = Lamps(lamps).all[i];
        const vec3 here = GetLamp(lamp, from, way, away);
        const float size = lamp.radius / (lamp.range == 0.0 ? 1.0 : max(away, lamp.radius));
        if (dot(way, place.facing) <= -size)            // behind it, all of it
            continue;
        const float weight = Most(here) * max(dot(way, place.normal), 0.1);
        if (weight <= 0.0)
            continue;
        all += weight;
        const float part = weight / all;
        if (chosen < part) {
            chosen /= part;
            light = here;
            toLamp = way;
            distance = away;
            wide = size;
            share = weight;
        } else
            chosen = (chosen - part) / (1.0 - part);
    }
    if (share <= 0.0)
        return vec3(0.0);
    // Anywhere on the disc that one sees of it
    const vec2 by = GetChance();
    const float round = 6.28318530718 * by.x, high = 1.0 - by.y * (1.0 - sqrt(max(1.0 - wide * wide, 0.0))), flatPart = sqrt(max(1.0 - high * high, 0.0));
    const vec3 side = normalize(abs(toLamp.x) > 0.5 ? vec3(toLamp.y, -toLamp.x, 0.0) : vec3(0.0, toLamp.z, -toLamp.y));
    way = normalize(toLamp * high + (side * cos(round) + cross(toLamp, side) * sin(round)) * flatPart);
    const float faces = dot(way, place.normal);
    if (faces <= 0.0 || dot(way, place.facing) <= 0.0)
        return vec3(0.0);
    const vec3 back = place.colour * faces + (Most(place.mirror.all) > 0.0 ? GetShine(place.mirror, place.normal, toEye, way) : vec3(0.0));
    if (Most(back) <= 0.0)
        return vec3(0.0);
    // From a disc that is not small the light comes at an angle for the most part, and that would count for less than the formula of the lamp says.
    const float slanted = 2.0 / (1.0 + sqrt(max(1.0 - wide * wide, 0.0)));
    return back * light * (slanted * all / share) * GetOpen(from, way, max(distance - LAMP_NEAR, 0.0));
}

// All the layers of the painted sky. Wants layers.glsl, and SKY_FROM: its middle.
vec3 GetSky(vec3 way, vec3 wayRight, vec3 wayDown)
{
    if (IS_WHITE)
        return vec3(WHITE_LIGHT);
    vec3 light = vec3(0.0), through = vec3(1.0);
    float after = -1.0e30;
    for (int times = 0; times < MOST_TIMES; times++) {
        FindLayers(0, 8, SKY_FROM, 0.0, way, 1.0e9, after);
        for (int i = 0; i < numLayers; i++) {
            const sHit hit = layers[i].hit;
            const sPlace place = GetPlace(hit, SKY_FROM, way, wayRight, wayDown);
            light += through * (place.light + place.colour);         // lit or not, it is painted as it looks
            through *= place.through;
        }
        if (numLayers < MOST || Most(through) <= 0.0)
            break;
        after = layers[MOST - 1].place;
    }
    return light;
}
