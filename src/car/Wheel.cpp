// Wheel.cpp — cWheel. PS2 twin Wheel.cpp / cWheel. Backend base.

#include "FloatBits.h"
#include "Wheel.h"
#include "PortableMaths.h"
#include "Car.h"
#include "MathsConstants.h"

#include <math.h>

#include "Maths.h"   // Vector (the +0x240/+0x268 fields are Vector value-type assignments)
#include "CollisionSystem.h"   // cCollisionInfo::flags (PreventCollisionImpulse) + the engine operator
#include "MobilePhysics.h"
                               // new (OG 0x004a4190) and placement new, formerly declared locally here

// cWheel::YouveBeenUnlinked()  (OG 0x004cca40, 0x0b bytes; cObject slot 3) -- unlinked: nothing to link back to.
void cWheel::YouveBeenUnlinked()
{
    m_requestedParent = 0;
}

// PC 0x004cca50, PAL 0x00221e40.
cCar *cWheel::GetpCar()
{
    return static_cast<cCar *>(m_objParent);
}

// cWheel::YouveBeenLinked (PC 0x004cca10, PAL 0x00221e00): the link notify keeps the new parent and the
// mount position relative to it.
void cWheel::YouveBeenLinked()
{
    m_requestedParent = m_objParent;
    m_wheelOffset = m_relPos;
}

// cWheel::StoreSpecialContact(cCollisionInfo*) (PC 0x004cca80, PAL 0x00221e90): latch the first contact of
// the frame between the wheel and a static body; ground steeper than 0.25 does not count as a contact.
void cWheel::StoreSpecialContact(cCollisionInfo *info)
{
    if (m_objParent == 0)
        return;
    cAtomPhysics *a = info->bodyA;
    cAtomPhysics *b = info->bodyB;
    if (a->IsMobile(0) && b->IsMobile(0))
        return;
    if (m_lastContactFrame == cAtomPhysics::UniqueFrameID)
        return;
    SetupContactPoints(info);
    m_contactNormal = info->normal;
    m_contactDistance = info->dist;
    if (m_contactNormal.y >= 0.25f)
        m_lastContactFrame = cAtomPhysics::UniqueFrameID;
}

// PC 0x004ccb10, PAL 0x00221f70.
int cWheel::PreparePhysics()
{
    if (m_objParent != m_requestedParent) {
        Vector offset = m_wheelOffset;
        if (m_objParent)
            UnlinkFromParent(1);
        LinkToParent(m_requestedParent, 1);
        m_wheelOffset = offset;
    }

    cCar *car = GetpCar();
    if (!m_objParent)
        return MobilePhysics()->StandardPreparePhysics();

    if (m_lastContactFrame != cAtomPhysics::UniqueFrameID) {
        if (!m_grounded) {
            ++m_contactAge;
            return 0;
        }
        m_grounded = 0;
        m_contactAge = 0;
        if (car)
            car->m_i1b4 &= ~m_i238;
        return 0;
    }

    if (m_grounded) {
        ++m_contactAge;
    } else {
        m_grounded = 1;
        m_contactAge = 0;
        if (car)
            car->m_i1b4 |= m_i238;
    }
    pts[0].CacheWorldRelPos();
    pts[1].CacheWorldRelPos();
    return 0;
}

// PC 0x004ccc40, PAL 0x002220b0.
int cWheel::UpdatePhysics()
{
    if (!m_objParent)
        return MobilePhysics()->StandardUpdatePhysics();

    cCar *car = GetpCar();
    if (car->m_killMotionTime > 0.0f)
        ZeroKineticEnergy();

    if (!(car->m_i1b4 & m_i238)) {
        MoveTheWheel(m_restLength, 0.0f);
        m_contactOwner = 0;
        m_f284 = 0.0f;
        if (car->DetachWheels())
            UnlinkFromParent(0);
        return 1;
    }

    cAtomPhysics *body = m_objParent->m_physics;
    Vector springAxis = m_suspensionAxis;
    springAxis *= *body->GetRotationMat();

    int groundIndex = 0;
    if (pts[0].m_body == body)
        groundIndex = 1;
    m_contactOwner = pts[groundIndex].m_body->m_owner;
    Vector contact;
    pts[groundIndex].GetWorldPos(contact);

    Vector mount = m_wheelOffset;
    mount *= *body->GetRotationMat();
    mount += *body->GetPosition();
    mount -= contact;
    float length = mount.Dot(springAxis);
    if (length > 2.0f * m_restLength)
        length = 2.0f * m_restLength;
    if (length < 0.0f)
        length = 0.0f;

    Vector groundVelocity;
    pts[groundIndex].GetWorldVel(groundVelocity);
    Vector mountVelocity;
    MobilePhysics()->GetOffsetFromParentVelWS(m_wheelOffset, mountVelocity);
    Vector velocity = mountVelocity;
    velocity -= groundVelocity;
    float load = (length - m_restLength) * m_springRate + velocity.Dot(springAxis) * m_springDamping;
    if (load < 0.0f)
        load = 0.0f;
    else if (load > 20000.0f)
        load = 20000.0f;

    Vector normalForce;
    normalForce.SetScaled(springAxis, load);
    if (normalForce.Dot(m_contactNormal) <= 0.0f) {
        normalForce = Vector(0.0f, 0.0f, 0.0f);
        load = 0.0f;
        length = m_restLength;
    }

    float grip = m_tyreGrip;
    Quaternion orientation;
    GetWheelDirection(orientation, 0);
    orientation *= *body->GetQuaternion();
    Matrix rotation;
    rotation = orientation;

    Vector slip;
    GetWorldVelocityDiff(slip);
    slip *= -1.0f;
    Vector tread;
    tread.CrossProduct(m_axleAxis, m_suspensionAxis);
    tread *= rotation;
    m_treadVelocity = tread;
    m_treadVelocity *= m_f260 * m_radius;
    slip += m_treadVelocity;
    slip.AddScaled(-m_contactNormal.Dot(slip), m_contactNormal);
    m_f284 = slip.GetLength();

    Vector friction(0.0f, 0.0f, 0.0f);
    float roadTorque = 0.0f;
    float slipSpeed = slip.GetLength();
    if (slipSpeed > 0.0001f) {
        grip *= load;
        if (slipSpeed < 0.25f) {
            float ratio = slipSpeed / 0.25f;
            grip *= ratio;
        }
        friction.SetScaled(slip, grip / slipSpeed);
        roadTorque = -(friction.Dot(tread) * m_radius);
    }

    Vector lever = pts[1 - groundIndex].m_pos;
    lever.y *= m_forceLeverScale;
    pts[1 - groundIndex].m_pos = lever;
    pts[1 - groundIndex].CacheWorldRelPos();

    int contactAge = m_contactAge;
    if (m_partnerWheel && m_partnerWheel->m_grounded)
        contactAge = (contactAge + m_partnerWheel->m_contactAge) >> 1;
    float frictionScale = (float)contactAge / 10.0f;
    if (frictionScale > 1.0f)
        frictionScale = 1.0f;
    friction *= frictionScale;
    if (m_grounded) {
        m_force = normalForce;
        m_force += friction;
        ApplyForce(0);
    }

    MoveTheWheel(length, roadTorque);
    if (!car)
        return 1;
    if (car->DetachWheels())
        UnlinkFromParent(0);
    return 1;
}

// PC 0x004cd2d0, PAL 0x00222870.
void cWheel::GetWheelDirection(Quaternion &direction, int relative)
{
    float steer = 0.0f;
    cCar *car = GetpCar();
    if (car)
        steer = car->GetSteerAngle(m_steerScale);

    if (relative != 0) {
        if (m_i238 & 0x50)
            steer += PI;
        steer *= 0.5f;
        Vector axis(0.0f, (float)Sin(steer), 0.0f);
        direction = Quaternion(axis, (float)Cos(steer));
        return;
    }

    steer *= 0.5f;
    float s = (float)Sin(steer);
    const Matrix *rotation = car->MobilePhysics()->GetRotationMat();
    Vector axis;
    rotation->GetColumn(1, axis);
    axis *= s;
    direction = Quaternion(axis, (float)Cos(steer));
}

// PC 0x004cd3e0, PAL 0x002229c0. Advance the spring travel, steer, and wheel spin.
static inline float WheelAbs(float value)
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

void cWheel::MoveTheWheel(float length, float roadTorque)
{
    float brake = 0.0f;
    float engine = 0.0f;
    cCar *car = GetpCar();
    if (car)
        brake = car->GetBrakeTorqueMagnitude(m_brakeTorqueScale);
    brake = brake + WheelAbs(m_f260) + 100.0f;
    float speed = m_f260;
    if (speed < 0.0f)
        brake = -brake;

    float frictionTorque = roadTorque - brake;
    if (car)
        engine = -car->GetEngineTorque(m_engineTorqueScale, speed);
    float driven = m_f260 + cMobilePhysics::DeltaTime * m_invWheelInertia * engine;
    m_f260 = driven;
    float spin = driven + cMobilePhysics::DeltaTime * m_invWheelInertia * frictionTorque;
    if (driven >= 0.001f && spin < 0.001f)
        spin = -0.001f;
    if (driven <= -0.001f && spin > -0.001f)
        spin = 0.001f;
    m_f260 = spin;

    m_wheelAngle += spin * cMobilePhysics::DeltaTime;
    if (m_wheelAngle > PI + PI)
        m_wheelAngle -= PI + PI;
    if (m_wheelAngle < 0.0f)
        m_wheelAngle += PI + PI;
    float angle = m_wheelAngle;
    if (m_i238 & 0x50)
        angle = PI + PI - m_wheelAngle;

    m_suspensionLength += (length - m_suspensionLength) * 0.125f;
    float displacement = -(m_suspensionLength - m_radius);
    Vector offset = m_suspensionAxis;
    offset *= displacement;
    offset += m_wheelOffset;
    m_relPos = offset;

    angle *= 0.5f;
    Quaternion roll(Vector((float)Sin(angle), 0.0f, 0.0f), (float)Cos(angle));
    Quaternion direction;
    GetWheelDirection(direction, 1);
    direction *= roll;
    m_relQuat = direction;
}


// cWheel::InitialiseObject()  (OG 0x004cc940, 0xcc; PS2 InitialiseObject__6cWheelFv 0x221d70, vtable slot 4) --
// run the cGeneralMobile base init, set the wheel's category bits (+0x08), clear the per-frame contact/force
// state, seed the ground-distance sentinels (+0x268/+0x26c/+0x270 = -100223.0) and copy +0x228 -> +0x264.
void cWheel::InitialiseObject()
{
    cGeneralMobile::InitialiseObject();
    m_State.SetFlags13_20(1);
    m_contactNormal = Vector(0.0f, 0.0f, 0.0f);
    m_lastContactFrame = 0;
    m_contactDistance = 0.0f;
    m_wheelAngle = 0.0f;
    m_f260 = 0.0f;
    m_contactOwner = 0;
    m_requestedParent = 0;
    m_partnerWheel = 0;
    m_contactAge = 0;
    m_grounded = 0;
    m_f284 = 0.0f;
    m_suspensionLength = m_restLength;
    m_wheelOffset = Vector(-99999.0f, -99999.0f, -99999.0f);
}

// cRegisterWheel::MakeGameObj(int, void*)  (OG 0x004cd750, 0x25 bytes) — allocate a cWheel (0x294 = its
// GetObjectSize) and construct from init data; null on alloc fail. Correlated to PS2 by unique size 0x294.
void *cRegisterWheel::MakeGameObj(int /*version*/, void *initData)
{
    return new cWheel(*(sInitWheel *)initData);
}

// cWheel::cWheel(sInitWheel&)  (OG 0x004cc820, 0x107; PS2 0x00221bb0) -- byte-matched 2026-12-15. Build both
// bases (cGeneralMobileFadable as eObjType 9, then cPassiveForceObject at +0x18c) and copy the wheel's
// tuning out of the descriptor; the two suspension rates are stored negated.
// Not declared inline: cRegisterWheel::MakeGameObj above calls this ctor
// through placement new (/O2 in VC6 means /Ob1: only inline functions are expanded).
cWheel::cWheel(sInitWheel &init)
    : cGeneralMobileFadable(9, &init), m_steerScale(init.steerScale),
      m_brakeTorqueScale(init.brakeTorqueScale), m_engineTorqueScale(init.engineTorqueScale),
      m_suspensionAxis(init.suspensionAxis), m_axleAxis(init.axleAxis), m_radius(init.radius),
      m_springRate(-init.springRate), m_springDamping(-init.springDamping), m_restLength(init.restLength),
      m_tyreGrip(init.tyreGrip), m_invWheelInertia(init.invWheelInertia),
      m_forceLeverScale(init.forceLeverScale), m_i238(init.i238)
{
}

// cRegisterWheel::cRegisterWheel()  (OG 0x004cd730, 0x1a bytes; `ret` at 0x004cd749, then SIX `90` before
// cRegisterWheel::MakeGameObj at 0x004cd750 -- the +0x20 spacing, CONFIRMED FROM THE BYTES.)
// ORACLE: LR2.MAP 1697 places gRegisterWheel in `Wheel.cpp`, this TU; the .bss line at 23701 gives the
// object 0x1c bytes, exactly sizeof(cClassRegistration).
//
// The nineteenth instance of the 0x1a registration idiom and the TENTH in the absolute-addressing encoding:
// `b9 <imm32>` receiver (5B) + `c7 05 <abs32> <imm32>` store (10B). 5+5+5+10+1 == 0x1a.
// The call displacement is BACKWARD here (0x004cd73f - 0x1053f == 0x004bd200); direction carries no meaning.
//
// The pushed literal is at 0x0054aa98 and READS "cWheel".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// **THE MATCH CANNOT CONFIRM WHICH FUNCTION THIS IS EITHER.** Four of the five instructions are masked
// relocs, so every registration initialiser in the image byte-matches every other one (measured 37m).
// Identity here rests on FACTORY-0x20, the oracle TU, the decoded operands, and the COFF symbol +
// relocation tables -- NOT on the score.
//
// The runtime object address 0x0067b690 is taken from `mov ecx,<imm32>`, not from the .bss line. The stored
// vtable 0x005368bc is the REGISTRY's own; no cWheel vtable is involved and NO SLOTS WERE READ.
//
// Corroboration independent of the codegen: MakeGameObj at +0x20 opens `push 0x294` (imm32 form), the
// cWheel object size this file's byte-matched factory and cWheel::GetObjectSize both record.

inline cRegisterWheel::cRegisterWheel()
    : cClassRegistration("cWheel")
{
}

cRegisterWheel gRegisterWheel;    // 0x0067b690
cClassRegistration *pRegisterWheel = &gRegisterWheel;   // 0x0054aa94

// cWheel::PreventCollisionImpulse(cCollisionInfo*)  (OG 0x004cca60, 0x16 bytes)
//
// The cLegoWheel twin (0x0044c040) plus one guard: only stamp the contact record when the wheel has a
// parent object. RESOLVED 30.11.2026 (U-1): the retail `[ecx-0x18]` is `this` = the +0x58 subobject of a
// slot-13 override, so the guard reads primary +0x40 = cObject::m_objParent.
//
// The `jz` SKIPS the store (it jumps when the guard word is zero), so the store is the fall-through.
int cWheel::PreventCollisionImpulse(cCollisionInfo *info)
{
    if (m_objParent)
        info->flags = 32;
    return 0;
}

// cWheel::ZeroKineticEnergy()  (OG 0x004cd6a0, 0x7f bytes; PS2 ZeroKineticEnergy__6cWheelFv 0x00222a90)
//
// Override of cMobilePhysics slot 19 (secondary-only virtual), so `this` is the +0x58 subobject: same
// shape as cCar::ZeroKineticEnergy 0x004c80d0 and the base 0x0042f240, with the trailing store to m_f260
// (+0x260, emitted [ecx+0x208]). BYTE-IDENTICAL since 30.11.2026 -- the former "96.8% scheduling floor"
// came from compiling it as a non-virtual primary-`this` member, not from the source shape.
void cWheel::ZeroKineticEnergy()
{
    Vector z(0.0f, 0.0f, 0.0f);
    m_angVel      = z;   // [ecx+0xcc] -- `this` is the +0x58 subobject (slot-19 override)
    m_vel         = z;   // [ecx+0xc0]
    m_angMomentum = z;   // [ecx+0xb4]
    m_linMomentum = z;   // [ecx+0xa8]
    m_f260 = 0.0f;       // [ecx+0x208] = +0x260
}
