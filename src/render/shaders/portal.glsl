// A portal to another track: its picture lies behind the frame like something seen through a window, rings run over it from the middle, its edge glows in the colours of
// the picture, and small lights are drawn into it. For object.frag, after water.glsl. surface.shape: half the width and half the length of the sheet.
const float PORTAL_DEEP = 5.0;          // so far behind the frame the picture lies
const float PORTAL_ZOOM = 0.8;          // so much of the picture is seen from straight ahead: the rest is for a look from the side

vec3 GetPortal()
{
    const mat3 turned = mat3(object.world);
    const float size = max(length(turned[0]), 1.0e-6);
    const mat3 back = transpose(turned) / (size * size);
    const vec3 at = back * (seen - object.world[3]), way = back * (seen - camera.eye);
    const vec2 half_ = max(surface.shape.xy, vec2(0.01)), middle = at.xz / half_;       // -1 to 1
    const float far = length(middle), away = distance(seen, camera.eye), pixel = max(length(dFdx(middle)), length(dFdy(middle)));
    const vec2 outwards = middle / max(far, 0.001);
    // Rings, and a slow swirl that is the stronger the nearer to the edge
    const float ring = sin(far * 16.0 - camera.time * 3.0) * smoothstep(0.0, 0.15, far) * (1.0 - smoothstep(0.1, 0.35, pixel));
    const float turn = 0.22 * far * far * far * sin(camera.time * 0.45);
    const vec2 swirled = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * middle;
    vec2 shift = way.xz / max(abs(way.y), 0.05) * PORTAL_DEEP / half_;
    shift /= 1.0 + length(shift);                                   // never further than to the edge of the picture
    const vec2 waves = clamp(place - (middle * 0.5 + 0.5), vec2(-0.04), vec2(0.04));    // those of the game
    const vec2 from = clamp((swirled + outwards * ring * 0.018) * 0.5 * PORTAL_ZOOM + shift * (1.0 - PORTAL_ZOOM) * 0.5 + 0.5 + waves, vec2(0.01), vec2(0.99));
    const vec3 picture = textureGrad(sampler2D(pictures[SLOT(nonuniformEXT(surface.picture), 0)], samplers[SLOT(nonuniformEXT(surface.pictureSampler), 9)]), from,
                                                 dFdx(middle) * 0.5, dFdy(middle) * 0.5).rgb;
    vec3 main_ = textureLod(sampler2D(pictures[SLOT(nonuniformEXT(surface.picture), 0)], samplers[SLOT(nonuniformEXT(surface.pictureSampler), 9)]), vec2(0.5), 12.0).rgb;
    main_ /= max(max(main_.r, max(main_.g, main_.b)), 0.01);
    main_ = main_ * main_ * 0.9 + 0.1;
    // The frame is where something solid begins right behind the sheet.
    float rim = smoothstep(0.8, 1.15, max(abs(middle.x), abs(middle.y))) * 0.5;
    if (camera.occlusion != NOTHING) {
        const float here = 1.0 / gl_FragCoord.w, ground = 1.0 / max(GetSolidNearness(camera.smallStart + camera.smallStep * (gl_FragCoord.xy * 0.5 - 0.5)), 1.0e-6);
        const float behind = max(ground / here - 1.0, 0.0) * away;
        rim = max(rim, 1.0 - smoothstep(0.0, 1.2, behind));
    }
    rim *= 0.8 + 0.2 * sin(camera.time * 2.0 + atan(middle.y, middle.x) * 3.0);
    // Lights on their way in: more of them, and faster ones, as somebody comes near
    const float near_ = 1.0 - smoothstep(10.0, 60.0, away);
    float lights_ = 0.0;
    for (int i = 0; i < 2; i++) {
        const vec2 polar = vec2((atan(middle.y, middle.x) / 6.2832 + 0.5 + far * 0.12) * (i == 0 ? 14.0 : 23.0), far * (i == 0 ? 3.0 : 4.5) + camera.time * (i == 0 ? 0.5 : 0.8));
        const vec2 cell = vec2(mod(floor(polar.x), i == 0 ? 14.0 : 23.0), floor(polar.y)), chance = vec2(GetChance(cell + 7.0), GetChance(cell + 101.0));
        if (chance.x > 0.35 + 0.35 * near_)
            continue;
        const vec2 off = (fract(polar) - 0.3 - 0.4 * chance.yx) * vec2(6.2832 * far / (i == 0 ? 14.0 : 23.0), i == 0 ? 0.333 : 0.222);
        const float wide = 0.012 + 0.012 * chance.y + pixel * 0.5;
        lights_ += (1.0 - smoothstep(wide * 0.3, wide, length(off))) * smoothstep(0.1, 0.35, far);
    }
    return picture * (1.0 + ring * 0.07) + main_ * (rim * 1.5 + lights_ * 1.8 + max(ring, 0.0) * 0.03);
}
