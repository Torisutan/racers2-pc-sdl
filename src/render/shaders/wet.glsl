// Ground and roads in the rain: darker than dry, mirroring the sky far away, with puddles where it is flat. For object.frag, after water.glsl.
layout(constant_id = 14) const int wet = 0;        // 1 = as a small graphics chip can do it: puddles have no rings and show only the sky, 2 = all of it
const float SOAKED = 0.72, SUNK = 0.5;  // so much of the light the ground still sends back: wet, and under a puddle
const float FILM = 0.4;                 // the roughness of wet ground
const float ROUGH_PART = 0.55;          // grass and gravel hide a part of the film on them from each other
const float PUDDLE = 0.05;
const float RING = 0.9;                 // one drop at a time falls into a square of this size
const float RING_HIGH = 0.18;

// How steep the rings are that drops make in a puddle, x and z
vec2 GetRings(vec2 at, float pixel)
{
    const float seen_ = 1.0 - smoothstep(0.012, 0.06, pixel);
    vec2 all = vec2(0.0);
    if (seen_ <= 0.0)
        return all;
    for (int i = 0; i < 3; i++) {
        const vec2 grid = at / RING + float(i) * vec2(0.37, 0.61), cell = floor(grid), own = cell + float(i) * vec2(57.0, 131.0);
        const float now = camera.time * 1.5 + GetChance(own) * 7.0, turn = floor(now), age = now - turn;
        const vec2 middle = 0.35 + 0.3 * vec2(GetChance(own + turn * vec2(13.0, 7.0)), GetChance(own + turn * vec2(5.0, 17.0) + 3.0));
        const vec2 way = grid - cell - middle;
        const float far = length(way), wave = far - age * 0.3;          // it never leaves its square
        all += way / max(far, 0.001) * (sin(wave * 80.0) * exp(-wave * wave * 700.0) * (1.0 - age));
    }
    return all * (seen_ * RING_HIGH);
}

// How much of a puddle is there, 0 to 1. They begin small, in the deepest places, and grow for as long as it rains.
float GetPuddle(vec3 normal)
{
    const float level = smoothstep(0.93, 0.985, normal.y);
    if (level <= 0.0)
        return 0.0;
    const float large = GetHills(seen.xz / 11.0).x;
    if (wet == 1)
        return level * smoothstep(0.0, 0.06, large - mix(0.87, 0.62, camera.puddles));
    return level * smoothstep(0.0, 0.06, large * 0.7 + GetHills(seen.zx / 3.7 + 7.0).x * 0.3 - mix(0.81, 0.57, camera.puddles));
}

// What is added on top, and in `part` how much of the light from below that takes away. `free` and `everywhere` as in GetReflected
vec3 GetWetShine(vec3 normal, float puddle, float pixel, float free, vec3 everywhere, out float part)
{
    const vec3 toEye = normalize(camera.eye - seen);
    vec3 off = normal;
    if (puddle > 0.0) {
        const vec2 rings = wet > 1 ? GetRings(seen.xz, pixel) : vec2(0.0);
        off = normalize(mix(normal, vec3(-rings.x, 1.0, -rings.y), puddle));
    }
    const float up = max(dot(off, toEye), 0.002), roughness = mix(FILM, PUDDLE, puddle);
    part = GetMirrored(vec3(ICE), roughness, up).x * mix(ROUGH_PART, 1.0, puddle);
    vec3 way = reflect(-toEye, off);
    way = normalize(vec3(way.x, max(way.y, 0.02), way.z));
    if (wet == 1)
        return (puddle > 0.3 ? GetSurroundings(way, roughness, everywhere) : everywhere * SKY_LIGHT(camera, way, 1.0)) * (free * part);
    // Only puddles are clear enough to show more than the sky.
    vec4 shown_ = puddle > 0.3 && part > 0.03 ? FindOnPicture(way, roughness) : vec4(0.0);
    shown_.rgb *= shown_.a;
    // Neighbours look at other places along the way, so where something ends one finds it and the next does not. The mean of four hides that.
    const vec2 side = 0.5 - vec2(ivec2(gl_FragCoord.xy) & 1);
    shown_ += dFdxFine(shown_) * side.x;
    shown_ += dFdyFine(shown_) * side.y;
    shown_ = max(shown_, 0.0);
    return (GetSurroundings(way, roughness, everywhere) * free * (1.0 - min(shown_.a, 1.0)) + shown_.rgb) * part;
}
