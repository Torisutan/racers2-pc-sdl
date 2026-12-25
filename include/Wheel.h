// Wheel.cpp — cWheel. PS2 twin Wheel.cpp / cWheel. Anchored by GetObjectSize = `mov eax,0x294; ret` (unique @0x004cc930,
// single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef WHEEL_H
#define WHEEL_H
#include "LayoutCheck.h"

#include "GenMobile.h"   // cGeneralMobile spine -- the real base InitialiseObject (0x004bced0)
#include "BaseForceObjects.h"   // cPassiveForceObject -- the second base at +0x18c
#include "InitGeneralMobile.h"  // sInitGeneralMobile -- sInitWheel's head

struct sInitWheel;
struct cCar;

// **BASE CHAIN ATTESTED 2026-08-06 by decoding the ctor 0x004cc820:**
//   `cWheel : cGeneralMobileFadable, cPassiveForceObject`
// Its call at 0x004cc836 targets 0x0043f8d0 = cGeneralMobileFadable::cGeneralMobileFadable (primary chain),
// then `lea ecx,[esi+0x18c]; call 0x004cd7c0` constructs a SECOND base -- cPassiveForceObject -- at +0x18c.
// 0x18c = 396 decimal, which is exactly the oracle's `@396@` prefix (@396@__dt__6cWheelFv).
//
// BOTH BASES ARE MODELLED (2026-12-15): cPassiveForceObject became polymorphic (real virtual dtor), so it is
// now the real second base at +0x18c instead of an embedded member, and the ctor 0x004cc820 byte-matches
// with it (three vptr stores: 0x00536864 @+0, 0x00536814 @+0x58, 0x00536810 @+0x18c).
// REFUTED 2026-10-17 (spine-apply-cwaterfall-cwheel): the claim that cWheel carries no explicit
// fields is FALSE. Per docs/evidence/_audit/layout-cwaterfall-cwheel-lay1-2026-10-17.md the class is
// 0x294 (three-way attested) and has an OWN region +0x1f4..+0x293 = 0xa0 bytes, with one real
// 12-byte gap at +0x24c..+0x257; +0x268 is the sentinel -99999.0f (0xc7c34f80) NOT -FLT_MAX, and
// the record at +0x18 is a FLOAT. Those fields are NOT applied here because this model stops at
// +0x18c (see above).
// MEASURED BLOCKER (VC6 C2440 reveal, 2026-10-17): sizeof(cGeneralMobileFadable) == 92 == 0x5C, so
// own fields appended to this struct land at +0x5C, NOT +0x1f4, and sizeof(cWheel) becomes 0xFC
// instead of 0x294. That shifts EVERY cLegoWheel offset by 0xA0 and silently invalidates the
// byte-DONE goldens in src/car/Wheel.cpp and src/car/LegoWheel.cpp. Applying the lay1 own layout
// first needs the cPassiveForceObject / cMobilePhysics chain sized to +0x1f4 -- TODO, separate
// spine item. Two attempts spent here; the layout is banked in the lay1 doc, not in this header.
//
// NOTE the oracle spells the ctor arg as a POINTER (`__ct__6cWheelFP10sInitWheel`) while this declaration
// uses a reference. ABI-identical; left as a reference so the byte-matched cRegisterWheel::MakeGameObj is
// undisturbed. Flagged, not silently reconciled.
// sInitWheel -- the cWheel spawn descriptor: an sInitGeneralMobile head (0xf0) plus the tuning the ctor
// 0x004cc820 copies (each field's destination noted). Names follow the cWheel members they feed.
struct sInitWheel : sInitGeneralMobile {
    float  steerScale;          // +0xf0  -> +0x1f8
    float  brakeTorqueScale;    // +0xf4  -> +0x1fc
    float  engineTorqueScale;   // +0xf8  -> +0x200
    Vector suspensionAxis;      // +0xfc  -> +0x204
    Vector axleAxis;            // +0x108 -> +0x210
    float  radius;              // +0x114 -> +0x21c
    float  springRate;          // +0x118 -> +0x220 negated
    float  springDamping;       // +0x11c -> +0x224 negated
    float  restLength;          // +0x120 -> +0x228
    float  forceLeverScale;     // +0x124 -> +0x234
    float  tyreGrip;            // +0x128 -> +0x22c
    float  invWheelInertia;     // +0x12c -> +0x230
    int    i238;                // +0x130 -> +0x238
    int    m_134;               // +0x134  never read or written [inferred]: cLegoCar's static record 0x0056e098 ends at
                                //         0x0056e1d0, and the frame of cRegisterCar::MakeGameObj holds 0x138 bytes for one

    // [inferred] signature and defaults: cLegoCar::InitialiseObject's wheel record (0x00440b43..0x00440be3) and
    // cRegisterCar::MakeGameObj 0x004c7800 both copy a finished sInitGeneralMobile and then store these values.
    sInitWheel(const sInitGeneralMobile &mobile, float steer = 0.0f, float brake = 0.0f, float engine = 0.0f,
               const Vector &suspension = Vector(0.0f, 1.0f, 0.0f), const Vector &axle = Vector(1.0f, 0.0f, 0.0f))
        : sInitGeneralMobile(mobile)
    {
        steerScale = steer;
        brakeTorqueScale = brake;
        engineTorqueScale = engine;
        radius = 0.375f;
        springRate = 50000.0f;
        springDamping = 7000.0f;
        restLength = 0.3f;
        forceLeverScale = 0.75f;
        tyreGrip = 2.5f;
        invWheelInertia = 0.02f;
        i238 = 1;
        suspensionAxis = suspension;
        axleAxis = axle;
    }
};

struct cWheel : cGeneralMobileFadable, cPassiveForceObject {
    virtual int CanBePutToSleep() { return 0; }   // PC 0x00403910, PAL 0x00222db0
    // Slots 11/12 of the SECONDARY (cMobilePhysics) vtable 0x00536814 -> the `@88@` thunks
    // 0x004cd780 / 0x004cd790, attested by LR2.MAP as @88@UpdatePhysics__6cWheelFv /
    // @88@PreparePhysics__6cWheelFv. Both inherit the primary and secondary virtual slots.
    virtual int UpdatePhysics();     // secondary slot 11 -> @88@ thunk 0x004cd780
    virtual int PreparePhysics();    // secondary slot 12 -> @88@ thunk 0x004cd790
    cWheel(sInitWheel &init);   // 0x004cc820 -- DEFINED in the .cpp to emit the vtable (see there)
    virtual int GetObjectSize() { return 0x294; }   // 0x004cc930 (PS2 cWheel::GetObjectSize) -- return 0x294
    void InitialiseObject();    // 0x004cc940 (the base init cLegoWheel::InitialiseObject calls)
    // 0x004cca60 (PS2 PreventCollisionImpulse__6cWheelFP14cCollisionInfo). Slot 13 of the SECONDARY
    // vtable 0x00536814 -- an override of the cMobilePhysics virtual (`this` = +0x58 subobject).
    void YouveBeenLinked();     // 0x004cca10, PAL 0x00221e00
    void YouveBeenUnlinked();            // 0x004cca40 cObject slot 3, the unlink notify
    int PreventCollisionImpulse(struct cCollisionInfo *info);   // 0x004cca60
    void StoreSpecialContact(struct cCollisionInfo *info);      // 0x004cca80, PAL 0x00221e90
    // 0x004cd6a0 (PS2 ZeroKineticEnergy__6cWheelFv 0x00222a90, 92 bytes, oracle owner Wheel.cpp).
    // Slot 19 of the SECONDARY vtable -- an override of the cMobilePhysics virtual (named 30.11.2026),
    // so the body receives `this` = the +0x58 subobject.
    void ZeroKineticEnergy();   // 0x004cd6a0
    cCar *GetpCar();            // 0x004cca50, PAL 0x00221e40
    void GetWheelDirection(Quaternion &direction, int relative); // 0x004cd2d0, PAL 0x00222870
    void MoveTheWheel(float length, float roadTorque); // 0x004cd3e0, PAL 0x002229c0

    // ===== DATA MEMBERS (cLegoCar raw-cleanup run 30.11.2026) =====
    // Source: docs/evidence/_audit/layout-cwaterfall-cwheel-lay1-2026-10-17.md sections 2.4/2.5. Unblocked by
    // the skeleton spine run (27.11.2026): cGeneralMobileFadable now models its storage, so own fields land
    // at their real offsets instead of +0x5c (the blocker measured above). Extent 0x294 is asserted below.
    // Only the members a reconstructed function reads are NAMED; the rest of the confirmed table stays as
    // gaps until a body needs it (names are repo-local -- no PS2 member names exist).
    // +0x18c..+0x1f3 is the SECOND BASE, cPassiveForceObject (`@396@` thunks; ctor 0x004cd7c0 on `lea [esi+18ch]`).
    cObject *m_requestedParent;        // +0x1f4 parent applied by PreparePhysics [inferred]
    float m_steerScale;                  // +0x1f8 input to cCar::GetSteerAngle
    float m_brakeTorqueScale;            // +0x1fc input to cCar::GetBrakeTorqueMagnitude
    float m_engineTorqueScale;           // +0x200 input to cCar::GetEngineTorque
    Vector m_suspensionAxis;             // +0x204, wheel spring direction in car space
    Vector m_axleAxis;                   // +0x210 crossed with suspension axis for tyre tread direction
    float m_radius;                      // +0x21c, scales angular speed to tread speed
    float m_springRate;                  // +0x220 suspension displacement multiplier
    float m_springDamping;               // +0x224 suspension compression speed multiplier
    float m_restLength;                  // +0x228 uncompressed spring length
    float m_tyreGrip;                    // +0x22c friction coefficient
    float m_invWheelInertia;              // +0x230, scales wheel torque to angular acceleration
    float m_forceLeverScale;             // +0x234 scales the vertical component of the local force lever
    int   m_i238;                      // +0x238 state word: cLegoWheel::CollisionEffectCallBack 0x0044c630 only
                                       //        spawns its effect when it is 0x40 or 0x80 (`[esi+0x1e0]` off
                                       //        the +0x58 subobject). Meaning TODO.
    int m_lastContactFrame;             // +0x23c cAtomPhysics::UniqueFrameID at latest contact
    Vector m_contactNormal;             // +0x240, used by wheel traction and car chassis correction
    char  gap_24c[0x258 - 0x24c];
    float m_contactDistance;             // +0x258 collision ray distance latched by StoreSpecialContact
    float m_wheelAngle;                  // +0x25c wheel rotation (radians), wraps at 2 pi
    float m_f260;                      // +0x260 float CONFIRMED (lay1 2.5). cLegoCar::SndCalcBestWheelSpeed
                                       //        0x00444280 takes |m_f260| over the four wheels as the
                                       //        engine-sound wheel speed. Meaning beyond that: TODO.
    float m_suspensionLength;            // +0x264 filtered spring travel
    Vector m_wheelOffset;                // +0x268 wheel mount position relative to car
    int m_grounded;                      // +0x274 set to 1 while the wheel's contact is current
    int m_contactAge;                    // +0x278 frames since contact state changed
    cWheel *m_partnerWheel;             // +0x27c paired wheel for the contact-age average [inferred]
    cObject *m_contactOwner;            // +0x280 cWheel::UpdatePhysics takes it from the contacted body's owner
    float m_f284;                      // +0x284 float, slot CONFIRMED / type INFERRED (lay1 2.5: "torque");
                                       //        cLegoCar::SndCalcBestWheelSlip 0x00444310 takes its max over
                                       //        the two back wheels as the sound's wheel-slip level.
    Vector m_treadVelocity;              // +0x288 world-space rolling velocity before ground velocity
};

// cWheel extent: GetObjectSize 0x004cc930 is `mov eax,0x294; ret` and MakeGameObj pushes 0x294.
LR2_CHECK(sizeof(sInitWheel) == 0x138);
LR2_CHECK(sizeof(cWheel) == 0x294);
LR2_CHECK((unsigned)&((cWheel *)0)->pts == 0x18c + 4);   // second base: vptr at +0x18c, pts right after

#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// cRegisterWheel — object-registry factory for cWheel (PS2 cRegisterWheel, Wheel.cpp).
// It derives from cClassRegistration: the file-scope initializer 0x004cd730 runs the base ctor with the
// name "cWheel" (@0x0054aa98) and then overwrites the base vtable with its own (0x005368bc -- the
// REGISTRY's vtable, not any cWheel vtable). The registry object itself is gRegisterWheel @0x0067b690.
struct cRegisterWheel : cClassRegistration {
    cRegisterWheel();                                 // 0x004cd730  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004cd750  new(0x294) + cWheel ctor
};

// The registry's compiler-emitted vtable: an address claim only (reloc_target_check); no slots read.
extern int cRegisterWheel_vt;   // 0x005368bc

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterWheel;   // 0x0054aa94  (Wheel.cpp)

#endif // WHEEL_H
