// Lava as in a cartoon: dark plates that drift and get torn apart, bright orange and yellow between them, and bubbles that swell and burst. For object.frag, after water.glsl.
const float PLATE = 7.0;                // size of a plate
const float BUBBLE = 9.0;               // there is one in each square of this size, now and then

vec2 GetCorner(vec2 cell) { return vec2(GetChance(cell), GetChance(cell + vec2(37.0, 91.0))); }

// x: how far it is to the edge of the plate here, 0 at the edge. y: a number of this plate, 0 to 1
vec2 GetPlate(vec2 at)
{
    const vec2 cell = floor(at);
    float first = 9.0, second = 9.0, own = 0.0;
    for (int i = 0; i < 9; i++) {
        const vec2 there = cell + vec2(float(i % 3 - 1), float(i / 3 - 1)), chance = GetCorner(there);
        const vec2 off = there + 0.5 + 0.38 * sin(camera.time * 0.12 * (0.6 + chance.yx) + chance * 6.2832) - at;
        const float far = dot(off, off);
        if (far < first) {
            second = first;
            first = far;
            own = chance.x;
        } else {
            second = min(second, far);
        }
    }
    return vec2(sqrt(second) - sqrt(first), own);
}

// x: how much of a bubble is here, y: its bright edge, or the ring it leaves
vec2 GetBubble(vec2 at, float pixel)
{
    const vec2 cell = floor(at / BUBBLE), chance = GetCorner(cell + 211.0);
    const float age = fract(camera.time * 0.16 * (0.6 + 0.8 * chance.x) + chance.y) * 3.0;      // it swells from 0 to 1, then there is a ring until 1.4
    if (age > 1.4)
        return vec2(0.0);
    const float far = distance(at, (cell + 0.3 + 0.4 * chance) * BUBBLE), soft = 0.05 + pixel;
    const float wide = (0.5 + 0.7 * chance.x) * (age < 1.0 ? sqrt(age) : 1.0 + (age - 1.0) * 2.0);
    const float edge = 1.0 - smoothstep(0.1, 0.1 + soft * 2.0, abs(far - wide));
    return age < 1.0 ? vec2(1.0 - smoothstep(wide - soft, wide + soft, far), edge) : vec2(0.0, edge * (1.4 - age) * 2.5);
}

vec3 GetLava()
{
    const vec3 across = abs(cross(dFdx(seen), dFdy(seen)));
    const vec2 place_ = across.y * 1.5 > max(across.x, across.z) ? seen.xz : vec2(seen.x + seen.z, seen.y + camera.time * 1.5);        // where it falls, it runs down
    const float pixel = max(length(dFdx(seen)), length(dFdy(seen)));
    const vec2 at = place_ + vec2(0.35, 0.12) * camera.time;
    const vec3 large = GetHills(at / 5.0 + vec2(0.0, camera.time * 0.05)), small = GetHills(at / 1.1);
    const vec2 plate = GetPlate(at / PLATE + large.yz * 0.09 + small.yz * 0.03);
    const vec2 bubble = GetBubble(at, pixel);
    // The gaps are wider in some places than in others, and breathe.
    // Each plate melts away now and then, and grows again.
    const float melts = smoothstep(0.55, 1.0, sin(camera.time * 0.17 + plate.y * 40.0));
    const float gap = 0.02 + 0.3 * large.x * large.x + 0.02 * sin(camera.time * 0.8 + plate.y * 6.2832) + 0.9 * melts, soft = 0.03 + pixel / PLATE;
    const float crust = smoothstep(gap - soft, gap + soft, plate.x) * (1.0 - bubble.x) * (1.0 - bubble.y * 0.8);
    const float heat = clamp(1.0 - plate.x / max(gap, 0.01), 0.0, 1.0) * (0.55 + 0.45 * large.x + 0.3 * small.x - 0.3 * melts);
    const vec3 melted = mix(vec3(0.5, 0.028, 0.0), vec3(1.0, 0.36, 0.008), clamp(max(heat * 1.2, bubble.x * 0.5 + bubble.y), 0.0, 1.0)) * (0.6 + 0.3 * small.x + 0.35 * heat);
    // Near its edge a plate still glows, in red.
    const vec3 cold = vec3(0.04, 0.016, 0.012) * (0.4 + 1.1 * small.x + 0.6 * plate.y) + vec3(0.5, 0.03, 0.0) * (1.0 - smoothstep(0.0, 0.2, plate.x - gap));
    return mix(melted, cold, crust);
}
