#version 460
// The furthest that anything is smeared in each tile of the picture, for motion.frag.
#extension GL_GOOGLE_include_directive : require
#include "lens.glsl"
layout(location = 0) out vec2 reach;
void main()
{
    reach = vec2(0.0);
    const ivec2 first = ivec2(gl_FragCoord.xy) * tile, low = max(first, drawn.xy), high = min(first + tile, drawn.xy + drawn.zw);
    for (int y = low.y; y < high.y; y++)
        for (int x = low.x; x < high.x; x++) {
            const vec2 other = GetReach(ivec2(x, y), GetDepth(ivec2(x, y)));
            if (dot(other, other) > dot(reach, reach))
                reach = other;
        }
}
