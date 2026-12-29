#version 460
// What the rays of a camera meet, as a picture: first what is clear, up to the first solid thing, and that. Where there is none, the sky.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_ray_query : require
#define NO_PLACES
#include "scene.glsl"
#include "colour.glsl"
#include "seen.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 2) uniform sampler samplers[9];
#include "hit.glsl"
#include "surfaces.glsl"
layout(location = 0) out vec4 colour;

vec4 Read(uint picture, uint number, sTexel texel)
{
    return textureGrad(sampler2D(pictures[nonuniformEXT(picture)], samplers[nonuniformEXT(number)]), texel.place, texel.right, texel.down);
}

sTriangle GetTriangle(sHit hit)
{
    const sThing thing = Things(things).all[hit.thing];
    const sObject object = Objects(objects).all[GetObject(thing, hit.triangle)];
    return GetTriangle(Points(object.points), object.position, object.world, GetCorners(thing, object.size, hit.triangle));
}

// What a ray from `from` through this pixel sees of it
sMix GetSurface(sHit hit, vec3 from, vec2 here)
{
    const sThing thing = Things(things).all[hit.thing];
    const uint number = GetObject(thing, hit.triangle);
    const sObject object = Objects(objects).all[number];
    const sMaterial surface = Materials(materials).all[object.material];
    Points points = Points(object.points);
    const uvec3 corners = GetCorners(thing, object.size, hit.triangle);
    const sTriangle triangle = GetTriangle(points, object.position, object.world, corners);
    const vec3 parts = vec3(1.0 - hit.at.x - hit.at.y, hit.at);
    const sTexel texel = GetTexel(points, object.place, corners, triangle, hit.at, from, GetWay(here + vec2(1.0, 0.0)), GetWay(here + vec2(0.0, 1.0)));
    vec3 facing = vec3(0.0);
    if (shown == 2 && object.normal != NOTHING) {
        const vec3 normal = mat3(GetVector(points, corners.x + object.normal), GetVector(points, corners.y + object.normal), GetVector(points, corners.z + object.normal)) * parts;
        const mat3 turn = mat3(object.world), across = mat3(cross(turn[1], turn[2]), cross(turn[2], turn[0]), cross(turn[0], turn[1]));     // as in object.vert
        const float large = dot(turn[0], across[0]);
        facing = across * normal / (large == 0.0 ? 1.0 : large);
    }
    vec4 own = vec4(1.0);
    if (object.colour != NOTHING)
        own = mat3x4(GetColour(points, corners.x + object.colour), GetColour(points, corners.y + object.colour), GetColour(points, corners.z + object.colour)) * parts;
    if (surface.numLayers != 0) {
        const vec4 weights = own.bgra;
        vec3 picture = vec3(0.0);
        for (uint i = 0; i < surface.numLayers; i++)
            picture += Read(surface.layers[i], 4, texel).rgb * weights[i];
        return sMix(ShowSurface(picture, facing, NOTHING), vec3(0.0));
    }
    vec4 picture = Read(surface.picture, surface.pictureSampler, texel);
    const float alpha = GetAlpha(surface, object.numLights, picture.a, own.a);
    if (surface.blend != 0 && alpha < surface.leastAlpha)
        return sMix(vec3(0.0), vec3(1.0));
    if (shown == 4 && object.numLights < 0)
        picture.rgb *= ToLinear(own.rgb);
    return GetMix(surface, ShowSurface(picture.rgb, facing, number), alpha);
}

// What is clear on the way, the first one first, MOST at a time: rain and haze are many sheets, one behind the other.
const int MOST = 8, MOST_TIMES = 8;
struct sLayer { float place; sHit hit; };
sLayer layers[MOST];
int numLayers;
void FindLayers(uint kinds, vec3 from, float least, vec3 way, float most, float after)
{
    numLayers = 0;
    rayQueryEXT ray;
    rayQueryInitializeEXT(ray, accelerationStructureEXT(scene), gl_RayFlagsCullBackFacingTrianglesEXT | gl_RayFlagsNoOpaqueEXT, kinds, from, least, way, 1.0e9);
    while (rayQueryProceedEXT(ray)) {
        const sHit hit = sHit(rayQueryGetIntersectionInstanceCustomIndexEXT(ray, false) + rayQueryGetIntersectionGeometryIndexEXT(ray, false),
                              rayQueryGetIntersectionPrimitiveIndexEXT(ray, false), rayQueryGetIntersectionBarycentricsEXT(ray, false));
        const sThing thing = Things(things).all[hit.thing];
        const uint number = GetObject(thing, hit.triangle);
        float place;
        if (kinds == 8) {
            place = -float(number);             // the sky is painted: what comes later lies on top
        } else {
            // The same as the depth on a screen, where what lies on the ground gets a little nearer
            place = 1.0 / rayQueryGetIntersectionTEXT(ray, false) + abs(nearness.x) * Materials(materials).all[Objects(objects).all[number].material].bias;
            if (place * most < 1.0)
                continue;
            place = 1.0 / place;
        }
        if (place <= after || (numLayers == MOST && place >= layers[MOST - 1].place))
            continue;
        int i = min(numLayers, MOST - 1);
        for (; i > 0 && layers[i - 1].place > place; i--)
            layers[i] = layers[i - 1];
        layers[i] = sLayer(place, hit);
        numLayers = min(numLayers + 1, MOST);
    }
}

bool IsClear(sMix all) { return max(all.through.r, max(all.through.g, all.through.b)) > 0.002; }
void AddLayers(inout sMix all, uint kinds, vec3 from, float least, vec3 way, float most, vec2 here)
{
    float after = -1.0e30;
    for (int times = 0; times < MOST_TIMES && IsClear(all); times++) {
        FindLayers(kinds, from, least, way, most, after);
        for (int i = 0; i < numLayers && IsClear(all); i++) {
            const sMix next = GetSurface(layers[i].hit, from, here);
            all.light += all.through * next.light;
            all.through *= next.through;
        }
        if (numLayers < MOST)
            break;
        after = layers[MOST - 1].place;
    }
}

void main()
{
    const uvec2 pixel = uvec2(gl_FragCoord.xy);
    const sHit hit = Hits(hits).all[pixel.y * width + pixel.x];
    const vec2 here = vec2(ivec2(pixel) - corner);
    const vec3 way = GetWay(here);
    sMix all = sMix(vec3(0.0), vec3(1.0));
    if (shown == 4)
        AddLayers(all, 4 | flats, eye, 1.0 / nearness.y, way, hit.thing == NOTHING ? 1.0e9 : GetDistance(GetTriangle(hit), eye, way), here);
    if (hit.thing != NOTHING) {
        all.light += all.through * GetSurface(hit, eye, here).light;
    } else {
        AddLayers(all, 8, vec3(0.0), 0.0, way, 1.0e9, here);
    }
    colour = vec4(all.light, 1.0);
}
