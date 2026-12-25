// Base Force Objects.cpp — cPassiveForceObject. PS2 twin Base Force Objects.cpp. Backend base.

#include "BaseForceObjects.h"
#include "Maths.h"   // Vector + Matrix; operator*=(const Matrix&) @0x004a4e00 is the transform below
#include "MobilePhysics.h"
#include "CollisionSystem.h"
#include "Object.h"   // cObject::m_State.m_flags -- the contacted body owner's control word
#include "MathsConstants.h"

const float cPassiveForceObject::m_MaxContactDepth = 0.03f;         // 0x005368d8 (PS2 0x003878e8)
const float cPassiveForceObject::m_MaxContactNormalSpeed = 0.3f;   // 0x005368dc (PS2 0x003878f0)

// PC 0x004cdb00, PAL 0x002127e0. Lift each contact through its attachment chain.
void cPassiveForceObject::SetupContactPoints(cCollisionInfo *info)
{
    for (int i = 0; i < 2; ++i) {
        cAtomPhysics *body = info->bodies[i];
        const Vector *hitPoint = i == 0 ? &info->hitPoint : &info->secondHitPoint;
        Vector pos = *hitPoint;
        cAtomPhysics *parent = (cAtomPhysics *)body->GetpParentPhysics();
        while (parent) {
            Vector offset;
            ((cMobilePhysics *)body)->GetRelativeAttachedPos(offset);
            pos += offset;
            body = parent;
            parent = (cAtomPhysics *)body->GetpParentPhysics();
        }
        if (body->IsMobile(0) != 0)
            pos.TransposedMatMul(*body->GetRotationMat());
        else
            pos += *body->GetPosition();

        sInitMaterialPoint init;
        init.m_body = body;
        init.m_pos = pos;
        pts[i].InitialiseWR(&init, 0);
    }
}

// PC 0x004cd870, PS2 0x002124c0 (GetWorldPositionDiff__19cPassiveForceObjectFR6Vector).
// out = position of contact 1 minus position of contact 0.
void cPassiveForceObject::GetWorldPositionDiff(Vector &out)
{
    Vector other;
    pts[0].GetWorldPos(other);
    pts[1].GetWorldPos(out);
    out.x -= other.x;
    out.y -= other.y;
    out.z -= other.z;
}

// PC 0x004cd8c0, PAL 0x00212530.
void cPassiveForceObject::GetWorldVelocityDiff(Vector &out)
{
    Vector other;
    pts[0].GetWorldVel(out);
    pts[1].GetWorldVel(other);
    out.x -= other.x;
    out.y -= other.y;
    out.z -= other.z;
}

// A contacted physics body reached through a force-object's contact record. Slot 0 (vtable byte 0) returns
// whether the body is active; its @+4 sub-object holds the sleep/awake flags @+8. Placeholder-virtual view --
// only slot 0 is exercised. [inferred slot name]
struct cForceContactBody {
    virtual int IsActive(int a);   // vtable slot 0 (byte 0)
    // The body is a cMobilePhysics: the PS2 twin of ApplyForce renders this tail call as
    // TryToSleep__14cMobilePhysicsFv. Declared-only (masked reloc); a direct __thiscall, not a slot.
    void TryToSleep();             // 0x004a6a60
};

// cPassiveForceObject::ForceObjectIsSleeping()  (OG 0x004cd820, 0x47 bytes; PS2 0x212410) — walk the (up to 2)
// contact records @this+4 (stride 0xb ints): a force object is NOT sleeping as soon as a contacted body is
// active AND its flags (@*(body+4)+8) have both the 0x10 and 0x2 bits clear -> return 0; if neither of the two
// records qualifies, return 1 (sleeping). Body-confirmed == PS2 ForceObjectIsSleeping.
int cPassiveForceObject::ForceObjectIsSleeping()
{
    for (int i = 0; i < 2; i++) {
        cAtomPhysics *body = pts[i].m_body;
        if (body->IsMobile(0) && !body->m_owner->m_State.IsSleeping())
            return 0;
    }
    return 1;
}

// cPassiveForceObject::ApplyForce(int)  (OG 0x004cd910, 0x1e2 bytes; PS2 0x2125a0
// ApplyForce__19cPassiveForceObjectFi) -- push this object's stored force vector (@+0x5c) into both contacted
// bodies. For each of the 2 contact records whose +0x28 flag is clear, and whose body's flag word
// (@*(body+4)+8) has both the 0x10 and 0x2 bits clear: accumulate the force into the body's linear
// accumulator (+0xfc..+0x104) and its TORQUE accumulator (+0x108..+0x110) as cross(r, F), where r is the
// contact offset at rec+0x1c..+0x24. The force is NEGATED for the second contact (equal-and-opposite) and
// again when `flip` is set. If anything was applied, any contacted body that is now flagged asleep gets its
// +0xa0 byte set. Finally, when exactly one of the two records is live, that record's body is asked to sleep.
// BODY-CONFIRMED vs the PS2 twin: same guards, same +0x2c stride, same cross-product term order, same
// one-live-record sleep decision. The twin also NAMED the tail callee (TryToSleep__14cMobilePhysicsFv) and
// showed that its two call sites take DIFFERENT bodies (record 0 vs record 1) -- Ghidra had dropped the arg.
void cPassiveForceObject::ApplyForce(int flip)
{
    if (ForceObjectIsSleeping())
        return;

    int applied = 0;
    int i;
    for (i = 0; i < 2; i++) {
        if (pts[i].f28 == 0) {
            cMobilePhysics *body = (cMobilePhysics *)pts[i].m_body;
            if (!body->m_owner->m_State.IsSleeping()) {
                applied = 1;
                Vector force = m_force;
                if (i == 1)
                    force *= -1.0f;
                if (flip)
                    force *= -1.0f;
                body->m_accumFC += force;
                Vector offset = pts[i].m_relPos;
                Vector torque;
                torque.CrossProduct(offset, force);
                body->m_accum108 += torque;
            }
        }
    }

    if (applied) {
        for (i = 0; i < 2; i++) {
            if (pts[i].f28 == 0 && pts[i].m_body->m_owner->m_State.IsSleeping())
                ((cMobilePhysics *)pts[i].m_body)->m_a0 = 1;
        }
    }

    int fixed0 = pts[0].f28;
    int fixed1 = pts[1].f28;
    if (fixed0 == 0 && fixed1 != 0)
        ((cMobilePhysics *)pts[0].m_body)->TryToSleep();
    if (fixed0 != 0 && fixed1 == 0)
        ((cMobilePhysics *)pts[1].m_body)->TryToSleep();
}

// cPassiveForceObject::cPassiveForceObject()  (OG 0x004cd7c0, 0x52; PS2 __ct__19cPassiveForceObjectFv 0x212390)
// -- zero-init the two contact records (@+4, stride 0x2c: clear the first 4 dwords, set the +0x28 active flag),
// clear the three tail dwords (+0x5c/+0x60/+0x64), then Initialise both material points. The vptr store is
// the compiler's (cPassiveForceObject is polymorphic since 04.12.2026).
cPassiveForceObject::cPassiveForceObject()
    : m_force(0.0f, 0.0f, 0.0f)
{
    pts[0].Initialise(0);
    pts[1].Initialise(0);
}

// cReactiveForceObject::GetWorldAccelDiff(Vector&)  (OG 0x004cdc10, 0x45 bytes; PS2 0x212a10) -- the
// world acceleration of contact 0 minus that of contact 1.
void cReactiveForceObject::GetWorldAccelDiff(Vector &out)
{
    pts[0].GetWorldAcceleration(out);
    Vector other;
    pts[1].GetWorldAcceleration(other);
    out -= other;
}

// cReactiveForceObject::GetWorldForceToProduceAccelerationInDirection(Vector&, const Vector&, const Vector&)
// (OG 0x004cdc60, 0x92 bytes; PS2 0x212a80
//  GetWorldForceToProduceAccelerationInDirection__20cReactiveForceObjectFR6VectorRC6VectorRC6Vector)
// Given a desired acceleration and a direction, return the world-space force that produces it along that
// direction: seed `out` with `dir`, push it through this object's world transform @+0x68, then scale `dir`
// by the ratio (accel . dir) / (out . dir).
// BODY-CONFIRMED vs the PS2 twin: same seed-copy, same transform call, same dot-ratio, same final scale.
// The twin is also what NAMED the callee — it renders the transform as `__amu__6VectorFRC6Matrix`, which
// located Vector::operator*=(const Matrix&) at 0x004a4e00 (an address referenced nowhere in the tree until
// now; see Maths.h). The matrix is reached by CAST rather than a declared field: +0x68 is exactly where the
// cPassiveForceObject base ends, but this TU has not verified the matrix's extent.
// NOTE the asymmetric dot orders — numerator x,y,z but denominator x,z,y — reproduced as the OG has them.
void cReactiveForceObject::GetWorldForceToProduceAccelerationInDirection(Vector &out, const Vector &accel,
                                                                        const Vector &dir)
{
    out = dir;
    out *= m_transform;
    Vector v = out;
    float f = (((accel.z)) * dir.z + accel.x * dir.x + accel.y * dir.y) /
              (v.z * dir.z + v.x * dir.x + v.y * dir.y);
    out.x = f * dir.x;
    out.y = f * dir.y;
    out.z = f * dir.z;
}

// cReactiveForceObject::CacheMassMatrix(int)  (OG 0x004cdd00, 0x48 bytes; PS2 0x212b50) -- the summed
// effective inverse mass matrix of both contacts; with `invert`, also cache its inverse @+0x8c.
void cReactiveForceObject::CacheMassMatrix(int invert)
{
    pts[0].GetEffectiveInvMassMatrix(m_transform);
    Matrix other;
    pts[1].GetEffectiveInvMassMatrix(other);
    m_transform += other;
    if (invert)
        m_invTransform.Invert(m_transform);
}
