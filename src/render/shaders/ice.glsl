// What is inside the ice: cracks that go down into it, bubbles, and the deeper the bluer. The view is bent at the surface and goes on inside, so all of it shifts against
// the surface when one drives by. The pattern is drawn by IcePattern.cpp.
layout(constant_id = 11) const int iceLooks = 0;        // for cracks. 0 = this is no ice
const float ICE_TILE = 26.0;        // so many units wide is the pattern
const float ICE_DEEP = 1.6;         // so far down one sees cracks
const vec3  ICE_LOST = vec3(0.6, 0.17, 0.05);       // of the light, for each unit

// All of it as the thing itself sees it, so that nothing swims when it moves. `own`: the colour of the surface. `part`: how much of it is ice. `off`: out of the surface, `toEye`: both
// of length 1. `right`, `down`: how `at` changes from pixel to pixel.
vec3 GetIce(vec3 own, float part, vec3 at, vec3 right, vec3 down, vec3 off, vec3 toEye)
{
    const float far = 150.0, away = distance(seen, camera.eye);
    part *= clamp((far - away) / 60.0, 0.0, 1.0);
    if (part < 0.02)
        return own;
    off *= dot(off, toEye) < 0.0 ? -1.0 : 1.0;
    const vec3 way = refract(-toEye, off, 1.0 / 1.31), side = abs(off);
    const vec3 inside = way / max(-dot(way, off), 0.3);         // for each unit further down
    // Seen from the side the surface is most like
#define FLAT(v) (side.y >= max(side.x, side.z) ? (v).xz : side.x >= side.z ? (v).zy : (v).xy)
    const vec2 place = FLAT(at) / ICE_TILE, slide = FLAT(inside) / ICE_TILE;
    const vec2 wide = FLAT(right) / ICE_TILE, high = FLAT(down) / ICE_TILE;
    // Each look stands for the way to the next one, or a crack would be a few lines and not a wall.
    const float step_ = ICE_DEEP / float(iceLooks), least = length(slide) * step_ * 0.4, pixel = max(length(wide), length(high));
    const vec2 smearWide = pixel < least ? vec2(least, 0.0) : wide, smearHigh = pixel < least ? vec2(0.0, least) : high;
#define PATTERN(at_, x_, y_) textureGrad(sampler2D(pictures[SLOT(camera.ice, 5)], samplers[4]), at_, x_, y_)
    float left = 1.0;
    vec3 white = vec3(0.0);
    for (int i = 0; i < iceLooks; i++) {
        const float depth = step_ * (float(i) + 0.5);
        const float hit = min(PATTERN(place + slide * depth, smearWide, smearHigh).r * (1.0 - depth / ICE_DEEP) * 0.9, 1.0);
        white += left * hit * exp(-ICE_LOST * depth);
        left *= 1.0 - hit;
    }
    for (int i = 0; i < (iceLooks > 3 ? 2 : 1); i++) {
        const float depth = 0.5 + 1.1 * float(i);
        const float hit = PATTERN((place.yx + slide.yx * depth) * 1.7 + 0.37 * float(i), wide.yx * 1.7, high.yx * 1.7).g * (0.6 - 0.25 * float(i));
        white += left * hit * exp(-ICE_LOST * depth);
        left *= 1.0 - hit;
    }
    const float clouds = PATTERN(place * 0.6 + slide * 0.6 * 1.6, wide * 0.6, high * 0.6).b;
    // In dark ice cracks are not white, as less light gets to them.
    const vec3 crack = min(own * 2.5 + 0.02, vec3(0.75, 0.88, 0.95));
    return mix(own, own * exp(-ICE_LOST * max(clouds * 3.2 - 0.6, 0.0)) * left + white * crack, part);
}
