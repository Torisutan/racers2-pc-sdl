// Stomper Mech.cpp - cLegoStomperMech. PS2 twin Stomper Mech.cpp / cLegoStomperMech. Anchored by GetObjectSize = `mov eax,0x31c; ret`
// (unique @0x00491aa0, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef STOMPERMECH_H
#define STOMPERMECH_H
#include "LayoutCheck.h"

#include "Skeleton.h"   // cSkeleton spine -- the real base ShutDownObject (0x004c2280)

// sInitLegoStomperMech -- the spawn descriptor (oracle: __ct__16cLegoStomperMechFR20sInitLegoStomperMech).
// The ctor hands it on BY ADDRESS, unchanged, to cSkeleton(sInitSkeleton&) 0x004c1ee0, so it begins with an
// sInitSkeleton [inferred: base, not member]. No PC body reads a field of its own; total size unknown.
struct sInitLegoStomperMech : sInitSkeleton {
};

// ShutDownObject callees (declared-only, reloc-masked): un-shadow the mech's render object (@+0x48) and the
// cSkeleton base teardown (cLegoStomperMech is cSkeleton-derived).
#include "RenderObject.h"   // cRenderObject (SetShadowable 0x004aa260, PS2-attested)   // 0x004aa260 cRenderObject::SetShadowable

// One stomp-step record (+0x2b4, stride 0xc, 8 entries; UpdateObject indexes it by m_stepIndex).
// Same role as cWalkerSkeleton's sWalkerStep, but the fields differ, so it is its own type.
struct cSoundEffect;          // SoundEffect.h -- the per-step emitter (StartSound slot 13)
struct sStomperStep {
    float shake;                        // +0x0  camera-shake amount; 0 = no shake
    cSoundEffect *emitter;              // +0x4  fired (slot 13) when the step triggers; may be null
    float trigger;                      // +0x8  anim time (at 30 fps) at which this step fires
};

// **`cLegoStomperMech : cSkeleton`, from the OG ctor 0x00491a60**: its base call targets 0x004c1ee0 =
// cSkeleton::cSkeleton(sInitSkeleton&), then it stores primary 0x0053423c @+0 and secondary 0x005341ec @+0x58
// (compiler-emitted from this declaration), zeroing +0x2a8/+0x2ac/+0x2b0/+0x314/+0x318 in between.
// Extent PROVEN: cSkeleton ends at +0x2a4 and GetObjectSize 0x00491aa0 returns 0x31c; the 8 x 0xc step table
// tiles +0x2b4..+0x314 exactly. Member names are repo-local [inferred] from UpdateObject 0x00493260.
struct cLegoStomperMech : cSkeleton {
    cLegoStomperMech(sInitLegoStomperMech &init); // 0x00491a60
    virtual int  GetObjectSize() { return 0x31c; }   // 0x00491aa0 (PS2 cLegoStomperMech::GetObjectSize) -- return 0x31c
    void InitialiseObject();     // 0x00491ab0 (slot 4) footstep sounds and step table by kind of walker
    void ShutDownObject();       // 0x00493240 (slot 7) un-shadow render obj @+0x48 + cSkeleton base teardown
    int  UpdateObject(float dt);  // 0x00493260 (slot 6) advance the stomp cycle + camera shake

    int          m_kind;            // +0x2a4  which walker, by its name: 1 blue mech, 2 hopper, 3 beast, 4 t-rex, 5 stegosaur, 0 none [inferred]
    int          m_stepCount;       // +0x2a8  ctor 0; step index wraps here
    int          m_stepIndex;       // +0x2ac  ctor 0; current step
    int          _unk2b0;           // +0x2b0  ctor 0; no reconstructed reader (TODO)
    sStomperStep m_steps[8];        // +0x2b4
    int          m_cycleDone;       // +0x314  ctor 0; latch set when the step index wraps
    float        m_cycleEnd;        // +0x318  ctor 0; anim time recorded at the wrap
};

LR2_CHECK(sizeof(cLegoStomperMech) == 0x31c);
LR2_CHECK((unsigned)&((cLegoStomperMech *)0)->m_steps == 0x2b4);

// cRegisterLegoStomperMech — object-registry factory for cLegoStomperMech (PS2 cRegisterLegoStomperMech, Stomper Mech.cpp).
// The cClassRegistration BASE is proved by the file-scope initialiser at 0x004933d0: it pushes the string
// at 0x00549194 ("cLegoStomperMech"), sets ecx to the global 0x005773d8, calls the shared base ctor
// 0x004bd200, and stores the registry vtable 0x00534290 at +0.
#include "ClassRegistration.h"
struct cRegisterLegoStomperMech : cClassRegistration {
    cRegisterLegoStomperMech();                       // 0x004933d0  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004933f0  new(0x31c) + cLegoStomperMech ctor
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterLegoStomperMech;   // 0x005490ec  (Stomper Mech.cpp)

// Compiler-emitted vtable: address claim only (reloc_target_check).
extern int cRegisterLegoStomperMech_vt;               // 0x00534290 -- slots NOT read

#endif // STOMPERMECH_H
