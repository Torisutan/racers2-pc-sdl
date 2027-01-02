#version 460
// From the light that reaches the camera to the picture on the screen.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#include "slots.glsl"
#include "colour.glsl"
#include "exposure.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(push_constant, scalar) uniform Values {
    sExposures exposures;
    uint       light;           // its place in the table of textures
    int        camera;          // -1 = this is no view of a world, like a menu: as it is
    float      sharpness;       // 0 = none is needed
    float      glow;            // how much is added of what bloom.frag has made, 0 = there is nothing
    ivec4      area;            // of this camera there, in its pixels, which are twice as large
    uint       bloom;           // in the table of textures
    float      peak;            // the brightest the screen shows, 1 = white. More only with HDR
    float      heat;            // 0 to 1: the air shimmers over what glows like lava
    float      time;            // of the game, in seconds
    vec4       under;           // the colour of the liquid the camera is in, and how much of it
};
layout(location = 0) out vec4 colour;

// Up to 0.8 every colour stays as it is, so that bricks have the colour of bricks. Above that the brightest of the three comes ever closer to
// `peak`, the others keep their proportion to it, and what is very bright turns white. The shape is that of "PBR Neutral" by Khronos, without
// what that takes away for the reflection of modern materials.
vec3 Compress(vec3 light)
{
    const float start = 0.8, room = peak - start, whitening = 0.15;
    const float most = max(light.r, max(light.g, light.b));
    if (most <= start)
        return light;
    // With HDR the steps get smaller above that, as the eye has them: snow in the sun covers half a picture and must not blind, but a glint can be far brighter.
    const float above = peak > 1.0 ? 0.4 * log(1.0 + (most - start) / 0.4) : most - start;
    const float now = peak - room * room / (above + room);
    return mix(vec3(now), light * (now / most), 1.0 / (whitening * (most - now) + 1.0));
}

// Between 0 and 1, different for neighbours: even areas of it are equally spread (interleaved gradient noise, Jimenez 2014).
float Noise(vec2 pixel) { return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }

// What steady.frag has made soft. Never brighter or darker than what is around, so that no edge gets a seam.
vec3 Sharpen(vec3 seen)
{
    const ivec2 pixel = ivec2(gl_FragCoord.xy), last = textureSize(pictures[SLOT(light, 0)], 0) - 1;
    vec3 sum = vec3(0.0), low = seen, high = seen;
    const ivec2 around[4] = ivec2[](ivec2(-1, 0), ivec2(0, -1), ivec2(1, 0), ivec2(0, 1));
    for (int i = 0; i < 4; i++) {
        const vec3 other = texelFetch(pictures[SLOT(light, 0)], clamp(pixel + around[i], ivec2(0), last), 0).rgb;
        sum += other;
        low = min(low, other);
        high = max(high, other);
    }
    return clamp(seen + (seen - sum * 0.25) * sharpness, low, high);
}

vec2 ToBloom(vec2 pixel) { return clamp(pixel * 0.5, vec2(area.xy) + 0.5, vec2(area.xy + area.zw) - 0.5) / vec2(textureSize(pictures[SLOT(bloom, 1)], 0)); }

// How far the light comes from elsewhere, in pixels: it bends in hot air, which rises from what glows below, and in liquids.
vec2 GetBend()
{
    const float high = float(area.w) * 2.0;
    float much = under.a * 1.5;
    if (heat > 0.0 && glow == 0.0) {            // no glow is made at this level: then what is bright itself, in a few places below
        vec3 below = vec3(0.0);
        for (int i = 1; i <= 3; i++)
            below = max(below, texelFetch(pictures[SLOT(light, 0)], clamp(ivec2(gl_FragCoord.xy + vec2(0.0, high * 0.025 * float(i))), area.xy * 2, (area.xy + area.zw) * 2 - 2), 0).rgb);
        below *= Exposure(exposures, camera);
        much += heat * smoothstep(0.15, 0.4, below.r - below.g * 0.8 - below.b * 2.0) * smoothstep(0.7, 1.1, below.r);
    } else if (heat > 0.0) {
        const vec3 below = textureLod(sampler2D(pictures[SLOT(bloom, 1)], samplers[0]), ToBloom(gl_FragCoord.xy + vec2(0.0, high * 0.05)), 0.0).rgb * glow;
        much += heat * smoothstep(0.004, 0.05, below.r - below.g * 0.8 - below.b * 2.0);         // orange and red, no white light
    }
    const vec2 at = gl_FragCoord.xy / high;
    return much * high * 0.0022 * vec2(sin(at.y * 90.0 + time * 7.0 + sin(at.x * 40.0 + time * 2.0) * 1.5), 0.6 * sin(at.x * 70.0 + at.y * 30.0 + time * 5.0));
}

void main()
{
    vec3 seen = max(texelFetch(pictures[SLOT(light, 0)], ivec2(gl_FragCoord.xy), 0).rgb, vec3(0.0));
    vec2 bend = vec2(0.0);
    if (camera >= 0 && heat + under.a > 0.0)
        bend = GetBend();
    if (dot(bend, bend) > 0.01) {
        const vec2 from = clamp(gl_FragCoord.xy + bend, vec2(area.xy) * 2.0 + 1.0, vec2(area.xy + area.zw) * 2.0 - 2.0);
        seen = max(textureLod(sampler2D(pictures[SLOT(light, 0)], samplers[0]), from / vec2(textureSize(pictures[SLOT(light, 0)], 0)), 0.0).rgb, vec3(0.0));
    } else if (sharpness > 0.0)
        seen = max(Sharpen(seen), vec3(0.0));
    if (camera >= 0) {
        seen *= Exposure(exposures, camera);
        if (glow > 0.0)
            seen += textureLod(sampler2D(pictures[SLOT(bloom, 1)], samplers[0]), ToBloom(gl_FragCoord.xy), 0.0).rgb * glow;
        seen = mix(seen, under.rgb * (0.25 + 1.2 * dot(seen, vec3(0.2126, 0.7152, 0.0722))), under.a * 0.7);
        seen = Compress(seen);
    }
    if (peak > 1.0) {               // output.frag does the rest, with finer steps. A menu is never brighter than white
        colour = vec4(ToSeenBeyond(min(seen, vec3(camera >= 0 ? peak : 1.0))), 1.0);
        return;
    }
    // Less than half a step of the 256 up or down: no bands in the sky, and what is exactly one of them stays that.
    colour = vec4(ToSeen(seen) + (Noise(floor(gl_FragCoord.xy)) - 0.5) * (0.98 / 255.0), 1.0);
}
