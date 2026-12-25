// Anim Master.cpp - cAnimMaster. PS2 twin Anim Master.cpp / cAnimMaster. Anchored by GetObjectSize = `mov eax,0x1ac; ret`
// (unique @0x004c51f0, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef ANIMMASTER_H
#define ANIMMASTER_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)
#include "Maths.h"    // Vector, Quaternion (sAnimFrame)

// An animation slot/element. cAnimMaster holds a pointer array to these @+0x90 (indexed [i]). Only the
// fields these accessors touch are mapped: +0x00 cleared by StopAnim; +0x0c / +0x10 hold the "manual"
// animation parameters. The setters copy them as raw dwords (the OG uses integer MOV, not x87), and
// GetAnimBlend reads +0x10 back as a float -- so the field is stored int-wise and read float-wise.
//
// 2026-11-27 (raw cleanup): this is THE header type of the anim player (PS2 cAnimPlayer, size 0x34 -- the
// `operator new(0x34)` in cAnimMaster::InitialiseObject). It absorbed the two former per-use views
// cAnimBuffer (ctor) and cAnimPlayerSlot (dtor + Activate), so the slot array has ONE element type.
// 04.12.2026: renamed cAnimElem -> cAnimPlayer (the PS2 name) and src/anim/AnimPlayer.cpp now defines its
// members against THIS struct (its former .cpp-local duplicate is gone). +0x0c/+0x10 are real floats:
// LR2.MAP attests SetManualParameters(int,float,float,float), SetManualSpeed(int,float),
// SetAnimBlend(float,int) and Activate(sAnimLoaderEntry*,float,float).
// One sampled pose: the root's two vectors and one rotation per bone. cAnimPlayer and cAnimMaster each hold one
// and BlendTwoFrames mixes two of them. Type name from LR2.MAP (BlendTwoFrames__11cAnimMasterFR10sAnimFrameR10
// sAnimFramefi); field names [inferred].
struct sAnimFrame {
    float       time;       // +0x00  play position
    Vector      rootPos;    // +0x04  -> cSkeleton::m_rootPos
    Vector      rootMove;   // +0x10  -> cSkeleton::m_rootMove
    Quaternion *quats;      // +0x1c  one per bone
};

struct sAnimSlot;   // AnimHandler.h -- PS2 sAnimLoaderEntry, the handler table entry Activate is handed
struct cAnimPlayer {
    cAnimPlayer(int count);                                 // 0x004f6840  (PS2 0x2D1860)
    ~cAnimPlayer();                                         // 0x004f68a0  (PS2 0x2D18D0, non-virtual)
    void Activate(sAnimSlot *entry, float speed, float blend); // 0x004f68c0  (PS2 0x2D1930)
    void ResetAnim();   // 0x004f6dc0  (PS2 0x2D1EA0; ResetAnimations calls this on each non-idle slot)
    void UpdateAnim(float dt, int reset);  // 0x004f68f0  (PS2 0x2D1950; ProcessActiveAnims calls it per non-idle slot)
    int        m_active;      // +0x00  Activate sets 1; StopAnim clears it
    sAnimSlot *m_entry;       // +0x04  the active loader entry (Activate arg 1)
    int        m_frameCount;  // +0x08  ctor arg (sizes the +0x30 block: count << 4)
    float      m_speed;       // +0x0c  Activate arg 2 / SetManualParameters x / SetManualSpeed
    float      m_blend;       // +0x10  Activate arg 3 / SetManualParameters y / SetAnimBlend / GetAnimBlend
    sAnimFrame m_frame;       // +0x14  Activate/ResetAnim zero its time, WalkerSkeleton reads it; quats is the
                              //        "Frame Quat space for animplayer" block (GetMemoryHigh(count << 4))
};
LR2_CHECK(sizeof(cAnimPlayer) == 0x34);

// cAnimMaster — per-skeleton animation controller (cObject-derived, vtable 0x00536604, size 0x1ac).
// Made by cAnimMaster(cSkeleton* owner, unsigned char* animData) 0x004c51b0: stores owner@+0x5c and sets
// owner+0x1e4 = this (the skeleton's back-pointer). Anim ptr array @+0x90. PS2 Anim Master.cpp.
void operator delete(void *p);          // 0x004a41b0

#include "MemorySystem.h"   // cMemorySystem::GetMemorySys / GetMemoryHigh
#include "AnimHandler.h"    // cAnimHandler::GetHandler (0x4f63c0) + its sAnimSlot table (m_slots)

// ShutDownObject deletes the 4 anim players @+0x90..+0x9c; cAnimPlayer has a non-virtual real
// dtor, so `delete` inlines the null-check + dtor + operator delete.

// (The former `sAnimMasterOwnerView` raw view of the owner's +0x18c / +0x190 is gone since the skeleton
// spine run 27.11.2026: cSkeleton models them as m_skelFlags / m_animBufSize; AnimMaster.cpp includes
// Skeleton.h for them.)
struct cSkeleton;

// LAYOUT (2026-11-27, from the PC ctor 0x004c51b0, SetupAllAnimsInSkeleton 0x004c53a0 and every body in this TU):
// cObject base 0x58 (Object.h), then the members below; total 0x1ac = GetObjectSize, asserted after.
struct cAnimMaster : cObject {
    int           _unk58;           // +0x058  not touched by any reconstructed body (TODO)
    cSkeleton    *m_owner;          // +0x05c  ctor arg; owner+0x1e4 = this
    sAnimFrame    m_frame;          // +0x060  BlendTwoFrames' output; quats = the "QSpace for anim master" block
    int           m_animBufSize;    // +0x080  copied from owner+0x190, handed to every player ctor
    int           m_mode;           // +0x084  state: UpdateObject runs only in 1/2 (ScriptActor sets 1)
    int           m_runState;       // +0x088  1 once ProcessAutoAnimation has bound RUN_LOOP
    // +0x08c  1.0f stored/forwarded as a RAW DWORD (SetManualSpeed takes int); cSplineSkeleton::ResetAnimParams
    // stores a real float into it (fld/fstp) -> float view in a layout-neutral anonymous union (03.12.2026).
    union {
        int       m_speed;
        float     m_speedF;
    };
    cAnimPlayer  *m_elems[4];       // +0x090  the 4 anim players
    cAnimHandler *m_handler;        // +0x0a0  cAnimHandler::GetHandler()
    int           m_numAnims;       // +0x0a4  valid entries of m_animIds
    int           m_animIds[0x40];  // +0x0a8  handler slot index per loaded anim
    unsigned char *m_animData;      // +0x1a8  ctor arg 2; SetupAllAnimsInSkeleton loads from file when 0, then clears it


    void  InitialiseObject();           // 0x004c5230 (PS2 InitialiseObject__11cAnimMasterFv, slot 4)
    void  ShutDownObject();              // 0x004c52e0 (slot 7) free anims/handler + delete 4 players + free @+0x7c + base
    void  FreeAllAnims();                // 0x004c5530 [DONE base] release each active anim via the handler @+0xa0
    cAnimMaster(cSkeleton *owner, unsigned char *animData);   // 0x004c51b0 (PS2 __ct__11cAnimMasterFP9cSkeletonPUc)
    void  SetupAllAnimsInSkeleton();     // 0x004c53a0 (PS2 SetupAllAnimsInSkeleton__11cAnimMasterFv)
    void  ActivateAllAnims();                // 0x004c54f0 (declared-only, thiscall)
    virtual int   GetObjectSize() { return 0x1ac; }   // 0x004c51f0 (PS2 cAnimMaster::GetObjectSize) -- return 0x1ac
    virtual ~cAnimMaster();              // 0x004c5220 (vtable 0x536604 + tail-jmp to ~cObject 0x4a2ed0); its compiler-generated ??_G is 0x004c5200 (slot 0)

    // The slot pointer array lives at this+0x90; Elem(i) is the i-th element pointer.
    cAnimPlayer *Elem(int i) { return m_elems[i]; }

    void  InitAnimIntoSlot(char *name, int slot);        // 0x004c55f0 (PS2 InitAnimIntoSlotFPci) load anim into slot
    // Resolve an animation NAME to its id (PS2 FindAnimationID__11cAnimMasterFPci), then bind an already
    // resolved id into a slot (PS2 InitAnimIDIntoSlot__11cAnimMasterFii) — the id-taking counterpart of
    // InitAnimIntoSlot. Both declared-only here; named from the PS2 twin of cLegoMiniFig::ModeInitDriving.
    int   FindAnimationID(char *name, int flag);         // 0x004c5560
    void  InitAnimIDIntoSlot(int animId, int slot);      // 0x004c5640
    // 0x004c5680 -- ORACLE-ATTESTED (t236): `StopAnim__11cAnimMasterFi`. The old `StopAnim` was a
    // structural description of the body (it zeroes Elem(i)->m_active), not a name; zeroing that field
    // is how the class STOPS an animation.
    void  StopAnim(int i);                               // 0x004c5680  Elem(i)->m_active = 0
    void  SetManualParameters(int i, float speed, float blend, float unused); // 0x004c56a0  ret 0x10 (PS2 Fifff)
    void  SetManualSpeed(int i, float v);                // 0x004c56c0  Elem(i)->m_speed = v (PS2 Fif)
    void  SetAnimBlend(float blend, int i);              // 0x004c56e0  value-FIRST (PS2 Ffi); Elem(i)->m_blend
    float GetAnimBlend(int i);                           // 0x004c5700  return Elem(i)->m_blend
    void  SetManualBlend(float blend);                   // 0x004c5720 (PS2 SetManualBlend(float), SetManualBlend__11cAnimMasterFf) -- PARAM IS A REAL FLOAT: LR2.MAP attests Ff and the PC body does fld/fsub on the arg dword. The old `int` was a raw-dword convenience (like SetAnimBlend), NOT an attestation of the type; callers pass real floats.
    int   UpdateObject(float dt);                        // 0x004c5340 (slot 6; PS2 0x2d0c70) per-frame tick
    // The three thiscall callees UpdateObject drives, resolved from its own call displacements
    // (0x004c5363+0x7ed, 0x004c538b+0x3c5, 0x004c5393+0x43d). Declared-only; UNATTRIBUTED, so they keep
    // the file's existing Helper<addr> convention rather than an invented name.
    void  ProcessAutoAnimation(float dt);                        // 0x004c5b50
    void  ProcessActiveAnims(float dt, int reset);             // 0x004c5750
    void  BlendActiveAnims(int reset);                   // 0x004c57d0 (PS2 BlendActiveAnims__11cAnimMasterFi)
    void  ApplyFrameToSkeleton(int reset, cAnimPlayer *player);   // 0x004c58c0 (PS2 Fi P11cAnimPlayer)
    void  BlendTwoFrames(sAnimFrame &frame1, sAnimFrame &frame2, float weight, int reset);   // 0x004c59b0
    void  ResetAnimations();                             // 0x004c5790 (PS2 ResetAnimations__11cAnimMasterFv);
                                                         // named from the PS2 call site in
                                                         // ResetAnimParams__15cSplineSkeletonFv @0x2c6990
};
LR2_CHECK(sizeof(cAnimMaster) == 0x1ac);

#endif // ANIMMASTER_H
