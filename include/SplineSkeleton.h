
#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)
// SplineSkeleton.cpp - cSplineSkeleton. PS2 oracle: LR2.MAP attests SplineSkeleton.cpp owning
// cSplineSkeleton (__ct__15cSplineSkeletonFP19sInitSplineSkeleton, __vt__15cSplineSkeleton,
// InitialiseObject/UpdateObject/ResetAnimParams/SetSplineAndSkeleton/StartMotion/StopMotion) plus its
// cRegisterSplineSkeleton factory. A cObject-derived game object that drives a cSkeleton along a cSpline.
//
// Fields: see the DATA MEMBERS block of cSplineSkeleton below (03.12.2026: real cObject subclass).

#ifndef SPLINESKELETON_H
#define SPLINESKELETON_H
#include "LayoutCheck.h"

#include "AnimMaster.h"   // cAnimMaster::ResetAnimations (the skeleton's @+0x1e4 sub-object)

// The skeleton sub-object at skeleton+0x54 that StartMotion pokes (formerly the placeholder view
// `cSkeletonMotionSub`) IS cObject::m_physics -- cSkeleton is a cObject, and +0x54 is cObject's physics body
// (PS2 +0x50: cObject's PS2 layout is the PC one shifted -4). Its slot-0 virtual is cAtomPhysics::IsMobile(int)
// and the +0x0c bit 0 is cAtomPhysics::m_immobile (MobilePhysics.h), so the idiom reads: freeze the
// skeleton's own physics while the spline drives it (immobile = IsMobile(0)).
#include "Spline.h"     // cSpline : cObject (m_length @+0x68)
#include "Skeleton.h"   // cSkeleton (m_physics @+0x54, m_animMaster @+0x1e4)
#include "InitCObject.h"

// sInitSplineSkeleton -- the spawn descriptor (PS2 __ct__15cSplineSkeletonFP19sInitSplineSkeleton takes it BY
// POINTER). 0x74 bytes: ConvertInitDataToNewFormat upgrades older blobs to exactly that size. The base is the
// 0x34-byte sInitCObject (InitCObject.h); the ctor 0x004d62b0 copies +0x64..+0x70 into the object's
// +0xac..+0xb8. Names are repo-local. MERGED 03.12.2026 with the TU-local flat copy in
// src/events/ScriptActor.cpp (same 0x74 layout: ctl / two String24 / two String24 / four dwords).
struct sInitSplineSkeleton : sInitCObject {
    String24 splineName;     // +0x34  copied to cSplineSkeleton::m_splineName (InitialiseObject)
    String24 skeletonName;   // +0x4c  copied to cSplineSkeleton::m_skeletonName
    float    f64;            // +0x64  -> m_ac (version 2 blobs default it to 0) [meaning TODO]
    float    f68;            // +0x68  -> m_b0 (version 2 default 0) [meaning TODO]
    float    speedPercent;   // +0x6c  -> m_speedPercent (version 2 default 0)
    float    animSpeed;      // +0x70  -> m_animSpeed (versions 2 and 3 default it to 1.0f). cScriptActor::
                             //        Initialise 0x0047c090 does NOT write it (the OG passes stack residue;
                             //        both platforms zero exactly three dwords, PS2 0x002ea468/6c/78).

    // cScriptActor::Initialise's in-place build (OG 0x0047c090): the two name copies run BEFORE the two
    // String24("") ctor calls, which run BEFORE the three dword stores -- so the names are mem-initialised
    // and the dwords are assigned in the BODY.
    sInitSplineSkeleton()
        : sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24("")), splineName(""), skeletonName("")
    {
        f64 = 0.0f;
        f68 = 0.0f;
        speedPercent = 0.0f;
    }
};
LR2_CHECK(sizeof(sInitSplineSkeleton) == 0x74);

struct cSplineSkeleton : cObject {
    // CTOR ADDRESS CORRECTED 2026-10-15: the header used to pin this at 0x004d6b00, which is a
    // DIFFERENT class, cSplineLinker (eObjType 9, vtable 0x00536ac0, SplineLinker.cpp). Ours is 0x004d62b0: exact body match
    // to PS2 __ct__15cSplineSkeletonFP19sInitSplineSkeleton (0x2c60a0, 0x118), eObjType 7, vtable
    // 0x00536a54, and it sits immediately before InitialiseObject 0x004d6350 exactly as the PS2 ctor sits
    // before InitialiseObject 0x2c61c0.
    cSplineSkeleton(sInitSplineSkeleton *init);   // 0x004d62b0 [declared-only ctor; masked reloc]
    void InitialiseObject();  // 0x004d6350 (vtable slot 4; PS2 InitialiseObject__15cSplineSkeletonFv @0x002c61c0)
    int  UpdateObject(float dt);  // 0x004d65d0 (vtable slot 6; PS2 0x002c6590)
    void ResetAnimParams();   // 0x004d6aa0 (PS2 ResetAnimParams__15cSplineSkeletonFv @0x002c6990)
    void StartMotion();       // 0x004d6530 (PS2 StartMotion__15cSplineSkeletonFv     @0x002c6480)
    void StopMotion();        // 0x004d65a0 (PS2 StopMotion__15cSplineSkeletonFv      @0x002c6540)
    void SetSplineAndSkeleton(cSpline *spline, cSkeleton *skel);   // 0x004d64d0
                              // (PS2 SetSplineAndSkeleton__15cSplineSkeletonFP7cSplineP9cSkeleton @0x002c63f0)

    // ===== DATA MEMBERS (03.12.2026; was raw `(char *)this + N`) =====
    // Offsets from the PC ctor 0x004d62b0 (= PS2 0x2c60a0, same offsets) and every body in
    // src/splineskeleton/SplineSkeleton.cpp. Size 0xc0 = MakeGameObj's allocation. Names repo-local.
    String24     m_splineName;     // +0x58  from init->splineName; GetcObject key for m_spline
    String24     m_skeletonName;   // +0x70  from init->skeletonName; GetcObject key for m_skeleton
    cSpline     *m_spline;         // +0x88  the path (ctor 0)
    cSkeleton   *m_skeleton;       // +0x8c  the driven skeleton (ctor 0)
    float        m_splineLength;   // +0x90  copy of m_spline->m_length
    float        _unk94;           // +0x94  ctor 0; UpdateObject keeps the z of the skeleton's root move here
    float        m_speed;          // +0x98  m_splineLength * m_speedPercent * 0.01f (ctor 0)
    unsigned int m_flags;          // +0x9c  bit 0x20 = motion stopped / unresolved; ctor 2
    Vector       m_a0;             // +0xa0  zeroed by ctor and InitialiseObject [meaning TODO]
    float        m_ac;             // +0xac  from init->f64 [meaning TODO]
    float        m_b0;             // +0xb0  from init->f68 [meaning TODO]
    float        m_speedPercent;   // +0xb4  from init->speedPercent (percent of the spline length per second)
    float        m_animSpeed;      // +0xb8  from init->animSpeed; ResetAnimParams seeds the anim master with it
    int          m_animReset;      // +0xbc  InitialiseObject 1, ResetAnimParams 0 [name inferred]
};
LR2_CHECK(sizeof(cSplineSkeleton) == 0xc0);
LR2_CHECK(offsetof(cSplineSkeleton, m_spline) == 0x88);
LR2_CHECK(offsetof(cSplineSkeleton, m_animSpeed) == 0xb8);

// cClassRegistration lives in its own header now -- it is the common base of EVERY cRegisterX object, and
// gained a second consumer (cRegisterWeaponPickup) in tick 32d. Definition unchanged.
#include "ClassRegistration.h"

// cRegisterSplineSkeleton - the object-registry factory for cSplineSkeleton (LR2.MAP attests
// cRegisterSplineSkeleton + MakeGameObj__23cRegisterSplineSkeletonFiPv in SplineSkeleton.cpp).
struct cRegisterSplineSkeleton : cClassRegistration {
    cRegisterSplineSkeleton();                       // file-scope global's ctor, inlined into the .cpp's $E init
    void *MakeGameObj(int version, void *initData);   // 0x004d6a00  new(0xc0) + cSplineSkeleton ctor (vtable slot 1)
    int   ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int avail);
                                                     // 0x004d6a30 (vtable slot 3; PS2
                                                     // ConvertInitDataToNewFormat__23cRegisterSplineSkeletonFPvRUiiUi @0x002c6900)
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterSplineSkeleton;   // 0x0054aca4  (SplineSkeleton.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterSplineSkeleton_vt;      // 0x00536aa4

#endif // SPLINESKELETON_H
