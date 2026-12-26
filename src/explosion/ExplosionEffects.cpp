// ExplosionEffects.cpp — the explosion EFFECT classes (PC reconstruction).
// PS2 oracle: Explosion Effects.cpp. See include/Explosion.h for layout + anchors.
// Backend: base (SP6 9782) /O2 — pinned by first clean match.
//
// RENAMED FROM Explosion.cpp AT t1252, AND THE OLD HEADER LINE WAS STALE IN THE SAME BREATH: it
// read "PS2 oracle: Explosion Manager.cpp / Explosion Effects.cpp", but Explosion Manager.cpp was
// split out into ExplosionManager.cpp back at t247. One compiland, one src file.
//
// ⭐ THE RENAME ALSO COLLAPSED A FICTIONAL SECOND PATH. Seven rows carried
// `src = src/effects/ExplosionEffects.cpp`, A FILE THAT HAS NEVER EXISTED, and all seven attest
// `Explosion Effects.cpp` exactly as the bodies here do. They are not a second TU: their addresses
// INTERLEAVE with this file's across one contiguous span 0x00471180..0x004730e0 with nothing else
// between — cExplosionFireball::Initiate 0x004712c0 sits between this file's Render 0x00471280 and
// the next class, and cExplosionScreenFlash::Initialise 0x00472e30 sits immediately before this
// file's own Reinitialise 0x00472f70. All 31 rows now name this file.
//
// ⚠ The seven collapsed rows are IDENTIFIED, not implemented — they are planned additions HERE,
// which is what a `src` on an unreconstructed row means. Nothing was moved and nothing was written.

#include "SoundEffect.h"   // cSoundEffect::StartSound (slot 13) on m_sound
#include "SubFrame.h"
#include "PortableMaths.h"
#include "FloatToInt.h"   // FloatToInt (attested header inline; LR2.MAP lists a copy for Explosion Effects.cpp)
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830
#include "Explosion.h"
#include "Overlay.h"      // cTextureRect
#include "MenuItems.h"    // gOverlayManager (0x00655228) -- cExplosionScreenFlash::Initialise grabs its overlay
#include "GenMobile.h"     // cGeneralMobileFadable -- the debris boulder @+0x1f4 (GetPosition = cMobilePhysics slot 5)
#include "MobilePhysics.h"  // cAtomPhysics::PhysicsDeltaMS
#include "RenderObject.h"   // cBoulderObject::Render
#include "Models.h"   // cBoulderObject::Render
#include "ActiveLights.h"   // cBoulderObject::Render
#include "Random.h"        // cRandomWrapper::GetRandomWrapper
#include "MathsConstants.h"

// ExplosionManager.h holds the two effects without fields, cExplosionCampFire and cExplosionSparks.
#include "ExplosionManager.h"
#include "ExplosionEffects.h"


// --- cExplosionFireball small virtuals (repeating template across the effect subclasses) ---

// cExplosionFireball::Initialise()  (OG 0x00471180, 0x08 bytes) — clear the particle handle.
void cExplosionFireball::Initialise()
{
    particle = 0;
}

// cExplosionFireball::Reinitialise()  (OG 0x00471190, 0x1a bytes) — return the live particle to
// the global manager, then clear the handle. PS2 twin cExplosionFireball::Reinitialise 0x002ebab0.
void cExplosionFireball::Reinitialise()
{
    gParticleManager.FreeParticle(particle);
    particle = 0;
}

// cExplosionFireball::Shutdown()  (OG 0x004718c0, 0x05 bytes) — tail-call the virtual Reinitialise
// (vtable slot 5): `mov eax,[ecx]; jmp [eax+0x14]`.
void cExplosionFireball::Shutdown()
{
    Reinitialise();
}

// [inferred] name and form, as in Flare FX.cpp and Sparkles.cpp: the PS2 copies the colour into a by-value argument.
static inline void SetTint(cParticle *particle, cBGRA tint)
{
    particle->m_tint = tint;
}

// cExplosionFireball::Initiate(const Vector&, float, int, int)  (OG 0x004712c0, 0x18a; PS2 0x002ebcd0) -- arm
// the fireball: lifetime in physics steps (count * scale ms), a 16.16 cursor stepping through `count` atlas
// frames over `scale` ms, then claim a particle: 5x5 quad, size 2, full white, additive, at m_pos, slightly
// pulled toward the camera. Update() then builds the first frame's UVs.
void cExplosionFireball::Initiate(const Vector &pos, float scale, int count, int host)
{
    field18 = 0;
    m_pos = pos;
    field1c = FloatToInt((((float)count * scale) * 0.001f) * (float)cAtomPhysics::PhysicsFPS);
    field20 = 0;
    int step;
    if (scale > 0.0f)
        step = FloatToInt(cAtomPhysics::PhysicsDeltaMS / scale * 65536.0f);
    else
        step = 0;
    field24 = step;
    field28 = count << 16;
    field2c = host;
    particle = gParticleManager.GetParticle();
    if (particle != 0) {
        particle->SetSize(5.0f, 5.0f);
        particle->m_size = 2.0f;
        SetTint(particle, cBGRA(1.0f));
        particle->m_pos = m_pos;
        particle->m_tex = cTextureRect(-1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
        particle->m_mode = TRANSPARENCY_ADDITIVE;
        particle->m_vel = Vector(0.0f, 0.0f, 0.0f);
        particle->m_depthBias = -0.005f;
        Update();
    }
}

// cExplosionFireball::Render()  (OG 0x00471280, 0x31) — submit the live particle to the device.
// The standard two-call effect-render template, third instance after cFireWork (FireWorks.cpp:56)
// and cGeyser (Geyser.cpp:46). SHAPES PINNED FROM --dump-og:
//  (1) EARLY-OUT on `particle` (+0x08), which is then RE-READ for the DrawBatch argument
//      (`mov eax,[esi+8]` appears twice) — never cached in a local.
//  (2) gpRenderer is LOADED TWICE (`mov ecx,[0x549dfc]` before GetZOrder and again after it
//      returns). The NAMED LOCAL is what keeps the second load below the helper call: nesting
//      GetZOrder inside the argument list lets MSVC hoist device/vtable above it (Geyser.cpp).
//  (3) +0x0c is a `Vector` — from GetZOrder's ORACLE-ATTESTED signature (Renderer.h:57-62),
//      reached by offset cast rather than by widening the modelled struct.
//  (4) mode 2 (FireWorks/Geyser both pass 4), and the effect argument is the PARTICLE, not `this`.
void cExplosionFireball::Render()
{
    if (particle != 0) {
        int v = gpRenderer->GetZOrder(&m_pos);
        gpRenderer->AddSorted(RENDER_TYPE_2, 0, particle, v);
    }
}


#include <math.h>
#include "Camera.h"   // gCurrentCamera (0x00679ef0) + cCamera::m_affectsWorld (+0x1cc)

// 0x0052f49c (= 0.25f, PoolConstants.h:56) is NOT declared as an extern here on purpose -- see the
// commutation lever recorded on cExplosionFireball::Update below; this TU spells it as a LITERAL.

// The 20-byte block Update writes into the particle at +0x20: one dword copied straight from the
// effect's +0x2c, then a UV rectangle built from the animation cursor. TU-LOCAL and POSITIONAL --
// nothing attests the field names, and the only evidence for the grouping is the `rep movsd` (ecx=5)
// that copies all five dwords into the particle in one go.
struct sFireballUV {
    int   tex;   // +0x00  <- effect +0x2c, unchanged
    float u0;    // +0x04
    float v0;    // +0x08
    float u1;    // +0x0c  = u0 + 0.25f
    float v1;    // +0x10  = v0 - 0.25f
};

// cExplosionFireball::Update()  (OG 0x004711b0, 0xcd; vtable slot 1) -- per-frame: age the fireball,
// free it when its life runs out, otherwise advance a 16.16 animation cursor and rebuild the
// particle's UV rectangle from it. Returns 0 when the effect is dead, 1 while it is live.
//
// SHAPES PINNED FROM THE LISTING:
//  (1) THE PARTICLE IS READ ONCE (`mov edx,[esi+8]`) and kept in edx all the way to the closing
//      `lea edi,[edx+0x20]` -- a NAMED LOCAL, not the repeated member read Render uses.
//  (2) THE LIFE TEST IS `!=`, on the PRE-INCREMENTED counter: `inc eax` / `cmp eax,ecx` /
//      `mov [esi+0x18],eax` / `jnz`.
//  (3) THE WRAP IS THE 40z RING FORM -- store the sum first, then `if (v >= wrap) v -= wrap;`
//      (`jl` past the subtract, so SIGNED).
//  (4) `sar 0x10` + `and 3` and `sar 0x12` read two fields out of the same 16.16 cursor, which is
//      RE-LOADED from +0x20 after the wrap rather than reused from the register holding the sum.
//  (5) THE 20-BYTE STORE IS ONE STRUCT ASSIGNMENT (`rep movsd`, ecx = 5), and u1/v1 are built by
//      READING BACK u0/v0 from the local (`fld [esp+0x10]` / `fld [esp+0x14]`), not from the x87
//      stack -- so they are member reads in the source, not shared subexpressions.
//  (6) **THE 0.25f MUST BE A LITERAL, NOT AN `extern float`.** Written as
//      `uv.m_uv[1].u = uv.m_uv[0].u + g_quarter52f49c;` VC6 COMMUTES the addition and emits `fld [global]` /
//      `fadd [esp+16]` -- the mirror of the OG's `fld [esp+16]` / `fadd [global]`. Writing the
//      operands the other way round in the source changes NOTHING (measured: identical output), so
//      it is a canonicalisation, not source order. With a LITERAL the source order survives. The
//      subtractions never showed it because `-` does not commute.
int cExplosionFireball::Update()
{
    cTextureRect uv;

    cParticle *p = particle;
    if (p == 0)
        return 0;

    if (++field18 == field1c) {
        gParticleManager.FreeParticle(p);
        particle = 0;
        return 0;
    }

    field20 += field24;
    if (field20 >= field28)
        field20 -= field28;

    uv.m_handle = field2c;
    int c = field20;
    uv.m_uv[0].u = (float)((c >> 16) & 3) * 0.25f;
    uv.m_uv[0].v = 1.0f - (float)(c >> 18) * 0.25f;
    uv.m_uv[1].u = uv.m_uv[0].u + 0.25f;
    uv.m_uv[1].v = uv.m_uv[0].v - 0.25f;
    p->m_tex = uv;
    return 1;
}

// cExplosionScreenFlash::Render()  (OG 0x00472ff0, 0xd7 = 76 insns, no padding -- CONFIRMED by byte
// accounting; vtable slot 2). Owner Explosions.cpp, read from the row.
//
// Fade the full-screen flash overlay by the camera's distance from the blast.
//
// The frame pointer comes from the inlined FloatToInt (0x00473092 fstp/fld/fistp), not from a build switch.
// The squared length is stored inside the test (fld st(0) / fcomp), as in cPS2Renderer::CreateBumpMapDirections.
//
// SHAPES PINNED FROM --dump-og:
//  (1) THE POSITION IS COPIED BY VALUE, not used through the returned pointer: the OG moves three
//      INTEGERS into [ebp-20]/[ebp-16]/[ebp-12] and then `fld`s them back as floats. That is a
//      whole-Vector assignment (27v/28l), and the int-register route is the 28c/28e lever.
//  (2) THE CAMERA'S +0x58 IS AN EMBEDDED SUB-OBJECT, dispatched through slot 5 -- `lea ecx,[eax+88]`
//      paired with `mov eax,[eax+88]` from the SAME base, exactly 28n's test. The former sDebrisPosVT view
//      declared above for cExplosionSmokingDebris is the same shape at the same offset and slot, so
//      it is REUSED rather than duplicated.
//  (3) THE LENGTH IDIOM IS ALREADY SOLVED IN THE TREE: src/camera/CinematicOperator.cpp:651 uses
//      `(float)sqrt(dz*dz + dy*dy + dx*dx)` under `#pragma intrinsic(sqrt)` and its comment records
//      the very sequence seen here (`fld st(0)` / `fmul st,st(1)` / `fld st(2)` / `fmul st,st(3)` /
//      `faddp` / `fld st(3)` / `fmul st,st(4)` / `faddp` / `fsqrt`). Summation order is dz, dy, dx.
//  (4) THREE EXITS, and their targets were computed by hand: the camera guard jumps PAST the
//      `fstp st(0)` (nothing is on the x87 stack yet) into the hide tail; the `+0x20 != 1` guard
//      jumps straight to the epilogue with NO hide call at all; and only the `fcom` guard lands ON
//      the `fstp st(0)`, because there the faded value is still live and must be popped.
void cExplosionScreenFlash::Render()
{
    if (gCurrentCamera->m_affectsWorld == 0) {
        overlay->SetVisibility(0);
    } else if (m_hasPos == 1) {
        const Vector &p = *gCurrentCamera->GetPosition();
        Vector d = p;
        d -= m_pos;
        float dist;
        if ((dist = d.GetLengthSquared()) > 0.01f)
            dist = (float)sqrt(dist);
        else
            dist = 0.0f;
        float a = (1.0f - dist / m_range) * m_level;
        if (a > 0.0f) {
            overlay->SetAlpha((unsigned char)FloatToInt(a * 255.0f));
            overlay->SetVisibility(1);
        } else {
            overlay->SetVisibility(0);
        }
    }
}

// --- cExplosionSmokingDebris ---

// The debris render object at +0x1f4 EMBEDS a sub-object at +0x58 whose first dword is its own vptr.
// The OG proves it is embedded rather than a pointer: it takes the ADDRESS with `lea ecx,[eax+88]`
// while loading the vptr with `mov eax,[eax+88]` -- both from the same base. A pointer member would
// have loaded the pointer once instead. Slot 5 (+0x14) hands back the debris position.
// (The former sDebrisPosVT view is gone: both callers use the real classes' GetPosition.)

// cExplosionSmokingDebris::Render()  (OG 0x00472490, 0x33 = 19 insns, no padding -- the row's size was
// flagged UNVERIFIED by the 28i sweep and is CONFIRMED here by byte accounting; vtable slot 2).
// Owner Explosions.cpp, checked from the row rather than assumed from the class name.
//
// The PLAIN two-call render template (28h, third instance in this TU) with one twist: the position
// argument is not a field but the return of a VIRTUAL CALL on that embedded sub-object.
//
// SHAPES: (1) the NAMED LOCAL for the depth key is load-bearing -- it keeps the SECOND `gpRenderer`
// load BELOW the GetZOrder call; nesting the call in DrawBatch's argument list lets MSVC hoist the
// device load above it (Geyser.cpp measured 13 control-flow diffs from exactly that).
// (2) ONE exit, no guards, so no shared-vs-separate epilogue question arises here.
void cExplosionSmokingDebris::Render()
{
    int v = gpRenderer->GetZOrder(m_debris->GetPosition());
    gpRenderer->AddSorted(RENDER_TYPE_4, 0, this, v);
}

// cExplosionSmokingDebris::Initialise()  (OG 0x00472110, 0x0f bytes) — clear the whole particle
// array; the constant-size fill compiles to `rep stosd`. PS2 twin 0x002ed350.
void cExplosionSmokingDebris::Initialise()
{
    for (int i = 0; i < 110; i++)
        particles[i] = 0;
}

// cExplosionSmokingDebris::Shutdown()  (OG 0x004725a0, 0x26 bytes) — free every one of the 110
// particle slots (fixed-count down-counter do-while). PS2 twin 0x002ed9b0.
void cExplosionSmokingDebris::Shutdown()
{
    for (int i = 0; i < 110; i++) {
        gParticleManager.FreeParticle((cParticle *)particles[i]);
        particles[i] = 0;
    }
}

// Three TU-local views for call shapes THIS function makes that no shared header models. They are
// cast-only (no object of any of them is ever constructed), so they cannot perturb any layout.
//



// [inferred] A draw from the race's own stream, always 0 while m_randomEnabled is clear (PS2 0x2edbc4..0x2edc34 and seven more).
static inline float CriticalRand(cRandomWrapper *random, float range)
{
    return random->m_randomEnabled == 0 ? 0.0f : random->a0.rand() * range;
}

// [inferred] The twin of cMobilePhysics::SetVel: PS2 and retail keep one physics pointer over all four steps, and
// RigidPhysics.cpp has the same sequence.
inline void cMobilePhysics::SetAngVel(const Vector &angVel)
{
    m_angMomentum = angVel;
    Matrix inverse;
    inverse.Invert(m_matD8);
    m_angMomentum *= inverse;
    UpdateVelAndw();
}

// [inferred, inlining evidence only] A step before cMobilePhysics::SetVel: retail calls Vector::operator*=(float) from it here
// (0x004727c6), and expands it in the five other SetVel (0x00447e50).
static inline void SetVel(cBoulderObject *body, const Vector &vel)
{
    body->SetVel(vel);
}

// cExplosionSmokingDebris::Initiate(const Vector&,cModel*,float,int,int,float,float)
//   (OG 0x004725d0, 0x32c bytes, `ret 0x1c`; PS2
//    Initiate__23cExplosionSmokingDebrisFRC6VectorP6cModelfiiff). Arm one pooled debris element:
//    seed its velocity and angular velocity, aim it, hand it its model, and wake it up.
//
// SEMANTICS. The burst direction is a point on a sphere: `azim` is an azimuth, `polar` a polar angle
// offset by PI so that a zero `spread` lands the debris straight UP, and `scale` is the speed. Each
// of the eight RNG draws is guarded by the wrapper flag at +0x48 -- with the flag clear the game runs
// DETERMINISTIC and the draw is a hard 0.0f, so a deterministic build gets a straight-up burst with no
// jitter at all. `lifetime` is turned into a count of physics STEPS via PhysicsDeltaMS, and the step
// count selects one of two regimes: stepping debris spins at -1 with a 50.0f ceiling, non-stepping
// debris uses 0xffff8000 and 10.0f. `spin` is packed as (spin << 16) - 1 at +0x1e0.
void cExplosionSmokingDebris::Initiate(const Vector &pos, cModel *model, float lifetime,
                                       int spin, int count, float scale, float spread)
{
    float jitter = scale * 0.2f;
    m_1d8 = 0;

    int step;
    if (lifetime > 0.0f) {
        step = FloatToInt((cAtomPhysics::PhysicsDeltaMS / lifetime) * 65536.0f);
    } else {
        step = 0;
    }

    m_animStep = step;
    m_animWrap = (spin << 0x10) - 1;
    m_texHandle = count;
    m_age = 0;
    m_nextPuff = 0;
    m_time = 0;
    if (step != 0) {
        m_puffInterval = 50.0f;
        m_colour = 0xffffffff;
        m_lifetime = (float)cAtomPhysics::PhysicsFPS * 20.0f;
        m_sound->StartSound();   // cSoundEffect slot 13 (+0x34)
    } else {
        m_puffInterval = 10.0f;
        m_colour = 0xffff8000;
        m_lifetime = (float)cAtomPhysics::PhysicsFPS * 10.0f;
    }

    float azim = CriticalRand(gRandom(), PI + PI);
    float polar = CriticalRand(gRandom(), spread) + PI;
    // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
    float jitterZ = CriticalRand(gRandom(), jitter);
    float jitterY = CriticalRand(gRandom(), jitter);
    float jitterX = CriticalRand(gRandom(), jitter);
    Vector jitterVel(jitterX, jitterY, jitterZ);
    Vector vel;
    vel.x = (float)Sin(azim) * (float)Sin(polar) * scale;
    vel.y = -((float)Cos(polar) * scale);
    vel.z = (float)Cos(azim) * (float)Sin(polar) * scale;
    vel += jitterVel;
    SetVel(GetDebrisObject(), vel);

    // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
    float spinZ = CriticalRand(gRandom(), 10.0f);
    float spinY = CriticalRand(gRandom(), 10.0f);
    float spinX = CriticalRand(gRandom(), 10.0f);
    GetDebrisObject()->SetAngVel(Vector(spinX, spinY, spinZ));

    GetDebrisObject()->SetPosition(pos);
    GetDebrisObject()->m_renderObject->m_model = model;
    GetDebrisObject()->m_occlRadius = GetDebrisObject()->m_renderObject->m_model->GetRadius();
    ToggleDebrisObject(1);

    for (int i = 0; i < 110; i++)
        particles[i] = 0;
    m_pos = pos;
    Update();
}

// cExplosionBlastRing::Initialise()  (OG 0x00471b80, 0x3d bytes) — reset all 24 ring-segment
// records to the default pattern. Floats (1.0f) stored as their integer bit pattern held in a
// register, matching OG's `mov ecx,0x3f800000` + reuse. PS2 twin 0x002ec9e0.
void cExplosionBlastRing::Initialise()
{
    for (int i = 0; i < 0x18; i++) {
        m_quads[i].m_material = -1;
        m_quads[i].v[0].u = 0.0f;
        m_quads[i].v[1].u = 1.0f;
        m_quads[i].v[2].u = 0.0f;
        m_quads[i].v[3].u = 1.0f;
        m_quads[i].v[0].v = 0.0f;
        m_quads[i].v[1].v = 0.0f;
        m_quads[i].v[2].v = 1.0f;
        m_quads[i].v[3].v = 1.0f;
        m_quads[i].m_mode = 4;
    }
}

// cExplosionBlastRing::Update()  (OG 0x00471bc0, 0x62 bytes; PS2 0x002ecab0) — per-frame ring advance:
// bump the phase float @+0xa94 by its rate @+0xaa0 (kept live on the x87 stack for the final test), bump
// the alpha float @+0xaa4 by @+0xaa8, advance the int cursor @+0xaac by @+0xab0 wrapping at @+0xab4, then
// report still-alive = (phase @+0xa94 < limit @+0xa98). Operand order matches OG's fld/fadd (rate first);
// the int-wrap compare is `aac >= ab4` (aac left) to match OG `cmp eax,edx; jl`.
// PAL 0x2ecab0 fixes the member-update order. PC 0x471bc0 tests the less-than flag,
// returning zero on its fall-through path and one at the branch target. Keep the
// explicit not-less-than exit (including the PC unordered comparison behavior).
// SP5: all 24 instructions byte-identical after replacing the former synthetic phase local.
int cExplosionBlastRing::Update()
{
    m_radius = m_radius + m_growth;
    m_aa4 = m_aa4 + m_aa8;
    m_cursor += m_cursorStep;
    if (m_cursor >= m_cursorWrap)
        m_cursor -= m_cursorWrap;
    if (!(m_radius < m_maxRadius))
        return 0;
    return 1;
}

// cExplosionBlastRing::Render()  (OG 0x00471c30, 0x308 = 776 bytes / 243 insns, no data in the tail --
// 8 bytes of 0x90 pad and the next body is Initiate 0x00471f40; PS2 twin 0x002ecb20, LR2.MAP:17675).
// Vtable slot 2 of the effect family (0x00532ea0 holds this address). __thiscall, no args, plain ret.
//
// Two loops over a 50-Vector STACK array (0x258 of the 0x280 frame): loop 1 lays out a closed 25-angle
// ring at inner radius +0xa94 and outer radius +0xa94 + +0xa9c, one fsin/fcos pair feeding both radii;
// loop 2 scatters 4 vertices per ring-segment record (stride 0x70, base +0x08 -- FOUR bytes earlier than
// the header comment's +0x0c, which is the same bytes seen from the other side) plus a per-vertex colour,
// then submits each record: cRenderer::GetZOrder(&record.pos[0]) + sRenderContext::DrawBatch(3, 0, rec, z)
// on gpRenderer->device (+0x7c). Both calls are INSIDE the 24-iteration loop.
//
// SHAPES THAT ARE LOAD-BEARING (each one is an instruction sequence, not a style choice):
//  (1) THE ANGLE STEP IS COMPUTED, NOT FOLDED: fld [0x00532d3c] / fadd st(0),st / fmul [0x00532d50] is
//      three instructions off two POOLED slots. Any literal 2*PI/24 mints a different .rdata slot and
//      collapses the three to one -- a real diff, not a cosmetic one.
//  (2) `this` STAYS IN ECX: +0xa94 is dereferenced INSIDE loop 1 (fmul [ecx+a94] twice per iteration) and
//      three more times in the fade block. Hoisting the radius into a local swaps four operands.
//  (3) THE Y COMPONENT IS A SELF-MOVE, twice per iteration (load the dword just stored, store it back).
//      PS2 renders the same two slots as pfVar2[1] = pfVar2[1] + 0.0. No fadd on PC -- keep it a dword copy.
//  (4) Both colours are copied into locals and faded with cBGRA::operator*=(float) (BGRA.h, LR2.MAP
//      __amu__5cBGRAFf); its inlined FloatToInt and clamp appear twice.
//  (5) The NAMED GetZOrder local keeps the second gpRenderer load below the call (see :63 and Geyser.cpp).
// NEAR-OK: the one difference is the angle step, fld st(2); faddp in retail against fadd st,st(2) here. Copying
// the step into a second local first gives the retail bytes, but nothing in either binary supports that copy.
void cExplosionBlastRing::Render()
{
    Vector ring[50];
    Vector *p = ring;
    float angStep = (PI + PI) * (1.0f / 24.0f);
    int material = m_materials[m_cursor >> 16];
    const float radius = InSubFrame(m_radius, m_growth);     // port: between two steps
    float outer = m_width + radius;
    float half = m_maxRadius * 0.5f;   // OG: fld [ecx+a98] THEN fmul the pool 0.5f

    if (m_follow != 0)                   // a follow-target refreshes the centre in place
        m_centre = *m_follow;

    Vector *centre = &m_centre;
    float angle = 0.0f;
    for (int i = 0; i < 25; i++, angle += angStep) {   // 25 angles x 2 radii = a CLOSED ring (v25 == v0)
        // PS2 0x2ecb20 renders the ring update as Vector += with a literal 0.0 y (pfVar2[1] = pfVar2[1] + 0.0):
        // the inline operator+= is what keeps the OG's y self-moves (mov esi,[eax-8] / mov [eax-8],esi).
        float sn = (float)Sin(angle);
        *p = *centre; p++;
        float cs = (float)Cos(angle);
        p[-1] += Vector(sn * radius, 0.0f, cs * radius);
        *p = *centre; p++;
        p[-1] += Vector(sn * outer, 0.0f, cs * outer);
    }

    float fade;
    if (radius < half)
        fade = 1.0f;
    else
        fade = 1.0f - (radius - half) / half;
    cBGRA ca = m_colour1;
    cBGRA cb = m_colour2;
    ca *= fade;
    cb *= fade;
    sRenderQuad *rec = m_quads;
    for (int k = 0; k < 24; k++, rec++) {
        rec->v[0].pos = ring[k * 2 + 1];
        rec->v[1].pos = ring[k * 2 + 3];
        rec->v[2].pos = ring[k * 2];
        rec->v[3].pos = ring[k * 2 + 2];
        rec->m_material = material;
        for (int j = 0; j < 4; j++)
            rec->v[j].colour = (j & 2) ? ca : cb;
        int z = gpRenderer->GetZOrder(&rec->v[0].pos);
        gpRenderer->AddSorted(RENDER_TYPE_3, 0, rec, z);
    }
}

// --- cExplosionScreenFlash (thin overlay-driver) ---

// cExplosionScreenFlash::Initialise()  (OG 0x00472e30, 0x13d; PS2 0x002ee770) -- grab the full-screen flash
// overlay: a unit quad (0,0)-(1,1), untextured (handle -1, UVs (0,1)-(1,0)), colour 0xffff8000, mode 3 on
// layer 0, and keep it hidden until Init4730e0 arms it.
void cExplosionScreenFlash::Initialise()
{
    sOverlayProps props;
    props.colour = 0xffff8000;
    props.flags = 0;
    props.cameraType = 3;
    props.texture = cTextureRect(-1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    props.corner[0] = sPoint(0.0f, 0.0f);
    props.corner[1] = sPoint(1.0f, 1.0f);
    props.i44 = 3;
    overlay = gOverlayManager.GetOverlay(props);
    overlay->SetVisibility(0);
}

// cExplosionScreenFlash::Reinitialise()  (OG 0x00472f70, 0x0b bytes) — overlay->Reset(0). PS2 0x2ee960.
void cExplosionScreenFlash::Reinitialise()
{
    overlay->SetVisibility(0);   // 0x004b2e20 cOverlay::SetVisibility
}

// cExplosionScreenFlash::Shutdown()  (OG 0x004730d0, 0x08 bytes) — tail-call overlay->Shutdown():
// `mov ecx,[ecx+8]; jmp 0x004b2e00`.
void cExplosionScreenFlash::Shutdown()
{
    overlay->Free();   // 0x004b2e00 cOverlay::Free
}

// cExplosionScreenFlash::Update()  (OG 0x00472f80, 0x65 bytes; PS2 0x2ee970) -- age the screen flash:
// while the level at +0x0c is still positive, push it to the overlay as an 8-bit alpha, keep the
// overlay visible, subtract one fade step and report still-active; otherwise hide the overlay and
// report dead.
//
// NAME BY PS2 ORDER between two ROWED anchors of the same class (Reinitialise 0x2ee960 -> Update
// 0x2ee970 -> Render 0x2eea50 on PS2; 0x00472f70 -> HERE -> 0x00472ff0 on PC), corroborated by arity:
// the OG ends in a BARE `ret`, matching the no-arg `Update__21cExplosionScreenFlashFv` symbol. The
// other unrowed no-arg candidates do not fit that slot -- Initialise is 492 PS2 bytes and the ctor 48.
//
// The +0x0c / +0x10 field roles are ATTESTED by Init4730e0 above, which stores its `a` parameter at
// +0x0c and its `fadeStep` at +0x10; raw casts here match this TU's existing style.
//
// The float->int is the dev inline FloatToInt (include/FloatToInt.h): `fstp [ebp-4]; fld [ebp-4];
// fistp [ebp-8]` through stack slots, NOT `__ftol` -- which is what forces the `push ebp; mov ebp,esp`
// frame. Same helper as cEffectFlameTrails::Reset in src/effects/FlameTrail.cpp.
//
// The `fcomp` is against a MEMORY operand and the only register-form x87 byte in the body is
// `df e0` (fnstsw ax), which the operand-form triage permits.
int cExplosionScreenFlash::Update()
{
    if (m_level > 0.0f) {
        overlay->SetAlpha((unsigned char)FloatToInt(m_level * 255.0f));   // 0x004b3050 cOverlay::SetAlpha
        overlay->SetVisibility(1);             // 0x004b2e20 cOverlay::SetVisibility
        m_level = m_level - m_fadeStep;
        return 1;
    }
    overlay->SetVisibility(0);
    return 0;
}

// cExplosionScreenFlash::Init4730e0(unsigned, float, float, const Vector *, float)
// (OG 0x004730e0, 0x57 bytes, ends 0x00473137 then NINE `90`) -- arm the flash: recolour the overlay,
// store the fade parameters, and latch the world position when one is supplied.
//
// `ret 0x14` = five dword arguments, exactly the declaration Explosion.h already carried and exactly
// what InitiateScreenFlash forwards.
//
// THE FIRST ARGUMENT IS PASSED BY VALUE AND ITS ADDRESS IS TAKEN: `lea eax,[esp+8]` (the parameter
// SLOT, not a value loaded out of it) feeding `mov ecx,[esi+8]` / `call 0x004b3040`. 0x004b3040 is
// cOverlay::SetColour(const cBGRA &) -- byte-matched in src/overlay/Overlay.cpp -- so the reference
// binds directly to this function's own by-value colour. That INDEPENDENTLY CONFIRMS 31r's deferred
// refinement (the oracle spells parameter 1 `cBGRA` BY VALUE, not `unsigned`); the four bytes are
// identical either way, so the declaration is left alone and the cast carries the type.
//
// THE SOURCE STORES IN PARAMETER ORDER; THE OG'S EMITTED ORDER IS A ROTATION OF IT. MSVC loads all
// three into eax/ecx/edx before writing any of them back, and in doing so emits them as
// +0x24, +0x0c, +0x10 -- i.e. emitted[0] = source[2], emitted[1] = source[0], emitted[2] = source[1].
// Writing the OG's *emitted* order into the source was the one probe this function needed (78.6% ->
// 100.0%): it produced the same rotation applied twice. Read the rotation, then invert it.
//
// The position copy is a WHOLE-VECTOR ASSIGNMENT: three INTEGER register moves through a
// `lea ecx,[esi+0x14]` cursor, with the +0x20 flag store SCHEDULED BETWEEN the second and third
// element. Fields are reached by offset cast, the same idiom Render() already uses on this class.
void cExplosionScreenFlash::Init4730e0(cBGRA colour, float a, float fadeStep, const Vector *at,
                                       float out)
{
    overlay->SetColour(colour);
    m_level = a;
    m_fadeStep = fadeStep;
    m_range = out;
    if (at != 0) {
        m_pos = *at;
        m_hasPos = 1;
    } else {
        m_hasPos = 0;
    }
}

// --- cExplosionHotFragments small virtuals (particle-array variants of the template) ---


#define MAX(a, b)   (((a) > (b)) ? (a) : (b))   // [inferred], as in FlameTrail.cpp

// cExplosionHotFragments::Render()  (OG 0x004715d0, 0x108; PS2 0x002ec1a0) -- queue the burst when the sphere around
// it is in view: distance from the centre to the first fragment plus that fragment's larger side.
// Residual: one compare of the inlined plane loop sits two instructions later in retail.
void cExplosionHotFragments::Render()
{
    if (count > 0) {
        Vector d = m_pos;
        d -= particles[0]->m_pos;
        float radius = MAX(particles[0]->m_f38, particles[0]->m_f3c) + d.GetLength();
        if (IsSphereInside(gCurrentCamera->m_cullingPlanes, &m_pos, radius)) {
            int v = gpRenderer->GetZOrder(&m_pos);
            gpRenderer->AddSorted(RENDER_TYPE_4, 0, this, v);
        }
    }
}

// cExplosionHotFragments::RenderDirectly(void*)  (OG 0x004716e0, 0x1d9; PS2 0x002ec270) -- draw every hot
// fragment in one particle batch. Brightness envelope over the burst: the first quarter of `life` fades a
// steady glow out while the shimmer fades in; up to 65% only the shimmer shows; the last 35% fades it out.
// Sixteen tints step the shimmer phase by 2pi/16 from `fade`; fragment i takes tint i & 15.
void cExplosionHotFragments::RenderDirectly(void *)
{
    float phase = fade;
    float glowScale, shimmer, glow;
    float rise = life * 0.25f;
    if (rise > age) {
        glowScale = 1.0f;
        shimmer = age / rise;
        glow = 1.0f - shimmer;
    } else {
        float hold = life * 0.65f;
        if (hold > age) {
            glowScale = 0.0f;   // the port: unset in retail
            glow = 0.0f;
            shimmer = 1.0f;
        } else {
            float k = (age - hold) / (life * 0.35f);
            glowScale = 0.0f;
            shimmer = 1.0f - k;
            glow = k;
        }
    }
    glow = glow * glowScale;
    cBGRA tints[16];
    for (int i = 0; i < 16; i++) {
        tints[i] = m_colour;
        float wave = (float)Sin(phase) * 0.5f;
        tints[i] *= (wave + 0.5f) * shimmer + glow;
        phase = (PI + PI) * 0.0625f + phase;
    }
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);
    cParticle *first = particles[0];
    float width = first->m_f38;
    float size = first->m_size;
    gpRenderer->SetupParticleRendering(first->m_tex.m_handle, first->m_mode, width, size);
    for (int j = 0; j < count; j++) {
        cBGRA tint = tints[j & 15];
        particles[j]->m_tint = tint;
        gpRenderer->RenderParticle(*particles[j]);
    }
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
}

// PS2 0x002ec590; folded with the fireball one
void cExplosionHotFragments::Shutdown()
{
    Reinitialise();
}

// cExplosionHotFragments::Update()  (OG 0x004714d0, 0xf3; vtable slot 1) -- age the burst; when it
// outlives its lifetime free every particle and report dead, otherwise integrate each particle and
// advance the fade. Returns 0 when the effect is finished, 1 while it is live.
int cExplosionHotFragments::Update()
{
    float t = age + 1.0f;
    age = t;
    if (t >= life) {
        int i = 0;
        cParticle **p = particles;
        if (count > 0) {
            do {
                gParticleManager.FreeParticle(*p);
                *p = 0;
                i++;
                p++;
            } while (i < count);
        }
        count = 0;
        return 0;
    }

    cParticle **particle = particles;
    for (int j = 0; j < count; j++, particle++) {
        (*particle)->Move();
        (*particle)->m_vel *= 0.99f;
        (*particle)->m_vel += Vector(0.0f, -0.0005f, 0.0f);
    }
    fade = fadeRate + fade;
    return 1;
}

// cExplosionHotFragments::Initialise()  (OG 0x00471450, 0x30 bytes) — clear all live particle slots.
void cExplosionHotFragments::Initialise()
{
    int i = 0;
    cParticle **p = particles;
    if (count > 0) {
        do {
            *p = 0;
            i++;
            p++;
        } while (i < count);
    }
    count = 0;
}

// cExplosionHotFragments::Reinitialise()  (OG 0x00471480, 0x42 bytes) — free every live particle,
// then clear. PS2 twin cExplosionHotFragments::Reinitialise 0x002ebfb0.
void cExplosionHotFragments::Reinitialise()
{
    int i = 0;
    cParticle **p = particles;
    if (count > 0) {
        do {
            gParticleManager.FreeParticle(*p);
            *p = 0;
            i++;
            p++;
        } while (i < count);
    }
    count = 0;
}

// [inferred] 0 up to `scale` from the second stream. Clouds.cpp and WeaponShockwave.cpp (which draws the same two angles) have the
// helper with the same arguments; `value` as in Clouds.cpp.
static inline float NonCriticalRand(cRandomWrapper *random, float scale)
{
    float value = random->GetNonCriticalRandFloat(scale);
    return value;
}

// cExplosionHotFragments::Initiate(const Vector&,float,float,int,int,cBGRA,float)  (OG 0x004718d0, 0x2a3;
// PS2 0x002ec5a0) -- arm the burst: centre, tint (forced opaque), lifetime and shimmer rate, then claim up to
// `count` particles (fewer below detail level 8, never over the 1000 slots). Each fragment is a `size` quad at
// the centre flying out along a random direction on the sphere at `speed`, plus a per-axis jitter of a fifth
// of the speed. Same velocity construction as cExplosionSmokingDebris::Initiate below.
void cExplosionHotFragments::Initiate(const Vector &pos, float speed, float lifetime, int host, int number,
                                      cBGRA colour, float size)
{
    float jitter = speed * 0.2f;
    m_pos = pos;
    size = size * 0.25f;
    this->life = lifetime;
    m_colour = colour;
    m_colour.a = 0xff;
    age = 0;
    fade = 0;
    fadeRate = cAtomPhysics::PhysicsDeltaTime * (PI * 4.0f);
    if (gpRenderer->m_detailLevel < 8)
        number = FloatToInt((1.0f - (float)(8 - gpRenderer->m_detailLevel) * 0.09f) * (float)number);
    if (number > 1000)
        number = 1000;

    int i = 0;
    cParticle **slot = particles;
    for (; i < number; i++) {
        cParticle *p = gParticleManager.GetParticle();
        *slot = p;
        if (p == 0)
            break;
        // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
        float offsetZ = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.0f, jitter);
        float offsetY = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.0f, jitter);
        float offsetX = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.0f, jitter);
        Vector offset(offsetX, offsetY, offsetZ);
        (*slot)->SetSize(size, size);
        (*slot)->m_size = 0.05f;
        (*slot)->m_pos = m_pos;
        (*slot)->m_tex = cTextureRect(host, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
        (*slot)->m_mode = TRANSPARENCY_ADDITIVE;
        float azim = NonCriticalRand(gRandom(), PI + PI);
        float polar = NonCriticalRand(gRandom(), PI + PI);
        Vector vel;
        vel.x = speed * ((float)Sin(azim) * (float)Sin(polar));
        vel.y = speed * -(float)Cos(polar);
        vel.z = speed * ((float)Sin(polar) * (float)Cos(azim));
        vel += offset;
        (*slot)->m_vel = vel;
        slot++;
    }
    this->count = i;
    Update();
}

// cExplosionSmokingDebris::Reinitialise()  (OG 0x00472120, 0x88 bytes; PS2 0x002ed380) — free and null all 110
// pooled particles (@+0x8), then restart the debris render object (@+0x1f4): make it visible (flag bit0 @+0x8),
// re-init it (vtable slot 4), reset its timers (@+0x180/+0x184), mark it dirty (bit22 @+0x8), and re-toggle it on.
void cExplosionSmokingDebris::Reinitialise()
{
    for (int i = 0; i < 0x6e; i++) {
        gParticleManager.FreeParticle((cParticle *)particles[i]);
        particles[i] = 0;
    }
    m_debris->m_State.SetActive(1);
    m_debris->InitialiseObject();
    cBoulderObject *obj = m_debris;
    obj->m_hitGround = 0;
    obj->m_fadeAmount = 0;
    m_debris->m_State.SetFlag22(1);
    ToggleDebrisObject(0);
}

// cExplosionSmokingDebris::ToggleDebrisObject(int)  (OG 0x00472c80, 0xde bytes; PS2 0x002ee480) — show/hide the
// debris render object (@+0x1f4) and toggle its collision. on==1: clear the 3 hide-flag bits (8/4/2 @obj+8; when
// bit3 is cleared also set the always-on-top bit 0x2000000), enable collisions (@obj+0x60), reset timers
// (@+0x180/+0x184). else: set the 3 hide bits and disable collisions.
void cExplosionSmokingDebris::ToggleDebrisObject(int on)
{
    cBoulderObject *obj = m_debris;
    cCollisionObject *collObj = obj->m_collObj;
    if (on == 1) {
        obj->m_State.SetSleepingRender(0);
        m_debris->m_State.SetSleepingUpdate(0);
        m_debris->m_State.SetFlag1(0);
        cCollisionSystem::EnableCollisions(collObj);
        cBoulderObject *o = m_debris;
        o->m_hitGround = 0;
        o->m_fadeAmount = 0;
        return;
    }
    obj->m_State.SetSleepingRender(1);
    m_debris->m_State.SetSleepingUpdate(1);
    m_debris->m_State.SetFlag1(1);
    cCollisionSystem::DisableCollisions(collObj);
}

// cExplosionSmokingDebris::RenderDirectly(void*)  (OG 0x004724d0, 0xcf bytes; PS2
// RenderDirectly__23cExplosionSmokingDebrisFPv 0x002ed870) -- draw the 110-slot debris particle bank.
// Open the batch (mode 5), SCAN for the first live particle and bind the batch from ITS parameters, then
// draw the remaining live particles from that point on -- with a per-particle texture setup when the
// debris object @+0x1dc is present, without it when it is not. Close with mode 6.
// The two `fld`/`fstp` pairs in the OG are float COPIES (by-value args to BeginBatch), not arithmetic.
// NOTE the scan and the draw loops SHARE their induction: the draw loop starts at whatever index the
// scan stopped at, and the OG derives its trip count as `0x6e - i` -- so they must be one `i`.
void cExplosionSmokingDebris::RenderDirectly(void * /*ctx*/)
{
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);

    int i = 0;
    cParticle **slot = particles;
    for (; i < 110; i++, slot++) {
        if (*slot != 0) {
            float width = (*slot)->m_f38;
            float size = (*slot)->m_size;
            gpRenderer->SetupParticleRendering(m_texHandle, (*slot)->m_mode, width, size);
            break;
        }
    }

    if (m_animStep == 0) {
        for (; i < 110; i++, slot++)
            if (*slot)
                gpRenderer->RenderParticle(**slot);
    } else {
        for (; i < 110; i++, slot++)
            if (*slot) {
                SetupParticleTexture(*slot);
                gpRenderer->RenderParticle(**slot);
            }
    }

    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
}

// ---------------------------------------------------------------------------------------------
// cExplosionBlastRing::Initiate(const Vector&, float, float, float, int, float, int, int*, cBGRA, cBGRA,
// const Vector*)  (OG 0x00471f40, 0x1ca bytes; PS2 @0x2ed020) -- body-confirmed against the twin.
//
// Seed a blast-ring burst. The ring is anchored to `follow` when one is supplied and to `pos` otherwise --
// note it stores the POINTER at +0xac4 either way, so a following ring keeps tracking its target while a
// static one just keeps a copy of the position it was seeded from.
//
// The fade increment at +0xab0 is 16.16 FIXED POINT: PhysicsDeltaMS / lifetime gives the fraction consumed
// per physics step, and *65536 turns it into the increment a 16.16 accumulator adds each tick. A lifetime
// of 0 or less means "no fade" (increment 0) rather than a divide by zero.
//
// When BOTH colours are passed as 0 the ring picks one of three presets at random: red, green, or blue --
// each paired with a white-ish second colour except blue, which pairs with magenta. The RNG is the shared
// cRandomWrapper LCG, stepped inline here rather than through a helper.
void cExplosionBlastRing::Initiate(const Vector &pos, float radius, float width, float growth,
                                   float stored_aa8,
                                   float lifetime, int a, int *b, cBGRA c1, cBGRA c2,
                                   const Vector *follow)
{
    m_follow = follow;
    if (follow == 0)
        follow = &pos;
    m_centre = *follow;

    m_maxRadius = radius;
    m_width = width;
    m_growth = radius / growth;
    m_radius = width * 0.1f;
    m_aa8 = stored_aa8;
    m_aa4 = 0;
    m_cursor = 0;
    m_cursorStep = lifetime > 0.0f ? FloatToInt(cAtomPhysics::PhysicsDeltaMS / lifetime * 65536.0f) : 0;
    m_cursorWrap = a << 16;
    m_materials = b;

    if (c1 == cBGRA(0) && c2 == cBGRA(0)) {
        switch (FloatToInt(cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 4.0f)) {
        case 0:
            m_colour1 = cBGRA(0xffff0000u);
            m_colour2 = cBGRA(0xffffff00u);
            break;
        case 1:
            m_colour1 = cBGRA(0xff00ff00u);
            m_colour2 = cBGRA(0xffffff00u);
            break;
        case 2:
            m_colour1 = cBGRA(0xff0000ffu);
            m_colour2 = cBGRA(0xffff00ffu);
            break;
        default:
            m_colour1 = cBGRA(0xff0000ffu);
            m_colour2 = cBGRA(0xffffff00u);
            break;
        }
    } else {
        m_colour1 = c1;
        m_colour2 = c2;
    }
    Update();
}

// The five-dword block a particle carries at +0x20: its texture plus a UV rectangle. Written as one
// unit -- the OG builds it in stack slots and copies it across with a five-dword rep movsd, which is a
// whole-struct assignment, so it is modelled as a struct rather than five separate stores.

// cExplosionSmokingDebris::SetupParticleTexture(cParticle*)  OG 0x00472b70 size 0x104; oracle
// [inferred] A random value within +-range: the six draws of GetNewParticle are one expression, evaluated z, y, x (PS2
// 0x2edffc..0x2ee120); PC `lea ecx,[eax+20]` before each rand() call needs the wrapper passed to an inline.
static inline float RandomSpread(cRandomWrapper *random, float range) { return random->a1.rand() * (range + range) - range; }

// cExplosionSmokingDebris::GetNewParticle()  (OG 0x00472900, 0x26e; PS2 0x002edf70) -- claim a free slot and a
// pool particle, scatter it around the debris object (+-0.4 when textured, +-0.3 otherwise), give it a slow
// random rise, a random 1..255 fade start, and point it at its atlas cell.
cParticle *cExplosionSmokingDebris::GetNewParticle()
{
    int i;
    for (i = 0; i < 110; i++) {
        if (particles[i] == 0)
            break;
    }
    if (i == 110)
        return 0;
    cParticle *p = gParticleManager.GetParticle();
    if (p == 0)
        return 0;
    particles[i] = p;

    Vector off;
    if (m_animStep != 0) {
        // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
        float spreadZ = RandomSpread(cRandomWrapper::GetRandomWrapper(), 0.4f);
        float spreadY = RandomSpread(cRandomWrapper::GetRandomWrapper(), 0.4f);
        float spreadX = RandomSpread(cRandomWrapper::GetRandomWrapper(), 0.4f);
        off = Vector(spreadX, spreadY, spreadZ);
        p->SetSize(1.0f, 1.0f);
    } else {
        // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
        float spreadZ = RandomSpread(cRandomWrapper::GetRandomWrapper(), 0.3f);
        float spreadY = RandomSpread(cRandomWrapper::GetRandomWrapper(), 0.3f);
        float spreadX = RandomSpread(cRandomWrapper::GetRandomWrapper(), 0.3f);
        off = Vector(spreadX, spreadY, spreadZ);
        p->SetSize(0.25f, 0.25f);
    }
    off += *m_debris->GetPosition();
    p->m_size = 0.5f;
    SetTint(p, cBGRA(0, 0, 0, 0));
    p->m_pos = off;
    p->m_mode = (eTransparencyType)4;
    float rise = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
    Vector vel(0.0f, -(rise * 0.03f), 0.0f);
    p->m_vel = vel;
    p->m_age = 0;
    float life = cRandomWrapper::GetRandomWrapper()->a1.GetScaledRand(127.0f);
    p->m_live = FloatToInt(life + 128.0f);
    p->m_frame = 0;
    p->m_visible = m_animStep;
    SetupParticleTexture(p);
    return p;
}

// SetupParticleTexture__23cExplosionSmokingDebrisFP9cParticle. Point one particle at the right cell of
// the debris atlas.
//
// PAL 0x2ee2e0 and PC 0x472b70 agree on both subtraction directions and the
// two UV-pair copies; the old raw implementation reversed the V and age scales.
//
// THE POOLED CONSTANTS DECODE THE ATLAS. 0x0052f49c is 0.25, 0x0052f408 is 0.5, 0x0052f2d0 is 1.0,
// 0x00532d54 is 1/60 and 0x0052fa70 is 1.5. So the frame word at particle+0x54 packs a column in bits
// 16..17 and a row above bit 18, addressing a FOUR-COLUMN atlas whose cells are a quarter wide and half
// a unit tall, with V running from 1.0 downwards. Reading the constants first is what turned a block of
// x87 into that sentence.
void cExplosionSmokingDebris::SetupParticleTexture(cParticle *p)
{
    cTextureRect uv;
    if (m_animStep != 0) {
        uv.m_handle = m_texHandle;

        int frame = p->m_frame;
        int col = (frame >> 16) & 3;
        int row = frame >> 18;

        uv.m_uv[0].u = (float)col * 0.25f;
        uv.m_uv[0].v = 1.0f - (float)row * 0.5f;
        uv.m_uv[1].u = uv.m_uv[0].u + 0.25f;
        uv.m_uv[1].v = uv.m_uv[0].v - 0.5f;

        p->m_tex = uv;
        float t = (float)p->m_age * (1.0f / 60.0f);
        p->m_f3c = p->m_f38 = 1.5f - t;
    } else {
        cTextureUV corners[2] = { cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f) };
        uv.m_handle = m_texHandle;
        uv.m_uv[0] = corners[0];
        uv.m_uv[1] = corners[1];
        p->m_tex = uv;
    }
}

// cBoulderObject::Render()  (OG 0x00472d60, 0xb2; PS2 0x002ee670) -- when on screen: pass the fade to the
// render object, cache its projected size, force a light recalculation, then draw it straight away when it
// is fully opaque (fade 0) or queue it on the renderer's depth-sorted list.
void cBoulderObject::Render()
{
    if (((cObject *)this)->IsVisible() == 1) {
        m_renderObject->m_fadeAmount = (m_fadeAmount);   // parenthesised: VC6 then copies through the FPU (fld/fstp), as the OG does
        cRenderObject *ro = m_renderObject;
        float depth = ro->m_depth;
        float radius = ro->m_model->m_radius;
        ro->m_shadowSignificance = gpRenderer->GetProjectedSize(radius, depth);
        m_renderObject->m_activeLights.mask = 0xffffffff;
        if (m_fadeAmount == 0.0f) {
            RenderDirectly(0);
            return;
        }
        int z = gpRenderer->GetZOrder(GetPosition());
        gpRenderer->AddSorted(RENDER_TYPE_5, 0, this, z);
    }
}

// cBoulderObject::CollisionCallBack(cCollisionInfo*,cPhysicsCollInfo&)  (OG 0x00473ae0, 0x2e; PS2 0x002eed50) --
// note that the boulder has hit something that does not move.
void cBoulderObject::CollisionCallBack(cCollisionInfo *info, cPhysicsCollInfo &/*coll*/)
{
    cAtomPhysics *other = info->GetOtherBody(m_physics);
    if (other->IsMobile(0) == 0)
        m_hitGround = 1;
}

// cBoulderObject::RenderDirectly(void*)  (OG 0x00472e20, 0xf; PS2 0x002ee760) -- draw the model now.
void cBoulderObject::RenderDirectly(void * /*ctx*/)
{
    m_renderObject->m_model->RenderDirectly(*m_renderObject);
}

// [inferred] All four channels of a colour scaled by an 8-bit fraction, in the order of cBGRA::operator*=.
static inline void ScaleColour(cBGRA &colour, unsigned int scale)
{
    colour.r = (unsigned char)((colour.r * scale) >> 8);
    colour.g = (unsigned char)((colour.g * scale) >> 8);
    colour.b = (unsigned char)((colour.b * scale) >> 8);
    colour.a = (unsigned char)((colour.a * scale) >> 8);
}

// cExplosionSmokingDebris::Update()  (OG 0x004721b0, 0x2d2; PS2 0x002ed460, slot 1) -- until the debris hits the ground, leave
// a particle for every half unit it moves (textured) or every m_puffInterval. Fade the boulder over the last sixty steps and
// each particle in and out over its thirty.
int cExplosionSmokingDebris::Update()
{
    if (m_debris->m_hitGround == 0) {
        if (m_animStep != 0) {
            Vector here = *m_debris->GetPosition();
            float dx = here.x - m_pos.x;
            float dy = here.y - m_pos.y;
            float dz = here.z - m_pos.z;
            if (dz * dz + dy * dy + dx * dx > 0.25f) {
                GetNewParticle();
                m_pos = *m_debris->GetPosition();
            }
        } else {
            m_time += cAtomPhysics::PhysicsDeltaMS;
            while (m_time > m_nextPuff) {
                GetNewParticle();
                m_nextPuff += m_puffInterval;
            }
        }
    }

    float age = m_age + 1.0f;
    m_age = age;
    if (age >= m_lifetime) {
        for (int i = 0; i < 110; i++) {
            if (particles[i] != 0) {
                gParticleManager.FreeParticle(particles[i]);
                particles[i] = 0;
            }
        }
        ToggleDebrisObject(0);
        return 0;
    }

    float fadeStart = m_lifetime - 60.0f;
    if (age > fadeStart)
        m_debris->m_fadeAmount = (age - fadeStart) / 60.0f;

    for (int i = 0; i < 110; i++) {
        cParticle *p = particles[i];
        if (p != 0) {
            if (++p->m_age >= 30) {
                gParticleManager.FreeParticle(particles[i]);
                particles[i] = 0;
            } else {
                if (m_animStep == 0) {
                    p->m_pos += p->m_vel;
                    p->m_vel.y -= 0.001f;
                } else {
                    p->m_frame = (p->m_frame + p->m_visible) & m_animWrap;
                }
                int fade;
                if (p->m_age < 3)
                    fade = (p->m_age * ((256 / 3) << 8)) >> 8;
                else if (p->m_age < 15)
                    fade = 256;
                else
                    fade = 256 - (((p->m_age - 15) * ((256 / 15) << 8)) >> 8);
                cBGRA colour = m_colour;
                ScaleColour(colour, (unsigned int)((p->m_live * fade) >> 8));
                p->m_tint = colour;
            }
        }
    }
    return 1;
}

// The camp fire and the sparks were never written: all their functions are empty on both platforms.
void cExplosionCampFire::Initialise()
{
}

int cExplosionCampFire::Update()
{
    return 0;
}

void cExplosionCampFire::Render()
{
}

void cExplosionCampFire::Shutdown()
{
}

void cExplosionSparks::Initialise()
{
}

int cExplosionSparks::Update()
{
    return 0;
}

void cExplosionSparks::Render()
{
}

void cExplosionSparks::Shutdown()
{
}
