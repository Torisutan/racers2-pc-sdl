#version 460
// Objects of the modern renderer, with the old materials in linear light. The textures are linear when they are read.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#include "scene.glsl"
layout(constant_id = 0) const bool holes = false;       // what is more transparent than leastAlpha is left out
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 1) uniform textureCube cubes[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(location = 0) in vec4 shade;
layout(location = 1) in vec3 gloss;
layout(location = 2) in vec2 place;
layout(location = 3) in vec3 secondPlace;
layout(location = 4) flat in uint material;
layout(location = 0) out vec4 colour;

vec3 ToLinear(vec3 seen)
{
    return mix(pow((seen + 0.055) / 1.055, vec3(2.4)), seen / 12.92, lessThanEqual(seen, vec3(0.04045)));
}

void main()
{
    sMaterial surface = Materials(materials).all[material];
    vec4 light = vec4(ToLinear(shade.rgb), shade.a);
    vec4 plain = texture(sampler2D(pictures[nonuniformEXT(surface.picture)], samplers[nonuniformEXT(surface.pictureSampler)]), place);
    // Both outside of any condition, as they need to know how the places change from pixel to pixel.
    vec4 flatSecond = texture(sampler2D(pictures[nonuniformEXT(surface.secondIsCube != 0 ? 0 : surface.second)], samplers[nonuniformEXT(surface.secondSampler)]),
                              secondPlace.xy);
    vec4 cubeSecond = texture(samplerCube(cubes[nonuniformEXT(surface.secondIsCube != 0 ? surface.second : 1)], samplers[nonuniformEXT(surface.secondSampler)]),
                              secondPlace);
    vec4 around = surface.secondIsCube != 0 ? cubeSecond : flatSecond;
    switch (surface.combine) {
    case 0:
        colour = plain * light;
        break;
    case 1:
        colour = vec4(plain.rgb * light.rgb, plain.a);
        break;
    case 3:
        colour = around * light;
        break;
    case 4:
        colour = vec4(around.rgb + around.a * plain.rgb * light.rgb, plain.a);
        break;
    case 5:
        colour = vec4(mix(plain.rgb * light.rgb, around.rgb, light.a), surface.alpha);
        break;
    default:
        colour = plain;
        break;
    }
    if (holes && colour.a < surface.leastAlpha)
        discard;
    colour.rgb += ToLinear(gloss);
}
