#include "CollisionSystem.h"
#include "MobilePhysics.h"
#include "MathsConstants.h"

// PC 0x004fc050, PAL 0x00212c20 (Collision Physics.cpp).
void cCollisionPhysics::TrackCollisionImpulse(cPhysicsCollInfo &body, cCollisionInfo &contact)
{
    body.v14 = Vector(0.0f, 0.0f, 0.0f);
    body.v20 = body.v14;
    float speed = contact.impulse.DotProduct(contact.normal);
    if (speed < 0.0f) {
        const Vector &r = contact.hitPoint;
        float magnitude = -(speed * (body.restitution + 1.0f));
        Vector spin;
        spin = Vector().CrossProduct(r, contact.normal);
        spin *= *body.inverseInertia;
        Vector arm;
        arm.CrossProduct(spin, r);
        float mass = arm.DotProduct(contact.normal) + body.inverseMass;
        magnitude = magnitude / mass;
        body.v14 = contact.normal;
        body.v14 *= magnitude;
        body.v20.CrossProduct(r, body.v14);
    }
}

// PC 0x004fc1f0, PAL 0x00212df0 (Collision Physics.cpp).
// OPEN (230 of 243 instructions): two products have their factors the other way round, and some loads stand elsewhere.
void cCollisionPhysics::ObjectCollisionImpulse(cPhysicsCollInfo &a, cPhysicsCollInfo &b,
                                               cCollisionInfo &contact)
{
    // One vector for the zero and for both lever products: retail keeps them in one stack slot.
    Vector lever(0.0f, 0.0f, 0.0f);
    a.v14 = lever;
    a.v20 = lever;
    b.v14 = lever;
    b.v20 = lever;
    float speed = contact.impulse.Dot(contact.normal);
    if (speed < 0.0f) {
        float magnitude = -((a.restitution * b.restitution + 1.0f) * speed);
        lever.CrossProduct(contact.hitPoint, contact.normal);
        Vector spin;
        spin = lever;
        spin *= *a.inverseInertia;
        Vector arm;
        arm.CrossProduct(spin, contact.hitPoint);
        float mass = arm.Dot(contact.normal) + a.inverseMass;
        lever.CrossProduct(contact.secondHitPoint, contact.normal);
        spin = lever;
        spin *= *b.inverseInertia;
        arm.CrossProduct(spin, contact.secondHitPoint);
        mass += arm.Dot(contact.normal) + b.inverseMass;
        magnitude /= mass;
        Vector impulse = contact.normal;
        // By component, as in MoveEmbeddedMobiles; [inferred]: with *= the last -= of this function would become a call.
        impulse.x *= magnitude;
        impulse.y *= magnitude;
        impulse.z *= magnitude;
        a.v14 = impulse;
        a.v20.CrossProduct(contact.hitPoint, impulse);
        b.v14 -= impulse;
        Vector torque;
        torque.CrossProduct(contact.secondHitPoint, impulse);
        b.v20 -= torque;
    }
}

// PC 0x004fc530. Inlined in the PAL MoveEmbeddedMobiles twin.
void CalculateDisplacementRatio(float massA, float massB, float &ratioA, float &ratioB)
{
    float totalMass = massA + massB;
    if (totalMass < 1.0f) {
        ratioA = ratioB = 0.5f;
    } else {
        ratioA = massB / totalMass;
        ratioB = massA / totalMass;
    }
}

// PC 0x004fc580, PAL 0x002130e0 (Collision Physics.cpp).
void cCollisionPhysics::MoveEmbeddedMobiles(cMobilePhysics *a, cMobilePhysics *b,
                                           cCollisionInfo &contact)
{
    if (!(contact.flags & 2)) {
        float ratioA, ratioB;
        float massA = a->m_mass;
        float massB = b->m_mass;
        CalculateDisplacementRatio(massA, massB, ratioA, ratioB);
        Vector posA = *a->GetPosition();
        Vector posB = *b->GetPosition();
        float displacementA = ratioA * contact.dist * 0.5f;
        posA.x += displacementA * contact.normalCopy.x;
        posA.y += displacementA * contact.normalCopy.y;
        posA.z += displacementA * contact.normalCopy.z;
        float displacementB = ratioB * contact.dist * -0.5f;
        posB.x += displacementB * contact.normalCopy.x;
        posB.y += displacementB * contact.normalCopy.y;
        posB.z += displacementB * contact.normalCopy.z;
        a->SetPosition(posA);
        b->SetPosition(posB);
    }
}

// PC 0x004fc4e0. Inlined into PAL MoveEmbeddedObject, 0x002132b0.
float ComputeDisplacementAmount(float speed)
{
    float clamped;
    if (speed < 5.0f)
        clamped = 5.0f;
    else if (speed > 20.0f)
        clamped = 20.0f;
    else
        clamped = speed;
    float fraction = (clamped - 5.0f) * (1.0f / 15.0f);   // Visual C++ 6 multiplies by the reciprocal
    return fraction * (0.7f - 0.3f) + 0.3f;
}

// PC 0x004fc680, PAL 0x002132b0 (Collision Physics.cpp).
void cCollisionPhysics::MoveEmbeddedObject(cMobilePhysics *body, cCollisionInfo &contact)
{
    if (contact.flags & 2)
        return;
    if (contact.normal.Dot(contact.normalCopy) >= 0.0f) {
        float speed = -contact.impulse.Dot(contact.normalCopy);
        float displacement = ComputeDisplacementAmount(speed);
        Vector position = *body->GetPosition();
        displacement *= contact.dist;
        position.x += displacement * contact.normalCopy.x;
        position.y += displacement * contact.normalCopy.y;
        position.z += displacement * contact.normalCopy.z;
        body->SetPosition(position);
    }
}
