// Bonusgame AI.cpp — cBonusAIObject (the bonus-game AI chaser object). PS2 __vt__14cBonusAIObject;
// PC primary vtable 0x00531fd4. Backend base.
//
// ⛔⛔ t1233: FIVE BODIES LEFT THIS FILE. The ctor 0x0041c310, the destructor 0x0041c420 and its
// auto-emitted ??_G 0x0041c400, InitialiseObject 0x0041c430, ShutDownObject 0x0041c4d0 and the
// ICF-folded GetObjectSize 0x0041c3f0 were reconstructed here as cBonusAIObject methods. **They are
// cMenuManager's**, and they now live in src/menu/MenuCtor.cpp, which carries the evidence: this
// class's vtable (0x00531fd4) points at none of them, an eight-long order-preserving run matches
// LR2.MAP's Menu.cpp .text order, and the field layout is the menu manager's. See
// include/BonusAIObject.h for the corrected slot table.
//
// What remains here is this class's own: its cluster is 0x00454c90..0x00455900, at the head of
// Bonusgame AI.cpp's .obj.

#include "BonusAIObject.h"
#include "PortableMaths.h"
#include "GameData.h"       // gpRaceData @0x0053e3c0 -- racer array at +0x28
#include "Maths.h"          // Vector
#include "MathsConstants.h"
#include "MiniFigConstants.h"

// Shared with src/minifigs/Minifigs.cpp: the global that suppresses AI/effect updates. Same name AND
// same type in both TUs == one symbol, so the extern is repeated rather than promoted (no attested
// owning header yet -- TODO).
// MEANING SETTLED 2026-08-13: **"a scripted event list is active"**. Its only two writers are
// cEventList::Activate 0x0047fa00 (sets 1) and cEventList::DeActivate 0x0047fb70 (writes edi back) --
// a mirror-image enter/leave pair in Scripted Event List.cpp. See the fuller note in
// src/minifigs/Minifigs.cpp. NOT asserted that DeActivate writes zero: edi's value was never read.
#include "EventList.h"   // cEventList::m_bAnyScriptActive (LR2.MAP static; address on the declaration)


// cAIObject -- the AI base cBonusAIObject actually derives from. Its definition was LOCAL here until
// 2026-08-01; promoted to AISystem.h when cCarAIObject::UpdateDesiredPathOffset needed the same
// class and the dup ratchet flagged the collision. Same declaration, one home.
#include "AISystem.h"   // cAIObject::FindQuadrant 0x004b73d0
#include "LegoRacer.h"   // cLegoRacer::m_mobile (+0x1e8)
#include "GenMobile.h"   // cGeneralMobile : cObject, cMobilePhysics
#include "MobilePhysics.h"   // cAtomPhysics::GetPosition (slot 5)
#include <math.h>   // acos
#include "LegoCar.h"   // cLegoCar::racer (+0x1bc), cCar::RequestKillMotion (slot 21)

int cBonusAIObject::BonusAIRefCount;   // 0x0056f7c0

cRegisterBonusAIObject RegisterBonusAIObject;
cClassRegistration *pBonusAIObj = &RegisterBonusAIObject;   // 0x00543578

// cRegisterBonusAIObject::MakeGameObj(int,void*)  (OG 0x00454cb0, 0x25; PS2 0x002d3590)
void *cRegisterBonusAIObject::MakeGameObj(int /*version*/, void *initData)
{
    return new cBonusAIObject(*(sInitCObject *)initData);
}

// cBonusAIObject::cBonusAIObject(sInitCObject &)  (PC 0x00454ce0)
cBonusAIObject::cBonusAIObject(sInitCObject &init)
    : cLegoAIObject(9, &init)
{
    ++BonusAIRefCount;
    m_instanceIndex = BonusAIRefCount;
}

const float LineSteerDamping = 0.7f;   // 0x00531fb8 [name inferred] DecideWhereToGo keeps 30% of the line offset
const float BonusMaxSpeed = 18.0f;   // 0x00531fbc [name inferred, after MechMaxSpeed]
const float MaxAirTime = 0.6f;   // 0x00531fc0 [name inferred] DecideWhereToGo: airborne this long => brake, centre

// cBonusAIObject::InitialiseObject()  (vtable slot 4, folded with cCarAIObject at 0x00455d60) -- initialise the engine object, then reset
// this AI.
void cBonusAIObject::InitialiseObject()
{
    cObject::InitialiseObject();
    ResetObject();
}

// cBonusAIObject::ResetObject()  (OG 0x00454d80, 0x123; PS2 ResetObject__14cBonusAIObjectFv 0x2d2440; slot 20) --
// back to the first racing-line section, speed threshold from the race difficulty, timers cleared, spawn pose
// taken from the mobile's current pose, drive buttons released and axes centred.
void cBonusAIObject::ResetObject()
{
    m_perceptionRange = 1600.0f;
    if (m_supervisor->m_i58 > 0) {
        m_section = m_supervisor->m_sections[0];
        m_sectionNode = 0;
    }

    float halfSpeed = BonusMaxSpeed * 0.5f;
    float scaled = gpRaceData->m_difficulty * halfSpeed;
    m_speedThreshold = scaled + halfSpeed;
    m_cutSceneDone = 0;
    m_chaseCooldown = 1.0f;
    m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);
    m_currentSpeed = 0.0f;
    m_airTime = 0.0f;
    m_recoverTime = 0.0f;
    m_retargetTimer = 0.0f;
    m_targetDistance = 0.0f;
    m_i1f8 = m_instanceIndex;
    m_spawnPos = *m_mobile->GetPosition();
    m_spawnOri = *m_mobile->GetQuaternion();
    m_control.SetButton(1, 0);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
    m_control.m_axis[0] = 0;
    m_control.m_axis[1] = 0;
}

// cBonusAIObject::UpdateObject(float)  (OG 0x00454eb0, 0x1bf; PS2 0x002d2570) -- a five-tick cycle: look around on
// tick 4, find the next node on odd ticks and chase on even ones, then run the current state.
int cBonusAIObject::UpdateObject(float dt)
{
    if (m_supervisor->m_i58 > 0 && m_section) {
        m_i1f8++;
        if (m_i1f8 == 4)
            PerceiveEnvironment();

        if (m_i1f8 & 1) {
            Vector heading;
            m_mobile->GetRotationMat()->GetColumn(2, heading);
            m_supervisor->FindNextPoint(&m_section, &m_sectionNode, *m_mobile->GetPosition(), heading, 1, 0, 0);
        } else {
            Vector vel = m_mobile->m_vel;
            float lengthSq = vel.y * vel.y;
            lengthSq += vel.z * vel.z;
            lengthSq += vel.x * vel.x;
            if (lengthSq < 0.001f)
                m_currentSpeed = 0.0f;
            else
                m_currentSpeed = vel.Normalise();
            if (m_cutSceneDone != 3)
                ChaseStuff();
        }
        if (m_i1f8 == 5)
            m_i1f8 = 0;

        switch (m_cutSceneDone) {
        case 7:
            Recovering();
            break;
        case 3:
            Following(dt);
            break;
        }

        if (m_cutSceneDone == 0) {
            m_chaseCooldown -= dt;
            if (m_chaseCooldown < 0.0f) {
                m_supervisor->FindWhereIAm(&m_section, &m_sectionNode, *m_mobile->GetPosition());
                m_cutSceneDone = 1;
            }
        } else {
            DecideWhereToGo(dt);
        }
    }

    if (m_retargetTimer > 0.0f)
        m_retargetTimer -= dt;
    return 1;
}

// cBonusAIObject::Following(float)  (OG 0x00455610, 0x18c; PS2 Following__14cBonusAIObjectFf 0x2d2ee0) -- steer at
// the tracked target. While the gap keeps growing the chase cooldown runs down; once it is spent, or the target
// leaves the forward quadrant, give up (state +0x260 = 7, retarget in 10 s). Accelerate unless within 4 units.
void cBonusAIObject::Following(float dt)
{
    const Matrix *m = m_mobile->GetRotationMat();
    Vector axes;
    float ax = m->m[2];
    axes.x = ax;
    float ay = m->m[5];
    axes.y = ay;
    float az = m->m[8];
    axes.z = az;
    m_steeringDirection = *m_tracked->GetPosition();
    m_steeringDirection -= *m_mobile->GetPosition();
    if (m_steeringDirection.GetLengthSquared() < 0.001f)
        m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);
    float dist = m_steeringDirection.Normalise();
    if (dist > m_targetDistance)
        m_chaseCooldown -= dt;
    m_targetDistance = dist;
    int quadrant = FindQuadrant(axes, m_steeringDirection, Vector(0.0f, 1.0f, 0.0f));
    if (m_chaseCooldown < 0.0f || quadrant != 0) {
        m_recoverTime = 0.0f;
        m_retargetTimer = 10.0f;
        m_cutSceneDone = 7;
    }
    m_control.SetButton(1, 1);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
    if (dist < 4.0f)
        m_control.SetButton(1, 0);
}

// cBonusAIObject::DecideWhereToGo(float)  (OG 0x00455070, 0x46e; PS2 DecideWhereToGo__14cBonusAIObjectFf 0x2d27c0)
// -- steer in the ground plane: the wanted direction is the racing line's averaged curve while racing the line
// (state 1), else the steering direction. The angle to the car's heading (0..1 per quarter turn) gets its sign
// from the car's right axis; on the line it is pulled towards the line by 30% of the lateral offset over the side
// width. Brake above the speed threshold and when airborne for over 0.6 s (which also centres the wheel).
void cBonusAIObject::DecideWhereToGo(float dt)
{
    cAISection::sAINode *node = &m_section->m_nodes[m_sectionNode];
    Vector dir;
    if (m_cutSceneDone == 1) {
        const Matrix *m = m_mobile->GetRotationMat();
        Vector heading;
        float hx = m->m[2];
        heading.x = hx;
        float hy = m->m[5];
        heading.y = hy;
        float hz = m->m[8];
        heading.z = hz;
        m_supervisor->GetAverageCurve(&m_section, &m_sectionNode, *m_mobile->GetPosition(), 1, dir, 0, heading);
    } else {
        dir = m_steeringDirection;
    }

    const Matrix *m = m_mobile->GetRotationMat();
    Vector axis;
    m->GetColumn(2, axis);
    axis.y = 0.0f;
    dir.y = 0.0f;
    if (dir.GetLengthSquared() < 0.001f)
        dir = Vector(0.0f, 0.0f, 1.0f);
    if (axis.GetLengthSquared() < 0.001f)
        axis = Vector(0.0f, 0.0f, 1.0f);
    axis.Normalise();
    dir.Normalise();

    float angle = dir.Dot(axis);
    if (angle > 1.0f)
        angle = 1.0f;
    else if (angle < -1.0f)
        angle = -1.0f;
    angle = (float)Acos(angle) / (90.0f * (PI * (1.0f / 180.0f)));

    m = m_mobile->GetRotationMat();
    m->GetColumn(0, axis);
    axis.y = 0.0f;
    if (axis.GetLengthSquared() < 0.001f)
        axis = Vector(1.0f, 0.0f, 0.0f);
    axis.Normalise();
    if (dir.Dot(axis) < 0.0f)
        angle = -angle;

    if (m_cutSceneDone == 1) {
        axis = node->pos;
        axis -= *m_mobile->GetPosition();
        axis.y = 0.0f;
        Vector tangent = node->dir;
        Vector lateral;
        lateral.CrossProduct(Vector(0.0f, 1.0f, 0.0f), tangent);
        lateral.Normalise();
        float offset = lateral.Dot(axis);
        if (offset >= 0.0f) {
            offset /= node->leftWidth;
            float damping = LineSteerDamping;
            angle += offset - damping * offset;
        } else {
            offset = -offset;
            offset /= node->rightWidth;
            float damping = LineSteerDamping;
            angle -= offset - damping * offset;
        }
        m_control.SetButton(2, 0);
        m_control.SetButton(1, 1);
        m_control.SetButton(4, 0);
        m_chaseCooldown = 0.0f;
        if (m_currentSpeed > m_speedThreshold)
            m_control.SetButton(2, 1);
    }

    if (static_cast<cLegoCar *>(m_mobile)->m_groundedWheels == 0) {
        m_airTime += dt;
        if (m_airTime > MaxAirTime) {
            angle = 0.0f;
            m_control.SetButton(2, 1);
        }
    } else {
        m_airTime = 0.0f;
    }

    float steer = angle;
    if (angle < -1.0f)
        steer = -1.0f;
    else if (angle > 1.0f)
        steer = 1.0f;
    m_control.m_axis[0] = (signed char)(steer * 127.0f);
}

// cBonusAIObject::PinkMe()  (OG 0x00455900, 0x1d5; PS2 PinkMe__14cBonusAIObjectFv 0x2d32c0; slot 24) -- put the
// chaser back on the current racing-line node (raised 2.0, facing along the line), which also becomes its spawn
// pose. A car also moves its racer and asks to kill its motion over four physics steps; anything else just has
// its kinetic energy zeroed. Then end the recovery (+0x260 = 1), end any cut-scene, release the drive buttons.
void cBonusAIObject::PinkMe()
{
    Quaternion ori(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    cAISection::sAINode *node = &m_section->m_nodes[m_sectionNode];
    m_spawnPos = node->pos;
    m_spawnPos.y += 2.0f;
    Vector dir = node->dir;
    m_spawnOri.CreateLineOfSightOri(dir, Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f), 0);
    Vector pos = m_spawnPos;
    ori = m_spawnOri;
    if ((unsigned char)m_mobile->m_State.flags13_20 != 3) {
        m_mobile->SetPosition(pos);
        m_mobile->SetOrientation(ori);
        m_mobile->ZeroKineticEnergy();
    } else {
        cLegoCar *car = static_cast<cLegoCar *>(m_mobile);
        car->racer->SetPosition(pos, 0);
        car->racer->SetOrientation(ori, 0);
        car->SetPosition(pos);
        car->SetOrientation(ori);
        car->RequestKillMotion(cAtomPhysics::PhysicsDeltaTime * 4.0f);
    }
    m_cutSceneDone = 1;
    m_cutSceneState = 0;
    m_control.SetButton(1, 0);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
}

// cBonusAIObject::Recovering()  (OG 0x004554e0, 0x128; PS2 Recovering__14cBonusAIObjectFv 0x2d2d60) -- steer back
// to the current racing-line node: direction = node position - own position (straight ahead when degenerate),
// normalised; once closer than the narrower side of the node the recovery is done (+0x260 = 1). Give up via
// PinkMe after 5 s of recovering. Always accelerate, never brake or reverse.
void cBonusAIObject::Recovering()
{
    cAISection::sAINode *node = &m_section->m_nodes[m_sectionNode];
    m_steeringDirection = node->pos;
    m_steeringDirection -= *m_mobile->GetPosition();
    if (m_steeringDirection.GetLengthSquared() < 0.001f)
        m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);
    float dist = m_steeringDirection.Normalise();
    float left = node->leftWidth;
    float right = node->rightWidth;
    float width = left < right ? node->leftWidth : node->rightWidth;
    if (dist < width)
        m_cutSceneDone = 1;
    m_recoverTime += cMobilePhysics::DeltaTime;
    if (m_recoverTime > 5.0f)
        PinkMe();
    m_control.SetButton(1, 1);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
}

// cBonusAIObject::ChaseStuff()  (OG 0x004557a0, 0x159; PS2 ChaseStuff__14cBonusAIObjectFv 0x2d30d0) --
// body-confirmed. While updates are enabled (0x00572f94 == 0) and the retarget timer (+0x2b0) has run
// out, latch the player's chase target (racer[0]->+0x1e8->+0x54) into +0x284, then compare the squared
// distance between that target and this object's own body against the leash radius (+0x70). If it is
// inside, take the body's orientation matrix, build the direction to the target, and ask
// cAIObject::FindQuadrant which quadrant it falls in against world-up; quadrant 0 (dead ahead) arms the
// chase -- cooldown +0x258 = 20.0f and state +0x260 = 3.
void cBonusAIObject::ChaseStuff()
{
    if (cEventList::m_bAnyScriptActive == 0 && m_retargetTimer <= 0.0f) {
        m_tracked = gpRaceData->m_racers[0]->m_mobile->m_physics;
        Vector to;
        Vector v;
        Vector axes;
        const Vector *target = m_tracked->GetPosition();
        const Vector *own = m_mobile->GetPosition();
        v = *own;
        v -= *target;
        if (v.GetLengthSquared() <= m_perceptionRange) {
            m_mobile->GetRotationMat()->GetColumn(2, axes);
            to = *m_tracked->GetPosition();
            to -= *m_mobile->GetPosition();
            if (FindQuadrant(axes, to, Vector(0.0f, 1.0f, 0.0f)) == 0) {
                m_chaseCooldown = 20.0f;
                m_cutSceneDone = 3;
            }
        }
    }
}
