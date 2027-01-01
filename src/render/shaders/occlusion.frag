#version 460
// How much of what is around a place it can see: 1 = all, less in corners and under cars. And the light that comes from what hides the rest. For a picture of half the size, from the depth of the solid
// things. In a few planes around the line of sight it is written down in 32 bits which directions are hidden (Therrien, Levesque, Gilet: "Screen
// Space Indirect Lighting with Visibility Bitmask", 2023). Unlike a horizon this lets light through behind thin things.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#extension GL_EXT_scalar_block_layout : require
#include "movement.glsl"
#include "rays.glsl"
layout(constant_id = 0) const int PLANES = 2;
layout(constant_id = 1) const int STEPS = 4;    // to each side
layout(constant_id = 2) const bool BOUNCES = false;
layout(location = 0) out vec4 result;       // how free, and the light. The image has no place for the light if there is none

const float REACH = 6.0;            // so far away things count
const float THICK = 1.0;            // so thick everything is thought to be
const float MOST_PIXELS = 40.0;
const float MOST_LIGHT = 2.0;       // a single bright spot would flicker on everything around it

// -1 to 1: where a direction lies in the half circle above the surface, so that each part of it brings as much light. What is below the surface went
// down on the side it was looked for: things are thick away from the eye, which may lead under the place itself.
float Place(vec3 way, vec3 normal, vec3 along, float end)
{
    const float side = dot(way, along), up = dot(way, normal);
    return up > 0.0 ? side * inversesqrt(side * side + up * up) : end;
}

// What this place looked like in the last picture. That has its own bounced light in it, so with time light is thrown back many times.
vec3 GetLight(ivec2 pixel, float depth)
{
    const vec4 old = Movements(movements).all[camera].toBefore * vec4(start + step * vec2(pixel), depth - 1.0, 1.0);
    if (old.w <= 0.0)
        return vec3(0.0);
    const ivec2 at = ivec2((old.xy / old.w - start) / step * 2.0 + 1.0);
    const vec3 seen = texelFetch(pictures[SLOT(before, 2)], clamp(at, area.xy * 2, min((area.xy + area.zw) * 2, textureSize(pictures[SLOT(before, 2)], 0)) - 1), 0).rgb;
    return any(isnan(seen)) ? vec3(0.0) : min(seen, vec3(MOST_LIGHT));
}

void main()
{
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    const float depth = GetDepth(pixel);
    result = vec4(1.0, 0.0, 0.0, 0.0);
    if (depth >= 1.0)
        return;
    const vec3 here = GetPlace(pixel, depth), toEye = -normalize(here);
    const float reach = min(REACH / (length(right) * step.x) * GetNearness(depth), MOST_PIXELS);
    if (reach < 1.0)
        return;
    // The neighbour that is less far away belongs to the same surface more likely.
    const float depths[4] = float[](GetDepth(pixel - ivec2(1, 0)), GetDepth(pixel + ivec2(1, 0)), GetDepth(pixel - ivec2(0, 1)), GetDepth(pixel + ivec2(0, 1)));
    const vec3 across = abs(depths[0] - depth) < abs(depths[1] - depth) ? here - GetPlace(pixel - ivec2(1, 0), depths[0]) : GetPlace(pixel + ivec2(1, 0), depths[1]) - here;
    const vec3 below = abs(depths[2] - depth) < abs(depths[3] - depth) ? here - GetPlace(pixel - ivec2(0, 1), depths[2]) : GetPlace(pixel + ivec2(0, 1), depths[3]) - here;
    vec3 normal = normalize(cross(across, below));
    normal *= dot(normal, toEye) < 0.0 ? -1.0 : 1.0;

    // 16 different turns and 4 different starts in each 4 x 4 pixels, which smooth.frag brings together.
    const uint x = uint(pixel.x) & 3u, y = uint(pixel.y) & 3u, turn = ((x ^ y) & 1u) * 8u + (x & 1u) * 4u + (((x ^ y) >> 1) & 1u) * 2u + (x >> 1);
    const float start = (float((x * 3u + y * 2u) & 3u) + 0.5) * 0.25;
    float seen = 0.0, all = 0.0;
    vec3 light = vec3(0.0);
    for (int plane = 0; plane < PLANES; plane++) {
        const float angle = (float(plane) + (float(turn) + 0.5) / 16.0) * 3.14159265 / float(PLANES);
        const vec2 way = vec2(cos(angle), sin(angle));
        vec3 aside = right * step.x * way.x + down * step.y * way.y;
        aside = normalize(aside - toEye * dot(aside, toEye));
        // The normal as seen in this plane, and what is at a right angle to it there
        vec2 flat_ = vec2(dot(normal, aside), dot(normal, toEye));
        const float size = max(length(flat_), 0.0001);
        flat_ /= size;
        const vec3 up = aside * flat_.x + toEye * flat_.y, along = aside * flat_.y - toEye * flat_.x;
        uint hidden = 0u;
        for (int i = 0; i < STEPS * 2; i++) {
            const float end = (i & 1) == 0 ? 1.0 : -1.0, part = (float(i >> 1) + start) / float(STEPS);
            const ivec2 there = pixel + ivec2(round(way * end * (1.0 + reach * part * part)));
            if (any(lessThan(there, area.xy)) || any(greaterThanEqual(there, area.xy + area.zw)))
                continue;
            const float other = GetDepth(there);
            if (other >= 1.0)
                continue;
            const vec3 toOther = GetPlace(there, other) - here;
            if (dot(toOther, toOther) > REACH * REACH)
                continue;
            const float a = Place(toOther, up, along, end), b = Place(toOther - toEye * THICK, up, along, end);
            const uint first = uint(round((min(a, b) * 0.5 + 0.5) * 32.0)), last = uint(round((max(a, b) * 0.5 + 0.5) * 32.0));
            if (last <= first)
                continue;
            const uint more = ((last - first >= 32u ? 0xffffffffu : (1u << (last - first)) - 1u) << first) & ~hidden;
            // Only what nothing nearer has hidden throws its light here.
            if (BOUNCES && camera >= 0 && more != 0u)
                light += GetLight(there, other) * (size * float(bitCount(more)) / 32.0);
            hidden |= more;
        }
        seen += size * (1.0 - float(bitCount(hidden)) / 32.0);
        all += size;
    }
    result = vec4(seen, light) / all;
}
