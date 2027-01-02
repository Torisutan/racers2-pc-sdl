// What wheels have left in the ground: ruts with raised edges, from a picture that lies over it from above (TraceMap.h). For object.frag, after bump.glsl.
// For each kind of ground, as in eGround: hard, snow, sand, mud, grass, gravel
const float RUT_DEEP[6]  = float[](0.0, 0.2, 0.14, 0.16, 0.1, 0.09);      // in units
const float RUT_EDGE[6]  = float[](0.0, 0.4, 0.55, 0.45, 0.25, 0.4);         // what is pushed up beside it, as a part of that
const float RUT_TREAD[6] = float[](0.0, 0.35, 0.3, 0.45, 0.3, 0.15);
const vec3  RUT_TINT[6]  = vec3[](vec3(1.0), vec3(0.6, 0.71, 0.92), vec3(0.7, 0.64, 0.56), vec3(0.42, 0.37, 0.33), vec3(0.5, 0.48, 0.34), vec3(0.58));
const float TRACE_TEXEL = 0.06, TRACE_SIZE = 1024.0;                        // as in cTraceMap

vec4 TraceAt(vec2 at) { return textureLod(sampler2D(pictures[SLOT(camera.traces, 7)], samplers[4]), at / (TRACE_TEXEL * TRACE_SIZE), 0.0); }

// How high the ground is there. `is_`: deep, edge, tread
float GetRut(vec4 trace, vec3 is_)
{
    const float sunk = smoothstep(0.42, 0.62, trace.a), edge = smoothstep(0.03, 0.28, trace.a) * (1.0 - sunk);
    return is_.x * (edge * is_.y - sunk * (1.0 - trace.g * is_.z));
}

// Bends `bent`, the way the ground faces, and colours it. false = there is nothing. `pixel`: how wide one is there
bool AddTraces(vec4 weights, float pixel, inout vec3 bent, inout vec3 tint)
{
    const vec2 off = abs(seen.xz - camera.tracesMiddle);
    const float near_ = (1.0 - smoothstep(0.8, 1.0, max(off.x, off.y) / camera.tracesReach)) * (1.0 - smoothstep(0.12, 0.4, pixel));
    if (near_ <= 0.0)
        return false;
    const vec4 here = TraceAt(seen.xz);
    if (here.a < 0.02)
        return false;
    vec3 is_ = vec3(0.0), colour_ = vec3(0.0);
    float all_ = 0.0;
    EACH_LAYER(
        const int ground = int(surface.grounds[i]);
        is_ += vec3(RUT_DEEP[ground], RUT_EDGE[ground], RUT_TREAD[ground]) * weights[i];
        colour_ += RUT_TINT[ground] * weights[i];
        all_ += weights[i];
    )
    is_ /= max(all_, 0.001);
    colour_ /= max(all_, 0.001);
    if (is_.x < 0.002)
        return false;
    const float wide = max(pixel, TRACE_TEXEL);
    const float middle = GetRut(here, is_), right_ = GetRut(TraceAt(seen.xz + vec2(wide, 0.0)), is_), down_ = GetRut(TraceAt(seen.xz + vec2(0.0, wide)), is_);
    bent = normalize(bent - vec3(right_ - middle, 0.0, down_ - middle) * (near_ / wide));
    tint = mix(vec3(1.0), colour_, smoothstep(0.35, 0.65, here.a) * near_ * (1.0 - here.g * is_.z));
    return true;
}
