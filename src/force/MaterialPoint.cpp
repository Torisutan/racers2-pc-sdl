// Material Point.cpp — cMaterialPoint (a contact/attachment point on a physics body).
// PS2 oracle: Material Point.cpp (LR2.MAP). The class itself is declared in include/BaseForceObjects.h
// (it is embedded by value in cPassiveForceObject), but LR2.MAP gives it its OWN translation unit and the
// PC addresses sit in their own block after the BaseForceObjects cluster, so it gets its own file here.

#include "BaseForceObjects.h"
#include "Maths.h"   // Vector
#include "MathsConstants.h"

#include "Object.h"          // cObject::m_State.m_flags (the body owner's flag word)
#include "MobilePhysics.h"   // cAtomPhysics -- the contacted body: IsMobile (slot 0), GetPosition (slot 5),
                             // GetRotationMat (slot 6). The PS2 twins call the same three slots (+8/+0x1c/+0x20
                             // with its two-entry vtable header); the TU-local cAtomPhysicsBodyV view is retired.

// PC 0x004cde60, PAL 0x00213da0.
void cMaterialPoint::GetWorldPos(Vector &out)
{
    if (f28 != 0) {
        out = m_pos;
    } else {
        out = m_relPos;
        out += *m_body->GetPosition();
    }
}

// PC 0x004cdec0, PAL 0x00213e40.
void cMaterialPoint::CacheWorldRelPos()
{
    if (f28 != 0) {
        m_relPos = m_pos;
    } else {
        m_relPos = m_pos;
        m_relPos *= *m_body->GetRotationMat();
    }
}

// cMaterialPoint::GetWorldVel(Vector&) const  (OG 0x004cdf10, 0xd5; PS2 0x00213ec0) -- the body's velocity at this
// point: angular velocity x lever arm, plus the linear velocity. Store order z, x, y as in the PS2 twin.
void cMaterialPoint::GetWorldVel(Vector &out) const
{
    if (f28 != 0) {
        out = Vector(0.0f, 0.0f, 0.0f);
        return;
    }
    Vector rel = m_relPos;
    // The body is a cMobilePhysics (cAtomPhysics-derived per the oracle; that inheritance is not modelled
    // in MobilePhysics.h yet, hence the cast).
    const cMobilePhysics *body = (const cMobilePhysics *)m_body;
    float velX = rel.z * body->m_angVel.y - rel.y * body->m_angVel.z;
    float velY = rel.x * body->m_angVel.z - rel.z * body->m_angVel.x;
    out.z = rel.y * body->m_angVel.x - rel.x * body->m_angVel.y;
    out.x = velX;
    out.y = velY;
    out += body->m_vel;
}

// cMaterialPoint::CacheAccelVec()  (OG 0x004cdff0, 0x1c6 bytes; PS2 0x00213f60) -- the acceleration this point has
// from the body's spin alone: w x (w x r), plus the torque-free angular acceleration (L x w through the inverse
// inertia) x r. Zero while the record is off.
void cMaterialPoint::CacheAccelVec()
{
    if (f28 != 0) {
        m_accel = Vector(0.0f, 0.0f, 0.0f);
    } else {
        const cMobilePhysics *body = (const cMobilePhysics *)m_body;   // see GetWorldVel
        Vector arm = m_relPos;
        Vector centripetal;
        centripetal.CrossProduct(body->m_angVel, arm);
        centripetal.CrossProduct(body->m_angVel, centripetal);
        m_accel = centripetal;
        Vector angAccel;
        angAccel.CrossProduct(body->m_angMomentum, body->m_angVel);
        angAccel *= body->m_matD8;
        Vector tangential;
        tangential.CrossProduct(angAccel, arm);
        m_accel += tangential;
    }
}

// cMaterialPoint::GetWorldAcceleration(Vector&)  (OG 0x004ce1c0, 0x13f bytes; PS2
// GetWorldAcceleration__14cMaterialPointFR6Vector @0x2140b0) -- body-confirmed field for field.
//
// The world-space acceleration this contact point sees. Zero unless the record is live (+0x28 == 0) AND
// the contacted body has neither of two flag bits set -- so a sleeping or disabled body contributes
// nothing rather than being specially cased by the caller.
//
// Otherwise it is the sum of three terms:
//   * the body's linear acceleration (+0xfc..+0x104) scaled by the value at +0x124,
//   * this point's own stored acceleration (+0x10..+0x18),
//   * and the ROTATIONAL term w x r, where w is the body's angular acceleration (+0x108..+0x110)
//     TRANSFORMED INTO WORLD SPACE by the body's matrix at +0xd8 first, and r is this point's offset
//     (+0x1c..+0x24). That transform is why the twin materialises w as a local -- it is passed by
//     reference to Vector::operator*=(const Matrix&) and modified in place.
//
// NB the mangling has no `C` before the `F` (GetWorldAcceleration__14cMaterialPointFR6Vector), so unlike
// the sibling GetWorldVel this one is NOT const.
// Control bits 1 and 4 of the owner. The OG takes the word's address first, so this is an inline of the class at
// cObject+0x08 (cObjectControl on PS2, not modelled yet). Name [inferred].
static inline bool IsHeld(const unsigned int *control)
{
    return ((*control & 2) | ((*control >> 3) & 2)) != 0;
}

void cMaterialPoint::GetWorldAcceleration(Vector &out)
{
    cMobilePhysics *body = (cMobilePhysics *)m_body;
    if (f28 != 0 || IsHeld(&body->m_owner->m_State.m_flags)) {
        out = Vector(0.0f, 0.0f, 0.0f);
    } else {
        out.SetScaled(body->m_accumFC, body->m_invMass);
        Vector rel = m_relPos;
        out += m_accel;

        Vector w = body->m_accum108;
        w *= body->m_matD8;
        Vector add;
        add.CrossProduct(w, rel);
        out += add;
    }
}

// cMaterialPoint::Initialise(sInitMaterialPoint*)  (OG 0x004cde00, 0x51 bytes; PS2
// Initialise__14cMaterialPointFP18sInitMaterialPoint @0x00213ca0) -- forward the descriptor to
// InitialiseWR with flag 0, then, if the record came out live (+0x28 != 0), lift the point's
// body-relative offset at +0x04 into world space: rotate it by the body's matrix and add the body's
// position. A null descriptor does nothing at all.
//
// NOTE THE BODY POINTER IS RE-READ. The OG loads `[this]` fresh before EACH vtable dispatch rather
// than keeping it in the callee-saved register it already has -- so it is not cached in a local here.
// Only `&this->f04` is hoisted (the OG's `lea esi,[edi+4]`, computed once before the first call).
// NOTE ALSO the operand order of the three adds: the OG loads the BODY POSITION first and adds the
// point's own component to it, the same asymmetry the sibling GetWorldVel documents for its Z add.
void cMaterialPoint::Initialise(sInitMaterialPoint *init)
{
    if (init != 0) {
        InitialiseWR(init, 0);
        if (f28 != 0) {
            Vector *v = &m_pos;
            *v *= *m_body->GetRotationMat();
            const Vector &p = *m_body->GetPosition();
            v->x = p.x + v->x;
            v->y = p.y + v->y;
            v->z = p.z + v->z;
        }
    }
}

// cMaterialPoint::InitialiseWR(sInitMaterialPoint*, int)  (OG 0x004cdd70, 0x88 bytes; PS2
// InitialiseWR__14cMaterialPointFP18sInitMaterialPointi @0x00213c10) -- seed the record from the
// descriptor. A NULL descriptor zeroes the body pointer and the +0x04 offset vector and parks the record
// inert (+0x28 = 1). Otherwise copy the body pointer and the offset vector straight out of the
// descriptor, and set +0x28: forced inert when the caller passes a non-zero `flag`, otherwise inert
// exactly when the body is NOT mobile -- the sense the sibling GetWorldVel documents for +0x28.
//
// THE NULL BRANCH WRITES ITS ZEROS THROUGH THREE STACK SLOTS AND READS EACH BACK before storing to
// +0x04..+0x0c -- the same local-Vector-then-copy-out shape GetWorldVel needs above, for the same reason.
// Assigning the three components straight through a pointer emits the stores without the reload.
void cMaterialPoint::InitialiseWR(sInitMaterialPoint *init, int flag)
{
    if (init == 0) {
        Vector zero;

        m_body = 0;
        zero.x = 0.0f;
        zero.y = 0.0f;
        zero.z = 0.0f;
        m_pos = zero;
        f28 = 1;
        return;
    }

    m_body = init->m_body;
    m_pos = init->m_pos;
    if (flag != 0) {
        f28 = 1;
        return;
    }
    f28 = (m_body->IsMobile(0) == 0);
}

// [inferred] A diagonal matrix with the same value in all three places; the same text stands in ScShell.cpp, ScPhysics.cpp and
// MaterialPoint.cpp. Matrix::Set here: [inferred, known only from the bytes (owner OK 24.12.2026)].
inline void SetDiagonal(Matrix &matrix, float value)
{
    for (unsigned int row = 0; row < 3; row++)
        for (unsigned int column = 0; column < 3; column++)
            if (row == column)
                matrix.Set(row, column, value);
            else
                matrix.Set(row, column, 0.0f);
}

// PC 0x004ce300, PS2 0x00214210 -- how the point answers an impulse: the body's inverse inertia seen from the
// lever arm, plus its inverse mass. A point with no mobile body does not answer at all.
void cMaterialPoint::GetEffectiveInvMassMatrix(Matrix &out)
{
    if (f28 != 0) {
        SetDiagonal(out, 0.0f);
    } else {
        Vector arm = m_relPos;
        const cMobilePhysics *body = (const cMobilePhysics *)m_body;   // see GetWorldVel
        Matrix skew;
        skew.CreateSkewSymTransSquared(arm);
        out.GetMatMul(body->m_matD8, skew);
        float invMass = body->m_invMass;
        out.m[0] += invMass;
        out.m[4] += invMass;
        out.m[8] += invMass;
    }
}
