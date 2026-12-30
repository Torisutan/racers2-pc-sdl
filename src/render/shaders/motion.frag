#version 460
// What moves is smeared along its way, as on a film. Half of the looks follow the fastest thing around, which may get in front of this place, half the place
// itself. McGuire et al., "A Reconstruction Filter for Plausible Motion Blur", 2012; Guertin et al., "A Fast and Stable Feature-Aware Motion Blur Filter", 2014.
#extension GL_GOOGLE_include_directive : require
#include "lens.glsl"
layout(location = 0) out vec4 colour;
layout(constant_id = 0) const int LOOKS = 16;
void main()
{
    const vec3 here = texelFetch(pictures[light], ivec2(gl_FragCoord.xy), 0).rgb;
    colour = vec4(here, 1.0);
    if (camera < 0)
        return;
    const ivec2 pixel = InDrawn(gl_FragCoord.xy), low = drawn.xy / tile, high = (drawn.xy + drawn.zw - 1) / tile;
    vec2 most = vec2(0.0);
    for (int i = 0; i < 9; i++) {
        const vec2 other = texelFetch(pictures[fastest], clamp(pixel / tile + ivec2(i % 3, i / 3) - 1, low, high), 0).rg;
        if (dot(other, other) > dot(most, most))
            most = other;
    }
    if (dot(most, most) < 0.25)
        return;
    const float deep = GetDepth(pixel), near = 1.0 - deep, noise = Noise(floor(gl_FragCoord.xy));
    const vec2 own = GetReach(pixel, deep);
    const float reach = length(own);
    const vec2 ways[2] = vec2[](most, reach < 0.5 ? most : own);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < LOOKS; i++) {
        const vec2 off = ways[i & 1] * ((float(i) + noise) / float(LOOKS) * 2.0 - 1.0);
        const vec2 at = gl_FragCoord.xy + off;
        const ivec2 there = InDrawn(at);
        const float its = GetDepth(there), away = length(off);
        // What is nearer than this place covers it if it gets here. What is further away is seen if this place itself moves away from there.
        const float infront = clamp(((1.0 - its) / max(near, 1.0e-7) - 1.02) * 20.0, 0.0, 1.0);
        const float part = clamp(mix(reach, length(GetReach(there, its)), infront) - away + 1.0, 0.0, 1.0);
        sum += mix(here, Look(at), part);
    }
    colour.rgb = sum / float(LOOKS);
}
