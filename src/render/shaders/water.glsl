// The surface of water: waves, what it mirrors, how far one sees into it, and foam where it is shallow. For object.frag, after reflect.glsl.
const float WATER_STRAIGHT = 0.02;      // so much it mirrors of the light from straight ahead
const float WATER_ROUGH = 0.05;
const float WATER_TILT = 0.16;          // seen from the side, one mostly sees the sides of waves that are turned towards one
const float WATER_STEEP = 0.16;
const float CLEAR_WAY = 2.5;            // through so much water, two thirds of what is below are gone
const float FOAM_DEEP = 0.7;            // there is foam where it is less deep

float GetChance(vec2 cell)
{
    const uvec2 at = uvec2(ivec2(cell));
    uint mixed = at.x * 0x9e3779b1 + (at.y ^ at.x >> 15) * 0x85ebca77;
    mixed = (mixed ^ mixed >> 15) * 0xc2b2ae3d;
    return float(mixed >> 8 & 0xffff) / 65535.0;
}

// Hills of a random height, 0 to 1. yz: how steep they are both ways
vec3 GetHills(vec2 at)
{
    const vec2 cell = floor(at), part = at - cell;
    const vec2 smooth_ = part * part * part * (part * (part * 6.0 - 15.0) + 10.0), steep = 30.0 * part * part * (part * (part - 2.0) + 1.0);
    const float a = GetChance(cell), b = GetChance(cell + vec2(1.0, 0.0)), c = GetChance(cell + vec2(0.0, 1.0)), d = GetChance(cell + vec2(1.0, 1.0));
    const float both = a - b - c + d;
    return vec3(a + (b - a) * smooth_.x + (c - a) * smooth_.y + both * smooth_.x * smooth_.y, steep * (vec2(b - a, c - a) + both * smooth_.yx));
}

// How steep the waves are, x and z. Those that are too small for the pixels are left out, and make it rougher instead.
vec2 GetWaves(vec2 at, float pixel, out float left)
{
    const mat2 turn = mat2(0.8, 0.6, -0.6, 0.8);
    vec2 all = vec2(0.0);
    mat2 way = mat2(1.0);
    float size = 16.0;
    left = 0.0;
    for (int i = 0; i < 5; i++) {
        const float seen_ = 1.0 - smoothstep(0.25, 1.0, pixel / size);
        const vec2 moved = vec2(0.31, 0.17) * camera.time * sqrt(size) * (i % 2 == 0 ? 1.0 : -1.3);
        if (seen_ > 0.0)
            all += transpose(way) * GetHills((way * at + moved) / size).yz * seen_ * (i == 0 ? 0.5 : 1.0);
        left += 1.0 - seen_;
        way = turn * way;
        size *= 0.47;
    }
    left *= 0.2;
    return all * WATER_STEEP;
}

// `body`: what it looks like from above without what it mirrors. `alpha`: how much of it one saw in the original. `ends`: and it ends where that is 0, unless it is
// shallow there. `everywhere`: the light from there
vec4 GetWater(vec3 body, float alpha, bool ends, vec3 everywhere, vec3 white)
{
    const vec3 toEye = normalize(camera.eye - seen);
    vec3 plane = dot(facing, facing) > 0.0001 ? normalize(facing) : vec3(0.0, 1.0, 0.0);
    plane *= dot(plane, toEye) < 0.0 ? -1.0 : 1.0;
    const float pixel = max(length(dFdx(seen.xz)), length(dFdy(seen.xz)));
    float left;
    const vec2 waves = GetWaves(seen.xz, pixel, left);
    vec3 normal = normalize(plane - vec3(waves.x, 0.0, waves.y));
    const float up = clamp(max(dot(normal, toEye), 0.0) + WATER_TILT, 0.0, 1.0);
    vec3 way = reflect(-toEye, normal);
    way = normalize(vec3(way.x, abs(way.y) + WATER_TILT * 0.5, way.z));
    const float roughness = WATER_ROUGH + left * 0.15;
    const vec4 shown_ = FindOnPicture(way, roughness);
    const vec3 there = mix(GetSurroundings(way, roughness, everywhere), shown_.rgb, shown_.a);
    const float mirrored = WATER_STRAIGHT + (1.0 - WATER_STRAIGHT) * pow(1.0 - up, 5.0);

    float foam = 0.0, there_ = ends ? smoothstep(0.0, 1.0, alpha) : 1.0;
    if (camera.occlusion != NOTHING) {
        // The way through the water to the ground, and how deep it is there
        const float here = 1.0 / gl_FragCoord.w, ground = 1.0 / max(GetSolidNearness(camera.smallStart + camera.smallStep * (gl_FragCoord.xy * 0.5 - 0.5)), 1.0e-6);
        const float through = max(ground / here - 1.0, 0.0) * distance(camera.eye, seen), deep = through * abs(toEye.y);
        there_ = mix(1.0, there_, smoothstep(0.5, 2.0, deep));
        alpha = mix(alpha, 1.0, 0.5) * (1.0 - exp(-through / CLEAR_WAY));
        const float edge = GetHills(seen.xz * 2.3 + vec2(camera.time * 0.35, 0.0)).x * 0.6 + GetHills(seen.zx * 5.1 - vec2(0.0, camera.time * 0.5)).x * 0.4;
        foam = smoothstep(0.0, 0.25, edge - deep / FOAM_DEEP) * smoothstep(0.0, 0.04, deep) * 0.8;
    }
    const float all = 1.0 - (1.0 - alpha) * (1.0 - mirrored);
    vec4 colour_ = vec4((body * alpha * (1.0 - mirrored) + there * mirrored) / max(all, 0.001), all);
    colour_.rgb = mix(colour_.rgb * colour_.a, white, foam);
    colour_.a = mix(colour_.a, 1.0, foam);
    colour_.rgb /= max(colour_.a, 0.001);
    colour_.a *= there_;
    return colour_;
}
