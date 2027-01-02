// The surface of water: waves, what it mirrors, how far one sees into it, and foam where it is shallow. For object.frag, after reflect.glsl.
const float WATER_STRAIGHT = 0.02;      // so much it mirrors of the light from straight ahead
const float WATER_ROUGH = 0.05;
const float WATER_TILT = 0.16;          // seen from the side, one mostly sees the sides of waves that are turned towards one
const float WATER_STEEP = 0.16;
const float WATER_SKY = 0.5;            // so much of what real water mirrors at a slant: the colour of its own counts more
const float FOAM_DEEP = 1.3;            // the lines of foam along the shore are where it is less deep
const float NET_SIZE = 2.6;             // of the meshes of light on the ground below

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

// How steep the waves are, x and z: few round ones, longer than they are wide, that all run one way, and small ones above. Those that are too small for the pixels are left out, and make it rougher instead.
// `top`: 0 to 1, how high the two largest ones are together.
vec2 GetWaves(vec2 at, float pixel, out float left, out float top)
{
    const mat2 turn = mat2(0.94, 0.34, -0.34, 0.94);
    vec2 all = vec2(0.0);
    mat2 way = mat2(1.0);
    float size = 9.0;
    left = top = 0.0;
    for (int i = 0; i < 4; i++) {
        const float seen_ = 1.0 - smoothstep(0.25, 1.0, pixel / size);
        const vec2 moved = vec2(0.5, i % 2 == 0 ? 0.06 : -0.06) * camera.time * sqrt(size), stretch = vec2(1.0, 0.4);
        if (seen_ > 0.0) {
            const vec3 hills = GetHills((way * at + moved) * stretch / size);
            all += transpose(way) * (stretch * hills.yz) * seen_ * (i == 0 ? 0.8 : 1.0);
            if (i < 2)
                top += hills.x * seen_ * 0.5;
        }
        left += 1.0 - seen_;
        way = turn * way;
        size *= 0.42;
    }
    left *= 0.25;
    return all * WATER_STEEP;
}

#if !TERRAIN            // puddles only need the hills
// The net of light that waves throw on the ground, 0 to 1: where two moving patterns both have a ridge.
float GetNet(vec2 at)
{
    const vec2 bent = at / NET_SIZE;
    const float a = GetHills(bent + vec2(camera.time * 0.21, camera.time * 0.07)).x, b = GetHills(bent.yx * 1.3 + vec2(camera.time * -0.13, camera.time * 0.19)).x;
    const float ridge = 1.0 - abs(a - b) * 5.0;
    return ridge > 0.0 ? ridge * ridge : 0.0;
}

// Few large glints where a wave mirrors the sun to the eye. `way`: where it mirrors to
float GetGlints(vec3 way, float pixel)
{
    const float near_ = dot(way, GetWayToSun());
    if (near_ < 0.8)
        return 0.0;
    const float glint = GetHills(seen.xz * 1.7 + vec2(camera.time * 0.9, 0.0)).x * GetHills(seen.zx * 1.3 - vec2(0.0, camera.time * 0.7)).x;
    return smoothstep(0.36, 0.42, glint) * smoothstep(0.8, 0.97, near_) * (1.0 - smoothstep(0.3, 1.0, pixel));
}

// `picture`: the texture of the game, which only makes it brighter and darker here; the colours are those of the liquid (sSurface). `alpha`: how much of it one saw in the original. `ends`: and it ends where that is 0, unless it is
// shallow there. `everywhere`: the light from there
vec4 GetWater(vec3 picture, float alpha, bool ends, vec3 everywhere, vec3 white)
{
    const vec3 toEye = normalize(camera.eye - seen);
    vec3 plane = dot(facing, facing) > 0.0001 ? normalize(facing) : vec3(0.0, 1.0, 0.0);
    plane *= dot(plane, toEye) < 0.0 ? -1.0 : 1.0;
    const float pixel = max(length(dFdx(seen.xz)), length(dFdy(seen.xz)));
    float left, top;
    const vec2 waves = GetWaves(seen.xz, pixel, left, top);
    vec3 normal = normalize(plane - vec3(waves.x, 0.0, waves.y));
    const float up = clamp(max(dot(normal, toEye), 0.0) + WATER_TILT, 0.0, 1.0);
    vec3 way = reflect(-toEye, normal);
    way = normalize(vec3(way.x, abs(way.y) + WATER_TILT * 0.5, way.z));
    const float roughness = WATER_ROUGH + left * 0.15;
    const vec4 shown_ = FindOnPicture(way, roughness);
    vec3 there = mix(GetSurroundings(way, roughness, everywhere), shown_.rgb, shown_.a);
    there = mix(there, dot(there, vec3(0.2126, 0.7152, 0.0722)) * surface.shallow * 1.5, 0.5);      // an orange sky on blue water is grey else
    const float mirrored = WATER_STRAIGHT + (WATER_SKY - WATER_STRAIGHT) * pow(1.0 - up, 5.0);

    float foam = 0.0, net = 0.0, far = alpha, there_ = ends ? smoothstep(0.0, 1.0, alpha) : 1.0;
    if (camera.occlusion != NOTHING) {
        // The way through the water to the ground, and how deep it is there
        const float here = 1.0 / gl_FragCoord.w, ground = 1.0 / max(GetSolidNearness(camera.smallStart + camera.smallStep * (gl_FragCoord.xy * 0.5 - 0.5)), 1.0e-6);
        const float through = max(ground / here - 1.0, 0.0) * distance(camera.eye, seen), deep = through * abs(toEye.y);
        there_ = mix(1.0, there_, smoothstep(0.5, 2.0, deep));
        alpha = 1.0 - exp(-through / surface.sight) * mix(1.0, 0.7, smoothstep(0.0, 0.5, deep));      // some colour at once, as in a drawing
        far = 1.0 - exp(-deep / surface.sight);
        if (deep < FOAM_DEEP * 1.5 && surface.foam > 0.0) {
            // One line at the shore that is always there, and others that run towards it and get thinner the deeper it is
            const float uneven = GetHills(seen.xz * 0.9 + vec2(camera.time * 0.2, 0.0)).x - 0.5, fine = GetHills(seen.zx * 3.1 - vec2(0.0, camera.time * 0.3)).x - 0.5;
            const float way_ = deep / FOAM_DEEP + uneven * 0.25 + fine * 0.1, soft = max(pixel * 0.3, 0.01);      // no fwidth in here: with it the GeForce MX130 loses the device
            const float run = fract(way_ * 2.0 + camera.time * 0.22), wide = 0.3 * (1.0 - way_);
            foam = max(1.0 - smoothstep(0.16 - soft, 0.16 + soft, way_), (1.0 - smoothstep(wide - soft * 2.0, wide + soft * 2.0, run)) * step(0.0, wide));
            foam *= smoothstep(0.0, 0.03, deep) * 0.9 * surface.foam;
        }
        if (deep < surface.sight * 1.5) {
            const vec2 below = seen.xz - toEye.xz * through;
            net = GetNet(below) * (1.0 - smoothstep(0.0, surface.sight * 1.5, deep)) * smoothstep(0.0, 0.3, deep) * (1.0 - smoothstep(0.2, 0.8, pixel / NET_SIZE * 2.0));
        }
    }
    // Rivers run: streaks of light and torn lines of foam along them, more in the middle. The game moves the places in the texture, so these move with them.
    float streak = 0.5;
    if (surface.shape.x > 0.5) {
        const float clear_ = 1.0 - smoothstep(0.3, 1.2, pixel), middle = 1.0 - abs(place.x * 2.0 - 1.0);
        streak = mix(0.5, GetHills(vec2(place.x * 24.0, place.y * 3.5)).x * 0.6 + GetHills(vec2(place.x * 53.0 + 5.0, place.y * 7.0)).x * 0.4, clear_);
        foam = max(foam, smoothstep(0.74, 0.8, streak + 0.05 * middle) * 0.5 * surface.foam);
    }
    // White caps on the highest waves, where it is deep
    if (top > 0.76 && surface.foam > 0.0)
        foam = max(foam, smoothstep(0.0, 0.04, top - 0.78 - GetHills(seen.xz * 2.1 + vec2(camera.time * 0.5, 0.0)).x * 0.12) * smoothstep(0.7, 0.9, far) * 0.85 * surface.foam);
    const vec3 body = mix(surface.shallow, surface.deep, far) * white * (1.0 + 0.8 * dot(clamp(picture, 0.0, 1.0), vec3(0.2126, 0.7152, 0.0722))) * (0.8 + 0.4 * streak);
    const float all = 1.0 - (1.0 - alpha) * (1.0 - mirrored);
    vec4 colour_ = vec4((body * alpha * (1.0 - mirrored) + there * mirrored) / max(all, 0.001), all);
    colour_.rgb = mix(colour_.rgb * colour_.a + white * surface.shallow * net * 0.45 * (1.0 - mirrored) + white * GetGlints(way, pixel) * 2.5, white, foam);
    colour_.a = mix(colour_.a, 1.0, foam);
    colour_.rgb /= max(colour_.a, 0.001);
    colour_.a *= there_;
    return colour_;
}
#endif
