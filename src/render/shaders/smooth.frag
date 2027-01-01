#version 460
// Brings the 4 x 4 pixels together that occlusion.frag gave different directions, as far as they are equally far away.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#extension GL_EXT_scalar_block_layout : require
#include "rays.glsl"
layout(location = 0) out vec4 result;

void main()
{
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    const float depth = GetDepth(pixel), here = GetNearness(depth);
    result = vec4(1.0, 0.0, 0.0, 0.0);
    if (depth >= 1.0)
        return;
    // How the surface goes on: a road into the distance is one surface.
    const float left = GetNearness(GetDepth(pixel - ivec2(1, 0))) - here, right_ = GetNearness(GetDepth(pixel + ivec2(1, 0))) - here;
    const float above = GetNearness(GetDepth(pixel - ivec2(0, 1))) - here, below = GetNearness(GetDepth(pixel + ivec2(0, 1))) - here;
    const vec2 slope = vec2(abs(left) < abs(right_) ? -left : right_, abs(above) < abs(below) ? -above : below);
    vec4 sum = vec4(0.0);
    float all = 0.0;
    for (int y = -2; y < 2; y++)
        for (int x = -2; x < 2; x++) {
            const ivec2 there = clamp(pixel + ivec2(x, y), area.xy, area.xy + area.zw - 1);
            const float differs = abs(GetNearness(GetDepth(there)) - here - dot(slope, vec2(x, y)));
            const float weight = max(1.0 - differs / (abs(here) * 0.02), 0.0) + 0.0001;
            sum += texelFetch(pictures[SLOT(raw, 1)], there, 0) * weight;
            all += weight;
        }
    result = sum / all;
}
