// Walker Skeleton.cpp - cWalkerSkeleton. PS2 twin Walker Skeleton.cpp / cWalkerSkeleton. Anchored by GetObjectSize = `mov eax,0x39c; ret`
// (unique @0x004524b0, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef WALKERSKELETON_H
#define WALKERSKELETON_H
#include "LayoutCheck.h"

struct sInitSkeleton;

#include "Skeleton.h"   // cSkeleton -- the ATTESTED base

// **`cWalkerSkeleton : cSkeleton`, ATTESTED 2026-08-07 by DECODING THE CTOR 0x00452460**, whose base call
// targets 0x004c1ee0 = cSkeleton::cSkeleton (itself already attested as a cGeneralMobileFadable subclass).
// One pushed arg, no eObjType temp. Its own vtables: primary 0x00531e78 (slot 20 = 0x004524b0 =
// cWalkerSkeleton::GetObjectSize, byte-matched), secondary 0x00531e28 with the `@88@` thunks at slots
// 11/12 = 0x0043e9d0 / 0x0043e9e0.
//
// Those two thunks are ICF-FOLDED across THREE classes -- LR2.MAP emits the pair from Walker Skeleton.cpp,
// Lego Mech Racer.cpp AND Lego Berg Racer.cpp, so the linker collapsed three identical COMDATs into one.
// Banking them here covers all three owners; the addresses are what is real, the class name is the
// oracle's for this one.
// t1169 -- cWalkerSkeleton's SIX seed stores, written from the MEMBER-INITIALIZER slot.
//
// The OG ctor 0x00452460 seeds +0x2e8 = 1 and zeroes +0x2a4 / +0x304 / +0x32c / +0x334 / +0x308 -- in THAT
// order, ALL SIX BEFORE its two vptr stores. t1168 MEASURED that MSVC6 emits MEMBER INITIALIZERS before the
// vptr stores, but member initializers run in DECLARATION order (ascending offset), which is not the OG's
// store order. So the six stores live in the constructor of the ONE member whose own seed comes first:
// m_seed2e8 (+0x2e8). Its ctor receives the walker and writes all six through REAL members, in the OG's
// order (skeleton spine run 27.11.2026; was a raw `int *` slot helper living in a 1-byte filler member).
struct cWalkerSkeleton;
struct sWalkerSeed {
    int value;                               // the +0x2e8 field itself (seeded 1)
    inline sWalkerSeed(cWalkerSkeleton *w);  // defined after cWalkerSkeleton
};

// One footstep-table record (+0x33c, stride 0xc, 8 entries -- ProcessFootsteps indexes it by m_stepIndex).
struct sWalkerStep {
    float trigger;     // +0x0  anim time (at 30 fps) at which this step fires
    float m_4;         // +0x4  [inferred] float: SetupFootsteps (PC 0x43e770, PS2 0x360c40) stores 1.0f; not read yet
    int   surface;     // +0x8  footstep emitter index into m_footSound; < 0 = none
};


// The footstep block at +0x304. A SUB-STRUCT, not loose members, because BOTH shutdown paths that stop its
// sounds (cLegoMiniFig::ShutdownFootsteps 0x00451210, cLegoMechRacer::ShutdownFootsteps) form ONE pointer to
// +0x304 and index the handles off it (+0x8 / +0xc ...) -- the codegen of taking the block's address.
struct sWalkerFootsteps {
    int enabled;       // +0x00 (+0x304)  ctor 0; ProcessFootsteps does nothing while 0
    int m_08;          // +0x04 (+0x308)  ctor 0; meaning TODO
    struct cSoundEffect *sounds[6];  // +0x08 (+0x30c)  footstep sounds: PS2 0x34bbd0 calls slot 13 (StartSound) on them
    // The step table is part of this block: cLegoBergRacer::SetupFootsteps (PC 0x43e770) keeps &m_footsteps
    // in EBP and writes the count and records at block+0x34..+0x4c (disp8), not skeleton+0x338.
    char        _unk20[0x28 - 0x20];  // +0x20 (+0x324)
    int         m_stepIndex;     // +0x28 (+0x32c)  ctor 0; current footstep record
    float       m_stepEndTime;   // +0x2c (+0x330)  anim time at which the step cycle last wrapped
    int         m_stepLatch;     // +0x30 (+0x334)  ctor 0; "cycle finished" latch
    int         m_stepCount;     // +0x34 (+0x338)  records in use
    sWalkerStep m_steps[8];      // +0x38 (+0x33c..+0x39b)
};


struct cWalkerSkeleton : cSkeleton {
    // Secondary slots 11/12 -> the `@88@` thunks (bodies 0x00452fc0 / 0x00452dd0);
    // each thunk's jmp operand is a masked reloc.
    virtual int UpdatePhysics();            // secondary slot 11 -> @88@ thunk 0x0043e9d0
    virtual int PreparePhysics();           // secondary slot 12 -> @88@ thunk 0x0043e9e0
    int PreventCollisionImpulse(struct cCollisionInfo *info);   // 0x00452b30, secondary slot 13, `this` = the +0x58 subobject
    cWalkerSkeleton(sInitSkeleton &init);   // 0x00452460 (PS2 __ct__15cWalkerSkeletonFR13sInitSkeleton)
    virtual int GetObjectSize() { return 0x39c; }   // 0x004524b0 (PS2 cWalkerSkeleton::GetObjectSize) -- return 0x39c
    // 0x004524c0 (PS2 InitialiseWalkingValues__15cWalkerSkeletonFP10cLegoRaceri 0x0034afd0)
    void InitialiseWalkingValues(struct cLegoRacer *racer, int flag);
    // 0x00452a80 (PS2 SteerWalkerSkeletonByAngle__15cWalkerSkeletonFf 0x0034b4e0)
    void SteerWalkerSkeletonByAngle(float angle);
    void MoveWalkerSkeleton(float speed, int flag);   // 0x004525b0 (PS2 0x0034b040)
    void ProcessFootsteps(int leg);   // 0x00453210 (PS2 0x34bbd0)
    // 0x00452a40 (0x39; PS2 0x0034b4a0, Walker Skeleton.cpp) -- build a rotation Matrix from the
    // quaternion and store its THIRD COLUMN (m[2], m[5], m[8]) as the forward direction at +0x2b8.
    // ADDITIVE and NON-VIRTUAL, so the class layout is unchanged; the eight dependent dirs are
    // re-gated anyway because the rule says to.
    void SetForwardDirFromQuat(const struct Quaternion &q);

    // ===== DATA MEMBERS (skeleton spine run 27.11.2026; the class used to add no storage at all) =====
    // Extent PROVEN: cSkeleton ends at +0x2a4, GetObjectSize 0x004524b0 returns 0x39c. Offsets from the PC
    // ctor 0x00452460 and every PC body that reads them (Walker Skeleton.cpp, Minifigs.cpp, Lego Mech
    // Racer.cpp, Lego Berg Racer.cpp). Names are repo-local; `_unkNNN` = not read by any reconstructed body.
    struct cLegoRacer *m_msgTarget; // +0x2a4  ctor 0; cMechSkeleton forwards weapon-hit messages to it (the racer)
    int            _unk2a8;         // +0x2a8
    Vector         m_surfaceNormal; // +0x2ac  (cLegoBergRacer hands out its address)
    Vector         m_forwardDir;    // +0x2b8  SetForwardDirFromQuat (3rd rotation-matrix column)
    Vector         m_unk2c4;        // +0x2c4 (InitialiseWalkingValues sets it to (0,1,0); name [inferred])
    Vector         m_unk2d0;        // +0x2d0 (InitialiseWalkingValues copies m_unk2c4 into it; name [inferred])
    Vector         m_lastContact;   // +0x2dc  last ground contact (cLegoBergRacer hands out its address)
    sWalkerSeed    m_seed2e8;       // +0x2e8  ctor 1 -- carries the six ordered seed stores (see above)
    int            m_flag2ec;       // +0x2ec (the flag argument of InitialiseWalkingValues)
    float          _unk2f0;         // +0x2f0  float: UpdatePhysics adds DeltaTime to it and clamps it to 1 as the lerp factor
    float          _unk2f4;         // +0x2f4 (set to 1.0f by InitialiseWalkingValues)
    float          _unk2f8;         // +0x2f8  PreventCollisionImpulse sets 0.5f (PC 0x00452da2) on a steep slope
    int            m_footstepFx;    // +0x2fc  non-zero: footstep emitters fire
    struct cObject *_unk300;        // +0x300  PreventCollisionImpulse: the object standing under or against the walker
    sWalkerFootsteps m_footsteps;   // +0x304..+0x39b
    void SteerWalkerSkeleton(Quaternion &rotation);   // LR2.MAP SteerWalkerSkeleton__15cWalkerSkeletonFR10Quaternion; unused, return type [inferred]
};

inline sWalkerSeed::sWalkerSeed(cWalkerSkeleton *w)
{
    w->m_seed2e8.value = 1;     // +0x2e8
    w->m_msgTarget     = 0;     // +0x2a4
    w->m_footsteps.enabled = 0; // +0x304
    w->m_footsteps.m_stepIndex = 0; // +0x32c
    w->m_footsteps.m_stepLatch = 0; // +0x334
    w->m_footsteps.m_08    = 0; // +0x308
}

LR2_CHECK(sizeof(cWalkerSkeleton) == 0x39c);
LR2_CHECK((unsigned)&((cWalkerSkeleton *)0)->m_forwardDir == 0x2b8);
LR2_CHECK((unsigned)&((cWalkerSkeleton *)0)->m_seed2e8 == 0x2e8);
LR2_CHECK((unsigned)&((cWalkerSkeleton *)0)->m_footsteps == 0x304);
LR2_CHECK((unsigned)&((cWalkerSkeleton *)0)->m_footsteps.m_steps == 0x33c);

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cWalkerSkeleton_vt;   // 0x00531e78 primary vtable
extern int cWalkerSkeleton_vt2;  // 0x00531e28 secondary vtable (@+0x58)

#endif // WALKERSKELETON_H
