// Bumps from the brightness of a texture, as cRenderer::CreateNormalMap of the original makes them, or from the one normal map that the game has.
// No directions in the vertices are needed: how the place in the texture changes from pixel to pixel says where it lies on the surface (Mikkelsen,
// "Bump Mapping Unparametrized Surfaces on the GPU", 2010).
layout(constant_id = 12) const int bumps = 0;       // 0 = none, 1 = they change the light, 2 = and hide each other (parallax)
const float HIGH = 10.0;            // so many texels high is what goes from black to white, for a `bump` of 1, as in the original
const float DEEP = 10.0;            // the same for the parallax, whose heights are far wider
const float FURTHEST = 6.0;         // so many texels it shifts at most

struct sLie { vec3 off, right, down; float unit, away; };   // out of the surface; where the texture goes in the world, of length 1; the size of a texel there, and how many a pixel has

sLie FindLie(vec2 right, vec2 down, vec2 size)
{
    const vec3 x = dFdx(seen), y = dFdy(seen);
    sLie lie;
    lie.off = normalize(cross(x, y) + vec3(0.0, 1.0e-12, 0.0));
    lie.off *= dot(lie.off, camera.eye - seen) < 0.0 ? -1.0 : 1.0;
    const vec3 a = cross(y, lie.off), b = cross(lie.off, x);
    const float whole = dot(x, a);
    const vec3 u = (a * right.x + b * down.x) / (abs(whole) < 1.0e-12 ? 1.0e-12 : whole), v = (a * right.y + b * down.y) / (abs(whole) < 1.0e-12 ? 1.0e-12 : whole);
    const float across = max(length(u), 1.0e-8), along = max(length(v), 1.0e-8);
    lie.right = u / across;
    lie.down = v / along;
    lie.unit = 1.0 / max(across * size.x, 1.0e-8);
    lie.away = max(length(right * size), length(down * size));
    return lie;
}

float GetHeight(uint picture, uint way, vec2 at, vec2 right, vec2 down)
{
    return sqrt(dot(textureGrad(sampler2D(pictures[nonuniformEXT(picture)], samplers[nonuniformEXT(way)]), at, right, down).rgb, vec3(0.2126, 0.7152, 0.0722)));
}

// How much higher it is a texel further to the right and down
vec2 GetSlope(uint picture, uint way, vec2 at, vec2 right, vec2 down, vec2 size, float away)
{
    const float wide = max(away, 1.0), here = GetHeight(picture, way, at, right, down);
    return vec2(GetHeight(picture, way, at + vec2(wide / size.x, 0.0), right, down), GetHeight(picture, way, at + vec2(0.0, wide / size.y), right, down)) / wide - here / wide;
}

// The same from a normal map of the original, whose red goes the other way
vec2 GetMapped(uint picture, uint way, vec2 at, vec2 right, vec2 down)
{
    const vec3 n = ToSeen(textureGrad(sampler2D(pictures[nonuniformEXT(picture)], samplers[nonuniformEXT(way)]), at, right, down).rgb) * 2.0 - 1.0;
    return vec2(n.x, -n.y) / max(n.z, 0.2);
}

// The place in the texture that is really seen. `high`: the height there and all around, times `bump`
vec2 Shift(sLie lie, vec2 size, float here, float around)
{
    const vec3 toEye = normalize(camera.eye - seen);
    const vec2 way = vec2(dot(lie.right, toEye), dot(lie.down, toEye)) / max(dot(lie.off, toEye), 0.3) * ((here - around) * DEEP);
    return -way * min(1.0, FURTHEST / max(length(way), 1.0e-6)) / size;
}

vec3 Bend(sLie lie, vec3 normal, vec2 slope) { return normalize(normal - lie.right * slope.x - lie.down * slope.y); }

// So many times as much light as without the bump: a of the sun, rgb from everywhere
vec4 GetChange(vec3 normal, vec3 bent)
{
    float change = 1.0;
    for (int i = 0; i < object.numLights; i++) {
        const uint light = object.firstLight + uint(i);
        if (LIGHT(light).position.w != 0.0)
            continue;
        const vec3 toLight = -LIGHT(light).direction.xyz;
        change = clamp(max(dot(bent, toLight), 0.0) / max(dot(normal, toLight), 0.2), 0.0, 2.0);
        if (LIGHT(light).cone.w == 1.0)
            break;                      // the sun
    }
    return vec4(SKY_LIGHT(camera, bent, 1.0) / SKY_LIGHT(camera, normal, 1.0), change);
}
