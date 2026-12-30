#version 460
// Adds the sunlight in the haze (beams.frag) to the light of the picture. The 4 x 4 pixels around a place that are about as far away are brought together.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#extension GL_EXT_scalar_block_layout : require
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(push_constant, scalar) uniform Values {
    ivec4 area;                 // of this camera, in pixels of the small picture
    vec2  nearness;             // see sScreenRays
    vec3  light;                // of the sun
    uint  depth, depths, beams; // of the picture, of the small one, and what is to be added
};
layout(location = 0) out vec4 colour;

float GetNear(float depth) { return max(nearness.x * depth + nearness.y, 0.0); }

void main()
{
    const float here = GetNear(texelFetch(pictures[depth], ivec2(gl_FragCoord.xy), 0).r);
    const vec2 size = vec2(textureSize(pictures[beams], 0)), corner = floor(gl_FragCoord.xy * 0.5 - 0.5);
    const vec2 low = vec2(area.xy) + 1.0, high = vec2(area.xy + area.zw) - 1.0;
    float sum = 0.0, all = 0.0;
    for (int i = 0; i < 4; i++) {
        // Four pixels at once, those around this corner. All 16 starts of beams.frag are there once.
        const vec2 place = clamp(corner + vec2(i & 1, i >> 1) * 2.0, low, high) / size;
        const vec4 other = max(textureGather(sampler2D(pictures[depths], samplers[0]), place) * nearness.x + nearness.y, 0.0);
        const vec4 weight = max(1.0 - abs(other - here) / (max(other, vec4(here)) * 0.25 + 1.0e-6), 0.0) + 0.001;
        // What is not in the small picture may be much nearer than what is there. Then there is less haze before it.
        const vec4 less = mix(vec4(1.0), other / max(here, 1.0e-6), lessThan(other * 1.25, vec4(here)));
        sum += dot(textureGather(sampler2D(pictures[beams], samplers[0]), place) * less, weight);
        all += dot(weight, vec4(1.0));
    }
    colour = vec4(light * (sum / all), 0.0);
}
