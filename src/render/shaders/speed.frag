#version 460
// Work of a fixed size for each pixel, to find out how fast a graphics card is (SpeedTest.h): some looks at a picture and some arithmetic, in the mixture of the passes of
// the modern renderer. What comes out means nothing, but it depends on everything, so no driver can leave anything out.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#include "slots.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(push_constant) uniform Values {
    int from;                   // in the table of textures, -1 = there is no picture yet
};
layout(location = 0) out vec4 colour;

void main()
{
    vec3 sum = fract(gl_FragCoord.xyx * vec3(0.013, 0.017, 0.019));
    if (from >= 0) {
        const vec2 size = vec2(textureSize(pictures[SLOT(from, 0)], 0));
        for (int i = 0; i < 12; i++) {
            const float angle = float(i) * 2.4 + sum.x;
            const vec2 to = vec2(cos(angle), sin(angle)) * sqrt(float(i) + 0.5) * 3.0;
            const vec3 seen = textureLod(sampler2D(pictures[SLOT(from, 0)], samplers[0]), (gl_FragCoord.xy + to) / size, 0.0).rgb;
            const vec3 way = normalize(seen - 0.5 + vec3(0.01, 0.02, 0.03));
            sum = mix(sum, seen, 0.2) + pow(max(dot(way, normalize(sum + 0.1)), 0.0), 24.0) * 0.05 * exp(-sum);
        }
    }
    colour = vec4(clamp(sum, 0.0, 1.0), 1.0);
}
