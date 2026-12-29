#version 460
// What the first rays have met, as a picture. Where that is nothing, what was drawn before stays: the sky.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#define NO_PLACES
#include "scene.glsl"
#include "seen.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
#include "hit.glsl"
#include "surfaces.glsl"
layout(location = 0) out vec4 colour;

vec3 Read(uint picture, uint number, sTexel texel)
{
    return textureGrad(sampler2D(pictures[nonuniformEXT(picture)], samplers[nonuniformEXT(number)]), texel.place, texel.right, texel.down).rgb;
}

void main()
{
    const uvec2 pixel = uvec2(gl_FragCoord.xy);
    const sHit hit = Hits(hits).all[pixel.y * width + pixel.x];
    if (hit.thing == NOTHING)
        discard;
    const sThing thing = Things(things).all[hit.thing];
    const sObject object = Objects(objects).all[thing.object];
    const sMaterial surface = Materials(materials).all[object.material];
    Points points = Points(object.points);
    const uvec3 corners = GetCorners(thing, object.size, hit.triangle);
    const sTriangle triangle = GetTriangle(points, object.position, object.world, corners);
    const vec3 parts = vec3(1.0 - hit.at.x - hit.at.y, hit.at);
    const vec2 here = vec2(ivec2(pixel) - corner);
    const sTexel texel = GetTexel(points, object.place, corners, triangle, hit.at, eye, GetWay(here + vec2(1.0, 0.0)), GetWay(here + vec2(0.0, 1.0)));
    vec3 normal = vec3(0.0);
    if (object.normal != NOTHING)
        normal = mat3(GetVector(points, corners.x + object.normal), GetVector(points, corners.y + object.normal), GetVector(points, corners.z + object.normal)) * parts;
    const mat3 turn = mat3(object.world), across = mat3(cross(turn[1], turn[2]), cross(turn[2], turn[0]), cross(turn[0], turn[1]));     // as in object.vert
    const float large = dot(turn[0], across[0]);
    const vec3 facing = across * normal / (large == 0.0 ? 1.0 : large);
    vec3 picture = vec3(0.0);
    if (surface.numLayers == 0) {
        picture = Read(surface.picture, surface.pictureSampler, texel);
    } else {
        const vec4 weights = (mat3x4(GetColour(points, corners.x + object.colour), GetColour(points, corners.y + object.colour), GetColour(points, corners.z + object.colour)) * parts).bgra;
        for (uint i = 0; i < surface.numLayers; i++)
            picture += Read(surface.layers[i], 4, texel) * weights[i];
    }
    colour = vec4(ShowSurface(picture, facing, surface.numLayers == 0 ? thing.object : NOTHING), 1.0);
}
