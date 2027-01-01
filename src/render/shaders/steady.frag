#version 460
// Smooth edges: every picture is moved by another part of a pixel, and each pixel is mixed with what was seen there in the pictures before. Where that was
// follows from the depth and the way of the camera, or for what moves itself from moved.vert. What cannot be there any more is cut off by what is around the
// pixel now (Karis 2014, Salvi 2016). Nothing here is random, so two runs give the same picture.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#include "slots.glsl"
#include "movement.glsl"
#include "moved.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(push_constant, scalar) uniform Values {
    uvec2 movements;
    ivec4 area;                 // of this camera: left, top, width, height
    int   camera;               // in movements. -1 = there is nothing before it: as it is
    uint  light, depth, moved, before;      // in the table of textures
};
layout(location = 0) out vec4 colour;

const float NEW = 0.1;          // so much of each picture comes from now,
const float NEW_FAST = 0.6;     // and so much where it moves by FAST pixels or more: what is old gets soft there, and the eye sees less of the edges
const float FAST = 16.0;
const float EDGE = 1.1;         // so many times as near is another thing

// One very bright pixel must not count more than all others together.
vec3 Tame(vec3 light) { return light / (1.0 + max(light.r, max(light.g, light.b))); }
vec3 Free(vec3 tame) { return tame / max(1.0 - max(tame.r, max(tame.g, tame.b)), 0.0001); }
// Brightness, orange to blue, green to purple: what lies between two colours lies in a narrow box there.
vec3 ToBox(vec3 c) { return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25))); }
vec3 FromBox(vec3 c) { return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }

ivec2 Inside(ivec2 pixel) { return clamp(pixel, area.xy, area.xy + area.zw - 1); }
// What is no number, or endless, would stay for ever and spread from picture to picture.
const float MOST_LIGHT = 1000.0;
vec3 Sane(vec3 light) { return any(isnan(light)) ? vec3(0.0) : clamp(light, 0.0, MOST_LIGHT); }
vec3 GetLight(ivec2 pixel) { return ToBox(Tame(Sane(texelFetch(pictures[SLOT(light, 0)], Inside(pixel), 0).rgb))); }

// With a curve through four pixels each way, else everything gets softer with every picture that moves. The corners are left out.
vec3 GetBefore(vec2 at)
{
    const vec2 size = vec2(textureSize(pictures[SLOT(before, 3)], 0)), middle = floor(at - 0.5) + 0.5, f = at - middle;
    const vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w12 = w1 + w2;
    const vec2 low = vec2(area.xy) + 0.5, high = vec2(area.xy + area.zw) - 0.5;
    const vec2 p0 = clamp(middle - 1.0, low, high) / size, p12 = clamp(middle + w2 / w12, low, high) / size, p3 = clamp(middle + 2.0, low, high) / size;
#define LOOK(x, y) textureLod(sampler2D(pictures[SLOT(before, 3)], samplers[0]), vec2(x, y), 0.0).rgb
    const float a = w12.x * w0.y, b = w0.x * w12.y, c = w12.x * w12.y, d = w3.x * w12.y, e = w12.x * w3.y;
    return Sane((LOOK(p12.x, p0.y) * a + LOOK(p0.x, p12.y) * b + LOOK(p12.x, p12.y) * c + LOOK(p3.x, p12.y) * d + LOOK(p12.x, p3.y) * e) / (a + b + c + d + e));
}

void main()
{
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    if (camera < 0) {
        colour = vec4(Sane(texelFetch(pictures[SLOT(light, 0)], pixel, 0).rgb), 0.0);
        return;
    }
    // The nearest thing around decides where this was, so that the smooth edge of a car goes with the car.
    ivec2 nearest = pixel;
    float least = texelFetch(pictures[SLOT(depth, 1)], pixel, 0).r;
    const float near = 1.0 - least;         // kept with the light: 0 = endlessly far away
    float nearBefore = 1000.0;              // what is to be expected there
    for (int i = 0; i < 4; i++) {
        const ivec2 there = Inside(pixel + ivec2((i & 1) * 2 - 1, (i >> 1) * 2 - 1));
        const float other = texelFetch(pictures[SLOT(depth, 1)], there, 0).r;
        if (other < least) {
            least = other;
            nearest = there;
        }
    }
    // Only where something really stands in front of something else: on the ground the next pixel is always a bit nearer and a bit faster,
    // and that bit adds up from picture to picture.
    if (1.0 - least < near * EDGE) {
        least = 1.0 - near;
        nearest = pixel;
    }
    vec2 way = texelFetch(pictures[SLOT(moved, 2)], nearest, 0).rg;
    if (way.x == STANDS) {
        const vec2 at = (gl_FragCoord.xy - vec2(area.xy)) / vec2(area.zw) * 2.0 - 1.0;
        const vec4 there = Movements(movements).all[camera].toBefore * vec4(at, least - 1.0, 1.0);
        const vec3 old = least >= 1.0 ? Movements(movements).all[camera].sky * vec3(at, 1.0) : there.xyw;
        nearBefore = least >= 1.0 ? 0.0 : 1.0 - there.z / there.w;
        way = old.z > 0.0 ? old.xy / old.z - at : vec2(UNKNOWN);
    }
    const vec2 from = gl_FragCoord.xy + way * 0.5 * vec2(area.zw);
    const vec3 now = GetLight(pixel);
    // Something nearer was there: this place has only now come out from behind it.
    const bool covered = texelFetch(pictures[SLOT(before, 3)], Inside(ivec2(floor(from))), 0).a > nearBefore * 1.1 + 0.00001;
    if (covered || !(all(greaterThanEqual(from, vec2(area.xy))) && all(lessThanEqual(from, vec2(area.xy + area.zw))))) {
        colour = vec4(Free(FromBox(now)), near);
        return;
    }
    vec3 sum = now, squares = now * now, low = now, high = now;
    for (int i = 0; i < 9; i++) {
        if (i == 4)
            continue;
        const vec3 other = GetLight(pixel + ivec2(i % 3 - 1, i / 3 - 1));
        sum += other;
        squares += other * other;
        low = min(low, other);
        high = max(high, other);
    }
    const vec3 middle = sum / 9.0, spread = sqrt(max(squares / 9.0 - middle * middle, vec3(0.0))) * 1.25;
    low = max(low, middle - spread);
    high = min(high, middle + spread);
    const vec3 centre = (low + high) * 0.5, reach = (high - low) * 0.5 + 0.0001, off = ToBox(Tame(GetBefore(from))) - centre;
    const vec3 far = abs(off / reach);
    const vec3 old = centre + off / max(1.0, max(far.x, max(far.y, far.z)));
    colour = vec4(Free(max(FromBox(mix(old, now, mix(NEW, NEW_FAST, min(length(from - gl_FragCoord.xy) / FAST, 1.0)))), vec3(0.0))), near);
}
