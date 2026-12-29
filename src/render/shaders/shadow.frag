#version 460
// Only for what has holes, like leaves and fences.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#include "scene.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
layout(location = 0) in vec2 place;
layout(location = 1) flat in uint material;
#define surface Materials(materials).all[min(material, lastMaterial)]       // see object.frag

void main()
{
    if (texture(sampler2D(pictures[nonuniformEXT(surface.picture)], samplers[nonuniformEXT(surface.pictureSampler)]), place).a < surface.leastAlpha)
        discard;
}
