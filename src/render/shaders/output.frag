#version 460
// From the finished picture, in which 1 is white and lights may be brighter, to what a window with HDR wants.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#extension GL_EXT_scalar_block_layout : require
#include "colour.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(push_constant, scalar) uniform Values {
    uint  picture;              // in the table of textures
    int   kind;                 // cVulkanScreen::eColours
    float white;                // so bright is 1, in candela per square metre
    float peak;                 // as in finish.frag
};
layout(location = 0) out vec4 colour;

// SMPTE ST 2084: 10000 candela per square metre are 1.
vec3 ToCurve(vec3 light)
{
    const vec3 part = pow(light / 10000.0, vec3(0.1593017578125));
    return pow((0.8359375 + 18.8515625 * part) / (1.0 + 18.6875 * part), vec3(78.84375));
}

float Noise(vec2 pixel) { return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }

void main()
{
    const vec3 seen = max(texelFetch(pictures[picture], ivec2(gl_FragCoord.xy), 0).rgb, vec3(0.0));
    if (kind == 0) {                                            // the window has lost its HDR
        colour = vec4(min(seen, vec3(1.0)), 1.0);
        return;
    }
    const vec3 light = min(ToLinear(seen), vec3(peak)) * white;
    const mat3 wide = mat3(0.627404, 0.069097, 0.016391, 0.329283, 0.919540, 0.088013, 0.043313, 0.011362, 0.895595);     // BT.709 to BT.2020
    colour = vec4(clamp(ToCurve(wide * light) + (Noise(floor(gl_FragCoord.xy)) - 0.5) * (0.98 / 1023.0), 0.0, 1.0), 1.0);
}
