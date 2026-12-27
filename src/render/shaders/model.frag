#version 450
// SECOND: 1 with a second texture, 2 with one that is a cube.
layout(constant_id = 0) const bool holes = false;       // what is more transparent than leastAlpha is left out
layout(constant_id = 1) const int combine = 0;          // eTextureCombine
layout(set = 0, binding = 0) uniform sampler2D picture;
#if SECOND == 1
layout(set = 1, binding = 0) uniform sampler2D second;
#elif SECOND == 2
layout(set = 1, binding = 0) uniform samplerCube second;
#endif
layout(push_constant) uniform Limit {
    layout(offset = 64) float leastAlpha;
};
layout(set = 2, binding = 0) uniform Values {           // see sModelBlock
    mat4 toCamera;
    mat4 secondTransform;
    mat3 turnNormal;
    vec4 material[4];
    float materialAlpha;
    int numLights;
};
layout(location = 0) in vec4 shade;
layout(location = 1) in vec3 gloss;
layout(location = 2) in vec2 place;
#if SECOND
layout(location = 3) in vec3 secondPlace;
#endif
layout(location = 0) out vec4 colour;
void main()
{
    vec4 plain = texture(picture, place);
#if SECOND == 1
    vec4 around = texture(second, secondPlace.xy);
#elif SECOND == 2
    vec4 around = texture(second, secondPlace);
#endif
    if (combine == 0)
        colour = plain * shade;
    else if (combine == 1)
        colour = vec4(plain.rgb * shade.rgb, plain.a);
#if SECOND
    else if (combine == 2)
        colour = plain;
    else if (combine == 3)
        colour = around * shade;
    else if (combine == 4)
        colour = vec4(clamp(around.rgb + around.a * plain.rgb * shade.rgb, 0.0, 1.0), plain.a);
    else
        colour = vec4(mix(plain.rgb * shade.rgb, around.rgb, shade.a), materialAlpha);
#else
    else
        colour = plain;
#endif
    if (holes && colour.a < leastAlpha)
        discard;
    colour.rgb += gloss;
}
