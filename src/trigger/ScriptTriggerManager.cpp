// Script Trigger Manager.cpp — cTriggerManager. PS2 twin Script Trigger Manager.cpp / cTriggerManager.
// Backend base.

#include "ScriptTriggerManager.h"
#include "PortableMaths.h"
#include "InitCObject.h"      // sInitCObject
#include "InitSoundEffect.h"  // sInitSoundEffect
#include "MathsConstants.h"

cTriggerManager *g_triggerManager = 0;   // 0x00572d08

// The fast-forward sound, the marker texture and the manager's own descriptor. All three names are in LR2.MAP.
static char *FF_SOUND_FILE = "game data\\sounds\\common\\looped\\fastfwrd.vag";       // 0x00548620
static char *TRIGGER_TEXTURE_FILE = "game data\\common\\textures\\speech bubble.ifl"; // 0x00548624 [inferred] name
static sInitSoundEffect FF_SOUND_INIT("FFSND", FF_SOUND_FILE, "noname", 1);         // 0x00572bf0
static sInitCObject init = sInitCObject(2, String24("NoName"), String24(""));       // 0x00572bb8

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new
void operator delete(void *p);                                 // 0x004a41b0

// cTriggerManager::SetFFEffectEnabled(int)  (OG 0x0047e770, 0x42 bytes; PS2 0x002d9d80) — store the enabled flag
// (@+0x60), propagate it to the 3 trigger overlays (@+0x6c..+0x74) via cOverlay::SetVisible, then enable (vtable
// slot 13) or disable (slot 14) the force-feedback sub-object @+0x78 depending on the flag.
// A plain if/else on the member gives the OG duplicated epilogues; the old early-return through a cached
// local was the cause of the tail-merge (it was never a toolchain floor).
void cTriggerManager::SetFFEffectEnabled(int enabled)
{
    m_ffEnabled = enabled;
    for (int i = 0; i < 3; i++)
        m_overlays[i]->SetVisibility(enabled);
    if (enabled)
        m_ffSub->StartSound();
    else
        m_ffSub->StopSound();
}

// cTriggerManager::cTriggerManager()  (OG 0x0047e2f0, 0x3a bytes)
cTriggerManager::cTriggerManager()
    : cObject(9, &init, 0), m_ffEnabled(0), m_rippleClock(0.0f), m_ripplePhase(0.0f)
{
}

// cTriggerManager::~cTriggerManager()  (OG 0x0047e350, 0x0b bytes) — restore the vtable (0x005331f0) @+0 then
// tail-call (jmp) the cObject base dtor 0x004a2ed0. VC6 keeps it out-of-line so the compiler-generated
// ??_G (0x0047e330, emitted with the vtable because Instance() constructs here) emits a real CALL to it.
cTriggerManager::~cTriggerManager()
{
}

// cTriggerManager::Instance()  (OG 0x0047e360, 0x47 bytes; PS2 0x002d9710) — Meyers singleton: on first call
// allocate (0x84) + construct the manager, then virtually InitialiseObject() it. The InitialiseObject() sits
// after the alloc if/else so MSVC tail-duplicates it into both branches (the p==0 branch does a latent null
// vcall that never executes in practice — matching the OG).
cTriggerManager *cTriggerManager::Instance()
{
    if (g_triggerManager == 0) {
        g_triggerManager = new cTriggerManager();
        g_triggerManager->InitialiseObject();
    }
    return g_triggerManager;
}

// cTriggerManager::Delete()  (OG 0x0047e3b0, 0x2a bytes; PS2 0x002d97d0) — static singleton teardown: if the
// instance exists, shut it down (vtable slot 7), scalar-delete it (slot 0, re-null-checked), and null the slot.
void cTriggerManager::Delete()
{
    if (g_triggerManager != 0) {
        g_triggerManager->ShutDownObject();
        delete g_triggerManager;
        g_triggerManager = 0;
    }
}

// cTriggerManager::InitialiseObject()  (OG 0x0047e3e0, 0x232 bytes; PS2 0x002d9820, vtable slot 4) -- once: three
// hidden, untextured full-width bands (a tenth of the screen high), the looped fast-forward sound at quarter volume,
// and the speech-bubble particle that marks the trigger.
void cTriggerManager::InitialiseObject()
{
    if (!m_State.flag23) {
        sOverlayProps props;
        props.colour = cBGRA(0xff, 0xff, 0xff, 0x20);
        props.flags = 0;
        props.i44 = 1;
        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = sPoint(1.0f, 0.1f);
        props.texture.m_uv[0] = cTextureUV(0.0f, 1.0f);
        props.texture.m_uv[1] = cTextureUV(1.0f, 0.0f);
        props.texture.m_handle = -1;
        for (int i = 0; i < 3; i++) {
            cOverlay *overlay = gOverlayManager.GetOverlay(props);
            overlay->SetVisibility(0);
            overlay->SetLayer(0);
            m_overlays[i] = overlay;
        }

        cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
        FF_SOUND_INIT.m_flagsD8 = 0;
        FF_SOUND_INIT.m_flagsF0 = 1;
        ss->SfxAddSound(&FF_SOUND_INIT, this, 0);
        m_ffSub = ss->SfxGetSound(this, &String24("FFSND"));
        m_ffSub->SetVol(0.25f, 0.25f);

        m_marker = gParticleManager.GetParticle();
        m_marker->m_tint = 0xffffffff;
        m_marker->m_tint.a = 0xff;
        m_marker->m_f40 = 0;
        m_marker->SetSize(1.0f, 1.0f);
        m_marker->m_mode = (eTransparencyType)0;

        cTextureRect texture;
        texture.Fn434b00();
        m_texture = texture.m_handle = gpRenderer->LoadTexture(TRIGGER_TEXTURE_FILE, 0, -1, 1, 1);
        m_marker->m_tex = texture;
    }
    cObject::InitialiseObject();
}

// cTriggerManager::ShutDownObject()  (OG 0x0047e620, 0x57 bytes; PS2 0x002d9b90, vtable slot 7) — run the cObject
// base teardown, free the 3 trigger overlays (@+0x6c..+0x74, forward), stop every sound this manager owns, unload
// the trigger texture (@+0x80), and free the tracked particle (@+0x7c).
void cTriggerManager::ShutDownObject()
{
    cObject::ShutDownObject();                      // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
    for (int i = 0; i < 3; i++)
        m_overlays[i]->Free();
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveAllFromObj(this);
    gpRenderer->UnloadTexture(m_texture, 1);
    gParticleManager.FreeParticle(m_marker);
}

#include <math.h>
#include "Point.h"     // sPoint -- the 8-byte {float x, y} pair cOverlay::SetPosition takes

// PI is the shared header constant, not a literal. Its copy 0x005331e4 lives in THIS TU's own .rdata, immediately before the
// cTriggerManager vtable at 0x005331f0 -- and writing it as the literal `3.1415927f` lets VC6 fold it into
// the adjacent `* 0.25f` and emit ONE fmul where the OG emits two. An extern cannot be folded.

// cTriggerManager::UpdateObject(float)  (OG 0x0047e680, 0xed, vtable slot 6; PS2 0x2d9c30) -- advance the
// trigger ripple. Accumulate dt into the +0x64 clock, drive a sine off it, fold the ABSOLUTE VALUE of that
// into the +0x68 phase and wrap it into [0,1), then scroll the three trigger overlays (+0x6c..+0x74) a
// third of a cycle apart. Returns 1 either way; does nothing at all while the enabled flag @+0x60 is clear.
//
// SIZE 0xed RE-DERIVED AND CONFIRMED: the last `ret 4` is at 0x0047e76a, then three `90` bytes, then
// SetFFEffectEnabled at 0x0047e770. TWO exits, both `mov eax,1; add esp,8; ret 4` -- the FIRST `ret` at
// 0x0047e75f is not the end.
//
// NOT AN x87 REJECT despite the `fsin`: it is ONE inlined instruction with no argument reduction, no FXCH
// and no stack juggling. The single `fstp st0` at 0x0047e6f7 is the 14f pattern -- the else-arm discarding
// a value the other two arms consume, not a spill.
//
// *** THE ABS IS A BIT-MASK, NOT `fabs`. *** The OG spills the sine result, ANDs off the sign bit as an
// INTEGER and reloads it (`mov eax,[t]; and eax,0x7fffffff; mov [t],eax`). The `fabs` intrinsic would emit
// the one-byte `fabs` instruction instead, so the source has to do the bit trick explicitly.
//
// *** THE TWIN PRINTED THE MULTIPLIES BACKWARDS. *** It renders the argument as `p * 0.25 * 3.1415927`;
// the listing multiplies by PI (0x005331e4 = 0x40490fdb) FIRST and 0.25 (0x0052f49c = 0x3e800000) second,
// so the source is `s * 3.1415927f * 0.25f`. Constants verified out of the image: 0x005307dc = 0.33333334f,
// 0x0052f2f0 = 0.0f, 0x0052f2d0 = 1.0f.
//
// THE PHASE VALUE STAYS IN ST0 ACROSS THE WRAP: `fcom` (no pop) and `fst` (no pop) keep it live, both
// wrapping arms consume it, and the fall-through pops it. Writing the chain as
// `a = ...; f68 = a; if (a < 0) f68 = a + 1; else if (a > 1) f68 = a - 1;` reproduces that. The LOOP's wrap
// is different -- it uses `fcomp` (pop) and RELOADS the local in the arm -- so the two must be spelled
// differently even though they read the same in the twin.
//
// BRANCH FORMS FROM THE LISTING: `test ah,1` after `fcom 0.0` = `< 0.0f`; `test ah,0x41` after `fcom 1.0`
// with the jump taken = NOT `> 1.0f`, so the arm is `> 1.0f`.
int cTriggerManager::UpdateObject(float dt)
{
    if (m_ffEnabled != 0) {
        float s = dt + m_rippleClock;
        m_rippleClock = s;

        float t = (float)Sin(s * PI * 0.25f) * 0.05f;
        int   b = *(int *)&t & 0x7fffffff;              // |t|, done on the bits

        float a = *(float *)&b + m_ripplePhase;
        m_ripplePhase = a;
        if (a < 0.0f)
            m_ripplePhase = a + 1.0f;
        else if (a > 1.0f)
            m_ripplePhase = a - 1.0f;

        float v = m_ripplePhase;
        for (int i = 0; i < 3; i++) {
            sPoint pt;
            pt.x = 0.0f;
            pt.y = v;
            m_overlays[i]->SetPosition(pt);
            v = v + 0.33333334f;
            if (v > 1.0f)
                v = v - 1.0f;
        }
    }
    return 1;
}

// cTriggerManager::SetFFSoundPitch(float)  (OG 0x0047e7c0, 0x10 bytes; PS2 twin inlines it) -- forward the
// pitch straight to the force-feedback sub-object @+0x78 (vtable slot 7). A pure forwarder.
//
// SIZE 0x10 DERIVED AND CONFIRMED, and it is the NO-PADDING case: `ret 4` at 0x0047e7cd ends the body at
// 0x0047e7d0, and the very next byte is a `jmp` -- with NO `90` run between. That `jmp` is still an
// incremental-link THUNK, not a tail call, because a `ret` already terminated the function. **The 13w rule
// ("a tail `jmp` with no padding before it is the last instruction") only applies when the `jmp` REPLACES
// the terminator, not when it follows one.**
void cTriggerManager::SetFFSoundPitch(float pitch)
{
    cSoundEffect *sub = m_ffSub;
    sub->SetPitch(pitch);
}
