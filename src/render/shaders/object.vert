#version 460
// Objects of the modern renderer. They fetch their vertices themselves, as every model has them laid out in another way.
// What lies over the finished picture gets the light of Direct3D, worked out for each vertex as in model.vert, but in the world.
// All else gets linear light, for each pixel if it shines.
// TERRAIN: 1 for the terrain, whose vertices have the weights of its textures in place of a colour. ONLY_DEPTH: 1 = just where it is, exactly as else.
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"
#include "light.glsl"
layout(constant_id = 1) const bool onScreen = false;
layout(constant_id = 2) const bool shines = false;
layout(constant_id = 4) const bool byLamp = false;
#if !ONLY_DEPTH
layout(location = 0) out vec4 shade;            // not linear yet. Without light: the colour of the vertex
layout(location = 1) out vec3 gloss;            // or, where each pixel gets its light, what comes from everywhere. Linear light if it does not shine
layout(location = 2) out vec2 place;
layout(location = 3) out vec3 secondPlace;
layout(location = 4) flat out uint number;     // of the object
layout(location = 8) flat out uint material;
layout(location = 9) flat out uint isLit;
layout(location = 5) out vec3 facing;
layout(location = 10) out float open;           // see GetOpen
layout(location = 11) out vec3 sun;             // what comes on top of `gloss` where no shadow falls. For the ground it is all in `shade`, and if it shines this is GetThrough
layout(location = 12) out vec4 lamp;            // What the lamp adds whose shadows are known: to the light of the ground, else to `gloss`. a: so much of
                                                // that the sun would add without it, as together they are not brighter than white
layout(location = 13) out vec4 haze;            // what it adds to the colour, a: what is left of that
layout(location = 6) out vec3 seen;             // where it is in the world
#if TERRAIN
layout(location = 7) out vec4 weights;
#endif
#if BOUND               // see object.frag
layout(location = 14) flat out vec3 toSun;
layout(location = 15) flat out vec3 skyAlways;
layout(location = 16) flat out vec3 skyX;
layout(location = 17) flat out vec3 skyY;
layout(location = 18) flat out vec3 skyZ;
#endif
#endif
invariant gl_Position;

vec3 ReadVector(Points points, uint at)
{
    return uintBitsToFloat(uvec3(Word(points, at), Word(points, at + 1), Word(points, at + 2)));
}

#if !ONLY_DEPTH
// Half of what is seen is haze at a distance of 1 / camera.haze. It grows with the square of the distance, so that the cars close by stay clear, and
// needs neither a root nor exp.
const float HIGH = 500.0;       // so much above the camera it is half as thick
vec4 GetHaze(uint kind, vec3 way, float thick, vec3 horizon, float open)
{
    if (kind == 0)
        return vec4(0.0, 0.0, 0.0, 1.0);
    const float left = 1.0 / (1.0 + dot(way, way) * thick * thick * open / (1.0 + max(way.y, 0.0) / HIGH));
    return vec4((kind == 1 ? horizon : vec3(kind == 4 ? 1.0 : 0.0)) * (1.0 - left), left);
}
#endif

#if !ONLY_DEPTH && !TERRAIN
vec3 FindPlace(sObject object, vec3 pixel)
{
    const vec2 nearness = Cameras(cameras).all[object.normal].nearness;
    const mat4x3 back = Cameras(cameras).all[object.camera].view;
    return Cameras(cameras).all[object.normal].eye + (back[0] + back[1] * pixel.x + back[2] * pixel.y) / (nearness.x * pixel.z + nearness.y);
}

// A particle gets light as if it were a ball. In the open sun it is on average as bright as in 2001, whose smoke knew no light: that is what its colour was chosen for.
const float ROUND = 0.35;       // so much brighter is the side to the sun
const float IN_SUN = 0.6;       // the most that a shadow takes away
void LightParticle(sObject object, sMaterial surface)
{
    Points points = Points(object.points);
    const uint first = uint(gl_VertexIndex) / 6 * 6;            // two corners are there twice, see cShaderRenderer::RenderParticle
    const vec3 corner = FindPlace(object, ReadVector(points, first * object.size + object.position)), other = FindPlace(object, ReadVector(points, (first + 5) * object.size + object.position));
    seen = FindPlace(object, ReadVector(points, uint(gl_VertexIndex) * object.size + object.position));
    const vec3 middle = (corner + other) * 0.5, toEye = Cameras(cameras).all[object.normal].eye - middle;
    const float radius = max(distance(corner, other) * 0.5, 1.0e-4);
    open = radius * 0.7 / max(Cameras(cameras).all[object.camera].view[3].x, 1.0e-6);
    haze = GetHaze(surface.haze, -toEye, Cameras(cameras).all[object.normal].haze, Cameras(cameras).all[object.normal].horizon, 1.0);
    gloss = vec3(1.0);
    if (effect != MIST)
        return;
    const vec3 normal = normalize((seen - middle) / radius * 0.8 + normalize(toEye) * 0.6);
    float everywhere = 0.0, direct = 0.0, towards = 0.0;
    vec3 lamps = vec3(0.0), toLight;
    for (int i = 0; i < object.numLights; i++) {
        const uint light = object.firstLight + uint(i);
        float strength;
        if (!Meet(light, middle, toLight, strength))
            continue;
        const vec3 bright = max(LIGHT(light).diffuse.rgb, 0.0);
        if (LIGHT(light).position.w != 0.0) {
            lamps += ToLight(min(bright * strength, MOST)) * (0.6 + 0.4 * dot(normal, toLight));
            continue;
        }
        everywhere += dot(max(LIGHT(light).ambient.rgb, 0.0), vec3(1.0 / 3.0));
        if (LIGHT(light).cone.w == 1.0) {
            direct = dot(bright, vec3(1.0 / 3.0));
            towards = dot(normal, toLight);
        } else {
            everywhere += dot(bright, vec3(0.5 / 3.0));
        }
    }
    const float part = min(direct / (direct + everywhere + 0.001), IN_SUN);
    gloss = (1.0 - part) * SKY_LIGHT(Cameras(cameras).all[object.normal], normal, 1.0) + lamps;
    sun = vec3(part * (1.0 + ROUND * towards));
    // Flames are drawn as smoke of a strong colour. That is light again, and gets none.
    const float most = max(shade.r, max(shade.g, shade.b)), flame = smoothstep(0.3, 0.6, (most - min(shade.r, min(shade.g, shade.b))) / max(most, 0.001));
    gloss = mix(gloss, vec3(1.0), flame);
    sun *= 1.0 - flame;
}
#endif

#if ONLY_DEPTH
void main()
{
    const uint at = uint(gl_VertexIndex) * Objects(objects).all[gl_InstanceIndex].size + Objects(objects).all[gl_InstanceIndex].position;
    const vec3 position = ReadVector(Points(Objects(objects).all[gl_InstanceIndex].points), at);
    const vec3 seen = Objects(objects).all[gl_InstanceIndex].world * vec4(position, 1.0);
    gl_Position = Cameras(cameras).all[Objects(objects).all[gl_InstanceIndex].camera].toPicture * vec4(seen, 1.0);
    gl_Position.xy += Cameras(cameras).all[Objects(objects).all[gl_InstanceIndex].camera].jitter * gl_Position.w;
}
#else
void main()
{
    sObject object = Objects(objects).all[gl_InstanceIndex];
    sMaterial surface = Materials(materials).all[object.material];
    sCamera camera = Cameras(cameras).all[object.camera];
    Points points = Points(object.points);
    uint first = uint(gl_VertexIndex) * object.size;
    vec3 position = ReadVector(points, first + object.position);
    vec3 normal = object.normal == NOTHING || effect == PARTICLES || effect == MIST ? vec3(0.0) : ReadVector(points, first + object.normal);
    vec4 colour = object.colour == NOTHING ? vec4(1.0) : unpackUnorm4x8(Word(points, first + object.colour)).bgra;
    place = object.place == NOTHING ? vec2(0.0) : uintBitsToFloat(uvec2(Word(points, first + object.place), Word(points, first + object.place + 1)));
    number = gl_InstanceIndex;
    material = object.material;
    isLit = object.numLights < 0 ? 0 : 1;

#if TERRAIN
    weights = colour.bgra;
    colour = vec4(1.0);
#endif

    seen = object.world * vec4(position, 1.0);
    gl_Position = camera.toPicture * vec4(seen, 1.0);
    if (!onScreen)
        gl_Position.xy += camera.jitter * gl_Position.w;
    gl_PointSize = 1.0;
    mat3 turn = mat3(object.world);
    mat3 across = mat3(cross(turn[1], turn[2]), cross(turn[2], turn[0]), cross(turn[0], turn[1]));
    float size = dot(turn[0], across[0]);
    facing = across * normal / (size == 0.0 ? 1.0 : size);          // not made one long again, like the original
    vec3 fromEye = normalize(seen - camera.eye);

#if BOUND
    toSun = vec3(0.0);
    for (int i = 0; i < object.numLights; i++) {
        const uint light = object.firstLight + uint(i);
        if (Lights(lights).all[light].position.w != 0.0)
            continue;
        toSun = -Lights(lights).all[light].direction.xyz;
        if (Lights(lights).all[light].cone.w == 1.0)
            break;                      // the sun
    }
    skyAlways = camera.sky[0];
    skyX = camera.sky[1];
    skyY = camera.sky[2];
    skyZ = camera.sky[3];
#endif
    secondPlace = vec3(0.0);
    if (surface.secondFrom != 0) {
        vec3 direction = facing;
        if (surface.secondFrom == 2)
            direction = 2.0 * dot(-fromEye, facing) * facing + fromEye;
        secondPlace = surface.secondTransform * vec4(mat3(camera.view) * direction, 1.0);
    }

    gloss = vec3(0.0);
    open = 1.0;
    sun = vec3(0.0);
    lamp = vec4(0.0);
    shade = colour;
    haze = onScreen ? vec4(0.0, 0.0, 0.0, 1.0) : GetHaze(surface.haze, seen - camera.eye, camera.haze, camera.horizon, GetOpen(surface.sun == 2 ? 1 : surface.sun, colour.rgb));
#if !TERRAIN
    if (effect != 0) {
        isLit = 0;
        if (effect != MARKS && effect != RAIN && effect != LAVA && effect != PORTAL)
            LightParticle(object, surface);
        return;
    }
#endif
    if (object.numLights < 0)
        return;
    if (!onScreen) {
        const uint kind = GetSunKind(surface.sun);
        open = GetOpen(kind, colour.rgb);
#if TERRAIN
        gloss = probed ? vec3(0.0) : GetAround(object, surface, surface.glow.rgb + surface.glow.a * colour.rgb, seen);      // the ground gives off no light
#else
        gloss = GetAround(object, surface, surface.glow.rgb + (probed ? vec3(0.0) : surface.glow.a * colour.rgb), seen);
#endif
#if TERRAIN
        const vec3 through = GetThrough(object.firstLight, object.numLights, facing, dot(weights, surface.clears));
#else
        const vec3 through = GetThrough(object.firstLight, object.numLights, facing, surface.clears.x) * open;
#endif
        if (shines) {
            sun = through;
            return;
        }
        // Without shine the vertices are enough. That is the ground, the sky, stone and leaves: most of the picture.
#if TERRAIN
        const vec3 own = probed ? vec3(1.0) : mix(surface.diffuse, colour, surface.ambient.w).rgb;      // the colour is only counted for each pixel then
#else
        const vec3 own = probed && (surface.sun == 1 || surface.sun == 2) ? surface.diffuse.rgb : mix(surface.diffuse, colour, surface.ambient.w).rgb;
#endif
        const sLit lit = GetLight(object.firstLight, object.numLights, gloss, probed || kind > 1 ? vec3(1.0) : SKY_LIGHT(camera, facing, open), own, open, camera.numTiles != 0 && kind < 2, kind == 1, 1.0,
                                  byLamp ? camera.lamp : 0.0, 1.0, facing, seen, vec3(0.0), vec3(0.0), 0.0, 1.0, 0.0, false);
#if TERRAIN
        lamp.rgb = lit.lamp;
        shade.rgb = max(1.055 * pow(lit.light + lit.sun + through, vec3(1.0 / 2.4)) - 0.055, 0.0);    // may be brighter than white, the weights come after it
        gloss = lit.faces == 0.0 ? shade.rgb : max(1.055 * pow(GetDarkUncut(lit) + through, vec3(1.0 / 2.4)) - 0.055, 0.0);
#else
        gloss = min(GetDark(lit) + through, 1.0);
        sun = clamp(lit.light + lit.sun + through, 0.0, 1.0) - gloss;         // together the lights are often far brighter than white, the original cut that off
        if (byLamp) {
            const sLit alone = WithoutLamp(lit);
            const vec3 dark = min(GetDark(alone) + through, 1.0);
            lamp.rgb = gloss - dark;
            const vec3 more = clamp(alone.light + alone.sun + through, 0.0, 1.0) - dark - sun;
            lamp.a = clamp(dot(more, vec3(1.0)) / max(dot(lamp.rgb, vec3(1.0)), 0.0001), 0.0, 1.0);
        }
#endif
        return;
    }
    vec4 own = mix(surface.diffuse, colour, surface.ambient.w);
    vec3 light = surface.glow.rgb + surface.glow.a * colour.rgb;
    for (uint i = 0; i < uint(object.numLights); i++) {
        sLight source = Lights(lights).all[object.firstLight + i];
        vec3 toLight = -source.direction.xyz;
        float strength = 1.0;
        if (source.position.w != 0.0) {
            toLight = source.position.xyz - seen;
            float distance = length(toLight);
            if (distance > source.direction.w)
                continue;
            toLight /= distance;
            strength = 1.0 / (distance * source.diffuse.w);
            if (source.position.w == 2.0) {
                float middle = dot(-toLight, source.direction.xyz);
                if (middle <= source.cone.y)
                    continue;
                if (middle <= source.cone.x)
                    strength *= pow((middle - source.cone.y) / (source.cone.x - source.cone.y), source.cone.z);
            }
        }
        light += surface.ambient.rgb * source.ambient.rgb * strength;
        float towards = dot(facing, toLight);
        if (towards > 0.0) {
            light += own.rgb * source.diffuse.rgb * (towards * strength);
            float mirrored = dot(facing, normalize(toLight - fromEye));
            if (surface.specular.w != 0.0 && mirrored > 0.0)
                gloss += surface.specular.rgb * source.specular.rgb * (pow(mirrored, surface.specular.w) * strength);
        }
    }
#if TERRAIN
    shade = vec4(light, 1.0);           // the weights make it darker before it is too bright
#else
    shade = clamp(vec4(light, own.a), 0.0, 1.0);
#endif
    gloss = clamp(gloss, 0.0, 1.0);
}
#endif
