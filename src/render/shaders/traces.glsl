// What wheels have left in the ground: ruts with raised edges, from a picture that lies over it from above (TraceMap.h). For object.frag, after bump.glsl.
// Each kind of ground gives way in its own manner.
// sRut in MaterialRules.h has the numbers. They lie in memory and not here: to read a table of constants for each pixel cost a GeForce MX130 11 to 15 ms.
struct sRut {
    float deep, bank, tread, soft, ragged, lumps, often, bare, paleBank, wet, glow;
    vec3  tint, under;
};
#if !BOUND
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Ruts { sRut all[]; };
#endif
const vec3 RUT_GLOW = vec3(0.16, 0.5, 0.42);
const float TRACE_TEXEL = 0.06, TRACE_SIZE = 1024.0;                        // as in cTraceMap

vec4 TraceAt(vec2 at) { return textureLod(sampler2D(pictures[SLOT(camera.traces, 7)], samplers[4]), at / (TRACE_TEXEL * TRACE_SIZE), 0.0); }

float HashOfPlace(ivec2 at)
{
    uint a = uint(at.x) * 0x9e3779b1u ^ uint(at.y) * 0x85ebca77u;
    a = (a ^ (a >> 15)) * 0x2c1b3c6du;
    return float((a ^ (a >> 13)) & 0xffffu) * (2.0 / 65535.0) - 1.0;
}

// -1 to 1, smooth from place to place
float GetLump(vec2 at)
{
    const ivec2 whole = ivec2(floor(at));
    vec2 part = at - vec2(whole);
    part *= part * (3.0 - 2.0 * part);
    return mix(mix(HashOfPlace(whole), HashOfPlace(whole + ivec2(1, 0)), part.x), mix(HashOfPlace(whole + ivec2(0, 1)), HashOfPlace(whole + ivec2(1, 1)), part.x), part.y);
}

// x: how high the ground is there, y: how far inside, z: how much it is the edge, w: the lump there
vec4 GetRut(vec2 at, vec4 trace, sRut it)
{
    const float lump = it.ragged + it.lumps > 0.001 ? GetLump(at * it.often) : 0.0;
    const float near_ = trace.a + lump * it.ragged * smoothstep(0.05, 0.3, trace.a);
    const float sunk = smoothstep(0.52 - it.soft, 0.52 + it.soft, near_), edge = smoothstep(0.03, 0.28, near_) * (1.0 - sunk);
    return vec4(it.deep * (edge * it.bank - sunk * (1.0 - trace.g * it.tread) + lump * it.lumps * smoothstep(0.1, 0.4, near_)), sunk, edge, lump);
}

// Bends `bent`, the way the ground faces, and colours it. false = there is nothing. `pixel`: how wide one is there. `shine`: x is for wet, y for glowing
bool AddTraces(vec4 weights, float pixel, inout vec3 bent, inout vec3 tint, inout vec2 shine)
{
#if BOUND       // no ruts with Metal yet
    return false;
#else
    const vec2 off = abs(seen.xz - camera.tracesMiddle);
    const float near_ = (1.0 - smoothstep(0.8, 1.0, max(off.x, off.y) / camera.tracesReach)) * (1.0 - smoothstep(0.12, 0.4, pixel));
    if (near_ <= 0.0)
        return false;
    const vec4 here = TraceAt(seen.xz);
    if (here.a < 0.02)
        return false;
    sRut it = sRut(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, vec3(0.0), vec3(0.0));
    float all_ = 0.0, most = 0.0;
    EACH_LAYER(
        if (weights[i] > 0.001) {
            const float part = weights[i];
            const sRut ground = Ruts(camera.ruts).all[uint(surface.grounds[i])];
            it.deep += ground.deep * part;
            it.bank += ground.bank * part;
            it.tread += ground.tread * part;
            it.soft += ground.soft * part;
            it.ragged += ground.ragged * part;
            it.lumps += ground.lumps * part;
            it.bare += ground.bare * part;
            it.paleBank += ground.paleBank * part;
            it.wet += ground.wet * part;
            it.glow += ground.glow * part;
            it.tint += ground.tint * part;
            it.under += ground.under * part;
            if (part > most)                // a mean of these would move the lumps
                it.often = ground.often;
            most = max(most, part);
            all_ += part;
        }
    )
    const float whole = 1.0 / max(all_, 0.001);
    it.deep *= whole;
    if (it.deep < 0.002)
        return false;
    it.bank *= whole;
    it.tread *= whole;
    it.soft *= whole;
    it.ragged *= whole;
    it.lumps *= whole;
    it.bare *= whole;
    it.paleBank *= whole;
    it.wet *= whole;
    it.glow *= whole;
    it.tint *= whole;
    it.under *= whole;
    const float wide = max(pixel, TRACE_TEXEL);
    const vec2 right = seen.xz + vec2(wide, 0.0), down = seen.xz + vec2(0.0, wide);
    const vec4 middle = GetRut(seen.xz, here, it);
    bent = normalize(bent - vec3(GetRut(right, TraceAt(right), it).x - middle.x, 0.0, GetRut(down, TraceAt(down), it).x - middle.x) * (near_ / wide));
    const vec3 colour_ = mix(it.tint, it.under, it.bare * smoothstep(0.05, 0.5, middle.w));
    const float inside = it.ragged + it.soft > 0.1001 || it.soft < 0.0999 ? middle.y : smoothstep(0.35, 0.65, here.a);      // snow is as it was
    tint = mix(vec3(1.0), colour_, inside * near_ * (1.0 - here.g * it.tread)) * (1.0 + it.paleBank * middle.z * near_);
    shine = vec2(it.wet * inside, it.glow * middle.y * (1.0 - here.g)) * near_;
    return true;
#endif
}
