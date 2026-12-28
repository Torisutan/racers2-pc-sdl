// Between light and what a screen gets (sRGB).
vec3 ToLinear(vec3 seen)
{
    return mix(pow((seen + 0.055) / 1.055, vec3(2.4)), seen / 12.92, lessThanEqual(seen, vec3(0.04045)));
}

vec3 ToSeen(vec3 light)
{
    light = clamp(light, 0.0, 1.0);
    return mix(1.055 * pow(light, vec3(1.0 / 2.4)) - 0.055, light * 12.92, lessThanEqual(light, vec3(0.0031308)));
}
