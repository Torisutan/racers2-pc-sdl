#ifndef LR2_BASEFORCEOBJECTS_H
#define LR2_BASEFORCEOBJECTS_H
#include "LayoutCheck.h"

// Base Force Objects.cpp — cPassiveForceObject / cReactiveForceObject: the base physics force-applier objects
// (each holds up to 2 contact records @this+4, stride 0x2c). PS2 oracle: Base Force Objects.cpp. PC cluster
// ~0x004cd7c0-0x004cdf00.
// cMaterialPoint — a contact record (0x2c bytes). The ctor zero-inits the first four dwords and sets the
// +0x28 inert flag; Initialise finishes setup.
#include "Maths.h"   // Vector -- the point's offset / acceleration triples are real Vectors

struct cAtomPhysics;  // MobilePhysics.h -- the contacted body (IsMobile slot 0, GetPosition 5, GetRotationMat 6)

// The init descriptor both Initialise and InitialiseWR take. TYPE NAME ORACLE-ATTESTED (LR2.MAP
// Initialise__14cMaterialPointFP18sInitMaterialPoint / InitialiseWR__...FP18sInitMaterialPointi).
// LAYOUT 04.12.2026 from InitialiseWR 0x004cdd70 (PS2 0x00213c10): the body pointer at +0x00 and a
// Vector at +0x04, copied 1:1 into the point's own +0x00 / +0x04. Member names [inferred].
struct sInitMaterialPoint {
    cAtomPhysics *m_body;      // +0x00
    Vector        m_pos;       // +0x04  body-relative contact position
};

struct cMaterialPoint {
    // LAYOUT 04.12.2026 (Material Point.cpp raw cleanup). Names [inferred]; roles from the PC bodies + PS2.
    cAtomPhysics *m_body;      // +0x00  the contacted body (0 = none)
    Vector        m_pos;       // +0x04  contact position: body-relative, lifted to world by Initialise
    Vector        m_accel;     // +0x10  the point's own acceleration (GetWorldAcceleration adds it)
    Vector        m_relPos;    // +0x1c  offset from the body centre (the w x r lever arm)
    int           f28;         // +0x28  1 = inert/detached (not mobile); record ends at 0x2c
    // Inline ctor: PS2 __ct__19cPassiveForceObjectFv 0x212390 runs it as the pts[2] array-ctor loop
    // (+0x00..+0x0c zeroed, +0x28 = 1) before the owner's own body.
    // [inferred] cLegoWheel::UpdatePhysics 0x0044bb51 (PS2 0x35317c) takes the whole position out, scales y and writes all three back.
    const Vector &GetPos() const { return m_pos; }
    void SetPos(const Vector &pos) { m_pos = pos; }
    cMaterialPoint() : m_body(0), m_pos(0.0f, 0.0f, 0.0f), f28(1) {}
    void Initialise(sInitMaterialPoint *init);     // 0x004cde00 (PS2 cMaterialPoint::Initialise)
    // 0x004cdd70 -- ADDITIVE, non-virtual, layout-inert. NAME AND SIGNATURE ORACLE-ATTESTED:
    // InitialiseWR__14cMaterialPointFP18sInitMaterialPointi (Material Point.cpp), which sits
    // IMMEDIATELY BEFORE Initialise in BOTH binaries (PS2 0x00213c10 then 0x00213ca0; PC 0x004cdd70
    // then 0x004cde00) and is the only cMaterialPoint method taking (descriptor*, int) -- exactly the
    // two-argument `(init, 0)` call Initialise makes. [declared-only]
    void InitialiseWR(sInitMaterialPoint *init, int flag);   // 0x004cdd70
    void GetWorldVel(struct Vector &out) const;   // 0x004cdf10 (PS2 0x213ec0)
    void GetWorldPos(Vector &out);                // 0x004cde60 (PAL 0x00213da0)
    void CacheWorldRelPos();                     // 0x004cdec0 (PAL 0x00213e40)
    void CacheAccelVec();                        // 0x004cdff0 [declared-only]
    void GetEffectiveInvMassMatrix(Matrix &out); // 0x004ce300
    // 0x004ce1c0 (PS2 GetWorldAcceleration__14cMaterialPointFR6Vector @0x2140b0). NOT const --
    // the mangling has no C before the F, unlike GetWorldVel above.
    void GetWorldAcceleration(struct Vector &out);
};

// POLYMORPHIC since 04.12.2026 (Force Objects.cpp raw cleanup): the +0x00 word is the compiler's vptr
// (vtable 0x00531adc), no longer a hand-written `void *vtable` field. LR2.MAP lists __vt__19cPassiveForceObject
// and __dt__19cPassiveForceObjectFv as multidef (inline) in Base Force Objects.cpp, and the OG array teardown
// in cContactForceController's ??_G 0x004e6740 is exactly this inline dtor's vptr reset per element.
struct cPassiveForceObject {
    virtual ~cPassiveForceObject() {}   // slot 0 (??_G PC 0x0044b3b0)
    cMaterialPoint pts[2];           // +0x04..+0x5b  (2 contact records, stride 0x2c)
    Vector         m_force;         // +0x5c..+0x67  world-space force sent to the contact bodies
    // Name and TU from LR2.MAP (Base Force Objects.cpp, PS2 .rodata 0x003878f0). RespondToCollisions 0x004e6ad0 reads it.
    static const float m_MaxContactDepth;         // 0x005368d8  0.03f (PS2 .rodata 0x003878e8)
    static const float m_MaxContactNormalSpeed;   // 0x005368dc  0.3f
    cPassiveForceObject();           // 0x004cd7c0
    int ForceObjectIsSleeping();   // 0x004cd820 (PS2 0x212410) -- both contact bodies asleep?
    // Push this object's stored force (@+0x5c) into both contacted bodies as linear force + torque.
    // `flip` negates it, as does being the SECOND contact. PS2 ApplyForce__19cPassiveForceObjectFi.
    void ApplyForce(int flip);     // 0x004cd910
    void GetWorldVelocityDiff(Vector &out); // 0x004cd8c0 (PAL 0x00212530)
    void GetWorldPositionDiff(Vector &out); // 0x004cd870 (PS2 0x002124c0)
    // 0x004cdb00 (PS2 SetupContactPoints__19cPassiveForceObjectFP14cCollisionInfo) -- declared-only.
    void SetupContactPoints(struct cCollisionInfo *info);
};

// cReactiveForceObject — cPassiveForceObject plus a world transform at +0x68 (which is exactly where the
// base ends, +0x64 being its last dword). Declared WITHOUT the matrix field: the only method reconstructed
// so far reaches it by cast, so laying the field out would assert a size this TU has not verified.
struct Vector;
struct cReactiveForceObject : cPassiveForceObject {
    // The start-up code 0x004e66c0 clears +0xbc before it stores this class's vptr (0x005368e0).
    cReactiveForceObject() : m_bc(0) {}

    // out = the world-space force whose acceleration along `dir` matches `accel` along `dir`.
    // PS2 GetWorldForceToProduceAccelerationInDirection__20cReactiveForceObjectFR6VectorRC6VectorRC6Vector.
    void GetWorldForceToProduceAccelerationInDirection(Vector &out, const Vector &accel,
                                                       const Vector &dir);   // 0x004cdc60
    // +0x68  the world transform GetWorldForceToProduceAccelerationInDirection applies (`out *= m`), 0x24
    // bytes; cForceContact's next attested field is at +0xbc. Name [inferred].
    Matrix m_transform;   // +0x68
    Matrix m_invTransform;   // +0x8c  filled by CacheMassMatrix(1)  [inferred] name
    char   padb0[0xbc - 0xb0];
    int    m_bc;             // +0xbc  cleared by the ctor and cForceContact::UpdatePhysics, set by its PreparePhysics [meaning TODO]
    void CacheMassMatrix(int invert);   // 0x004cdd00 (PS2 0x212b50)
    void GetWorldAccelDiff(Vector &out);   // 0x004cdc10 (PS2 GetWorldAccelDiff__20cReactiveForceObjectFR6Vector 0x212a10)
};
LR2_CHECK(sizeof(cPassiveForceObject) == 0x68);

#endif // LR2_BASEFORCEOBJECTS_H
