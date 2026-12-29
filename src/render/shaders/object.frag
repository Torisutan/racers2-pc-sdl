#version 460
// Objects of the modern renderer, in linear light. The textures are linear when they are read.
// TERRAIN: 1 for the terrain, whose textures are added up by weight.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#include "scene.glsl"
#include "colour.glsl"
layout(constant_id = 0) const bool holes = false;       // what is more transparent than leastAlpha is left out
layout(constant_id = 1) const bool onScreen = false;    // over the finished picture: with the colours of the original, not linear
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 1) uniform textureCube cubes[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(location = 0) in vec4 shade;
layout(location = 1) in vec3 gloss;
layout(location = 2) in vec2 place;
layout(location = 3) in vec3 secondPlace;
layout(location = 4) flat in uint number;
layout(location = 5) in vec3 facing;
layout(location = 6) in vec3 seen;
#if TERRAIN
layout(location = 7) in vec4 weights;
#endif
layout(location = 0) out vec4 colour;
#include "light.glsl"

// Edges and small bricks would glitter from picture to picture if their shine stayed narrow.
float GetUnevenness()
{
    const vec3 right = dFdx(facing), down = dFdy(facing);
    return 0.25 * (dot(right, right) + dot(down, down));
}

#if TERRAIN
void main()
{
    const sObject object = Objects(objects).all[number];
    sMaterial surface = Materials(materials).all[object.material];
    vec3 strength = shade.rgb;
    if (!onScreen) {
        const vec4 own = mix(surface.diffuse, vec4(1.0), surface.ambient.w);
        const vec3 light = GetLight(object, surface, gloss, own.rgb, facing, seen, vec3(0.0), vec3(0.0), 0.0).light;
        strength = max(1.055 * pow(light, vec3(1.0 / 2.4)) - 0.055, 0.0);       // may be brighter than white, the weights come after it
    }
    vec2 right = dFdx(place), down = dFdy(place);
    vec3 plain = vec3(0.0), all = vec3(0.0);
    for (uint i = 0; i < surface.numLayers; i++) {
        vec3 part = clamp(strength * weights[i], 0.0, 1.0);        // each for itself, so several together may be brighter than 1
        plain += textureGrad(sampler2D(pictures[nonuniformEXT(surface.layers[i])], samplers[4]), place, right, down).rgb * part;
        all += part;
    }
    colour = vec4(plain / max(all, 0.001) * ToLinear(all), 1.0);
}
#else
vec3 FromTexture(vec3 light) { return onScreen ? ToSeen(light) : light; }
vec3 FromVertex(vec3 seen) { return onScreen ? seen : ToLinear(seen); }

void main()
{
    const sObject object = Objects(objects).all[number];
    sMaterial surface = Materials(materials).all[object.material];
    const float unevenness = GetUnevenness();
    vec4 light = vec4(FromVertex(shade.rgb), shade.a);
    vec4 plain = texture(sampler2D(pictures[nonuniformEXT(surface.picture)], samplers[nonuniformEXT(surface.pictureSampler)]), place);
    // Both outside of any condition, as they need to know how the places change from pixel to pixel.
    vec4 flatSecond = texture(sampler2D(pictures[nonuniformEXT(surface.secondIsCube != 0 ? 0 : surface.second)], samplers[nonuniformEXT(surface.secondSampler)]),
                              secondPlace.xy);
    vec4 cubeSecond = texture(samplerCube(cubes[nonuniformEXT(surface.secondIsCube != 0 ? surface.second : 1)], samplers[nonuniformEXT(surface.secondSampler)]),
                              secondPlace);
    vec4 around = surface.secondIsCube != 0 ? cubeSecond : flatSecond;
    plain.rgb = FromTexture(plain.rgb);
    around.rgb = FromTexture(around.rgb);
    vec3 shine = vec3(0.0);
    if (!onScreen && object.numLights >= 0) {
        const vec4 own = mix(surface.diffuse, shade, surface.ambient.w);
        const sLit lit = GetLight(object, surface, gloss, own.rgb, facing, seen,
                                  Cameras(cameras).all[object.camera].eye, plain.rgb, unevenness);
        // What metal mirrors from everywhere is what it gets from everywhere, as long as nothing else is known.
        // Together the lights are often far brighter than white. The original cut that off, and without it red turns pink.
        light = vec4(clamp(mix(lit.light, lit.around, surface.metal), 0.0, 1.0), clamp(own.a, 0.0, 1.0));
        shine = lit.shine;
    }
    if (surface.shines < 0.0)
        light.rgb *= 1.0 - surface.shines;
    else
        light.rgb += surface.shines;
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
    if (onScreen)
        colour.rgb += gloss;
    else
        colour.rgb += surface.glossy == 2 ? shine / max(colour.a, 0.05) : shine;
    if (!onScreen && surface.darkens != 0) {
        // Black with an alpha of 0.5 leaves half of the numbers of the picture behind it, but only a fifth of its light.
        float dark = 1.0 - ToLinear(vec3(1.0 - clamp(colour.a, 0.0, 1.0))).r;
        float own = surface.darkens == 2 ? 0.0 : ToSeen(vec3(max(colour.r, max(colour.g, colour.b)))).r;
        colour.a = mix(dark, colour.a, own);
    }
}
#endif
