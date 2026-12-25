// Lego Wheel.cpp - cLegoWheel. PS2 twin Lego Wheel.cpp / cLegoWheel. Anchored by GetObjectSize = `mov eax,0x2c8; ret`
// (unique @0x0044b350, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef LEGOWHEEL_H
#define LEGOWHEEL_H
#include "LayoutCheck.h"

#include "Wheel.h"   // cWheel -- the ATTESTED base (its ctor 0x004cc820 is cLegoWheel's base-ctor call)

struct cLegoTyreMarks {
    int handle;
    int iceHandle;
    float f8;
    float width;
    float loBound;
    float hiBound;

    cLegoTyreMarks(float w, float b, float lo, float hi);  // 0x0044c2d0
    float CalculateIntensity(float t);                            // 0x0044c300
    void AddSkidding(const Vector &pos, const Vector &vel, const cBGRA &colour, float t); // 0x0044c340
    void StopSkidding();                                 // 0x0044c4b0
    void StopIceCracks();                                 // 0x0044c4d0
    void AddIceCracks(const Vector &pos, const Vector &normal); // 0x0044c4f0
};

// **`cLegoWheel : cWheel`, attested 2026-08-06**: its ctor 0x0044b2f0 calls 0x004cc820 = cWheel::cWheel.
// It installs three vtables -- primary 0x00531a88 @+0, secondary 0x00531a38 @+0x58, third 0x00531a34
// @+0x18c (the cPassiveForceObject subobject inherited via cWheel; see Wheel.h for why +0x18c is unmodelled).
// LR2.MAP attests __ct__10cLegoWheelFP10sInitWheel in Lego Wheel.cpp.
struct cLegoWheel : cWheel {
    // slots 11/12 -> `@88@` thunks 0x0044ca10 / 0x0044ca20, attested by LR2.MAP as
    // @88@UpdatePhysics__10cLegoWheelFv / @88@PreparePhysics__10cLegoWheelFv. Declared-only: the real
    // bodies are not reconstructed and each thunk's jmp operand is a masked reloc.
    virtual int UpdatePhysics();        // slot 11 -> @88@ thunk 0x0044ca10
    virtual int PreparePhysics();       // slot 12 -> @88@ thunk 0x0044ca20
    // 0x0044c040 (PS2 PreventCollisionImpulse__10cLegoWheelFP14cCollisionInfo). Slot 13 of the
    // SECONDARY (cMobilePhysics) vtable 0x00531a38 (+0x34 = 0x0044c040, read 30.11.2026): an OVERRIDE of
    // the cMobilePhysics virtual, so `this` is the +0x58 subobject (the body never reads it).
    void StoreSubFrameState(const Vector &pos, const Quaternion &rot);   // 0x0044bde0, PAL 0x00353450
    int PreventCollisionImpulse(struct cCollisionInfo *info);   // 0x0044c040
    // The destructor is the compiler's own: ??_G 0x0044b360 stores no table of cLegoWheel or cWheel, only those of the bases
    // that write one (cPassiveForceObject, cGeneralMobileFadable). `@88@` thunk 0x0044ca30.
    cLegoWheel(struct sInitWheel &init);   // 0x0044b2f0 -- defined in the .cpp to emit the vtable
    virtual int GetObjectSize() { return 0x2c8; }   // 0x0044b350 (PS2 cLegoWheel::GetObjectSize) -- return 0x2c8
    void InitialiseObject();   // 0x0044bdc0  base cWheel::InitialiseObject + zero @+0x2ac
    // 0x0044c630 (PS2 CollisionEffectCallBack__10cLegoWheelFP14cCollisionInfo 0x00353110). CORRECTED
    // 30.11.2026: it IS in a vtable -- secondary 0x00531a38 slot 4 -- and overrides cMobilePhysics slot 4,
    // which is why its `this` is the +0x58 subobject (the "negative offsets").
    void CollisionEffectCallBack(struct cCollisionInfo *info);
    // 0x0044c100 (PS2 ProcessMessage__10cLegoWheelFR8String24Pv, 928 bytes). CORRECTED 30.11.2026: the old
    // note said no vtable holds it -- the primary vtable 0x00531a88 has it at slot 15 (+0x3c = 0x0044c100),
    // so it overrides cObject::ProcessMessage. Forwards eight named messages to `*(this+0x40) + 0x1bc`.
    void ProcessMessage(struct String24 &msg, void *param);   // 0x0044c100
    void StoreSpecialContact(struct cCollisionInfo *info);  // 0x0044bf50, PAL 0x003535f0
    void MoveTheWheel(float length, float roadTorque);        // 0x0044c750, PAL 0x00354400

    // ===== OWN DATA (raw cleanup 03.12.2026) =====
    // Extent 0x2c8 is GetObjectSize 0x0044b350 and the `operator new(0x2C8)` in cLegoCar 0x00440D0E.
    // +0x294..+0x2ab: per-wheel placement written by cLegoCar::InitialiseObject 0x004421E8..0x00442207
    // (dir triple first, then the three scalars). Names [inferred]; roles TODO.
    Vector m_modelOffset;           // +0x294 where the wheel is drawn on the car, from sWheelData [inferred name]
    Vector m_dir2a0;                // +0x2a0 direction triple
    int   m_i2ac;                   // +0x2ac zeroed by the ctor 0x0044b2f0 and InitialiseObject 0x0044bdc0
                                    //        (PS2 0x00353420). Role unknown.
    cLegoTyreMarks m_tyreMarks;      // +0x2b0, constructed by the wheel ctor on both platforms
};
LR2_CHECK(sizeof(cLegoWheel) == 0x2c8);
LR2_CHECK((unsigned)&((cLegoWheel *)0)->m_i2ac == 0x2ac);

#endif // LEGOWHEEL_H
