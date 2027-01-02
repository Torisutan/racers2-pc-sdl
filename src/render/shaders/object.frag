#version 460
// Objects of the modern renderer, in linear light. The textures are linear when they are read.
// TERRAIN: 1 for the terrain, whose textures are added up by weight. RAYS: 1 = what mirrors may follow rays, for cards that can.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#if RAYS
#extension GL_EXT_ray_query : require
#endif
#include "slots.glsl"
#include "scene.glsl"
#include "colour.glsl"
layout(constant_id = 0) const bool holes = false;       // what is more transparent than leastAlpha is left out
layout(constant_id = 1) const bool onScreen = false;    // over the finished picture: with the colours of the original, not linear
layout(constant_id = 2) const bool shines = false;      // it has highlights, and gets its light here
// The lamp whose shadows are known reaches it. A small graphics chip gets much slower from code alone that never runs.
layout(constant_id = 4) const bool byLamp = false;
// Pictures of many moments show more than one does, so the textures may be finer than for one: so many of their sizes
layout(constant_id = 6) const float finer = 0.0;
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(set = 0, binding = 1) uniform textureCube cubes[];
layout(set = 0, binding = 2) uniform sampler samplers[NUM_SAMPLERS];
layout(location = 0) in vec4 shade;
layout(location = 1) in vec3 gloss;
layout(location = 2) in vec2 place;
layout(location = 3) in vec3 secondPlace;
layout(location = 4) flat in uint number;
layout(location = 8) flat in uint material;
layout(location = 9) flat in uint isLit;
layout(location = 5) in vec3 facing;
layout(location = 6) in vec3 seen;
layout(location = 10) in float open;
layout(location = 11) in vec3 sun;
layout(location = 12) in vec4 lamp;
layout(location = 13) in vec4 haze;
#if TERRAIN
layout(location = 7) in vec4 weights;
#endif
#if BOUND               // the same for the whole object: the direction to the sun, and the light of the sky (sSkyLight)
layout(location = 14) flat in vec3 toSun;
layout(location = 15) flat in vec3 skyAlways;
layout(location = 16) flat in vec3 skyX;
layout(location = 17) flat in vec3 skyY;
layout(location = 18) flat in vec3 skyZ;
#endif
layout(location = 0) out vec4 colour;
// `what` for each layer `i`. Written out, each of them always reads the same texture, instead of choosing one of four every time.
#if BOUND
#define EACH_LAYER(what) { const uint i = 0; if (i < surface.numLayers) { what } } { const uint i = 1; if (i < surface.numLayers) { what } } \
                         { const uint i = 2; if (i < surface.numLayers) { what } } { const uint i = 3; if (i < surface.numLayers) { what } }
#else
#define EACH_LAYER(what) for (uint i = 0; i < surface.numLayers; i++) { what }
#endif
#if BOUND && TERRAIN    // the layers are in the first slots. Not every graphics card for Metal can take one of them by a number that changes, so each has its own line
vec4 PictureAt(uint slot, vec2 at, vec2 right, vec2 down)
{
    return slot == 0 ? textureGrad(sampler2D(pictures[0], samplers[4]), at, right, down) : slot == 1 ? textureGrad(sampler2D(pictures[1], samplers[4]), at, right, down) :
           slot == 2 ? textureGrad(sampler2D(pictures[2], samplers[4]), at, right, down) : textureGrad(sampler2D(pictures[3], samplers[4]), at, right, down);
}
#define LAYER_0 0
#define LAYER(i) i
#define ColourOf(i, at, right, down) (bumps < 2 ? vec4(layerColours[i], 1.0) : PictureAt(i, at, right, down))
#define LayerAt(i, at, right, down) PictureAt(i, at, right, down)
#define BumpAt(picture, way, at, right, down) PictureAt(picture, at, right, down)
#elif BOUND             // the texture of a model, or its bumps
vec4 PictureAt(uint slot, vec2 at, vec2 right, vec2 down)
{
    return slot == 2 ? textureGrad(sampler2D(pictures[2], samplers[9]), at, right, down) : textureGrad(sampler2D(pictures[0], samplers[9]), at, right, down);
}
#define SizeOf(picture, way) (picture == 2 ? textureSize(sampler2D(pictures[2], samplers[9]), 0) : textureSize(sampler2D(pictures[0], samplers[9]), 0))
#define BumpAt(picture, way, at, right, down) PictureAt(picture, at, right, down)
#else
#define SizeOf(picture, way) textureSize(sampler2D(pictures[nonuniformEXT(picture)], samplers[nonuniformEXT(way)]), 0)
#define LAYER_0 nonuniformEXT(surface.layers[0])
#define LAYER(i) surface.layers[i]
#define ColourOf(i, at, right, down) LayerAt(i, at, right, down)
#define LayerAt(i, at, right, down) textureGrad(sampler2D(pictures[nonuniformEXT(surface.layers[i])], samplers[4]), at, right, down)
#define BumpAt(picture, way, at, right, down) textureGrad(sampler2D(pictures[nonuniformEXT(picture)], samplers[nonuniformEXT(way)]), at, right, down)
#endif
#include "light.glsl"
#include "shadow.glsl"
#include "surfaces.glsl"
layout(constant_id = 9) const bool mirrors = false;     // its surroundings (reflect.glsl)
#if RAYS
uvec2 scene, things;            // of the camera, for these two
#include "hit.glsl"
#include "solid.glsl"
#endif
// Never a copy of all of it: a small graphics chip really reads everything then, for each pixel.
// The numbers come from the vertex shader. A busy card of AMD's newest kind now and then reads something else there, left over from another triangle
// (Mesa's has_attr_ring_wait_bug says how that happens on the kind before it). That may cost a pixel, but never the card.
#define surface Materials(materials).all[min(material, lastMaterial)]
#define object Objects(objects).all[min(number, lastObject)]
#define camera Cameras(cameras).all[object.camera]

// Edges and small bricks would glitter from picture to picture if their shine stayed narrow.
float GetUnevenness()
{
    const vec3 right = dFdx(facing), down = dFdy(facing);
    return 0.25 * (dot(right, right) + dot(down, down));
}

float GetShadow()
{
    if (camera.numTiles == 0)
        return 1.0;
    const vec3 normal = normalize(facing + vec3(0.0, 0.00001, 0.0));
#if TERRAIN
    // Far away the ground is drawn with fewer points than what throws its shadow, and may lie below that.
    const vec3 place = seen + normal * max(distance(seen, camera.eye) - 30.0, 0.0) * 0.03;
#else
    const vec3 place = seen;
#endif
    return GetSunShadow(camera.firstTile, camera.numTiles, camera.shadowMap, place, normal);
}

float GetLamp()
{
    return !byLamp ? 1.0 : GetLampShadow(camera.lampTile, camera.shadowMap, seen, normalize(facing + vec3(0.0, 0.00001, 0.0)));
}

layout(constant_id = 5) const bool hasOcclusion = true;
layout(constant_id = 7) const bool hasBounces = false;
float depthSlope;       // of this pixel to the next. From the start of main: behind a condition a derivative is undefined, and the driver of the Iris Xe hangs there
// How much of the light from everywhere gets here, and the light from what is close by, see occlusion.frag. Of the four nearest places in the small picture only those count that are as far
// away. If none is, this is something that is not in it, like smoke.
vec4 GetFree()
{
    if (!hasOcclusion || onScreen || camera.occlusion == NOTHING)
        return vec4(1.0, 0.0, 0.0, 0.0);
    const vec2 nearness = camera.nearness, at = gl_FragCoord.xy * 0.5 - 0.5, corner = floor(at), part = at - corner;
    const float here = nearness.x * gl_FragCoord.z + nearness.y, slope = abs(nearness.x) * depthSlope;
    const vec2 place = (corner + 1.0) / vec2(textureSize(sampler2D(pictures[SLOT(camera.solid, 6)], samplers[0]), 0));
    const vec4 free = textureGather(sampler2D(pictures[SLOT(camera.occlusion, 7)], samplers[0]), place);
    const vec4 there = textureGather(sampler2D(pictures[SLOT(camera.solid, 6)], samplers[0]), place) * nearness.x + nearness.y;
    const vec4 near = vec4((1.0 - part.x) * part.y, part.x * part.y, part.x * (1.0 - part.y), (1.0 - part.x) * (1.0 - part.y));
    const vec4 weights = near * max(1.0 - abs(there - here) / (abs(here) * 0.02 + slope * 3.0), 0.0);
    const float all = dot(weights, vec4(1.0)) + 0.001;
    vec3 light = vec3(0.0);
    if (hasBounces)
        light = vec3(dot(textureGather(sampler2D(pictures[SLOT(camera.occlusion, 7)], samplers[0]), place, 1), weights), dot(textureGather(sampler2D(pictures[SLOT(camera.occlusion, 7)], samplers[0]), place, 2), weights),
                     dot(textureGather(sampler2D(pictures[SLOT(camera.occlusion, 7)], samplers[0]), place, 3), weights));
    return vec4(dot(free, weights) + 0.001, light) / all;
}

// Without the light of the last picture: what is close by throws light back, most likely in the same colour: a corner of a red house is a deep red, no grey. For a colour in linear light
// (Jimenez, Wu, Pesce, Jarabo: "Practical Realtime Strategies for Accurate Indirect Occlusion", 2016).
vec3 GetBounced(float free, vec3 own)
{
    if (hasBounces)
        return vec3(free);
    return max(vec3(free), ((free * (2.0404 * own - 0.3324) + (0.6417 - 4.7951 * own)) * free + (2.7552 * own + 0.6903)) * free);
}

#include "probes.glsl"
sProbeLight around_ = sProbeLight(vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), 0.0);      // what GetEverywhere has read, for reflect.glsl

// From the picture of half the size: of the four nearest places those that are as far away, as in GetFree, or the one that comes closest to that. What is not in that picture, like leaves with
// holes, may have nothing there that is as far away: then it reads the probes itself.
sProbeLight GetHalved(vec3 normal, vec3 toEye)
{
    const vec2 nearness = camera.nearness, at = gl_FragCoord.xy * 0.5 - 0.5, corner = floor(at), part = at - corner;
    const float here = nearness.x * gl_FragCoord.z + nearness.y, slope = abs(nearness.x) * depthSlope;
    const ivec2 size = textureSize(sampler2D(pictures[SLOT(camera.solid, 6)], samplers[0]), 0);
    const vec4 there = textureGather(sampler2D(pictures[SLOT(camera.solid, 6)], samplers[0]), (corner + 1.0) / vec2(size)) * nearness.x + nearness.y, away = abs(there - here);
    const vec4 near = vec4((1.0 - part.x) * part.y, part.x * part.y, part.x * (1.0 - part.y), (1.0 - part.x) * (1.0 - part.y));
    const float least = min(min(away.x, away.y), min(away.z, away.w)), limit = abs(here) * 0.02 + slope * 3.0;
    if (halved == 1 && least > limit)
        return ReadProbes(camera.probes, seen, normal, toEye);
    vec4 weights = near * max(1.0 - away / limit, 0.0);
    weights += vec4(equal(away, vec4(least))) * 0.001;
    if (oneHalved) {
        const float most = max(max(weights.x, weights.y), max(weights.z, weights.w));
        const ivec2 side = weights.x == most ? ivec2(0, 1) : weights.y == most ? ivec2(1, 1) : weights.z == most ? ivec2(1, 0) : ivec2(0, 0), pixel = clamp(ivec2(corner) + side, ivec2(0), size - 1);
        return Unpack(ProbeLights(camera.probeLights).all[pixel.y * size.x + pixel.x]);
    }
    weights /= dot(weights, vec4(1.0));
    sProbeLight light = sProbeLight(vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), 0.0);
    const ivec2 sides[4] = ivec2[](ivec2(0, 1), ivec2(1, 1), ivec2(1, 0), ivec2(0, 0));
    for (int i = 0; i < 4; i++) {
        const ivec2 pixel = clamp(ivec2(corner) + sides[i], ivec2(0), size - 1);
        const sProbeLight its = Unpack(ProbeLights(camera.probeLights).all[pixel.y * size.x + pixel.x]);
        light.all += its.all * weights[i];
        light.x += its.x * weights[i];
        light.y += its.y * weights[i];
        light.z += its.z * weights[i];
        light.closed += its.closed * weights[i];
    }
    return light;
}

// The light from everywhere that falls on a surface which faces `normal`
vec3 GetEverywhere(vec3 across, vec3 facing)
{
    const vec3 toEye = normalize(camera.eye - seen);
    const vec3 off = normalize(across * (dot(across, toEye) < 0.0 ? -1.0 : 1.0) + toEye * 1.0e-9);
    const vec3 normal = dot(facing, facing) > 0.0001 ? normalize(facing) * (dot(facing, off) < 0.0 ? -1.0 : 1.0) : off;
#if !BOUND      // who has no addresses has no probes either (see scene.glsl)
    around_ = halved != 0 ? GetHalved(normal, toEye) : ReadProbes(camera.probes, seen, normal, toEye);
#endif
    return GetFrom(around_, normal);
}

#if !TERRAIN
#include "shape.glsl"
#endif
#include "reflect.glsl"
#include "ice.glsl"
#include "bump.glsl"
#if !TERRAIN
layout(constant_id = 10) const bool water = false;
#endif
#include "water.glsl"
#if !TERRAIN
#include "lava.glsl"
#include "portal.glsl"
#endif
#include "wet.glsl"
#if TERRAIN
#include "traces.glsl"
#endif

#if !TERRAIN
#define viewer Cameras(cameras).all[object.normal]           // for particles, see scene.glsl
// A particle ends where something solid goes through it, and one would see that line. So it gets thinner the closer that is behind it. Places in front of it are those of something else.
float GetThickness()
{
    if (!hasOcclusion || viewer.occlusion == NOTHING)
        return 1.0;
    const vec2 nearness = viewer.nearness, at = gl_FragCoord.xy * 0.5 - 0.5, corner = floor(at), part = at - corner;
    const vec2 place = (corner + 1.0) / vec2(textureSize(sampler2D(pictures[SLOT(viewer.solid, 6)], samplers[0]), 0));
    const vec4 there = textureGather(sampler2D(pictures[SLOT(viewer.solid, 6)], samplers[0]), place) * nearness.x + nearness.y;
    const vec4 behind = 1.0 / max(there, 1.0e-6) - 1.0 / max(nearness.x * gl_FragCoord.z + nearness.y, 1.0e-6);
    const vec4 weights = vec4((1.0 - part.x) * part.y, part.x * part.y, part.x * (1.0 - part.y), (1.0 - part.x) * (1.0 - part.y)) * step(0.0, behind);
    const float all = dot(weights, vec4(1.0));
    return all < 0.001 ? 1.0 : dot(weights, smoothstep(0.0, 1.0, behind / max(open, 1.0e-6))) / all;
}

// Rubber on the road is smoother than the road: it is dark, but shines towards the sun, and far away in the colour of the sky.
vec4 GetMark(vec3 picture)
{
    // The original took this part away from the numbers of the screen.
    const vec3 taken = 1.0 - ToLinear(1.0 - clamp(ToSeen(picture) * shade.rgb, 0.0, 1.0));
    const float dark = dot(taken, vec3(1.0 / 3.0));
    const vec3 across = cross(dFdx(seen), dFdy(seen)), toEye = normalize(camera.eye - seen);
    const vec3 off = normalize(across * (dot(across, toEye) < 0.0 ? -1.0 : 1.0) + vec3(0.0, 1.0e-12, 0.0));
    const float shadow = camera.numTiles == 0 ? 1.0 : GetSunInAir(camera.firstTile, camera.numTiles, camera.shadowMap, seen + off * 0.1);
    const sLit lit = GetLight(object.firstLight, object.numLights, vec3(0.0), vec3(1.0), vec3(0.0), 1.0, camera.numTiles != 0, false, shadow, 0.0, 1.0, off, seen, camera.eye, vec3(0.0), 0.0,
                              surface.roughness, 0.0, true);
    const float past = 1.0 - max(dot(off, toEye), 0.0), past2 = past * past;
    const vec3 sheen = lit.shine + camera.horizon * ((PLASTIC + (1.0 - PLASTIC) * past2 * past2 * past) * (1.0 - surface.roughness) * mix(0.4, 1.0, shadow));
    return vec4(min(sheen, 0.25) * dark, dark) * haze.a;        // never paler than a wet road, or marks on grass look like chalk
}
#endif

// How much of the lamp's light stays away
float GetLampLoss() { return byLamp && max(lamp.r, max(lamp.g, lamp.b)) > 0.004 ? 1.0 - GetLamp() : 0.0; }

#if TERRAIN
void main()
{
    depthSlope = fwidth(gl_FragCoord.z);
    vec2 right = dFdx(place) * exp2(finer), down = dFdy(place) * exp2(finer);
    if (shown != 0) {
        vec3 picture = vec3(0.0);
        EACH_LAYER(picture += LayerAt(i, place, right, down).rgb * weights[i];)
        colour = vec4(ShowSurface(picture, facing, NOTHING), 1.0);
        return;
    }
    vec2 place = place;
    vec4 change = vec4(1.0);
#if BOUND
    vec3 layerColours[4] = vec3[](vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0));        // read once, for the colour and for its height
    if (bumps < 2)
        EACH_LAYER(layerColours[i] = PictureAt(i, place, right, down).rgb;)
#endif
    if (bumps > 0) {
        const vec2 size = vec2(textureSize(sampler2D(pictures[LAYER_0], samplers[4]), 0));
        const sLie lie = FindLie(right, down, size);
        const vec4 heights = weights * surface.heights;
        const float fade = clamp(1.5 - lie.away * 0.4, 0.0, 1.0);       // far away nothing of it is left
        if (fade > 0.0 && dot(heights, vec4(1.0)) > 0.01) {
            if (bumps > 1) {
                float here = 0.0, around = 0.0;
                const float wide = max(4.0 / max(lie.away, 0.001), 1.0);        // only what is large, or it would swim
                EACH_LAYER(
                    if (heights[i] > 0.01) {
                        here += GetHeight(LAYER(i), 4, place, right * wide, down * wide) * heights[i];
                        around += GetHeight(LAYER(i), 4, place, vec2(1.0, 0.0), vec2(0.0, 1.0)) * heights[i];
                    }
                )
                place += Shift(lie, size, here, around) * fade;
            }
            vec2 slope = vec2(0.0);
#if BOUND
            const vec2 wide = max(lie.away, 1.0) / size;
            EACH_LAYER(
                if (heights[i] > 0.01)
                    slope += (vec2(GetHeight(i, 4, place + vec2(wide.x, 0.0), right, down), GetHeight(i, 4, place + vec2(0.0, wide.y), right, down)) -
                              (bumps < 2 ? sqrt(dot(layerColours[i], vec3(0.2126, 0.7152, 0.0722))) : GetHeight(i, 4, place, right, down))) * heights[i];
            )
            slope /= max(lie.away, 1.0);
#else
            EACH_LAYER(
                if (heights[i] > 0.01)
                    slope += GetSlope(LAYER(i), 4, place, right, down, size, lie.away) * heights[i];
            )
#endif
            const vec3 normal = normalize(facing + vec3(0.0, 0.00001, 0.0));
            change = GetChange(normal, Bend(lie, normal, slope * HIGH * fade));
        }
    }
    vec3 trodden = vec3(1.0), wayOfRut = vec3(0.0, 1.0, 0.0);
    vec2 rutShine = vec2(0.0);
    if (camera.traces != NOTHING) {
        const vec3 normal = normalize(facing + vec3(0.0, 0.00001, 0.0));
        vec3 bent = normal;
        if (AddTraces(weights, max(length(dFdx(seen.xz)), length(dFdy(seen.xz))), bent, trodden, rutShine)) {
            change *= GetChange(normal, bent);
            wayOfRut = bent;
        }
    }
    vec3 plain = vec3(0.0), all = vec3(0.0), dark = vec3(0.0);
    vec3 lit = shade.rgb, inShadow = gloss;
    const float loss = GetLampLoss();
    if (loss > 0.0) {
        lit = ToSeen(max(ToLinear(lit) - lamp.rgb * loss, 0.0));
        inShadow = ToSeen(max(ToLinear(inShadow) - lamp.rgb * loss, 0.0));
    }
    EACH_LAYER(
        vec3 part = probed ? vec3(weights[i]) : clamp(lit * weights[i], 0.0, 1.0);      // each for itself, so several together may be brighter than 1
        plain += ColourOf(i, place, right, down).rgb * part;
        all += part;
        dark += clamp(inShadow * weights[i], 0.0, 1.0);
    )
    const vec4 around = GetFree();
    // With probes the ground has a colour, and light falls on it, as in path.glsl. The weights are part of the colour.
    vec3 own = probed ? clamp(plain * ToLinear(clamp(surface.diffuse.rgb, 0.0, 1.0)), 0.0, 1.0) : plain / max(all, 0.001);
    if (iceLooks > 0)
        own = GetIce(own, clamp(dot(weights, step(vec4(0.9), surface.clears)), 0.0, 1.0), seen, dFdx(seen), dFdy(seen), normalize(cross(dFdx(seen), dFdy(seen)) + vec3(0.0, 1.0e-12, 0.0)), normalize(camera.eye - seen));
    own *= trodden;
    float puddle = 0.0;
    const vec3 level = normalize(facing + vec3(0.0, 0.00001, 0.0));
    const float pixel = max(length(dFdx(seen.xz)), length(dFdy(seen.xz)));
    if (wet > 0) {
        puddle = GetPuddle(level);
        own *= mix(SOAKED, SUNK, puddle);
    }
    const vec3 before = ToLinear(probed ? inShadow : dark), more = ToLinear(probed ? lit : all) - before;
    vec3 there = before * GetBounced(around.x, clamp(own, 0.0, 1.0)) + around.yzw;
    if (probed)
        there = before + GetEverywhere(cross(dFdx(seen), dFdy(seen)), facing) * GetBounced(around.x, clamp(own, 0.0, 1.0)) + around.yzw;
    const float shadow = max(more.r, max(more.g, more.b)) > 0.002 ? GetShadow() : 1.0;
    vec3 light = own * (there * change.rgb + more * shadow * change.a);
    if (rutShine.x > 0.001) {           // mud is wet: the sky at its edge, and more of it from the side
        const float past = 1.0 - clamp(dot(wayOfRut, normalize(camera.eye - seen)), 0.0, 1.0);
        light += camera.horizon * ((0.02 + 0.25 * past * past * past * past) * rutShine.x * around.x * mix(0.5, 1.0, shadow));
    }
    light += RUT_GLOW * (rutShine.y * 0.35);
    if (mirrors) {
        const vec3 across = cross(dFdx(seen), dFdy(seen));
        const vec4 smoothParts = weights * vec4(greaterThan(surface.polishes, vec4(0.0)));
        const float smoothPart = dot(smoothParts, vec4(1.0));
        if (smoothPart > 0.02) {
            vec3 part;
            const vec3 mirrored = GetReflected(across, vec3(ICE), 1.0 - dot(smoothParts, surface.polishes) / smoothPart, around.x, there, part);
            light += (mirrored - light * max(part.r, max(part.g, part.b))) * min(smoothPart, 1.0);
        }
    }
    if (wet > 0) {
        float part;
        const vec3 mirrored = GetWetShine(level, puddle, pixel, around.x, there, part);
        light = light * (1.0 - part) + mirrored;
    }
    colour = vec4(light * haze.a + haze.rgb, 1.0);
}
#else
vec3 FromTexture(vec3 light) { return onScreen ? ToSeen(light) : light; }
vec3 FromVertex(vec3 seen) { return onScreen ? seen : ToLinear(seen); }

// A drop, a ring of foam or a cloud of dust (PlaceDrop in object.vert). None of them has a picture.
void DrawDrop()
{
    // Clear shapes, as in a cartoon: a round drop with a bright rim and one highlight, or a lump that glows and gets dark as it cools.
    const float away = length(place), soft = fwidth(away);
    const uint kind = isLit & 15;
    if (kind == 6) {
        const float cover = (1.0 - smoothstep(0.5, 1.0, away)) * 0.3 * (1.0 - lamp.x);
        if (cover <= 0.004)
            discard;
        colour = vec4(haze.rgb, cover);
        return;
    }
    if (kind > 2) {
        if (kind == 7) {
            // Oil: its film is as thick as some waves of light, so its colour changes with the place and with the side one looks from.
            const vec2 on = place / max(away, 0.001);
            const float lumps = 0.82 + 0.13 * on.x * (4.0 * on.x * on.x - 3.0) * (1.0 - 0.6 * on.y);        // of three times the angle
            const float cover = (1.0 - smoothstep(lumps * 0.6, lumps, away)) * 0.45 * (1.0 - abs(2.0 * lamp.x - 1.0));
            if (cover <= 0.004)
                discard;
            const float thick = 2.2 * away + 0.5 * sin(seen.x * 2.1 + sin(seen.z * 1.7)) + 1.6 * abs(normalize(camera.eye - seen).y);
            const vec3 film = 0.5 + 0.5 * cos(6.2831853 * (thick + vec3(0.0, 0.33, 0.67)));
            colour = vec4(film * film * (gloss + sun * 0.5) * haze.a + haze.rgb, cover);
            return;
        }
        // Light of a portal, in the main colour of its picture, as in portal.glsl
        vec3 own = ToLinear(shade.rgb);
#if !BOUND
        if (kind != 5)
            own = textureLod(sampler2D(pictures[nonuniformEXT(isLit >> 4)], samplers[4]), vec2(0.5), 12.0).rgb;
        own /= max(max(own.r, max(own.g, own.b)), 0.01);
        own = own * own * 0.9 + 0.1;
#endif
        float much = 1.0 - smoothstep(0.0, 1.0, away);
        if (kind == 4) {
            const float edge = sqrt(lamp.x) * 0.9, wide = 0.2 * (1.0 - lamp.x) + 0.02;
            much = smoothstep(edge - wide, edge, away) * (1.0 - smoothstep(edge, edge + soft * 2.0 + 0.02, away));
        }
        much *= (1.0 - lamp.x) * smoothstep(0.0, 0.1, lamp.x);
        if (much <= 0.004)
            discard;
        colour = vec4((own * 2.5 + 0.6 * much) * haze.a + haze.rgb, much);
        return;
    }
    if (kind == 2) {
        // Dust: a little cloud with a lumpy edge, brighter above.
        const vec2 on = place / max(away, 0.001), three = on * (4.0 * on * on - 3.0) * vec2(1.0, -1.0);      // of three times the angle
        const float lumps = 0.8 + 0.14 * dot(three, lamp.zw);
        const float cover = (1.0 - smoothstep(lumps * 0.35, lumps, away)) * 0.6 * smoothstep(0.0, 0.08, lamp.x) * (1.0 - lamp.x) * (1.0 - lamp.x);
        if (cover <= 0.004)
            discard;
        colour = vec4(ToLinear(shade.rgb) * (gloss + sun * (0.5 + 0.25 * place.y)) * haze.a + haze.rgb, cover);
        return;
    }
    if (kind == 1) {
        // Foam: a band that runs outwards, gets thinner and breaks up. `lamp`: its age from 0 to 1, and a number of its own.
        const float age = lamp.x, turn = atan(place.y, place.x), edge = sqrt(age) * (0.85 + 0.04 * sin(turn * 5.0 + lamp.y * 40.0) + 0.025 * sin(turn * 11.0 - lamp.y * 90.0));
        const float thick = 0.16 * (1.0 - age) + 0.01, holes = 0.5 + 0.5 * sin(turn * 9.0 + lamp.y * 70.0) * sin(turn * 4.0 - lamp.y * 30.0);
        const float band = smoothstep(edge - thick - soft, edge - thick + soft, away) * (1.0 - smoothstep(edge - soft, edge + soft, away));
        const float cover = band * smoothstep(age * 1.3 - 0.35, age * 1.3 - 0.25, holes) * (1.0 - age * age);
        if (cover <= 0.01)
            discard;
        const vec3 foam = shade.a < 0.5 ? vec3(1.3, 0.42, 0.03) * (1.0 - 0.6 * age) : mix(ToLinear(shade.rgb), vec3(0.8), 0.7) * min(gloss + sun * 0.5, 0.75);
        colour = vec4(foam * haze.a + haze.rgb, cover * 0.7);
        return;
    }
    const vec3 toEye = normalize(facing), up = normalize(secondPlace), round_ = normalize(cross(up, toEye) * place.x + up * place.y + toEye * sqrt(max(1.0 - away * away, 0.0)));
    const float cover = 1.0 - smoothstep(1.0 - 2.0 * soft, 1.0, away), rim = smoothstep(0.55, 1.0, away);
    if (cover <= 0.0)
        discard;
    if (shade.a < 0.5) {
        // Crust grows over it from the edge in, with cracks that still glow.
        const vec2 on = place * 2.6 + lamp.y * 20.0;
        const float cracks = abs(sin(on.x * 1.7 + sin(on.y * 2.3)) * sin(on.y * 1.9 + sin(on.x * 1.3)));
        const float crust = smoothstep(0.05, 0.3, cracks + 0.5 * rim - 0.25 + 0.5 * open), hot = exp(-0.7 * open) * (1.0 - 0.9 * crust);
        colour = vec4((vec3(0.03, 0.012, 0.008) + vec3(3.2, 0.75, 0.06) * hot * hot + vec3(0.9, 0.05, 0.0) * hot) * haze.a + haze.rgb, cover);
        return;
    }
    const vec3 toSun_ = GetWayToSun(), own = ToLinear(shade.rgb);
    // Light falls through: the side away from the sun is the bright one.
    const float glint = smoothstep(0.93, 0.97, dot(round_, normalize(toSun_ + toEye)));
    const vec3 lit = own * (gloss + sun * (0.25 + 0.35 * max(-dot(round_, toSun_), 0.0))) * mix(0.8, 1.15, rim) + sun * glint * 0.8;
    colour = vec4(lit * haze.a + haze.rgb, cover * max(mix(0.3, 0.85, rim), glint));
    return;
}

void main()
{
    depthSlope = fwidth(gl_FragCoord.z);
    if (effect == DROPS) {
        DrawDrop();
        return;
    }
    const float unevenness = GetUnevenness();
    vec4 light = vec4(FromVertex(shade.rgb), shade.a);
    vec3 facing = facing;
    vec4 change = vec4(1.0);
    float sunny = 1.0, free_ = 1.0;
    vec4 plain;
    if (shape != 0) {
        const vec2 right = dFdx(place), down = dFdy(place);
        const vec3 across = cross(dFdx(seen), dFdy(seen));
        const vec3 flatOff = normalize(across * (dot(across, camera.eye - seen) < 0.0 ? -1.0 : 1.0) + vec3(0.0, 1.0e-12, 0.0));
        const float size = length(facing), side = dot(facing, flatOff) < 0.0 ? -1.0 : 1.0;
        const vec3 normal = size > 0.01 ? facing * (side / size) : flatOff;
        const sShaped it = GetShape(place, right, down, normal);
        plain = textureGrad(sampler2D(pictures[SLOT(nonuniformEXT(surface.picture), 0)], samplers[SLOT(nonuniformEXT(surface.pictureSampler), 9)]), it.at, right * exp2(finer), down * exp2(finer));
        plain.rgb *= it.tone;
        if (size > 0.01) {
            if (!shines && it.part > 0.0)
                change = GetChange(normal * side, it.normal * side);
            facing = it.normal * (side * size);
        }
        sunny = it.sunny;
        free_ = it.free;
        shapedFacing = facing;
    } else
        plain = texture(sampler2D(pictures[SLOT(nonuniformEXT(surface.picture), 0)], samplers[SLOT(nonuniformEXT(surface.pictureSampler), 9)]), place, finer);
    if (bumps > 0) {
        const vec2 right = dFdx(place) * exp2(finer), down = dFdy(place) * exp2(finer);
        const bool isMapped = surface.bumpPicture != NOTHING;
        const uint from = isMapped ? surface.bumpPicture : surface.picture;
        const vec2 size = vec2(SizeOf(from, surface.pictureSampler));
        const sLie lie = FindLie(right, down, size);
        const float fade = clamp(1.5 - lie.away * 0.4, 0.0, 1.0), high = surface.heights.x;
        vec2 at = place;
        if (bumps > 1 && fade > 0.0) {
            const float wide = max(4.0 / max(lie.away, 0.001), 1.0);
            at += Shift(lie, size, GetHeight(SLOT(surface.picture, 0), surface.pictureSampler, place, right * wide, down * wide) * high,
                        GetHeight(SLOT(surface.picture, 0), surface.pictureSampler, place, vec2(1.0, 0.0), vec2(0.0, 1.0)) * high) * fade;
            plain = textureGrad(sampler2D(pictures[SLOT(nonuniformEXT(surface.picture), 0)], samplers[SLOT(nonuniformEXT(surface.pictureSampler), 9)]), at, right, down);
        }
        if (fade > 0.0 && dot(facing, facing) > 0.0001) {
            const vec2 slope = isMapped ? GetMapped(SLOT(from, 2), surface.pictureSampler, at, right, down) * 0.4 : GetSlope(SLOT(from, 0), surface.pictureSampler, at, right, down, size, lie.away) * HIGH;
            const vec3 normal = normalize(facing), bent = Bend(lie, normal, slope * high * fade);
            change = GetChange(normal, bent);
            facing = bent * length(facing);
        }
    }
    // Both outside of any condition, as they need to know how the places change from pixel to pixel.
    vec4 flatSecond = texture(sampler2D(pictures[SLOT(nonuniformEXT(surface.secondIsCube != 0 ? 0 : surface.second), 1)], samplers[SLOT(nonuniformEXT(surface.secondSampler), 10)]),
                              secondPlace.xy);
    vec4 cubeSecond = texture(samplerCube(cubes[SLOT(nonuniformEXT(surface.secondIsCube != 0 ? surface.second : 1), 0)], samplers[SLOT(nonuniformEXT(surface.secondSampler), 10)]),
                              secondPlace);
    vec4 around = surface.secondIsCube != 0 ? cubeSecond : flatSecond;
    plain.rgb = FromTexture(plain.rgb);
    around.rgb = FromTexture(around.rgb);
    if (effect == MARKS) {
        colour = GetMark(plain.rgb);
        return;
    }
    if (effect == LAVA) {
        colour = vec4(GetLava() * haze.a + haze.rgb, surface.alpha);
        return;
    }
    if (effect == PORTAL) {
        colour = vec4(GetPortal() * haze.a + haze.rgb, 1.0);
        return;
    }
    if (effect == RAIN) {
        // Drops show the sky, and cover as much as they were bright in 2001. As light they would hardly be seen, since there is far less of it in a dark number.
        const vec3 strong = clamp(surface.glow.rgb * ToSeen(plain.rgb), 0.0, 1.0);
        const float part = max(strong.r, max(strong.g, strong.b)) * haze.a;
        colour = vec4(mix(camera.horizon, vec3(dot(camera.horizon, vec3(1.0 / 3.0))), 0.5) * part, part);
        return;
    }
    if (effect == MIST) {
        const vec3 own = clamp(plain.rgb * light.rgb, 0.0, 1.0);
        const float part = max(own.r, max(own.g, own.b));       // so many of them over each other get this colour, and never brighter than white
        const vec3 lit = own * (gloss + (viewer.numTiles == 0 ? sun : sun * GetSunInAir(viewer.firstTile, viewer.numTiles, viewer.shadowMap, seen)));
        colour = vec4(lit * haze.a + haze.rgb * part, part) * GetThickness();
        return;
    }
    if (iceLooks > 0) {
        const mat3 turned = mat3(object.world);
        const float size = max(length(turned[0]), 1.0e-6);
        const mat3 back = transpose(turned) / (size * size);        // things have the same size every way
        const vec3 right = dFdx(seen), down = dFdy(seen);
        plain.rgb = GetIce(plain.rgb, 0.75, back * (seen - object.world[3]) * size, back * right * size, back * down * size, normalize(back * cross(right, down) + vec3(0.0, 1.0e-12, 0.0)),
                           normalize(back * (camera.eye - seen)));
    }
    vec3 shine = vec3(0.0), level = vec3(0.0, 1.0, 0.0);
    float puddle = 0.0, pixel = 0.0;
    if (wet > 0) {
        pixel = max(length(dFdx(seen.xz)), length(dFdy(seen.xz)));
        level = normalize(facing + vec3(0.0, 0.00001, 0.0));
        puddle = GetPuddle(level);
    }
    if (!onScreen && isLit != 0) {
        const uint kind = GetSunKind(surface.sun);
        vec4 own = mix(surface.diffuse, shade, surface.ambient.w);
        if (probed && (surface.sun == 1 || surface.sun == 2))
            own.rgb = surface.diffuse.rgb;
        const bool shaded = camera.numTiles != 0 && kind < 2;
        float shadow = 1.0;
        if (shines ? shaded : max(sun.r, max(sun.g, sun.b)) > 0.002)
            shadow = GetSun(kind, open, shape != 0 ? GetShadow() * sunny : GetShadow());
        const vec3 lost = shines ? vec3(0.0) : lamp.rgb * GetLampLoss();
        vec4 around = GetFree();
        if (shape != 0)
            around *= free_;
        if (wet > 0)
            plain.rgb *= mix(SOAKED, SUNK, puddle);
        vec3 free = GetBounced(around.x, clamp(plain.rgb, 0.0, 1.0)), everywhere = ToLight(gloss);
        if (probed) {
            everywhere = GetEverywhere(cross(dFdx(seen), dFdy(seen)), facing) * free;
#if !BOUND
            if (surface.sun == 1 || surface.sun == 2)
                everywhere += ToLight(clamp(surface.glow.a * shade.rgb, 0.0, 1.0)) * (PAINTED * around_.closed);
#endif
            around.yzw = (everywhere + around.yzw) * ToLight(clamp(own.rgb, 0.0, 1.0));
            free = vec3(1.0);           // what a thing gives off itself is as bright in a corner
        }
        light = vec4((gloss - (shines ? vec3(0.0) : (gloss - lamp.rgb) * (1.0 - free))) * (shines ? vec3(1.0) : change.rgb) + (shines ? vec3(0.0) : around.yzw) - lost + (sun + lost * lamp.a) * shadow * change.a, clamp(own.a, 0.0, 1.0));
        if (shines) {
            const float roughness = mirrors ? 1.0 - surface.polish : surface.roughness;
            const sLit lit = GetLight(object.firstLight, object.numLights, gloss, (probed || kind > 1 ? vec3(1.0) : SKY_LIGHT(camera, facing, open)) * free, own.rgb, open, shaded, kind == 1, shadow, byLamp ? camera.lamp : 0.0,
                                      shines ? GetLamp() : 1.0, facing, seen, camera.eye, plain.rgb, unevenness, roughness, surface.metal, true);
            // Without `mirrors` metal sends back what it gets from everywhere.
            // Together the lights are often far brighter than white. The original cut that off, and without it red turns pink.
            const vec3 dark = GetDark(lit), bright = clamp(lit.light + lit.sun, 0.0, 1.0);
            const vec3 through = around.yzw + sun;               // and from close by
            light.rgb = clamp(mix(mix(dark, bright, shadow), lit.around * mix(SKY, 1.0, shadow), surface.metal) + through, 0.0, 1.0);
            shine = lit.shine;
            if (mirrors) {
                vec3 part;
                shine += GetReflected(cross(dFdx(seen), dFdy(seen)), mix(vec3(surface.straight), clamp(plain.rgb, 0.0, 1.0), surface.metal), roughness, around.x, everywhere, part);
                light.rgb = clamp(mix(dark, bright, shadow) + through, 0.0, 1.0) * (1.0 - surface.metal) * (1.0 - max(part.r, max(part.g, part.b)));
            }
        }
    }
    if (wet > 0 && isLit != 0) {
        float part;
        shine += GetWetShine(level, puddle, pixel, open, ToLight(gloss), part);
        light.rgb *= 1.0 - part;
    }
    if (surface.shines < 0.0)
        light.rgb *= 1.0 - surface.shines;
    else
        light.rgb += surface.shines;
    if (water && shown == 0) {
        colour = GetWater(plain.rgb, surface.combine == 5 ? surface.alpha : plain.a * light.a, surface.combine != 5, isLit != 0 ? ToLight(gloss) : camera.horizon, ToLinear(vec3(0.75)) * (isLit != 0 ? light.rgb : vec3(1.0)));
        colour.rgb = colour.rgb * haze.a + haze.rgb;
        return;
    }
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
    if (!onScreen && shown != 0) {
        colour.rgb = ShowSurface(shown == 4 && isLit == 0 ? plain.rgb * light.rgb : plain.rgb, facing, number);
        if (shown != 4)
            return;
    } else if (onScreen)
        colour.rgb += gloss;
    else
        colour.rgb += surface.isClear != 0 ? shine / max(colour.a, 0.05) : shine;
    if (!onScreen && shown == 0)
        colour.rgb = colour.rgb * haze.a + haze.rgb;
    if (!onScreen && surface.darkens != 0) {
        // Black with an alpha of 0.5 leaves half of the numbers of the picture behind it, but only a fifth of its light.
        float dark = 1.0 - ToLinear(vec3(1.0 - clamp(colour.a, 0.0, 1.0))).r;
        float own = surface.darkens == 2 ? 0.0 : ToSeen(vec3(max(colour.r, max(colour.g, colour.b)))).r;
        colour.a = mix(dark, colour.a, own);
        if (surface.darkens == 2)
            colour.a *= haze.a;
    }
    if (effect == PARTICLES)
        colour.rgb = clamp(colour.rgb, 0.0, 1.0);       // so much is taken away of what is behind it
}
#endif
