// What the passes get that work like the lens of a camera (sLensValues, ModernRenderer.cpp).
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#include "movement.glsl"
#include "moved.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(push_constant, scalar) uniform Values {
    uvec2 movements;
    ivec4 drawn, shown;         // left, top, width, height of this camera's part, as it was drawn and on the screen
    int   camera;               // in movements. -1 = as it is
    int   tile;                 // so many drawn pixels each way have one in the image of the fastest
    uint  light, depth, moved, fastest;     // in the table of textures
    vec2  nearness;             // from the depth to 1 / distance
};
ivec2 InDrawn(vec2 at) { return clamp(ivec2(floor((at - vec2(shown.xy)) * vec2(drawn.zw) / vec2(shown.zw))), ivec2(0), drawn.zw - 1) + drawn.xy; }
float GetDepth(ivec2 pixel) { return texelFetch(pictures[depth], pixel, 0).r; }
vec3 Look(vec2 at)
{
    return textureLod(sampler2D(pictures[light], samplers[0]), clamp(at, vec2(shown.xy) + 0.5, vec2(shown.xy + shown.zw) - 0.5) / vec2(textureSize(pictures[light], 0)), 0.0).rgb;
}
// Between 0 and 1, different for neighbours (interleaved gradient noise, Jimenez 2014)
float Noise(vec2 pixel) { return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }
// How far a drawn pixel is smeared each way, in pixels of the screen: the lens is open for half the time between two pictures. Never further than a tile.
vec2 GetReach(ivec2 pixel, float deep)
{
    vec2 way = texelFetch(pictures[moved], pixel, 0).rg;
    if (way.x == UNKNOWN)
        return vec2(0.0);
    if (way.x == STANDS) {
        const vec2 at = (vec2(pixel - drawn.xy) + 0.5) / vec2(drawn.zw) * 2.0 - 1.0;
        const vec3 old = deep >= 1.0 ? Movements(movements).all[camera].sky * vec3(at, 1.0) : (Movements(movements).all[camera].toBefore * vec4(at, deep - 1.0, 1.0)).xyw;
        if (old.z <= 0.0)
            return vec2(0.0);
        way = old.xy / old.z - at;
    }
    const vec2 reach = way * vec2(shown.zw) * 0.125;        // -1 to 1 is the whole width; half the time; half of it each way
    return reach * min(1.0, float(tile) * float(shown.w) / float(drawn.w) / max(length(reach), 1.0e-6));
}
