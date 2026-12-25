// Weapon Stealth.cpp — cWeaponStealth. PS2 twin Weapon Stealth.cpp / cWeaponStealth. Stringless cLegoWeapon subclass anchored by GetObjectSize
// = `mov eax,0x1b0; ret` (unique @0x0048db80). See [[legoweapons-subsystem]].

#ifndef WEAPONSTEALTH_H
#define WEAPONSTEALTH_H
#include "LayoutCheck.h"

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem + StopSound (slot 15) — ShutDownObject stops 2 sounds
#include "String24.h"         // String24 + its inlined operator== (the ProcessMessage name compare)
#include "LegoWeapon.h"       // cLegoWeapon::StealWeapon (0x00481540)
#include "WeaponsManager.h"   // g_weaponsManager @0x005544a4 + DoesRacerHaveAWeapon
#include "GenMobile.h"        // cGeneralMobile spine -- the REAL base (dtor tail-jmp target 0x004bcea0)

#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

#include "SoundEffect.h"   // cSoundEffect: StartSound (slot 13) / StopSound (slot 14)

// **REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat method-only view; the ??_G was borrowed from the
// generic src/weapons/WeaponScalarDtor.cpp shape and re-homed here). Deriving for real is what makes MSVC
// emit the three destructor symbols retail has, including the one that cannot be hand-written:
//   ??1cWeaponStealth@@UAE@XZ     0x0048dbd0  real dtor -- vtable 0x00533df0 @+0 + 0x00533da0 @+0x58, then
//                                             tail-jmp ~cGeneralMobile 0x004bcea0 (read from the OG bytes)
//   ??_GcWeaponStealth@@UAEPAXI@Z 0x0048dbb0  scalar deleting dtor (slot 0 of the PRIMARY vtable)
//   [adjustor{88}] thunk          0x0048e460  `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x0048dbb0 -- slot 0 of the
//                                             SECONDARY vtable = LR2.MAP's @88@__dt__14cWeaponStealthFv.
// Modelled as a DIRECT cGeneralMobile subclass because that is what the codegen attests: the real dtor's
// tail-jmp goes to ~cGeneralMobile, so any intervening cLegoWeapon has no destructor of its own. The class
// holds no explicit fields (every member access is a `(char *)this + off` cast), so gaining a vptr at +0
// shifts nothing.
struct cWeaponStealth : cLegoWeapon {
    // LR2.MAP .rodata order m_FadeDownTime, m_StealthTime, m_FadeUpTime (PS2 3.0/5.0/0.5 == PC .rdata).
    static const float m_FadeDownTime;   // 0x00533d58
    static const float m_StealthTime;    // 0x00533d5c
    static const float m_FadeUpTime;     // 0x00533d60
    // The fade rates, 1/m_FadeDownTime and 1/m_FadeUpTime, worked out at start-up on PC. LR2.MAP lists both
    // as UNREF on PS2: GCC folded them into UpdateObject (`* 0.33333334`, `* 2.0`) and dropped the symbols.
    static const float m_FadeDownTimeInv;   // 0x00576920
    static const float m_FadeUpTimeInv;     // 0x005766d8
    // OWN DATA (03.12.2026, raw cleanup). Object size 0x1b0 (GetObjectSize). Offsets identical on PS2
    // (UseWeapon/ProcessMessage twins). Names [inferred].
    float           m_timer;          // +0x194  seconds into the current phase; UseWeapon and a steal zero it [inferred name]
    int             m_fadeStep;       // +0x198  place in StealthFadeSteps while fading out; UseWeapon 0 [inferred name]
    float           m_fadeFrom;       // +0x19c  CalcFadeValue goes from here ... [inferred names]
    float           m_fadeTo;         // +0x1a0  ... to here
    cLegoWeapon    *m_stolen;         // +0x1a4  the weapon latched by ProcessMessage (0 = none yet)
    cSoundEffect   *m_fxA;            // +0x1a8  sound/effect handle: slot 13 on arm, 14 on steal; StopSound'd
    cSoundEffect   *m_fxB;            // +0x1ac  sound/effect handle: slot 13 on steal; StopSound'd

    cWeaponStealth(sInitLegoWeapon *init);   // 0x0048db50 (PS2 __ct__14cWeaponStealthFP15sInitLegoWeapon)
    virtual ~cWeaponStealth();   // 0x0048dbd0 (+ ??_G 0x0048dbb0 + adjustor thunk 0x0048e460)
    virtual int   GetObjectSize() { return 0x1b0; }              // 0x0048db80 (PS2 cWeaponStealth::GetObjectSize) -- return 0x1b0
    float GetTotalWeaponEffectTime();   // 0x0048db90 (PS2 cWeaponStealth::GetTotalWeaponEffectTime) sum of 3 static float(s)
    void  ShutDownObject();             // 0x0048dfe0, 0x34 (slot 7) base teardown + stop the 2 stealth sounds (@+0x1ac/+0x1a8)
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    // 0x0048e020, 0xd bytes. ORACLE-ATTESTED: cWeaponStealth::ActivateWeapon(cLegoRacer*) (PS2 0x00354e90,
    // size 8 -- a forwarder there too). Overrides the base only to forward to it unchanged.
    void  ActivateWeapon(cLegoRacer *racer);
    void  UseWeapon();                  // 0x0048e030 (PS2 0x354ea0) arm: state@+0x184=5, zero scratch, poke effect obj @+0x190, vcall @+0x1a8
    void  DeactivateWeapon();           // 0x0048e090
    void  InitialiseObject();           // 0x0048dbf0 (PS2 0x00354840) slot 4
    int   UpdateObject(float dt);       // 0x0048e120 (PS2 0x00355000) slot 6
    void  ProcessMessage(String24 &msg, void *racer);   // 0x0048e3a0 (PS2 0x00355320)
    // 0x0048e360, 0x35 bytes (PS2 cWeaponStealth::CalcFadeValue(float,float,float), 112B). Dead-this:
    // `this` never reaches ecx use; the three floats are read straight off the stack and it ends `ret 0xc`.
    float CalcFadeValue(float a, float b, float t);
};
LR2_CHECK(sizeof(cWeaponStealth) == 0x1b0);

#endif // WEAPONSTEALTH_H
