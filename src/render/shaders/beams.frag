#version 460
// How much sunlight the haze sends to the camera, for a picture of half the size: along each line of sight a few places are looked up in the shadows of the sun. Not multiplied with
// the colour of the sun yet.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#define NO_PLACES
#include "scene.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(push_constant, scalar) uniform Values {
    vec3  middle, right, down;  // see sScreenRays
    vec2  nearness;
    ivec4 area;                 // left, top, width, height of this camera's part, in pixels of this picture
    vec2  start, step;          // x and y of the pixel 0 0, and from one to the next
    uint  depths;               // in the table of textures
    uvec2 shadows;              // Tiles
    vec3  eye, toSun;
    uint  map, first;           // the image of what the sun sees, and the tile of this camera that is nearest to it
    float thick;                // of the haze: 1 / how far light gets in it
    uint  turn;                 // another number for each picture
};
layout(location = 0) out vec4 result;

const int   LOOKS = 8;
const float FAR = 280.0;            // the shadows end there
const float HIGH = 60.0;            // so much above the camera there is a third of the haze
const float ASIDE = 0.2;            // the cosine of the angle to the sun from which on there is so little that nobody sees it: half of all views cost nothing
const float FORWARD = 0.6;          // 0 = haze sends light everywhere, 1 = it only goes on straight ahead. Henyey, Greenstein: "Diffuse radiation in the galaxy", 1941

float GetPhase(float towards)
{
    const float to = 1.0 + FORWARD * FORWARD - 2.0 * FORWARD * towards, most = 1.0 - FORWARD;
    return most * most * most / (to * sqrt(to));
}

// 1 = the sun reaches it. One look is enough, as neighbours look elsewhere. `tile`: where the place before was. It is never in a smaller one again.
float IsLit(vec3 place, inout uint tile)
{
    for (; tile < first + 4; tile++) {
        const uint i = tile;
        const vec3 there = Tiles(shadows).all[i].toTile * vec4(place, 1.0);
        if (max(abs(there.x), abs(there.y)) > 1.0 - Tiles(shadows).all[i].edge || there.z > 1.0)
            continue;
        const vec2 at = Tiles(shadows).all[i].corner + (there.xy * 0.5 + 0.5) * Tiles(shadows).all[i].size;
        return there.z <= texelFetch(pictures[map], ivec2(at), 0).r ? 1.0 : 0.0;
    }
    return 1.0;
}

void main()
{
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    const float depth = texelFetch(pictures[depths], clamp(pixel, area.xy, area.xy + area.zw - 1), 0).r;
    const vec2 at = start + step * vec2(pixel);
    const vec3 along = middle + right * at.x + down * at.y, way = normalize(along);
    const float towards = dot(way, normalize(toSun));
    result = vec4(0.0);
    if (towards <= ASIDE)
        return;
    const float near = nearness.x * depth + nearness.y;
    const float end = depth >= 1.0 || near <= 0.0 ? FAR : min(length(along) / near, FAR);
    // 16 different starts in each 4 x 4 pixels, which shine.frag brings together, and others in the next picture
    const uint x = uint(pixel.x) & 3u, y = uint(pixel.y) & 3u, number = ((x ^ y) & 1u) * 8u + (x & 1u) * 4u + (((x ^ y) >> 1) & 1u) * 2u + (x >> 1);
    const float turned = fract((float(number) + 0.5) / 16.0 + float(turn % 8u) * 0.61803399);
    float sum = 0.0;
    uint tile = first;
    for (int i = 0; i < LOOKS; i++) {
        // Closer together near the camera
        const float part = (float(i) + turned) / float(LOOKS), away = end * part * part;
        const float haze = thick * exp(-max(way.y * away, 0.0) / HIGH - thick * away);
        sum += haze * part * IsLit(eye + way * away, tile);
    }
    result.r = sum * 2.0 * end / float(LOOKS) * (GetPhase(towards) - GetPhase(ASIDE));
}
