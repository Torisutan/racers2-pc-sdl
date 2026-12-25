// Weapon Stealth.cpp — cWeaponStealth. PS2 twin Weapon Stealth.cpp / cWeaponStealth. Backend base.

#include <math.h>   // sin -- VC6 /O2 implies /Oi, so this inlines to the OG's bare `fsin`
#include "PortableMaths.h"
#include "WeaponStealth.h"
#include "LegoRacer.h"    // cLegoRacer::m_f70 / m_i80 / m_flags (the bound racer @+0x190)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "MiniFigConstants.h"

const float cWeaponStealth::m_FadeDownTime = 3.0f;   // 0x00533d58
const float cWeaponStealth::m_StealthTime = 5.0f;    // 0x00533d5c
const float cWeaponStealth::m_FadeUpTime = 0.5f;     // 0x00533d60

// How the racer fades out: pairs of a time (of m_FadeDownTime) and how much is gone by then, flickering on the
// way, and the end time. Name [inferred].
static const float StealthFadeSteps[15] = {   // 0x00533d64
    0.0f,   0.0f,
    0.0f,   0.85f,
    0.167f, 0.5f,
    0.333f, 0.95f,
    0.5f,   0.75f,
    0.667f, 1.0f,
    0.833f, 0.9f,
    1.0f
};

const float cWeaponStealth::m_FadeDownTimeInv = 1.0f / m_FadeDownTime;   // 0x00576920
const float cWeaponStealth::m_FadeUpTimeInv = 1.0f / m_FadeUpTime;       // 0x005766d8

// cWeaponStealth::cWeaponStealth(sInitLegoWeapon*)  (OG 0x0048db50, 0x2a bytes)
cWeaponStealth::cWeaponStealth(sInitLegoWeapon *init) : cLegoWeapon(init)
{
    m_kind = 7;
}

// cWeaponStealth::CalcFadeValue(a, b, t)  (OG 0x0048e360, 0x35 bytes; PS2 same name, 112B)
// A sinusoidal ease from `a` to `b` as `t` runs 0 -> 1:
//     sin((t - 0.5) * PI) * ((b - a) * 0.5) + (a + b) * 0.5
// t=0 gives sin(-PI/2) = -1 -> a;  t=1 gives sin(PI/2) = +1 -> b;  t=0.5 gives the midpoint.
//
// IDENTIFIED ON FOUR AGREEING SIGNALS, not on shape alone: the oracle's Weapon Stealth.cpp roster has
// exactly one CalcFadeValue(float,float,float); THREE float args match the `ret 0xc` (12 bytes of
// callee-popped stack); its oracle NEIGHBOURS are UpdateObject and ProcessMessage, and on PC this
// function likewise sits between UpdateObject (ends 0x0048e359) and ProcessMessage (0x0048e3a0); and
// both `e8` callers are inside UpdateObject, which is where a per-frame fade value would be wanted.
//
// THE TWO CONSTANTS ARE MEMORY OPERANDS, SO THE MATCHER MASKS THEIR ADDRESSES AND THE SCORE DOES NOT
// VERIFY THEM. Read from the PE and checked by hand: 0x0052f408 = 0.5f, 0x00533d48 = 0x40490fdb =
// 3.14159274f. Both must stay FLOAT literals -- a double would turn the OG's 32-bit `d8 25`/`d8 0d`
// operands into 64-bit `dc` forms.
float cWeaponStealth::CalcFadeValue(float a, float b, float t)
{
    return (float)Sin((t - 0.5f) * 3.1415927f) * ((b - a) * 0.5f) + (a + b) * 0.5f;
}

// cWeaponStealth::~cWeaponStealth()  (OG 0x0048dbd0, 0x12 bytes) — restore both vtables (primary
// 0x00533df0 @+0, secondary 0x00533da0 @+0x58) then tail-call (jmp) the cGeneralMobile base dtor 0x004bcea0.
// The body is EMPTY on purpose: all 0x12 bytes are compiler-generated from the class shape, and MSVC
// derives ??_G (0x0048dbb0) and the adjustor{88} thunk (0x0048e460) from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cWeaponStealth::~cWeaponStealth()
{
}

// cWeaponStealth::GetTotalWeaponEffectTime()  (OG 0x0048db90; PS2 cWeaponStealth::GetTotalWeaponEffectTime) -- sum of the effect-time
// components (3 static floats). Operand order from the PS2 twin (computes FadeDown+Stealth, then +FadeUp);
// VC6 loads a `+` chain right to left, matching the OG FadeUp(0x533d60), Stealth(0x533d5c), FadeDown(0x533d58).
float cWeaponStealth::GetTotalWeaponEffectTime()
{
    return m_FadeDownTime + m_StealthTime + m_FadeUpTime;
}

// cWeaponStealth::ShutDownObject()  (OG 0x0048dfe0, 0x30 bytes; PS2 0x00354e30, vtable slot 7) — run the
// cLegoWeapon base teardown, then stop this weapon's two stealth sound handles (@+0x1ac then +0x1a8) via the
// sound system.
void cWeaponStealth::ShutDownObject()
{
    cLegoWeapon::ShutDownObject();   // cLegoWeapon::ShutDownObject 0x00451be0 (PS2 0x002e7a40)
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveSound(m_fxB);
    ss->SfxRemoveSound(m_fxA);
}

// cWeaponStealth::ActivateWeapon(cLegoRacer*)  (OG 0x0048e020, 0xd bytes, ends 0x0048e02d then THREE `90`;
// PS2 0x00354e90, size 8 -- a forwarder on both platforms) -- override the base only to forward to it.
//
// FOUR INSTRUCTIONS AND NO PROLOGUE: `mov eax,[esp+4]` reads the single argument straight off the caller's
// frame, `push eax` / `call` hands it on, and `ret 4` cleans it. ecx is NEVER TOUCHED -- the entry `this`
// flows into cLegoWeapon::ActivateWeapon unchanged, which is exactly what a call to a non-virtual base
// member from a derived member compiles to when `this` needs no adjustment (cWeaponStealth holds no
// explicit fields, so the cLegoWeapon view sits at offset 0).
void cWeaponStealth::ActivateWeapon(cLegoRacer *racer)
{
    cLegoWeapon::ActivateWeapon(racer);   // cLegoWeapon::ActivateWeapon 0x004814b0
}

// cWeaponStealth::UseWeapon()  (OG 0x0048e030, 0x5f bytes; PS2 0x00354ea0) — arm the stealth weapon: set the
// weapon state @+0x184 = 5, clear the fire-scratch fields @+0x188/+0x194..+0x1a4, reset the linked effect
// object (@+0x190 -> +0x70 = 0, +0xd8 |= 0x80), then tail-call the target object's (@+0x1a8) vtable slot 13.
// Body-confirmed == PS2 UseWeapon (identical stores + order; PC offsets == PS2, no ABI shift for this class).
void cWeaponStealth::UseWeapon()
{
    state = 5;
    f188 = 0;
    m_target->m_f70 = 0.0f;
    m_target->m_flags |= 0x80;
    m_timer = 0.0f;
    m_fadeStep = 0;
    m_fadeFrom = 0.0f;
    m_fadeTo = 0.0f;
    m_stolen = 0;
    m_fxA->StartSound();
}

// cWeaponStealth::DeactivateWeapon()  (OG 0x0048e090, 0x88 bytes) -- put the weapon to sleep, make its racer
// visible again and stop both sounds. The racer is only tested for the first two stores.
void cWeaponStealth::DeactivateWeapon()
{
    m_State.SetSleepingRender(1);
    m_State.SetFlag1(1);
    cLegoWeapon::DeactivateWeapon();
    if (m_target != 0) {
        m_target->m_f70 = 0.0f;
        m_target->m_i80 = 1;
    }
    m_target->m_flags &= ~0x80u;
    m_fxA->StopSound();
    m_fxB->StopSound();
}

// cWeaponStealth::ProcessMessage(String24&, void*)  (OG 0x0048e3a0, 0xc0 bytes; PS2 0x00355320) — while
// the weapon is armed (state@+0x184 == 5) and the message is "HitRacer", steal the hit racer's weapon:
// if the racer has one (cWeaponsManager::DoesRacerHaveAWeapon) and it can be stolen, latch it @+0x1a4,
// advance the fire state @+0x188 to 2, snapshot the effect object's time (@+0x70 -> +0x19c), flag the
// effect object (@+0x80 = 1) and notify the two linked objects. Body-confirmed vs the PS2 twin.
void cWeaponStealth::ProcessMessage(String24 &msg, void *racer)
{
    if (state != 5)
        return;
    // String24::operator== inlines to the OG's delta-pointer compare (the constant is the `o` operand,
    // so `msg == LRMSG_HitRacer` puts msg in `this` and its char in CL, matching `cmp [edi+eax],cl`).
    if (!(msg == LRMSG_HitRacer))
        return;
    if (f188 != 1)
        return;
    if (m_stolen != 0)
        return;

    cLegoWeapon *stolen = gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon((cLegoRacer *)racer);
    if (stolen == 0)
        return;
    if (stolen->StealWeapon() == 0)
        return;

    cLegoRacer *owner = m_target;
    m_stolen = stolen;
    f188 = 2;
    m_timer = 0.0f;
    float snapshot = owner->m_f70;   // a float local: the OG copies through the FPU (fld/fstp)
    m_fadeFrom = snapshot;
    m_fadeTo = 0.0f;
    owner->m_i80 = 1;
    m_fxA->StopSound();
    m_fxB->StartSound();
}

#include "InitSoundEffect.h"   // sInitSoundEffect

// cWeaponStealth::InitialiseObject()  (OG 0x0048dbf0, 0x3af bytes; PS2 0x00354840) -- load the hum that goes with
// being invisible and the sound of a theft; every time, start hidden and idle.
void cWeaponStealth::InitialiseObject()
{
    if (!m_State.flag23) {
        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);

        String24 SFXName1("Stealth Loop");
        String24 SFXName2("Stealth Steal");
        static sFileName SFXFile1("Game Data\\sounds\\weapons\\loops\\Stealth.vag");
        static sFileName SFXFile2("Game Data\\sounds\\weapons\\Ststeal.vag");
        static sInitSoundEffect SFXLoop(SFXName1, SFXFile1, m_objName, 1);
        static sInitSoundEffect SFXSteal(SFXName2, SFXFile2, m_objName, 1);

        sound->SfxAddSound(&SFXLoop, this, 0);
        sound->SfxAddSound(&SFXSteal, this, 0);
        m_fxA = sound->SfxGetSound(this, &SFXName1);
        m_fxB = sound->SfxGetSound(this, &SFXName2);

        m_fxA->SetVol(0.85f, 0.85f);
        m_fxA->SetPitch(1.0f);
        m_fxA->SetFlags(0x5c0);
        m_fxA->StopSound();
        m_fxB->SetVol(1.0f, 1.0f);
        m_fxB->SetPitch(1.0f);
        m_fxB->SetFlags(0x1c0);
        m_fxB->StopSound();
    }
    cLegoWeapon::InitialiseObject();
    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    m_State.SetFlag1(1);
}

// cWeaponStealth::UpdateObject(float)  (OG 0x0048e120, 0x239 bytes; PS2 0x00355000) -- stay with the racer. Phase 0
// fades the racer out step by step, phase 1 waits for the time to run out, phase 2 brings the racer back and hands
// over the stolen weapon, if there is one.
int cWeaponStealth::UpdateObject(float dt)
{
    int updated = cLegoWeapon::UpdateObject(dt);
    if (state >= 5) {
        SetPosition(*m_target->GetPosition());
        switch (f188) {
        case 0:
            m_timer += dt;
            while (m_timer > m_FadeDownTime * StealthFadeSteps[m_fadeStep * 2 + 2]) {
                m_fadeStep++;
                if (m_fadeStep > 6) {
                    f188 = 1;
                    m_timer = 0.0f;
                    m_fadeTo = StealthFadeSteps[13];
                    m_fadeFrom = StealthFadeSteps[13];
                    break;
                }
                m_fadeFrom = StealthFadeSteps[m_fadeStep * 2 - 1];
                m_fadeTo = StealthFadeSteps[m_fadeStep * 2 + 1];
                if (m_fadeStep == 6) {
                    cLegoRacer *racer = m_target;
                    racer->ShowInCameraOnly(racer->m_camera);
                }
            }
            if (m_fadeStep <= 6) {
                float t = (m_FadeDownTimeInv * m_timer - StealthFadeSteps[m_fadeStep * 2])
                    / (StealthFadeSteps[m_fadeStep * 2 + 2] - StealthFadeSteps[m_fadeStep * 2]);
                m_target->m_f70 = CalcFadeValue(m_fadeFrom, m_fadeTo, t);
            }
            break;

        case 1:
            m_timer += dt;
            if (m_timer > m_StealthTime) {
                f188 = 2;
                m_timer = 0.0f;
                m_fadeFrom = m_target->GetFadeAmount();
                m_fadeTo = 0.0f;
                m_target->m_i80 = 1;
            }
            break;

        case 2: {
            m_timer += dt;
            float fade = CalcFadeValue(m_fadeFrom, m_fadeTo, m_timer * m_FadeUpTimeInv);
            if (m_timer > m_FadeUpTime) {
                fade = 0.0f;
                DeactivateWeapon();
                if (m_stolen != 0)
                    m_stolen->StealWeaponFinish(m_target);
            }
            m_target->m_f70 = fade;
            break;
        }
        }
        return 1;
    }
    return updated;
}
