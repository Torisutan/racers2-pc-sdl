// The light of the game on one place of a surface, in linear light.
//
// The game adds up its lights as numbers for the screen, where 0.5 is a fifth of the light of 1. Here every light is as strong as the difference
// it made there: a surface that one light meets straight on looks as in the original, only what lies between that and the shadow is right.
struct sLit {
    vec3 light;                 // to be multiplied with the colour of the surface. 1 = white is white
    vec3 around;                // the part of it that comes from everywhere
    vec3 sun;                   // the same as `light`, but only where no shadow falls
    vec3 shine;                 // to be added
    float faces;                // the sun: 0 not at all to 1
    vec3 lamps;                 // the part of `light` that comes from all lamps
    vec3 lamp;                  // the part of `light` that comes from the lamp whose shadows are known
};

const float PLASTIC = 0.045;    // how much of the light that comes from straight ahead it reflects
const float SKY = 0.5;          // The light from everywhere of 2001 stood for all that is not the sun straight on, also for what it lights up around.
                                // So much of it is left in the shadow and on the far side.
const float DARKEST = 0.45;     // A shadow is at least so much darker than its surroundings. Dino Island has two suns, each brighter than white
const float LEFT_OVER = 0.12;  // so much is left in the darkest shadow. Sandy Bay has no light from everywhere, and a slope that its second sun does not meet was black
const float MOST = 1.5;         // that one light adds, in numbers for the screen. The lamps of the game are endlessly bright at their middle

// ToLinear without powers. It differs by 0.002 at most below 1, and is right to a twentieth up to MOST and a white surrounding.
vec3 ToLight(vec3 seen) { return seen * (seen * (seen * 0.305306011 + 0.682171111) + 0.012522878); }

#define LIGHT(number) Lights(lights).all[number]          // never a copy of all of it, see object.frag

// How a light meets a place of the world: from where, and how strong
bool Meet(uint light, vec3 seen, out vec3 toLight, out float strength)
{
    toLight = -LIGHT(light).direction.xyz;
    strength = 1.0;
    if (LIGHT(light).position.w == 0.0)
        return true;
    toLight = LIGHT(light).position.xyz - seen;
    const float squared = max(dot(toLight, toLight), 0.00000001), most = LIGHT(light).direction.w * LIGHT(light).direction.w;
    if (squared > most)
        return false;
    const float distance = sqrt(squared), far = squared / most, fade = 1.0 - far * far;     // one would see the circle where it ends
    toLight /= distance;
    strength = fade * fade / (distance * LIGHT(light).diffuse.w);
    if (LIGHT(light).position.w == 2.0) {
        const float middle = dot(-toLight, LIGHT(light).direction.xyz);
        if (middle <= LIGHT(light).cone.y)
            return false;
        if (middle <= LIGHT(light).cone.x)
            strength *= pow((middle - LIGHT(light).cone.y) / (LIGHT(light).cone.x - LIGHT(light).cone.y), LIGHT(light).cone.z);
    }
    return true;
}

// How much of the sun gets to a place whose light somebody painted into its vertices: a cave is dark there, its entrance bright.
// Never less than BOUNCED, which stands for the light that comes in from wall to wall: one has to see where one drives.
const float BOUNCED = 0.35;
float GetOpen(uint sun, vec3 painted)
{
    return sun == 0 || sun == 3 ? 1.0 : sun == 2 ? 0.0 : mix(BOUNCED, 1.0, smoothstep(0.0, 0.5, max(painted.r, max(painted.g, painted.b))));
}

// What probes know nobody has to guess from the light that somebody painted. 3 stays: it is the sky.
uint GetSunKind(uint sun) { return probed && sun < 3 ? 0 : sun; }

// What comes from everywhere, in numbers for the screen. It changes slowly, so the vertices are enough.
vec3 GetAround(sObject object, sMaterial surface, vec3 glow, vec3 seen)
{
    vec3 around = glow, toLight;
    float strength;
    for (int i = 0; i < object.numLights && !probed; i++) {
        const uint light = object.firstLight + uint(i);
        if (Meet(light, seen, toLight, strength))
            around += clamp(surface.ambient.rgb * LIGHT(light).ambient.rgb * strength, -MOST, MOST);
    }
    return clamp(around, 0.0, MOST);
}

// How much of the sun reaches a place. `shadow`: 1 = none. In a cave its painted light knows it too, and the shadow is never as dark as outside.
float GetSun(uint sun, float open, float shadow) { return sun == 1 ? max(open * shadow, BOUNCED) : shadow; }

// How much of the light from everywhere gets to a surface that faces that way, see sSkyLight. `open`: under a roof the sky does not count.
vec3 GetSky(vec3 always, vec3 x, vec3 y, vec3 z, vec3 facing, float open)
{
    const float size = length(facing);
    if (size == 0.0)
        return vec3(1.0);
    return mix(vec3(1.0), clamp(always + (x * facing.x + y * facing.y + z * facing.z) / size, 0.2, 2.0), open);
}
#define SKY_LIGHT(from, facing, open) GetSky(from.sky[0], from.sky[1], from.sky[2], from.sky[3], facing, open)

// `sky`: see GetSky. `open`: see GetOpen. `shaded`: the sun throws shadows; then its light is only in `sun`, and `shadow` (GetSun) counts for its shine.
// `lamp`: which one has shadows (cone.w), `lampShadow` how much of its light gets here.
// `painted`: what comes from everywhere is no guess there. `base` counts for metal, `unevenness`: how much the normal changes from this pixel to the next, squared.
sLit GetLight(uint first, int count, vec3 around, vec3 sky, vec3 own, float open, bool shaded, bool painted, float shadow, float lamp, float lampShadow,
              vec3 facing, vec3 seen, vec3 eye,
              vec3 base, float unevenness, float roughness, float metal, bool shiny)
{
    const float reach = length(facing), size = probed ? 1.0 : reach;        // some models are bright or dark because of it
    const vec3 normal = reach > 0.0 ? facing / reach : vec3(0.0);
    const vec3 toEye = normalize(eye - seen);
    sLit lit;
    lit.light = lit.around = ToLight(around);
    lit.sun = lit.shine = lit.lamps = lit.lamp = vec3(0.0);
    lit.faces = 0.0;
    const vec3 everywhere = lit.around;
    float left = 1.0;                           // of the light from everywhere, the rest belongs to the sun
    vec3 toLight;
    float strength;
    for (int i = 0; i < count; i++) {
        const uint light = first + uint(i);
        if (!Meet(light, seen, toLight, strength))
            continue;
        // Of the lights from far away only the brightest is the sun. The others stood for the light of the sky.
        if (probed && LIGHT(light).position.w == 0.0 && LIGHT(light).cone.w != 1.0)
            continue;
        const float towards = dot(normal, toLight);
        const bool isSun = shaded && LIGHT(light).cone.w == 1.0;
        if (isSun && !painted)
            lit.faces = smoothstep(0.0, 0.4, towards);
        if (isSun && !painted && !probed) {
            lit.light -= everywhere * (1.0 - SKY);
            left = SKY;
            lit.sun += everywhere * (1.0 - SKY) * lit.faces;
        }
        if (towards <= 0.0)
            continue;
        if (LIGHT(light).position.w == 0.0 && !isSun)
            strength *= open;
        const bool isLamp = lamp != 0.0 && LIGHT(light).cone.w == lamp;
        if (isLamp)
            strength *= lampShadow;
        const vec3 more = clamp(own * LIGHT(light).diffuse.rgb * strength, -MOST, MOST);
        // The original added its lights as numbers for the screen, where two together are far more than each for itself. With probes light is light.
        const vec3 added = (probed ? ToLight(max(more, 0.0)) : ToLight(max(around + more, 0.0)) - everywhere) * (towards * size);
        if (isSun)
            lit.sun += added;
        else
            lit.light += added;
        if (LIGHT(light).position.w != 0.0)
            lit.lamps += added;
        if (isLamp)
            lit.lamp = added;
        if (shiny) {
            // GGX with the visibility of Smith as Hammon simplified it, and Schlick's Fresnel
            const vec3 between = normalize(toLight + toEye);
            const float a = clamp(roughness * roughness, 0.01, 1.0);
            if (isSun)
                strength *= shadow;
            const float wide = min(a * a + min(2.0 * unevenness, 0.18), 1.0);
            const float nh = max(dot(normal, between), 0.0), nv = max(dot(normal, toEye), 0.001);
            const float bottom = nh * nh * (wide - 1.0) + 1.0;
            const float seenPart = 0.5 / mix(2.0 * towards * nv, towards + nv, sqrt(wide));
            const vec3 least = mix(vec3(PLASTIC), base, metal);
            const float past = 1.0 - max(dot(toEye, between), 0.0), past2 = past * past;
            const vec3 mirrored = least + (1.0 - least) * (past2 * past2 * past);
            lit.shine += ToLight(clamp(LIGHT(light).diffuse.rgb * strength, 0.0, MOST)) * mirrored * (wide / (bottom * bottom) * seenPart * towards);
        }
    }
    lit.light += everywhere * left * (sky - 1.0);
    lit.around *= sky;
    lit.light = max(lit.light, 0.0);            // there are lights that take some away
    return lit;
}

// Light of the sun that went into ice or snow elsewhere and comes out here: most where the surface just turns away from it, and some in every shadow. Red is lost on the way.
const vec3 INSIDE = vec3(0.3, 0.65, 0.9);
const float AROUND = 0.8, ALWAYS = 0.22;        // so far round it gets, and what is left everywhere
vec3 GetThrough(uint first, int count, vec3 facing, float clear)
{
    vec3 through = vec3(0.0);
    if (clear <= 0.0 || dot(facing, facing) == 0.0)
        return through;
    for (int i = 0; i < count; i++) {
        const uint light = first + uint(i);
        if (LIGHT(light).position.w != 0.0)
            continue;
        const float towards = -dot(normalize(facing), LIGHT(light).direction.xyz);
        through += ToLight(clamp(LIGHT(light).diffuse.rgb, 0.0, 1.0)) * (max((towards + AROUND) / (1.0 + AROUND), 0.0) - max(towards, 0.0) + ALWAYS);
    }
    return through * INSIDE * clear;
}

// What is left in the shadow, of all the light there is: together the lights are often far brighter than white, the original cut that off.
// Lamps come on top, the sun's shadow does not make them darker.
vec3 GetDarkUncut(sLit lit)
{
    const vec3 without = lit.light - lit.lamps;
    const vec3 all = clamp(without + lit.sun, 0.0, 1.0);
    vec3 dark = min(clamp(without, 0.0, 1.0), all * mix(1.0, DARKEST, lit.faces));
    if (!probed) {                  // by brightness, so that a shadow that is not too dark keeps its colour
        const vec3 bright = vec3(0.2126, 0.7152, 0.0722);
        dark += all * max(LEFT_OVER - dot(dark, bright) / max(dot(all, bright), 0.0001), 0.0);
    }
    return max(dark + lit.lamps, 0.0);
}
vec3 GetDark(sLit lit) { return min(GetDarkUncut(lit), 1.0); }

// What it is in the shadow of the lamp whose shadows are known.
sLit WithoutLamp(sLit lit)
{
    lit.light -= lit.lamp;
    lit.lamps -= lit.lamp;
    return lit;
}
