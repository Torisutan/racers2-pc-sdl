#version 460
// The world, which was drawn with fewer pixels than the picture on the screen has, in the size of that: a curve through four pixels each way (Catmull and Rom),
// never brighter or darker than what is around, so that no edge gets a seam.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#extension GL_EXT_scalar_block_layout : require
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(push_constant, scalar) uniform Values {
    ivec4 from, to;             // left, top, width, height: of what was drawn, and of its place on the screen
    uint  light;                // in the table of textures
};
layout(location = 0) out vec4 colour;
layout(constant_id = 0) const bool isFast = false;     // only between the four next pixels, for small graphics chips

void main()
{
    if (from == to) {
        colour = texelFetch(pictures[light], ivec2(gl_FragCoord.xy), 0);
        return;
    }
    const vec2 at = (gl_FragCoord.xy - vec2(to.xy)) * vec2(from.zw) / vec2(to.zw) + vec2(from.xy);
    const vec2 size = vec2(textureSize(pictures[light], 0));
    if (isFast) {
        colour = vec4(textureLod(sampler2D(pictures[light], samplers[0]), clamp(at, vec2(from.xy) + 0.5, vec2(from.xy + from.zw) - 0.5) / size, 0.0).rgb, 1.0);
        return;
    }
    const vec2 middle = floor(at - 0.5) + 0.5, f = at - middle;
    const vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w12 = w1 + w2;
    const vec2 low = vec2(from.xy) + 0.5, high = vec2(from.xy + from.zw) - 0.5;
    const vec2 p0 = clamp(middle - 1.0, low, high) / size, p12 = clamp(middle + w2 / w12, low, high) / size, p3 = clamp(middle + 2.0, low, high) / size;
#define LOOK(x, y) textureLod(sampler2D(pictures[light], samplers[0]), vec2(x, y), 0.0).rgb
    const float a = w12.x * w0.y, b = w0.x * w12.y, c = w12.x * w12.y, d = w3.x * w12.y, e = w12.x * w3.y;
    const vec3 sum = (LOOK(p12.x, p0.y) * a + LOOK(p0.x, p12.y) * b + LOOK(p12.x, p12.y) * c + LOOK(p3.x, p12.y) * d + LOOK(p12.x, p3.y) * e) / (a + b + c + d + e);
    vec3 least = vec3(1e30), most = vec3(0.0);
    for (int i = 0; i < 4; i++) {
        const vec3 near = texelFetch(pictures[light], ivec2(clamp(middle + vec2(i & 1, i >> 1), low, high)), 0).rgb;
        least = min(least, near);
        most = max(most, near);
    }
    colour = vec4(clamp(sum, least, most), 1.0);
}
