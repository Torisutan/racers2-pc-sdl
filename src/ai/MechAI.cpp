// Mech AI.cpp - cMechAIObject. PAL compiland: Mech AI.cpp.

#include "MechAI.h"
#include "RaceData.h"
#include "GameControl.h"
#include "RaceControl.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include <math.h>        // sqrt
#include "GenMobile.h"   // cGeneralMobile (m_mobile->m_State.GetWord() in ExaminePerception)

#include <new>

// The registration object; its inline ctor is the load-time initializer. Name [inferred].
cRegisterMechAIObject gRegisterMechAIObject;   // 0x0056f828
cClassRegistration *pMechAIObj = &gRegisterMechAIObject;   // 0x005435a8

// cRegisterMechAIObject::MakeGameObj(int, void*)  (OG 0x004598e0, 0x25 bytes) — allocate a cMechAIObject (0x2e0
// = its GetObjectSize) and construct from init data; null on alloc fail. Correlated to PS2 by unique size 0x2e0.
void *cRegisterMechAIObject::MakeGameObj(int /*version*/, void *initData)
{
    return new cMechAIObject(*(sInitCObject *)initData);
}

// cMechAIObject::cMechAIObject(sInitCObject&)  (OG 0x00459910, 0x2f; PS2 __ct__13cMechAIObjectFR12sInitCObject) -- an AI object of type 9.
cMechAIObject::cMechAIObject(sInitCObject &init) : cLegoAIObject(9, &init)
{
}

// cMechAIObject::InitialiseObject (OG 0x00459950; PAL 0x00331800).
// Slot 4 of the Mech and Berg vtables shares this body. Slot 20 selects each class's reset.
void cMechAIObject::InitialiseObject()
{
    cObject::InitialiseObject();
    m_f240 = gpRaceData->m_difficulty;
    m_skill = gpRaceData->m_difficulty;
    m_targetDist = 0.3f;
    m_f250 = 1.0f;
    m_f248 = 1.0f;
    ResetObject();
}

// Mech reset halves this speed before applying the race difficulty.
// Steering tuning. [inferred] names, retail order.
static const float LineSteerDamping = 0.5f;  // 0x00532224  share of the line offset that is not steered away
static const float LineBrakeDistance = 9.0f; // 0x00532228
static const float LineBrakeOffset = 0.7f;   // 0x0053222c  offset as a share of the line width
static const float AvoidTurnAngle = 50.0f;   // 0x00532230  degrees
static const float MaxOffLineTime = 1.5f;    // 0x00532234
static const float AvoidTime = 0.21f;        // 0x00532238  time spent in state 2
static const float MaxStuckTime = 2.5f;      // 0x0053223c  seconds on one node before giving up
static const float CornerCoastSpeed = 15.0f; // 0x00532240
static const float AvoidBrakeSpeed = 30.0f;  // 0x00532244
static const float MechMaxSpeed = 45.0f;   // 0x00532248 [name inferred]
static const float CheckpointCoastSpeed = 20.0f;   // 0x0053224c
static const float AvoidMinSpeed = 5.0f;           // 0x00532250

// cMechAIObject::ResetObject (OG 0x004599a0; PAL 0x00331870).
void cMechAIObject::ResetObject()
{
    m_perceptionRange = 1400.0f;
    if (m_supervisor->m_i58 > 0) {
        m_section = m_supervisor->m_sections[0];
        m_sectionNode = 0;
    }

    const float halfSpeed = MechMaxSpeed * 0.5f;
    float scaled = gpRaceData->m_difficulty * halfSpeed;
    m_speedThreshold = scaled + halfSpeed;
    m_state = 0;
    m_stateTime = 10000.0f;
    m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);
    m_lineDirection = 1;
    m_speed = 0.0f;
    m_stuckTime = 0.0f;
    m_reset2ac = 0;
    m_reset2c4 = 0;
    m_directionTime = 0.0f;
    m_weaponTime = 0.0f;
    m_checkpointElapsed = 0.0f;
    m_cutSceneState = 1;
    m_reachedTarget = 1;
    m_recoverTimer = 0.0f;
    m_tracked = 0;
    m_i1f8 = 1;

    for (sAITargetSlot *target = m_targets; target != m_targets + 32; ++target) {
        target->m_distance = 0.0f;
        target->m_cosAngle = 0.0f;
        target->c = 0;
    }
    m_numTargets = 0;
    m_control.SetButton(1, 0);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
    m_control.m_axis[0] = 0;
    m_control.m_axis[1] = 0;
}

// cMechAIObject::StartSequenceInitiated (OG 0x00459ab0; PAL 0x00331980).
void cMechAIObject::StartSequenceInitiated()
{
    m_stateTime = 4.0f * StartLightTime;
}

// cMechAIObject::CheckpointTest (OG 0x0045b060; PAL 0x00333580).
// Compare this racer's next checkpoint against its current direction on the racing line.
void cMechAIObject::CheckpointTest(float dt)
{
    cAISection *sec;
    cCheckPointSupervisor *cps;
    if (m_supervisor->m_i58 > 0 && (sec = m_section) != 0 &&
        (cps = gTheGameManager.m_raceMgr->m_checkPoints) != 0) {
        cCheckPointObjectInfo *info = 0;
        for (int i = 0; i < cps->m_numObjects; i++) {
            if (cps->m_objects[i].m_mobile == m_mobile) {
                info = &cps->m_objects[i];
                break;
            }
        }
        if (info != 0) {
            if (info->m_lap > info->m_numLaps) {
                m_lineDirection = 1;
            } else if (info->m_nextCheckPoint != 0) {
                cAISection *fsec = sec;
                int idx = m_sectionNode;
                cCheckPoint *cp = cps->m_checkPoints[info->m_nextCheckPoint - 1];
                Vector at = *cp->GetPosition();
                m_supervisor->FindWhereIAm(&fsec, &idx, at);
                int inFront = m_supervisor->IsPointInFront(m_section, m_sectionNode, fsec, idx, m_lineDirection, 0);
                if ((m_lineDirection == 0 || inFront != 0) && (m_lineDirection != 0 || inFront == 0))
                    m_directionTime = 0.0f;
                else
                    m_directionTime = m_directionTime + dt;
                if (m_directionTime > MaxOffLineTime) {
                    m_lineDirection = (m_lineDirection == 0);
                    m_directionTime = 0.0f;
                }
            }
        }
    }
}

// The percept classes ExaminePerception tries, in order: checkpoints (5), then obstacles (0).
// LR2.MAP: PerceptPriority (object,local) .rodata, 8 bytes, this compiland.
static const int PerceptPriority[2] = { 5, 0 };   // 0x00532254

// cMechAIObject::UpdateObject(float)  (OG 0x00459ad0, 0x3d9; PS2 0x00331990) -- remember a good position every two seconds,
// spread the look-around work over a 25-tick cycle, then run the current state.
int cMechAIObject::UpdateObject(float dt)
{
    if (gTheGameManager.m_gameMode == 3)
        return 0;

    m_checkpointElapsed += dt;
    m_recoverTimer -= dt;
    if (m_recoverTimer < 0.0f) {
        m_spawnPos = *m_mobile->GetPosition();
        m_spawnOri = *m_mobile->GetQuaternion();
        m_recoverTimer = 2.0f;
    }

    m_i1f8++;
    if (m_i1f8 & 1) {
        const Matrix *m = m_mobile->GetRotationMat();
        Vector heading;
        float hx = m->m[2];
        heading.x = hx;
        float hy = m->m[5];
        heading.y = hy;
        float hz = m->m[8];
        heading.z = hz;
        m_velocityDirection = m_mobile->m_vel;
        if (m_supervisor->m_i58 > 0 && m_section) {
            m_prevSection = m_section;
            m_prevSectionNode = m_sectionNode;
            m_supervisor->FindNextPoint(&m_section, &m_sectionNode, *m_mobile->GetPosition(), heading, m_lineDirection,
                                        0, 0);
        }
        if (m_velocityDirection.GetLengthSquared() < 0.001f)
            m_speed = 0.0f;
        else
            m_speed = m_velocityDirection.Normalise();
    }
    if (m_i1f8 == 25)
        m_i1f8 = 0;

    if (m_supervisor->m_i58 > 0 && m_section) {
        float floor = m_section->m_fA4;
        if (m_mobile->GetPosition()->y < floor) {
            m_prevSection = m_section;
            m_prevSectionNode = m_sectionNode;
            m_supervisor->FindWhereIAm(&m_section, &m_sectionNode, *m_mobile->GetPosition());
            floor = m_section->m_fA4;
            const Vector *pos = m_mobile->GetPosition();
            if (floor - 100.0f > pos->y)
                PinkMe();
        }
    }

    if (m_i1f8 == 1)
        PerceiveEnvironment();
    if (m_i1f8 == 9) {
        if (gTheGameManager.m_gameMode == 4)
            CheckpointTest(m_checkpointElapsed);
        m_checkpointElapsed = 0.0f;
    }
    if (m_i1f8 == 17 && m_cutSceneState == 0)
        ExaminePerception();

    switch (m_state) {
    case 7:
        Recovering();
        break;
    case 2:
    case 5:
    case 6:
        m_stateTime -= dt;
        if (m_stateTime < 0.0f) {
            m_state = 1;
            m_cutSceneState = 0;
        }
        break;
    }

    if (m_state != 0 && m_state != 7 && m_supervisor->m_i58 > 0 && m_section) {
        if (m_prevSection == m_section && m_prevSectionNode == m_sectionNode)
            m_stuckTime += dt;
        else
            m_stuckTime = 0.0f;
    }

    if (m_state == 0) {
        m_stateTime -= dt;
        if (m_stateTime < 0.0f) {
            m_state = 1;
            m_cutSceneState = 0;
        }
    } else if (m_stuckTime > MaxStuckTime) {
        m_control.m_axis[0] = 127;
        m_control.SetButton(1, 0);
        m_control.SetButton(4, 1);
        PinkMe();
        m_stuckTime = 0.0f;
    } else {
        DecideWhereToGo(dt);
    }

    if (m_weaponTime > 0.0f)
        m_weaponTime -= dt;
    else
        m_control.SetButton(8, 0);
    return 1;
}

// cMechAIObject::DecideWhereToGo(float)  (OG 0x00459ed0, 0x605) -- steer in the ground plane towards the racing line's
// averaged curve (state 1) or the stored direction. On the line the steering is pulled towards its middle; the
// pedals follow the distance from the line and the slowdown of the node. Lost for 1.5 s: state 7 (Recovering).
void cMechAIObject::DecideWhereToGo(float dt)
{
    cAISection::sAINode *node = 0;
    if (m_supervisor->m_i58 > 0 && m_section)
        node = &m_section->m_nodes[m_sectionNode];

    Vector dir;
    if (m_state == 1) {
        Vector heading;
        m_mobile->GetRotationMat()->GetColumn(2, heading);
        if (m_supervisor->m_i58 > 0 && m_section)
            m_supervisor->GetAverageCurve(&m_section, &m_sectionNode, *m_mobile->GetPosition(), m_lineDirection, dir,
                                          0, heading);
        else
            dir = m_steeringDirection;
    } else {
        dir = m_steeringDirection;
    }

    Vector axis;
    m_mobile->GetRotationMat()->GetColumn(2, axis);
    axis.y = 0.0f;
    dir.y = 0.0f;
    if (dir.GetLengthSquared() < 0.001f)
        dir = Vector(0.0f, 0.0f, 1.0f);
    if (axis.GetLengthSquared() < 0.001f)
        axis = Vector(0.0f, 0.0f, 1.0f);
    axis.Normalise();
    dir.Normalise();

    float alignment = axis.y * dir.y + axis.x * dir.x + axis.z * dir.z;
    if (alignment > 1.0f)
        alignment = 1.0f;
    if (alignment < -1.0f)
        alignment = -1.0f;
    float steer = (float)sqrt(1.0f - alignment);

    m_mobile->GetRotationMat()->GetColumn(0, axis);
    axis.y = 0.0f;
    if (axis.GetLengthSquared() < 0.001f)
        axis = Vector(1.0f, 0.0f, 0.0f);
    axis.Normalise();
    if (axis.y * dir.y + axis.x * dir.x + axis.z * dir.z < 0.0f)
        steer = -steer;

    if (m_state == 1 && node) {
        axis = node->pos;
        axis -= *m_mobile->GetPosition();
        axis.y = 0.0f;
        Vector tangent = node->dir;
        if (m_lineDirection == 0) {
            tangent.x = -tangent.x;
            tangent.z = -tangent.z;
        }
        Vector up(0.0f, 1.0f, 0.0f);
        Vector lateral;
        CrossProduct(lateral, up, tangent);
        lateral.Normalise();

        float offset = lateral.z * axis.z;
        offset += lateral.x * axis.x;
        offset += lateral.y * axis.y;
        float leftWidth = node->leftWidth;
        float rightWidth = node->rightWidth;
        float distance;
        if (offset >= 0.0f) {
            distance = offset;
            if (m_lineDirection) {
                offset /= leftWidth;
                float pull = LineSteerDamping;
                pull *= offset;
                steer += offset - pull;
            } else {
                offset /= rightWidth;
                float pull = LineSteerDamping;
                pull *= offset;
                steer += offset - pull;
            }
        } else {
            distance = -offset;
            offset = distance;
            if (m_lineDirection)
                offset /= rightWidth;
            else
                offset /= leftWidth;
            float pull = LineSteerDamping;
            pull *= offset;
            steer -= offset - pull;
        }

        if (distance < LineBrakeDistance && offset > LineBrakeOffset && m_speed > CornerCoastSpeed) {
            m_control.SetButton(2, 1);
            steer *= m_targetDist + 1.0f;
            m_stateTime += dt;
        } else if (offset > 1.0f) {
            m_control.SetButton(1, 0);
            steer *= m_targetDist + 1.0f;
            m_stateTime += dt;
        } else {
            m_control.SetButton(2, 0);
            m_control.SetButton(1, 1);
            m_control.SetButton(4, 0);
            m_stateTime = 0.0f;
        }

        if (node->slowdown > 0) {
            float corner = 1.0f - node->slowdown * 0.00125f;
            float coastSpeed = (MechMaxSpeed - CornerCoastSpeed) * corner + CornerCoastSpeed;
            float brakeSpeed = (MechMaxSpeed - AvoidBrakeSpeed) * corner + AvoidBrakeSpeed;
            if (m_speed > brakeSpeed)
                m_control.SetButton(2, 1);
            else if (m_speed > coastSpeed)
                m_control.SetButton(1, 0);
        }
        if (m_speed > m_speedThreshold)
            m_control.SetButton(1, 0);

        if (m_stateTime > MaxOffLineTime) {
            m_prevSection = m_section;
            m_prevSectionNode = m_sectionNode;
            m_supervisor->FindWhereIAm(&m_section, &m_sectionNode, *m_mobile->GetPosition());
            m_state = 7;
        }
    }

    float axisValue = steer;
    if (steer < -1.0f)
        axisValue = -1.0f;
    else if (steer > 1.0f)
        axisValue = 1.0f;
    m_control.m_axis[0] = (signed char)(axisValue * 127.0f);
}

// cMechAIObject::Recovering()  (OG 0x0045a4e0, 0x25f; PS2 0x00332640) -- steer back to the racing line. Close to the
// node the mech is following again; up to four widths away the aim is blended with the average curve.
void cMechAIObject::Recovering()
{
    if (m_supervisor->m_i58 > 0 && m_section) {
        float stuck = cMobilePhysics::DeltaTime * 0.2f;
        m_stuckTime += stuck;
        cAISection::sAINode *node = &m_section->m_nodes[m_sectionNode];
        m_steeringDirection = node->pos;
        Vector pos = *m_mobile->GetPosition();
        pos.y -= 4.0f;
        m_steeringDirection -= pos;
        if (m_steeringDirection.GetLengthSquared() < 0.001f)
            m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);
        float dist = m_steeringDirection.Normalise();
        float left = node->leftWidth;
        float right = node->rightWidth;
        float width = left < right ? node->leftWidth : node->rightWidth;
        if (dist < width) {
            m_state = 1;
            m_stuckTime = 0.0f;
        } else if (width * 4.0f > dist) {
            float t = (dist - width) / (width * 3.0f);
            const Matrix *m = m_mobile->GetRotationMat();
            Vector heading;
            float hx = m->m[2];
            heading.x = hx;
            float hy = m->m[5];
            heading.y = hy;
            float hz = m->m[8];
            heading.z = hz;
            Vector curve;
            m_supervisor->GetAverageCurve(&m_section, &m_sectionNode, *m_mobile->GetPosition(), m_lineDirection,
                                          curve, 0, heading);
            curve.x = (1.0f - t) * curve.x;
            curve.y = (1.0f - t) * curve.y;
            curve.z = (1.0f - t) * curve.z;
            m_steeringDirection.x = t * m_steeringDirection.x;
            m_steeringDirection.y = t * m_steeringDirection.y;
            m_steeringDirection.z = t * m_steeringDirection.z;
            m_steeringDirection += curve;
        }
    }
    m_control.SetButton(1, 1);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
}

// cMechAIObject::ExaminePerception()  (OG 0x0045a740, 0x172; PS2 ExaminePerception__13cMechAIObjectFv) -- same body as the Berg twin --
// when the driven mobile is a racer (type 3): bubble-sort the perceived targets by descending cosAngle,
// then walk them once per PerceptPriority class (checkpoints / obstacles), tracking each in turn and
// handing the first in-range one to its interaction; if none takes, restore the tracked percept.
void cMechAIObject::ExaminePerception()
{
    // Port: 6 is the body of a boss. Retail only has the 3 of a car, so nothing below ever runs.
    const int kind = (unsigned char)m_mobile->m_State.flags13_20;
    if ((kind == 3 || (kind == 6 && cGameManager::HasSmartBosses())) && m_numTargets != 0) {
        if (m_numTargets > 1) {
            int swapped;
            do {
                swapped = 0;
                for (int i = 0; i < m_numTargets - 1; i++) {
                    if (m_targets[i].m_cosAngle < m_targets[i + 1].m_cosAngle) {
                        sAITargetSlot tmp = m_targets[i + 1];
                        swapped = 1;
                        m_targets[i + 1] = m_targets[i];
                        m_targets[i] = tmp;
                    }
                }
            } while (swapped);
        }
        cAtomPhysics *saved = m_tracked;
        int done;
        int p = 0;
        do {
            done = 0;
            int i = 0;
            while (i < m_numTargets) {
                unsigned int objControl = m_targets[i].c->m_owner->m_State.GetWord();
                m_tracked = m_targets[i].c;
                char type = (char)(objControl >> 13);
                if (type == PerceptPriority[p]) {
                    switch (type) {
                    case 5:
                        if (m_targets[i].m_distance < m_perceptionRange / 2.0f)
                            done = DoCheckpointInteraction();
                        break;
                    case 0:
                        if (m_targets[i].m_distance < m_perceptionRange / 2.0f)
                            done = DoObstacleAvoid();
                        break;
                    default:
                        done = 0;
                        break;
                    }
                }
                if (done)
                    i = m_numTargets;
                else
                    i++;
            }
            if (done)
                p = 2;
            else
                p++;
        } while (p < 2);
        if (!done)
            m_tracked = saved;
    }
}

// cMechAIObject::DoObstacleAvoid()  (OG 0x0045a8c0, 0x2a8; PS2 0x00332b60) -- turn away from the tracked obstacle when
// the mobile is fast enough and would hit it within a second. Returns 1 when the move starts.
int cMechAIObject::DoObstacleAvoid()
{
    if (m_speed < AvoidMinSpeed)
        return 0;

    Vector target = *m_tracked->GetPosition();
    float radius = m_tracked->m_owner->m_occlRadius;
    float time = ApproxCollisionPredict(target, radius);
    if (time > 1.0f)
        return 0;

    float urgency = 1.0f - time;
    target = *m_tracked->GetPosition();
    target -= *m_mobile->GetPosition();

    Vector heading;
    m_mobile->GetRotationMat()->GetColumn(2, heading);

    Vector dir;
    if (m_state == 1 && m_supervisor->m_i58 > 0 && m_section)
        m_supervisor->GetAverageCurve(&m_section, &m_sectionNode, *m_mobile->GetPosition(), m_lineDirection, dir, 0,
                                      heading);
    else
        dir = heading;

    Vector up(0.0f, 1.0f, 0.0f);
    Vector side;
    CrossProduct(side, up, target);
    side.Normalise();
    float angle = (dir.x * side.x + dir.y * side.y + dir.z * side.z < 0.0f) ? -(AvoidTurnAngle * (PI * (1.0f / 180.0f)))
                                                                           : AvoidTurnAngle * (PI * (1.0f / 180.0f));
    float half = urgency / 2.0f;
    RotVectorAroundAnAxis(dir, up, angle * (0.5f + half), 0);

    m_steeringDirection = dir;
    m_state = 2;
    m_stateTime = AvoidTime;
    m_control.SetButton(1, 1);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
    if (m_speed > AvoidBrakeSpeed) {
        if (urgency > 0.5f)
            m_control.SetButton(1, 0);
        if (urgency > 0.8f)
            m_control.SetButton(2, 1);
    }
    return 1;
}

// cMechAIObject::DoCheckpointInteraction()  (OG 0x0045ab70, 0x2e4; PS2 0x00332f30) -- turn across the tracked checkpoint
// when the mobile and the checkpoint face each other. Returns 1 when the move starts.
int cMechAIObject::DoCheckpointInteraction()
{
    int started = 0;

    const Matrix *m = m_mobile->GetRotationMat();
    Vector heading;
    float hx = m->m[2];
    heading.x = hx;
    float hy = m->m[5];
    heading.y = hy;
    float hz = m->m[8];
    heading.z = hz;
    Vector target = *m_tracked->GetPosition();
    target -= *m_mobile->GetPosition();
    if (FindQuadrant(heading, target, Vector(0.0f, 1.0f, 0.0f)) == 0) {
        m = m_tracked->GetRotationMat();
        Vector facing;
        float fx = m->m[2];
        facing.x = fx;
        float fy = m->m[5];
        facing.y = fy;
        float fz = m->m[8];
        facing.z = fz;
        if (m_lineDirection) {
            facing.x = -facing.x;
            facing.y = -facing.y;
            facing.z = -facing.z;
        }
        Vector back;
        back.x = -target.x;
        back.y = -target.y;
        back.z = -target.z;
        if (FindQuadrant(facing, back, Vector(0.0f, 1.0f, 0.0f)) == 0) {
            Vector at = *m_tracked->GetPosition();
            float time = m_tracked->m_owner->m_occlRadius;
            time = ApproxCollisionPredict(at, time);
            if (time > 1.0f)
                time = 1.0f;
            else if (time < 0.8f)
                return 0;

            Vector up(0.0f, 1.0f, 0.0f);
            Vector side;
            CrossProduct(side, up, target);
            side.Normalise();
            float angle;
            if (heading.x * side.x + heading.y * side.y + heading.z * side.z >= 0.0f)
                angle = -90.0f * (PI * (1.0f / 180.0f));
            else
                angle = 90.0f * (PI * (1.0f / 180.0f));
            RotVectorAroundAnAxis(heading, up, angle * (time / 2.0f), 0);

            m_steeringDirection = heading;
            m_state = 2;
            m_stateTime = AvoidTime;
            m_control.SetButton(1, 1);
            m_control.SetButton(2, 0);
            m_control.SetButton(4, 0);
            if (time > 0.9f && m_speed > CheckpointCoastSpeed)
                m_control.SetButton(1, 0);
            started = 1;
        }
    }
    return started;
}

// cMechAIObject::PinkMe()  (OG 0x0045ae60, 0x1ff; PS2 PinkMe__13cMechAIObjectFv; slot 24; same body as the Berg twin) -- put the Mech
// back on the track: at the racer's own pose when one was recorded (+0x218), else in campaign mode on the
// current racing-line node (raised 10.0, facing along the line), else at the stored spawn pose (raised 2.0).
// Then stop it dead, enter state 1, end any cut-scene and release the drive buttons.
void cMechAIObject::PinkMe()
{
    Vector pos;
    Vector up(0.0f, 1.0f, 0.0f);
    Quaternion ori(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    if (m_i218 != 0) {
        pos = m_racerPosition;
        ori = m_racerOrientation;
    } else if (gTheGameManager.m_gameMode == 4 && m_supervisor->m_i58 > 0 && m_section != 0) {
        cAISection::sAINode *node = &m_section->m_nodes[m_sectionNode];
        pos = node->pos;
        pos.y += 10.0f;   // PS2 0x333330: node y + 10.0 (the spawn-pose branch below uses 2.0)
        Vector dir = node->dir;
        if (m_lineDirection == 0) {
            dir.x = -dir.x;
            dir.y = -dir.y;
            dir.z = -dir.z;
        }
        Vector zero(0.0f, 0.0f, 0.0f);
        ori.CreateLineOfSightOri(dir, zero, up, 0);
    } else {
        pos = m_spawnPos;
        pos.y += 2.0f;
        ori = m_spawnOri;
    }
    m_mobile->SetPosition(pos);
    m_mobile->SetOrientation(ori);
    m_mobile->ZeroKineticEnergy();
    m_state = 1;
    m_cutSceneState = 0;
    m_control.SetButton(1, 0);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
}
