// Car AI.cpp - cCarAIObject. PS2 twin Car AI.cpp / cCarAIObject. Backend base.

#include "CarAI.h"
#include <iterator>
#include "PortableMaths.h"
#include "AISystem.h"   // cAISupervisor::FindWhereIAm (cross-TU call target)
#include "Maths.h"      // Vector, Quaternion::CreateLineOfSightOri
#include "Random.h"     // cRandomWrapper::GetRandomWrapper (UseNemesis inlines its LCG)
#include "WeaponNemesis.h"   // cWeaponNemesis::m_ReleaseTime @0x00533838 (its compiland header, rule 9)
#include "MobilePhysics.h"   // cAtomPhysics::m_owner in the UseStealth target-state walk
#include "LegoCar.h"    // cLegoCar -- the driven mobile (racer back-link @+0x1bc, MrHatesHatesYouAll)
#include "LegoRacer.h"
#include "LegoWeapon.h" // cLegoWeapon::m_kind (DoRageUsage)
#include "RaceData.h"
#include "Minifigs.h"    // cLegoSkeleton::m_minifig -> cLegoMiniFig::racer (PinkMe)
#include "Camera.h"      // cCamera::m_velSuppress (PinkMe)
#include <math.h>
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

// Tuning values in the order of the retail .rdata (0x0053205c .. 0x005320cf). Names [inferred].
static const float PathOffsetRate = 0.05f;   // 0x0053205c
static const float PathSteerScale = 0.6f;      // 0x00532060
static const float EdgeBrakeDistance = 10.0f;  // 0x00532064
static const float MaxPathOffset = 0.9f;   // 0x00532068
static const float AvoidTurnAngle = 50.0f;   // 0x0053206c  degrees [name inferred]
static const float SidePathOffset = 0.3f;   // 0x00532070
static const float PathSpreadTime = 1.5f;   // 0x00532074
static const float AvoidSteerTime = 0.21f;   // 0x00532078 [name inferred]
static const float g_four53207c = 4.0f;   // 0x0053207c
static const float g_pt6_532080 = 0.6f;   // 0x00532080
static const float g_one532084 = 1.0f;   // 0x00532084
static const float g_ten532088 = 10.0f;   // 0x00532088
static const float StartRageLimit = 10.0f;   // 0x0053208c
static const float DefaultCoastSpeed = 20.0f;   // 0x00532090
static const float DefaultBrakeSpeed = 35.0f;   // 0x00532094
static const float WorldOneCoastSpeed = 15.0f;  // 0x00532098
static const float WorldOneBrakeSpeed = 25.0f;  // 0x0053209c
static const float MaxCornerSpeed = 60.0f;      // 0x005320a0
static const float FastClosingSpeed = 26.0f;   // 0x005320a4
static const float SlowClosingSpeed = 10.0f;   // 0x005320a8
static const float LaneBlockDistance = 6.0f;   // 0x005320ac
static const float WeaponRetryTime = 0.1f;   // 0x005320b4
static const int PerceptPriority[6] = { 2, 5, 3, 4, 6, 0 };   // 0x005320b8

// The square of how close another racer must be to block a lane change.
float g_aiPerceptRangeSq56f7c8 = LaneBlockDistance * LaneBlockDistance;   // 0x0056f7c8

// A target counts as straight ahead within 20 degrees.
static const float PickupMaxDotP = (float)Cos(20.0f * (PI * (1.0f / 180.0f)));   // 0x0056f7dc

// The object-registry entry of cCarAIObject; pCarAIObj points here.
cRegisterCarAIObject RegisterCarAIObject;   // 0x0056f7e0 [inferred name]
cClassRegistration *pCarAIObj = &RegisterCarAIObject;   // 0x00543590
// Local externs rather than IntConstants.h / WeaponNemesis.h: a same-name/same-type declaration
// mangles identically, so it costs no symbol and avoids a header that redefines placement new here.

// cCarAIObject::InitialiseObject (OG 0x00455d60): initialise the engine object, then reset this AI.
void cCarAIObject::InitialiseObject()
{
    cObject::InitialiseObject();
    ResetObject();
}


// AI tuning globals (PC reads these; the PS2 build folds them into the literal `x + 0.75`). [inferred names]
#include "BuilderCommon.h"   // g_one52f2d0 @0x0052f2d0 (same float; DAT_ was a dup)
#include "RaceControl.h"   // cRaceManager @0x00554474 -- CarAI called it a "session object
                          // pointer (state @+0x58)", which is cRaceManager's own +0x58 state.

#include "String24.h"   // the attested first parameter type
#include "WeaponsManager.h"   // cWeaponsManager + g_weaponsManager @0x005544a4
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "LegoObjectMessages.h"   // LRMSG_* message-name globals


int cCarAIObject::RefCount; // 0x0056f818; PS2 LR2.MAP names cCarAIObject::RefCount

// cRegisterCarAIObject::MakeGameObj(int, void*)  (OG 0x00455c70, 0x25 bytes) — allocate a cCarAIObject (0x32c
// = its GetObjectSize) and construct from init data; null on alloc fail. Correlated to PS2 by unique size 0x32c.
void *cRegisterCarAIObject::MakeGameObj(int /*version*/, void *initData)
{
    return new cCarAIObject(*(sInitCObject *)initData);
}

// cCarAIObject::cCarAIObject(sInitCObject&) (PC 0x00455ca0, 0x40 bytes). The shared AI bases forward
// the category and descriptor to cObject; the constructor then clears its controller state and records
// the next per-class instance index.
cCarAIObject::cCarAIObject(sInitCObject &init)
    : cLegoAIObject(9, &init)
{
    ++RefCount;
    m_instanceIndex = RefCount;
    m_i2bc = 0;   // the port: unset in retail
}

// cCarAIObject::IsTrackAIIsCrapAt()  (OG 0x00458680, 0x2b bytes; PS2 0x27fc30) -- static; true only when the
// story session (the pointer @0x53e3c0) reports mode +8==6, sub-mode +0xc in {2,4}, and stage +0x10==5.
// Body-confirmed == PS2 cCarAIObject::IsTrackAIIsCrapAt (PS2 reads the object gp-relative; PC via the pointer).
int cCarAIObject::IsTrackAIIsCrapAt()
{
    sRaceData *g = RaceData();
    if (g->m_gameMode != 6)
        return 0;
    if (g->m_world != 2 && g->m_world != 4)
        return 0;
    return g->m_track == 5;
}

// cCarAIObject::UseCorkscrew(int)  (OG 0x00458fe0, 0x56 bytes; PS2 0x280960) -- fire the standard projectile
// bookkeeping, then (when `use` set and the corkscrew flag bit 8 clear) if the AI is far enough ahead of its
// target (scaled distance + lead < limit) latch flag bit 8 and store 1.0f at +0x2e4. Body-confirmed == PS2.
// FLOOR (REIMPLEMENTED, no golden): 87.5% skeleton, 100% control-flow, FP correct. Residual is a reg-alloc
// artifact -- the OG hoists the mask 8 into CL (survives the `fnstsw ax` clobber) and reloads the flag byte into
// AL; no source shape or backend (base/sp5/rtm/pack) reproduces the cross-block constant-in-register hoist.
void cCarAIObject::UseCorkscrew(int use)
{
    StandardProjectileUsage();
    if (use != 0 && m_control.GetDrivingButton(DRIVE_USE_WEAPON) == 0) {
        float ahead = g_one532084 * m_targetDist;
        float margin = g_one532084 * 0.75f;
        if (ahead + margin < m_aheadDist) {
            m_control.SetButton(8, 1);
            m_weaponTimer = 1.0f;
        }
    }
}

// cCarAIObject::SwitchingToAIControl()  (OG 0x00458cf0, 0x7d bytes; PS2 0x280500) -- when the AI supervisor
// (@+0x60) has registered sections and a current section (@+0x68) exists, snapshot the section/index into
// +0x270/+0x274, re-localise via cAISupervisor::FindWhereIAm using the mobile's perception position, then
// reset the AI-control latches (+0x2c8/+0x2b0 = 1, +0x26c = 0) and zero the +0x74..+0x1f4 path buffer.
// Body-confirmed == PS2 SwitchingToAIControl (PC vtable/slot offsets differ from PS2; PC wins).
void cCarAIObject::SwitchingToAIControl()
{
    if (0 < m_supervisor->m_i58 && m_section != 0) {
        m_prevSection = m_section;
        m_prevSectionNode = m_sectionNode;
        m_supervisor->FindWhereIAm(&m_section, &m_sectionNode, *m_mobile->GetPosition());
    }
    m_state = 1;
    m_forwards = 1;
    m_cutSceneState = 0;
    for (sAITargetSlot *p = m_targets; p != &m_targets[32]; p++) {
        p->m_distance = 0.0f;
        p->m_cosAngle = 0.0f;
        p->c = 0;
    }
    m_numTargets = 0;
}

// cCarAIObject::MrHatesHatesYouAll()  (OG 0x00459460, 0x8d bytes; PS2 0x280f30) -- when the mobile's state
// bitfield (@+8, bits [13..] == 3) marks the "nemesis" case, emit two debug messages, then decay the rage
// timer (@+0x320) by 0.05 and clamp it up to 1.0 (also clearing @+0x31c). Body-confirmed == PS2.
void cCarAIObject::MrHatesHatesYouAll()
{
    // The driven mobile is the AI's cLegoCar (racer back-link @+0x1bc); the type test reads the cObject
    // control word's bits 13.. (object category 3).
    cLegoCar *mobile = (cLegoCar *)m_mobile;
    if ((unsigned char)mobile->m_State.flags13_20 == 3) {
        sRacerDemandsWeapon packet;
        packet.racer = mobile->racer;
        packet.weapon = 8;
        gTheGameManager.m_weaponsMgr->ProcessMessage(LRMSG_PlayerDemandsWeapon, &packet);
        gTheGameManager.m_weaponsMgr->ProcessMessage(LRMSG_PlayerFiresWeapon,
                            ((cLegoCar *)m_mobile)->racer);
    }
    float x = m_rageLimit - 0.05f;
    m_rageBits = 0;
    m_rageLimit = x;
    if (x < 1.0f)
        m_rageLimitBits = 0x3f800000;
}

// cCarAIObject::UseStealth(int)  (OG 0x00459040, 0x70 bytes; PS2 0x2809f0) -- when `use` is clear just latch
// the stealth flag (bit 8) + store the stealth power (@+0x2e4). Otherwise scan the current section list
// (@+0x1f4 count, elements @+0x74 stride 0xc) and, on the first entry whose state bitfield ((.+8 >> 0xd) & 0xff)
// is 3 or 4, latch + store and break out. Body-confirmed == PS2. The button goes through cControlData::SetButton
// (the inline is what makes the OG re-read +0x1f4 in the found branch).
void cCarAIObject::UseStealth(int use)
{
    if (use == 0) {
        m_control.SetButton(8, 1);
        SetWeaponTimer(WeaponRetryTime);
        return;
    }
    for (int i = 0; i < m_numTargets; i++) {
        unsigned int v = (unsigned char)m_targets[i].c->m_owner->m_State.flags13_20;
        if (v == 3 || v == 4) {
            m_control.SetButton(8, 1);
            SetWeaponTimer(WeaponRetryTime);
            i = m_numTargets;
        }
    }
}

// cCarAIObject::UpdateLockedState()  (OG 0x00458d70, 0x4d bytes; PS2 0x2805b0) -- while the AI is in a locked
// path-follow state (@+0x2c8 == 1 or 3), scan the section list (@+0x74 stride 0xc) for the target section
// (@+0x284); if it is NOT present, drop back to state 1 and clear @+0x26c. Body-confirmed == PS2.
void cCarAIObject::UpdateLockedState()
{
    int notFound = 1;
    int n;
    if ((m_state == 1 || m_state == 3) && (n = m_numTargets - 1) > 0) {
        cAtomPhysics *target = m_tracked;
        sAITargetSlot *p = m_targets;
        do {
            if (p->c == target)
                notFound = 0;
            p++;
            n = n - 1;
        } while (n != 0);
        if (notFound == 0) {
            m_cutSceneState = 0;
            m_state = 1;
        }
    }
}

#define MIN(a, b)   (((a) < (b)) ? (a) : (b))   // [inferred], as in FlameTrail.cpp: retail reads the smaller width again

// cCarAIObject::Recovering()  (OG 0x00457430, 0x231 bytes; PS2 Recovering__12cCarAIObjectFv 0x0027e370) --
// steer back onto the racing line: aim at the current node, and once inside the node's narrower half-width
// drop back to following (state 1). Between one and four widths out, blend the aim toward the supervisor's
// average curve, fully curve-ward at the edge of the node. Accelerate, no brake or reverse.
// Same node/aim shape as cBonusAIObject::Recovering (BonusgameAI.cpp).
void cCarAIObject::Recovering()
{
    m_stuckTimer += cMobilePhysics::DeltaTime * 0.3f;
    if (m_supervisor->m_i58 > 0 && m_section != 0) {
        cAISection::sAINode *node = &m_section->m_nodes[m_sectionNode];
        m_steeringDirection = node->pos;
        m_steeringDirection -= *m_mobile->GetPosition();
        if (m_steeringDirection.GetLengthSquared() < 0.001f)
            m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);
        float dist = m_steeringDirection.Normalise();
        float width = MIN(node->leftWidth, node->rightWidth);
        if (dist < width) {
            m_state = 1;
            m_stuckTimer = 0.0f;
        } else if (width * 4.0f > dist) {
            float t = (dist - width) / (width * 3.0f);
            const Matrix *m = m_mobile->GetRotationMat();
            Vector heading;
            m->GetColumn(2, heading);
            Vector curve;
            m_supervisor->GetAverageCurve(&m_section, &m_sectionNode, *m_mobile->GetPosition(), m_forwards,
                                          curve, 0, heading);
            curve *= 1.0f - t;
            m_steeringDirection *= t;
            m_steeringDirection += curve;
        }
    }
    m_control.SetButton(1, 1);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
}

// cCarAIObject::DoMoveToPoint(float)  (OG 0x004595c0, 0x1f0 bytes; PS2 DoMoveToPoint__12cCarAIObjectFf 0x00281100)
// -- drive to the cut-scene point: the pulled-back target while a cut scene runs (speed limits 17/12), the
// `from` point otherwise (12/7). Aim flat at it, accelerate, swerve around anything perceived ahead and
// nearer than the point, brake above the upper limit and coast above the lower one. Arriving ends the cut
// scene, or (outside one) stops the car and reports the target reached.
void cCarAIObject::DoMoveToPoint(float)
{
    float brakeSpeed, coastSpeed;
    if (m_cutSceneActive) {
        m_steeringDirection = m_cutSceneTarget;
        coastSpeed = 12.0f;
        brakeSpeed = 17.0f;
    } else {
        m_steeringDirection = m_cutSceneFrom;
        coastSpeed = 7.0f;
        brakeSpeed = 12.0f;
    }
    Vector pos = *m_mobile->GetPosition();
    m_steeringDirection -= Vector(pos.x, 0.0f, pos.z);
    if (m_steeringDirection.GetLengthSquared() < 0.001f)
        m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);
    float dist = m_steeringDirection.Normalise();
    m_control.SetButton(1, 1);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
    for (int i = 0; i < m_numTargets; i++) {
        if (m_targets[i].m_cosAngle > PickupMaxDotP && m_targets[i].m_distance < dist) {
            m_tracked = m_targets[i].c;
            DoObstacleAvoid();
        }
    }
    if (m_speed > brakeSpeed)
        m_control.SetButton(2, 1);
    else if (m_speed > coastSpeed)
        m_control.SetButton(1, 0);
    if (m_cutSceneActive) {
        if (dist < 8.0f)
            m_cutSceneActive = 0;
    } else if (dist < 4.0f) {
        m_control.SetButton(2, 1);
        m_reachedTarget = 1;
    }
}

// cCarAIObject::IAmStuckHelpMe()  (OG 0x00458540, 0x131 bytes; PS2 0x27fae0) -- in campaign mode (global
// @0x554450 == 4) with a valid supervisor/section and the session state (@0x554474 +0x58) in [2,6], teleport
// the car onto the current section node: copy its position (@+0x1fc, raised 2.0 in Y), build a line-of-sight
// orientation from the node's direction (negated when @+0x2b0 clear) into the quaternion @+0x208, flag the
// snap (@+0x318), issue the "start following" virtual (slot 24), and lock state (@+0x2c8=1, @+0x2d8=0).
// Body-confirmed == PS2.
void cCarAIObject::IAmStuckHelpMe()
{
    int a = gTheGameManager.m_raceMgr->m_state;
    if (gTheGameManager.m_gameMode == 4 && 0 < m_supervisor->m_i58 &&
        m_section != 0 && a >= 2 && a <= 6) {
        cAISection::sAINode *node = &m_section->m_nodes[m_sectionNode];
        m_spawnPos = node->pos;
        float y = m_spawnPos.y;
        m_spawnPos.y = y + 2.0f;
        Vector dir = node->dir;
        if (m_forwards == 0) {
            dir.x = -dir.x;
            dir.y = -dir.y;
            dir.z = -dir.z;
        }
        Vector up(0.0f, 1.0f, 0.0f);
        Vector zero(0.0f, 0.0f, 0.0f);
        m_spawnOri.CreateLineOfSightOri(dir, zero, up, 0);
        m_snapped = 1;
        PinkMe();
        m_state = 1;
        m_stuckTimerBits = 0;
    }
}

// cCarAIObject::EndCutScene()  (OG 0x00455cf0, 0x15 bytes; PS2 `EndCutScene__12cCarAIObjectFv` 0x281400,
// 16B; vtable slot 6 at 0x005321e8) -- leave the cut-scene: set +0x2c8 and clear the shared cut-scene
// sub-state +0x26c.
//
// **THIS IS NOT A DUPLICATE OF cLegoAIObject::EndCutScene 0x004534b0 BELOW.** The two are the same shape
// and the same 0x15 bytes, which is exactly why the distinction has to be stated: this one stores to
// **+0x2c8**, the other to **+0x260**, and both clear +0x26c. They are two separate PS2 symbols at two
// separate addresses (0x281400 vs 0x281490) on two different classes, so this is a genuine sibling pair,
// NOT an ICF alias.
//
// ANCHOR: PS2 address order is 1:1 with the PC here -- GetObjectSize (0x2813f0 / 0x00455ce0) ->
// EndCutScene (0x281400 / 0x00455cf0) -> HasAIReachedTarget (0x281410 / 0x00455d10). Containment holds
// too: both rowed neighbours are src/ai/CarAI.cpp.
//
// EXTENT: NO leading filler (GetObjectSize ends exactly at 0x00455cf0); ends `c3` at +0x14; 11 bytes of
// 0x90 follow before HasAIReachedTarget at 0x00455d10.
void cCarAIObject::EndCutScene()
{
    m_state = 1;
    m_cutSceneState = 0;
}

// cLegoAIObject::EndCutScene()  (OG 0x004534b0, 0x15 bytes; PS2 0x00281490) — leave the AI cut-scene: mark it
// finished (+0x260 = 1) and clear the cut-scene sub-state (+0x26c = 0).
void cLegoAIObject::EndCutScene()
{
    m_cutSceneDone = 1;
    m_cutSceneState = 0;
}

// cLegoAIObject::HasAIReachedTarget()  (OG 0x00455d10, 0x7 bytes; PS2 0x002814a0) — return the "AI reached its
// target" flag stored @+0x2a4.
int cLegoAIObject::HasAIReachedTarget()
{
    return m_reachedTarget;
}

// cCarAIObject::BeginCutScene(Vector &, Vector &)  (OG 0x004594f0, 0xcf bytes; PS2 0x00281000) -- latch the
// cut-scene start (y flattened), pull the target back 15 units along the normalised heading `to`
// (y by one unit), enter state 9. Component-wise statements as in the PS2 twin.
void cCarAIObject::BeginCutScene(Vector &from, Vector &to)
{
    Vector dir = to;
    m_cutSceneTarget = from;
    m_cutSceneFrom = m_cutSceneTarget;
    m_cutSceneTarget.y = 0.0f;
    m_cutSceneFrom.y = 0.0f;
    dir.Normalise();
    dir.x = dir.x * 15.0f;
    dir.z = dir.z * 15.0f;
    m_cutSceneTarget -= dir;
    m_cutSceneActive = 1;
    m_cutSceneState = 1;
    m_state = 9;
    m_reachedTarget = 0;
}

// cCarAIObject::StandardProjectileUsage()  (OG 0x00459180, 0x2de bytes; PS2 0x00280b80) -- the plain
// projectile rule: collect every other live racer that FindQuadrant puts in quadrant 0 of this car's
// frame, then fire if any of them lies within PickupMaxDotP of the flattened heading.
void cCarAIObject::StandardProjectileUsage()
{
    int numTargets = 0;
    Vector to;
    Vector dir;
    m_mobile->GetRotationMat()->GetColumn(2, dir);
    Vector up;
    m_mobile->GetRotationMat()->GetColumn(1, up);
    cGeneralMobile *targets[MOST_RACERS];
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        cGeneralMobile *mob = gpRaceData->m_racers[i]->m_mobile;
        Vector at = *mob->GetPosition();
        int q = FindQuadrant(dir, at, up);
        cLegoRacer *racer = gpRaceData->m_racers[i];
        int live = 1;
        if (racer->m_i64 != 4 && racer->m_i64 != 2)
            live = racer->m_i80;
        if (q == 0 && mob != m_mobile && live != 0) {
            targets[numTargets++] = mob;
        }
    }
    if (numTargets != 0) {
        m_mobile->GetRotationMat()->GetColumn(2, dir);
        dir.y = 0.0f;
        if (dir.GetLengthSquared() < 0.001f)
            dir = Vector(0.0f, 0.0f, 1.0f);
        else
            dir.Normalise();
        for (int j = 0; j < numTargets; j++) {
            to = *targets[j]->GetPosition();
            to -= *m_mobile->GetPosition();
            if (to.GetLengthSquared() < 0.001f)
                to = Vector(0.0f, 0.0f, 1.0f);
            else
                to.Normalise();
            float dot = to.Dot(dir);
            if (dot > 1.0f)
                dot = 1.0f;
            else if (dot < -1.0f)
                dot = -1.0f;
            if (dot > PickupMaxDotP) {
                m_control.SetButton(8, 1);
                SetWeaponTimer(WeaponRetryTime);
                return;
            }
        }
    }
}
// cCarAIObject::DoWeaponUsage(cLegoWeapon *)  (OG 0x00458dc0, 0x78 bytes; PS2 0x00280620) -- when no weapon
// use is pending (bit 3 of the button byte), dispatch on the held weapon's kind; the Use* helpers get
// `m_skill > 0.6f`. Switch shape and case order from the PS2 twin.
void cCarAIObject::DoWeaponUsage(cLegoWeapon *weapon)
{
    if (m_control.GetDrivingButton(DRIVE_USE_WEAPON) == 0) {
        int skilled = m_skill > 0.6f;
        switch (weapon->m_kind) {
        case 1:
            UseNemesis(skilled);
            return;
        case 2:
            UseShockwave(skilled);
            break;
        case 3:
            UseBloodhound(skilled);
            break;
        case 4:
            UseCorkscrew(skilled);
            break;
        case 5:
            UseSlizer(skilled);
            break;
        case 6:
            UseThunderball(skilled);
            break;
        case 7:
            UseStealth(skilled);
            break;
        }
    }
}

// cCarAIObject::UseSlizer(int)  (OG 0x00458e60, 8 bytes; PS2 UseSlizer__12cCarAIObjectFi) -- the plain
// projectile rule.
void cCarAIObject::UseSlizer(int /*use*/)
{
    StandardProjectileUsage();
}

// cCarAIObject::UseShockwave(int)  (OG 0x00459160, 0x16 bytes; PS2 UseShockwave__12cCarAIObjectFi) -- fire at
// once: same body as UseBloodhound.
void cCarAIObject::UseShockwave(int /*use*/)
{
    m_control.m_buttons[1] |= 8;
    SetWeaponTimer(WeaponRetryTime);
}

// cCarAIObject::UseBloodhound(int use)  (OG 0x00458fc0, 0x16 bytes; PS2 0x00280940) — flag the bloodhound weapon
// as in-use (state bit @+0x5d |= 8) and arm its 0.1s usage timer (@+0x2e4). The `use` arg is unused.
void cCarAIObject::UseBloodhound(int /*use*/)
{
    m_control.m_buttons[1] |= 8;
    SetWeaponTimer(WeaponRetryTime);
}

// [inferred] name and inline form: the a0-stream sibling of the MAP-attested cRandomWrapper::GetNonCriticalRandFloat
// (Random.h). PS2 0x280350 shows the same inlined draw, 0 when the stream is disabled.
static inline float GetCriticalRandFloat(cRandomWrapper *random)
{
    if (random->m_randomEnabled == 0)
        return 0.0f;
    cRandqfloat &r = random->a0;
    r.m_state = r.m_mult * r.m_state + r.m_inc;
    union { unsigned int bits; float value; } result;
    result.bits = (r.m_mask & r.m_state) | r.m_biasBits;
    return result.value - 1.0f;
}

// cCarAIObject::UseNemesis(int)  (OG 0x004590b0, 0xa2 bytes; PS2 0x280aa0 UseNemesis__12cCarAIObjectFi)
// Arm the nemesis weapon when the AI holds one (+0x308): set bit 3 of the flag byte @+0x5d, then schedule
// the release time into +0x2e4. With `fire` clear that is a flat 0.1f; otherwise it is
// (m_ReleaseTime - 1.0f) + v*4.0f, where v is a random value in [-range, +range] and range = 1.0f - (+0x24c).
// The PS2 twin calls cRandqfloat::rand for the draw; the PC expands it.
// The OG loads 0x00533838 = cWeaponNemesis::m_ReleaseTime (6.0), as the PS2 twin says (mapping in WeaponNemesis.h).
void cCarAIObject::UseNemesis(int fire)
{
    if (m_heldWeapon != 0) {
        m_control.SetButton(1 << DRIVE_USE_WEAPON, 1);
        if (fire == 0) {
            SetWeaponTimer(WeaponRetryTime);
            return;
        }
        float range = 1.0f - m_skill;
        cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
        float delay = random->GetCriticalRandFloat(-range, range) * 4.0f;
        m_weaponTimer = cWeaponNemesis::m_ReleaseTime - 1.0f + delay;
    }
}
#include "WeaponsManager.h"   // cWeaponsManager::DoesRacerHaveAWeapon + g_weaponsManager @0x005544a4

// cCarAIObject::DoRageUsage()  (OG 0x00458be0, 0x108; PS2 DoRageUsage__12cCarAIObjectFv 0x280350)
// -- body-confirmed. Two independent decisions per frame, both writing bits of the AI intent byte @+0x5d.
//
// FIRST: if this racer is holding a weapon that has reached state 4 AND the "fire it" bit (8) is already
// set, roll a random unit value and CLEAR the bit when it comes in under 0.2 -- i.e. a one-in-five chance
// each frame of changing its mind about firing. The RNG's enable flag (+0x48) short-circuits to 0.0, which
// is below the threshold, so a disabled RNG always clears.
//
// SECOND: a hysteresis latch at +0x2bc on whether to rage. It arms when the ahead-distance (+0x2e0) exceeds
// half a unit plus the target distance (+0x244) AND half the AI skill (+0x24c) is below the racer's rage
// value (+0x190); it disarms only once the ahead-distance falls below 1.0. The latch then drives bit 0x10.
//
// NOTE the threshold global g_one532084 is 1.0f, so PS2 folds it out entirely (its decompile shows a bare
// `+ 0.5` and `< 1.0`). The PC build keeps both multiplications, which is what tells us the source names the
// constant rather than writing literals.
void cCarAIObject::DoRageUsage()
{
    cLegoRacer *racer = ((cLegoCar *)m_mobile)->racer;
    cLegoWeapon *w = gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon(racer);
    if (w != 0 && w->m_kind == 4 && m_control.GetDrivingButton(DRIVE_USE_WEAPON) != 0) {
        float value = GetCriticalRandFloat(cRandomWrapper::GetRandomWrapper());
        if (value < 0.2f)
            m_control.SetButton(1 << DRIVE_USE_WEAPON, 0);
    }
    if (m_i2bc != 0) {
        if (m_aheadDist < g_one532084)
            m_i2bc = 0;
    } else {
        float ahead = g_one532084 * m_targetDist;
        float margin = g_one532084 * 0.5f;
        if (ahead + margin < m_aheadDist) {
            float rage = ((cLegoCar *)m_mobile)->racer->m_rage;
            if (rage > m_skill * 0.5f)
                m_i2bc = 1;
        }
    }
    if (m_i2bc != 0) {
        m_control.SetButton(1 << DRIVE_FLAG4, 1);
        return;
    }
    m_control.SetButton(1 << DRIVE_FLAG4, 0);
}

// cCarAIObject::UseThunderball(int)  (OG 0x00458e70, 0x14d; PS2 UseThunderball__12cCarAIObjectFi 0x280710)
// -- body-confirmed. Decide whether to fire the thunderball, and when.
//
// Scores the perception list (base +0x74, stride 0xc, count +0x1f4): every entry whose target carries type
// 3 in the 8-bit field at bit 13 of its flags word contributes 10 if it is nearer than 4096 and 5 if it is
// further. Firing is worthwhile when that score, scaled by 1/70, beats a quarter of the sum of +0x240 and
// +0x250.
//
// On a yes it sets the fire bit (8) at +0x5d and schedules the release into +0x2e4: normally a flat 0.1s,
// but when `allowRandomDelay` is set there is a 70% chance (random >= 0.3) of a randomised 1.0-2.0s delay
// instead -- TWO separate RNG draws, the first choosing whether to delay and the second sizing it.
void cCarAIObject::UseThunderball(int allowRandomDelay)
{
    float nearCount = 0.0f;
    float farCount = 0.0f;
    for (int i = 0; i < m_numTargets; i++) {
        if ((unsigned char)m_targets[i].c->m_owner->m_State.flags13_20 == 3) {
            if (m_targets[i].m_distance < 4096.0f)
                nearCount += 1.0f;
            else
                farCount += 1.0f;
        }
    }

    float threat = (farCount * 5.0f + nearCount * 10.0f) / 70.0f;
    float b = m_f250 / 4.0f;
    float a = m_f240 / 4.0f;
    if (threat > a + b) {
        m_control.SetButton(1 << DRIVE_USE_WEAPON, 1);
        if (allowRandomDelay != 0 && cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat() >= 0.3f) {
            SetWeaponTimer(cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat() + 1.0f);
            return;
        }
        SetWeaponTimer(WeaponRetryTime);
    }
}

struct cRaceManager;                // full def: RaceControl.h
// g_raceMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
                                    // declaration, so this mangles identically and adds no symbol.

// cCarAIObject::CheckpointTest(float)  (OG 0x00458a70, 0x166; PS2 CheckpointTest__12cCarAIObjectFf 0x280170)
// -- body-confirmed. Decide, with hysteresis, whether this AI thinks it is heading the WRONG way round.
//
// Bails unless the supervisor (+0x60) has sections (+0x58 > 0), this racer has a current section (+0x68),
// and the race manager owns a checkpoint set (+0x64). It then linear-searches that set (records at +0x140,
// stride 0x44, count +0x138) for the entry belonging to this racer's mobile (+0x58).
//
// A checkpoint whose reached-count (+0x30) is short of its required count (+0x2c) forces the "wrong way"
// flag at +0x2b0 straight to 1. Otherwise, if the checkpoint names a target object (+0x14), it locates that
// object's world position on the racing line via FindWhereIAm and asks IsPointInFront whether it lies ahead
// in the direction the AI currently believes in.
//
// THE HYSTERESIS: the timer at +0x2d0 accumulates only while the belief and the test DISAGREE -- i.e. it is
// zeroed whenever (wrongWay == 0) matches (inFront == 0), and advanced otherwise. Once the disagreement has
// persisted past 1.5s the belief is INVERTED and the timer reset. Note the flag is read into a local BEFORE
// the branch and that local is what the final inversion uses.
void cCarAIObject::CheckpointTest(float dt)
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
                m_forwards = 1;
            } else if (info->m_nextCheckPoint != 0) {
                cAISection *fsec = sec;
                int idx = m_sectionNode;
                cCheckPoint *cp = cps->m_checkPoints[info->m_nextCheckPoint - 1];
                Vector at = *cp->GetPosition();
                m_supervisor->FindWhereIAm(&fsec, &idx, at);
                int inFront = m_supervisor->IsPointInFront(m_section, m_sectionNode, fsec, idx, m_forwards, 0);
                if ((m_forwards == 0 || inFront != 0) && (m_forwards != 0 || inFront == 0))
                    m_i2d0 = 0;
                else
                    m_f2d0 = m_f2d0 + dt;
                if (m_f2d0 > PathSpreadTime) {
                    m_forwards = (m_forwards == 0);
                    m_i2d0 = 0;
                }
            }
        }
    }
}


// cCarAIObject::UpdateDesiredPathOffset()  (OG 0x00457260, 0x1cd; PS2
// UpdateDesiredPathOffset__12cCarAIObjectFv 0x27e0d0) -- body-confirmed. Ease the actual lateral path
// offset (+0x310) toward the desired one (+0x314), unless doing so would steer into a nearby car.
//
// The desired offset is first clamped to +/-0.9. The easing is SKIPPED entirely when the gap between
// desired and actual is inside +/-0.05 -- and note the two bounds are separate pooled constants, not one
// value negated.
//
// Otherwise it takes the mobile's orientation basis (rows 2 and 1 of the matrix at slot 6 -- the right and
// forward vectors, read as three strided dwords each) and scans the perception list for cars (type 3 in the
// 8-bit field at bit 13) closer than the squared cutoff. For each, it classifies the relative position into
// a quadrant via cAIObject::FindQuadrant and BAILS -- leaving the offset untouched this frame -- if the car
// sits in the quadrant we would be steering toward: quadrant 1 when moving right (desired >= actual),
// quadrant 3 when moving left.
void cCarAIObject::UpdateDesiredPathOffset()
{
    int blocked = 0;

    if (m_desiredPathOffset > MaxPathOffset)
        m_desiredPathOffset = MaxPathOffset;
    else if (m_desiredPathOffset < -MaxPathOffset)
        m_desiredPathOffset = -MaxPathOffset;

    float diff = m_desiredPathOffset - m_pathOffset;
    if (diff > 0.05f || diff < -0.05f) {
        int left = m_desiredPathOffset < m_pathOffset;

        Vector right;
        m_mobile->GetRotationMat()->GetColumn(2, right);
        Vector up;
        m_mobile->GetRotationMat()->GetColumn(1, up);

        for (int i = 0; i < m_numTargets && !blocked; i++) {
            if ((unsigned char)m_targets[i].c->m_owner->m_State.flags13_20 == 3 &&
                m_targets[i].m_distance < g_aiPerceptRangeSq56f7c8) {
                Vector at = *m_targets[i].c->GetPosition();
                at -= *m_mobile->GetPosition();
                int quadrant = FindQuadrant(right, at, up);
                if ((left && quadrant == 3) || (!left && quadrant == 1))
                    blocked = 1;
            }
        }
    }
    if (!blocked)
        m_pathOffset -= (m_pathOffset - m_desiredPathOffset) * PathOffsetRate;
}

// cCarAIObject::DoCheckpointInteraction()  (OG 0x00458160, 0x1d9; PS2
// DoCheckpointInteraction__12cCarAIObjectFv 0x27f570) -- body-confirmed. Decide whether to commit to the
// checkpoint currently tracked at +0x284. Returns 1 on commit, 0 otherwise.
//
// TWO quadrant gates, each of which must come back 0 (dead ahead):
//   1. Is the checkpoint ahead of US? Takes our own basis (rows 2 and 1 of the mobile's matrix, read as
//      strided dwords) and the vector from us to it.
//   2. Are WE ahead of IT? Takes the CHECKPOINT's basis the same way -- negated when the wrong-way flag
//      (+0x2b0) is set, so a reversed racer tests against the reversed gate -- and the vector from it to
//      us, which is just the first vector negated.
// Only then does it ask ApproxCollisionPredict for a time-to-impact, clamp that to 1.0, and reject when it
// lands under 0.8. On commit it clears the desired path offset (+0x314) and raises the commit flag
// (+0x308) -- in that order, which is the PC's, not the twin's.
int cCarAIObject::DoCheckpointInteraction()
{
    int   commit = 0;

    Vector myRight;
    m_mobile->GetRotationMat()->GetColumn(2, myRight);
    Vector fwd;
    m_mobile->GetRotationMat()->GetColumn(1, fwd);

    Vector toCp = *m_tracked->GetPosition();
    toCp -= *m_mobile->GetPosition();

    if (((cAIObject *)this)->FindQuadrant(myRight, toCp, fwd) == 0) {
        Vector cpRight;
        m_tracked->GetRotationMat()->GetColumn(2, cpRight);
        m_tracked->GetRotationMat()->GetColumn(1, fwd);
        if (m_forwards != 0) {
            cpRight.x = -cpRight.x;
            cpRight.y = -cpRight.y;
            cpRight.z = -cpRight.z;
        }
        Vector toMe;
        toMe.x = -toCp.x;
        toMe.y = -toCp.y;
        toMe.z = -toCp.z;
        if (((cAIObject *)this)->FindQuadrant(cpRight, toMe, fwd) == 0) {
            Vector at = *m_tracked->GetPosition();
            float v = ((cAIObject *)this)->ApproxCollisionPredict(at, m_tracked->m_owner->m_renderObject->m_model->GetRadius());
            if (v <= 1.0f && v < 0.8f)
                return 0;
            commit = 1;
            m_desiredPathOffsetBits = 0;
            m_heldWeapon = 1;
        }
    }
    return commit;
}

// cCarAIObject::DoPowerupCollect()  (OG 0x00458340, 0x1fb; PS2 DoPowerupCollect__12cCarAIObjectFv 0x27f840)
// -- body-confirmed. Steer toward the tracked pickup at +0x284 when we are not already carrying a weapon.
// Returns 1 when a steer was committed.
//
// Bails immediately if the racer already holds a weapon. Otherwise it locates the pickup on the racing line
// (FindWhereIAm seeded from our own section/index) and bails again unless IsPointInFront says it lies ahead
// -- note the final argument is 1 here where CheckpointTest passes 0, i.e. a different search mode.
//
// The steer itself: take the section node's tangent (+0xb4/+0xb8/+0xbc), negated when the wrong-way flag
// (+0x2b0) is CLEAR, and cross world up (0,1,0) with it to get the lateral axis. A degenerate
// result (length squared under 0.001) falls back to a fixed axis rather than normalising.
// Projecting the offset-to-pickup onto that axis gives the lateral distance, which is divided by whichever
// of the node's two half-widths (+0xc0 / +0xc4) lies on that side -- the side selection depending on BOTH
// the sign of the projection AND the wrong-way flag.
int cCarAIObject::DoPowerupCollect()
{
    cLegoCar *car = (cLegoCar *)m_mobile;
    if (gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon(car->racer))
        return 0;

    cAISection *sec = m_section;
    int idx = m_sectionNode;
    int ret = 0;
    Vector at = *m_tracked->GetPosition();
    m_supervisor->FindWhereIAm(&sec, &idx, at);
    if (m_supervisor->IsPointInFront(m_section, m_sectionNode, sec, idx, m_forwards, 1)) {
        cAISection::sAINode *node = &sec->m_nodes[idx];
        Vector d = node->pos;
        d.x -= at.x;
        Vector dir = node->dir;
        d.z -= at.z;
        if (!m_forwards) {
            dir.x = -dir.x;
            dir.z = -dir.z;
        }
        Vector up(0.0f, 1.0f, 0.0f);
        Vector side;
        CrossProduct(side, up, dir);
        if (side.GetLengthSquared() < 0.001f)
            side = Vector(0.0f, 1.0f, 0.0f);
        else
            side.Normalise();
        float lateral = side.x * d.x + (side.y * 0.0f + side.z * d.z);
        float left = node->leftWidth;
        float right = node->rightWidth;
        if (lateral >= 0.0f) {
            if (m_forwards)
                lateral /= left;
            else
                lateral /= right;
        } else {
            if (m_forwards)
                lateral /= right;
            else
                lateral /= left;
        }
        m_desiredPathOffset = lateral;
        ret = 1;
        m_cutSceneState = ret;
    }
    return ret;
}

// Corner speed limits from the Car AI.cpp read-only constant pool. Names [inferred].

// AIProfiles -- PS2 LR2.MAP `.rodata AIProfiles (Car AI.cpp)`, 0xa0 bytes = eight 5-float rows, PC 0x005320d0
// (right after the 6-int PerceptPriority at 0x005320b8). ResetObject picks row m_instanceIndex - 1 (racer
// slots are 1-based). Row type and field names [inferred]; each field lands in the cLegoAIObject member named
// beside it, the 1st and 4th scaled by the race difficulty.
struct sAIProfile {
    float m_f240;          // -> +0x240 (x difficulty)
    float m_targetDist;    // -> +0x244
    float m_f248;          // -> +0x248
    float m_skill;         // -> +0x24c (x difficulty)
    float m_f250;          // -> +0x250
};
static const sAIProfile AIProfiles[8] = {   // 0x005320d0
    { 0.9f, 0.9f, 0.9f, 0.9f, 0.9f },
    { 0.3f, 0.8f, 0.6f, 0.9f, 0.9f },
    { 0.4f, 0.8f, 0.6f, 0.8f, 0.6f },
    { 0.9f, 0.5f, 0.2f, 0.4f, 0.5f },
    { 0.8f, 0.4f, 0.6f, 0.8f, 0.8f },
    { 0.9f, 0.3f, 0.6f, 0.6f, 0.6f },
    { 0.8f, 0.8f, 0.8f, 0.8f, 0.8f },
    { 0.6f, 0.9f, 0.8f, 0.8f, 0.8f },
};

static inline float GetProfileValue(const float &value)
{
    return value;
}

// cCarAIObject::ResetObject()  (OG 0x00455d80, 0x28f bytes; PS2 ResetObject__12cCarAIObjectFv 0x0027c6b0) --
// vtable slot 20. Back to the start of the racing line with every timer, percept and control cleared; the
// corner speed limit scales with the race difficulty, the personality comes from AIProfiles by racer slot,
// and the spawn point/orientation are taken from where the car stands now. Statement order = the PS2 twin's.
void cCarAIObject::ResetObject()
{
    cLegoCar *mobile = (cLegoCar *)m_mobile;
    if ((unsigned char)mobile->m_State.flags13_20 == 3)
        m_i324 = mobile->racer->m_i64 == 5;
    m_perceptionRange = 2100.0f;
    if (m_supervisor->m_i58 > 0) {
        m_section = m_supervisor->m_sections[0];
        m_sectionNode = 0;
    }
    const float halfSpeed = MaxCornerSpeed * 0.5f;
    float scaled = gpRaceData->m_difficulty * halfSpeed;
    m_speedThreshold = scaled + halfSpeed;
    m_state = 0;
    m_stateTimer = 10000.0f;
    m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);
    m_forwards = 1;
    m_i2ac = 0;
    m_speed = 0.0f;
    m_velocity = Vector(0.0f, 0.0f, 0.0f);
    m_stuckTimer = 0.0f;
    m_lastFollowDistance = 0.0f;
    m_i2dc = 0;
    m_aheadDist = 0.0f;
    m_f2d0 = 0.0f;
    m_weaponTimer = 0.0f;
    m_f2e8 = 0.0f;
    m_checkpointDt = 0.0f;
    m_i2b8 = 0;
    m_cutSceneState = 1;
    m_fireAfterFollowing = 0;
    m_reachedTarget = 1;
    m_recoverTimer = 0.0f;
    m_trackOffset = 0.0f;
    m_pathOffset = 10001.0f;
    m_desiredPathOffset = 0.0f;
    m_rage = 0.0f;
    m_rageLimit = 10000.0f;
    m_snapped = 0;
    m_i218 = 0;
    m_i238 = 0;
    m_tracked = 0;
    m_m328 = 0;
    m_i1f8 = m_instanceIndex;
    for (sAITargetSlot *p = m_targets; p != &m_targets[32]; p++) {
        p->m_distance = 0.0f;
        p->m_cosAngle = 0.0f;
        p->c = 0;
    }
    m_numTargets = 0;
    // Port: more than 8 drivers have the same characters again.
    const sAIProfile &profile = AIProfiles[(m_instanceIndex - 1) % (int)std::size(AIProfiles)];
    m_f240 = GetProfileValue(profile.m_f240) * gpRaceData->m_difficulty;
    m_targetDist = GetProfileValue(profile.m_targetDist);
    m_f248 = GetProfileValue(profile.m_f248);
    m_skill = GetProfileValue(profile.m_skill) * gpRaceData->m_difficulty;
    m_f250 = GetProfileValue(profile.m_f250);
    m_control.SetAxis(0, 0.0f);
    m_control.SetAxis(1, 0.0f);
    m_control.SetButton(1, 0);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
    const Vector *pos = m_mobile->GetPosition();
    m_spawnPos = *pos;
    m_pathOffsetStart = *pos;
    m_spawnOri = *m_mobile->GetQuaternion();
}
// Steering limits from the file's constants. Names [inferred].

// cCarAIObject::DecideWhereToGo(float) (OG 0x00456a00, 0x852 bytes; PAL 0x0027d600).
void cCarAIObject::DecideWhereToGo(float dt)
{
    const cAISection::sAINode *node = 0;
    if (m_supervisor->m_i58 > 0 && m_section)
        node = &m_section->m_nodes[m_sectionNode];

    Vector direction;
    if (m_state == 1) {
        Vector heading;
        if (m_velocity.x == 0.0f && m_velocity.z == 0.0f) {
            m_mobile->GetRotationMat()->GetColumn(2, heading);
        } else {
            heading = m_velocity;
        }
        if (m_supervisor->m_i58 > 0 && m_section) {
            m_supervisor->GetAverageCurve(&m_section, &m_sectionNode, *m_mobile->GetPosition(),
                                          m_forwards, direction, m_i2ac, heading);
        } else {
            direction = m_steeringDirection;
        }
    } else {
        direction = m_steeringDirection;
    }

    Vector axis;
    m_mobile->GetRotationMat()->GetColumn(2, axis);
    if (direction.GetLengthSquared() < 0.001f)
        direction = Vector(0.0f, 0.0f, 1.0f);
    if (axis.GetLengthSquared() < 0.001f)
        axis = Vector(0.0f, 0.0f, 1.0f);
    axis.Normalise();
    direction.Normalise();

    float alignment = axis.y * direction.y + axis.z * direction.z + axis.x * direction.x;
    if (alignment > 1.0f)
        alignment = 1.0f;
    else if (alignment < -1.0f)
        alignment = -1.0f;
    float steer = (float)sqrt(1.0f - alignment);

    m_mobile->GetRotationMat()->GetColumn(0, axis);
    if (axis.GetLengthSquared() < 0.001f)
        axis = Vector(1.0f, 0.0f, 0.0f);
    axis.Normalise();
    float side = axis.y * direction.y + axis.z * direction.z + axis.x * direction.x;
    if (steer < 0.2f)
        m_aheadDist += dt;
    else
        m_aheadDist = 0.0f;
    if (side < 0.0f)
        steer = -steer;

    if (m_state == 1 && node) {
        axis = node->pos;
        axis -= *m_mobile->GetPosition();

        Vector up;
        m_mobile->GetRotationMat()->GetColumn(1, up);
        Vector tangent = node->dir;
        if (!m_forwards) {
            tangent.x = -tangent.x;
            tangent.z = -tangent.z;
        }
        Vector lateral;
        lateral.CrossProduct(up, tangent);
        if (lateral.GetLengthSquared() < 0.001f)
            lateral = Vector(0.0f, 1.0f, 0.0f);
        else
            lateral.Normalise();

        float distanceY = axis.y * lateral.y;
        float distanceZ = axis.z * lateral.z;
        float distanceX = axis.x * lateral.x;
        float distance = distanceX + distanceZ + distanceY;
        float leftWidth = node->leftWidth;
        float rightWidth = node->rightWidth;
        float distanceFromLine;
        if (distance >= 0.0f) {
            distanceFromLine = distance;
            if (m_forwards)
                m_trackOffset = distance / leftWidth;
            else
                m_trackOffset = distance / rightWidth;
        } else {
            distanceFromLine = -distance;
            if (m_forwards)
                m_trackOffset = distance / rightWidth;
            else
                m_trackOffset = distance / leftWidth;
        }
        if (m_pathOffset > 5.0f) {
            m_pathOffsetStart = *m_mobile->GetPosition();
            m_pathOffset = m_trackOffset;
        }
        steer -= (m_pathOffset - m_trackOffset) * PathSteerScale;
        UpdateDesiredPathOffset();

        float offset = m_trackOffset;
        if (offset < 0.0f)
            offset = -offset;
        if (distanceFromLine < EdgeBrakeDistance && offset > MaxPathOffset && m_speed > DefaultCoastSpeed) {
            m_control.SetButton(2, 1);
            steer *= 1.0f + m_targetDist;
            m_stateTimer += dt;
        } else if (offset > 1.0f) {
            m_control.SetButton(1, 0);
            steer *= 1.0f + m_targetDist;
            m_stateTimer += dt;
        } else {
            m_control.SetButton(2, 0);
            m_control.SetButton(1, 1);
            m_control.SetButton(4, 0);
            m_stateTimer = 0.0f;
        }
        if (offset > 0.5f)
            m_aheadDist = 0.0f;

        unsigned short slowdown = node->slowdown;
        float corner = slowdown / 100.0f;
        if ((unsigned char)m_mobile->m_State.flags13_20 == 3)
            corner *= 1.0f + static_cast<cLegoCar *>(m_mobile)->racer->m_cornerSpeedBias;
        corner = 1.0f - corner;
        float coastSpeed;
        float brakeSpeed;
        if (gpRaceData->m_world == 1) {
            coastSpeed = (MaxCornerSpeed - WorldOneCoastSpeed) * corner + WorldOneCoastSpeed;
            brakeSpeed = (MaxCornerSpeed - WorldOneBrakeSpeed) * corner + WorldOneBrakeSpeed;
        } else {
            coastSpeed = (MaxCornerSpeed - DefaultCoastSpeed) * corner + DefaultCoastSpeed;
            brakeSpeed = (MaxCornerSpeed - DefaultBrakeSpeed) * corner + DefaultBrakeSpeed;
        }
        if (slowdown > 0) {
            if (slowdown > 50)
                m_aheadDist = 0.0f;
            if (brakeSpeed < m_speed)
                m_control.SetButton(2, 1);
            else if (coastSpeed < m_speed)
                m_control.SetButton(1, 0);
        }
        if ((unsigned char)m_mobile->m_State.flags13_20 == 3 && coastSpeed < m_speed &&
            static_cast<cLegoCar *>(m_mobile)->bestSlip > 4.0f)
            m_control.SetButton(1, 0);
        if (!m_control.GetDrivingButton(DRIVE_FLAG4) && m_speed > m_speedThreshold)
            m_control.SetButton(1, 0);

        if (m_stateTimer > PathSpreadTime) {
            m_prevSection = m_section;
            m_prevSectionNode = m_sectionNode;
            m_supervisor->FindWhereIAm(&m_section, &m_sectionNode, *m_mobile->GetPosition());
            m_state = 7;
        }
    }

    if ((unsigned char)m_mobile->m_State.flags13_20 != 3) {
        if (steer > 0.1f)
            steer = 1.0f;
        else if (steer < -0.1f)
            steer = -1.0f;
        m_control.SetButton(2, 0);
        m_control.SetButton(1, 1);
        m_desiredPathOffset = 0.0f;
    }

    m_control.SetAxis(0, steer);
}

// cCarAIObject::Following(float) (OG 0x00457670, 0x140 bytes; PAL 0x0027e630).
void cCarAIObject::Following(float dt)
{
    m_steeringDirection = *m_tracked->GetPosition();
    m_steeringDirection -= *m_mobile->GetPosition();
    if (m_steeringDirection.GetLengthSquared() < 0.001f)
        m_steeringDirection = Vector(0.0f, 0.0f, 1.0f);

    float distance = m_steeringDirection.Normalise();
    if (distance > m_lastFollowDistance || m_fireAfterFollowing)
        m_stateTimer -= dt;
    m_lastFollowDistance = distance;
    if (m_stateTimer < 0.0f) {
        m_state = 1;
        m_cutSceneState = 0;
        if (m_fireAfterFollowing) {
            m_control.SetButton(8, 1);
            SetWeaponTimer(WeaponRetryTime);
            m_fireAfterFollowing = 0;
        }
    }
    m_control.SetButton(1, 1);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
}

// cCarAIObject::DoObstacleAvoid()  (OG 0x00457ab0, 0x312; PS2 DoObstacleAvoid__12cCarAIObjectFv 0x0027ec40) --
// above 10 units/s, predict a collision with the tracked percept; when one is due within the next second,
// steer away from it: take the racing-line curve (or the car's heading off the line), rotate it about the
// up axis by 25..50 degrees -- more the sooner the hit -- to the side away from the obstacle, and hold that
// for 0.21 s (state 2, or 10 from the lock-on state 9). At speed, ease off / brake as the hit gets closer.

int cCarAIObject::DoObstacleAvoid()
{
    if (m_speed < SlowClosingSpeed)
        return 0;
    Vector delta = *m_tracked->GetPosition();
    float urgency = m_tracked->m_owner->m_occlRadius;
    float t = ApproxCollisionPredict(delta, urgency);
    if (t > 1.0f)
        return 0;
    urgency = 1.0f - t;
    delta = *m_tracked->GetPosition();
    delta -= *m_mobile->GetPosition();
    const Matrix *m = m_mobile->GetRotationMat();
    Vector heading(m->m[2], m->m[5], m->m[8]);
    Vector curve;
    if (m_state == 1 && m_supervisor->m_i58 > 0 && m_section != 0)
        m_supervisor->GetAverageCurve(&m_section, &m_sectionNode, *m_mobile->GetPosition(), m_forwards, curve,
                                      0, heading);
    else
        curve = heading;
    Vector up(0.0f, 1.0f, 0.0f);
    Vector side;
    CrossProduct(side, up, delta);
    if (side.GetLengthSquared() < 0.001f)
        side = Vector(0.0f, 1.0f, 0.0f);
    else
        side.Normalise();
    float angle = (side.x * curve.x + curve.y * side.y + curve.z * side.z < 0.0f) ? -(AvoidTurnAngle * (PI * (1.0f / 180.0f)))
                                                                                 : AvoidTurnAngle * (PI * (1.0f / 180.0f));
    float turn = urgency * 0.5f;
    turn += 0.5f;
    RotVectorAroundAnAxis(curve, up, turn * angle, 0);
    m_steeringDirection = curve;
    m_state = (m_state == 9) ? 10 : 2;
    m_stateTimer = AvoidSteerTime;
    m_control.SetButton(1, 1);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
    if (m_speed > DefaultBrakeSpeed) {
        if (urgency > 0.5f)
            m_control.SetButton(1, 0);
        if (urgency > 0.8f)
            m_control.SetButton(2, 1);
    }
    return 1;
}
// cCarAIObject::DoCarInteraction()  (OG 0x00457dd0, 0x38d; PS2 DoCarInteraction__12cCarAIObjectFv 0x0027f070)
// -- react to the tracked car, unless already easing between path offsets. A stealthed racer (racer +0x80 set)
// is ignored. If a collision is predicted within the next second and the dice (m_f240) allow it: closing fast
// (> 26 within 20, or > 10 within 5) means a full avoid (and remember it via +0x308); closing slowly from
// close behind (< 10 within 6) means switch lanes -- away from the side we are already on, or at random.
int cCarAIObject::DoCarInteraction()
{
    int ret = 0;
    float gap = m_desiredPathOffset - m_pathOffset;
    if (gap > 0.05f || gap < -0.05f)
        return 0;
    if ((unsigned char)m_mobile->m_State.flags13_20 == 3 &&
        ((cLegoCar *)m_tracked->m_owner)->racer->m_i80 == 0)
        return 0;
    Vector at = *m_tracked->GetPosition();
    float t = ApproxCollisionPredict(at, m_tracked->m_owner->m_renderObject->m_model->GetRadius());
    m_velocity = m_mobile->GetVel();
    Vector myDir = m_velocity;
    if (myDir.GetLengthSquared() > 0.001f)
        myDir.Normalise();
    Vector theirDir = ((cGeneralMobile *)m_tracked->m_owner)->GetVel();
    float closing = m_speed - myDir.DotProduct(theirDir);
    if (theirDir.GetLengthSquared() >= 0.001f)
        theirDir.Normalise();
    if (t < 1.0f) {
        Vector mp = *m_mobile->GetPosition();
        at -= mp;
        float dist = at.Normalise();
        if (!(cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat() < m_f240)) {
            if ((closing > FastClosingSpeed && dist < 20.0f) || (closing > SlowClosingSpeed && dist < 5.0f)) {
                ret = DoObstacleAvoid();
            } else if (closing > 0.0f && closing < SlowClosingSpeed && dist < LaneBlockDistance) {
                if (m_desiredPathOffset > 0.05f) {
                    m_desiredPathOffset = SidePathOffset;
                } else if (m_desiredPathOffset < -0.05f) {
                    m_desiredPathOffset = -SidePathOffset;
                } else {
                    if (cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat() > 0.5f)
                        m_desiredPathOffset = SidePathOffset;
                    else
                        m_desiredPathOffset = -SidePathOffset;
                }
            }
        }
    } else {
        m_desiredPathOffset = 0.0f;
    }
    if (ret)
        m_heldWeapon = 1;
    return ret;
}

// [inferred] Same helper as in CheckPoint.cpp: retail copies the first point out before it subtracts.
static inline float DistanceSquared(const Vector &a, const Vector &b)
{
    Vector offset = a;
    offset -= b;
    return offset.Dot(offset);
}

// cCarAIObject::PinkMe()  (OG 0x004586b0, 0x3b6; PS2 PinkMe__12cCarAIObjectFv 0x0027fc90; slot 24) -- put the car
// back on the track. In game mode 4 (unless a teleport is latched) at the racer's own recorded pose when there
// is one, else (clearing the latch) at the spawn pose. A target inside the car's own radius is pushed out to
// it; a target inside a kill sphere falls back to the path-offset start; without a racer pose it is raised
// 2.0 unless that puts it in a kill sphere. A racer car is placed through its racer and repaired, anything
// else directly; then re-localise on the racing line, stop, and tell the chase camera to skip two frames.
void cCarAIObject::PinkMe()
{
    Vector pos;
    Quaternion ori;
    if (gTheGameManager.m_gameMode == 4 && m_snapped == 0) {
        if (m_i218 != 0) {
            pos = m_racerPosition;
            ori = m_racerOrientation;
        } else {
            pos = m_spawnPos;
            ori = m_spawnOri;
        }
    } else {
        pos = m_spawnPos;
        ori = m_spawnOri;
        m_snapped = 0;
    }
    float radius = m_mobile->m_occlRadius;
    float lenSq = DistanceSquared(pos, *m_mobile->MobilePhysics()->GetPosition());
    if (radius < 100.0f && lenSq < radius * radius) {
        Vector push = pos;
        push -= *m_mobile->MobilePhysics()->GetPosition();
        push.Normalise();
        push *= radius;
        pos += push;
    }
    cKillSphereSupervisor *kill = gTheGameManager.m_killSphereSupervisor;
    if (kill != 0 && kill->TestPosition(pos))
        pos = m_pathOffsetStart;
    if (m_i218 == 0) {
        pos.y += 2.0f;
        if (kill != 0 && kill->TestPosition(pos))
            pos.y -= 2.0f;
    }
    cLegoRacer *racer;
    if ((unsigned char)m_mobile->m_State.flags13_20 != 3) {
        m_mobile->MobilePhysics()->SetPosition(pos);
        m_mobile->MobilePhysics()->SetOrientation(ori);
        m_mobile->MobilePhysics()->ZeroKineticEnergy();
        racer = ((cLegoSkeleton *)m_mobile)->m_minifig->racer;
    } else {
        cLegoCar *car = static_cast<cLegoCar *>(m_mobile);
        racer = car->racer;
        racer->SetPosition(pos, 0);
        racer->SetOrientation(ori, 0);
        car->MobilePhysics()->SetPosition(pos);
        car->MobilePhysics()->SetOrientation(ori);
        car->RequestKillMotion(cAtomPhysics::PhysicsDeltaTime * 4.0f);
        car->PinkEffectRepair();
    }
    if (gTheGameManager.m_gameMode == 4 && m_supervisor->m_i58 > 0 && m_section != 0) {
        m_prevSection = m_section;
        m_prevSectionNode = m_sectionNode;
        m_supervisor->FindWhereIAm(&m_section, &m_sectionNode, *m_mobile->MobilePhysics()->GetPosition());
    }
    m_state = 1;
    m_cutSceneState = 0;
    m_control.SetButton(1, 0);
    m_control.SetButton(2, 0);
    m_control.SetButton(4, 0);
    cCamera *camera = racer->m_camera;
    if (camera != 0)
        camera->m_velSuppress = 2;
}

// The percept classes ExaminePerception tries, in order. LR2.MAP: PerceptPriority (object,local) .rodata,
// 0x18 bytes, Car AI.cpp.

// cCarAIObject::ExaminePerception()  (OG 0x004577b0, 0x2da; PS2 ExaminePerception__12cCarAIObjectFv 0x0027e7c0)
// -- the Mech/Berg body with the racer's six percept classes: when the driven mobile is a racer (type 3),
// bubble-sort the perceived targets by descending cosAngle, then walk them once per PerceptPriority class and
// hand the first one that takes to its interaction (pickups, checkpoints, other cars, obstacles -- class 4
// only when a draw falls under the racer's m_f250, class 6 only in state 9 and never "taking"). If none takes
// the tracked percept is restored; if a new one took and it is a racer, it may become the new m_m328.
void cCarAIObject::ExaminePerception()
{
    if ((unsigned char)m_mobile->m_State.flags13_20 == 3 && m_numTargets != 0) {
        if (m_numTargets > 1) {
            m_heldWeapon = 0;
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
        int found = -1;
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
                    case 4: {
                        if (cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat() < m_f250 && m_targets[i].m_distance < m_perceptionRange / 2.0f)
                            done = DoObstacleAvoid();
                        break;
                    }
                    case 0:
                        if (m_targets[i].m_distance < m_perceptionRange / 2.0f)
                            done = DoObstacleAvoid();
                        break;
                    case 3:
                        if (m_targets[i].m_distance < m_perceptionRange / 2.0f)
                            done = DoCarInteraction();
                        break;
                    case 5:
                        if (m_targets[i].m_distance < m_perceptionRange / 2.0f)
                            done = DoCheckpointInteraction();
                        break;
                    case 2:
                        if (m_targets[i].m_cosAngle > PickupMaxDotP)
                            done = DoPowerupCollect();
                        break;
                    case 6:
                        if (m_state == 9 && m_targets[i].m_distance < m_perceptionRange / 2.0f)
                            DoObstacleAvoid();
                        [[fallthrough]];
                    default:
                        done = 0;
                        break;
                    }
                }
                if (done) {
                    found = i;
                    i = m_numTargets;
                } else {
                    i++;
                }
            }
            if (done)
                p = 6;
            else
                p++;
        } while (p < 6);
        if (!done) {
            m_tracked = saved;
        } else if (m_tracked != saved) {
            m_m328 = 0;
            if ((unsigned char)m_targets[found].c->m_owner->m_State.flags13_20 == 3) {
                if (cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat() < m_f250)
                    m_m328 = (cGeneralMobile *)m_tracked->m_owner;
            }
        }
    }
}

// cCarAIObject::UpdateObject(float)  (OG 0x004560f0, 0x8e2; PS2 0x0027cac0; vtable slot 6) -- one frame of the car's
// driver. Every two seconds, with all four wheels down, remember a good position (in game mode 4 the racing line's
// node); spread the look-around work over a 25-tick cycle; run the current state; notice a car that is stuck on one
// node (reverse, then PinkMe through IAmStuckHelpMe); time the weapon button. The buttons are dropped again while the
// racer ignores its controls or a script runs. Returns early when the AI does not drive this racer.
#include "EventList.h"   // cEventList::m_bAnyScriptActive (LR2.MAP static; address on the declaration)

int cCarAIObject::UpdateObject(float dt)
{
    m_control.m_axis[0] = 0;
    m_control.m_axis[1] = 0;
    m_control.m_buttons[1] = 0;
    m_control.m_buttons[0] = 0;

    int notDriving;
    if ((unsigned char)m_mobile->m_State.flags13_20 == 3)
        notDriving = !((cLegoCar *)m_mobile)->racer->IsDrivenByComputer();
    else
        notDriving = !((cLegoSkeleton *)m_mobile)->m_minifig->racer->IsDrivenByComputer();

    if (m_i324) {
        m_rage += dt;
        if (m_rage > m_rageLimit)
            MrHatesHatesYouAll();
    }
    m_checkpointDt += dt;

    m_recoverTimer -= dt;
    if (m_recoverTimer < 0.0f) {
        int wheels = 0;
        int inCutScene = 0;
        if ((unsigned char)m_mobile->m_State.flags13_20 == 3) {
            cLegoCar *car = (cLegoCar *)m_mobile;
            wheels = car->m_groundedWheels;
            inCutScene = (int)(car->racer->m_flags & 4);
        }
        if (wheels == 4 && !inCutScene) {
            if (gTheGameManager.m_gameMode != 4) {
                Vector up;
                m_mobile->GetRotationMat()->GetColumn(1, up);
                up.Normalise();
                Vector worldUp(0.0f, 1.0f, 0.0f);   // PS2 multiplies all three terms; VC6 folds them to up.y
                if (worldUp.Dot(up) > 0.95f) {
                    m_spawnPos = *m_mobile->GetPosition();
                    m_spawnOri = *m_mobile->GetQuaternion();
                }
            } else {
                cAISection::sAINode *node = &m_section->m_nodes[m_sectionNode];
                m_spawnPos = node->pos;
                Vector dir = node->dir;
                if (m_forwards == 0) {
                    dir.x = -dir.x;
                    dir.y = -dir.y;
                    dir.z = -dir.z;
                }
                m_spawnOri.CreateLineOfSightOri(dir, Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f), 0);
            }
            m_recoverTimer = 2.0f;
        }
    }

    m_i1f8++;
    if (m_i1f8 & 1) {
        Vector heading;
        m_mobile->GetRotationMat()->GetColumn(2, heading);
        m_velocity = m_mobile->m_vel;
        if (m_velocity.GetLengthSquared() < 0.0001f) {
            m_speed = 0.0f;
        } else {
            m_speed = m_velocity.Normalise();
            heading = m_velocity;
        }
        if (m_supervisor->m_i58 > 0 && m_section) {
            m_prevSection = m_section;
            m_prevSectionNode = m_sectionNode;
            m_supervisor->FindNextPoint(&m_section, &m_sectionNode, *m_mobile->GetPosition(), heading, m_forwards,
                                        m_i2ac, m_m328);
        }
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

    if (gpRaceData->m_gameMode == 3)
        notDriving = 1;
    if (notDriving)
        return 1;

    if (m_i1f8 == 1)
        PerceiveEnvironment();
    if (m_i1f8 == 9) {
        if (gTheGameManager.m_gameMode == 4)
            CheckpointTest(m_checkpointDt);
        m_checkpointDt = 0.0f;
    }
    if (m_i1f8 == 17) {
        if ((unsigned char)m_mobile->m_State.flags13_20 == 3 && m_cutSceneState == 0) {
            cLegoWeapon *weapon = gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon(((cLegoCar *)m_mobile)->racer);
            if (weapon != 0)
                DoWeaponUsage(weapon);
            DoRageUsage();
        }
        if ((unsigned char)m_mobile->m_State.flags13_20 != 3)
            m_i2ac = 1;
        else if (((cLegoCar *)m_mobile)->chassisHp / ((cLegoCar *)m_mobile)->f_2b0 < m_targetDist / 2.0f)
            m_i2ac = 1;
        else
            m_i2ac = 0;
        if (m_cutSceneState == 0)
            ExaminePerception();
        else
            UpdateLockedState();
    }

    switch (m_state) {
    case 7:
        Recovering();
        break;
    case 5:
        m_stateTimer -= dt;
        if (m_stateTimer < 0.0f) {
            m_stuckTimer = g_four53207c + 1.0f;
            if (IsTrackAIIsCrapAt())
                IAmStuckHelpMe();
        }
        break;
    case 2:
    case 6:
        m_stateTimer -= dt;
        if (m_stateTimer < 0.0f) {
            m_state = 1;
            m_cutSceneState = 0;
        }
        break;
    case 10:
        m_stateTimer -= dt;
        if (m_stateTimer < 0.0f)
            m_state = 9;
        break;
    case 3:
        Following(dt);
        break;
    case 9:
        DoMoveToPoint(dt);
        break;
    }

    if (m_i238 >= 2) {
        IAmStuckHelpMe();
        m_i238 = 0;
    }
    if (m_state == 5)
        m_stuckTimer += dt;

    if (m_state == 0) {
        m_stateTimer -= dt;
        if (m_stateTimer < 0.0f) {
            m_state = 1;
            m_cutSceneState = 0;
            DecideWhereToGo(dt);
        }
    } else if (m_stuckTimer > g_four53207c) {
        switch (m_state) {
        case 6:
            IAmStuckHelpMe();
            break;
        default:
            m_control.m_axis[0] = 0;
            m_control.SetButton(2, 1);
            m_control.SetButton(1, 0);
            m_control.SetButton(4, 1);
            m_state = 5;
            m_stateTimer = 1.0f;
            m_cutSceneState = 1;
            m_stuckTimer = 0.0f;
            break;
        case 5:
            m_control.m_axis[0] = 0;
            m_control.SetButton(1, 0);
            m_control.SetButton(2, 0);
            m_control.SetButton(4, 1);
            m_state = 6;
            m_i238++;
            m_stateTimer = g_pt6_532080;
            m_cutSceneState = 1;
            m_stuckTimer = 0.0f;
            break;
        }
    } else {
        DecideWhereToGo(dt);
    }

    if (m_state != 0 && m_state != 7 && m_supervisor->m_i58 > 0 && m_section) {
        if (m_prevSection == m_section && m_prevSectionNode == m_sectionNode)
            m_stuckTimer += dt;
        else
            m_stuckTimer = 0.0f;
    }

    cLegoCar *car = (cLegoCar *)m_mobile;
    if (gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon(car->racer) != 0 && m_weaponTimer <= 0.0f)
        m_f2e8 += dt;
    else
        m_f2e8 = 0.0f;
    if (m_f2e8 > g_ten532088) {
        m_f2e8 = 0.0f;
        SetWeaponTimer(WeaponRetryTime);
        m_control.SetButton(8, 1);
    }
    if (m_weaponTimer > 0.0f)
        m_weaponTimer -= dt;
    else
        m_control.SetButton(8, 0);

    if (gTheGameManager.m_gameMode == 4) {
        cCheckPointSupervisor *checkPoints = gTheGameManager.m_raceMgr->m_checkPoints;
        if (checkPoints != 0) {
            cCheckPointObjectInfo *info = checkPoints->GetObjectInfo(m_mobile);
            if (info != 0 && info->HasFinished()) {
                m_i218 = 0;
                m_control.SetButton(0x10, 0);
                m_control.SetButton(8, 0);
            }
        }
    }

    cLegoRacer *racer;
    if ((unsigned char)m_mobile->m_State.flags13_20 != 3)
        racer = ((cLegoSkeleton *)m_mobile)->m_minifig->racer;
    else
        racer = ((cLegoCar *)m_mobile)->racer;
    if (((racer->m_flags & 1) == 1 && m_state != 0) || cEventList::m_bAnyScriptActive) {
        m_control.m_axis[0] = 0;
        m_control.m_axis[1] = 0;
        m_control.m_buttons[0] = 0;
        m_control.m_buttons[1] = 0;
    }
    return 1;
}

// cCarAIObject::StartSequenceInitiated()  (OG 0x00456010, 0xdc; PS2 0x0027c9a0; slot 23) -- the start lights
// have begun: arm the AI's start delay. A skilled AI (a random draw under m_skill) gets the doubled base delay
// jittered by a random +-0.25; otherwise base + 0.25. The rage limit resets to 10.
void cCarAIObject::StartSequenceInitiated()
{
    float base = StartLightTime * 2.0f;
    cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
    float value;
    if (random->m_randomEnabled == 0) {
        value = 0.0f;
    } else {
        unsigned int state = random->a0.m_mult * random->a0.m_state + random->a0.m_inc;
        random->a0.m_state = state;
        union { unsigned int bits; float value; } result;
        result.bits = (random->a0.m_mask & state) | random->a0.m_biasBits;
        value = result.value - 1.0f;
    }
    if (value < m_skill) {
        cRandomWrapper *jitterRandom = cRandomWrapper::GetRandomWrapper();
        float jitter;
        if (jitterRandom->m_randomEnabled == 0) {
            jitter = -1.0f;
        } else {
            jitter = jitterRandom->a0.GetScaledRand(2.0f) - 1.0f;
        }
        m_stateTimer = PowerStartTime * jitter + base;
    } else {
        m_stateTimer = PowerStartTime + base;
    }
    m_rageLimit = StartRageLimit;
}
