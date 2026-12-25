
#include "LegoRacer.h"   // cLegoRacer spine -- the real base ShutDownObject (0x00448f40)
// Lego Normal Racer.cpp — cLegoNormalRacer (the standard car-mode racer). PS2 twin Lego Normal Racer.cpp.
// A cLegoRacer subclass (MI: cObject vtable @+0, the cLegoRacer/cLegoNormalRacer vtable @+0x54). Object
// size 0x20c. Backend base. Cluster ~0x447900-0x448800 on PC (interleaved with the other racer variants).
// Anchored via references_to cLegoRacer::ChangeCurrentMobile 0x004496d0 (the SetMode* cluster). See
// [[racer-variant-leaves]] for the sibling cLegoBergRacer/cLegoMechRacer pattern.
//
// LAYOUT NOTE (matches the sibling +0x1f4/+0x1f8 diff): the minifig pointer is read at PC +0x1f4 where
// PS2 reads +0x1f8; the mode enum is at +0xdc on both. Fields are real members since 02.12.2026.

#ifndef LEGONORMALRACER_H
#define LEGONORMALRACER_H
#include "LayoutCheck.h"

struct cGeneralMobile;   // referenced only; incomplete type suffices

#include "Minifigs.h"   // cLegoMiniFig (ChangeMiniFigMode 0x0044f6e0, ForceMinifigPosition 0x0044f7c0)
#include "LegoCar.h"    // cLegoCar (DisableCar/EnableCar/RepairChassis/SpeedBoost/...; cCar slot 21)
#include "Lighting.h"   // cSpotLight: UpdateObject calls its slot 20 (SetDirection) and SetLightInfo 0x004befe0

// LAYOUT 02.12.2026 (raw cleanup): a real cLegoRacer subclass (flat spine, sizeof 0x1f4 = cLegoRacer::
// GetObjectSize), own fields 0x1f4..0x20b. PS2 reads each own field +4 higher (the racer-variant shift).
struct cLegoNormalRacer : cLegoRacer {
    cLegoMiniFig *m_miniFig;     // +0x1f4  PS2 +0x1f8 (InitialiseObject: new cLegoMiniFig)
    cLegoCar     *m_car;         // +0x1f8  PS2 +0x1fc (InitialiseObject: CreateALegoCar)
    float         m_wheelieTime; // +0x1fc  StartWheelie/DoWheelie (PS2 +0x200)
    float         m_wheelieAngle; // +0x200  PS2 +0x204: UpdateWheelie ramps it 0..1 at 2/s [name inferred]
    cSpotLight   *m_headlight;   // +0x204  PS2 +0x208

    // Class statics. LR2.MAP names exactly four on this class -- m_WheelieUpTime, m_WheelieInvUpTime,
    // m_MaxWheelieTime and m_MaxWheelieAngle. RE-ASSIGNED 21.12.2026 (was: 5.0 = m_WheelieUpTime, from the
    // 5.0/0.2 reciprocal pairing): the dynamic initializer 0x004472a0 stores `1.0f / [0x00531808]` (= 0.5)
    // into 0x0056eb50, which is exactly m_WheelieInvUpTime = 1 / m_WheelieUpTime. That leaves 5.0 (the
    // TurboBoost multiplier) for m_MaxWheelieTime and 0.2 (UpdateWheelie's pitch scale) for m_MaxWheelieAngle.
    // All four are variables, not literals: the OG emits `fld [mem]; fmul [arg]`, the reverse of VC6's
    // literal normalisation.
    static const float m_SlizerDamage;       // 0x005317f8 [inferred] (= 8.0f)
    static const float m_SlizerLift;         // 0x005317fc [inferred] (= 20.0f)
    static const float m_MaxWheelieAngle;    // 0x00531800 (= 0.2f)
    static const float m_MaxWheelieTime;     // 0x00531804 (= 5.0f)
    static const float m_WheelieUpTime;      // 0x00531808 (= 0.5f)
    static const float m_WheelieInvUpTime;   // 0x0056eb50 (= 1 / m_WheelieUpTime, dynamic init 0x004472a0)

    cLegoNormalRacer(sInitLegoRacer *init);   // 0x004472c0 (PS2 __ct__16cLegoNormalRacerFP14sInitLegoRacer 0x0032b8c0)
    virtual int  GetObjectSize() { return 0x208; }       // folded onto 0x004472f0 (PS2 multidef)
    void InitialiseObject();             // 0x00447300 (PS2 0x0032b900) cObject vtable slot 4
    int  UpdateObject(float dt);         // 0x00447540 (PS2 0x0032bc60) cObject vtable slot 6
    void SetModeStanding();              // 0x00447a00 (PS2 0x0032c2b0)
    void SetModeOnFoot();                // 0x00447930 (PS2 0x0032c1d0)
    void SetModeDriving();               // 0x00447990 (PS2 0x0032c240)
    // 0x00447920 (PS2 0x0032c1c0, 8 bytes). A TAIL-JUMP to SetModeDriving, NOT an ICF fold onto it --
    // see the .cpp. Identity is the vtable slot plus the oracle call tree, never the bytes.
    void SetDefaultMode();               // 0x00447920 (PS2 0x0032c1c0)
    // 0x00447a40 (PS2 SetPosition__16cLegoNormalRacerFRC6Vectori 0x0032c300, 188). Vtable slot 23,
    // directly after GetPosition (21) / GetOrientation (22). LR2.MAP lists ONE callee under it,
    // ForceMinifigPosition__12cLegoMiniFigFRC6Vector, and the single e8 here resolves to exactly that.
    void SetPosition(const Vector &pos, int snapToCar);   // 0x00447a40 (PS2 0x0032c300)
    // 0x00447ac0 (PS2 SetOrientation__16cLegoNormalRacerFRC10Quaternioni 0x0032c3c0, 136). Vtable slot
    // 24, right after SetPosition (23). Near-exact twin of the already byte-matched
    // cLegoBergRacer::SetOrientation 0x0043e710 -- same 0x5e size and same shape, differing only in
    // reading the sub-object owner at +0x1f8 (the car) where the berg reads +0x1f4.
    void SetOrientation(const Quaternion &q, int update);  // 0x00447ac0 (PS2 0x0032c3c0)
    void SetWeaponFiredTimer();          // 0x00448330 (PS2 0x0032cc60)
    void StartWheelie(float t);          // 0x00447c50 (PS2 0x0032c650)
    void DoWheelie(float dt);            // 0x00447c60 (PS2 0x0032c660)
    void UpdateWheelie(float dt);        // 0x00447c80 (PS2 0x0032c670)
    void StopPlayerMoving(int stop);     // 0x00447b20 (PS2 0x0032c450)
    // 0x00447b70 (PS2 KillPlayerMotion 0x0032c4b0). NAME BY ELIMINATION + BRACKETING: on PS2 exactly two
    // symbols sit between StopPlayerMoving and RepairRacer -- KillPlayerMotion() and
    // SetIgnorePlayerInputs(int) -- and on PC exactly one function sits between the same two rowed
    // neighbours. This one ends in a bare `ret` with no stack cleanup, so it takes NO arguments and
    // cannot be SetIgnorePlayerInputs(int).
    void KillPlayerMotion();             // 0x00447b70 (PS2 0x0032c4b0)
    void RepairRacer();                  // 0x00447b90 (PS2 0x0032c4f0)
    // 0x00447bb0. NAME FROM THE ORACLE'S CALL TREE: LR2.MAP nests exactly SpeedBoost__8cLegoCarFf and
    // StartWheelie__16cLegoNormalRacerFf under TurboBoost__16cLegoNormalRacerFf, which is this
    // function's callee set and order exactly. cLegoNormalRacer vtable (0x0053180c) slot 27.
    void TurboBoost(float amount);       // 0x00447bb0 (PS2 TurboBoost__16cLegoNormalRacerFf)
    void HitThePits(float dt);           // 0x00447c10 (PS2 0x0032c600)
    // cLegoRacer pure-virtual overrides (slots 23..32) the class lacked (open item racer-subclass-overrides,
    // closed 15.12.2026). PS2 __vt slot names + PC vtable 0x0053180c (tools/vtable_pair.py). Declared-only.
    void SetIgnorePlayerInputs(int ignore);                              // slot 31  0x00446630 (PS2 0x0032c4e0; ICF-shared)
    void HitRacerWithWeapon(int weapon, float strength, void *source);   // slot 32  0x00447e50 (PS2 0x0032c820)
    void ShutDownObject();               // 0x004474d0 (PS2 0x0032bb20) cObject vtable slot 7
};
LR2_CHECK(offsetof(cLegoNormalRacer, m_car) == 0x1f8);
LR2_CHECK(offsetof(cLegoNormalRacer, m_headlight) == 0x204);
// 0x208: cLegoRacer::CreateARacer 0x004487b0 allocates push 0x208 for this class (PS2 object 0x20c, the -4 shift).
LR2_CHECK(sizeof(cLegoNormalRacer) == 0x208);
// cLight lands at +0x58 of the headlight (sizeof(cObject) = 0x58; VC6 cannot fold a base-offset guard):
// verified by codegen -- ShutDownObject 0x004474d0 passes `this+0x58` to SwitchLight.

#endif // LEGONORMALRACER_H
