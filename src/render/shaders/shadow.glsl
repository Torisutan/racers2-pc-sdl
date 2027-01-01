// How much of the sun reaches a place, from the image of what the sun sees (SunShadows.h). Needs `pictures` and `samplers`.
#define TILE(number) Tiles(shadows).all[number]           // never a copy of all of it, see object.frag

const float SUN_WIDTH = 0.05;       // how much wider a shadow's edge gets for each unit of distance. The real sun: 0.009
const float MOST_BLUR = 5.0;        // pixels to each side, no more than the edge of a tile has

// The places that are looked at, and how far from the middle in parts of the whole reach
const vec2 SEARCH[5] = vec2[](vec2(0.0), vec2(0.9, 0.4), vec2(-0.4, 0.9), vec2(-0.9, -0.4), vec2(0.4, -0.9));

// The edge of a shadow gets wider with the distance. Else it is the same everywhere, for small graphics chips
layout(constant_id = 3) const bool soft = true;

#if BOUND               // Metal: the graphics chip compares and mixes the four pixels itself
layout(set = 0, binding = 3) uniform sampler2DShadow shadowMap;
float Compare(uint map, vec2 at, float depth, vec2 across) { return textureLod(shadowMap, vec3(at / across, depth), 0.0); }
#else
// `map` is the same for all that is drawn, so it needs no nonuniformEXT, which costs a lot here.
// The four pixels around a place, each compared, and mixed as if the picture were smooth.
float Compare(uint map, vec2 at, float depth, vec2 across)
{
    const vec2 corner = floor(at - 0.5), part = at - 0.5 - corner;
    const vec4 lit = step(vec4(depth), textureGather(sampler2D(pictures[SLOT(map, 4)], samplers[4]), (corner + 1.0) / across));
    return mix(mix(lit.w, lit.z, part.x), mix(lit.x, lit.y, part.x), part.y);
}
#endif

// 1 = all of it. `normal` is one long.
#if BOUND               // what the one below does without `soft`, in an order that took an Intel Iris Pro half of the time
float GetSunShadow(uint first, uint count, uint map, vec3 seen, vec3 normal)
{
    vec3 there = vec3(0.0);
    float outside = 0.0;
    uint i = first;
    for (; i < first + count; i++) {        // only which tile it is: pixels beside each other may find another one, and all of them wait for what is done in here
        there = TILE(i).toTile * vec4(seen + normal * TILE(i).pixel * 1.5, 1.0);
        outside = max(abs(there.x), abs(there.y));
        if (outside <= 1.0 - TILE(i).edge && there.z <= 1.0)
            break;
    }
    if (i == first + count)
        return 1.0;
    const vec2 across = vec2(textureSize(shadowMap, 0)), at = TILE(i).corner + (there.xy * 0.5 + 0.5) * TILE(i).size;
    float light = 0.5 * (Compare(map, at - 0.5, there.z, across) + Compare(map, at + 0.5, there.z, across));
    if (light > 0.0 && light < 1.0)         // else these two have seen seven of the nine pixels, and all are the same
        light = 0.5 * light + 0.25 * (Compare(map, at + vec2(0.5, -0.5), there.z, across) + Compare(map, at + vec2(-0.5, 0.5), there.z, across));
    return i + 1 == first + count ? mix(light, 1.0, smoothstep(0.8, 1.0 - TILE(i).edge, outside)) : light;
}
#else
float GetSunShadow(uint first, uint count, uint map, vec3 seen, vec3 normal)
{
    for (uint i = first; i < first + count; i++) {
        // A little off the surface, or it would throw a shadow onto itself.
        const vec3 there = TILE(i).toTile * vec4(seen + normal * TILE(i).pixel * 1.5, 1.0);
        const float outside = max(abs(there.x), abs(there.y));
        if (outside > 1.0 - TILE(i).edge || there.z > 1.0)
            continue;
        const vec2 across = vec2(textureSize(sampler2D(pictures[SLOT(map, 4)], samplers[4]), 0));
        const vec2 at = TILE(i).corner + (there.xy * 0.5 + 0.5) * TILE(i).size;
        if (!soft) {
            float light = 0.0;
            for (int j = 0; j < 4; j++)
                light += Compare(map, at + vec2(j & 1, j >> 1) - 0.5, there.z, across);
            light *= 0.25;
            return i + 1 == first + count ? mix(light, 1.0, smoothstep(0.8, 1.0 - TILE(i).edge, outside)) : light;
        }
        // How far away is what stands in the way? Most places have nothing around them, and are done here.
        const float reach = clamp(0.4 / TILE(i).pixel, 1.0, MOST_BLUR);
        float sum = 0.0, number = 0.0;
        for (int j = 0; j < 5; j++) {
            const vec4 depths = textureGather(sampler2D(pictures[SLOT(map, 4)], samplers[4]), (at + SEARCH[j] * reach) / across);
            const vec4 before = vec4(lessThan(depths, vec4(there.z)));
            sum += dot(depths, before);
            number += dot(before, vec4(1.0));
        }
        if (number == 0.0)
            return 1.0;
        const float distance = max(there.z - sum / number, 0.0) * TILE(i).depth;
        const float blur = clamp(distance * SUN_WIDTH / TILE(i).pixel, 0.75, reach);
        float light = 0.0;
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++)
                light += Compare(map, at + vec2(x, y) * blur, there.z, across) * float((2 - abs(x)) * (2 - abs(y)));
        light /= 16.0;
        // The last one ends softly.
        return i + 1 == first + count ? mix(light, 1.0, smoothstep(0.8, 1.0 - TILE(i).edge, outside)) : light;
    }
    return 1.0;
}
#endif

// With a single look, for what has no surface, like smoke.
float GetSunInAir(uint first, uint count, uint map, vec3 seen)
{
    for (uint i = first; i < first + count; i++) {
        const vec3 there = TILE(i).toTile * vec4(seen, 1.0);
        const float outside = max(abs(there.x), abs(there.y));
        if (outside > 1.0 - TILE(i).edge || there.z > 1.0)
            continue;
        const float light = Compare(map, TILE(i).corner + (there.xy * 0.5 + 0.5) * TILE(i).size, there.z, vec2(textureSize(sampler2D(pictures[SLOT(map, 4)], samplers[4]), 0)));
        return i + 1 == first + count ? mix(light, 1.0, smoothstep(0.8, 1.0 - TILE(i).edge, outside)) : light;
    }
    return 1.0;
}

// The same for the lamp of a camera. Its edges are the same everywhere.
float GetLampShadow(uint number, uint map, vec3 seen, vec3 normal)
{
    const float away = dot(TILE(number).away, vec4(seen, 1.0));
    if (away <= 0.0 || away >= TILE(number).depth)
        return 1.0;
    const vec4 off = vec4(seen + normal * TILE(number).pixel * away * 2.0, 1.0);
    const vec3 there = TILE(number).toTile * off / dot(TILE(number).away, off);
    const float outside = max(abs(there.x), abs(there.y));
    if (outside > 1.0 - TILE(number).edge || there.z <= 0.0)
        return 1.0;
    const vec2 across = vec2(textureSize(sampler2D(pictures[SLOT(map, 4)], samplers[4]), 0));
    const vec2 at = TILE(number).corner + (there.xy * 0.5 + 0.5) * TILE(number).size;
    float light = 0.0;
    for (int j = 0; j < 4; j++)
        light += Compare(map, at + (vec2(j & 1, j >> 1) - 0.5) * 1.5, there.z, across);
    return mix(light * 0.25, 1.0, smoothstep(0.8, 1.0 - TILE(number).edge, outside));
}
