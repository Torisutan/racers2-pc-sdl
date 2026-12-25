// Car AI.cpp - cCarAIObject. PS2 twin Car AI.cpp / cCarAIObject. Anchored by GetObjectSize = `mov eax,0x32c; ret`
// (unique @0x00455ce0, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef CARAI_H
#define CARAI_H
#include "LayoutCheck.h"

// PerceptPriority (the percept-type order ExaminePerception walks) is FILE-STATIC in each AI compiland:
// LR2.MAP lists three PerceptPriority (object,local) .rodata tables (Car AI.cpp 0x18 B, Mech/Berg AI.cpp 8 B;
// PC 0x005320b8 / 0x00532254 / 0x00531f18). Each lives as a static const int in its own .cpp -- Car AI.cpp's
// 6-entry table at 0x005320b8 is defined there when its ExaminePerception is written. (Was a shared extern here.)
// The start-sequence timing constants (Car AI.cpp .rdata; read by StartSequenceInitiated). Names [inferred].
#include "Maths.h"      // Vector / Quaternion members
#include "AISystem.h"   // cAIObject base (canonical; do NOT re-declare it here)
struct cLegoWeapon;   // opaque here; DoWeaponUsage takes the weapon handle

// cLegoAIObject -- the Lego-themed AI base (Car AI.cpp; PS2 vtable __vt__13cLegoAIObject). HIERARCHY
// ATTESTED: cBonusAIObject : cLegoAIObject : cAIObject : cObject (BonusAIObject.h), and cCarAIObject
// derives from it too (its PS2 EndCutScene/HasAIReachedTarget/SwitchingToAIControl override the base's).
// LAYOUT ADDED 02.12.2026 (Car AI.cpp raw cleanup). The base OWNS +0x260/+0x26c/+0x2a4: its own
// EndCutScene (PS2 0x281490, two stores) writes +0x260/+0x26c and HasAIReachedTarget reads +0x2a4. It ENDS
// at or before +0x2a8, where Car (instance index) and Berg (start-sequence timer) store different things.
// WHICH of the +0x1f8..+0x2a7 fields below are base vs Car-own is NOT attested -- they sit here because
// the bound allows it; only Car AI.cpp reads them so far. Names [inferred].
// The two PC bodies under this class's name are header-inline COMDATs on MSVC: 0x004534b0 landed in the
// Berg AI.cpp cluster, 0x00455d10 in the Car AI.cpp one (PS2 order matches cCarAIObject::HasAIReachedTarget
// there) -- labels kept as recorded; TODO re-attribute by address.
// novtable + int category: see cAIObject (AISystem.h) for the PC evidence.
// The cross product of the AI steering code, z first. [inferred] helper
inline void CrossProduct(Vector &out, const Vector &a, const Vector &b)
{
    float left = a.x * b.y;
    float right = a.y * b.x;
    out.z = left - right;
    left = a.z * b.x;
    right = a.x * b.z;
    out.y = left - right;
    left = a.y * b.z;
    right = a.z * b.y;
    out.x = left - right;
}

struct __declspec(novtable) cLegoAIObject : cAIObject {
    cLegoAIObject(int type, sInitCObject *init) : cAIObject(type, init) {}
    int        m_i1f8;              // +0x1f8
    Vector     m_spawnPos;          // +0x1fc  IAmStuckHelpMe: node position raised 2.0 in Y
    Quaternion m_spawnOri;          // +0x208  IAmStuckHelpMe: line-of-sight orientation
    int        m_i218;              // +0x218
    Vector     m_racerPosition;     // +0x21c  copied by cLegoRacer::UpdateObject
    Quaternion m_racerOrientation;  // +0x228  copied by cLegoRacer::UpdateObject
    // [inferred] name; cLegoRacer::UpdateObject 0x00449412 fetches both parts, the last first, before it copies them.
    void SetRacerPose(const Vector &position, const Quaternion &orientation)
    {
        m_racerPosition = position;
        m_racerOrientation = orientation;
    }
    int        m_i238;              // +0x238
    float      m_recoverTimer;      // +0x23c
    float      m_f240;              // +0x240
    float      m_targetDist;        // +0x244  scaled against the corkscrew lead
    float      m_f248;              // +0x248  Mech and Berg InitialiseObject set this tuning value to 1.0
    float      m_skill;             // +0x24c  1 - skill = nemesis random range
    float      m_f250;              // +0x250
    float      m_speedThreshold;    // +0x254  Mech DecideWhereToGo compares the mobile's speed against it
    float      m_chaseCooldown;     // +0x258  [inferred] cBonusAIObject::ChaseStuff arms it with 20.0f
    float      m_targetDistance;    // +0x25c  [inferred] cBonusAIObject::Following: last normalised distance to the
                                    //         tracked target (cooldown only runs down while it grows)
    int        m_cutSceneDone;      // +0x260  EndCutScene = 1
    float      m_currentSpeed;      // +0x264  [inferred] cBonusAIObject::DecideWhereToGo brakes while it exceeds m_speedThreshold
    float      m_airTime;           // +0x268  [inferred] DecideWhereToGo: accumulates dt while no wheel is grounded
    int        m_cutSceneState;     // +0x26c  EndCutScene / SwitchingToAIControl = 0
    cAISection *m_prevSection;      // +0x270  snapshot of m_section before re-localising
    int        m_prevSectionNode;   // +0x274  snapshot of m_sectionNode
    Vector     m_steeringDirection; // +0x278  Mech Recovering normalises this vector towards the racing line
    cAtomPhysics *m_tracked;        // +0x284  tracked percept (checkpoint / pickup / locked target)
    Vector     m_cutSceneFrom;      // +0x288  [inferred] BeginCutScene: the `from` point, y flattened to 0
    Vector     m_cutSceneTarget;    // +0x294  [inferred] BeginCutScene: `from` pulled back 15 units along `to`
    int        m_cutSceneActive;    // +0x2a0  [inferred] BeginCutScene = 1
    int        m_reachedTarget;     // +0x2a4  HasAIReachedTarget

    virtual void ResetObject();                          // slot 20
    virtual int GetObjectSize() { return sizeof(cLegoAIObject); }   // slot 21
    // PAL cLegoAIObject, cCarAIObject and cMechAIObject share this extension to cAIObject.
    virtual void SwitchingToAIControl() {}               // slot 22, empty: 0x004038d0 in the table of cBonusAIObject
    virtual void StartSequenceInitiated() {}             // slot 23, the same
    virtual void PinkMe();                               // slot 24
    virtual void BeginCutScene(Vector &from, Vector &to) {} // slot 25, empty: 0x004038e0 there
    virtual void EndCutScene();                          // slot 26
    virtual int HasAIReachedTarget();                    // slot 27
};
LR2_CHECK(offsetof(cLegoAIObject, m_reachedTarget) == 0x2a4);
LR2_CHECK(offsetof(cLegoAIObject, m_tracked) == 0x284);

struct cCarAIObject : cLegoAIObject {
    // LAYOUT ADDED 02.12.2026 (Car AI.cpp raw cleanup); sizeof 0x32c = GetObjectSize. Several words are read
    // both as int and as float by the OG (float bit patterns stored as integer moves), hence the unions.
    // Names [inferred].
    int        m_instanceIndex;     // +0x2a8  ctor: ++RefCount
    int        m_i2ac;              // +0x2ac  branch-choice mode passed to FindNextPoint and GetAverageCurve
    int        m_forwards;          // +0x2b0  0 = running the racing line backwards (negate node dir)
    int        m_i2b4;              // +0x2b4
    int        m_i2b8;              // +0x2b8  ResetObject clears it
    int        m_i2bc;              // +0x2bc
    union { float m_stateTimer; int m_stateTimerBits; };   // +0x2c0
    float      m_lastFollowDistance; // +0x2c4  [inferred] previous distance to the tracked target
    int        m_state;             // +0x2c8  1 = following, 3 = locked on m_tracked
    float      m_speed;             // +0x2cc  [inferred] UpdateObject caches the length of the mobile velocity
    union { float m_f2d0; int m_i2d0; };                   // +0x2d0
    union { float m_checkpointDt; int m_checkpointDtBits; };   // +0x2d4
    union { float m_stuckTimer; int m_stuckTimerBits; };   // +0x2d8
    int        m_i2dc;              // +0x2dc  ResetObject clears it
    float      m_aheadDist;         // +0x2e0  accumulates time while aligned, used by DoRageUsage
    float m_weaponTimer; // +0x2e4  weapon release time
    union { float m_f2e8; int m_i2e8; };                   // +0x2e8
    Vector     m_velocity;          // +0x2ec
    Vector     m_pathOffsetStart;   // +0x2f8  [inferred] position at which DecideWhereToGo seeds m_pathOffset
    int        m_fireAfterFollowing; // +0x304  [inferred] fire the queued Bloodhound on leaving state 3
    int        m_heldWeapon;        // +0x308
    float      m_trackOffset;       // +0x30c  [inferred] measured lateral offset as a fraction of node width
    float      m_pathOffset;        // +0x310  steering offset eased toward m_desiredPathOffset
    union { float m_desiredPathOffset; int m_desiredPathOffsetBits; };   // +0x314
    int        m_snapped;           // +0x318  IAmStuckHelpMe teleport latch
    union { float m_rage; int m_rageBits; };               // +0x31c
    union { float m_rageLimit; unsigned int m_rageLimitBits; };   // +0x320
    int        m_i324;              // +0x324
    cGeneralMobile *m_m328;         // +0x328
    // PS2 MAP: cCarAIObject::RefCount in Car AI.cpp; PC ctor/dtor use the global at 0x0056f818.
    static int RefCount;

    cCarAIObject(sInitCObject &init);       // 0x00455ca0 [inferred from the PC base-ctor argument]
    // The real virtual destructor decrements RefCount; VC6 supplies the deleting destructor in slot 0.
    virtual ~cCarAIObject() { --RefCount; } // PS2 __dt__12cCarAIObjectFv; PC deleting body 0x00455d20
    virtual int GetObjectSize() { return 0x32c; }   // 0x00455ce0 (PS2 cCarAIObject::GetObjectSize) -- return 0x32c
    virtual void InitialiseObject();   // 0x00455d60  InitialiseObject
    virtual void ResetObject();
    virtual void PinkMe();
    // NOT static: the OG call site inside UpdateObject emits `mov ecx,esi` before the call, i.e. a
    // __thiscall with `this` in ECX (a static member would be __cdecl and set up no ECX). The BODY never
    // reads `this`, so the compiled bytes of 0x00458680 are unchanged by the declaration.
    int IsTrackAIIsCrapAt();          // 0x00458680 (PS2 0x27fc30) -- story-session mode gate
    void StandardProjectileUsage();   // 0x00459180 (PS2 0x280b80)
    // Arm the nemesis weapon: set the use-flag bit and schedule its release time into +0x2e4.
    void UseNemesis(int fire);        // 0x004590b0 (PS2 UseNemesis__12cCarAIObjectFi 0x280aa0)
    void UseCorkscrew(int use);       // 0x00458fe0 (PS2 0x280960)
    void UseSlizer(int use);          // 0x00458e60
    void UseShockwave(int use);       // 0x00459160
    void SwitchingToAIControl();      // 0x00458cf0 (PS2 0x280500)
    void StartSequenceInitiated();    // 0x00456010 (PS2 0x0027c9a0; slot 23 override)
    void MrHatesHatesYouAll();        // 0x00459460 (PS2 0x280f30)
    void UseStealth(int use);         // 0x00459040 (PS2 0x2809f0)
    void UseBloodhound(int use);      // 0x00458fc0 (PS2 0x280940)  set weapon bit @+0x5d |= 8, timer @+0x2e4 = 0.1f
    // 0x00458e70 (PS2 UseThunderball__12cCarAIObjectFi) -- completes the Use* family.
    void UseThunderball(int allowRandomDelay);
    // [inferred, code evidence only] UseThunderball 0x00458e70 copies the constant as a whole word but loads the random time through
    // the FPU: one setter that takes a reference gives both.
    void SetWeaponTimer(const float &time) { m_weaponTimer = time; }
    // 0x00458a70 (PS2 CheckpointTest__12cCarAIObjectFf) -- re-decide which way round the track to go.
    void CheckpointTest(float dt);
    // 0x00457260 (PS2 UpdateDesiredPathOffset__12cCarAIObjectFv) -- ease the lateral path offset.
    void UpdateDesiredPathOffset();
    // 0x00458160 (PS2 DoCheckpointInteraction__12cCarAIObjectFv) -- should we cut toward the
    // checkpoint we are tracking? Returns 1 when the AI commits to it.
    int  DoCheckpointInteraction();
    // 0x00458340 (PS2 DoPowerupCollect__12cCarAIObjectFv) -- steer toward a tracked pickup.
    int  DoPowerupCollect();
    // 0x00457ab0 (PS2 DoObstacleAvoid__12cCarAIObjectFv) -- NAMED 2026-08-01 from the
    // ExaminePerception twin, which dispatches to it for percept types 0, 4 and 6.
    int  DoObstacleAvoid();
    // 0x00457dd0 (PS2 DoCarInteraction__12cCarAIObjectFv) [declared-only; still unreconstructed]
    int  DoCarInteraction();
    // 0x004577b0 (PS2 ExaminePerception__12cCarAIObjectFv) [declared-only; see status.json]
    void ExaminePerception();
    void UpdateLockedState();         // 0x00458d70 (PS2 0x2805b0)
    void IAmStuckHelpMe();            // 0x00458540 (PS2 0x27fae0)
    // 0x00458be0 (PS2 DoRageUsage__12cCarAIObjectFv) -- decide whether the AI should be raging.
    void DoRageUsage();
    // 0x00455cf0 (PS2 EndCutScene__12cCarAIObjectFv 0x281400, 16B) -- added 39w. **THE CLASS'S OWN
    // EndCutScene, DISTINCT FROM cLegoAIObject::EndCutScene 0x004534b0.** Same two-store shape, but this
    // one sets +0x2c8 where the cLegoAIObject one sets +0x260; both clear +0x26c. Two separate PS2 symbols
    // at two separate addresses (0x281400 vs 0x281490), so these are genuinely two functions, not an alias.
    void EndCutScene();
    void BeginCutScene(Vector &from, Vector &to);   // 0x004594f0 (PS2 BeginCutScene__12cCarAIObjectFR6VectorR6Vector 0x281000), slot 25
    // 0x004560f0 (PS2 UpdateObject__12cCarAIObjectFf 0x0027cac0, MAP:16245) -- cCarAIObject vtable
    // SLOT 6 (0x00532198). THE per-frame driver. Returns 1 (the sole `mov eax,1` is scheduled between the
    // third and fourth POP, which is what a plain `return 1` tail of a non-void function costs).
    int  UpdateObject(float dt);
    // Declared-only members reached ONLY through UpdateObject. Addresses attested by caller-side
    // rel32 resolution from the UpdateObject body; PS2 twins named in LR2.MAP.
    void Recovering();               // 0x00457430 (PS2 Recovering__12cCarAIObjectFv)
    void Following(float dt);        // 0x00457670 (PS2 Following__12cCarAIObjectFf)
    void DoMoveToPoint(float dt);    // 0x004595c0 (PS2 DoMoveToPoint__12cCarAIObjectFf)
    void DecideWhereToGo(float dt);  // 0x00456a00 (PS2 DecideWhereToGo__12cCarAIObjectFf)
    void DoWeaponUsage(cLegoWeapon *weapon);   // 0x00458dc0 (PS2 DoWeaponUsage__12cCarAIObjectFP12cLegoWeapon)
};

LR2_CHECK(offsetof(cCarAIObject, m_state) == 0x2c8);
LR2_CHECK(offsetof(cCarAIObject, m_weaponTimer) == 0x2e4);
LR2_CHECK(offsetof(cCarAIObject, m_trackOffset) == 0x30c);
LR2_CHECK(sizeof(cCarAIObject) == 0x32c);

// cRegisterCarAIObject — object-registry factory for cCarAIObject (PS2 cRegisterCarAIObject, Car AI.cpp).
#include "ClassRegistration.h"   // cClassRegistration
struct cRegisterCarAIObject : cClassRegistration {    // vtable 0x00532170
    cRegisterCarAIObject() : cClassRegistration((char *)"cCarAIObject") {}   // inlined in the start-up code 0x00455c50
    void *MakeGameObj(int version, void *initData);   // 0x00455c70  new(0x32c) + cCarAIObject ctor
};

// Registration pointer(s) the link pass calls GetVersionNum (vtable slot 2) through. NAMES ATTESTED:
// LR2.MAP .sdata of this compiland; the PC slot holds the registration object whose ctor registers
// the class named in the comment.
struct cClassRegistration;
extern cClassRegistration *pCarAIObj;   // 0x00543590  (Car AI.cpp, "cCarAIObject")

#endif // CARAI_H
