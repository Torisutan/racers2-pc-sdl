// Lego Car.cpp — cLegoCar. PS2 twin Lego Car.cpp / cLegoCar. Backend base.

#include "FloatBits.h"
#include "SubFrame.h"
#include "LegoCar.h"
#include "RenderGroup.h"   // ManageTextureAnimation model walk
#include "CollisionSystem.h"   // cCollisionSystem::{FreeMemory,Delete,ChangeShell}, pCollisionSystem
#include "Models.h"            // cModel::m_collShell (cCarShellManager::InitialiseObject)
#include "LegoCarBricks.h"   // cLegoCarBrick -- the real class behind the cCSMBrick view
#include "GameControl.h"   // gTheGameManager + the tank-track animator pair (0x0045edf0/0x0045ee30)
#include "Renderer.h"      // gpRenderer + cRenderer::GetMaterial (0x004c06d0)
#include "CollisionSFXHolder.h" // cCollisionSFXManager::StartCollSFX (0x0043ccc0) + its singleton
#include "Random.h"           // cRandomWrapper::GetRandomWrapper (0x004b99b0) -- LCG inlined by callers
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

// The bounds-check Fatal() text is ONE pooled entry shared by BOTH callers -- the OG pushes
// 0x00542ad0 at 0x00445463 (DetachBrick) and again at 0x004454c8 (AttachBrick).. AttachBrick used to pass "Bad Brick Index!" (with an EXCLAMATION
// MARK), which occurs 0 times in the whole image; the image holds "Bad Brick Index." (a FULL STOP)
// exactly once, at 0x00542ad0.

#include <string.h>


// The wheel model of each wheel kind; the last five kinds use the buggy wheel.
sFileName gLegoWheelModelFileNames[14] = {   // 0x0056d998
    sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
    sFileName("Game Data\\objects\\bricks\\adventures\\wheel jeep.MD2"),
    sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\chill_wheel.MD2"),
    sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\freeze_wheel.MD2"),
    sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\lightor_wheel.MD2"),
    sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\warrior_wheel.MD2"),
    sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\duster_wheel.MD2"),
    sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\ghost_wheel.MD2"),
    sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\snake_wheel.MD2"),
    sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
    sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
    sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
    sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
    sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
};

// cLegoCar::cLegoCar(sInitLegoCar*)  (OG 0x004408a0, 0xb0; PS2 __ct__8cLegoCarFP12sInitLegoCar) -- base-
// construct, seed two fields from the init (+0x1bc from init+0x104, +0x294 from init+0x108), zero the state
// fields, then install the two (MI) vtables and zero the +0x1c0 quad.
// t1170: the SEVENTEEN pre-vptr stores moved OUT of the body and into the MEMBER-INITIALIZER slot
// (the slot helper lives in include/LegoCar.h); the trailing four-store loop STAYS in the body.
// That pair straddles MSVC's two vptr stores exactly as retail does. The comment that used to sit
// here said the vptr stores were "not movable by any source shape" -- true of a body-only shape,
// and the whole ctor vptr-ordering floor rested on that one shape having been tested (t1168).
// **THE 2026-08-07 TRADE IS REFUNDED: the two `@88@` thunks 0x00445ba0 / 0x00445bb0 keep their
// byte matches AND this ctor gets its own back.**
cLegoCar::cLegoCar(sInitLegoCar *init)
    : cCar(init),
      racer(init->m_racer), m_surfaceProps(0), f_1f4(0), i_204(0), flags_214(0), f_218(0), f_21c(0),
      bestSpeed(0), bestSlip(0), skidLevel(0), f_268(0), i_290(0), brickSource(init->m_brickSource),
      shellManager(0), f_2c4(0), f_2c8(0), i_2cc(0)
{
    for (int i = 0; i < 4; i++)
        wheels[i] = 0;
}

// port: where the parts of a car were one step ago. Not in cLegoCar, which keeps its size.
struct sOldCarPlace {
    const cLegoCar *car;
    Vector          seatOffset;
    Quaternion      seatOrient;
    Vector          wheels[4];
};
static sOldCarPlace sOldCarPlaces[16];      // a car without a place here is drawn as in retail

static sOldCarPlace *FindOldPlace(const cLegoCar *car)
{
    for (sOldCarPlace &old : sOldCarPlaces) {
        if (old.car == car)
            return &old;
    }
    return 0;
}

// cLegoCar::~cLegoCar()  (OG 0x00440980, 0x12) -- empty: only the tables of cGeneralMobileFadable, whose inline destructor is
// expanded here, are left before the jump to ~cGeneralMobile.
cLegoCar::~cLegoCar()
{
    if (sOldCarPlace *old = FindOldPlace(this))      // port
        old->car = 0;
}

// Was `extern const float gFloat_52f2f0;`. The `const` made this a SEPARATE symbol (@@3MB, not @@3MA)
// from the same object's other names -- collapsed 2026-07-30.

// The car's sound handles are cSoundEffect (include/SoundEffect.h) -- the four TU-local slot views this
// file used to carry for them (sCarSoundSlots / sPitFixView / cBrickSoundObj / cCarSoundObjVT) are unified
// there (30.11.2026). Wheels are cLegoWheel, the brick manager is cCarBrickManager.
#include "SoundEffect.h"
#include "LegoWheel.h"
#include "LoadWorld.h"         // g_classRegister
#include "RaceData.h"
#include "LegoNormalRacer.h"
#include "RaceControl.h"
#include "RenderObject.h"
#include "Terrain2.h"
#include "MobilePhysics.h"
#include "CarBuilderManager.h"

#include <math.h>


// cLegoCar::UpdateObject(float), PC 0x00442730, PAL 0x00284040.
int cLegoCar::UpdateObject(float dt)
{
    if (flags_214 & 1)
        flags_214 |= 8;
    else
        flags_214 &= ~8u;
    flags_214 &= ~3u;

    int changed = 0;
    if (f_224 >= 4.0f || racer->m_racerControl != 2 || !gTheGameManager.m_raceMgr)
        f_224 = 5.0f;
    else if (gTheGameManager.m_raceMgr->m_state >= 2)
        f_224 += dt;

    if (racer) {
        SetFadeAmount(racer->GetFadeAmount());
        int stealth = racer->m_i80;
        cCamera *fadeCamera = racer->m_fadeCamera;
        if (stealth) {
            m_stealth = 1;
        } else {
            m_fadeCamera = fadeCamera;
            m_stealth = 0;
        }
        if (racer->CanHaveShield() == 1) {
            cRenderObject *render = m_renderObject;
            render->m_forcedMaterial = (short)racer->m_forcedMaterial;
            render->UpdateForcedMaterialFlag();
            m_renderObject->SetForcedTexture(racer->m_forcedTexture);
            m_renderObject->m_flag5 = 1;
            if (racer->m_shieldDuration > 0.0f)
                gTheGameManager.SetShieldAnimator(m_renderObject, racer->GetShieldStrength());
        }

        for (int i = 0; i < 4; ++i) {
            cLegoWheel *wheel = wheels[i];
            wheel->SetFadeAmount(racer->GetFadeAmount());
            int wheelStealth = racer->m_i80;
            cCamera *wheelFadeCamera = racer->m_fadeCamera;
            if (wheelStealth) {
                wheel->m_stealth = 1;
            } else {
                wheel->m_fadeCamera = wheelFadeCamera;
                wheel->m_stealth = 0;
            }
            if (racer->CanHaveShield() == 1) {
                wheel->m_renderObject->SetForcedMaterial((short)racer->m_forcedMaterial);
                wheel->m_renderObject->SetForcedTexture(racer->m_forcedTexture);
                wheel->m_renderObject->m_flag5 = 1;
                if (racer->m_shieldDuration > 0.0f)
                    gTheGameManager.SetShieldAnimator(wheel->m_renderObject, racer->GetShieldStrength());
            }
        }
    }

    if (!racer->m_ghostCar || racer->m_ghostCar->m_mode == 1)
        ProcessSounds();

    if (m_killMotionTime > 0.0f)
        m_killMotionTime -= dt;
    else
        m_killMotionTime = 0.0f;

    if (m_killMotionTime > 0.0f) {
        if (m_f190 != 0.0f) changed = 1;
        if (m_f18c != 0.0f) changed = 1;
        if (f_1f4 != 0.0f) changed = 1;
        ZeroKineticEnergy();
    } else {
        cControlData controls = *racer->GetControlData(0);
        float speed = GetVel().GetLength();
        float lowSpeed = 0.0f;
        if (speed < 28.0f)
            lowSpeed = (28.0f - speed) * (1.0f / 28.0f);

        float previousSteer = m_f190;
        m_f190 = (lowSpeed * 0.3f + 0.5f) * m_steeringScale * (float)controls.m_axis[0] * (1.0f / 127.0f);
        if ((racer->m_flags & 1) == 1)
            m_f190 = 0.0f;

        float previousDrive = m_f18c;
        if ((m_motionLock & 2) == 2) {
            m_f18c = 0.0f;
        } else {
            float speedLimit = lowSpeed * 10000.0f;
            m_driveLimit = speedLimit + 10000.0f;
            float limit = m_driveLimit * (f_1f4 + 1.0f);
            float drive = (float)(controls.m_buttons[1] & 1) * -0.1f;
            drive += (float)((controls.m_buttons[1] >> 2) & 1) * 0.1f;
            float rage = racer->m_rageStrength;
            float driveScale = m_driveScale;
            float power = f_218 + 1.0f;
            if (rage != 0.0f) {
                power += rage * 2.0f;
                flags_214 |= 4;
            } else {
                flags_214 &= ~4u;
            }
            limit *= power;
            float change = power * driveScale * drive * limit;
            if ((m_f18c > 0.0f && change < 0.0f) || (m_f18c < 0.0f && change > 0.0f))
                m_f18c = 0.0f;
            m_f18c += change;
            if (drive == 0.0f)
                m_f18c *= 0.75f;
            if (m_f18c > limit)
                m_f18c = limit;
            if (m_f18c < -limit)
                m_f18c = -limit;
            if (rage > 0.0f && m_f18c != 0.0f)
                static_cast<cLegoNormalRacer *>(racer)->DoWheelie(dt);
        }

        float previousBoost = f_1f4;
        f_1f4 -= dt * g_boostDecayRate;
        if (f_1f4 < 0.0f)
            f_1f4 = 0.0f;
        float speedFraction = 1.0f;
        if (speed < 28.0f)
            speedFraction = speed * (1.0f / 28.0f);
        m_f18c = (2.0f - speedFraction * m_surfaceProps->m_f04) * m_f18c * 0.5f;

        if ((m_motionLock & 4) == 4)
            m_f194 = m_brakeScale;
        else
            m_f194 = (float)((controls.m_buttons[1] >> 1) & 1) * m_brakeScale;
        if (m_f194 != 0.0f)
            m_f18c = 0.0f;

        float scale = racer->m_driveAndBrakeScale;
        m_f18c *= scale;
        m_f194 *= scale;
        if (m_f18c != previousDrive) changed = 1;
        if (m_f190 != previousSteer) changed = 1;
        if (f_1f4 != previousBoost) changed = 1;

        SendThatCarToTheFudgeFactory();
        if (f_2a8 > 0.0f) {
            f_2a8 -= dt;
            if (f_2a8 < 0.0f)
                f_2a8 = 0.0f;
        }
        if (f_2ac > 0.0f) {
            f_2ac -= dt;
            if (f_2ac <= 0.0f) {
                f_2ac = 0.0f;
                soundObjects[5]->StopSound();
            }
            float volume = (m_cMaxPitHumVol / m_cMaxPitTimer) * f_2ac;
            soundObjects[5]->SetVol(volume, volume);
        }
        if (f_22c > 0.0f) {
            f_22c -= dt;
            if (f_22c < 0.0f)
                f_22c = 0.0f;
        }
        SndCalcBestWheelSpeed();
        SndCalcBestWheelSlip();
        FXSmoke();
        SetFeedback(speed);
        if ((racer->m_flags & 4) && m_groundedWheels != 0 && racer->m_surfaceFX.m_surfaceId != 100) {
            racer->m_magnaTrack.Reset();
            racer->m_flags &= ~4u;
        }
    }
    return changed;
}

const float g_boostDecayRate = 0.1f; // 0x00531580 (declared extern in LegoCar.h)
const float cLegoCar::m_CloseCamDist = 5.0f;              // 0x00531590
const float cLegoCar::m_TurboCamDist = 8.0f;              // 0x00531594
const float cLegoCar::m_cMaxPitTimer = 0.3f;              // 0x00531598
const float cLegoCar::m_cMaxPitHumVol = 0.7f;             // 0x0053159c
const float cLegoCar::m_MinCollisionVelThreshold = 20.0f; // 0x005315a0

void cLegoCar::FXSmoke()
{
}

// cLegoCar::CreateALegoCar(cLegoRacer*, char*, const Vector&)  (OG 0x00443360, 0x330 bytes; PS2 0x00284e40) -- have the
// class register make a racer's car. The descriptors are built once and get the car's own values on every call.
cLegoCar *cLegoCar::CreateALegoCar(cLegoRacer *racer, char *name, const Vector &pos)
{
    static sInitAtomPhysics atomInit(pos, Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.05f, 0.0f, 0);
    static sInitMobilePhysics mobileInit(atomInit, 1000.0f, MatDiag(0.001f, 0.001f, 0.001f));
    static sInitCar carInit(
        sInitGeneralMobile(0, mobileInit, "game data\\objects\\bricks\\arctic\\Chassis\\arctic buggy chassis.MD2"),
        10000.0f, 1.0f, 0.8f, 1.0f, 2000.0f);
    static Vector carSize(2.4f, 2.4f, 0.7f);
    static sInitLegoCar legoCarInit(carInit, racer, 0, &carSize);

    sBrickCreationWrapper *bricks = &gpRaceData->m_players[racer->m_playerSlot].m_carData;
    carInit.name = String24(name);
    legoCarInit.name = String24(name);
    carInit.m_f0 = 10000.0f;
    legoCarInit.m_brickSource = bricks;
    legoCarInit.m_racer = racer;
    return (cLegoCar *)g_classRegister.ObjectFactory(String24("cLegoCar"), sizeof(legoCarInit), &legoCarInit, 1);
}

// PC 0x00443cd0, PAL 0x00285eb0. Dampen and align the chassis when it has fewer than four contacts.
void cLegoCar::SendThatCarToTheFudgeFactory()
{
    if (racer->m_flags & 4)
        return;

    int grounded = 0;
    Vector contactNormal(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 4; i++) {
        cLegoWheel *wheel = wheels[i];
        if (wheel->m_contactOwner) {
            Vector normal = wheel->m_contactNormal;
            contactNormal += normal;
            grounded++;
        }
    }
    m_groundedWheels = grounded;

    const Matrix *rotation = GetRotationMat();
    Vector forward;
    rotation->GetColumn(2, forward);
    Quaternion target(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    Quaternion orientation = *MobilePhysics()->GetQuaternion();

    int reversing = 0;
    Vector direction = forward;
    Vector velocity = m_vel;
    if (forward.Dot(velocity) < 0.0f)
        reversing = 1;
    Vector up(0.0f, 1.0f, 0.0f);

    if (grounded == 4) {
        if (i_1dc == 1) {
            i_1e0++;
        } else {
            i_1dc = 1;
            i_1e0 = 0;
        }
        return;
    }

    m_angMomentum *= 0.8f;
    m_angVel *= 0.8f;
    m_accum108 *= 0.8f;

    if (grounded < 2) {
        if (i_1dc == -1)
            return;
        if (i_1dc == 0) {
            i_1e0++;
            direction = m_airborneForward;
        } else {
            i_1dc = 0;
            i_1e0 = 0;
            m_airborneOrientation = orientation;
            direction = m_vel;
            direction.y = 0.0f;
            if (direction.x == 0.0f && direction.z == 0.0f) {
                direction = forward;
                direction.y = 0.0f;
            }
            if (reversing)
                direction *= -1.0f;
            m_airborneForward = direction;
        }

        if (racer->m_flags & 4) {
            up = racer->m_magnaTrack.m_up;
        } else if (gpRaceData->m_terrain) {
            Vector point = *MobilePhysics()->GetPosition();
            Vector support;
            Vector normal;
            if (static_cast<cTerrain2 *>(gpRaceData->m_terrain)->GetSupportPoint(point, support, normal))
                up = normal;
        }
        target.CreateLineOfSightOri(direction, Vector(0.0f, 0.0f, 0.0f), up, 0);

        Vector carUp;
        rotation->GetColumn(1, carUp);
        float dx = carUp.x * up.x;
        float dy = carUp.y * up.y;
        float dz = carUp.z * up.z;
        float alignment = dx + dy + dz;
        if (alignment < 0.0f)
            alignment = 0.0f;
        orientation.LinearInterpolatation(target, orientation, (1.0f - alignment) * 0.08f);
    } else {
        if (i_1dc == 1) {
            i_1e0++;
        } else {
            i_1dc = 1;
            i_1e0 = 0;
        }
        if (m_vel.Dot(forward) < 0.3f)
            return;
        float lengthSquared = contactNormal.GetLengthSquared();
        float length = (float)sqrt(lengthSquared);
        if (length < 0.01f)
            return;
        contactNormal *= 1.0f / length;
        target.CreateLineOfSightOri(forward, Vector(0.0f, 0.0f, 0.0f), contactNormal, 0);
        orientation.LinearInterpolatation(target, orientation, 0.08f);
    }
    MobilePhysics()->SetOrientation(orientation);
}

// cLegoCar::ProcessSounds()  (OG 0x00444db0, 0x3af; PS2 ProcessSounds__8cLegoCarFv 0x002874d0) -- per-frame
// car audio. Sound 0 (engine) and sound 1 (second engine layer) get a pitch from the best wheel speed and a
// volume per drive state (+0x228); sound 2 is the skid, whose level ramps up while the best wheel slips and
// decays after (wheel kind 13 has none); sound 3 is the rage loop, faded in and out by f_268 as the racer's
// rage strength comes and goes, with sound 4 the one-shot sting when the rage starts.
// The PS2 twin is an earlier tuning (its state-0 volumes still come from f_224); the PC listing decides.
// Every divisor below is a reciprocal in the TU's own .rdata (1/80 0x00531680 ... 1/1024 0x00531668):
// VC6 turns `x / k` into a multiply by a pooled 1/k, the PS2 keeps the div.s.
// The f_224 volume terms are TWO statements (product, then `/ 5.0f + ...`): written as one expression VC6
// folds 0.1f * (1/5) into one constant, while the OG keeps both multiplies (fmul 0.1, fmul 0.2).
void cLegoCar::ProcessSounds()
{
    float vol1 = 0.8f;
    float speed = bestSpeed;
    float slip = bestSlip;
    float skid = skidLevel;
    float revs = speed / 80.0f;
    float vol0 = 0.8f - revs;

    if (stateSelector == 1 || stateSelector == 2) {
        float pitch = speed / 85.0f;
        soundObjects[0]->SetPitch(0.75f + pitch);
        soundObjects[1]->SetPitch(revs + 0.6f);
    } else if (stateSelector == 0) {
        revs = speed / 90.0f;
        soundObjects[0]->SetPitch(revs + 0.7f);
        soundObjects[1]->SetPitch(revs + 0.3f);
    } else if (stateSelector == 6) {
        vol0 = 0.0f;
        vol1 = f_224 * 0.1f;
        vol1 = vol1 / 5.0f + speed / 60.0f;
        soundObjects[0]->SetPitch(speed / 85.0f + 0.8f);
        soundObjects[1]->SetPitch(speed / 90.0f + 0.5f);
    } else {
        if (stateSelector == 5) {
            vol0 = f_224 * 0.2f;
            vol0 = vol0 / 5.0f + speed / 200.0f;
            vol1 = f_224 * 0.1f;
            vol1 = vol1 / 5.0f + speed / 128.0f;
        }
        float pitch = speed / 85.0f;
        soundObjects[0]->SetPitch(0.8f + pitch);
        soundObjects[1]->SetPitch(revs + 0.5f);
    }
    soundObjects[0]->SetVol(vol0, vol0);
    soundObjects[1]->SetVol(vol1, vol1);
    soundObjects[0]->StartSound();
    soundObjects[1]->StartSound();

    if (kindDescriptor->m_kind != 13) {
        if (slip >= 3.0f) {
            if (skid < 0.6f)
                skid += 0.1f;
            else
                skid = 0.6f;
            float pitch = (slip - 3.0f) / 1024.0f;
            soundObjects[2]->SetPitch(0.8f + pitch);
            float vol = skid + 0.4f;
            soundObjects[2]->SetVol(vol, vol);
            soundObjects[2]->StartSound();
        } else if (skid <= 0.0f) {
            soundObjects[2]->StopSound();
        } else {
            skid -= 0.2f;
        }
    }
    skidLevel = skid;

    float rage = racer->m_rageStrength;
    if (rage > 0.0f) {
        if (f_268 == 0.0f && rage > 0.25f)
            soundObjects[4]->StartSound();
        f_268 += 0.1f;
        if (f_268 > 1.0f)
            f_268 = 1.0f;
    } else {
        f_268 -= 0.1f;
        if (f_268 < 0.0f)
            f_268 = 0.0f;
    }
    if (f_268 > 0.0f) {
        soundObjects[3]->StartSound();
        float vol = f_268 * 0.7f;
        soundObjects[3]->SetVol(vol, vol);
    } else {
        soundObjects[3]->StopSound();
    }
}

// cLegoCar::StopSounds()  (OG 0x00445160, 0x46; PS2 StopSounds__8cLegoCarFv 0x00287a10, 0x88)
// -- silence the car: call slot 14 on each of its five sound handles, then clear the sound-state word.
//
// NAME PINNED BY LINK ORDER in 18b, before this body was read: PS2 has ProcessSounds 0x002874d0
// IMMEDIATELY followed by StopSounds 0x00287a10, and the PC has ProcessSounds 0x00444db0 (ending
// 0x0044515f) IMMEDIATELY followed by this. Same adjacency in both binaries, `Fv` matches the bare `ret`,
// and DisableCar's tail call reaches it with no arguments.
//
// SIZE 0x46 RE-DERIVED: bare `ret` at 0x004451a5, then 10 bytes of 90 to cCarShellManager::cCarShellManager
// at 0x004451b0. One function fills the 81-byte gap; unlike the last three holes there is nothing else in it.
//
// **+0x27c IS SKIPPED, AND THAT IS THE OG's DOING, NOT A TRANSCRIPTION SLIP.** The handles run
// +0x26c, +0x270, +0x274, +0x278 and then jump straight to +0x280. Whatever occupies +0x27c is either not
// a sound handle or is deliberately left playing. Written out as five separate calls rather than a loop
// for exactly that reason -- a stride-4 loop would be wrong.
void cLegoCar::StopSounds()
{
    soundObjects[0]->StopSound();
    soundObjects[1]->StopSound();
    soundObjects[2]->StopSound();
    soundObjects[3]->StopSound();
    soundObjects[5]->StopSound();   // [4] (+0x27c) skipped -- the OG's own choice, see above

    skidLevel = 0;
}

// cLegoCar::DisableCar()  (OG 0x00444370, 0xc4; PS2 DisableCar__8cLegoCarFv 0x002865c0, 0x1e0)
// -- park the car: set the three "disabled" flag bits and kill collision on the chassis, then do the same
// to each of the four wheels, then stop its sounds.
//
// FOUND BY THE GAP MAP, but include/LegoNormalRacer.h had ALREADY anchored the address on a `cLegoCar_view`
// (DisableCar 0x00444370, EnableCar 0x00444440). Declared on the real cLegoCar here, as that header's own
// comment prescribes for functions whose bodies exist.
//
// SIZE 0xc4 RE-DERIVED: bare `ret` at 0x00444433, then 12 bytes of 90 to EnableCar at 0x00444440.
// `ret` with no immediate = ZERO stack args, matching the oracle's `Fv`.
//
// THE WHEEL ARRAY IS THE MIRROR'S: +0x1c0, four pointers, exactly as SndCalcBestWheelSpeed above walks it.
// The tail call is 0x00445160 = StopSounds -- name pinned by LINK ORDER (PS2 ProcessSounds 0x002874d0 is
// immediately followed by StopSounds 0x00287a10; the PC has ProcessSounds 0x00444db0 ending 0x0044515f
// immediately followed by 0x00445160), plus the no-arg call shape, plus the semantic fit.
void cLegoCar::DisableCar()
{
    m_State.SetSleepingRender(1);
    m_State.SetFlag1(1);
    m_State.SetSleepingUpdate(1);
    cCollisionSystem::DisableCollisions(m_collObj);

    for (int i = 0; i < 4; i++) {
        cLegoWheel *wheel = wheels[i];
        wheel->m_State.SetSleepingRender(1);
        wheel->m_State.SetFlag1(1);
        wheel->m_State.SetSleepingUpdate(1);
        cCollisionSystem::DisableCollisions(wheel->m_collObj);
    }

    StopSounds();
}

// cLegoCar::EnableCar()  (OG 0x00444440, 0xe8; PS2 EnableCar__8cLegoCarFv 0x002867a0, 0x25c)
// -- bring the car back: clear the three "disabled" bits and re-enable collision on the chassis, do the
// same per wheel, then re-seat the physics sub-object from the source object at +0x1bc and re-apply the
// scale.
//
// NOT A PURE MIRROR OF DisableCar, and two of the differences were NOT predicted before reading:
//   (1) the per-wheel bit-3 clause is GUARDED -- `mov ecx,[esi+0x1d0]; cmp dword [ecx],8; jg` skips just
//       that clause (not the whole body) when the int behind +0x1d0 exceeds 8. The car's own bit-3 clause
//       has no such guard.
//   (2) there is a four-vcall TAIL that DisableCar has no counterpart for.
//
// SIZE 0xe8 RE-DERIVED: bare `ret` at 0x00444527, then 8 bytes of 90 to the next function at 0x00444530
// (which is `ret 4` and calls DetatchAllBricks 0x0043f4a0 -- DamageCar, still unrowed).
// `ret` with no immediate = ZERO stack args, matching the oracle's `Fv`.
void cLegoCar::EnableCar()
{
    m_State.SetSleepingRender(0);
    m_State.SetFlag1(0);
    m_State.SetSleepingUpdate(0);
    cCollisionSystem::EnableCollisions(m_collObj);

    for (int i = 0; i < 4; i++) {
        cLegoWheel *wheel = wheels[i];
        if (kindDescriptor->m_kind <= 8)   // descriptor dword[0] = the vehicle-kind enum (U-2)
            wheel->m_State.SetSleepingRender(0);
        wheel->m_State.SetFlag1(0);
        wheel->m_State.SetSleepingUpdate(0);
        cCollisionSystem::EnableCollisions(wheel->m_collObj);
    }

    // The physics subobject @+0x58 (cMobilePhysics slots 9 / 8), re-seated from the racer.
    MobilePhysics()->SetOrientation(*racer->GetOrientation());
    MobilePhysics()->SetPosition(*racer->GetPosition());
    RequestKillMotion(4.0f * cAtomPhysics::PhysicsDeltaTime);
}

// [inferred] view of an object vcalled on its slot-13 (vtable +0x34) leg. TWO call sites use it, on two
// DIFFERENT fields: NotifyPitFix below on the pit object at +0x280, and DamageChassis here on the
// object at +0x28c. Declared once, up here, so the earlier of the two functions can see it -- minting a
// second identical view would have created a duplicate symbol for one slot.
// (sPitFixView -> UNIFIED 30.11.2026: both receivers are cLegoCar::soundObjects[] entries, [5] pit hum and
// [8] chassis broken, and slot 13 is cSoundEffect::StartSound.)

// cLegoCar::DamageChassis(float)  (OG 0x00444530, 0x49)  [LR2.MAP name]
// -- take `dmg` off the chassis health, and if that empties it, zero the field, blow every brick off the
// car, and tell the object at +0x28c.
//
// **NOT DamageCar, THOUGH I BANKED IT AS THAT LAST TICK.** 18c recorded this address as
// `cLegoCar::DamageCar(float) [inferred -- one signal short]` because the PS2 link order could not
// corroborate it. Decompiling the PS2 twin DamageCar__8cLegoCarFf 0x00286ce0 settled it: that function's
// FINAL BLOCK is exactly this code, but it also has a first half -- a DetatchNextBrick loop -- that this
// 0x49 does not contain. `references_to` then closed it: DetatchNextBrick 0x0043f4e0 has exactly ONE
// caller, 0x00444906, and this function has exactly ONE caller, 0x00444954 -- both inside the SAME
// function starting at **0x004447f0**, which opens with the twin's two guards verbatim. So 0x004447f0 IS
// DamageCar and this is its OUTLINED TAIL, the same parent/leaf split as SetBricks in
// LegoCarBricks.cpp. LR2.MAP names it among the functions PS2 dropped.
//
// SIZE 0x49 RE-DERIVED: `ret 4` at 0x00444576, then 7 bytes of 90 to RepairChassis at 0x00444580.
//
// The `fst` before the `fcomp` is store-then-branch: the new health is written unconditionally and only
// then tested, so the source computes it into a local, stores it, and compares the LOCAL -- reloading the
// field would emit a second `fld`. The `mov [esi+0x2bc],0` sits between the `push` and the `call`, the
// usual POST-PUSH scheduling.
//
// +0x28c's slot 13 (+0x34) is the same slot sPitFixView above already names, so that view is reused rather
// than minting a second identical one. Note +0x2a8 -- the pit-fix latch NotifyPitFix sets -- is what gates
// this whole path from inside DamageCar: a car being repaired takes no damage.
void cLegoCar::DamageChassis(float dmg)
{
    float health = chassisHp - dmg;
    chassisHp = health;

    if (health <= 0.0f) {
        chassisHp = 0.0f;
        brickManager->DetatchAllBricks(5.0f);
        soundObjects[8]->StartSound();   // chassis-broken sound
    }
}

// cLegoCar::RepairTheCarTotally()  (OG 0x004445a0, 0x3d; PS2 RepairTheCarTotally__8cLegoCarFv 0x00286a30)
// -- put the whole car back together: restore the chassis-health float from its stored maximum, then keep
// asking the brick manager for the next detached brick until it says there are none left, staggering each
// re-attachment 0.3s further out so the bricks fly back on in sequence rather than all at once.
//
// NAME PINNED THREE WAYS, not by proximity alone: (1) LR2.MAP puts RepairTheCarTotally at PS2 0x00286a30
// IMMEDIATELY AFTER RepairChassis at 0x00286a20 -- the same adjacency the PC has (0x00444580 then this),
// so two independent link orders agree; (2) the mangling `__8cLegoCarFv` is NO-ARG, matching the bare `ret`
// (0 stack args) rather than `ret 4`; (3) the body is the repair itself. The other repair-family candidate,
// PinkEffectRepair, sits 0x440 further on at PS2 0x00286e70 and is not adjacent to anything here.
//
// FIELDS: +0x2bc is the chassis-health float that the byte-DONE RepairChassis (in src/racer/LegoRacer.cpp)
// ADDS into -- this function assigns it wholesale from +0x2b0, which is therefore the full-health value.
// +0x298 is the cCarBrickManager*; the call is 0x0043f520 = AttatchNextBrick(float), already declared
// returning `int`, which is exactly what the OG's `test eax,eax` consumes.
//
// DO-WHILE, NOT WHILE: there is no pre-test -- the first instruction of the loop is the argument load at
// 0x004445b8 and the only branch is the `jnz` back to it. The `fadd` of 0.3f is also placed BEFORE the
// `test eax,eax` (the timer is dead once the loop exits, so the add is free to float above the test).
// 0x0052fa18 = 0.3f, read out of .rdata this tick; 0x0052fa14 = 0.15f re-confirmed alongside it.
void cLegoCar::RepairTheCarTotally()
{
    float when = 3.0f;

    chassisHp = f_2b0;

    int more;
    do {
        more = brickManager->AttatchNextBrick(when);
        when = when + 0.3f;
    } while (more != 0);
}


// cLegoCar::NotifyPitFix(float)  (OG 0x004445e0, 0x62; PS2 NotifyPitFix__8cLegoCarFf 0x286a90) -- start a pit
// fix: if the cooldown (+0x2ac) has expired (==0), poke the pit object (+0x280, slot 13); re-arm the cooldown
// (+0x2ac = m_cMaxPitTimer); and if no fix is already running (+0x2a8 == 0) latch it (+0x2a8 = 0.1, +0x2a4 = t)
// and kick FixCar(t).
void cLegoCar::NotifyPitFix(float t)
{
    if (f_2ac == 0.0f)
        soundObjects[5]->StartSound();   // pit-hum sound
    f_2ac = m_cMaxPitTimer;
    if (f_2a8 == 0.0f) {
        f_2a8 = 0.1f;
        f_2a4 = t;
        FixCar(t);
    }
}

// cLegoCar::FixCar(float)  (OG 0x00444650, 0x171; PS2 FixCar__8cLegoCarFf, 368 bytes)
// -- spend a budget of repair `t` on the car: first top the CHASSIS up to the +0x2b8 threshold via
// RepairChassis, then spend whatever is left re-attaching bricks one at a time, each one costing +0x2c0
// worth of health and going back on 0.1s further out than the last.
//
// FOUND BY THE GAP MAP, but the header had already anchored it: include/LegoCar.h carried
// `void FixCar(float t); // 0x00444650 (declared-only; called by NotifyPitFix)` -- so reading the header
// before the binary named the target before a single byte was read. No header change was needed.
//
// SIZE 0x171 RE-DERIVED: `ret 4` at 0x004447be, then 15 bytes of 90 to PlayAttatchBrickSound at
// 0x004447d0. `ret 4` = ONE stack arg, matching the `Ff` mangling.
//
// FRAME IS AN EXACT FIT: `sub esp,0x10` = FOUR locals (target, nextBrickAt, when, end) -- and the fifth
// working value REUSES THE INCOMING ARGUMENT SLOT [esp+0x18]. That is why `t` is assigned twice below:
// once as the leftover repair budget, then again as the running health cursor. Writing it as a fresh
// local would add 4 frame bytes the OG does not have.
//
// FIELDS: +0x2b0 full health, +0x2b8 the chassis/brick split point, +0x2bc current health (the same field
// RepairChassis adds into and RepairTheCarTotally resets), +0x2c0 health per brick, +0x298 the
// cCarBrickManager whose +0x70 is an INT count (note the `fild`, not `fld`).
//
// TWO MIN/CLAMP IDIOMS, both store-then-branch rather than a branchy max: `fst [esp+4]` then `fcomp`
// leaves the value stored and replaces it only on the losing arm; `fcom` (NON-popping) then
// `fstp st0` + `fld` on the losing arm is the same trick with the value still in st(0).
void cLegoCar::FixCar(float t)
{
    if (chassisHp == f_2b0)
        return;

    // Phase 1: the chassis, but only up to the split point.
    if (chassisHp < f_2b8) {
        float amt = t;
        if (t + chassisHp > f_2b8)
            amt = f_2b8 - chassisHp;
        RepairChassis(amt);
        t = t - amt;
    }

    if (t == 0.0f)
        return;

    // Phase 2: the bricks. `target` is where health ends up; the cursor walks from the current health to
    // it in +0x2c0-sized steps, attaching a brick each time it crosses the next multiple.
    // ONE read of +0x2bc feeding BOTH uses: the OG does `fld [esi+0x2bc]; fld st(0)`, keeping the
    // duplicate on the FPU stack across the compare. Reading the field twice emits two `fld`s and was
    // the only divergence in the first compile (96.3%).
    float cur = chassisHp;
    float target = cur + t;
    if (target > f_2b0)
        target = f_2b0;

    t = cur - f_2b8;                                            // the cursor, in the ARG slot
    float end  = target - f_2b8;
    float next = (float)brickManager->m_attachedCount * f_2c0;
    float when = 3.0f;

    while (t != end) {
        float step = end - t;
        if (step > f_2c0)
            step = f_2c0;
        t = t + step;
        if (t > next) {
            brickManager->AttatchNextBrick(when);
            next = next + f_2c0;
            when = when + 0.1f;
        }
    }

    chassisHp = target;
}

#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float gMinSndWheelSpeed = 12.0f;   // 0x00530928

// cLegoCar::PreventCollisionImpulse(cCollisionInfo*)  (OG 0x00444d30, 0x31;
// PS2 PreventCollisionImpulse__8cLegoCarFP14cCollisionInfo 0x00287410, 0x4c)
// -- of the two parties in the collision record, pick the one that is NOT this car and tell it (slot 15)
// about the tag at 0x00577030 together with this car's +0x164. Returns 0.
//
// NAME PINNED BY BRACKETING, the 18f-strength form: the PC runs RequestKillMotion 0x004449e0 -> [the
// 0x00444a00 function] -> THIS -> GetSurfaceGrip 0x00444d70, and the PS2 runs RequestKillMotion 0x00286f40
// -> CollisionCallBack 0x00286f60 -> PreventCollisionImpulse 0x00287410 -> GetSurfaceGrip 0x00287460.
// Same slot, same neighbours on BOTH sides. Plus `ret 4` = ONE stack arg, matching `FP14cCollisionInfo`.
//
// SIZE 0x31 RE-DERIVED: `ret 4` at 0x00444d5e, then 15 bytes of 90 to GetSurfaceGrip at 0x00444d70.
// The `xor eax,eax` immediately before the epilogue is a deliberate `return 0`, not dead code -- so the
// return type is int, which the mangling does not encode.
//
// info->bodyA / bodyB are the two colliding physics bodies, each with its owning object at +0x04; the
// code takes the first owner, and if that IS this car it takes the second instead, then sends it
// LRMSG_HitRacer (cObject slot 15 = ProcessMessage) with this car's racer as the parameter.
//
// THE `add ecx,-0x58` IS EXPLAINED (U-1, 30.11.2026): this overrides cMobilePhysics slot 13, a
// secondary-only virtual, so `this` arrives as the +0x58 subobject; converting it to cObject* for the
// comparison is the -0x58, and `racer` (+0x1bc) is emitted [ecx+0x164]. BYTE-IDENTICAL against members.
// `this == other` (not `other == this`) is the operand order that gives retail's `cmp ecx,eax`.
int cLegoCar::PreventCollisionImpulse(cCollisionInfo *info)
{
    void *arg = racer;
    cObject *other = info->bodyA->m_owner;
    if (this == other)
        other = info->bodyB->m_owner;
    other->ProcessMessage(LRMSG_HitRacer, arg);
    return 0;
}

// cLegoCar::DamageCar(float)  (OG 0x004447f0, 0x170; PS2 DamageCar__8cLegoCarFf 0x00286ce0, 0x190)
// -- take `dmg` off the car. While health is still above the chassis/brick split point +0x2b8, the damage
// is paid in BRICKS: walk a cursor down from the current surplus to the new one in +0x2c0-sized steps,
// blowing one brick off each time the cursor crosses the next brick's threshold. Whatever damage is left
// over once the bricks are gone (or all of it, if health was already below the split) goes to the chassis
// through the outlined DamageChassis.
//
// TWO GUARDS, TAKEN VERBATIM FROM THE TWIN (18e): return if health is not strictly positive, and return if
// +0x2a8 -- the pit-fix latch NotifyPitFix sets -- is non-zero. **A car being repaired takes no damage.**
//
// SIZE 0x170 RE-DERIVED: `ret 4` at 0x0044495d, and PinkEffectRepair starts immediately at 0x00444960 with
// NO padding. `ret 4` = ONE stack arg, matching `Ff`.
//
// FRAME `sub esp,0x10` = FOUR locals (nh, spend, next, end) -- and **the incoming argument slot [esp+0x18]
// is REUSED as the fifth working value, the cursor**, which is why `dmg` is reassigned mid-function. The
// same shape FixCar uses; a fresh local would add 4 frame bytes the OG does not have.
//
// `spend` is initialised to 0.0f BEFORE the split test and re-assigned to `dmg` on the else path -- that is
// the OG's own hoist (`mov [esp+8],0` at 0x0044482e sits above the compare, and 0x00444934 restores it),
// not a tidy-up of mine.
//
// The step clamp is store-then-branch ON THE FPU STACK with no memory temp: `fld cursor; fsub end; fcom
// [+0x2c0]` keeps the difference in st(0) and only the losing arm replaces it. Same idiom as FixCar.
// mgr+0x70 is the attached-brick COUNT (AttatchBrickToCar increments it) and is an INT -- note `fild`.
void cLegoCar::DamageCar(float dmg)
{
    if (chassisHp <= 0.0f)
        return;
    if (f_2a8 != 0.0f)
        return;

    float spend = 0.0f;
    float nh = chassisHp - dmg;

    if (chassisHp >= f_2b8) {
        // Damage deep enough to eat past the last brick: clamp, and remember the overflow for the chassis.
        if (nh < f_2b8) {
            spend = f_2b8 - nh;
            nh = f_2b8;
        }

        dmg = chassisHp - f_2b8;                                 // the cursor, in the ARG slot
        float end  = nh - f_2b8;
        float next = (float)(brickManager->m_attachedCount - 1) * f_2c0;

        while (dmg != end) {
            float step = dmg - end;
            if (step > f_2c0)
                step = f_2c0;
            dmg = dmg - step;
            if (dmg <= next) {
                brickManager->DetatchNextBrick(5.0f);
                next = next - f_2c0;
            }
        }

        chassisHp = nh;
    } else {
        spend = dmg;
    }

    if (spend != 0.0f)
        DamageChassis(spend);
}

// cLegoCar::ZeroKineticEnergy()  (OG 0x004449a0, 0x34; PS2 ZeroKineticEnergy__8cLegoCarFv 0x00286ed0, 0x64)
// -- kill all motion: run the base cCar version, then zero each of four sub-objects' physics, then clear
// the counter at +0x19c.
//
// THE TWIN NAMED BOTH UNKNOWNS AT ONCE. Decompiling PS2 0x00286ed0 gives `ZeroKineticEnergy__4cCarFv()` as
// its first call, which resolves **0x004c80d0 = cCar::ZeroKineticEnergy()** -- an address that had no row
// and appeared nowhere in the tree. LR2.MAP then corroborates it (`ZeroKineticEnergy__4cCarFv`, Car.cpp,
// PS2 0x00221250). It is declared NON-VIRTUAL in Car.h because Car.h's own reasoning already places it on
// the cMobilePhysics SECONDARY vtable; the PC reaches it here as an explicitly qualified base call, which
// is a direct call and not a vcall.
//
// SIZE 0x34 RE-DERIVED: bare `ret` at 0x004449d3, then 12 bytes of 90 to RequestKillMotion at 0x004449e0.
//
// THE +0x168 / +0x1c0 "DISCREPANCY" IS RESOLVED (U-1, 30.11.2026): this is an override of the
// cMobilePhysics secondary-only virtual slot 19, so `this` arrives as the +0x58 subobject and every member
// displacement is 0x58 lower -- wheels (+0x1c0) is emitted as [ebx+0x168] and f_1f4 as [ebx+0x19c]. The
// PS2 twin's +0x1c0 was the same array all along. The wheel call is a real vcall of slot 19 through each
// wheel's own +0x58 subobject (`lea ecx,[eax+0x58]` / `mov edx,[eax+0x58]`).
void cLegoCar::ZeroKineticEnergy()
{
    cCar::ZeroKineticEnergy();

    for (int i = 0; i < 4; i++)
        wheels[i]->ZeroKineticEnergy();

    f_1f4 = 0;
}

// cLegoCar::PinkEffectRepair()  (OG 0x00444960, 0x3e; PS2 PinkEffectRepair__8cLegoCarFv 0x00286e70, 0x54)
// -- the cheat/pickup repair: if the chassis is currently ABOVE the brick split point, take the surplus off
// with DamageCar and immediately hand the same amount back through FixCar, which re-attaches bricks as it
// spends. Net health is unchanged; what it buys is FixCar's staggered re-attachment animation.
//
// NAME PINNED BY LINK ORDER, three ways: PS2 has DamageCar 0x00286ce0 (0x190) immediately followed by
// PinkEffectRepair 0x00286e70, and the PC has DamageCar 0x004447f0 (0x170) immediately followed by this at
// 0x00444960 -- adjacent with NO padding in either binary. `Fv` matches the bare `ret`. And the body calls
// exactly DamageCar and FixCar, which is what a repair effect would do.
//
// SIZE 0x3e RE-DERIVED: bare `ret` at 0x0044499d, then 2 bytes of 90 to ZeroKineticEnergy at 0x004449a0.
//
// `push ecx` is the whole prologue, so there is exactly ONE 4-byte local -- the delta. `push edi` sits
// INSIDE the guarded block (0x00444983), a lazily-saved callee register on the taken path only, the same
// shape DisableCar uses for ebx/ebp.
//
// **THE DamageCar CALL DOES NOT RELOAD ecx** -- it is still `this` from the prologue, so the OG pushes the
// argument and calls straight through. FixCar, one instruction later, DOES reload it. Transcribed as two
// ordinary member calls; MSVC reproduces both.
void cLegoCar::PinkEffectRepair()
{
    if (chassisHp >= f_2b8) {
        float d = chassisHp - f_2b8;
        DamageCar(d);
        FixCar(d);
    }
}

// The sound engine's floor for wheel speed: below 12 units/s the engine note does not drop further.

// The TU's own absolute-value helper [inferred]: clears the float's sign bit rather than calling fabs().
// The separate-int form (MeshFAbs/OBoxFAbs shape) scores 86.1 in SndCalcBestWheelSpeed vs 75.9 for the
// in-place and union forms. OPEN: the OG copies the argument with fld/fstp and reuses that slot for the
// masked int; no helper spelling tried reproduces the FPU round trip.
static inline float CarFAbs(float f)
{
    int i = FloatBits(f) & 0x7fffffff;
    return BitsToFloat(i);
}


// cLegoCar::SndCalcBestWheelSpeed()  (OG 0x00444280, 0x8d; PS2 SndCalcBestWheelSpeed__8cLegoCarFv 0x2864e0)
// -- twin of SndCalcBestWheelSlip below, one entry earlier in the TU: when the car is on the ground
// (+0x204 == 0) the sound's wheel-speed level (+0x25c) is the max |speed| (+0x260) over the FOUR wheels
// (ptr array @+0x1c0), each clamped up to 12.0 first; otherwise 0. Note the two comparisons are written in
// OPPOSITE directions (`s < min` then `best < s`), matching the OG -- the slip twin uses `slip > best`.
// The absolute value is NOT fabs(): the OG masks the sign bit through memory
// (fstp/mov/and 0x7fffffff/mov/fld), i.e. the source type-puns the float and clears bit 31. Writing
// fabs() emits the single `fabs` instruction and cannot match.
void cLegoCar::SndCalcBestWheelSpeed()
{
    if (i_204 != 0) {
        bestSpeed = 0.0f;
        return;
    }
    float best = 0.0f;
    for (int i = 0; i < 4; i++) {
        float s = CarFAbs((wheels[i]->m_f260));
        if (s < gMinSndWheelSpeed)
            s = gMinSndWheelSpeed;
        if (s > best)
            best = s;
    }
    bestSpeed = best;
}

// cLegoCar::SndCalcBestWheelSlip()  (OG 0x00444310, 0x53; PS2 SndCalcBestWheelSlip__8cLegoCarFv 0x286560) --
// when the car is on the ground (+0x204 == 0), the sound's wheel-slip level (+0x260) is the max slip (+0x284)
// of the two wheels (ptr array @+0x1c8), floored at 0; otherwise 0.
void cLegoCar::SndCalcBestWheelSlip()
{
    if (i_204 != 0) {
        bestSlip = 0.0f;
        return;
    }
    float best = 0.0f;
    for (int i = 0; i < 2; i++) {
        float slip = wheels[i + 2]->m_f284;
        if (slip > best)
            best = slip;
    }
    bestSlip = best;
}

// cLegoCar::GetSurfaceGrip()  (OG 0x00444d70, 0x3e; PS2 GetSurfaceGrip__8cLegoCarFv 0x287460) -- surface grip
// Combine surface traction, racer grip loss, and wheel load, then cap the resulting grip.
float cLegoCar::GetSurfaceGrip()
{
    float loss = racer->m_gripLoss;
    float g = (1.0f - loss) * m_surfaceProps->m_f00;
    float wheelLoad = f_21c;
    wheelLoad *= 0.5f;
    g += wheelLoad;
    if (g > 1.2f)
        g = 1.2f;
    return g;
}

// cCarShellManager::FatalIfInitialised() const  (OG 0x004451e0, 0x26 bytes; PS2 0x00287b30)
// Assert the shell manager has been shut down: if ANY of the four owned pointers is still live, abort
// with Fatal(). Field order is the OG's test order (+0x4, +0x0, +0x14, +0xc) = PS2 [1],[0],[5],[3].
// VC6 keeps FatalIfInitialised out-of-line so the dtor below emits a real (tail) CALL
// rather than inlining the four tests -- the documented VC6 lever (no __declspec(noinline) in MSVC6).
// cCarShellManager::cCarShellManager()  (OG 0x004451b0, 0x19 bytes; PS2 0x00287aa0)
// Trivial ctor: zero the seven owned fields. NOT the cObject eObjType-byval floor -- this class is a plain
// aggregate with no base ctor call. `this` copied to a reg first, one xor'd zero reused for every store.
cCarShellManager::cCarShellManager()
{
    m_numObjects = 0;
    m_objects    = 0;
    m_carCollObj = 0;
    m_carShell   = 0;
    m_shellObj   = 0;
    m_shell      = 0;
    m_shellSize = 0.0f;
}

void cCarShellManager::FatalIfInitialised() const
{
    if (m_objects != 0 || m_numObjects != 0 || m_shell != 0 || m_carShell != 0)
        Fatal("cCarShellManager Is Not Shutdown.");
}

// cCarShellManager::FatalIfShutdown() const  (OG 0x00445210, 0x26 bytes)  [name ATTESTED t232]
// The mirror of FatalIfInitialised: abort if the manager holds NO live pointers at all. PS2 inlines this
// exact test into cCarShellManager::ShutDownObject 0x00287d50 (p[1]==0 && p[0]==0 && p[5]==0 && p[3]==0
// -> Fatal), so it has no ADDRESSED oracle entry -- but the ADDRESS-LESS symbol list names it
// `FatalIfShutdown__16cCarShellManagerCFv` against Lego Car.cpp. The previous note reasoned from the
// inlining straight to "no PS2 symbol to name it by"; that is the error -- inlining removes the ADDRESS.
void cCarShellManager::FatalIfShutdown() const
{
    if (m_objects == 0 && m_numObjects == 0 && m_shell == 0 && m_carShell == 0)
        Fatal("cCarShellManager Is Not Initialised.");
}

// cCarShellManager::ShutDownObject()  (OG 0x004453f0, 0x51 bytes; PS2 0x00287d50)
// Tear the shell down: assert it IS initialised, hand the collision shell + object back to the collision
// system, free the brick array, detach the shell from the collision object, then null all six fields.
// Field order below is the OG's STORE order (+0x14, +0x4, +0x0, +0x8, +0xc, +0x10) -- MSVC keeps the two
// `lea`d pointers (edi=+0x14, ebx=+0x10) live across the calls, so the stores bracket the pops.
void cCarShellManager::ShutDownObject()
{
    FatalIfShutdown();
    cCollisionSystem::FreeMemory(m_shell);
    DeleteBricks();
    cCollisionSystem::Delete(m_shellObj);
    // ChangeShell is a dead-`this` MEMBER invoked on the singleton -> `mov ecx,[pCollisionSystem]`.
    // pCollisionSystem is typed ciCollisionSystem*; `this` is unused by the callee, so the cast records
    // the call shape without asserting the singleton's exact type.
    ((cCollisionSystem *)pCollisionSystem)->ChangeShell(m_carCollObj, m_carShell);
    m_shell      = 0;
    m_objects    = 0;
    m_numObjects = 0;
    m_carCollObj = 0;
    m_carShell   = 0;
    m_shellObj   = 0;
}

// cCarShellManager::DetachBrick(int)  (OG 0x00445450, 0x51 bytes; PS2 0x00287df0)
// Drop the brick at `idx`: bounds-assert, null the slot in the brick array (+0x4), regenerate the
// collision shell's bounding box from the surviving bricks, then re-fit the shell.
// Bound is inclusive of count+1 (the OG Fatals only when idx > *this + 1), matching the PS2 twin.
void cCarShellManager::DetachBrick(int idx)
{
    if (idx < 0 || idx > m_numObjects + 1)
        Fatal("Bad Brick Index.");
    m_objects[idx] = 0;
    cCollisionSystem::GenerateBoundingBox(m_shell, m_objects, m_numObjects, &m_boxMin, &m_boxMax);
    SetShellSize();
}

// cCarShellManager::~cCarShellManager()  (OG 0x004451d0, 0x5 bytes; PS2 __dt__ 0x00287ad0)
// The whole dtor is the shutdown assert; MSVC tail-calls it, so the function is a single `jmp`.
// (PS2 folds dtor + deleting-dtor into one flag-taking function; MSVC splits them, and the caller at
// 0x0043f36c does `call ~dtor; push this; call operator delete` explicitly.)
cCarShellManager::~cCarShellManager()
{
    FatalIfInitialised();
}

// cCarShellManager::SetBricks(cLegoCarBrick**, int)  (OG 0x00445240, 0x92 bytes)  [name ATTESTED t232 --
// `SetBricks__16cCarShellManagerFPP13cLegoCarBricki` in the oracle's ADDRESS-LESS symbol list]
// -- allocate the shell's collision-object array and seed it: one slot per brick PLUS a trailing slot for
// the car's own shell (@+0x10), then walk the bricks placing each one's collision object at that brick's
// initial position/orientation and recording it in the array.
//
// NO ORACLE NAME, and the reason is instructive: LR2.MAP lists exactly EIGHT cCarShellManager symbols and
// this is not one of them. PS2 INLINED it into cCarShellManager::InitialiseObject(cLegoCar*) (0x00287b80,
// 0x1cc) -- the same split that already produced FatalIfShutdown and DeleteBricks in
// this file. MSVC outlined it, so a source-level function does exist; only its spelling is unattested.
// Named as the counterpart of DeleteBricks below, which releases the very array this allocates.
// PROVEN OUTLINED, not guessed: references_to gives it exactly ONE caller, 0x0044539a, which lies inside
// 0x004452f0 -- and 0x004452f0 is InitialiseObject (`ret 4` = one arg = cLegoCar*, opens on the
// FatalIfInitialised assert, calls SetShellSize). 0xfd + 0x92 = 0x18f against the twin's 0x1cc.
//
// SIZE 0x92 RE-DERIVED: `ret 0x8` at 0x004452cf, then 14 bytes of 90 to DeleteBricks at 0x004452e0.
// **`ret 0x8` is TWO stack args** -- which is how I know this is NOT InitialiseObject despite sitting in
// InitialiseObject's slot in the link order.
//
// THE MIRROR DID THE WORK: AttachBrick below already establishes this exact idiom -- a Matrix built from
// GetInitOrientation(), then the pCollisionSystem slot-4 PlaceShell with the `1` and `&ori` pushed ACROSS
// the intervening GetInitPosition() call. Written as ONE expression here for the same reason.
// Note the OG re-reads `bricks[i]` three times per iteration rather than hoisting it, so it is spelled out
// three times here; `this` is what gets spilled to a stack slot instead (esi is reused as the counter).
void cCarShellManager::SetBricks(cLegoCarBrick **bricks, int count)
{
    m_numObjects = count + 1;
    m_objects = new cCollisionObject *[(size_t)(count + 1)];
    // The trailing slot holds the car's own collision object, not a brick's.
    m_objects[count] = m_shellObj;

    for (int i = 0; i < count; i++) {
        Matrix ori;
        ori = *(const Quaternion *)bricks[i]->GetInitOrientation();
        cLegoCarBrick *brick = bricks[i];
        pCollisionSystem->UpdatePosition(brick->m_collObj, *brick->GetInitPosition(), ori, 1);
        m_objects[i] = bricks[i]->m_collObj;
    }
}

// cCarShellManager::DeleteBricks()  (OG 0x004452e0, 0xb bytes; __thiscall) -- hand the brick-pointer array
// (@+0x4) back to the engine allocator with a raw ::operator delete (no dtor, no null-check). PS2 inlines this
// into ShutDownObject, so it has no ADDRESSED oracle entry; the ADDRESS-LESS symbol list still names it
// `DeleteBricks__16cCarShellManagerFv` (Lego Car.cpp) [name ATTESTED t232]. Not declared inline,
// so the ShutDownObject call site emits a real CALL rather than folding it in.
void cCarShellManager::DeleteBricks()
{
    delete[] m_objects;
}

// cCarShellManager::InitialiseObject(cLegoCar*)  (OG 0x004452f0, 0xfd; PS2 0x00287b80, 0x1cc)
// -- stand the car's collision shell up: assert we are NOT already initialised, seed the shell's local
// bounding box to a fixed -2..+2 x 0..3 x -2..+2 volume, take the car's collision object and its shell,
// register a new collision object for that shell, then hand the car's bricks to SetBricks, fit the
// box to what came back, and cycle the car's own collision object off and on so the new geometry lands.
//
// IDENTITY CONFIRMED FOUR WAYS (tick 17w): it occupies InitialiseObject's slot in a PC link order that
// reproduces the PS2 order exactly; `ret 4` = ONE stack arg = cLegoCar*; it opens on the byte-DONE
// FatalIfInitialised; and it calls SetShellSize, a cCarShellManager member.
//
// SIZE 0xfd RE-DERIVED: `ret 4` at 0x004453ea, three bytes of 90, ShutDownObject at 0x004453f0.
//
// ARGUMENT ORDER TO THE HELPER -- RE-DERIVED, NOT RECALLED. The caller pushes [mgr+0x60] then [mgr+0x64];
// thiscall pushes RIGHT TO LEFT, so the FIRST push is the LAST parameter. Cross-checked against the
// helper's own frame (sub 0x28 + 2 pushes puts arg1 at [esp+0x34] and arg2 at [esp+0x38]; it reads
// [esp+0x38] into the counter and [esp+0x34] into the array base). Therefore **+0x60 is the COUNT and
// +0x64 is the ARRAY** -- the opposite of the note I was carrying.
//
// EVERY CALLEE IS BYTE-DONE, and the spine had already predicted this call site: CollisionSystem.h's
// ChangeShell comment names 0x004453c9 -- an address inside this very function -- as one of its two PC
// callers. Add / DisableCollisions / EnableCollisions / GenerateBoundingBox are STATIC (the OG sets no
// receiver); ChangeShell is the dead-`this` member invoked on the singleton, hence `mov ecx,[0x00679e34]`
// right before it. That asymmetry is visible in the bytes and the header agrees independently.
//
// THE THREE SCRATCH SLOTS: `sub esp,0xc` is exactly three 4-byte temporaries, written and read back for
// each vector component in turn (the constructed-temporary dance), and REUSED for the second vector --
// disjoint lifetimes, one slot each. Three named float locals is the shape that reproduces it.
void cCarShellManager::InitialiseObject(cLegoCar *car)
{
    FatalIfInitialised();

    // ONE Vector TEMPORARY, REUSED. Plain `float x,y,z` locals do NOT work -- VC6 constant-folds them
    // away and emits three direct immediate stores, costing 16 instructions (65 vs the OG's 81, measured).
    // The OG builds a 12-byte temporary and copies it out dword by dword, which is what `sub esp,0xc` is:
    // exactly one Vector, reused for the second because the lifetimes are disjoint.
    m_boxMin = Vector(-2.0f, 0.0f, -2.0f);
    m_boxMax = Vector(2.0f, 3.0f, 2.0f);

    // The car's own collision object (cMobilePhysics base, +0x60), and its model's shell.
    m_carCollObj = car->m_collObj;
    m_carShell   = (cCollisionShell *)car->m_renderObject->m_model->m_collShell;

    m_shellObj = (cCollisionObject *)cCollisionSystem::Add(m_carShell, 0);
    cCollisionSystem::DisableCollisions(m_shellObj);

    {
        cCarBrickManager *mgr = car->brickManager;
        SetBricks(mgr->m_bricks, mgr->m_brickCount);
    }

    cCollisionSystem::GenerateBoundingBox(m_shell, m_objects, m_numObjects, &m_boxMin, &m_boxMax);
    SetShellSize();
    ((cCollisionSystem *)pCollisionSystem)->ChangeShell(m_carCollObj, m_shell);
    cCollisionSystem::DisableCollisions(m_carCollObj);
    cCollisionSystem::EnableCollisions(m_carCollObj);
}

// cCarShellManager::AttachBrick(int, cLegoCarBrick*)  (OG 0x004454b0, 0xaa bytes; PS2 0x00287e70) —
// attach `brick` at shell slot `idx`: bounds-check the index (Fatal "Bad Brick Index."), record the
// brick's collision object (@brick+0x60; PS2 +0x5c, the expected +4 shift) in the shell array @+0x4,
// build a Matrix from the brick's initial orientation, place that shell in the world at the brick's
// initial position, regenerate the shell bounding box, resize the shell, and cycle the car's collision
// object (@+0x8) off and on so the new geometry is picked up. Body-confirmed vs PS2 0x287e70.
//
// NOTE on the argument interleave: the OG pushes `1` and `&ori` BEFORE calling GetInitPosition, which
// makes them look like that call's arguments. They are not — GetInitPosition() takes none. MSVC is
// building the vcall's right-to-left argument list ACROSS the intervening call, so writing the whole
// thing as ONE expression reproduces the interleave.
void cCarShellManager::AttachBrick(int idx, cLegoCarBrick *brick)
{
    if (idx < 0 || idx > m_numObjects + 1)
        Fatal("Bad Brick Index.");

    m_objects[idx] = brick->m_collObj;

    const Quaternion &quat = *(const Quaternion *)brick->GetInitOrientation();
    Matrix ori;
    ori = quat;

    // pCollisionSystem slot 4 (+0x10) = cCollisionSystem::UpdatePosition (PS2 ciCollisionSystem 0x00228280).
    pCollisionSystem->UpdatePosition(m_objects[idx], *brick->GetInitPosition(), ori, 1);

    cCollisionSystem::GenerateBoundingBox(m_shell, m_objects, m_numObjects, &m_boxMin, &m_boxMax);
    SetShellSize();
    cCollisionSystem::DisableCollisions(m_carCollObj);
    cCollisionSystem::EnableCollisions(m_carCollObj);
}

#include "GenMobile.h"      // cGeneralMobile::UpdatePhysics -- the base this tail-calls

// cLegoCar::UpdatePhysics()  (OG 0x004431a0, 0x1bf bytes; PS2 UpdatePhysics__8cLegoCarFv @0x284d70)
// -- body-confirmed against the twin's opening block.
//
// The SLEEP CHECK, then hand off to the base. A car goes to sleep only when all three hold: the engine
// input at +0x18c is exactly zero, ALL FOUR wheels report grounded (the top nibble of +0x1b4 is 0xf), and
// its linear speed squared is under 0.15. Sleeping zeroes both velocity triples, both accumulator triples
// and the angular pair, then raises bit 3 of the physics flags -- which is cleared unconditionally on the
// way in, so it re-arms every tick.
//
// NB THE PS2 TWIN IS FAR LARGER: it INLINES the whole rigid-body integration (quaternion advance, inertia
// tensor rebuild, velocity clamps) that the PC reaches by tail-calling cGeneralMobile::UpdatePhysics. Only
// this opening block is shared, so the twin guides the sleep test and nothing after it.
int cLegoCar::UpdatePhysics()
{
    m_motionLock &= ~8;
    if (m_f18c == 0.0f && (m_i1b4 & 0xf0) == 0xf0) {
        if (m_vel.x * m_vel.x + m_vel.y * m_vel.y + m_vel.z * m_vel.z < 0.15f) {
            GetVel() = Vector(0.0f, 0.0f, 0.0f);
            SetMomentum(Vector(0.0f, 0.0f, 0.0f));
            SetForce(Vector(0.0f, 0.0f, 0.0f));
            SetTorque(Vector(0.0f, 0.0f, 0.0f));
            SetAngMomentum(Vector(0.0f, 0.0f, 0.0f));
            m_angVel = Vector(0.0f, 0.0f, 0.0f);
            m_motionLock |= 8;
        }
    }
    return cGeneralMobile::UpdatePhysics();
}

// cLegoCar::PreparePhysics() collaborators.
//
// cMobilePhysics::PhysicsDampingConst (0x00579118) and AccelDueToGravity (0x005790cc) are Rigid Physics.cpp's.
// g_gameState554450: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
// The manager at 0x005544b4 whose vtable slot 0x74 (slot 29) returns the current gravity scale.
//
// SLOTS CORRECTED 2026-08-13 (tick 18l). This view used to declare GetGravityScale as its ONLY virtual,
// which puts it at slot 0 (+0x00) -- so PreparePhysics emitted `call [edx]` where the OG at 0x0044316b
// has `call dword ptr [EDX + 0x74]`. The comment above was right and the struct was wrong: a real
// wrong-virtual bug, not a cosmetic one. It stayed invisible because 0x00442f20 is REIMPLEMENTED with
// NO golden, so the byte gate never looked at it -- src/car has been passing 48 goldens the whole time.
// RESOLVED 2026-12-11: the object is gTheGameManager.m_bonusGameMgr, and slots 28/29 are the PS2-attested
// cBonusGameManager::StaticCollision(float) and BonusGameGravity() -- the cGravitySource view is retired.
#include "BonusGames.h"   // cBonusGameManager: StaticCollision(float) slot 28, BonusGameGravity() slot 29
// g_gravitySource5544b4: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cLegoCar::PreparePhysics()  (OG 0x00442f20, 0x274 bytes; PS2 PreparePhysics__8cLegoCarFv @0x284aa0)
// -- body-confirmed against the twin.
//
// Seed this frame's force/torque accumulators. Three paths:
//  * WHEELS ON GROUND (racer flag bit 2 at +0xd8): average the ground normals of every wheel whose
//    contact slot (+0x2ac) is live -- note the running sum starts at (0,1,0), i.e. biased UP, so a single
//    contact still yields a sensible normal -- Normalise only when more than one wheel contributed, and
//    fall back to the stored normal when none did. The result is written back to the racer and then used
//    to split gravity: `grip` (the racer's +0xfc) is steered along the surface normal and the REMAINDER
//    (1 - grip) is applied straight down. That is what makes a gripping car hug a slope and a sliding one
//    fall.
//  * BONUS-GAME MODE (state 6 with no attachment): plain scaling plus a gravity scale fetched by vcall.
//  * OTHERWISE: hand off to the base cMobilePhysics::StandardPreparePhysics.
int cLegoCar::PreparePhysics()
{
    sPhysicalSurfaceProps &surface = racer->m_surfaceFX;
    surface.m_surfaceId = 0;
    surface.m_f04 = 1.0f;
    surface.m_f00 = 1.0f;
    if ((racer->m_flags & 4) != 0) {
        float grip = racer->m_magnaTrack.m_strength;
        cLegoWheel **wheel = wheels;
        Vector normal(0.0f, 1.0f, 0.0f);
        int hits = 0;
        for (int i = 0; i < 4; ++i, ++wheel) {
            if ((*wheel)->m_i2ac != 0) {
                normal += (*wheel)->m_contactNormal;
                ++hits;
            }
        }
        if (hits == 0)
            normal = racer->m_magnaTrack.m_up;
        else if (hits > 1)
            normal.Normalise();
        racer->m_magnaTrack.m_up = normal;
        m_accum108.SetScaled(m_angMomentum, cMobilePhysics::PhysicsDampingConst);
        m_accumFC.SetScaled(m_linMomentum, cMobilePhysics::PhysicsDampingConst);
        float gravity = cMobilePhysics::AccelDueToGravity * m_mass;
        normal *= gravity * grip;
        m_accumFC += normal;
        m_accumFC.y += (1.0f - grip) * gravity;
        return 0;
    }
    if (gTheGameManager.m_gameMode == 6 && racer->m_playerSlot == 0) {
        m_accum108.SetScaled(m_angMomentum, cMobilePhysics::PhysicsDampingConst);
        m_accumFC.SetScaled(m_linMomentum, cMobilePhysics::PhysicsDampingConst);
        m_accumFC.y += gTheGameManager.m_bonusGameMgr->BonusGameGravity() * m_mass;
        return 0;
    }
    return cMobilePhysics::StandardPreparePhysics();
}

// ---------------------------------------------------------------------------------------------------
// cLegoCar::CollisionCallBack collaborators.
//
// The two parties of a collision are cAtomPhysics bodies (cCollisionInfo::bodyA/bodyB, retyped 30.11.2026):
// slot 0 IsMobile, slot 3 GetSurfacePropsAtPos, slot 5 GetPosition, non-virtual GetSurfaceProps.

// The cLegoRacer that owns this car: primary+0x1bc, i.e. +0x164 from the cMobilePhysics sub-object --
// the same field PreparePhysics reads as `+0x1bc` from the primary. Only one method is reached here.
// [declared-only; masked reloc]
#include "LegoRacer.h"   // cLegoRacer::TriggerShield 0x0044afb0 (plan row 15; the file already includes this at line 2059)

// A 3-float view used ONLY to reach the dot-product helper at 0x00431ef0 (thiscall, one Vector* stack
// arg, `ret 4`, leaves x*ox + y*oy + z*oz on the x87 stack). DELIBERATELY NOT added to Maths.h's Vector:
// 0x00431ef0 does not sit in the maths.cpp address range that owns Normalise (0x004a4c80), so its owning
// TU -- and with it the claim that this really is Vector::Dot -- is unattested. A TU-local view commits
// to nothing and costs nothing. [ADDRESS-NAMED; declared-only]

// The race/session block. ORACLE-ATTESTED as `gpRaceData` (LR2.MAP .sdata 003A16E8, Game Control.cpp);
// the PS2 twin reaches this same block through iGpffff8578, which is what identifies it here. Field +8
// is a mode/state enum tested against 5, 6 and 7.
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
#include "StoryControl.h"   // sRaceData (RaceData()->m_gameMode)


// cLegoCar::CollisionCallBack(cCollisionInfo*, cPhysicsCollInfo&)  (OG 0x00444a00, 0x32f;
// PS2 CollisionCallBack__8cLegoCarFP14cCollisionInfoR16cPhysicsCollInfo 0x00286f60, 0x494)
//
// The car's response to one contact. Of the two parties in the record, take whichever is NOT this car's
// own physics object (+0x54, one dword below `this`), then:
//
//  * SOFTEN THE IMPULSE. Every one of the six floats at collInfo+0x14..+0x28 is scaled by
//    clamp(1.0 / phys->+0x30, 0.2, 1.0) -- a heavier car (or one with more of whatever +0x30 measures)
//    absorbs proportionally less.
//  * WEIGHT BY MASS SHARE. If the other party answers its slot-0 predicate, the impulse is further
//    weighted by other->+0x120 / (this->+0x120 + other->+0x120) -- but only when that sum is above 0.1,
//    which is the divide-by-zero guard. Otherwise the weight stays 1.0.
//  * SCORE THE HIT. `impact` = |collision impulse at info+0x30| * that weight.
//  * SHIELD. A racer whose +0x1b4 is not -1, hit above 20.0, triggers its shield for 5 seconds.
//  * Then the record's first party is notified (slot 5) and the other party's surface properties are
//    fetched, unconditionally -- those two happen on every contact.
//  * DAMAGE. Everything after that is gated: skip outside the bonus mode unless the hit was hard, skip
//    in mode 3 entirely, and skip if a damage effect (+0x1d4) is already running. The direction of the
//    hit is then scored against the car's own +0xc0 axis, and either the bonus game is told about it or
//    a damage effect is latched into +0x1d8/+0x1d4/+0x1dc.
//
// THE GAME-MODE GLOBAL IS READ DIRECTLY, NOT CACHED. It is re-loaded from 0x00554450 after the vcall at
// 0x00444c2d, and re-loaded from the GLOBAL rather than from a stack slot -- so this is CSE across a
// call-free region, not a local. Writing it as a local would add a spill the OG does not have.
void cLegoCar::CollisionCallBack(cCollisionInfo *info, cPhysicsCollInfo &coll)
{
    int flagged = 0;
    cAtomPhysics *other = info->bodyA;
    if (other == m_physics)
        other = info->bodyB;

    // Two statements: retail loads the field first and divides in the reverse form.
    float s = shellManager->m_shellSize;
    s = 1.0f / s;
    if (s > 1.0f)
        s = 1.0f;
    else if (s < 0.2f)
        s = 0.2f;

    coll.v14 *= s;
    coll.v20 *= s;

    // Both masses are locals, as in CollisionEffectCallBack; the sum is written out twice (no local for it).
    float mag = 1.0f;
    if (other->IsMobile(0)) {
        float mm = m_mass;
        float om = ((cMobilePhysics *)other)->m_mass;
        if (mm + om > 0.1f)
            mag = om / (mm + om);
    }

    float impact = info->impulse.GetLength() * mag;

    if (((cLegoRacer *)racer)->m_shieldTexture != -1 && other->IsMobile(0) && impact > m_MinCollisionVelThreshold)
        ((cLegoRacer *)racer)->TriggerShield(5.0f);

    info->bodyA->GetPosition(); // slot 5; result unused -- retail makes the call anyway
    other->GetSurfaceProps();

    if (gTheGameManager.GetGameMode() != 6 && impact < m_MinCollisionVelThreshold)
        return;
    if (gTheGameManager.GetGameMode() == 3)
        return;
    if (f_22c != 0.0f)
        return;

    Vector dir = info->normal;
    Vector nrm = m_vel;
    float len = sqrtf(nrm.GetLengthSquared());
    if (len < 0.001f)
        return;

    dir.Normalise();
    nrm *= 1.0f / len;
    float r = dir.Dot(nrm) * impact * -1.0f;

    if (!other->IsMobile(0)) {
        if (r < m_MinCollisionVelThreshold)
            return;
        impact = r;
    } else {
        if (gTheGameManager.GetGameMode() != 6 && impact < 30.0f)
            return;
        flagged = 1;
    }

    if (gTheGameManager.GetGameMode() == 6 && ((cLegoRacer *)racer)->m_racerControl == 1) {
        if (flagged)
            other->m_owner->ProcessMessage(LRMSG_HitRacer, 0);
        else
            gTheGameManager.m_bonusGameMgr->StaticCollision(impact);
    } else if (gTheGameManager.GetGameMode() != 6) {
        int st = RaceData()->m_gameMode;
        if (st == 5)
            return;
        float v = 1.0f / m_MinCollisionVelThreshold * impact;
        if (st == 6 || st == 7)
            v *= 1.0f - f_220 * 0.9f;
        f_230 = v;
        f_22c = 0.2f;
        v_234 = info->normal;
    }
}

// (The former `sCollisionEffectRequest` view is sPhysicalSurfaceProps -- MobilePhysics.h, 30.11.2026.)

// cLegoCar::CollisionEffectCallBack(cCollisionInfo*)  (OG 0x00445990, 0xe4;
// PS2 CollisionEffectCallBack__8cLegoCarFP14cCollisionInfo 0x002883e0)
//
// The cosmetic half of a collision, and a direct sibling of CollisionCallBack 0x00444a00: same family,
// same `this` = primary+0x58, same "take whichever party is not me" opening, same slot-0 predicate, same
// +0x120 mass share. It scores the impact along the contact normal and accumulates two running totals
// (+0x270 raw, +0x26c mass-weighted), then asks the other party to produce the effect.
//
// **THE PARTIES ARE READ +0x2c FIRST, +0x28 AS THE FALLBACK -- the OPPOSITE of CollisionCallBack.**
// Both orders are in the retail bytes; neither is a typo, and carrying one across would silently swap
// which object gets the effect.
//
// U-1 (30.11.2026): this is cMobilePhysics SLOT 4 (cLegoCar's secondary vtable 0x005315b4 +0x10 =
// 0x00445990), so `this` is the +0x58 subobject -- `[esi-4]` is m_physics, and the running totals are
// f_2c4/f_2c8 (+0x2c4/+0x2c8), the surface id i_2cc. The 20-byte stack block is sPhysicalSurfaceProps, the
// OUT argument of cAtomPhysics::GetSurfacePropsAtPos (slot 3), seeded by its inline ctor -- the ctor is
// what keeps retail's read-modify-write on the bitfield word (plain assignments fold to one immediate).
void cLegoCar::CollisionEffectCallBack(cCollisionInfo *info)
{
    cAtomPhysics *other = info->bodyB;
    if (other == m_physics)
        other = info->bodyA;

    // The speed along the contact normal; retail negates it (fchs).
    float d = -info->impulse.Dot(info->normal);

    f_2c8 += d;

    // Both masses are locals: retail loads each once.
    float w;
    if (other->IsMobile(0)) {
        float om = ((cMobilePhysics *)other)->m_mass;
        float mm = m_mass;
        w = om / (mm + om) * d;
    } else
        w = d;

    f_2c4 += w;

    sPhysicalSurfaceProps props;   // inline ctor seeds {1.0f, 0, 0, 0,0,0,0, 0, bits 0/1/0}

    other->GetSurfacePropsAtPos(props, pos, 1.0f);

    if (props.m_surfaceId > 0)
        i_2cc = props.m_surfaceId;
}

// A cMaterial is only FORWARD-DECLARED in Renderer.h, so this names the one field ManageTextureAnimation
// touches: the material's NAME at +0x4c, compared against a literal. Deliberately a TU-local view rather
// than a definition in Renderer.h -- the rest of the 0x4c-byte prefix is unverified and a view commits to
// nothing. [ADDRESS-NAMED]
struct sMaterialName { char _pad[0x4c]; char name[1]; };

// cLegoCar::ManageTextureAnimation(int, cRenderObject*)  (OG 0x00445a80, 0x11d;
// PS2 ManageTextureAnimation__8cLegoCarFiP13cRenderObject 0x00288550, 320 bytes)
//
// The tank-track texture hookup. Walk the render object's material groups looking for one named
// "TRACKS"; on the first hit, either register the object with the game manager's tank-track animator or
// unregister it, and return. `on` selects which.
//
// TWO NESTED WALKS: the outer runs over obj->+0x8's entries (count at +0x20, list at +0xc, STRIDE 0x14);
// the inner over each entry's own count at +0x8 and list at +0x10 (STRIDE 0x3c). Each inner element's
// SHORT at +0x4 is a material index, resolved through gpRenderer->GetMaterial(id) -- already byte-matched
// at 0x004c06d0 -- and it is the returned material's +0x4c name that is compared.
//
// THE SECOND ARGUMENT IS THE cMobilePhysics SUB-OBJECT AT +0x58, and it is worth recording why that is
// certain rather than assumed. The OG builds it as `mov eax,[esp+0x1c]; test eax,eax; jz L; add eax,0x58;
// jmp M; L: xor eax,eax` -- MSVC's null-guarded upcast to a base sub-object at +0x58 -- and the ORACLE
// independently declares that parameter as `cMobilePhysics*`. The collision-callback family reaches the
// same offset from the other side (its `this` IS primary+0x58). Two unrelated lines of evidence, one
// answer.
//
// The literal is copied into the frame as dword + word + byte, which is simply how MSVC copies a 7-byte
// string literal; the comparison that follows is an INLINED strcmp, not a call.
void cLegoCar::ManageTextureAnimation(int on, cRenderObject *obj)
{
    int count = obj->m_model->m_detailCount;
    cModel *grp = obj->m_model;
    char want[7] = "TRACKS";

    for (int i = 0; i < count; i++) {
        cDetailLevel *entry = &grp->m_detailLevels[i];
        int n = entry->groupCount;
        cRenderGroup *elem = entry->groups;

        while (n > 0) {
            sMaterialName *m = (sMaterialName *)gpRenderer->GetMaterial((short)elem->f4);
            if (m != 0 && strcmp(m->name, want) == 0) {
                if (on == 1) {
                    // The explicit cast keeps VC6's null test on the base conversion, as in retail.
                    gTheGameManager.AddToTankTrackAnimator(
                        obj,
                        (cMobilePhysics *)this,
                        elem->m_textureBlends.m_blends[0].m_state.m_texture);
                } else {
                    gTheGameManager.RemoveFromTankTrackAnimator(obj);
                }
                return;
            }
            n--;
            elem++;
        }
    }
}

// The global tick counter. ONE writer, 0x004e6823 in the DirectInput update path, which reads it,
// INCREMENTS it and stores it back -- that is what settles it as a counter rather than the bitmask its
// `test byte [..],3` read sites suggest. SetFeedback uses it three ways: as a phase gate (act only every
// fourth tick), as an elapsed-ticks check against +0x290, and as the value stamped back into +0x290.
// [ADDRESS-NAMED; PENDING USER DECISION]

// A collision sound, at most once in four physics steps: returns the step of the last one. Name [inferred]; an inline,
// because retail copies the volume through the FPU (0x004457a6), as it does with an inline's float parameter.
static inline unsigned int StartTimedCollSFX(unsigned int lastFrame, int id, Vector *at, float volume)
{
    if ((unsigned int)cAtomPhysics::UniqueFrameID - lastFrame > 3) {
        gTheGameManager.m_collisionSfxMgr->StartCollSFX(id, at, volume);
        lastFrame = (unsigned int)cAtomPhysics::UniqueFrameID;
    }
    return lastFrame;
}

// cLegoCar::SetFeedback(float)  (OG 0x00445640, 0x34b; PS2 SetFeedback__8cLegoCarFf 0x00287ff0) -- the force feedback of
// this frame. The two front wheels that stand on the ground weigh the surface's two effects. Every fourth physics step
// the last impact goes out as a jolt and its sound is started, at most once in four steps; the rage effect follows the
// rage, and the surface sets friction and spring by the speed.
void cLegoCar::SetFeedback(float speed)
{
    cLegoRacer *driver = this->racer;
    sPhysicalSurfaceProps *surface = &driver->m_surfaceFX;
    float weight = 0.0f;
    if (i_1dc == 0) {
        surface = 0;
    } else {
        for (int i = 0; i < 2; i++) {
            if (wheels[i] != 0 && wheels[i]->m_grounded == 1)
                weight += 0.5f;
        }
    }
    float friction = 0.0f;
    float spring = 0.0f;
    if (surface != 0) {
        friction = surface->m_f04 * weight;
        spring = surface->m_f00 * weight;
    }

    if ((cAtomPhysics::UniqueFrameID & 3) == 0) {
        if (f_2c4 > 0.0f) {
            driver->m_feedback.ApplyImpact(f_2c4);
            if (i_2cc != 0) {
                i_290 = (int)StartTimedCollSFX((unsigned int)i_290, i_2cc, &pos, f_2c8);
                i_2cc = 0;
            }
        }
        f_2c4 = 0.0f;
        f_2c8 = 0.0f;
    }

    this->racer->m_feedback.SetRagePower(this->racer->m_rageStrength);
    if ((cAtomPhysics::UniqueFrameID & 3) == 0)
        this->racer->m_feedback.SetFriction(speed, friction);
    if ((cAtomPhysics::UniqueFrameID & 3) == 0)
        this->racer->m_feedback.SetSpring(speed, spring);
}


// cLegoCar::SpeedBoost(float)  (OG 0x00443790, 0x97; PS2 SpeedBoost__8cLegoCarFf 0x002856c0, 216)
//
// Push the car along its own forward axis. The scale is 25.0f * amount * this->+0x178, and the
// direction is the THIRD COLUMN of the orientation matrix -- elements [2], [5] and [8] of the nine the
// physics sub-object hands back -- which is added into the accumulator at +0x100..+0x108.
//
// **`Matrix` IS ALREADY `float m[9]` IN Maths.h**, exactly the 36 bytes the OG's `rep movsd` with
// ecx = 9 copies, so the returned matrix is taken BY VALUE into a local rather than modelled with a
// fresh TU-local type. That copy is what the `rep movsd` is; a pointer local would not produce it.
//
// THE SCALE LANDS IN THE INCOMING ARGUMENT'S SLOT (`fstp [esp+0x40]` before the call, read back as
// `[esp+0x38]` after two pops) -- the seventh function in a row to reuse the argument slot as a local,
// and here it happens because `amount` is dead the moment the scale has been computed from it.
// FIELDS (30.11.2026): +0x178 is the physics subobject's m_mass (+0x58 + 0x120) and +0x100..+0x108 its
// m_linMomentum (+0x58 + 0xa8) -- so this is an IMPULSE along the forward axis, scaled by the mass. Slot 6
// of the subobject is cMobilePhysics::GetRotationMat.
// The constant is a named one, loaded first; 0x00531584 has this one reader and follows g_boostDecayRate. PS2 inlines it.
static const float SpeedBoostScale = 25.0f;   // 0x00531584 [inferred]

// [inferred] A by-value getter: the OG builds the whole column before it scales it.
static inline Vector GetForward(const Matrix &m)
{
    return Vector(m.m[2], m.m[5], m.m[8]);
}

void cLegoCar::SpeedBoost(float amount)
{
    float s = SpeedBoostScale * amount;
    s *= m_mass;

    Matrix m = *MobilePhysics()->GetRotationMat();
    Vector f = GetForward(m);
    f *= s;
    m_linMomentum += f;
}

// cLegoCar::SpecialCameraControl(cCamera*, int&)  (OG 0x00443c00, 0xc1; PS2 0x00285de0, 204)
//
// Ramp the camera pitch toward a speed-dependent target, then hand the whole thing to the racer's
// normal-camera worker. The target is 5.0 (or 8.0 when bit 2 of the flag byte at +0x214 is set) times
// the speed at +0x244; the current value at +0x240 chases it -- UP at 10.0 per second, DOWN at 3.0 per
// second, so it rises more than three times faster than it falls -- and each arm clamps at the target
// so it never overshoots.
//
// FOUR CONSTANTS, ALL ROUND-TRIPPED: 0x00531590 = 5.0f, 0x00531594 = 8.0f, 0x0052f3e4 = 10.0f,
// 0x0052f440 = 3.0f.
//
// +0x244 IS A FLOAT HERE AND A POINTER IN CollisionCallBack ABOVE, AND BOTH ARE RIGHT: that function is
// a callback on the physics sub-object, so its `this` is primary+0x58 and its +0x244 is really
// primary+0x29c. This one is a cLegoCar method reached through the primary vtable, so +0x244 is
// +0x244. Check WHICH SUB-OBJECT `this` is before calling two offsets a contradiction.
int cLegoCar::SpecialCameraControl(cCamera *cam, int &mode)
{
    // INITIALISE-THEN-OVERWRITE, not a ternary (the 18h lever). The OG loads 5.0 UNCONDITIONALLY and
    // only then tests the bit, discarding it with `fstp st0` on the 8.0 path -- which is what a local
    // seeded above the branch looks like, not what a conditional expression looks like.
    float target = m_CloseCamDist;
    if ((unsigned char)flags_214 & 4)
        target = m_TurboCamDist;
    target = target * f_244;

    // DECLARED HERE, AFTER THE MULTIPLY, ON PURPOSE. The OG reads +0x244 TWICE: once as `fmul
    // [ecx+0x244]`, which CONSUMES the value on the x87 stack, and again as `mov eax,[ecx+0x244];
    // mov [esp],eax` -- an integer copy into the one-dword frame, which is what a named float local
    // looks like, not what an argument push looks like (that would be a single `push [ecx+0x244]`).
    // Declaring it BEFORE the multiply lets VC6 hoist the copy and then `fmul [esp]` from the slot,
    // which is exactly the one instruction that was wrong on the first compile.
    float speed = f_244;

    if (target > f_240) {
        // `fld dt; fmul 10.0; fadd [+0x240]` -- the product is built first and the member added to it,
        // so the member is the RIGHT operand here.
        f_240 = cMobilePhysics::DeltaTime * 10.0f + f_240;
        if (f_240 > target)
            f_240 = target;
    } else if (target < f_240) {
        // Reversed: `fld dt; fmul 3.0; fsubr [+0x240]`. The product is still built first, so writing
        // `member - product` is what makes VC6 pick FSUBR over FSUB.
        f_240 = f_240 - cMobilePhysics::DeltaTime * 3.0f;
        if (f_240 < target)
            f_240 = target;
    }

    racer->ProcessNormalRacerCamera(cam, mode, f_240, speed);
    return 1;
}

// ---------------------------------------------------------------------------------------------------
// cLegoCar::CalcWheeliePosOffset(Vector&, Quaternion&) and its TWO OUTLINED HELPERS
//
// 0x00443930 (0xbf) + 0x00443830 (0x77) + 0x004438b0 (0x7e) = 436 bytes are ONE source function in the
// PS2 build (CalcWheeliePosOffset, 0x002857a0, 476 bytes) and THREE in the PC build. The split is not a
// guess: `references_to` gives each helper EXACTLY ONE call site and both are inside 0x00443930.
// They are written here as real member functions because VC6 has no outliner -- if the original had
// them inlined we could not reproduce the call at all, so the calls themselves are the evidence that
// separate functions existed in the source.
//
// BOTH HELPER NAMES ARE ATTESTED (2026-08-13), not inferred. They were written first as invented names
// because the ADDRESSED oracle (tools/ps2_symbols.json, 6051 entries, all with addresses) has no entry
// for either. LR2.MAP's `.mwcats` section does -- 3570 symbols the addressed oracle lacks:
//     .mwcats_GetBackWheelPos__8cLegoCarFR6Vector      (Lego Car.cpp)
//     .mwcats_GetBackWheelOffset__8cLegoCarFR6Vector   (Lego Car.cpp)
// Both cLegoCar methods taking one `Vector&` -- matching the `ret 4` arity -- and the bodies match the
// names. Renaming changed the mangled names, so both goldens were RE-BLESSED and re-measured: a green
// golden validates CODEGEN, never that the symbol is correctly named.
//
// The two wheels are the object pointers at cLegoCar+0x1c8 and +0x1cc; each carries a cMobilePhysics
// sub-object at ITS OWN +0x58 (the same +0x58 convention as cLegoCar itself) and a Vector at +0xd4.

// 0x00443830, 0x77, `ret 4`. The average of the two wheels' PHYSICS POSITIONS. Note the shape: the
// first wheel is COPIED (three integer dword moves = a Vector assignment), the second ADDED, and the
// halving is a SEPARATE second pass of three `fld/fmul/fstp`. Contrast the sibling below, which fuses
// its add and multiply -- two functions doing the same arithmetic with different statement structure,
// so do not "tidy" either one into the other.
void cLegoCar::GetBackWheelPos(Vector &out)
{
    out = *wheels[2]->MobilePhysics()->GetPosition();

    const Vector *q = wheels[3]->MobilePhysics()->GetPosition();
    out.x = q->x + out.x;
    out.y = q->y + out.y;
    out.z = q->z + out.z;

    out.x = out.x * 0.5f;
    out.y = out.y * 0.5f;
    out.z = out.z * 0.5f;
}

// 0x004438b0, 0x7e, `ret 4`. The average of the two wheels' Vector at +0xd4 -- reached by pointer
// ARITHMETIC (`mov eax,[ecx+0x1c8]; add eax,0xd4`), never a second dereference.
void cLegoCar::GetBackWheelOffset(Vector &out)
{
    // wheel+0xd4 = the wheel's physics subobject m_relPos (+0x58 + 0x7c): its offset from its parent.
    out = wheels[2]->m_relPos;

    // The PS2 shows the body expanded in CalcWheeliePosOffset: the sum is stored, then halved.
    Vector other = wheels[3]->m_relPos;
    out += other;
    out *= 0.5f;
}

// cLegoCar::CalcWheeliePosOffset(Vector&, Quaternion&)  (OG 0x00443930, 0xbf; PS2 0x002857a0, 476)
//
// How far the body has been displaced by the wheelie, accumulated into the caller's Vector. Take the
// average wheel offset, rotate it out of the body frame by the caller's quaternion AND by the car's own
// orientation, then subtract it -- and the car's own position -- from the average wheel position.
//
// THE FRAME DECOMPOSES EXACTLY AND THAT FIXES THE DECLARATION ORDER. `sub esp,0x60` = 96 = 12 + 12 + 36
// + 36, and the OG's slots are pos at [esp+0x00], off at [esp+0x0c], mq at [esp+0x18], mo at [esp+0x3c].
// VC6 hands out stack slots in DECLARATION order from the low end, so the four have to be declared
// pos, off, mq, mo -- which is NOT the order they are used in (off is used first, pos last). Declaring
// them at point of use would put `off` at the bottom and shift all four.
//
// ALL FOUR CALLEES WERE ALREADY IN THE TREE -- nothing new was declared for this function:
// Matrix::operator=(const Quaternion&) 0x004a4d30 and Vector::operator*=(const Matrix&) 0x004a4e00 are
// both in Maths.h, and the two helpers above are its own.
void cLegoCar::CalcWheeliePosOffset(Vector &out, Quaternion &q)
{
    Vector position;
    Vector off;
    Matrix mq;
    Matrix mo;

    GetBackWheelOffset(off);
    mq = q;
    off *= mq;

    // WRITTEN INLINE TWICE, NOT HOISTED INTO A NAMED `ph`. A hoisted pointer is live across three calls,
    // so VC6 spills it -- which both shifted every frame slot by four AND turned the first vptr load
    // into `mov eax,[esi]` where the OG has `mov eax,[edi+0x58]`. Spelling the cast out at each use
    // gives the OG's shape: the vptr comes from `[edi+0x58]` the first time, and VC6 keeps the `lea`
    // result in esi by itself so the second call reads `[esi]`.
    mo = *MobilePhysics()->GetQuaternion();
    off *= mo;

    GetBackWheelPos(position);
    const Vector *p = MobilePhysics()->GetPosition();

    // pos.z is never stored back: VC6 keeps it live on the x87 stack across all three groups below,
    // because the only consumer is the final accumulate. Written as ordinary statements -- the chaining
    // is the compiler's, not something the source has to spell.
    position.x = position.x - p->x;
    position.y = position.y - p->y;
    position.z = position.z - p->z;

    position.x = position.x - off.x;
    position.y = position.y - off.y;
    position.z = position.z - off.z;

    out.x = position.x + out.x;
    out.y = position.y + out.y;
    out.z = position.z + out.z;
}

// ---------------------------------------------------------------------------------------------------
// cRegisterLegoCar::MakeGameObj(int, void*)  (OG 0x00440830, 0x6a bytes)
// Name ATTESTED by LR2.MAP: `MakeGameObj__16cRegisterLegoCarFiPv (func,multidef) found in Lego Car.cpp`.
// Same factory shape as the AISystem.cpp family: engine operator new, then placement-construct. A
// DEAD `this` -- `ret 8` cleans the two stack arguments and ecx is never read.
//
// Before allocating it seeds the caller's init block: a WHOLE MatDiag assignment to the inherited inertia
// at +0x60 (PS2 __ct__7MatDiagFfff is emitted in Lego Car.cpp; the `sub esp,12` temporary is that MatDiag --
// the three constants are built in it and copied out through a register) and a single direct float store at +0xf8. The direct store is the tell that +0xf8 is NOT
// part of the vector: VC6 writes it as a plain `mov dword ptr [esi+0xf8],imm32`.
// Constants read from the image: 0x3ee177c7, 0x3eb4b4b4, 0x3f888888, 0x3f000000.
// (placement new is already declared in this TU -- do not redeclare it)
struct cRegisterLegoCar : cClassRegistration {
    cRegisterLegoCar() : cClassRegistration("cLegoCar") {}   // inlined in the start-up code 0x00440810
    void *MakeGameObj(int version, void *initData);          // 0x00440830
};
static cRegisterLegoCar gRegisterLegoCar;   // 0x0056d6b8  [inferred] name

void *cRegisterLegoCar::MakeGameObj(int /*version*/, void *initData)
{
    ((sInitLegoCar *)initData)->mobilePhysics.inertia = MatDiag(0.440366954f, 0.352941155f, 1.066666603f);
    ((sInitLegoCar *)initData)->m_f8 = 0.5f;
    return new cLegoCar((sInitLegoCar *)initData);
}

#include "String24.h"   // String24 + its INLINED operator== -- the whole of ProcessMessage below

// The nine remaining message-name globals. **0x00577030 IS DELIBERATELY ABSENT**: this TU already spells
// it LRMSG_HitRacer (declared above PreventCollisionImpulse), and one global
// gets ONE spelling per TU. Every name here is READ FROM THE IMAGE (tick 41u bound all thirteen).

// cLegoCar::ProcessMessage(String24&, void*)  (OG 0x004439f0, 0x210, ends `c2 08 00` at 0x00443bfd;
// PS2 ProcessMessage__8cLegoCarFR8String24Pv 0x00285980, 1112 bytes)
//
// Ten arms. Nine of them forward the message straight on to the object at `*(this + 0x1bc)` through
// slot 15 (+0x3c); the tenth turns PIT SURFACE CONTACT into a NotifyPitFix call.
//
// **THE FIRST FOUR ARMS RETURN AND THE LAST SIX DO NOT** -- that split is the source shape. The first
// four are an if / else-if chain with an explicit `return;` in each (four duplicated `ret 8`
// epilogues); the last six each fall through into the next compare, so they are independent `if`
// statements sharing one final epilogue. Written all as one chain, VC6 emits a `ret 8` per arm.
//
// `*(this + 0x1bc)` is RE-FETCHED in every arm, so it is spelled out in every arm rather than hoisted.
// From the fifth arm on the OG holds `param` in ebx and the compares drop the `mov bl` -- allocator
// pressure, not source; every arm is written identically.
//
// The receiver call is the real cObject::ProcessMessage (slot 15, named 30.11.2026); `racer` is cast from
// its still-untyped `void *` member until cLegoRacer is rebased onto cObject.
void cLegoCar::ProcessMessage(String24 &msg, void *param)
{
    if (msg == LRMSG_HitPickup) {
        ((cObject *)racer)->ProcessMessage(LRMSG_HitPickup, param);
        return;
    } else if (msg == LRMSG_HitRacer) {
        ((cObject *)racer)->ProcessMessage(LRMSG_HitRacer, param);
        return;
    } else if (msg == LRMSG_HitGoldenBrick) {
        ((cObject *)racer)->ProcessMessage(LRMSG_HitGoldenBrick, param);
        return;
    } else if (msg == LRMSG_HitBonusVortex) {
        ((cObject *)racer)->ProcessMessage(LRMSG_HitBonusVortex, param);
        return;
    }

    if (msg == LRMSG_HitByCorkScrew)
        ((cObject *)racer)->ProcessMessage(LRMSG_HitByCorkScrew, param);
    if (msg == LRMSG_HitBySlizer)
        ((cObject *)racer)->ProcessMessage(LRMSG_HitBySlizer, param);
    if (msg == LRMSG_HitByBloodhound)
        ((cObject *)racer)->ProcessMessage(LRMSG_HitByBloodhound, param);
    if (msg == LRMSG_HitBonusPickup)
        ((cObject *)racer)->ProcessMessage(LRMSG_HitBonusPickup, param);
    if (msg == LRMSG_HitIceSpike)
        ((cObject *)racer)->ProcessMessage(LRMSG_HitIceSpike, param);
    if (msg == LRMSG_HitPits)
        this->NotifyPitFix(*(float *)param);
}

// cCarShellManager::SetShellSize 0x00445560 (PS2 0x00287f60), declared-only in LegoCar.h until 42h.
// `sqrt` is already declared + made intrinsic earlier in this TU (line ~1195) -- do NOT re-declare it.
// The radius of the shell box about the car's origin: the longer of centre - extent and centre + extent.
void cCarShellManager::SetShellSize()
{
    scOBox *b = m_shell->m_shape.m_boxes;   // the shell's (first) oriented box
    Vector ext = b->m_halfExtent;
    Vector lower = b->m_centre;
    lower -= ext;
    Vector upper = b->m_centre;
    upper += ext;
    float minusSq = lower.GetLengthSquared();
    float best = upper.GetLengthSquared();
    if (minusSq > best)
        best = minusSq;
    m_shellSize = (float)sqrt(best);
}


// ---- MOVED HERE AT t253 from src/racer/LegoRacer.cpp ----
// LR2.MAP attributes these six to the *Lego Car.cpp* compiland, i.e. THIS TU, which already owns 44
// rows of it. They were a contiguous HEAD block in LegoRacer.cpp (0x00444580..0x00445f20, all below
// its first Lego Racer row at 0x004484b0). The cCarMotionSub / cBrickSoundObj views travelled with
// them -- both were used only by these bodies.
// LegoRacer.h is included HERE rather than at the top so nothing above this point is affected:
// GetPosition/GetOrientation are cLegoRacer methods and need the complete type.
#include "LegoRacer.h"   // cLegoRacer -- for GetPosition/GetOrientation below

// (cCarMotionSub view RETIRED 2026-12-02: its slot-19 "KillMotion" is cMobilePhysics::ZeroKineticEnergy,
// reached through cLegoCar's real +0x58 secondary base -- see RequestKillMotion.)

// (cBrickSoundObj -> UNIFIED 30.11.2026 into cSoundEffect: soundObjects[6]/[7], slot 13 = StartSound.)

// cLegoCar — base class of cLegoRacer (Lego Car.cpp TU).
#include "LegoCar.h"   // cLegoCar spine (RepairChassis/RequestKillMotion/PlayAttatch/DetatchBrickSound)

// cLegoCar::PlayAttatchBrickSound() / PlayDetatchBrickSound() — OG 0x4447d0 / 0x4447e0. Tail-forward to the
// attach/detach brick-sound object (ptr @+0x284 / +0x288) via its virtual StartSound() (vtable +0x34).
void cLegoCar::PlayAttatchBrickSound() { soundObjects[6]->StartSound(); }
void cLegoCar::PlayDetatchBrickSound() { soundObjects[7]->StartSound(); }

// cLegoCar::RequestKillMotion(float) — OG 0x4449e0. Store the kill-motion time (cCar::m_killMotionTime @+0x1b0),
// then zero the body's kinetic energy: cMobilePhysics slot 19 (vtable +0x4c), reached through the +0x58
// secondary base (was the cCarMotionSub "KillMotion" view).
void cLegoCar::RequestKillMotion(float when)
{
    m_killMotionTime = when;
    ZeroKineticEnergy();
}
// cLegoCar::RepairChassis(float) — OG 0x444580. Add hp to the chassis-health float @+0x2bc. Write the arg as the
// LEFT operand so VC6 emits `fld [arg]; fadd [field]; fstp [field]` (the OG's operand order).
void cLegoCar::RepairChassis(float hp)
{
    chassisHp = hp + chassisHp;
}

#include "InitSoundEffect.h"   // sInitSoundEffect -- the nine InitialiseObject sound descriptors
#include "FileName.h"
#include "ObjectControlWord.h"   // cObjectControl
#include "SoundInterface.h"  // cSoundInterface::GetSoundSystem(int) -- 0x004AF2F0
#include "LegoWheel.h"   // cLegoWheel

// cLegoCar::InitialiseObject()  (OG 0x004409a0, 0x1b04; PS2 0x00281750) -- the first time, make the wheels, the brick
// manager and the sounds. Then place the wheels and set the car's starting values. The names of the statics are PS2's.
void cLegoCar::InitialiseObject()
{
    int created = 0;

    static sInitWheel WheelIniter(
        sInitGeneralMobile(
            sInitCObject(0),
            sInitMobilePhysics(
                sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.1f, 0),
                10.0f, MatDiag(1.0f, 1.0f, 1.0f)),
            gLegoWheelModelFileNames[0]));

    if (!m_State.flag23) {
        created = 1;
        kindDescriptor = gpRaceData->m_players[racer->GetPlayerSlot()].m_wheelData;
        b_248 = 0;

        for (unsigned int i = 0; i < 4; i++) {
            switch (i) {
            default:
                WheelIniter.i238 = 0x10;
                break;
            case 1:
                WheelIniter.i238 = 0x20;
                break;
            case 2:
                WheelIniter.i238 = 0x40;
                break;
            case 3:
                WheelIniter.i238 = 0x80;
                break;
            }

            if (i < 2) {
                WheelIniter.steerScale = 1.0f;
                WheelIniter.brakeTorqueScale = 1.0f;
                WheelIniter.engineTorqueScale = 4.0f;
                WheelIniter.tyreGrip = 2.4f;
                WheelIniter.invWheelInertia = 0.02f;
            } else {
                WheelIniter.steerScale = 0.0f;
                WheelIniter.brakeTorqueScale = 4.0f;
                WheelIniter.engineTorqueScale = 6.0f;
                WheelIniter.tyreGrip = 2.4f;
                WheelIniter.invWheelInertia = 0.02f;
            }

            WheelIniter.forceLeverScale = 0.15f;
            WheelIniter.springRate = 30000.0f;
            WheelIniter.springDamping = 4000.0f;
            WheelIniter.restLength = 0.6f;
            WheelIniter.radius = 0.45f;

            WheelIniter.name = String24("Car x Wheel x");
            WheelIniter.name.d[4] = (char)('0' + racer->GetPlayerSlot());
            WheelIniter.name.d[12] = (char)('0' + i);
            WheelIniter.modelFile =
                gLegoWheelModelFileNames[gpRaceData->m_players[racer->GetPlayerSlot()].m_wheelData->m_kind];
            wheels[i] = new cLegoWheel(WheelIniter);

            if (kindDescriptor->m_kind != 0 && kindDescriptor->m_kind <= 8) {
                wheelRecords[i] = new scSphere;
                b_248 = 1;
            }

            if (i == 0) {
                switch (kindDescriptor->m_kind) {
                case 1:
                    stateSelector = 4;
                    break;
                case 2:
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                    stateSelector = 3;
                    break;
                case 9:
                case 11:
                    stateSelector = 0;
                    break;
                case 10:
                    stateSelector = 6;
                    break;
                case 13:
                    stateSelector = 5;
                    break;
                case 12:
                    stateSelector = 2;
                    break;
                default:
                    stateSelector = 1;
                    break;
                }
            }
        }

        sInitCarBrickManager brickManagerInit(sInitCObject(0), brickSource, this);
        brickManager = new cCarBrickManager(&brickManagerInit);
        brickManager->m_State.flag22 = 1;

        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);

        String24 rev("Rev");
        String24 idle("Idle");
        String24 skid("Skid");
        String24 whoosh("Whoosh");
        String24 boom("Boom");
        String24 pitHum("PitHum");
        String24 pitAddBrick("PitAddBrick");
        String24 brickLost("BrickLost");
        String24 chassisBroken("ChassisBroken");

        static sFileName Filename1;
        static sFileName Filename2;
        switch (stateSelector) {
        case 0:
            Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\2strrev.vag");
            Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\2stidle.vag");
            break;
        case 1:
            Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\smaldrev.vag");
            Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\smaldidl.vag");
            break;
        case 3:
            Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\revpet1.vag");
            Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\idlepet2.vag");
            break;
        case 4:
            Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\revpet2.vag");
            Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\idlepet2.vag");
            break;
        case 5:
            Filename1 = sFileName("Game Data\\sounds\\mars\\ufo02.vag");
            Filename2 = sFileName("Game Data\\sounds\\mars\\blueeng.vag");
            break;
        case 6:
            Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\landyat.vag");
            Filename2 = sFileName("Game Data\\sounds\\car effects\\looped\\gravel.vag");
            break;
        default:
            Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\bigdrev.vag");
            Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\bigdidle.vag");
            break;
        }
        static sFileName Filename3("Game Data\\sounds\\car effects\\looped\\gravel.vag");
        static sFileName Filename4("Game Data\\sounds\\engines\\looped\\rageloop.vag");
        static sFileName Filename5("Game Data\\sounds\\engines\\looped\\rageboom.vag");
        static sFileName Filename6("Game Data\\sounds\\common\\pitshum.vag");
        static sFileName Filename7("Game Data\\sounds\\front end\\newbrick.vag");
        static sFileName Filename8("Game Data\\sounds\\front end\\newbrick.vag");
        static sFileName Filename9("Game Data\\sounds\\front end\\delete.vag");

        sInitSoundEffect revInit(rev, Filename1, m_objName, 1);
        sInitSoundEffect idleInit(idle, Filename2, m_objName, 1);
        sInitSoundEffect skidInit(skid, Filename3, m_objName, 1);
        sInitSoundEffect whooshInit(whoosh, Filename4, m_objName, 1);
        sInitSoundEffect boomInit(boom, Filename5, m_objName, 1);
        sInitSoundEffect pitHumInit(pitHum, Filename6, m_objName, 1);
        sInitSoundEffect pitAddBrickInit(pitAddBrick, Filename7, m_objName, 1);
        sInitSoundEffect brickLostInit(brickLost, Filename8, m_objName, 1);
        sInitSoundEffect chassisBrokenInit(chassisBroken, Filename9, m_objName, 1);

        sound->SfxAddSound(&revInit, this, 0);
        sound->SfxAddSound(&idleInit, this, 0);
        sound->SfxAddSound(&skidInit, this, 0);
        sound->SfxAddSound(&whooshInit, this, 0);
        sound->SfxAddSound(&boomInit, this, 0);
        sound->SfxAddSound(&pitHumInit, this, 0);
        sound->SfxAddSound(&pitAddBrickInit, this, 0);
        sound->SfxAddSound(&brickLostInit, this, 0);
        sound->SfxAddSound(&chassisBrokenInit, this, 0);

        soundObjects[1] = sound->SfxGetSound(this, &rev);
        soundObjects[0] = sound->SfxGetSound(this, &idle);
        soundObjects[2] = sound->SfxGetSound(this, &skid);
        soundObjects[3] = sound->SfxGetSound(this, &whoosh);
        soundObjects[4] = sound->SfxGetSound(this, &boom);
        soundObjects[5] = sound->SfxGetSound(this, &pitHum);
        soundObjects[6] = sound->SfxGetSound(this, &pitAddBrick);
        soundObjects[7] = sound->SfxGetSound(this, &brickLost);
        soundObjects[8] = sound->SfxGetSound(this, &chassisBroken);

        soundObjects[0]->SetVol(0.0f, 0.0f);
        soundObjects[0]->SetPitch(0.0f);
        soundObjects[0]->SetFlags(0x5c0);
        soundObjects[1]->SetVol(0.0f, 0.0f);
        soundObjects[1]->SetPitch(0.0f);
        soundObjects[1]->SetFlags(0x5c0);
        soundObjects[2]->SetVol(0.0f, 0.0f);
        soundObjects[2]->SetPitch(0.0f);
        soundObjects[2]->SetFlags(0x580);
        soundObjects[2]->StopSound();
        soundObjects[3]->SetVol(0.7f, 0.7f);
        soundObjects[3]->SetPitch(1.0f);
        soundObjects[3]->SetFlags(0x5c0);
        soundObjects[3]->StopSound();
        soundObjects[4]->SetVol(0.7f, 0.7f);
        soundObjects[4]->SetPitch(1.0f);
        soundObjects[4]->SetFlags(0x1c0);
        soundObjects[4]->StopSound();
        soundObjects[5]->SetVol(0.7f, 0.7f);
        soundObjects[5]->SetPitch(1.0f);
        soundObjects[5]->SetFlags(0x580);
        soundObjects[5]->StopSound();
        soundObjects[6]->SetVol(0.9f, 0.9f);
        soundObjects[6]->SetPitch(1.0f);
        soundObjects[6]->SetFlags(0x180);
        soundObjects[6]->StopSound();
        soundObjects[7]->SetVol(0.9f, 0.9f);
        soundObjects[7]->SetPitch(1.0f);
        soundObjects[7]->SetFlags(0x180);
        soundObjects[7]->StopSound();
        soundObjects[8]->SetVol(0.9f, 0.9f);
        soundObjects[8]->SetPitch(1.0f);
        soundObjects[8]->SetFlags(0x180);
        soundObjects[8]->StopSound();
    }

    cCar::InitialiseObject();
    if (created == 1 && racer->CanHaveShield() == 1)
        gTheGameManager.AddToShieldAnimator(m_renderObject, 0.0f);
    brickManager->InitialiseObject();

    Vector position(0.0f, 0.0f, 0.0f);
    Quaternion orientation(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    SetPosition(position);
    SetOrientation(orientation);
    SetPhysicsGroup(racer->m_i60);
    kindDescriptor = gpRaceData->m_players[racer->GetPlayerSlot()].m_wheelData;
    f_224 = 0.3f;
    m_seatPos = kindDescriptor->m_seat;

    for (unsigned int i = 0; i < 4; i++) {
        cLegoWheel *wheel = wheels[i];
        Vector offset;
        kindDescriptor->GetWheelOffset((int)i, offset);

        Vector mount;
        switch (i) {
        default:
            mount = Vector(-0.8f, 0.0f, 1.5f);
            break;
        case 1:
            mount = Vector(0.8f, 0.0f, 1.5f);
            break;
        case 2:
            mount = Vector(-0.8f, 0.0f, -1.5f);
            break;
        case 3:
            mount = Vector(0.8f, 0.0f, -1.5f);
            break;
        }
        wheel->m_dir2a0 = mount;
        wheel->m_modelOffset = offset;
        WheelIniter.mobilePhysics.pos = mount;

        wheel->InitialiseObject();
        wheel->LinkToParent(this, 0);

        if (b_248) {
            cCollisionShell *shell = wheel->cMobilePhysics::m_collObj->m_shell;
            if (shell->m_shape.m_numSpheres < 1) {
                shell->m_shape.m_spheres = wheelRecords[i];
                shell->m_shape.m_numSpheres = 1;
            }
            shell->m_shape.m_spheres[0].centre = Vector(0.0f, 0.0f, 0.0f);
            shell->m_shape.m_spheres[0].radius = 0.5f;
            shell->m_shape.m_spheres[0].radiusSquared = 0.2f;
        }

        if (created == 1) {
            if (kindDescriptor->m_kind <= 8 && gpRenderer->UsesShadowVolumes() == 1)
                wheel->m_renderObject->SetShadowable(1, 0, 1);
            if (racer->CanHaveShield() == 1)
                gTheGameManager.AddToShieldAnimator(wheel->m_renderObject, 0.0f);
        }

        wheel->m_physGroup = -4;
        if (kindDescriptor->m_kind <= 8)
            wheel->m_State.SetSleepingRender(0);
        else
            wheel->m_State.SetSleepingRender(1);
    }

    if (created == 1)
        ManageTextureAnimation(1, m_renderObject);

    wheels[0]->m_partnerWheel = wheels[1];
    wheels[1]->m_partnerWheel = wheels[0];
    wheels[2]->m_partnerWheel = wheels[3];
    wheels[3]->m_partnerWheel = wheels[2];

    m_groundedWheels = 0;
    i_1dc = -1;
    i_1e0 = 0;
    f_218 = racer->m_cornerSpeedBias * 2.0f;
    f_21c = racer->GetGrip();
    f_220 = racer->GetArmour();
    f_2b8 = 3.0f;
    f_2b4 = 12.0f;
    f_2b0 = f_2b8 + f_2b4;
    chassisHp = f_2b0;
    f_240 = m_CloseCamDist;

    int count = brickManager->m_brickCount;
    if (count == 0)
        count = 1;
    f_2c0 = (f_2b0 - f_2b8) / (float)count;
    f_2a4 = 0.0f;
    f_2a8 = 0.0f;
    f_2ac = 0.0f;
    f_230 = 0.0f;
    f_22c = 0.0f;
    m_surfaceProps = &racer->m_surfaceFX;

    f_244 = 0.15f * (brickSource->m_boundsMax.z - brickSource->m_boundsMin.z);
    if (f_244 < 1.0f)
        f_244 = 1.0f;
}

// cLegoCar::StoreSubFrameState(const Vector&,const Quaternion&)  (OG 0x004436e0, 0xa8; PS2 0x00285600) -- the
// in-between position is kept with the racer's seat offset applied.
void cLegoCar::StoreSubFrameState(const Vector &position, const Quaternion &rot)
{
    Vector seatPos = position;
    Vector offset;
    Quaternion lean;
    GetSubFrameSeat(offset, lean);      // port: retail takes both from the last step
    seatPos += offset;
    Quaternion seatRot = rot;
    seatRot *= lean;
    cObject::StoreSubFrameState(seatPos, seatRot);
}

void cLegoCar::StoreOldPQ()
{
    cMobilePhysics::StoreOldPQ();
    sOldCarPlace *old = FindOldPlace(this);
    if (old == 0)
        old = FindOldPlace(0);
    if (old == 0 || racer == 0)
        return;
    old->car = this;
    old->seatOffset = racer->m_seatOffset;
    old->seatOrient = racer->m_seatOrient;
    for (int i = 0; i < 4; i++) {
        if (wheels[i] != 0)
            old->wheels[i] = wheels[i]->m_relPos;
    }
}

void cLegoCar::GetSubFrameSeat(Vector &offset, Quaternion &orientation) const
{
    offset = racer->m_seatOffset;
    orientation = racer->m_seatOrient;
    const sOldCarPlace *old = gSubFrame != 0.0f ? FindOldPlace(this) : 0;
    if (old != 0) {
        offset.LinearInterpolation(old->seatOffset, racer->m_seatOffset, gSubFrame);
        orientation.LinearInterpolatation(old->seatOrient, racer->m_seatOrient, gSubFrame);
    }
}

Vector cLegoCar::GetSubFrameWheelPos(const cLegoWheel &wheel) const
{
    Vector position = wheel.m_relPos;
    const sOldCarPlace *old = gSubFrame != 0.0f ? FindOldPlace(this) : 0;
    for (int i = 0; old != 0 && i < 4; i++) {
        if (wheels[i] == &wheel)
            position.LinearInterpolation(old->wheels[i], wheel.m_relPos, gSubFrame);
    }
    return position;
}

// cLegoCar::ShutDownObject()  (OG 0x004425a0, 0x186; PS2 0x00283ca0) -- shut down the wheels, the bricks and the
// car itself, stop its sounds and delete the parts.
void cLegoCar::ShutDownObject()
{
    ManageTextureAnimation(0, m_renderObject);

    int i;
    for (i = 3; i >= 0; i--) {
        cLegoWheel *wheel = wheels[i];
        if (racer->CanHaveShield() == 1)
            gTheGameManager.RemoveFromShieldAnimator(wheel->m_renderObject);
        if (kindDescriptor->m_kind <= 8 && gpRenderer->UsesShadowVolumes() == 1)
            wheel->m_renderObject->SetShadowable(0, 0, 1);
        if (b_248) {
            // Port: retail does this at the end, through the wheel's collision object, which ShutDownObject has already deleted.
            scShape &shape = wheel->cMobilePhysics::m_collObj->m_shell->m_shape;
            shape.m_spheres = 0;
            shape.m_numSpheres = 0;
            delete wheelRecords[i];
        }
        wheel->ShutDownObject();
    }

    brickManager->ShutDownObject();
    if (racer->CanHaveShield() == 1)
        gTheGameManager.RemoveFromShieldAnimator(m_renderObject);
    cCar::ShutDownObject();

    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveSound(soundObjects[8]);
    ss->SfxRemoveSound(soundObjects[7]);
    ss->SfxRemoveSound(soundObjects[6]);
    ss->SfxRemoveSound(soundObjects[5]);
    ss->SfxRemoveSound(soundObjects[4]);
    ss->SfxRemoveSound(soundObjects[3]);
    ss->SfxRemoveSound(soundObjects[2]);
    ss->SfxRemoveSound(soundObjects[1]);
    ss->SfxRemoveSound(soundObjects[0]);

    delete brickManager;
    for (i = 3; i >= 0; i--)
        delete wheels[i];
}
