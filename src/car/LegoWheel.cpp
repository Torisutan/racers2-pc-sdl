#include "FloatBits.h"
#include "LegoTerrain.h"
#include "PortableMaths.h"
// Lego Wheel.cpp - cLegoWheel. PS2 twin Lego Wheel.cpp / cLegoWheel. Backend base.

#include "LegoWheel.h"
#include "Wheel.h"   // base cWheel::InitialiseObject (0x004cc940)
#include "Car.h"
#include <math.h>
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "MobilePhysics.h"
#include "Random.h"


static inline float LegoWheelAbs(float value)
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

// PC 0x0044c750, PAL 0x00354400. LEGO wheels take motor torque only with a live contact.
void cLegoWheel::MoveTheWheel(float length, float roadTorque)
{
    float brake = 0.0f;
    float engine = 0.0f;
    cCar *car = GetpCar();
    if (car)
        brake = car->GetBrakeTorqueMagnitude(m_brakeTorqueScale);
    brake = brake + LegoWheelAbs(m_f260) + 100.0f;
    float speed = m_f260;
    if (speed < 0.0f)
        brake = -brake;

    float frictionTorque = roadTorque - brake;
    if (car)
        engine = -car->GetEngineTorque(m_engineTorqueScale, speed);
    if (m_grounded == 1)
        m_f260 = m_f260 + cMobilePhysics::DeltaTime * m_invWheelInertia * engine;
    float spin = m_f260 + cMobilePhysics::DeltaTime * m_invWheelInertia * frictionTorque;
    if (m_f260 >= 0.001f) {
        if (spin < 0.001f)
            spin = -0.001f;
    } else if (m_f260 <= -0.001f && spin > -0.001f) {
        spin = 0.001f;
    }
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

// cLegoWheel::InitialiseObject()  (OG 0x0044bdc0, 0x14 bytes; PS2 0x00353420) — run the base cWheel init,
// then zero the wheel's own field @+0x2ac. Body-confirmed vs PS2 0x353420. Found via tools/worklist.py.
void cLegoWheel::InitialiseObject()
{
    cWheel::InitialiseObject();
    m_i2ac = 0;
}

// cLegoWheel::cLegoWheel(sInitWheel&)  (OG 0x0044b2f0, ret 4) -- base-construct the cWheel subobject
// (call 0x004cc820), seed the cLegoTyreMarks member with four float params, clear +0x2ac; MSVC installs the
// three vtables (primary 0x00531a88 @+0, secondary 0x00531a38 @+0x58, cPassiveForceObject 0x00531a34 @+0x18c).
// Defining it here is also what emits cLegoWheel's vtable and its `@88@`/`@396@` thunks.
cLegoWheel::cLegoWheel(sInitWheel &init)
    : cWheel(init), m_i2ac(0), m_tyreMarks(0.3f, 0.8f, 8.0f, 15.0f)
{
}

// ~cLegoWheel() is a header inline (LegoWheel.h; LR2.MAP __dt__10cLegoWheelFv is multidef): its ??_G
// 0x0044b360 inlines it with the inline base dtors.

// t1298 DEPARTURE NOTE [renamed-from]: cObjectControl::cObjectControl(...) (0x00404150) USED TO BE
// DEFINED HERE and now lives in src/brick/LegoBrickUtils.cpp. It never belonged to this TU: the
// body sits 0x47200 (~291KB) from every other row of this file, and the MARKER WALL places it --
// bracketed by cLegoBrickUtils::CreateALegoBrick (0x00403fd0) and DestroyALegoBrick (0x004042a0),
// both (func,global) and both attesting LegoBrick Utils.cpp, inside the wall opened by the 2*PI
// marker at 0x00403fc0. Its own `found in Object Control.cpp` is a (func,multidef) COMDAT
// attestation, which says where the LINKER put one copy, NOT whose .obj the wall is.
// This note is a HISTORICAL reference, not a claim on that address.


#include "GroundTraces.h"   // port
#include "Splashes.h"
#include "Skidmark.h"   // cEffectSkidmarks::StartSkidmark / AddSkidmark
#include "Overlay.h"    // cBGRA { unsigned char b, g, r, a }
#include "Maths.h"      // Vector
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "EffectsManager.h"   // cEffectsManager::skidmarks (+0x6c) / iceCracks (+0x74)
#include "LegoCar.h"
#include "LegoRacer.h"
#include "FlameTrail.h"
#include "RenderObject.h"
#include "CollisionSystem.h"

// PC 0x0044bf50, PAL 0x003535f0. A wheel accepts one suitable static contact per physics frame.
void cLegoWheel::StoreSpecialContact(cCollisionInfo *info)
{
    cAtomPhysics *other = info->bodyB;
    cLegoCar *car = static_cast<cLegoCar *>(m_objParent);
    if ((!info->bodyA->IsMobile(1) || !other->IsMobile(1)) && m_lastContactFrame != cAtomPhysics::UniqueFrameID) {
        SetupContactPoints(info);
        if (m_i2ac == 0) {
            if (info->normal.y < 0.25f)
                return;
        } else {
            Vector up = car->racer->m_magnaTrack.m_up;
            if (up.Dot(info->normal) < 0.7f)
                return;
        }
        m_contactNormal = info->normal;
        m_contactDistance = info->dist;
        m_lastContactFrame = cAtomPhysics::UniqueFrameID;
    }
}

// PC 0x0044c050, PAL 0x00353740. Keep the two contact offsets in world space for this step.
int cLegoWheel::PreparePhysics()
{
    cLegoCar *car = static_cast<cLegoCar *>(m_objParent);
    if (m_lastContactFrame != cAtomPhysics::UniqueFrameID) {
        if (m_grounded == 0) {
            ++m_contactAge;
            return 0;
        }
        m_grounded = 0;
        m_contactAge = 0;
        car->m_i1b4 &= ~m_i238;
        return 0;
    }

    if (m_grounded != 0) {
        ++m_contactAge;
    } else {
        m_grounded = 1;
        m_contactAge = 0;
        car->m_i1b4 |= m_i238;
    }
    pts[0].CacheWorldRelPos();
    pts[1].CacheWorldRelPos();
    return 0;
}

// PC 0x0044b3d0, PAL 0x003528f0. Resolve the suspension load and tyre slip at the wheel's contact.
// OPEN: two pairs of factors in the cross product are swapped (0x0044b981, 0x0044b9ab), all else is equal. The order hangs on the
// number of compiler temporaries modulo 4 (why_c2.py --keys); no spelling tried so far adds the missing one.
int cLegoWheel::UpdatePhysics()
{
    cLegoCar *car = static_cast<cLegoCar *>(m_objParent);
    cLegoRacer *racer = car->racer;
    sPhysicalSurfaceProps *surface = &racer->m_surfaceFX;
    if (car->m_killMotionTime > 0.0f)
        ZeroKineticEnergy();
    if (m_i2ac > 0)
        --m_i2ac;

    {                                           // port: for splashes, only looked at
        cMobilePhysics *const whole = (cMobilePhysics *)m_objParent->m_physics;
        Vector place = m_relPos;
        place *= *whole->GetRotationMat();
        place += *car->MobilePhysics()->GetPosition();
        gSplashes.Move(this, place, whole->GetVel(), m_radius);
    }
    if ((car->m_i1b4 & m_i238) == 0) {
        MoveTheWheel(m_restLength, 0.0f);
        m_contactOwner = 0;
        m_f284 = 0.0f;
        m_tyreMarks.StopSkidding();
        gGroundTraces.Lift(this);               // port
        return 1;
    }

    Vector normalForce(0.0f, 0.0f, 0.0f);
    cMobilePhysics *body = (cMobilePhysics *)m_objParent->m_physics;
    const Matrix *rotation = body->GetRotationMat();
    Vector springAxis = m_suspensionAxis;
    springAxis *= *rotation;
    Vector carPosition = *car->MobilePhysics()->GetPosition();

    int groundIndex = 0;
    if (pts[0].m_body == body)
        groundIndex = 1;
    cMaterialPoint &ground = pts[groundIndex];
    cMaterialPoint &wheel = pts[1 - groundIndex];
    m_contactOwner = ground.m_body->m_owner;

    if (surface) {
        cLegoTerrain *terrain = (cLegoTerrain *)gpRaceData->m_terrain;
        sPhysicalSurfaceProps props;
        if (terrain && m_contactOwner == terrain && (car->flags_214 & 1) == 0) {
            car->flags_214 |= 1;
            terrain->GetSurfacePropsAtPos(props, carPosition, 1.0f);
            if (props.m_surfaceId >= surface->m_surfaceId)
                *surface = props;
        }
        if ((car->flags_214 & 1) == 0) {
            sPhysicalSurfaceProps *contactSurface = m_contactOwner->m_physics->GetSurfaceProps();
            if (contactSurface) {
                if (contactSurface->m_surfaceId == 100)
                    m_i2ac = 5;
                car->flags_214 |= 2;
                if (contactSurface->m_surfaceId >= surface->m_surfaceId)
                    *surface = *contactSurface;
            }
        }
    }

    Vector contact;
    ground.GetWorldPos(contact);
    Vector mount = m_wheelOffset;
    mount *= *rotation;
    Vector offset = mount;
    offset += carPosition;
    offset -= contact;
    float length = offset.x * springAxis.x + offset.z * springAxis.z + offset.y * springAxis.y;
    if (length < 0.0f)
        length = 0.0f;
    else if (length > 2.0f * m_restLength)
        length = 2.0f * m_restLength;

    Vector velocity;
    velocity.CrossProduct(body->GetAngVel(), mount);
    {
        Vector bodyVelocity = body->GetVel();
        velocity += bodyVelocity;
    }
    Vector groundVelocity;
    ground.GetWorldVel(groundVelocity);
    velocity -= groundVelocity;
    float load = (length - m_restLength) * m_springRate + (velocity.x * springAxis.x + velocity.z * springAxis.z + velocity.y * springAxis.y) * m_springDamping;
    if (load > 0.0f) {
        if (load > 25000.0f)
            load = 25000.0f;
        normalForce.SetScaled(springAxis, load);
    }
    if (normalForce.Dot(m_contactNormal) <= 0.0f) {
        normalForce = Vector(0.0f, 0.0f, 0.0f);
        load = 0.0f;
        length = m_restLength;
    }

    float grip = m_tyreGrip;
    Quaternion wheelDirection;
    GetWheelDirection(wheelDirection, 0);
    {
        Quaternion bodyDirection;
        bodyDirection = *rotation;
        wheelDirection *= bodyDirection;
    }
    Matrix wheelRotation;
    wheelRotation = wheelDirection;

    Vector slip;
    GetWorldVelocityDiff(slip);
    slip *= -1.0f;
    Vector tread;
    tread.CrossProduct(m_axleAxis, m_suspensionAxis);
    tread *= wheelRotation;
    m_treadVelocity = tread;
    m_treadVelocity *= m_f260 * m_radius;
    slip += m_treadVelocity;
    float normalSpeed = -slip.Dot(m_contactNormal);
    slip.AddScaled(normalSpeed, m_contactNormal);
    m_f284 = slip.GetLength();

    Vector friction(0.0f, 0.0f, 0.0f);
    float roadTorque = 0.0f;
    float slipSpeed = slip.GetLength();
    if (slipSpeed > 0.0001f) {
        float driveScale = car->racer->GetDriveAndBrakeScale();
        float surfaceGrip = car->GetSurfaceGrip();
        grip *= load;
        grip *= driveScale;
        grip *= surfaceGrip;
        if (slipSpeed < 2.0f)
            grip = grip * (slipSpeed / 2.0f);
        friction.SetScaled(slip, grip / slipSpeed);
        roadTorque = -((friction.x * tread.x + friction.z * tread.z + friction.y * tread.y) * m_radius);
    }

    Vector lever = wheel.GetPos();
    lever.y *= m_forceLeverScale;
    wheel.SetPos(lever);
    wheel.CacheWorldRelPos();

    int rear = m_i238 == 0x40 || m_i238 == 0x80;
    m_force = normalForce;
    if ((car->m_motionLock & 8) != 8)
        m_force += friction;
    ApplyForce(0);

    if (gpRaceData->m_terrain && m_contactOwner == (cObject *)gpRaceData->m_terrain)           // port: for ruts, only looked at
        gGroundTraces.Roll(this, contact, m_tyreMarks.width * 1.6f, m_f284);      // wider than the tyre: soft ground gives way
    else
        gGroundTraces.Lift(this);
    const sPhysicalSurfaceProps &dusty = *car->m_surfaceProps;
    gSplashes.Dust(this, contact, m_contactNormal, car->MobilePhysics()->GetVel(), m_radius, m_f284, dusty.m_magnitude,
                   (unsigned)(dusty.m_colour.r << 16 | dusty.m_colour.g << 8 | dusty.m_colour.b), dusty.m_bit1 != 0);
    if (car->m_surfaceProps->m_bit1)
        m_tyreMarks.AddSkidding(contact, m_contactNormal, cBGRA(200, 200, 200, 32), m_f284);
    else
        m_tyreMarks.StopSkidding();
    if (car->m_surfaceProps->m_bit0 && rear)
        m_tyreMarks.AddIceCracks(contact, m_contactNormal);
    else
        m_tyreMarks.StopIceCracks();

    if (rear && racer) {
        int leaveTrail = 0;
        int fast = 0;
        if (racer->m_rageStrength != 0.0f)
            leaveTrail = 1;
        if (car->f_218 != 0.0f && SquareRoot(racer->GetMobile()->GetVel().GetLengthSquared()) * 2.2374146f > 50.0f) {
            leaveTrail = 1;
            fast = 1;
        }
        if (leaveTrail) {
            Matrix renderRotation;
            renderRotation = racer->GetMobile()->m_renderObject->m_orientation;
            Vector up;
            renderRotation.GetColumn(1, up);
            if (up.y > 0.25f)
                gTheGameManager.GetEffectsManager()->flameTrails
                    ->DropTrail(contact, up, this, fast);
        }
    }
    MoveTheWheel(length, roadTorque);
    return 1;
}


// g_skidOwner55449c: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cLegoTyreMarks::cLegoTyreMarks(float,float,float,float)  (OG 0x0044c2d0, 0x2e, ret 0x10;
// PS2 __ct__14cLegoTyreMarksFffff 0x00353ba0) -- both trail handles start closed (-1); arg1 -> +0x0c,
// arg2 -> +0x08, arg3/arg4 -> the ratio bounds. Store order transcribed from the PS2 twin.
cLegoTyreMarks::cLegoTyreMarks(float w, float b, float lo, float hi)
{
    handle = -1;
    iceHandle = -1;
    width = w;
    f8 = b;
    loBound = lo;
    hiBound = hi;
}

// cLegoTyreMarks::CalculateIntensity(float)  (OG 0x0044c300, 0x36; expanded in place on PS2, name from LR2.MAP) --
// how far `t` lies between the two bounds: just below zero when under the lower one, never over the upper one.
float cLegoTyreMarks::CalculateIntensity(float t)
{
    float ratio = (t - loBound) / (hiBound - loBound);
    if (ratio < 0.0f)
        ratio = -0.0001f;
    if (ratio > hiBound)
        ratio = hiBound;
    return ratio;
}

// cLegoTyreMarks::StopSkidding()  (OG 0x0044c4b0, 0x14; PS2 0x00353e00) -- close the skid trail on the
// effects manager's skidmark effect (+0x6c). CloseSkidmark resets the handle through the reference.
void cLegoTyreMarks::StopSkidding()
{
    if (handle != -1)
        gTheGameManager.m_effectsMgr->skidmarks->CloseSkidmark(handle);
}

// cLegoTyreMarks::StopIceCracks()  (OG 0x0044c4d0, 0x1a; PS2 0x00353e40) -- same, for the ice-crack
// trail on the effects manager's +0x74 effect (a cEffectIceCracks, i.e. a cEffectSkidmarks).
void cLegoTyreMarks::StopIceCracks()
{
    if (iceHandle != -1)
        gTheGameManager.m_effectsMgr->iceCracks->CloseSkidmark(iceHandle);
}

// 0x0055449c -- the object whose +0x6c holds the cEffectSkidmarks the trail is appended to.
// [ADDRESS-NAMED: no row and no oracle line for the global itself.]
// g_skidOwner55449c: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cLegoTyreMarks::AddSkidding(const Vector&, const Vector&, const cBGRA&, float)  (OG 0x0044c340, 0x16c)
// Extend this wheel's skid trail. The fade ratio comes from the OUTLINED helper at 0x0044c300 (the PS2
// twin inlines the divide-and-clamp); at or below zero the trail is ended. Otherwise the ratio is scaled
// to 0..255 and clamped at both ends, every colour channel is multiplied by it and shifted down 8, the
// emit position is offset by vel * 0.1, and the quad is either STARTED (handle == -1, keeping the
// returned handle) or APPENDED.
//
// The OG uses a real EBP frame and REUSES THE INCOMING ARG SLOTS as scratch -- the clamped ratio and then
// the output cBGRA both live in arg4's slot at [ebp+20]. That is a frame-pointer codegen artifact, not a
// source shape; it is why there are two cBGRA locals here rather than one.
void cLegoTyreMarks::AddSkidding(const Vector &pos, const Vector &vel, const cBGRA &colour, float t)
{
    float ratio = CalculateIntensity(t);
    if (ratio <= 0.0f) {
        StopSkidding();
        return;
    }

    Vector p = pos;
    cRGBA faded(colour);
    faded *= ratio;
    p.AddScaled(0.1f, vel);
    cEffectSkidmarks *fx = gTheGameManager.m_effectsMgr->skidmarks;
    if (handle == -1)
        handle = fx->StartSkidmark(width, p, vel, cBGRA(faded));
    else
        fx->AddSkidmark(handle, p, vel, cBGRA(faded));
}

// cLegoTyreMarks::AddIceCracks(const Vector&, const Vector&)  (OG 0x0044c4f0, 0x13f; PS2 0x00353e80) -- lay a piece of the
// crack trail in a random shade of light blue; a new trail also gets a width up to a fifth off f8 either way.
void cLegoTyreMarks::AddIceCracks(const Vector &pos, const Vector &normal)
{
    cBGRA colour(20, 20, 50, 255);
    cBGRA extra(100, 100, 150, 255);
    float draw = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
    extra *= draw;
    colour.r += extra.r;
    colour.g += extra.g;
    colour.b += extra.b;
    colour.a += extra.a;
    float change = f8 * (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() - 0.5f);
    float size = f8 - change * 0.4f;
    cEffectSkidmarks *fx = gTheGameManager.m_effectsMgr->iceCracks;
    if (iceHandle == -1)
        iceHandle = fx->StartSkidmark(size, pos, normal, colour);
    else
        fx->AddSkidmark(iceHandle, pos, normal, colour);
}

#include "CollisionSystem.h"   // cCollisionInfo (spine): +0xc contact vector, +0x24 dist, +0x28/+0x2c parties

#include "LegoCar.h"     // cLegoCar::racer -- the wheel's parent car
#include "LegoRacer.h"   // cLegoRacer::m_surfaceFX

#include "LegoCollisionEffects.h"

// cLegoWheel::CollisionEffectCallBack(cCollisionInfo *)  (OG 0x0044c630, 0x11f, `ret 4`;
// PS2 CollisionEffectCallBack__10cLegoWheelFP14cCollisionInfo, 764 bytes)
//
// Spawn the wheel's collision effect at the contact point. The contact position is the record's leading
// Vector, biased by the position of the FIRST party and -- only when THIS object is the SECOND party --
// by the contact vector scaled by the hit distance. The effect is skipped entirely unless the wheel's
// state word is 0x40 or 0x80, and again unless the surface record's magnitude reaches 0.1f.
//
// Override of cMobilePhysics slot 4 (secondary vtable 0x00531a38 +0x10 = 0x0044c630), so `this` is the
// +0x58 subobject: `[esi+0x1e0]` is m_i238, `[esi-4]` m_physics, `[esi-0x18]` m_objParent (the car),
// `[esi+0xc0]` this wheel's m_vel, and the parent's `+0x118` is the car's m_vel.
//
// The 0x18 frame is EXACTLY two Vectors and nothing else, which is what fixes the two locals below.
void cLegoWheel::CollisionEffectCallBack(cCollisionInfo *info)
{
    int state = m_i238;
    if (state != 0x40 && state != 0x80)
        return;

    Vector a;
    Vector b;

    // The body pointer is read BEFORE the Vector copy on purpose: the OG loads it into ecx first, which
    // is what pushes the copy's scratch register to edx. Reading it after leaves ecx free and VC6 takes it.
    cAtomPhysics *party = info->bodyA;
    a = info->hitPoint;

    const Vector *partyPos = party->GetPosition();
    a.x = a.x + partyPos->x;
    a.y = a.y + partyPos->y;
    a.z = a.z + partyPos->z;

    if (info->bodyB == m_physics) {
        // Named local ON PURPOSE: the OG loads the distance ONCE and duplicates it on the x87 stack.
        float d = info->dist;
        a.x = d * info->normal.x + a.x;
        a.y = d * info->normal.y + a.y;
        a.z = d * info->normal.z + a.z;
    }

    cLegoCar *car = (cLegoCar *)m_objParent;
    sPhysicalSurfaceProps *surf = &((cLegoRacer *)car->racer)->m_surfaceFX;
    if (surf->m_magnitude < 0.1f)
        return;

    // The null test really does come AFTER the dereference above; that is the OG's order, not a slip.
    if (car)
        b = car->m_vel;
    else
        b = m_vel;

    // ONE expression on purpose: the by-value colour is what makes VC6 reserve four bytes and construct
    // the argument in place.
    gpLegoCollisionEffects->MakeCollisionDust(a, b.GetLength(), surf->m_colour, surf->m_magnitude);
}

#include "String24.h"   // String24 + its INLINED operator== -- the whole of ProcessMessage below
#include "LegoCar.h"    // cLegoCar::racer @+0x1bc -- the wheel's parent (m_objParent) is its car


#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

// cLegoWheel::ProcessMessage(String24&, void*)  (OG 0x0044c100, 0x1c4, ends `c2 08 00` at 0x0044c2c1;
// PS2 ProcessMessage__10cLegoWheelFR8String24Pv, 928 bytes)
//
// An eight-way message forwarder. The wheel bails immediately if its owner pointer at +0x40 is null, and
// otherwise re-fetches `*(owner + 0x1bc)` in EVERY arm and calls slot 15 (+0x3c) on it with the message
// global and the caller's param.
//
// **THE ARMS SPLIT INTO TWO GROUPS AND THAT SPLIT IS THE SOURCE SHAPE.** The first four each end in their
// own `ret 8`, so they are an if / else-if chain that returns. The last four DO NOT return -- each falls
// through into the next compare -- so they are four independent `if` statements. Written as one chain the
// body would emit a `ret` per arm and could not match.
//
// From the fifth arm on the OG hoists `param` once into ebx (`mov ebx,[esp+0x18]` at 0x0044c211, folded
// into the middle of that arm's compare) and pushes ebx thereafter. That is register scheduling, not a
// source difference; the later arms are written exactly like the earlier ones.
//
// All eight names are READ FROM THE IMAGE (tick 41u bound every message-name String24 global in one
// sweep). LRMSG_HitRacer keeps the spelling include/WeaponStealth.h already gave 0x00577030 even though
// the string is "HIT A RACER" -- renaming someone else's invented identifier is not this tick's business.
void cLegoWheel::ProcessMessage(String24 &msg, void *param)
{
    cLegoCar *owner = (cLegoCar *)m_objParent;   // a wheel's parent is its car
    if (owner == 0)
        return;

    if (msg == LRMSG_HitPickup) {
        owner->racer->ProcessMessage(LRMSG_HitPickup, param);
        return;
    } else if (msg == LRMSG_HitRacer) {
        owner->racer->ProcessMessage(LRMSG_HitRacer, param);
        return;
    } else if (msg == LRMSG_HitGoldenBrick) {
        owner->racer->ProcessMessage(LRMSG_HitGoldenBrick, param);
        return;
    } else if (msg == LRMSG_HitBonusVortex) {
        owner->racer->ProcessMessage(LRMSG_HitBonusVortex, param);
        return;
    }

    if (msg == LRMSG_HitBonusPickup)
        owner->racer->ProcessMessage(LRMSG_HitBonusPickup, param);
    if (msg == LRMSG_HitBySlizer)
        owner->racer->ProcessMessage(LRMSG_HitBySlizer, param);
    if (msg == LRMSG_HitByBloodhound)
        owner->racer->ProcessMessage(LRMSG_HitByBloodhound, param);
    if (msg == LRMSG_HitIceSpike)
        owner->racer->ProcessMessage(LRMSG_HitIceSpike, param);
}

// cLegoWheel::PreventCollisionImpulse(cCollisionInfo*)  (OG 0x0044c040, 0xf bytes)
//
// Slot 13 of the SECONDARY (cMobilePhysics) vtable -- the slot cLegoCar 0x00444d30 and cWeaponIcespikes
// 0x00486a20 both occupy under this name, which is what names it here.
//
// Stamp the contact record's 16-BIT field @+0x48 with 32 and always let the impulse through. The store
// is `mov word ptr [eax+48h],20h` -- a WORD, not a dword -- so the field is spelled `short`.
// `this` IS NEVER READ: the whole body works off the argument (cCollisionInfo::flags, a WORD).
int cLegoWheel::PreventCollisionImpulse(cCollisionInfo *info)
{
    info->flags = 32;
    return 0;
}

// cLegoWheel::StoreSubFrameState(const Vector&,const Quaternion&)  (OG 0x0044bde0, 0x16d; PS2 0x00353450) -- a wheel
// on a car follows the car's render object and leans with it.
void cLegoWheel::StoreSubFrameState(const Vector &position, const Quaternion &rot)
{
    if (m_objParent == 0) {
        cObject::StoreSubFrameState(position, rot);
        return;
    }

    Vector p = position;
    Quaternion q = rot;
    cRenderObject *carRender = m_objParent->m_renderObject;
    GetpCar();   // retail calls it twice and drops the first result
    const cLegoCar *car = (cLegoCar *)GetpCar();
    Vector seat;
    Quaternion lean;
    car->GetSubFrameSeat(seat, lean);        // port: retail takes this and m_relPos from the last step
    q *= lean;

    p = car->GetSubFrameWheelPos(*this);
    p.x += m_modelOffset.x;
    p.y += m_modelOffset.y;
    p.z += m_modelOffset.z;
    p -= m_dir2a0;
    Matrix m;
    m = carRender->m_orientation;
    p *= m;
    p += carRender->m_position;
    cObject::StoreSubFrameState(p, q);
}
