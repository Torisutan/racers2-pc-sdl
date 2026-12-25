// Lego Normal Racer.cpp — cLegoNormalRacer (PC reconstruction). See include/LegoNormalRacer.h. Backend base.

#include "LegoNormalRacer.h"
#include "WeaponsManager.h"   // cWeaponsManager::DoesRacerHaveAWeapon + g_weaponsManager singleton
#include "LegoRacer.h"   // cLegoRacer::ChangeCurrentMobile 0x004496d0
#include "LegoCar.h"   // cLegoCar::RepairChassis 0x00444580 / NotifyPitFix 0x004445e0 (attested)
#include "Camera.h"    // cCamera::m_target (+0x180) -- the racer camera @+0xa8
#include "LegoWeapon.h"   // cLegoWeapon::m_kind (+0x180)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "AISystem.h"             // cAISupervisor, cKillSphereSupervisor
#include "CarAI.h"                // cLegoAIObject::PinkMe
#include "Terrain2.h"
#include "RaceData.h"
#include "LegoObjectMessages.h"
#include "WeaponNemesis.h"   // sNemesisHit
#include "InputDevice.h"     // cInputDevice::ApplyRumble
#include <string.h>

// 0x005544a4 is ONE object; this TU's `cWeaponsManager` view is kept (it models only the slots/fields this
// consumer uses) but now reaches the canonical global by cast -- a cast-only view adds no symbol.
struct cWeaponsManager;
// g_weaponsManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// The four wheelie statics (LR2.MAP; see the header for how the names are assigned). The reciprocal is a
// DYNAMIC initializer (0x004472a0, via the jump thunk 0x00447290): VC6 does not fold a division by another
// const float, so it emits `fld 1.0; fdiv [m_WheelieUpTime]; fstp [m_WheelieInvUpTime]`.
const float cLegoNormalRacer::m_MaxWheelieAngle = 0.2f;    // 0x00531800
const float cLegoNormalRacer::m_MaxWheelieTime = 5.0f;     // 0x00531804
const float cLegoNormalRacer::m_WheelieUpTime = 0.5f;      // 0x00531808
const float cLegoNormalRacer::m_SlizerDamage = 8.0f;       // 0x005317f8
const float cLegoNormalRacer::m_SlizerLift = 20.0f;        // 0x005317fc
const float cLegoNormalRacer::m_WheelieInvUpTime = 1.0f / cLegoNormalRacer::m_WheelieUpTime;   // 0x0056eb50

// cLegoNormalRacer::cLegoNormalRacer(sInitLegoRacer*)  (OG 0x004472c0, 0x2d bytes; PS2 0x0032b8c0)
cLegoNormalRacer::cLegoNormalRacer(sInitLegoRacer *init)
    : cLegoRacer(init)
{
    m_wheelieTime = 0.0f;
    m_wheelieAngle = 0.0f;
    m_headlight = 0;
}

// cLegoNormalRacer::InitialiseObject()  (OG 0x00447300, 0x1c6; PS2 0x0032b900) -- create the driver and the car
// on the first call, initialise both and name the AI object that belongs to this kind of racer.
void cLegoNormalRacer::InitialiseObject()
{
    if (!m_State.flag23) {
        sInitLegoMiniFig figInit(this, 1, 0, 0, 0, NoName);
        m_miniFig = new cLegoMiniFig(figInit);

        char carName[24];
        strcpy(carName, m_objName.d);
        strcat(carName, " Car");
        m_car = cLegoCar::CreateALegoCar(this, carName, Vector(0.0f, 0.0f, 7.0f));
        m_mobile = m_car;
    }

    m_miniFig->InitialiseObject();
    m_miniFig->m_State.SetFlag22(1);

    m_car->InitialiseObject();
    m_car->m_State.SetFlag22(1);
    m_car->cObject::m_State.SetFlags13_20(3);
    m_car->skidLevel = 0.0f;
    m_mobile = m_car;

    m_wheelieTime = 0.0f;
    m_wheelieAngle = 0.0f;

    static char AIName[] = "cCarAIObject";       // LR2.MAP AIName and AIName2, function statics
    static char AIName2[] = "cBonusAIObject";
    if (m_i64 != 1 && m_i64 != 5 && m_i64 != 6) {
        if (m_i64 == 3) {
            String24 aiName(AIName2);
            m_aiName = aiName;
        }
    } else {
        String24 aiName(AIName);
        m_aiName = aiName;
    }

    cLegoRacer::InitialiseObject();
    SetDefaultMode();
}

// cLegoNormalRacer::UpdateObject(float)  (OG 0x00447540, 0x3d3; PS2 0x0032bc60) -- follow the car or the walking
// driver, recover from kill zones and from leaving the terrain, handle hits and weapons, and move the headlight.
int cLegoNormalRacer::UpdateObject(float dt)
{
    unsigned int lightOn = 0;

    cLegoRacer::UpdateObject(dt);
    UpdateWheelie(dt);

    switch (m_cameraMode) {
    default: {
        Vector *pos = &m_position;
        *pos = *m_car->GetPosition();
        pos->x += m_seatOffset.x;
        pos->y += m_seatOffset.y;
        pos->z += m_seatOffset.z;
        m_orientation = *m_car->GetQuaternion();
        m_orientation *= m_seatOrient;
        break;
    }
    case 2:
        m_position = *m_miniFig->skeleton->GetPosition();
        m_position += m_seatOffset;
        m_orientation = *m_miniFig->skeleton->GetQuaternion();
        m_orientation *= m_seatOrient;
        break;
    }

    if (m_car->brickManager) {
        if (m_cameraMode != 4 && m_aiSupervisor) {
            cGeneralMobile *mobile = m_mobile;
            cLegoAIObject *ai = (cLegoAIObject *)m_aiSupervisor->GetAIObject(mobile);
            cKillSphereSupervisor *killSpheres = gTheGameManager.m_killSphereSupervisor;
            if (killSpheres && killSpheres->TestPosition(*m_mobile->GetPosition()))
                ai->PinkMe();
            cTerrain2 *terrain = (cTerrain2 *)gpRaceData->m_terrain;
            if (terrain) {
                int minX, minZ, maxX, maxZ;
                if (!terrain->GetTerrainCoverage(*m_mobile->GetPosition(), 6.0f, minX, minZ, maxX, maxZ))
                    ai->PinkMe();
            }
        }

        switch (m_cameraMode) {
        default: {
            float damage = m_car->f_230;
            if (damage != 0.0f) {
                // Retail passes a vector nobody set (docs/BUGS.md); with z = 0 the driver leans back.
                Vector hit(0.0f, 0.0f, 0.0f);
                m_miniFig->TellMiniFigAboutCarHit(&hit);
                m_car->f_230 = 0.0f;
                m_car->DamageCar(damage);
                m_car->racer->TriggerShield(0.0f);
                UpdateRage(0.2f);
            }
            if (GetEdgeControlData(0)->buttonEdge & 8) {
                gTheGameManager.m_weaponsMgr->ProcessMessage(LRMSG_PlayerFiresWeapon, this);
                SetWeaponFiredTimer();
            }
            if (GetControlData(0)->GetDrivingButton(DRIVE_FLAG4))
                m_rageRequest = 1.0f;
            if (m_car->chassisHp / m_car->f_2b0 == 0.0f)
                SetModeOnFoot();
            lightOn = 1;
            break;
        }
        case 2:
            if (m_car->chassisHp / m_car->f_2b0 != 0.0f)
                SetModeDriving();
            if (GetControlData(0)->GetDrivingButton(DRIVE_FLAG4))
                m_rageRequest = 1.0f;
            break;
        case 4:
        case 5:
            break;
        }

        if (m_headlight) {
            Matrix rotation;
            rotation = *GetOrientation();
            Vector direction(0.0f, -0.39f, 0.91f);
            Vector position(0.0f, 0.0f, 3.0f);
            direction *= rotation;
            m_headlight->SetDirection(direction);
            position *= rotation;
            position += *GetPosition();
            m_headlight->m_position = position;
            m_headlight->SetLightInfo();
            m_headlight->SwitchLight(lightOn);
        }
    }
    return 1;
}

// cLegoNormalRacer::SetModeStanding()  (OG 0x00447a00, 0x34 bytes; PS2 0x0032c2b0)
// Put the racer into "standing" mode: set the minifig to mode 6, store mode-enum 4 @+0xdc, and hand the
// on-foot mobile (@+0x1e8) plus the minifig's mobile (@(minifig)+0x64) to ChangeCurrentMobile.
// Minifig ptr @+0x1f4 (PS2 reads +0x1f8 -- the documented racer-variant layout diff).
void cLegoNormalRacer::SetModeStanding()
{
    m_miniFig->ChangeMiniFigMode(6);
    m_cameraMode = 4;
    ChangeCurrentMobile(m_mobile, m_miniFig->skeleton);
}

// cLegoNormalRacer::SetDefaultMode()  (OG 0x00447920, 5 bytes + 11 pad; PS2 0x0032c1c0, 8 bytes)
//
// The whole function is `jmp SetModeDriving`: `this` is already in ecx for both, so VC6 turns the tail
// call into a bare jump. PS2 does the same thing in 8 bytes (a MIPS tail call plus its delay slot).
//
// **THIS IS NOT AN ICF FOLD, AND THE BYTES CANNOT IDENTIFY IT.** A prior note recorded SetDefaultMode as
// an ICF fold-alias sharing SetModeDriving's address 0x00447990, on the stated grounds that their PS2
// bodies are byte-identical. They are not: PS2 SetDefaultMode is 8 bytes and PS2 SetModeDriving is 112,
// so one cannot be a copy of the other. 0x00447920 is a distinct function with its own vtable slot.
//
// Identity comes from two things, neither of them the body: it is slot 28 of the cLegoNormalRacer vtable
// at 0x0053180c (its ONLY reference in the image -- there is no e8 call site, so it is reached purely
// virtually), and LR2.MAP nests exactly one callee under SetDefaultMode__16cLegoNormalRacerFv, namely
// SetModeDriving__16cLegoNormalRacerFv. A golden for a lone `jmp` masks the relocated target, so it
// would match ANY tail-jump -- treat the green golden as proof of CODEGEN only.
void cLegoNormalRacer::SetDefaultMode()
{
    SetModeDriving();
}

// cLegoNormalRacer::SetModeOnFoot()  (OG 0x00447930, 0x54 bytes; PS2 0x0032c1d0)
// Drop the racer out of the car and onto foot: disable the car, minifig -> mode 2, store mode-enum 2
// @+0xdc, swap the current mobile to the on-foot one, and (if the AI object @+0xa8 exists) point its
// controlled-racer slot @+0x180 at the minifig. Car ptr @+0x1f8, minifig ptr @+0x1f4 (PS2 +0x1fc/+0x1f8
// -- the same 4-byte racer-variant layout shift).
void cLegoNormalRacer::SetModeOnFoot()
{
    m_car->DisableCar();
    m_miniFig->ChangeMiniFigMode(2);
    m_cameraMode = 2;
    ChangeCurrentMobile(m_mobile, m_miniFig->skeleton);
    if (m_camera != 0)
        m_camera->m_target = m_miniFig;
}

// cLegoNormalRacer::SetModeDriving()  (OG 0x00447990, 0x62 bytes; PS2 0x0032c240)
// Put the racer back in the car: repair the chassis by 1.0, enable the car, minifig -> mode 1, store
// mode-enum 1 @+0xdc, swap the current mobile to the car, and (if AI@+0xa8) point +0x180 at the car.
// Car ptr @+0x1f8, minifig ptr @+0x1f4 (PS2 +0x1fc/+0x1f8).
void cLegoNormalRacer::SetModeDriving()
{
    m_car->RepairChassis(1.0f);
    m_car->EnableCar();
    m_miniFig->ChangeMiniFigMode(1);
    ChangeCurrentMobile(m_mobile, m_car);
    m_cameraMode = 1;
    if (m_camera != 0)
        m_camera->m_target = m_car;
}

// cLegoNormalRacer::HitRacerWithWeapon(int,float,void*)  (OG 0x00447e50, 0x4b0; PS2 0x0032c820) -- damage the car,
// break its shield and throw it upwards. `weapon` is the weapon kind; only the Nemesis (1) passes `source`.
void cLegoNormalRacer::HitRacerWithWeapon(int weapon, float strength, void *source)
{
    if (m_rating19c > 0.0f)
        return;

    switch (weapon) {
    case 1:
        if (m_mobile == m_car) {
            sNemesisHit *hit = (sNemesisHit *)source;
            switch (hit->m_direct) {
            default: {
                Vector vel = m_car->GetVel();
                Vector push = hit->m_direction;
                push *= hit->m_strength;
                vel += push;
                m_car->SetVel(vel);
                break;
            }
            case 1: {
                Vector vel = m_car->GetVel();
                vel *= 0.5f;
                vel.y += 20.0f;
                m_car->SetVel(vel);
                m_rating19c += 2.0f;
                m_flags |= 2;
                break;
            }
            }
        }
        break;
    case 3:
    case 4:
    case 6:
        if (m_feedback.m_device)
            m_feedback.m_device->ApplyRumble(80.0f, 1.0f, 1.0f);
        if (m_mobile == m_car) {
            Vector vel = m_car->GetVel();
            strength /= 34.133f;
            m_car->DamageCar(strength);
            m_car->racer->TriggerShield(0.0f);
            vel.x *= 0.5f;
            vel.y += strength * 2.0f;
            vel.z *= 0.5f;
            m_rating19c += 2.0f;
            m_car->SetVel(vel);
        }
        break;
    case 9:
        if (m_mobile == m_car) {
            Vector vel = m_car->GetVel();
            strength /= 34.133f;
            m_car->DamageCar(strength / 10.0f);
            m_car->racer->TriggerShield(0.0f);
            vel.x *= 0.5f;
            vel.y += strength * 2.0f;
            vel.z *= 0.5f;
            m_rating19c += 2.0f;
            m_car->SetVel(vel);
        }
        break;
    case 5:
        if (m_mobile == m_car) {
            Vector vel = m_car->GetVel();
            m_car->DamageCar(m_SlizerDamage);
            m_car->racer->TriggerShield(0.0f);
            vel.x *= 0.5f;
            vel.z *= 0.5f;
            float up = vel.y;
            vel.y = up + m_SlizerLift;
            m_car->SetVel(vel);
            m_rating19c += 2.0f;
            m_flags |= 2;
        }
        break;
    default:
        if (m_mobile == m_car)
            m_car->DamageCar(1.0f);
        break;
    }
}

// cLegoNormalRacer::SetWeaponFiredTimer()  (OG 0x00448330, 0x62 bytes; PS2 0x0032cc60)
// Set the weapon-fired countdown @+0x1a0 from the racer's current weapon type (@weapon+0x180): 0 if the
// racer has no weapon; else a per-type duration. Stored as raw float bit-patterns (int mov, not x87).
// Type enum runs 2..7; the compiler subtracts 2 and jump-tables it, so cases 3/4 fall to the default.
void cLegoNormalRacer::SetWeaponFiredTimer()
{
    cLegoWeapon *w = gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon((cLegoRacer *)this);
    if (w == 0) {
        m_rating1a0 = 0;
        return;
    }
    switch (w->m_kind) {
    case 7:  m_rating1a0 = 0;    break;
    case 6:  m_rating1a0 = 7.0f; break;
    case 2:  m_rating1a0 = 5.0f; break;
    case 5:  m_rating1a0 = 1.0f; break;
    default: m_rating1a0 = 3.0f; break;   // types 3,4 + anything outside 2..7
    }
}

// cLegoNormalRacer::StartWheelie(float)  (OG 0x00447c50, 0xa bytes; PS2 0x0032c650)
// Arm the wheelie timer @+0x1fc (PS2 +0x200 -- the 4-byte racer-variant shift). Plain float store (the
// value arrives in the incoming slot and is copied as a dword, so it emits `mov`, not x87).
void cLegoNormalRacer::StartWheelie(float t)
{
    m_wheelieTime = t;
}

// cLegoNormalRacer::DoWheelie(float)  (OG 0x00447c60, 0x13 bytes; PS2 0x0032c660)
// Advance the wheelie timer @+0x1fc by dt (x87 fld/fadd/fstp -- a named-float read-modify-write).
void cLegoNormalRacer::DoWheelie(float dt)
{
    m_wheelieTime = m_wheelieTime + dt;
}

// cLegoNormalRacer::UpdateWheelie(float)  (OG 0x00447c80, 0x1c1; PS2 UpdateWheelie__16cLegoNormalRacerFf
// 0x0032c670) -- re-seat the driver at the car's seat turned by the car's rotation; while a wheelie runs
// (time left or the nose still up) ramp the pitch up at 1/m_WheelieUpTime per second, else back down,
// pitch the seat orientation by up to m_MaxWheelieAngle and let the car offset the seat for it.
// Statement shape is the PS2 twin's.
void cLegoNormalRacer::UpdateWheelie(float dt)
{
    Vector seat = m_car->m_seatPos;
    seat *= *m_car->GetRotationMat();
    m_seatOffset = seat;
    if (m_wheelieAngle != 0.0f || m_wheelieTime != 0.0f) {
        float step = m_WheelieInvUpTime * dt;
        if (m_wheelieTime > 0.0f) {
            m_wheelieTime -= dt;
            if (m_wheelieTime < 0.0f)
                m_wheelieTime = 0.0f;
            m_wheelieAngle += step;
            if (m_wheelieAngle > 1.0f)
                m_wheelieAngle = 1.0f;
        } else {
            m_wheelieAngle -= step;
            if (m_wheelieAngle < 0.0f) {
                m_seatOrient = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
                m_wheelieAngle = 0.0f;
            }
        }
        m_seatOrient = Quaternion(Vector(-(m_MaxWheelieAngle * m_wheelieAngle), 0.0f, 0.0f), 0.9f);
        m_seatOrient.Normalise();
        m_car->CalcWheeliePosOffset(m_seatOffset, m_seatOrient);
    }
}

// The car's physics sub-object is its cMobilePhysics base at car+0x58 (`lea ecx,[eax+0x58]` +
// `mov <vptr>,[eax+0x58]`): SetPosition/SetOrientation/GetPosition/GetQuaternion are cMobilePhysics slots
// 8/9/5/7, reached as real virtuals through the cLegoCar* (member calls take the base adjust without a
// null guard). Same slots as the byte-matched cLegoBergRacer siblings.

// cLegoNormalRacer::SetPosition(const Vector&, int)  (OG 0x00447a40, 0x7a bytes; PS2 0x0032c300, 188)
// Vtable slot 23, immediately after cLegoRacer's GetPosition (21) and GetOrientation (22).
//
// Move the car to `pos` and drag the minifig with it. NAME FROM THE ORACLE'S CALL TREE: LR2.MAP nests
// exactly one callee under SetPosition__16cLegoNormalRacerFRC6Vectori --
// ForceMinifigPosition__12cLegoMiniFigFRC6Vector -- and the ONE e8 in this body resolves to 0x0044f7c0,
// which is exactly that function. The sibling SetOrientation (slot 24, 0x00447ac0) copies FOUR floats
// where this copies THREE, matching Quaternion vs Vector.
//
// When `snapToCar` is set, re-read the car's settled position through slot 5 into the racer's own
// position @+0x14c and bias it by the seat offset @+0x130..+0x138. The car pointer @+0x1f8 is READ
// TWICE by the OG, so the guarded block takes a fresh read.
void cLegoNormalRacer::SetPosition(const Vector &pos, int snapToCar)
{
    m_car->SetPosition(pos);
    m_miniFig->ForceMinifigPosition(pos);
    if (snapToCar) {
        Vector *v = &m_position;
        *v = *m_car->GetPosition();
        v->x = m_seatOffset.x + v->x;
        v->y = m_seatOffset.y + v->y;
        v->z = m_seatOffset.z + v->z;
    }
}

// cLegoNormalRacer::SetOrientation(const Quaternion&, int)  (OG 0x00447ac0, 0x5e bytes; PS2 0x0032c3c0, 136)
// Vtable slot 24, directly after SetPosition (23).
//
// Push the orientation down into the car's physics sub-object (slot 9), and when `update` is set read it
// straight back out (slot 7) into the racer's own orient quaternion @+0x158, then post-process through
// 0x004a5500 with the vector at this+0x13c.
//
// NEAR-EXACT TWIN of the already byte-matched cLegoBergRacer::SetOrientation (0x0043e710, ALSO 0x5e
// bytes): identical shape, differing only in which pointer owns the sub-object -- the car @+0x1f8 here
// where the berg reads @+0x1f4. That matched sibling is the source of this body's shape, of the slot
// slot names, and of the Quaternion::operator*= (0x004a5500) post-multiply.
//
// FOUR dwords land on +0x158 (a Quaternion) where SetPosition copies THREE to +0x14c (a Vector) -- which
// is what distinguishes the two `ret 8` setters from each other; size alone could not (94 PC bytes vs the
// PS2 symbol's 136). The car pointer @+0x1f8 is READ TWICE by the OG, so the guarded block re-reads it.
void cLegoNormalRacer::SetOrientation(const Quaternion &q, int update)
{
    m_car->SetOrientation(q);
    if (update) {
        Quaternion *dst = &m_orientation;
        const Quaternion *src = m_car->GetQuaternion();
        Quaternion *arg = &m_seatOrient;
        *dst = *src;
        *dst *= *arg;
    }
}

// cLegoNormalRacer::StopPlayerMoving(int)  (OG 0x00447b20, 0x4a bytes; PS2 0x0032c450)
// Toggle two motion-lock flags on the car's physics sub-object (@car+0x1ac): bit1 (0x2) and bit2 (0x4).
// `stop` non-zero sets them, zero clears them. Car ptr @+0x1f8 (PS2 +0x1fc). The OG RE-READS the car
// pointer before the second flag, so keep the two blocks as separate `c = m_car` reads.
void cLegoNormalRacer::StopPlayerMoving(int stop)
{
    cLegoCar *c = m_car;
    if (stop)
        c->m_motionLock |= 2;
    else
        c->m_motionLock &= 0xfffffffd;
    c = m_car;
    if (stop)
        c->m_motionLock |= 4;
    else
        c->m_motionLock &= 0xfffffffb;
}

// cAtomPhysics::PhysicsDeltaTime @0x005790d0 (NAME ATTESTED, MobilePhysics.h) and the pooled 4.0f
// @0x005303a4. Both are EXTERNS here, not literals: the OG emits `fld [0x5790d0]` then
// `fmul [0x5303a4]`, i.e. the pooled constant is the MULTIPLIER, which is what an extern*extern pair
// gives. (The 31p literal lever applies when the pooled value is the only constant in the expression.)
// SOURCE ORDER IS `four * delta` (fixed 02.12.2026): VC6 evaluates the extern*extern pair right-to-left here,
// and the reverse order emitted `fld [0x5303a4]` first -- an ID-CONFLICT the old reloc-masked golden hid.

// TurboBoost multiplies by the class static m_MaxWheelieTime (0x00531804, defined at the top of this file).
// Same lever as the pair above: the OG emits `fld [0x531804]` BEFORE `fmul <arg>`, and VC6 normalises a
// literal `k * x` the other way round, so this is necessarily a variable read.

// cLegoNormalRacer::KillPlayerMotion()  (OG 0x00447b70, 0x1c bytes, ends 0x00447b8c then FOUR `90`;
// PS2 KillPlayerMotion 0x0032c4b0) -- ask the car to kill the player's motion for four physics steps.
//
// NAME BY ELIMINATION + BRACKETING (the 18f-strength form): on PS2 exactly two symbols sit between
// StopPlayerMoving and RepairRacer -- KillPlayerMotion() and SetIgnorePlayerInputs(int) -- and on PC
// exactly one function sits between those same two rowed neighbours (0x00447b20 and 0x00447b90). This one
// ends in a bare `ret` with NO stack cleanup, so it takes no arguments and cannot be the (int) one.
//
// THE FLOAT ARGUMENT IS A STACK RESERVATION, not a forward: `push ecx` merely makes room and `fstp [esp]`
// fills it (the 31o tell). The car pointer is loaded into ecx BETWEEN the `fld` and the `fmul` -- MSVC
// scheduling an integer load into an x87 stall, not a source-order statement.
void cLegoNormalRacer::KillPlayerMotion()
{
    m_car->RequestKillMotion(4.0f * cAtomPhysics::PhysicsDeltaTime);   // cCar slot 21 (vtable +0x54)
}

// PS2 0x0032c4e0; folded with the mech one (0x00446630)
void cLegoNormalRacer::SetIgnorePlayerInputs(int ignore)
{
    SetIgnoreControllerInputs(ignore);
}

// cLegoNormalRacer::RepairRacer()  (OG 0x00447b90, 0x1e bytes; PS2 0x0032c4f0)
// Make sure the racer is back in driving mode, then fully repair the car. PS2 INLINES the whole
// set-driving-mode body; MSVC OUTLINES it as a call to SetModeDriving (0x00447990, already matched), so
// PC is just the conditional call + RepairTheCarTotally.
void cLegoNormalRacer::RepairRacer()
{
    if (m_cameraMode != 1)
        SetModeDriving();
    m_car->RepairTheCarTotally();
}

// cLegoNormalRacer::TurboBoost(float)  (OG 0x00447bb0, 0x59 bytes; PS2 TurboBoost__16cLegoNormalRacerFf)
// NAME FROM THE ORACLE'S CALL TREE, not from the body: LR2.MAP nests exactly two callees under
// TurboBoost -- SpeedBoost__8cLegoCarFf then StartWheelie__16cLegoNormalRacerFf -- which is precisely
// this function's callee set and order. It is slot 27 of the cLegoNormalRacer vtable at 0x0053180c
// (25 = RepairRacer, 26 = HitThePits) and has NO e8 call site anywhere in the image.
//
// Accumulate `amount` into the car's turbo charge @car+0x1f4, clamp it to 1.0, then push the car along
// and pop a wheelie for five times the amount. Car ptr @+0x1f8 (PS2 +0x1fc).
// The OG RE-READS +0x1f8 before the SpeedBoost call, so the accumulate/clamp block keeps its own
// pointer and the call takes a FRESH read.
void cLegoNormalRacer::TurboBoost(float amount)
{
    cLegoCar *car = m_car;
    car->f_1f4 = amount + car->f_1f4;
    if (car->f_1f4 > 1.0f)
        car->f_1f4 = 1.0f;
    m_car->SpeedBoost(amount);
    StartWheelie(cLegoNormalRacer::m_MaxWheelieTime * amount);
}

// cLegoNormalRacer::HitThePits(float)  (OG 0x00447c10, 0x34 bytes; PS2 0x0032c600)
// Notify the car it is being pit-fixed, then arm the pit-fix timer @+0x1a4 to 3.0 if it is idle (== 0).
// The idle test is an x87 compare against the pooled 0.0f const; the arm is an int-immediate store.
void cLegoNormalRacer::HitThePits(float dt)
{
    m_car->NotifyPitFix(dt);
    if (m_rating1a4 == 0.0f)
        m_rating1a4 = 3.0f;
}

// cLegoNormalRacer::ShutDownObject()  (OG 0x004474d0, 0x6e bytes; PS2 0x0032bb20) -- cObject vtable slot 7.
// NOT the cLegoBergRacer/cLegoMechRacer shape (no SetShadowable, no footsteps): the normal racer owns a
// headlight and TWO sub-objects. Chain the cLegoRacer base teardown; if the headlight @+0x204 exists switch
// it off, delete it and null the slot; then shut down the car (@+0x1f8) and the minifig (@+0x1f4) through
// their own slot 7, and finally delete both in the same order. Body-confirmed 1:1 against the twin, which
// reads +0x208/+0x1fc/+0x1f8 -- the recorded -4 racer layout shift on every field.
void cLegoNormalRacer::ShutDownObject()
{
    cLegoRacer::ShutDownObject();   // 0x00448f40 (real base)
    if (m_headlight != 0) {
        m_headlight->SwitchLight(0);
        delete m_headlight;
        m_headlight = 0;
    }
    m_car->ShutDownObject();       // cObject slot 7 = ShutDownObject
    m_miniFig->ShutDownObject();
    delete m_car;
    delete m_miniFig;
}
