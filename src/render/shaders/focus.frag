#version 460
// The lens is sharp from the car to some way down the track. What is further away or right in front of it gets soft, each point a small disc.
#extension GL_GOOGLE_include_directive : require
#include "lens.glsl"
layout(location = 0) out vec4 colour;
const float NEAR = 3.0, FAR = 60.0;     // sharp between these, in the world's units
const float WIDEST = 0.005;             // the largest disc's radius, as a part of the picture's height
layout(constant_id = 0) const int LOOKS = 32;
float GetDisc(float deep)               // its radius in pixels
{
    const float near = deep >= 1.0 ? 0.0 : max(nearness.x * deep + nearness.y, 0.0);
    return clamp(max(1.0 - near * FAR, near * NEAR - 1.0), 0.0, 1.0) * WIDEST * float(shown.w);
}
void main()
{
    const vec3 here = texelFetch(pictures[light], ivec2(gl_FragCoord.xy), 0).rgb;
    colour = vec4(here, 1.0);
    if (camera < 0)
        return;
    const float deep = GetDepth(InDrawn(gl_FragCoord.xy)), own = GetDisc(deep), turned = Noise(floor(gl_FragCoord.xy)) * 6.2831853;
    if (own < 0.5)
        return;
    vec3 sum = here;
    float all = 1.0;
    for (int i = 0; i < LOOKS; i++) {
        const float away = sqrt((float(i) + 0.5) / float(LOOKS)) * own, angle = float(i) * 2.3999632 + turned;
        const vec2 at = gl_FragCoord.xy + vec2(cos(angle), sin(angle)) * away;
        // What is sharp keeps its light for itself
        const float part = clamp(GetDisc(GetDepth(InDrawn(at))) - away + 1.0, 0.0, 1.0);
        sum += Look(at) * part;
        all += part;
    }
    colour.rgb = sum / all;
}
