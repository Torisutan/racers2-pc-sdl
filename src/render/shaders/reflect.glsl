// What a smooth surface mirrors: what the last picture shows of it, else the sky of the level. For object.frag, with `camera` and what the vertex shader gives.
const float MOST_LOOKS = 32.0;      // along the ray, close together at first
const float LOOK_PIXELS = 12.0;     // of the small picture, from one to the next on average
const int   LOOKS_BETWEEN = 6;      // and then to find the place where it goes in
const float THICK_PART = 0.03;      // a thing is thought to be so thick, as a part of how far away it is
const float ICE = 0.02;             // of the light from straight ahead that ice and water mirror
const float ROUGHEST = 0.6;         // above that it only gets the sky
const float CLEAR = 0.2;            // below that one sees what is mirrored, however little it is
const float MOST_MIRRORED = 4.0;    // one bright spot would flicker on everything that mirrors it
const float MOST_WIDE = 24.0;       // pixels of the small picture

// How much of all light a surface mirrors to where it is seen from. Karis: "Physically Based Shading on Mobile", 2014, after Lazarov
vec3 GetMirrored(vec3 straight, float roughness, float up)
{
    const vec4 r = roughness * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
    const vec2 parts = vec2(-1.04, 1.04) * (min(r.x * r.x, exp2(-9.28 * up)) * r.x + r.y) + r.zw;
    return clamp(straight * parts.x + parts.y, 0.0, 1.0);
}

// `everywhere`: the light from there. Under a roof there is nothing else. Below the horizon is the ground, which sSkyLight knows roughly.
// Probes know both, and how much of the sky trees and walls leave.
vec3 GetSurroundings(vec3 way, float roughness, vec3 everywhere)
{
    const vec3 comes = probed ? GetFrom(around_, way) : everywhere * SKY_LIGHT(camera, way, 1.0);
    vec3 sky = comes;
    if (camera.skyCube != NOTHING && way.y > -0.15) {
        const float size = float(textureSize(samplerCube(cubes[SLOT(camera.skyCube, 1)], samplers[0]), 0).x);
        const float level = log2(max(roughness * roughness * size * 1.3, 1.0));
        // The sides of these textures are a quarter turn round and upside down, see cBasicRenderer::SetViewMatrix.
        const vec3 side = vec3(-way.z, -way.y, way.x);
        vec3 there = textureLod(samplerCube(cubes[SLOT(camera.skyCube, 1)], samplers[0]), side, level).rgb;
        if (probed) {
            const vec3 whole = textureLod(samplerCube(cubes[SLOT(camera.skyCube, 1)], samplers[0]), side, max(level, log2(size) - 1.0)).rgb, parts = vec3(0.2126, 0.7152, 0.0722);
            there *= min(dot(comes, parts) / max(dot(whole, parts), 1.0e-4), 1.0);
        }
        sky = mix(sky, there, smoothstep(-0.15, 0.05, way.y));
    }
    return probed ? sky : mix(everywhere, sky, open);
}

float GetSolidNearness(vec2 at)
{
    const ivec2 pixel = ivec2(round((at - camera.smallStart) / camera.smallStep));
    return camera.nearness.x * texelFetch(sampler2D(pictures[SLOT(camera.solid, 6)], samplers[0]), pixel, 0).r + camera.nearness.y;
}

// The light the last picture shows where the ray from here goes. a: how sure that is, 0 = it shows nothing of it
vec4 FindOnPicture(vec3 way, float roughness)
{
    if (camera.last == NOTHING || roughness > ROUGHEST)
        return vec4(0.0);
    // On the picture, with its depth, a ray is a straight line as well.
    const vec3 start = vec3(camera.smallStart + camera.smallStep * (gl_FragCoord.xy * 0.5 - 0.5), gl_FragCoord.z);
    const vec4 ahead = camera.toPicture * vec4(way, 0.0);
    const vec3 along = ahead.xyz - start * ahead.w;
    // To the edge, or as far as something endlessly far away
    const vec3 side = vec3(greaterThan(along, vec3(0.0))), edges = (mix(vec3(-1.0, -1.0, 0.0), vec3(1.0), side) - start) / mix(along, vec3(1.0e-9), lessThan(abs(along), vec3(1.0e-9)));
    float most = max(min(edges.x, min(edges.y, edges.z)), 0.0);
    if (ahead.w > 0.0)
        most = min(most, 1.0 / ahead.w);
    const float pixels = length(along.xy * most / camera.smallStep), looks = clamp(ceil(pixels / LOOK_PIXELS), 6.0, MOST_LOOKS);
    if (pixels < 2.0)
        return vec4(0.0);
    float before = 0.0, found = -1.0;
    bool wasBehind = false;
    // Each pixel looks at other places, and at others again in the next picture, else what is mirrored has rings. Jimenez: "Next Generation Post Processing in Call of Duty", 2014
    const float turn = fract(52.9829189 * fract(dot(gl_FragCoord.xy + fract(camera.jitter * 5077.0) * 64.0, vec2(0.06711056, 0.00583715))));
    for (int i = 0; i < int(looks) && found < 0.0; i++) {
        const float part = (float(i) + turn) / looks, now = most * part * part * 0.999;
        const vec3 at = start + along * now;
        const bool isBehind = GetSolidNearness(at.xy) > (camera.nearness.x * at.z + camera.nearness.y) * 1.003;
        if (isBehind && !wasBehind) {
            float front = before, behind = now;
            for (int j = 0; j < LOOKS_BETWEEN; j++) {
                const float middle = (front + behind) * 0.5;
                const vec3 there = start + along * middle;
                if (GetSolidNearness(there.xy) > (camera.nearness.x * there.z + camera.nearness.y) * 1.003)
                    behind = middle;
                else
                    front = middle;
            }
            // Else it goes by behind something nearer.
            const vec3 there = start + along * behind;
            if (GetSolidNearness(there.xy) < (camera.nearness.x * there.z + camera.nearness.y) * (1.003 + THICK_PART))
                found = behind;
        }
        wasBehind = isBehind;
        before = now;
    }
    if (found < 0.0)
        return vec4(0.0);
    const vec3 hit = start + along * found;
    const vec4 old = Movements(movements).all[camera.movement].toBefore * vec4(hit.xy, hit.z - 1.0, 1.0);
    if (old.w <= 0.0)
        return vec4(0.0);
    const vec2 there = old.xy / old.w, size = vec2(textureSize(sampler2D(pictures[SLOT(camera.last, 8)], samplers[0]), 0));
    const vec2 edge = 1.0 - max(abs(hit.xy), abs(there));
    const float sure = clamp(min(edge.x, edge.y) * 8.0, 0.0, 1.0);
    if (sure <= 0.0)
        return vec4(0.0);
    // The rougher it is and the further away the thing, the wider is what it mirrors.
    const float here = 1.0 / gl_FragCoord.w, distance = found * here / max(1.0 - ahead.w * found, 1.0e-6), depth = here + ahead.w * distance;
    const float focal = length(vec3(camera.toPicture[0].x, camera.toPicture[1].x, camera.toPicture[2].x));
    const float wide = min(roughness * roughness * distance * focal / (max(depth, 1.0e-4) * camera.smallStep.x), MOST_WIDE) * 2.0;
    const vec2 middle = (there - camera.smallStart) / camera.smallStep * 2.0 + 1.0;
    const vec2 low = (vec2(-1.0) - camera.smallStart) / camera.smallStep * 2.0 + 1.5, high = (vec2(1.0) - camera.smallStart) / camera.smallStep * 2.0 + 0.5;
    vec3 light = vec3(0.0);
    for (int i = 0; i < 8; i++) {
        const float around = float(i) * 2.39996323, far = sqrt((float(i) + 0.5) / 8.0) * wide;
        const vec3 one = textureLod(sampler2D(pictures[SLOT(camera.last, 8)], samplers[0]), clamp(middle + vec2(cos(around), sin(around)) * far, low, high) / size, 0.0).rgb;
        light += any(isnan(one)) ? vec3(0.0) : clamp(one, 0.0, MOST_MIRRORED);
    }
    return vec4(light / 8.0, sure);
}

#if RAYS
const float MOST_WAY = 2000.0;      // further away there is only the sky

// The light that comes back from what a ray meets. It gets the lights of the thing that mirrors it, which stands close by most of the time, and the shadows the
// sun throws on the picture. a: 0 = the ray meets nothing.
vec4 FollowRay(vec3 way, vec3 off, float roughness, vec3 everywhere)
{
    scene = camera.rayScene;
    things = camera.things;
    if (scene == uvec2(0))
        return vec4(0.0);
    // As wide as what a rough thing mirrors, so that textures do not glitter
    const vec3 side = normalize(abs(way.x) > 0.5 ? vec3(way.y, -way.x, 0.0) : vec3(0.0, way.z, -way.y));
    const float wide = max(roughness * roughness, 0.004);
    float above = 0.002 + 0.00002 * max(abs(seen.x), max(abs(seen.y), abs(seen.z)));
#if TERRAIN
    above += max(distance(seen, camera.eye) - 30.0, 0.0) * 0.03;        // far away it is drawn with fewer points than rays meet
#endif
    const vec3 from = seen + off * above, wayRight = way + side * wide, wayDown = way + cross(way, side) * wide;
    float distance;
    const sHit hit = FindSolid(0, from, 0.0, way, wayRight, wayDown, MOST_WAY, distance);
    if (hit.thing == NOTHING)
        return vec4(0.0);
    const sThing thing = Things(things).all[hit.thing];
    const sObject met = Objects(objects).all[GetObject(thing, hit.triangle)];
    const sMaterial its = Materials(materials).all[met.material];
    Points points = Points(met.points);
    const uvec3 corners = GetCorners(thing, met.size, hit.triangle);
    const sTriangle triangle = GetTriangle(points, met.position, met.world, corners);
    const vec3 parts = vec3(1.0 - hit.at.x - hit.at.y, hit.at), there = from + way * distance;
    const sTexel texel = GetTexel(points, met.place, corners, triangle, hit.at, from, wayRight, wayDown);
    vec3 plane = cross(triangle.second, triangle.third);
    plane *= (dot(plane, way) > 0.0 ? -1.0 : 1.0) / max(length(plane), 1.0e-20);
    vec3 normal = plane;
    if (met.normal != NOTHING) {
        const vec3 own = mat3(GetVector(points, corners.x + met.normal), GetVector(points, corners.y + met.normal), GetVector(points, corners.z + met.normal)) * parts;
        const mat3 turn = mat3(met.world), across = mat3(cross(turn[1], turn[2]), cross(turn[2], turn[0]), cross(turn[0], turn[1]));     // as in object.vert
        const vec3 turned = across * own * sign(dot(turn[0], across[0]));
        if (dot(turned, turned) > 1.0e-12)
            normal = normalize(turned) * (dot(turned, plane) < 0.0 ? -1.0 : 1.0);
    }
    vec4 painted = vec4(1.0);
    if (met.colour != NOTHING)
        painted = mat3x4(GetColour(points, corners.x + met.colour), GetColour(points, corners.y + met.colour), GetColour(points, corners.z + met.colour)) * parts;
    vec3 picture = vec3(0.0);
    if (its.numLayers != 0) {
        for (uint i = 0; i < its.numLayers; i++)
            picture += textureGrad(sampler2D(pictures[nonuniformEXT(its.layers[i])], samplers[4]), texel.place, texel.right, texel.down).rgb * painted.bgra[i];
        painted = vec4(1.0);
    } else
        picture = textureGrad(sampler2D(pictures[nonuniformEXT(its.picture)], samplers[nonuniformEXT(its.pictureSampler)]), texel.place, texel.right, texel.down).rgb;
    // As object.vert lights what does not shine
    const uint kind = GetSunKind(its.sun);
    const float inside = GetOpen(kind, painted.rgb);
    vec3 glow = !probed ? its.glow.rgb + its.glow.a * painted.rgb : its.numLayers != 0 ? vec3(0.0) : its.glow.rgb, toLight;
    float strength;
    for (int i = 0; i < object.numLights && !probed; i++)
        if (Meet(object.firstLight + uint(i), there, toLight, strength))
            glow += clamp(its.ambient.rgb * LIGHT(object.firstLight + uint(i)).ambient.rgb * strength, -MOST, MOST);
    const vec3 itsOwn = probed && (its.sun == 1 || its.sun == 2) ? its.diffuse.rgb : mix(its.diffuse, painted, its.ambient.w).rgb;
    const bool shaded = camera.numTiles != 0 && kind < 2;
    const sLit lit = GetLight(object.firstLight, object.numLights, clamp(glow, 0.0, MOST), probed || kind > 1 ? vec3(1.0) : SKY_LIGHT(camera, normal, inside), itsOwn, inside, shaded,
                              kind == 1, 1.0, 0.0, 1.0, normal, there, vec3(0.0), vec3(0.0), 0.0, 1.0, 0.0, false);
    const float shadow = shaded ? GetSun(kind, inside, GetSunShadow(camera.firstTile, camera.numTiles, camera.shadowMap, there, normal)) : 1.0;
    vec3 light = picture * (mix(GetDark(lit), clamp(lit.light + lit.sun, 0.0, 1.0), shadow) + max(its.shines, 0.0));
    if (probed && its.sun != 3)
        light += picture * ToLight(clamp(itsOwn, 0.0, 1.0)) *
                 GetProbeLight(camera.probes, there, normal, -way, its.sun == 1 || its.sun == 2 ? ToLight(clamp(its.glow.a * painted.rgb, 0.0, 1.0)) * PAINTED : vec3(0.0));
    // The haze between it and who looks, as in object.vert
    const vec3 away = there - camera.eye;
    const float left = 1.0 / (1.0 + dot(away, away) * camera.haze * camera.haze);
    return vec4(min(light, MOST_MIRRORED) * left + camera.horizon * (1.0 - left), 1.0);
}
#endif

// `flatNormal`: across the triangle, which has to be worked out outside of any condition. `free`: how much of its surroundings the place sees. `everywhere`: the light from there. `part`: how much of the light it mirrors, the rest gets below its surface.
vec3 GetReflected(vec3 flatNormal, vec3 straight, float roughness, float free, vec3 everywhere, out vec3 part)
{
    const vec3 toEye = normalize(camera.eye - seen);
#if !TERRAIN
    const float upright = abs(dot(facing, toEye)) / max(length(facing), 1.0e-6);
    // Bricks lean and have round edges, so neighbouring pixels would each look somewhere else on the picture, which takes long. It is looked for as on a flat wall.
    const vec3 plainFacing = facing / max(length(facing), 1.0e-6), plainWay = reflect(-toEye, plainFacing);
    const vec3 facing = shape != 0 ? shapedFacing : facing;
#endif
    // Many things are seen from behind, as they have only one side, and some have no normals. The triangle knows better then.
    flatNormal *= dot(flatNormal, toEye) < 0.0 ? -1.0 : 1.0;
    vec3 normal = dot(facing, facing) > 0.0001 ? normalize(facing) * (dot(facing, flatNormal) < 0.0 ? -1.0 : 1.0) : normalize(flatNormal + toEye * 1.0e-9);
    float up = dot(normal, toEye);
    if (up < 0.002) {                   // turned away, which only a normal between those of the corners can be
        normal = normalize(normal + toEye * (0.002 - up));
        up = max(dot(normal, toEye), 0.002);
    }
    part = GetMirrored(straight, roughness, up);
    const vec3 way = reflect(-toEye, normal);
    // A brick seen straight on mirrors a twentieth of the light, and not clearly: the sky is enough there. That halves the time.
#if !TERRAIN
    // The round edges of bricks are too narrow to show a picture. They counted as seen from the side, and looked for one.
    const vec3 whole = shape != 0 ? GetMirrored(straight, roughness, upright) : part;
#else
    const vec3 whole = part;
#endif
#if !TERRAIN
    // What is turned far away, as the side of a stud, only mirrors the sky.
    const float flat_ = shape == 0 ? 1.0 : smoothstep(0.9, 0.97, abs(dot(normal, plainFacing)));
#else
    const float flat_ = 1.0;
#endif
    const float worth = flat_ * (roughness < CLEAR ? 1.0 : smoothstep(0.06, 0.1, max(whole.r, max(whole.g, whole.b))));
#if !TERRAIN
    const vec3 onPicture = shape != 0 ? plainWay : way;
#else
    const vec3 onPicture = way;
#endif
    vec4 shown = worth > 0.0 ? FindOnPicture(onPicture, roughness) : vec4(0.0);
    shown.a *= worth;
    // Lagarde, de Rousiers: "Moving Frostbite to Physically Based Rendering", 2014
    const float open_ = clamp(pow(up + free, exp2(-16.0 * roughness * roughness - 1.0)) - 1.0 + free, 0.0, 1.0);
    vec3 light = shown.rgb;
    if (shown.a < 1.0) {
        vec3 rest = GetSurroundings(way, roughness, everywhere) * open_;
#if RAYS
        if (worth > 0.0) {
            const vec4 met = FollowRay(way, flatNormal / max(length(flatNormal), 1.0e-20), roughness, everywhere);
            rest = mix(rest, met.rgb, met.a * worth);
        }
#endif
        light = mix(rest, shown.rgb, shown.a);
    }
    return light * part;
}
