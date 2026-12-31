// What a ray has met, and what the thing looks like there. For shaders that have scene.glsl without its push constants (NO_PLACES) and `pictures` and `samplers`.
struct sThing {                 // sRayThing, VulkanRays.h
    uvec2 order;                // where its indices are
    uint  object, wide;         // wide: an index has 32 bits, else 16
    uint  each, unused;         // see sRayThing
};
uint GetObject(sThing thing, uint triangle) { return thing.each == 0 ? thing.object : Points(thing.order).all[thing.each + triangle]; }
struct sHit {
    uint thing;                 // NOTHING = the ray has met nothing
    uint triangle;
    vec2 at;                    // how much of the second and of the third corner
};
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Things { sThing all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer Hits { sHit all[]; };

// The three vertices of a triangle, in numbers of four bytes from the start of the points
uvec3 GetCorners(sThing thing, uint size, uint triangle)
{
    Points order = Points(thing.order);
    const uvec3 numbers = uvec3(0, 1, 2) + triangle * 3;
    if (thing.wide != 0)
        return uvec3(order.all[numbers.x], order.all[numbers.y], order.all[numbers.z]) * size;
    const uvec3 words = uvec3(order.all[numbers.x >> 1], order.all[numbers.y >> 1], order.all[numbers.z >> 1]);
    return (words >> ((numbers & 1) * 16) & 0xffff) * size;
}

vec3 GetVector(Points points, uint at) { return uintBitsToFloat(uvec3(points.all[at], points.all[at + 1], points.all[at + 2])); }
vec2 GetPair(Points points, uint at) { return uintBitsToFloat(uvec2(points.all[at], points.all[at + 1])); }
vec4 GetColour(Points points, uint at) { return unpackUnorm4x8(points.all[at]).bgra; }

struct sTriangle { vec3 start, second, third; };        // in the world: the first corner, and the ways to the others
sTriangle GetTriangle(Points points, uint position, mat4x3 world, uvec3 corners)
{
    const vec3 a = GetVector(points, corners.x + position), b = GetVector(points, corners.y + position), c = GetVector(points, corners.z + position);
    return sTriangle(world * vec4(a, 1.0), mat3(world) * (b - a), mat3(world) * (c - a));
}

// Where a ray goes through the plane of the triangle: how much of the second and of the third corner
vec2 Meet(sTriangle triangle, vec3 eye, vec3 way)
{
    const vec3 across = cross(way, triangle.third), from = eye - triangle.start, other = cross(from, triangle.second);
    return vec2(dot(from, across), dot(way, other)) / dot(triangle.second, across);
}

// How far away that is, in lengths of `way`
float GetDistance(sTriangle triangle, vec3 eye, vec3 way)
{
    const vec3 across = cross(way, triangle.third), other = cross(eye - triangle.start, triangle.second);
    return dot(triangle.third, other) / dot(triangle.second, across);
}

// A place in a texture, and how it changes to the next pixel to the right and further down.
struct sTexel { vec2 place, right, down; };
sTexel GetTexel(Points points, uint place, uvec3 corners, sTriangle triangle, vec2 at, vec3 eye, vec3 wayRight, vec3 wayDown)
{
    if (place == NOTHING)
        return sTexel(vec2(0.0), vec2(0.0), vec2(0.0));
    const vec2 start = GetPair(points, corners.x + place);
    const mat2 ways = mat2(GetPair(points, corners.y + place) - start, GetPair(points, corners.z + place) - start);
    return sTexel(start + ways * at, ways * (Meet(triangle, eye, wayRight) - at), ways * (Meet(triangle, eye, wayDown) - at));
}

// How much of it is there, as object.frag has it for `holes`. `colour`: of the vertices
float GetAlpha(sMaterial surface, int numLights, float picture, float colour)
{
    const float own = numLights < 0 ? colour : clamp(mix(surface.diffuse.a, colour, surface.ambient.w), 0.0, 1.0);
    switch (surface.combine) {
    case 0:
        return picture * own;
    case 3:
        return own;
    case 5:
        return surface.alpha;
    default:
        return picture;
    }
}

// What is clear gives light of its own and lets a part of the light from behind through. On the screen of 2001 these were ways to mix two colours; here they say
// what the thing is: glass and water (alpha of its own colour, the rest from behind), flames and beams (only light), shades and tracks (only take light away).
struct sMix { vec3 light, through; };
vec3 GetPart(uint blend, vec3 colour, float alpha)       // eBlendFactor
{
    switch (blend & 7) {
    case 0:
        return vec3(0.0);
    case 1:
        return vec3(1.0);
    case 2:
        return colour;
    case 3:
        return 1.0 - clamp(colour, 0.0, 1.0);
    case 4:
        return vec3(clamp(alpha, 0.0, 1.0));
    default:
        return vec3(1.0 - clamp(alpha, 0.0, 1.0));
    }
}
sMix GetMix(sMaterial surface, vec3 colour, float alpha)
{
    if (surface.blend == 0)
        return sMix(colour, vec3(0.0));
    if (surface.darkens != 0) {         // as in object.frag
        const float dark = 1.0 - ToLinear(vec3(1.0 - clamp(alpha, 0.0, 1.0))).r;
        alpha = mix(dark, alpha, surface.darkens == 2 ? 0.0 : ToSeen(vec3(max(colour.r, max(colour.g, colour.b)))).r);
    }
    return sMix(colour * GetPart(surface.blend, colour, alpha), GetPart(surface.blend >> 3, colour, alpha));
}

#include "follow.glsl"
