// Between light and what a screen gets (sRGB).
vec3 ToLinear(vec3 seen)
{
    return mix(pow((seen + 0.055) / 1.055, vec3(2.4)), seen / 12.92, lessThanEqual(seen, vec3(0.04045)));
}

// The same curve goes on above 1, for screens that show more than white (HDR).
vec3 ToSeenBeyond(vec3 light)
{
    return mix(1.055 * pow(light, vec3(1.0 / 2.4)) - 0.055, light * 12.92, lessThanEqual(light, vec3(0.0031308)));
}

vec3 ToSeen(vec3 light) { return ToSeenBeyond(clamp(light, 0.0, 1.0)); }
