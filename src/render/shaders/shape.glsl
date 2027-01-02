// Bricks and studs of LEGO, worked out from the place in the texture (sSurface::shape). The pictures of 2001 only have painted lines and painted studs; here these are
// real shapes that light falls on. No picture is read for it, so they are sharp from close by and cost little.
// All sizes are parts of a brick: some buildings are made of bricks half as large as others.
layout(constant_id = 18) const int shape = 0;       // eShape in MaterialRules.h
const int BRICK = 1, STUD = 2;
const float SEAM = 0.012;           // half as wide as the gap between two bricks. LEGO fits closely: no more than a fine line
const float LINE = 0.02, DARK = 0.3;    // so far from the middle of the gap the colour is darker, and by so much: in the shade there is no light for the gap to keep away
const float ROUND = 0.025;          // how far its edge is round
const float STEEP = 0.45;           // and how much it turns away there: a wall of LEGO is smooth
const float LEAN = 0.008;           // no brick sits quite straight, so each mirrors another bit of the sky
const float TONE = 0.03;            // and none has quite the same colour
const float WIDE = 0.3, TALL = 0.225;       // a stud: 4.8 mm across and 1.8 mm high, of 8 mm from one to the next
const float RIM = 0.045;            // its edge is round as well
const float NAME = 0.23;            // what is on top comes from the picture, up to here

vec3 shapedFacing;                  // for reflect.glsl

struct sShaped {
    vec2  at;                       // where its colour is in the picture
    vec3  normal;
    float sunny, free, tone;        // how much of the sun and of the light from everywhere gets there; its own shade of the colour
    float part;                     // 0 = it is too far away to be seen, the picture is enough
};

vec3 GetHash(vec2 place)            // Jarzynski, Olano: "Hash Functions for GPU Rendering", 2020
{
    uvec3 v = uvec3(ivec3(ivec2(place), 7)) * 1664525u + 1013904223u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    return vec3(v & 0xffffu) / 65535.0;
}

vec3 GetWayToSun()
{
#if BOUND
    return toSun;
#else
    for (int i = 0; i < object.numLights; i++)
        if (LIGHT(object.firstLight + uint(i)).cone.w == 1.0)
            return -LIGHT(object.firstLight + uint(i)).direction.xyz;
    return vec3(0.0);
#endif
}

// How far a stud is from the line between two places, less than 0 = inside of it
float GetGap(vec2 from, vec2 way, vec2 cell)
{
    const vec2 to = cell + 0.5 - from;
    return length(to - way * clamp(dot(to, way) / max(dot(way, way), 1.0e-9), 0.0, 1.0)) - WIDE;
}

// `place`: in the texture. `right`, `down`: how it changes from pixel to pixel. `normal`: one long, to the side that is seen
sShaped GetShape(vec2 place, vec2 right, vec2 down, vec3 normal)
{
    const vec3 x = dFdx(seen), y = dFdy(seen), toEye = normalize(camera.eye - seen);
    vec3 off = normalize(cross(x, y) + vec3(0.0, 1.0e-12, 0.0));
    off *= dot(off, toEye) < 0.0 ? -1.0 : 1.0;
    const vec3 a = cross(y, off), b = cross(off, x);
    float whole = dot(x, a);
    whole = abs(whole) < 1.0e-12 ? 1.0e-12 : whole;
    const vec3 u = (a * right.x + b * down.x) / whole, v = (a * right.y + b * down.y) / whole;      // how fast the place in the texture changes, and where to
    const float across = max(length(u), 1.0e-6), along = max(length(v), 1.0e-6);
    const vec3 toRight = u / across, toDown = v / along;
    const vec2 cells = vec2(shape == BRICK ? max(surface.shape.x, 1.0) : 1.0, shape == BRICK ? surface.shape.y : 1.0);
    const vec2 size = 1.0 / (vec2(across, along) * cells), pixel = (abs(right) + abs(down)) * cells;        // of a brick in the world, and of a pixel in bricks
    sShaped it;
    it.sunny = it.free = it.tone = 1.0;
    it.at = place;
    const bool hasColumns = shape != BRICK || surface.shape.x > 0.0;
    it.part = smoothstep(0.34, 0.14, hasColumns ? max(pixel.x, pixel.y) : pixel.y) * smoothstep(12.0, 8.0, size.y);      // some pictures are stretched over a whole hill
    it.normal = normal;
    if (it.part <= 0.0)
        return it;
    if (shape == BRICK) {
        vec2 there = place * cells;
        const float row = floor(there.y), odd = row - 2.0 * floor(row * 0.5);
        there.x = hasColumns ? there.x - (odd < 0.5 ? surface.shape.z : 1.0 - surface.shape.z) : 0.5;
        const vec2 cell = vec2(floor(there.x), row), inside = there - cell;
        // All in parts of how high a brick is
        const vec2 tall = hasColumns ? size / min(size.x, size.y) : vec2(1.0), wide = max(pixel * tall, 1.0e-5), edge = min(inside, 1.0 - inside) * tall;
        const vec2 rounded = max(vec2(ROUND), wide * 1.5);
        vec2 turned = clamp((SEAM + rounded - edge) / rounded, 0.0, 1.0);
        turned *= turned * STEEP * (ROUND / rounded) * sign(inside - 0.5);
        vec2 gap = clamp((SEAM - edge) / wide + 0.5, 0.0, 1.0) * min(2.0 * SEAM / wide, 1.0);
        if (!hasColumns)
            turned.x = gap.x = 0.0;
        const float deep = max(gap.x, gap.y);
        vec2 line = clamp((LINE - edge) / wide + 0.5, 0.0, 1.0) * min(2.0 * LINE / wide, 1.0);
        if (!hasColumns)
            line.x = 0.0;
        const vec3 own = GetHash(cell);
        it.normal = normalize(normal + (toRight * (turned.x + (own.x - 0.5) * LEAN) + toDown * (turned.y + (own.y - 0.5) * LEAN)) * it.part);
        it.sunny = 1.0 - 0.75 * deep;
        it.free = 1.0 - 0.6 * deep;
        it.tone = (1.0 + (own.z - 0.5) * TONE) * (1.0 - DARK * max(line.x, line.y));
        it.at += (clamp(inside, 0.2, 0.8) - inside) / cells * (hasColumns ? vec2(1.0) : vec2(0.0, 1.0));      // without the painted line
    } else {
        // The line of sight comes from above and passes the studs that stand before this place.
        const vec2 low = place, lean = vec2(dot(toRight, toEye), dot(toDown, toEye)) / max(dot(off, toEye), 0.24) * TALL, high = low + lean;
        const vec2 first = floor(high), last = floor(low), fromMiddle = high - first - 0.5;
        const float away = length(fromMiddle);
        const vec3 sun = GetWayToSun();
        const float sunUp = dot(off, sun);
        vec2 turned = vec2(0.0);
        vec2 corner = vec2(0.04);
        float up = 0.0;
        vec2 foot = low;
        if (away < WIDE) {
            const float rim = clamp((away - WIDE + RIM) / RIM, 0.0, 1.0);
            turned = fromMiddle / max(away, 1.0e-4) * rim * rim * 1.5;
            up = 1.0;
            if (away < NAME)
                corner = high - first;
        } else {
            float soonest = 2.0;
            for (int i = 0; i < 2; i++) {
                const vec2 from = high - (i == 0 ? first : last) - 0.5;
                const float squared = max(dot(lean, lean), 1.0e-9), middle = dot(from, lean), under = middle * middle - squared * (dot(from, from) - WIDE * WIDE);
                const float when = under > 0.0 ? (middle - sqrt(under)) / squared : 2.0;
                if (when >= 0.0 && when <= 1.0 && when < soonest) {
                    soonest = when;
                    turned = (from - lean * when) / WIDE * 4.0;         // it stands nearly upright
                }
            }
            if (soonest < 1.5) {
                up = 1.0 - soonest;
                foot = high - lean * soonest;
                it.free = mix(0.55, 1.0, up);
            } else {
                const vec2 way = last + 0.5 - low;
                it.free = mix(0.6, 1.0, smoothstep(0.0, 0.16, length(way) - WIDE));
                if (sunUp > 0.0) {
                    vec2 shadow = vec2(dot(toRight, sun), dot(toDown, sun)) / max(sunUp, 0.1) * TALL;
                    shadow *= min(1.0, 0.8 / max(length(shadow), 1.0e-4));
                    const vec2 wide = max(pixel, vec2(0.02));
                    it.sunny = smoothstep(-wide.x, wide.x, min(GetGap(low, shadow, last), GetGap(low, shadow, floor(low + shadow))));
                }
            }
        }
        it.normal = normalize(normal + (toRight * turned.x + toDown * turned.y) * it.part);
        it.at = (away < WIDE ? first : last) + corner;
    }
    it.at = mix(place, it.at, it.part);
    it.sunny = mix(1.0, it.sunny, it.part);
    it.free = mix(1.0, it.free, it.part);
    it.tone = mix(1.0, it.tone, it.part);
    return it;
}
