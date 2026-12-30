#version 450
// "/bumps": models and terrain with bumps from the brightness of their textures, like bump.glsl of the modern renderer, but with the light and the
// colours of 2001. The same is in OpenGLRenderer.cpp. TERRAIN: 1 for the terrain. All in the space of the camera, the eye is at 0.
layout(constant_id = 0) const bool holes = false;
layout(constant_id = 1) const int layers = 1;           // of the terrain
layout(set = 0, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 0) uniform sampler2D picture1;        // of a model: its normal map
layout(set = 3, binding = 0) uniform sampler2D picture2;
layout(set = 4, binding = 0) uniform sampler2D picture3;
layout(push_constant) uniform Limit {
    layout(offset = 64) float leastAlpha;
};
layout(set = 2, binding = 0) uniform Values {           // see sModelBlock
    mat4 toCamera;
    mat4 relief;                                        // 0: how high the bumps of each layer are; 1: x = there is a normal map
};
layout(location = 0) in vec4 shade;                     // without the sun, may be brighter than white
layout(location = 1) in vec3 gloss;
layout(location = 2) in vec2 place;
layout(location = 3) in vec4 weights;
layout(location = 4) in vec3 sunlit;                    // what the sun would add if it stood straight above
layout(location = 5) in vec3 across;
layout(location = 6) in vec3 there;
layout(location = 7) flat in vec3 toSun;
layout(location = 0) out vec4 colour;

const float HIGH = 10.0, DEEP = 10.0, FURTHEST = 6.0;   // see bump.glsl

float GetHeight(sampler2D from, vec2 at, vec2 right, vec2 down) { return dot(textureGrad(from, at, right, down).rgb, vec3(0.2126, 0.7152, 0.0722)); }

float GetGround(vec2 at, vec2 right, vec2 down)
{
#if TERRAIN
    vec4 high = relief[0] * weights;
    float sum = 0.0;
    if (high.x > 0.0)
        sum += GetHeight(picture, at, right, down) * high.x;
    if (layers > 1 && high.y > 0.0)
        sum += GetHeight(picture1, at, right, down) * high.y;
    if (layers > 2 && high.z > 0.0)
        sum += GetHeight(picture2, at, right, down) * high.z;
    if (layers > 3 && high.w > 0.0)
        sum += GetHeight(picture3, at, right, down) * high.w;
    return sum;
#else
    return GetHeight(picture, at, right, down) * relief[0].x;
#endif
}

void main()
{
    vec2 right = dFdx(place), down = dFdy(place), at = place, size = vec2(textureSize(picture, 0));
    vec3 x = dFdx(there), y = dFdy(there);
    float away = max(length(right * size), length(down * size)), fade = clamp(1.5 - away * 0.4, 0.0, 1.0), strong = length(across);
    vec3 normal = strong > 0.0 ? across / strong : vec3(0.0);
    if (fade > 0.0 && strong > 0.0) {
        // Where the texture goes on the surface, see FindLie in bump.glsl
        vec3 off = normalize(cross(x, y) + vec3(0.0, 1.0e-12, 0.0));
        if (dot(off, there) > 0.0)
            off = -off;
        vec3 a = cross(y, off), b = cross(off, x);
        float whole = dot(x, a);
        whole = abs(whole) < 1.0e-12 ? 1.0e-12 : whole;
        vec3 u = (a * right.x + b * down.x) / whole, v = (a * right.y + b * down.y) / whole;
        u /= max(length(u), 1.0e-8);
        v /= max(length(v), 1.0e-8);

        float wide = max(4.0 / max(away, 0.001), 1.0);
        float higher = GetGround(place, right * wide, down * wide) - GetGround(place, vec2(1.0, 0.0), vec2(0.0, 1.0));
        vec3 toEye = -normalize(there);
        vec2 way = vec2(dot(u, toEye), dot(v, toEye)) / max(dot(off, toEye), 0.3) * (higher * DEEP);
        at -= way * min(1.0, FURTHEST / max(length(way), 1.0e-6)) / size * fade;

        vec2 slope;
#if !TERRAIN
        if (relief[1].x != 0.0) {
            vec3 n = textureGrad(picture1, at, right, down).rgb * 2.0 - 1.0;
            slope = vec2(n.x, -n.y) / max(n.z, 0.2) * 0.4;
        } else
#endif
        {
            float apart = max(away, 1.0), here = GetGround(at, right, down);
            slope = vec2(GetGround(at + vec2(apart / size.x, 0.0), right, down) - here, GetGround(at + vec2(0.0, apart / size.y), right, down) - here) / apart * HIGH;
        }
        normal = normalize(normal - (u * slope.x + v * slope.y) * fade);
    }
    vec3 light = shade.rgb + sunlit * (max(dot(normal, toSun), 0.0) * strong);
#if TERRAIN
    colour = vec4(textureGrad(picture, at, right, down).rgb * clamp(light * weights.x, 0.0, 1.0), 1.0);
    if (layers > 1)
        colour.rgb += textureGrad(picture1, at, right, down).rgb * clamp(light * weights.y, 0.0, 1.0);
    if (layers > 2)
        colour.rgb += textureGrad(picture2, at, right, down).rgb * clamp(light * weights.z, 0.0, 1.0);
    if (layers > 3)
        colour.rgb += textureGrad(picture3, at, right, down).rgb * clamp(light * weights.w, 0.0, 1.0);
#else
    colour = textureGrad(picture, at, right, down) * vec4(clamp(light, 0.0, 1.0), shade.a);
    if (holes && colour.a < leastAlpha)
        discard;
    colour.rgb += gloss;
#endif
}
