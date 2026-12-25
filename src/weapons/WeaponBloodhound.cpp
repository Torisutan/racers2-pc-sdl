// Weapon Bloodhound.cpp — cWeaponBloodhound. PS2 twin Weapon Bloodhound.cpp / cWeaponBloodhound. Backend base.

#include <math.h>
#include "PortableMaths.h"
#include "WeaponBloodhound.h"
#include "LegoRacer.h"   // cLegoRacer::GetEdgeControlData (0x44a520) + IsStealthy (0x44b0a0)
#include "CheckPoint.h"   // cCheckPointObjectInfo::m_i3c (race position)
#include "GameData.h"    // gpRaceData @0x0053e3c0 (player list: count @+0x18, racer* array @+0x28, stride 4)

#include "EffectsManager.h"   // g_effectsManager @0x0055449c (cEffectsManager*)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "AISystem.h"
#include "RaceControl.h"
#include "Explosion.h"
#include "Random.h"

// Launch: the hound rises at m_LaunchStartVel and slows to a stop over m_LaunchTime.
const float cWeaponBloodhound::m_LaunchTime = 1.2f;                                // 0x0053356c
const float cWeaponBloodhound::m_LaunchStartVel = 4.5f;                            // 0x00533570
const float cWeaponBloodhound::m_LaunchVelStep = -(m_LaunchStartVel / m_LaunchTime);   // 0x00573228
const float cWeaponBloodhound::m_MaxEngineFlare = 1.0f;                            // 0x00533574
const float cWeaponBloodhound::m_FlareStartTime = m_LaunchTime - 1.0f;             // 0x00573790
const float cWeaponBloodhound::m_MaxFlyTime = 45.0f;                               // 0x00533578
const float cWeaponBloodhound::m_MaxSpeed = 90.0f;                                 // 0x0053357c
const float cWeaponBloodhound::m_MinSpeed = 10.0f;                                 // 0x00533580
const float cWeaponBloodhound::m_AccelVal = 15.0f;                                 // 0x00533584
const float cWeaponBloodhound::m_StrikeRangeSQ = 2500.0f;                          // 0x00533588
const float cWeaponBloodhound::m_MinFlyTime = 2.0f;                                // 0x0053358c
// cWeaponBloodhound::m_FlareOffset in LR2.MAP.
const Vector cWeaponBloodhound::m_FlareOffset(0.0f, 0.3f, -2.2f);                  // 0x005736f8
const cBGRA cWeaponBloodhound::m_EngineColour = 0xfff88328;            // 0x005737b4  orange

// The hound's spawn descriptor (LR2.MAP).
sInitLegoWeapon DefaultLWBloodhoundInit = sInitGeneralMobile(   // 0x00573580
    sInitCObject(10),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    sFileName("game data\\common\\weapons\\bloodhound\\models\\bloodhound_weapon.md2"));

// cWeaponBloodhound::CheckForTargettingChange(int)  (OG 0x004827c0, 295B; PS2 0x003235b0) -- retarget the
// bloodhound at the racer in the next occupied lane. Determine a scan direction (`a`): forced to -1 when there
// is no current target or the caller passed non-zero or the launcher's edge-control has the reverse bit (0x80);
// forced to +1 only when the forward bit (0x100) is set; else (control neutral) abort. Then, starting from the
// current lane (target's, or the launcher's, +0x120->+0x3c), step lane by `a` (wrapping 1..playerCount) and, for
// each stepped-to lane, scan the race's racer array (@gpRaceData+0x28, count @+0x18) for the racer in that lane;
// the first one that is not the launcher, is targettable (+0xdc==1) and is not stealthy becomes the new target
// (+0x4cc). Bounded by two counters so it never loops past the racer count.
//
// The lane scan is the PS2 for loop. The whole-exe sweep is misaligned here (switch table at 0x004827a8); the
// matcher decodes the retail bytes again from the entry address.
void cWeaponBloodhound::CheckForTargettingChange(int a)
{
    int dir;
    if (m_huntTarget == 0) {
        dir = 1;
    } else {
        dir = a;
        if (a == 0 && gpRaceData->m_numRacers <= 2)
            return;
    }
    unsigned int flags = m_target->GetEdgeControlData(0)->buttonEdge;
    if (dir != 0 || (flags & 0x80))
        a = -1;
    else if ((flags & 0x100) == 0)
        return;
    else
        a = 1;

    int lane;
    if (m_huntTarget != 0)
        lane = m_huntTarget->m_checkPointInfo->m_i3c;
    else
        lane = m_target->m_checkPointInfo->m_i3c;

    int left = gpRaceData->m_numRacers;
    int cnt = gpRaceData->m_numRacers;
    do {
        lane += a;
        if (lane < 1)
            lane = gpRaceData->m_numRacers;
        else if (lane > gpRaceData->m_numRacers)
            lane = 1;
        cnt--;
        for (int i = 0; i < gpRaceData->m_numRacers; i++) {
            cLegoRacer *racer = gpRaceData->m_racers[i];
            if (racer->m_checkPointInfo->m_i3c == lane) {
                if (racer != m_target && racer->m_cameraMode == 1 && !racer->IsStealthy()) {
                    m_huntTarget = racer;
                    return;
                }
                left--;
                break;
            }
        }
    } while (left >= 0 && cnt >= 0);
}

// cWeaponBloodhound::ActivateWeapon(cLegoRacer*)  (OG 0x00482180, 0x47 bytes; PS2 0x00322d80) — run the
// cLegoWeapon base activate, cache the launcher object's collision handle (@+0x190 ->+0x60) into @+0xf4,
// clear @+0x4cc, arm the targetting flag @+0x188 = 1, kick a targetting-change check, then reset @+0x1e8 = -1.
// Body-confirmed == PS2 ActivateWeapon (identical stores + order; PC offsets == PS2, no ABI shift).
void cWeaponBloodhound::ActivateWeapon(cLegoRacer *racer)
{
    cLegoWeapon::ActivateWeapon(racer);
    // Adopt the launcher's physics group (cMobilePhysics::m_physGroup @+0x58+0x9c) so it never hits it.
    m_physGroup = m_target->m_i60;
    m_huntTarget = 0;
    f188 = 1;
    CheckForTargettingChange(1);
    m_flareSlot = -1;
}

// cWeaponBloodhound::UseWeapon()  (OG 0x004821d0, 0x1a1 bytes; PS2 0x00322dd0, slot 23) -- launch: wake and show the
// hound, start it where the racer is with the vehicle's velocity and heading, light the trail flare (dark at first) and
// start the launch and engine sounds.
void cWeaponBloodhound::UseWeapon()
{
    cLegoWeapon::UseWeapon();
    state = 4;
    m_State.SetSleepingRender(0);
    m_State.SetFlag1(0);
    m_time = 0;
    m_launchSpeed = 0;
    m_enginePower = 0;
    m_flicker = 0;
    m_newBurst = 0;
    cGeneralMobile *vehicle = m_target->m_mobile;
    GetVel() = vehicle->GetVel();
    vehicle->GetRotationMat()->GetColumn(1, m_launchDir);
    m_speed = GetVel().GetLength();
    SetOrientation(*vehicle->GetQuaternion());
    mat = quat;
    SetPosition(*m_target->GetPosition());
    cEffectFlares *flares = gTheGameManager.m_effectsMgr->flares;
    sInitFlare flare;
    flare.parent = this;
    flare.pos = m_FlareOffset;
    m_flareSlot = flares->StartFlare(flare);
    if (m_flareSlot != -1)
        flares->SetBrightness(m_flareSlot, 0.0f);
    m_soundA->StartSound();
    m_trail->StartSound();
    m_trail->SetVol(1.0f, 1.0f);
}

// cWeaponBloodhound::DeactivateWeapon()  (OG 0x00482380, 0x78; PS2 DeactivateWeapon__17cWeaponBloodhoundFv) --
// set the two weapon flags, stop the trail effect (slot 14), free the tracked particle if any, clear +0x4cc,
// then run the cLegoWeapon base deactivate.
void cWeaponBloodhound::DeactivateWeapon()
{
    // THE FLAG PROLOGUE MUST GO THROUGH A CACHED LOCAL, NOT THE MEMORY LVALUE. The previous body wrote
    // `if ((*f & 8) != 8) { *f |= 8; if ((*f & 8) != 8) *f |= 0x2000000; }` and scored 69.4%, with the note
    // blaming the vendored VC6 for eliminating the inner branch as provably false. It is not the toolchain:
    // reading and writing through `*f` lets VC6 track the value in memory and fold the re-test, while a
    // cached `unsigned int f` reproduces the OG's `or al,8; test al,8; mov [esi+8],eax; jnz` exactly.
    // Same correction as ticks 13v/13w/13x -- fourth instance of this floor class, fourth byte match.
    // Note the SECOND block carries NO re-test (`or al,2; mov [esi+8],eax`, fall through): per-block, always.
    m_State.SetSleepingRender(1);
    m_State.SetFlag1(1);
    m_trail->StopSound();
    if (m_flareSlot != -1) {
        gTheGameManager.m_effectsMgr->flares->StopFlare(m_flareSlot);
        m_flareSlot = -1;
    }
    m_huntTarget = 0;
    cLegoWeapon::DeactivateWeapon();
}

// cWeaponBloodhound::GetTotalWeaponEffectTime()  (OG 0x004819e0; PS2 cWeaponBloodhound::GetTotalWeaponEffectTime) -- sum of the effect-time
// components (1 static float). Names from SLES; addresses are relocs (masked).
float cWeaponBloodhound::GetTotalWeaponEffectTime()
{
    return m_LaunchTime;
}

// cWeaponBloodhound::ShutDownObject()  (OG 0x00482100, PS2 0x00322cd0, vtable slot 7) — un-shadow the weapon's
// render object (@+0x48), run the cLegoWeapon base teardown, stop the 3 tracking sounds (@+0x4ec/+0x4e8/+0x4e4),
// then unload the 3 tracking textures (@+0x4c0/+0x4bc/+0x4b8, high index first).
void cWeaponBloodhound::ShutDownObject()
{
    ((cRenderObject *)((void *)this->cObject::m_renderObject))->SetShadowable(0, 0, 1);
    cLegoWeapon::ShutDownObject();   // cLegoWeapon::ShutDownObject 0x00451be0 (PS2 0x002e7a40)
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveSound(m_soundB);
    ss->SfxRemoveSound(m_trail);
    ss->SfxRemoveSound(m_soundA);
    for (int i = 2; i >= 0; i--)
        gpRenderer->UnloadTexture(m_textures[i], 1);
}

#include "Maths.h"   // Vector

#include "LegoObjectMessages.h"   // LRMSG_* message-name globals


// [inferred] Turn a vector by an orientation.
static inline void Rotate(Vector &v, const Quaternion &q)
{
    Matrix rot;
    rot = q;
    v *= rot;
}

// cWeaponBloodhound::Render()  (OG 0x00482b00, 0x2de bytes; PS2 0x003238b0) -- the hound, its flare and, while the
// engine runs, eight triangles from the nozzle rim to a point behind it. Neighbouring triangles share a rim point.
void cWeaponBloodhound::Render()
{
    if (state < 4 || f188 <= 1)
        return;
    cObject::Render();
    Vector where = m_renderObject->m_position;
    Quaternion facing = m_renderObject->m_orientation;
    cBGRA colour = m_EngineColour;
    colour *= m_flicker;
    if (m_flareSlot != -1)
        gTheGameManager.m_effectsMgr->flares->SetBrightness(m_flareSlot, m_flicker);
    if (m_enginePower > 0.0f) {
        sRenderTri *tri = m_burst;
        sRenderTri *previous = &m_burst[7];
        int i;
        for (i = 0; i < 8; i++, tri++) {
            Vector rim;
            rim.x = m_burstCos[i];
            rim.y = m_burstCos[i + 2];
            rim.z = m_FlareOffset.z;
            rim.y += m_FlareOffset.y;
            Vector tip = rim;
            tip.x = 0.0f;
            tip.y = m_FlareOffset.y;
            tip.z -= m_flicker * 3.0f;
            Rotate(rim, facing);
            Rotate(tip, facing);
            rim += where;
            tip += where;
            tri->v[0].colour = colour;
            tri->v[1].colour = colour;
            tri->v[2].colour = colour;
            tri->v[0].pos = rim;
            tri->v[2].pos = tip;
            previous->v[1].pos = rim;
            if (m_newBurst) {
                int texture = FloatToInt(cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(3.0f));
                if (texture > 2)
                    texture = 0;
                tri->m_material = m_textures[texture];
            }
            previous = tri;
        }
        tri = m_burst;
        for (i = 0; i < 8; i++, tri++)
            gpRenderer->AddSorted(RENDER_TYPE_3, 0, tri, 0x64);
    }
    m_newBurst = 0;
}

// cWeaponBloodhound::AttackTarget()  (OG 0x00483030, 0xd2; PS2 AttackTarget__17cWeaponBloodhoundFv
// 0x3240a0) -- body-confirmed. With no target, report done (1). Otherwise aim 1.5 units above the
// target's position, steer there via FlyTowardsPoint, and if the bloodhound is now within a squared
// distance of 3.0 of that aim point, switch to state 5 and deliver the hit. Returns 0 while flying.
int cWeaponBloodhound::AttackTarget()
{
    if (m_huntTarget == 0)
        return 1;
    Vector aim = *m_huntTarget->m_mobile->GetPosition();
    aim.y = aim.y + 1.5f;
    FlyTowardsPoint(aim, 1);
    Vector gap = aim;
    gap -= pos;
    float distance = gap.GetLengthSquared();
    if (distance < 3.0f) {
        f188 = 5;
        m_huntTarget->ProcessMessage(LRMSG_HitByBloodhound, this);
    }
    return 0;
}

// cWeaponBloodhound::FlyTowardsPoint(Vector&, int)  (OG 0x00483110, 0x34e bytes; PS2 0x003241b0) -- turn the hound
// towards a point, by at most four degrees a step (eight when attacking), and fly on: slower while it points away.
void cWeaponBloodhound::FlyTowardsPoint(Vector &to, int attacking)
{
    Quaternion facing;
    Vector heading;
    GetRotationMat()->GetColumn(2, heading);
    m_flyTarget = to;
    Vector direction = to;
    direction -= *GetPosition();
    direction.Normalise();
    float dot = direction.Dot(heading);
    float turnDot, turnRemainder;
    if (attacking) {
        turnDot = m_FastAngleDot;
        turnRemainder = m_FastAngleRemainder;
    } else {
        turnDot = m_BestAngleDot;
        turnRemainder = m_BestAngleRemainder;
    }
    if (dot < turnDot) {
        Vector side;
        side.CrossProduct(heading, direction);
        side.Normalise();
        Vector across;
        across.CrossProduct(side, heading);
        across.Normalise();
        heading *= turnDot;
        across *= turnRemainder;
        heading += across;
        direction = heading;
    }
    Vector up(0.0f, 1.0f, 0.0f);
    facing.CreateLineOfSightOri(direction, Vector(0.0f, 0.0f, 0.0f), up, 0);
    SetOrientation(facing);
    mat = quat;

    float slowDot = 0.7f;
    float fastDot = 0.85f;
    if (attacking) {
        slowDot = 0.99f;
        fastDot = 0.99f;
    }
    float step = m_AccelVal * DeltaTime;
    if (dot < slowDot) {
        m_speed -= step * 2.0f;
        if (m_speed < m_MinSpeed)
            m_speed = m_MinSpeed;
    } else if (dot > fastDot) {
        m_speed += step;
        if (m_speed > m_MaxSpeed)
            m_speed = m_MaxSpeed;
    }
    direction *= m_speed;
    GetVel() = direction;
}


float cWeaponBloodhound::m_BestAngleDot;         // 0x005737b8
float cWeaponBloodhound::m_BestAngleRemainder;   // 0x005737bc
float cWeaponBloodhound::m_FastAngleDot;         // 0x005737c0
float cWeaponBloodhound::m_FastAngleRemainder;   // 0x005737c4

// cWeaponBloodhound::cWeaponBloodhound(sInitLegoWeapon*)  (OG 0x00481910, 0xb5 bytes; PS2 0x003221a0) -- the
// loop is the compiler's construction of m_burst.
cWeaponBloodhound::cWeaponBloodhound(sInitLegoWeapon *init) : cLegoWeapon(init)
{
    m_kind = 3;
    float degree = PI * (1.0f / 180.0f);
    m_BestAngleDot = (float)Cos(degree * 4.0f);
    m_BestAngleRemainder = (float)sqrt(1.0f - m_BestAngleDot * m_BestAngleDot);
    m_FastAngleDot = (float)Cos(degree * 8.0f);
    m_FastAngleRemainder = (float)sqrt(1.0f - m_FastAngleDot * m_FastAngleDot);
}

// cWeaponBloodhound::PreparePhysics()  (OG 0x004828f0, 0xa8 bytes; primary slot 9) -- no force until the hound
// follows its route; after that only damping.
int cWeaponBloodhound::PreparePhysics()
{
    if (f188 < 3) {
        m_accumFC = Vector(0.0f, 0.0f, 0.0f);
        return 0;
    }
    float damping = cMobilePhysics::PhysicsDampingConst;
    m_accum108.x = damping * m_angMomentum.x;
    m_accum108.y = damping * m_angMomentum.y;
    m_accum108.z = damping * m_angMomentum.z;
    damping = cMobilePhysics::PhysicsDampingConst;
    m_accumFC.x = damping * m_linMomentum.x;
    m_accumFC.y = damping * m_linMomentum.y;
    m_accumFC.z = damping * m_linMomentum.z;
    return 0;
}

// ---- cWeaponBloodhound's SECONDARY collision interface ------------------------------------------
// OG 0x00483460 (0x60, `ret 8`); PS2 cWeaponBloodhound::CollisionCallBack(cCollisionInfo*,cPhysicsCollInfo&).
// Override of the cMobilePhysics slot-15 virtual, so `this` is the +0x58 subobject: the retail
// `-0x58`s are `this` as the weapon, and `[this+0x130]` is cLegoWeapon::f188 (+0x188).
// Unless the other party is the current terrain, a body in physics group 1..1023 is ignored; otherwise
// latch f188 = 5 and tell the party it was HIT BY BLOODHOUND. GetPhysicsGroup is cAtomPhysics slot 1,
// called twice (retail re-dispatches; it is not CSE-able across a virtual call).
#include "CollisionSystem.h"   // cCollisionInfo / cAtomPhysics::m_owner
#include "StoryControl.h"      // sRaceData::m_terrain (gpRaceData+0x48)

void cWeaponBloodhound::CollisionCallBack(cCollisionInfo *info, cPhysicsCollInfo &)
{
    cObject *other = info->bodyA->m_owner;
    if (this == other)
        other = info->bodyB->m_owner;
    if (other != RaceData()->m_terrain) {
        if (other->m_physics->GetPhysicsGroup() != 0) {
            if (other->m_physics->GetPhysicsGroup() < 1024)
                return;
        }
    }
    f188 = 5;
    other->ProcessMessage(LRMSG_HitByBloodhound, this);
}

// cWeaponBloodhound::GetWeaponTarget(cLegoRacer*&)  (OG 0x004834c0, 0x42; PS2 0x003245f0) -- the racer being
// hunted, once the weapon is on its way.
int cWeaponBloodhound::GetWeaponTarget(cLegoRacer *&racer)
{
    if (m_target->m_cameraMode != 1)
        return 0;
    if (state <= 2)
        return 0;
    if (m_huntTarget == 0)
        return 0;
    racer = m_huntTarget;
    return 1;
}

// cWeaponBloodhound::UpdatePhysics()  (OG 0x004829a0, 0x154; PS2 UpdatePhysics__17cWeaponBloodhoundFv) --
// while the missile is launching (state past 3, sub-state 2) it inherits its owner's vehicle velocity plus
// speed * launch direction, with the force/torque accumulators and the angular state cleared. Then the
// ordinary mobile integration (PS2 inlines cGeneralMobile::UpdatePhysics here; the PC calls it).
// Levers (journaled, weak): the OG tests the sub-state with sub eax,2 / jne (a switch; PS2 shows an if),
// and loads the speed before the velocity copy; the velocity goes through the attested GetVel() inline.
int cWeaponBloodhound::UpdatePhysics()
{
    if (state >= 4) {
        switch (f188) {
        case 2: {
            Vector &vel = GetVel();
            float speed = m_launchSpeed;
            vel = m_target->m_mobile->GetVel();
            vel.x += speed * m_launchDir.x;
            vel.y += speed * m_launchDir.y;
            vel.z += speed * m_launchDir.z;
            m_accumFC = Vector(0.0f, 0.0f, 0.0f);
            m_accum108 = Vector(0.0f, 0.0f, 0.0f);
            m_angMomentum = Vector(0.0f, 0.0f, 0.0f);
            m_angVel = Vector(0.0f, 0.0f, 0.0f);
            break;
        }
        }
    }
    return cGeneralMobile::UpdatePhysics();
}

// cWeaponBloodhound::UpdateObject(float)  (OG 0x00482400, 0x3bc bytes with its jump table; PS2 0x00323130) -- until it
// is fired the hound only picks its target. Then: 1 leave the owner, 2 rise and light the engine, 3 follow the racing
// line, 4 fly at the target, 5 blow up.
int cWeaponBloodhound::UpdateObject(float dt)
{
    int active = cLegoWeapon::UpdateObject(dt);
    if (state < 4) {
        cLegoRacer *target = m_huntTarget;
        CheckForTargettingChange(0);
        if (active || m_huntTarget != target)
            return 1;
        return 0;
    }

    switch (f188) {
    case 1: {
        Vector start = *m_target->m_mobile->GetPosition();
        Quaternion facing = *m_target->m_mobile->GetQuaternion();
        start += m_launchDir;
        SetPosition(start);
        SetOrientation(facing);
        mat = quat;
        m_launchSpeed = m_LaunchStartVel;
        cGeneralMobile *vehicle = m_target->m_mobile;
        cAISupervisor *supervisor = (cAISupervisor *)gTheGameManager.m_raceMgr->m_aiSupervisor;
        cAIObject *ai = (cAIObject *)supervisor->GetAIObject(vehicle);
        m_section = ai->m_section;
        m_sectionNode = ai->m_sectionNode;
        f188 = 2;
    }
        [[fallthrough]];
    case 2: {
        if (m_time > m_FlareStartTime) {
            m_enginePower += dt;
            if (m_enginePower > m_MaxEngineFlare)
                m_enginePower = m_MaxEngineFlare;
        }
        float volume = m_enginePower;
        m_trail->SetVol(volume, volume);
        if (m_launchSpeed <= 0.0f)
            m_launchSpeed = 0.0f;
        else
            m_launchSpeed += m_LaunchVelStep * dt;
        SetOrientation(*m_target->m_mobile->GetQuaternion());
        mat = quat;
        m_time += dt;
        if (m_time > m_LaunchTime) {
            WakeWeaponCollision();
            m_vel = Vector(0.0f, 0.0f, 0.0f);
            m_launchSpeed = 0.0f;
            m_time = 0.0f;
            f188 = 3;
        }
        break;
    }
    case 3: {
        int reached = TrackTarget();
        if (m_time > m_MinFlyTime && reached)
            f188 = 4;
        m_time += dt;
        if (m_time > m_MaxFlyTime)
            f188 = 5;
        break;
    }
    case 4:
        if (AttackTarget())
            f188 = 5;
        m_time += dt;
        if (m_time > m_MaxFlyTime)
            f188 = 5;
        break;
    case 5:
        gTheGameManager.m_effectsMgr->explosion->Initiate(pos, 1.5f, 3);
        m_soundB->StartSound();
        DeactivateWeapon();
        break;
    }
    m_flicker = m_enginePower * (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.3f) + 0.7f);
    m_newBurst = 1;
    return 1;
}

// cWeaponBloodhound::TrackTarget()  (OG 0x00482de0, 0x24d; PS2 0x00323d90) -- follow the racing line, two units above it
// and two ahead of its next node. Returns 1 once the hunted racer is within the attack range.
int cWeaponBloodhound::TrackTarget()
{
    cAISupervisor *supervisor = (cAISupervisor *)gTheGameManager.m_raceMgr->m_aiSupervisor;
    cGeneralMobile *prey = 0;
    if (m_huntTarget != 0) {
        if (m_huntTarget->m_flags & 0x80)
            m_huntTarget = 0;
        else
            prey = m_huntTarget->m_mobile;
    }
    Vector where = *GetPosition();
    Vector ahead;
    int column = 2;   // the forward axis; the local is [inferred], it only decides the order of the loads
    mat.GetColumn(column, ahead);
    supervisor->FindNextPoint(&m_section, &m_sectionNode, where, ahead, 1, 0, prey);
    const cAISection::sAINode &node = m_section->m_nodes[m_sectionNode];
    Vector aim = node.pos;
    ahead = node.dir;
    Vector side;
    side.CrossProduct(m_launchDir, ahead);
    side.Normalise();
    m_launchDir.CrossProduct(ahead, side);
    m_launchDir.Normalise();
    aim.AddScaled(2.0f, m_launchDir);
    aim.AddScaled(2.0f, ahead);
    FlyTowardsPoint(aim, 0);
    if (prey != 0) {
        Vector gap = *prey->GetPosition();
        gap -= *GetPosition();
        float distance = gap.GetLengthSquared();
        if (distance < m_StrikeRangeSQ)
            return 1;
    }
    return 0;
}

#include <string.h>
#include "FloatToInt.h"
#include "InitSoundEffect.h"
#include "Models.h"
#include "ShadowInfo.h"

// cWeaponBloodhound::InitialiseObject()  (OG 0x004819f0, 0x6a4; PS2 0x003222b0, slot 4) -- the first time only, load the
// three burst textures and the sounds and give the hound its shadow. Every time: hide it, and set up the circle and the eight
// triangles of the engine burst. The twin of cWeaponCorkScrew::InitialiseObject.
void cWeaponBloodhound::InitialiseObject()
{
    int first = 0;
    if (!m_State.flag23) {
        first = 1;
        char name[] = "game data\\common\\textures\\bh_engburst_01.tga";
        for (int i = 0; i < 3; i++) {
            name[39] = (char)('1' + i);
            m_textures[i] = gpRenderer->LoadTexture(name, 0, -1, 1, 1);
        }

        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
        String24 launchName("Launch");
        String24 flyName("FlyLoop");
        String24 explodeName("Explode");
        static sFileName SFXFile1("Game Data\\sounds\\weapons\\csfire.vag");
        static sFileName SFXFile2("Game Data\\sounds\\weapons\\loops\\bhfirelp.vag");
        static sFileName SFXFile3("Game Data\\sounds\\weapons\\bhhit.vag");
        static sInitSoundEffect SFXLaunch(launchName, SFXFile1, m_objName, 1);
        static sInitSoundEffect SFXFire(flyName, SFXFile2, m_objName, 1);
        static sInitSoundEffect SFXExplode(explodeName, SFXFile3, m_objName, 1);
        sound->SfxAddSound(&SFXLaunch, this, 0);
        sound->SfxAddSound(&SFXFire, this, 0);
        sound->SfxAddSound(&SFXExplode, this, 0);

        m_soundA = sound->SfxGetSound(this, &launchName);
        m_soundA->SetVol(1.0f, 1.0f);
        m_soundA->SetPitch(1.0f);
        m_soundA->SetFlags(0x1c0);
        m_soundA->StopSound();
        m_trail = sound->SfxGetSound(this, &flyName);
        m_trail->SetVol(1.0f, 1.0f);
        m_trail->SetPitch(1.0f);
        m_trail->SetFlags(0x5c0);
        m_trail->StopSound();
        m_soundB = sound->SfxGetSound(this, &explodeName);
        m_soundB->SetVol(1.0f, 1.0f);
        m_soundB->SetPitch(1.0f);
        m_soundB->SetFlags(0x1c0);
        m_soundB->StopSound();
    }
    cLegoWeapon::InitialiseObject();
    if (first == 1) {
        this->cObject::m_renderObject->SetShadowable(1, 0, 0);
        cModel *model = this->cObject::m_renderObject->m_model;
        model->m_shadowInfo->SetDimensions(*model->m_boundingBox, 1.3f, 1.3f);
    }

    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    m_State.SetFlag1(1);

    float angle = 0.0f;
    float step = (PI + PI) * (1.0f / 8.0f);
    int i;
    for (i = 0; i < 8; i++) {
        m_burstCos[i] = m_burstCos[i + 8] = (float)Cos(angle) * 0.28f;
        angle += step;
    }

    unsigned char c = (unsigned char)FloatToInt(255.0f);
    cBGRA colour;
    colour.a = c;
    colour.b = c;
    colour.g = c;
    colour.r = c;
    cTextureUV corner0(0.0f, 1.0f);
    cTextureUV corner1(1.0f, 1.0f);
    cTextureUV corner2(1.0f, 0.0f);
    sRenderTri *tri = m_burst;
    for (i = 0; i < 8; i++, tri++) {
        tri->v[0].uv = corner0;
        tri->v[1].uv = corner1;
        tri->v[2].uv = corner2;
        tri->m_mode = 2;
        tri->v[0].colour = colour;
        tri->v[1].colour = colour;
        tri->v[2].colour = colour;
    }
}
