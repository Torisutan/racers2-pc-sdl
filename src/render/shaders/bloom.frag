#version 460
// What shines glows a little around itself, as in an eye or a camera. The light above START is halved again and again (13 looks), then each small picture is added to the next larger one
// (9 looks). Jimenez, "Next generation post processing in Call of Duty: Advanced Warfare", 2014.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#include "exposure.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(push_constant, scalar) uniform Values {
    sExposures exposures;
    ivec4      area;            // left, top, width, height of this camera's part, in pixels of the picture that is read
    uint       from;            // in the table of textures
    int        camera;          // -1 = `from` holds only what glows already
};
layout(location = 0) out vec4 colour;
layout(constant_id = 0) const bool isLarger = false;    // from a small picture to the next larger one

const float START = 0.92;      // as bright on the screen: bricks and ground stay as they are
const float MOST = 8.0;         // a single bright point must not flicker

vec3 Look(vec2 at)
{
    const vec2 low = vec2(area.xy) + 0.5, high = vec2(area.xy + area.zw) - 0.5;
    return textureLod(sampler2D(pictures[from], samplers[0]), clamp(at, low, high) / vec2(textureSize(pictures[from], 0)), 0.0).rgb;
}

void main()
{
    vec3 sum = vec3(0.0);
    if (isLarger) {
        for (int i = 0; i < 9; i++) {
            const ivec2 to = ivec2(i % 3, i / 3) - 1;
            sum += Look(gl_FragCoord.xy * 0.5 + vec2(to)) * float((2 - abs(to.x)) * (2 - abs(to.y)));
        }
        colour = vec4(sum / 16.0, 0.0);
        return;
    }
    float all = 0.0;
    for (int i = 0; i < 13; i++) {
        // Four close ones, which count half of all, and nine further away
        const vec2 to = i < 4 ? vec2(i & 1, i >> 1) * 2.0 - 1.0 : (vec2((i - 4) % 3, (i - 4) / 3) - 1.0) * 2.0;
        float weight = i < 4 ? 4.0 : float((2 - abs(int(to.x)) / 2) * (2 - abs(int(to.y)) / 2));
        vec3 seen = max(Look(gl_FragCoord.xy * 2.0 + to), vec3(0.0));
        if (camera >= 0) {
            seen *= Exposure(exposures, camera);
            const float most = max(seen.r, max(seen.g, seen.b)), over = clamp(most - START, 0.0, MOST);
            seen *= over / max(most, 1.0e-4);
            weight /= 1.0 + over;
        }
        sum += seen * weight;
        all += weight;
    }
    colour = vec4(sum / all, 0.0);
}
