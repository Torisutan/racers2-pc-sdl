// Rough mirrors: GGX with the shadowing of Smith, as metal and as the clear layer over what is matt. No light is lost or made (Test: "/furnace").
#include "energy.glsl"

// How much of the light it sends back if each part of it mirrors all, x, and what comes on top at a flat angle, y. `up`: cosine of the angle it is seen at
vec2 GetEnergy(float roughness, float up)
{
    const vec2 at = vec2(sqrt(clamp(up, 0.0, 1.0)), clamp(roughness, 0.0, 1.0)) * float(ENERGY_SIZE - 1);
    const ivec2 first = min(ivec2(at), ENERGY_SIZE - 2);
    const vec2 part = at - vec2(first);
    const int number = first.y * ENERGY_SIZE + first.x;
    return mix(mix(ENERGY[number], ENERGY[number + 1], part.x), mix(ENERGY[number + ENERGY_SIZE], ENERGY[number + ENERGY_SIZE + 1], part.x), part.y);
}

struct sMirror {
    vec3  straight;             // how much it mirrors straight ahead
    float roughness;
    vec3  more;                 // so many times, for what bounces in it more than once. Turquin: "Practical multiple scattering compensation", 2019
    vec3  all;                  // so much of all the light it sends back to where it is seen from
};
sMirror GetMirror(vec3 straight, float roughness, float up)
{
    const vec2 energy = GetEnergy(roughness, up);
    const vec3 more = 1.0 + straight * (1.0 / max(energy.x + energy.y, 0.01) - 1.0);
    return sMirror(straight, roughness, more, clamp((straight * energy.x + energy.y) * more, 0.0, 1.0));
}

vec3 GetFresnel(vec3 straight, float to)
{
    const float past = 1.0 - clamp(to, 0.0, 1.0), past2 = past * past;
    return straight + (1.0 - straight) * (past2 * past2 * past);
}
float GetWidth(float roughness) { return max(roughness * roughness, 1.0e-4); }
float GetSmith(float a, float up) { return sqrt(a * a + (1.0 - a * a) * up * up); }

// Of light from one direction, as a part of what a white matt thing gets that faces it.
vec3 GetShine(sMirror mirror, vec3 normal, vec3 toEye, vec3 toLight)
{
    const float up = dot(normal, toEye), lit = dot(normal, toLight);
    if (up <= 0.0 || lit <= 0.0)
        return vec3(0.0);
    const float a = GetWidth(mirror.roughness);
    const vec3 between = normalize(toEye + toLight);
    const vec3 beside = cross(normal, between);         // 1 - cosine squared, but exact for small angles
    const float cosine = dot(normal, between), bottom = dot(beside, beside) + cosine * cosine * a * a;
    const float seen = 0.5 / (lit * GetSmith(a, up) + up * GetSmith(a, lit));
    return GetFresnel(mirror.straight, dot(toEye, between)) * mirror.more * (a * a / (bottom * bottom) * seen * lit);
}

// A direction by chance, the more likely the more light comes from there. The light from there counts `part` times. `part` 0 = there is none.
// Dupuy, Benyoub: "Sampling Visible GGX Normals with Spherical Caps", 2023
vec3 Mirror(sMirror mirror, vec3 normal, vec3 toEye, vec2 by, out vec3 part)
{
    const float a = GetWidth(mirror.roughness);
    const float turn = normal.z < 0.0 ? -1.0 : 1.0, c = -1.0 / (turn + normal.z), d = normal.x * normal.y * c;
    const mat3 frame = mat3(vec3(1.0 + turn * normal.x * normal.x * c, turn * d, -turn * normal.x), vec3(d, turn + normal.y * normal.y * c, -normal.y), normal);
    const vec3 eye = toEye * frame, wide = normalize(vec3(eye.xy * a, eye.z));
    const float round = 6.28318530718 * by.x, high = (1.0 - by.y) * (1.0 + wide.z) - wide.z, flatPart = sqrt(max(1.0 - high * high, 0.0));
    const vec3 cap = vec3(flatPart * cos(round), flatPart * sin(round), high) + wide;
    const vec3 between = normalize(vec3(cap.xy * a, cap.z));
    const float to = dot(eye, between);
    const vec3 way = 2.0 * to * between - eye;
    part = vec3(0.0);
    if (way.z > 0.0 && eye.z > 0.0) {
        const float seen = GetSmith(a, eye.z), lit = GetSmith(a, way.z);
        part = GetFresnel(mirror.straight, to) * mirror.more * (way.z * (eye.z + seen) / (way.z * seen + eye.z * lit));
    }
    return frame * way;
}
