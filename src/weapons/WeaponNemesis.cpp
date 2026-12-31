// Weapon Nemesis.cpp — cWeaponNemesis. PS2 twin Weapon Nemesis.cpp / cWeaponNemesis. Backend base.

#include "InitSoundEffect.h"   // sInitSoundEffect -- the four SFX group statics
#include "SubFrame.h"
#include "PortableMaths.h"
#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include "WeaponNemesis.h"
#include "FileName.h"   // sDirectoryName (128-byte path value type) -- the four SFXFile statics
#include "String24.h"   // String24 + its two ctors (0x004a2170 / 0x004a2130)
#include "MathsConstants.h"
#include "MiniFigConstants.h"

// The tornado's reach and one over it; below, the step between the sixteen funnel slices.
const float cWeaponNemesis::m_EffectRadius = 30.0f;                      // 0x00533830
float cWeaponNemesis::m_OneOverEffectRadius = 1.0f / m_EffectRadius;     // 0x005753f8
const float cWeaponNemesis::m_GrowTime = 2.0f;      // 0x00533834
const float cWeaponNemesis::m_ReleaseTime = 6.0f;   // 0x00533838
const float cWeaponNemesis::m_FadeTime = 3.0f;      // 0x0053383c
const float cWeaponNemesis::m_WhorlMaxSize = 1.3f;           // 0x00533840
const float cWeaponNemesis::m_WhorlMaxSizeAttached = 0.4f;   // 0x00533844
float cWeaponNemesis::m_WhorlCircleAngle = (PI + PI) * 0.0625f;   // 0x00575260

// cWeaponNemesis::GetTotalWeaponEffectTime()  (OG 0x00486c40; PS2 cWeaponNemesis::GetTotalWeaponEffectTime) -- sum of the effect-time
// components (3 static floats). Operand order from the PS2 twin (computes Grow+Release, then +Fade);
// VC6 loads a `+` chain right to left, matching the OG Fade(0x53383c), Release(0x533838), Grow(0x533834).
float cWeaponNemesis::GetTotalWeaponEffectTime()
{
    return m_GrowTime + m_ReleaseTime + m_FadeTime;
}

// cWeaponNemesis::ShutDownObject()  (OG 0x00487690, 0x94 bytes; PS2 0x002df080, vtable slot 7) — run the
// cLegoWeapon base teardown, stop the 4 tracking sounds (@+0x4598..+0x45a4), then unload the two texture banks:
// 6 @+0x4590 and 16 @+0x3318, both high index first.
void cWeaponNemesis::ShutDownObject()
{
    cLegoWeapon::ShutDownObject();   // cLegoWeapon::ShutDownObject 0x00451be0 (PS2 0x002e7a40)
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveSound((cSoundEffect *)m_sounds[0]);
    ss->SfxRemoveSound((cSoundEffect *)m_sounds[1]);
    ss->SfxRemoveSound((cSoundEffect *)m_sounds[2]);
    ss->SfxRemoveSound((cSoundEffect *)m_sounds[3]);
    int *p = &m_whispTextures[5];
    int i = 6;
    do { gpRenderer->UnloadTexture(*p, 1); --p; --i; } while (i != 0);
    int *q = &m_textures[15];
    int j = 16;
    do { gpRenderer->UnloadTexture(*q, 1); --q; --j; } while (j != 0);
}

// cWeaponNemesis::ActivateWeapon(cLegoRacer*)  (vtable slot 22; folded with the Stealth copy at 0x0048e020)
void cWeaponNemesis::ActivateWeapon(cLegoRacer *racer)
{
    cLegoWeapon::ActivateWeapon(racer);
}

// cWeaponNemesis::cWeaponNemesis(sInitLegoWeapon*)  (OG 0x00486b90, 0x9e bytes; PS2 0x002ddf10) -- the two
// loops are the compiler's construction of m_ringQuads and m_whispQuads.
cWeaponNemesis::cWeaponNemesis(sInitLegoWeapon *init) : cLegoWeapon(init)
{
    m_kind = 1;
}

#include "LegoRacer.h"     // cLegoRacer::GetPosition
#include "Random.h"        // cRandomWrapper + cRandqfloat::GetScaledRand (header inline)

// cWeaponNemesis::UseWeapon()  (OG 0x00487730, 0x12d; PS2 0x002df170) -- launch the tornado: show the weapon,
// wake its collision, start it 2.0 above the racer and give each ring row a random starting angle.
void cWeaponNemesis::UseWeapon()
{
    state = 5;
    m_State.SetSleepingRender(0);
    m_State.SetFlag1(0);
    f188 = 1;
    m_stateTime = 0;
    m_origin = *m_target->GetPosition();
    m_f1a4 = 0;
    m_f1b4 = 0;
    m_f1b8 = 0;
    m_origin.y += 2.0f;
    m_f1bc = 0;
    m_f1ac = 0;
    m_firstPicture = 0;
    m_growRate = m_WhorlMaxSizeAttached / m_GrowTime;
    for (int i = 6; i >= 0; i--) {
        cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
        float range = PI + PI;
        m_angles[i] = random->m_randomEnabled == 0 ? 0.0f : random->a0.GetScaledRand(range);
    }
    _unk4594 = 1;
    m_sounds[0]->StartSound();
    m_sounds[1]->StartSound();
}

// cWeaponNemesis::DeactivateWeapon()  (OG 0x00487860, 0x47 bytes; PS2 0x002df360, 0xc8) -- raise the two
// hide/sleep flag bits on the weapon's flags word @+8, run the cLegoWeapon base deactivation, then stop the
// sub-object at +0x459c through its vtable slot 14.
//
// SIZE 0x47 RE-DERIVED AND CONFIRMED: `ret` at 0x004878a6, nine `90` bytes, next function
// cWeaponNemesis::UpdateObject at the 16-byte-aligned 0x004878b0.
//
// *** RE-ATTRIBUTED, AND THE OLD PREMISE WAS WRONG TWICE OVER. *** This lived in
// src/unknown/tu_00487860.cpp as `cUnk487860::Activate`, with a note asserting it was NOT a class method
// but an anonymous callback registered in a data table at 0x005338f8. LR2.MAP names it outright --
// `DeactivateWeapon__14cWeaponNemesisFv` -- and it sits between this class's own ShutDownObject
// (0x00487690) and UpdateObject (0x004878b0). Its appearance in that table is a REGISTRATION of a real
// method, not evidence against one. The `mov ecx,esi` before `call 0x00481500` was the tell: that is a
// THISCALL to cLegoWeapon::DeactivateWeapon, i.e. a base-class call, which only makes sense from a member.
//
// *** AND THE FLOOR WAS THE SAME INCOMPLETE TRANSCRIPTION AS 13v/13w. *** The old body wrote
// `if ((*lo & 8) != 8) *(unsigned *)(...) |= 8;` -- no inner re-test -- and scored 46.8%. Writing the
// never-taken re-test literally gives it exactly. Third instance of that class, third byte match.
//
// PER-BLOCK ASYMMETRY, as always: the bit-3 block carries the re-test and the 0x2000000 follow-up; the
// bit-1 (0x2) block does not. Value cached in a local per block, re-loaded between them, offset left
// FOLDED into the addressing mode because the base is `this`.
void cWeaponNemesis::DeactivateWeapon()
{
    m_State.SetSleepingRender(1);
    m_State.SetFlag1(1);
    cLegoWeapon::DeactivateWeapon();   // cLegoWeapon::DeactivateWeapon 0x00481500
    m_sounds[1]->StopSound();               // vtable slot 14 (+0x38)
}

// cWeaponNemesis::InitialiseObject()  (OG 0x00486c60, 0x96f bytes; PS2 0x002de080) -- the first time only: load the
// pictures of the tornado and its whisps and the four sounds. Every time: hide the weapon and set up both quad banks.
void cWeaponNemesis::InitialiseObject()
{
    if (!m_State.flag23) {
        char texName[60] = "game data\\common\\effects\\common\\textures\\tornado\\test01.tga";
        int i;
        for (i = 0; i < 16; i++) {
            int n = i + 1;
            texName[53] = (char)('0' + n / 10);
            texName[54] = (char)('0' + n % 10);
            m_textures[i] = gpRenderer->LoadTexture(texName, 0, -1, 1, 1);
        }
        char whispName[61] = "game data\\common\\effects\\common\\textures\\tornado\\whisp01.tga";
        for (i = 0; i < 6; i++) {
            int n = i + 1;
            whispName[54] = (char)('0' + n / 10);
            whispName[55] = (char)('0' + n % 10);
            m_whispTextures[i] = gpRenderer->LoadTexture(whispName, 0, -1, 1, 1);
        }

        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);

        static String24 SFXName1("Grow");
        static String24 SFXName2("Loop");
        static String24 SFXName3("Fade");
        static String24 SFXName4("Drop");
        static sFileName SFXFile1("Game Data\\sounds\\weapons\\ncharge.vag");
        static sFileName SFXFile2("Game Data\\sounds\\common\\looped\\cavewind.vag");
        static sFileName SFXFile3("Game Data\\sounds\\weapons\\ndissap.vag");
        static sFileName SFXFile4("Game Data\\sounds\\weapons\\ndrop.vag");
        static sInitSoundEffect SFXGrow(SFXName1, SFXFile1, m_objName, 1);
        static sInitSoundEffect SFXLoop(SFXName2, SFXFile2, m_objName, 1);
        static sInitSoundEffect SFXFade(SFXName3, SFXFile3, m_objName, 1);
        static sInitSoundEffect SFXDrop(SFXName4, SFXFile4, m_objName, 1);


        sound->SfxAddSound(&SFXGrow, this, 0);
        sound->SfxAddSound(&SFXLoop, this, 0);
        sound->SfxAddSound(&SFXFade, this, 0);
        sound->SfxAddSound(&SFXDrop, this, 0);
        m_sounds[0] = sound->SfxGetSound(this, &SFXName1);
        m_sounds[1] = sound->SfxGetSound(this, &SFXName2);
        m_sounds[2] = sound->SfxGetSound(this, &SFXName3);
        m_sounds[3] = sound->SfxGetSound(this, &SFXName4);

        m_sounds[0]->SetVol(1.0f, 1.0f);
        m_sounds[0]->SetPitch(1.0f);
        m_sounds[0]->SetFlags(0x1c0);
        m_sounds[0]->StopSound();
        m_sounds[1]->SetVol(1.0f, 1.0f);
        m_sounds[1]->SetPitch(1.0f);
        m_sounds[1]->SetFlags(0x5c0);
        m_sounds[1]->StopSound();
        m_sounds[2]->SetVol(1.0f, 1.0f);
        m_sounds[2]->SetPitch(1.0f);
        m_sounds[2]->SetFlags(0x1c0);
        m_sounds[2]->StopSound();
        m_sounds[3]->SetVol(1.0f, 1.0f);
        m_sounds[3]->SetPitch(1.0f);
        m_sounds[3]->SetFlags(0x1c0);
        m_sounds[3]->StopSound();
    }

    cLegoWeapon::InitialiseObject();

    // Hidden and asleep until it is used.
    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    m_State.SetFlag1(1);

    cBGRA colour;
    colour.b = 0x30;
    colour.g = 0x90;
    colour.r = 0xff;
    colour.a = 0xff;
    unsigned char c = (unsigned char)FloatToInt(0.0f);
    cBGRA cleared;
    cleared.a = c;
    cleared.b = c;
    cleared.g = c;
    cleared.r = c;

    // The 7 x 16 ring quads.
    int row, column;
    for (row = 0; row < 7; row++) {
        sRenderQuad *quad = m_ringQuads[row];
        for (column = 0; column < 16; column++, quad++) {
            quad->SetTexture(cTextureRect(m_textures[0]));
            quad->m_mode = 2;
            quad->SetColour(colour);
        }
    }

    // The last ring row fades out at its far edge.
    for (column = 0; column < 16; column++) {
        m_ringQuads[6][column].v[2].colour = cleared;
        m_ringQuads[6][column].v[3].colour = cleared;
    }

    // The 7 x 6 whisp quads: a picture for each column, and faded side edges.
    colour.b = 0xff;
    colour.g = 0x70;
    colour.r = 0x70;
    colour.a = 0xff;
    for (row = 0; row < 7; row++) {
        sRenderQuad *quad = m_whispQuads[row];
        for (column = 0; column < 6; column++, quad++) {
            quad->SetTexture(cTextureRect(m_whispTextures[column]));
            quad->m_mode = 2;
            quad->SetColour(colour);
            if (column == 0) {
                quad->v[0].colour = cleared;
                quad->v[2].colour = cleared;
            } else if (column == 5) {
                quad->v[1].colour = cleared;
                quad->v[3].colour = cleared;
            }
        }
    }

    m_State.SetFlags13_20(4);
}

#include "RenderObject.h"
#include "GameControl.h"       // gTheGameManager
#include "EffectsManager.h"
#include "CarSmoke.h"
#include "ControlData.h"

// cWeaponNemesis::UpdateObject(float)  (OG 0x004878b0, 0x551 bytes; PS2 0x002df430) -- turn the rings, and let the
// tornado grow (2), hang behind its racer until he lets it go or it hits him (3), run free (4) and fade (5). The
// howl follows its size, and it smokes.
int cWeaponNemesis::UpdateObject(float dt)
{
    int result = cLegoWeapon::UpdateObject(dt);
    if (state < 5)
        return result;

    m_f1b8 += dt * 2.0f;
    m_f1b4 += dt;
    m_f1bc += dt * 2.6f;
    m_f1ac += dt * 15.0f;
    if (m_f1ac > 1.0f) {
        m_f1ac -= 1.0f;
        m_firstPicture++;
        if (m_firstPicture > 15)
            m_firstPicture = 0;
    }

    if (_unk4594 & 1) {
        Vector position = *m_target->GetMobile()->GetPosition();
        Vector behind(0.0f, 0.0f, -3.0f);
        Matrix rotation;
        rotation = *m_target->GetOrientation();
        behind *= rotation;
        position += behind;
        m_origin = position;
    }

    for (int i = 6; i >= 0; i--)
        m_angles[i] += (float)(i + 6) * dt * 1.1f;

    switch (f188) {
    case 3: {
        m_stateTime += dt;
        if (m_stateTime > m_ReleaseTime) {
            sNemesisHit hit;
            hit.m_direct = 1;
            hit.m_strength = 15.0f;
            hit.m_direction = Vector(0.0f, 0.0f, 0.0f);
            m_target->HitRacerWithWeapon(m_kind, 0.0f, &hit);
            f188 = 5;
            m_stateTime = 0;
            m_growRate = m_f1a4 / m_FadeTime;
        }
        cControlData *data = m_target->GetControlData(0);
        if ((data->GetButtons() & 8) == 0) {
            f188 = 4;
            _unk4594 &= ~1;
            m_sounds[3]->StartSound();
        }
        break;
    }
    case 4:
        m_stateTime += dt;
        if (m_f1a4 < m_WhorlMaxSize) {
            m_f1a4 += dt * m_growRate;
            if (m_f1a4 > m_WhorlMaxSize)
                m_f1a4 = m_WhorlMaxSize;
        }
        if (m_stateTime > m_ReleaseTime) {
            f188 = 5;
            m_stateTime = 0;
            m_growRate = m_f1a4 / m_FadeTime;
        }
        break;
    case 5:
        if (m_stateTime == 0.0f)
            m_sounds[2]->StartSound();
        m_stateTime += dt;
        m_f1a4 -= dt * m_growRate;
        if (m_stateTime > m_FadeTime)
            DeactivateWeapon();
        break;
    default:
        f188 = 2;
        [[fallthrough]];
    case 2:
        m_stateTime += dt;
        m_f1a4 += dt * m_growRate;
        if (m_stateTime > m_GrowTime) {
            f188 = 3;
            m_stateTime = 0;
        }
        break;
    }

    float size = m_f1a4 / m_WhorlMaxSize;
    float volume = size * 0.5f + 0.5f;
    float pitch = size * 1.5f + 0.5f;
    m_sounds[1]->SetPitch(pitch);
    m_sounds[1]->SetVol(volume, volume);

    Vector smoke = m_origin;
    float spread = m_f1a4 * 0.5f;
    smoke.x += cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat(-spread, spread);
    cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
    smoke.y += random->GetCriticalRandFloat(m_f1a4 * 1.5f);
    smoke.z += cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat(-spread, spread);
    gTheGameManager.m_effectsMgr->carSmoke->MakeSmokeMask(smoke, m_f1a4 * 1.5f, 0xffff9030);
    SetPosition(m_origin);
    return 1;
}

#include "CollisionSystem.h"   // pCollisionSystem
#include "RaceData.h"   // gpRaceData
#include <math.h>   // sqrt

// cWeaponNemesis::PreparePhysics()  (OG 0x00487e20, 0x4b9 bytes; PS2 0x002dfa70) -- while the tornado blows, everything
// within its reach is dragged along: the other racers lose grip and are pushed sideways round it, loose objects are pulled in,
// swept round and lifted.
int cWeaponNemesis::PreparePhysics()
{
    if (state < 5) {
        return StandardPreparePhysics();
    }

    float reachSquared = m_EffectRadius;
    reachSquared *= reachSquared;
    static cAtomPhysics *pPhysObs[128];   // 0x00575698; retail passes the capacity in the first word

    int i;
    for (i = 0; i < gpRaceData->m_numRacers; i++) {
        cLegoRacer *racer = gpRaceData->m_racers[i];
        sNemesisHit hit;
        if (racer == m_target)
            continue;
        Vector offset = *racer->m_mobile->GetPosition();
        offset -= m_origin;
        float distance = offset.GetLengthSquared();
        if (distance <= reachSquared) {
            racer->m_gripLoss += 0.05f;
            if (racer->m_gripLoss > 1.0f)
                racer->m_gripLoss = 1.0f;
            distance = (float)sqrt(distance);
            float strength = (m_EffectRadius - distance) * m_OneOverEffectRadius;
            float z = offset.z;
            offset.y = 0.0f;
            offset.z = -offset.x;
            offset.x = z;
            offset.Normalise();
            hit.m_direct = 0;
            hit.m_strength = strength * 0.8f;
            hit.m_direction = offset;
            racer->HitRacerWithWeapon(m_kind, 0.0f, &hit);
        }
    }

    int count = pCollisionSystem->GetClosestMobiles(m_origin, m_EffectRadius, pPhysObs, 128);
    cAtomPhysics **object = pPhysObs;
    for (i = 0; i < count; i++, object++) {
        cAtomPhysics *body = *object;
        Vector position = *body->GetPosition();
        position -= m_origin;
        float distanceSquared = position.GetLengthSquared();
        if (distanceSquared > reachSquared)
            continue;
        int group = ((cGeneralMobile *)body->m_owner)->GetPhysicsGroup();
        if (group >= 0x400 && (group & 0x7f) != 2)
            continue;
        if (group == -4)
            continue;

        cGeneralMobile *mobile = (cGeneralMobile *)body->m_owner;
        Vector force = *mobile->GetPosition();
        force -= m_origin;
        float distance = force.GetLength();
        float strength = (m_EffectRadius - distance) * m_OneOverEffectRadius;
        float pull = strength * 2.0f;
        strength -= 0.3f;
        if (strength < 0.0f)
            strength = 0.0f;
        if (pull > 1.0f) {
            if (pull > 1.5f)
                pull = 1.0f - (pull - 1.0f);
            else
                pull = 1.0f;
        }
        if (pull < 0.0f)
            pull = 0.0f;

        force.y = 0.0f;
        force *= 1.0f / distance;
        force *= 1.0f / cMobilePhysics::DeltaTime;
        Vector sweep = force;
        force *= pull;
        force *= -10.0f;
        float z = sweep.z;
        sweep.z = -sweep.x;
        sweep.x = z;
        sweep *= strength;
        sweep *= 2.0f;
        force += sweep;
        if (mobile->cMobilePhysics::m_owner->m_State.IsSleeping())
            mobile->cMobilePhysics::m_owner->m_State.SetFlag1(0);
        force *= 0.2f;
        float weight = m_mass;
        weight *= cMobilePhysics::AccelDueToGravity;
        force.y = -weight;
        mobile->GetForce() += force;
    }
    return 0;
}

// cWeaponNemesis::Render()  (OG 0x004882e0, 0x575 bytes; PS2 0x002dfef0) -- the tornado is a stack of eight rings
// that get wider and wobble, joined by seven bands of quads; a short piece of a second band turns around each of the
// first seven rings (as cBonusVortex::Render). Until it is let go it hangs three units behind its racer.
void cWeaponNemesis::Render()
{
    if (state == 5 && f188 != 1) {
        Vector centre;
        if (_unk4594 & 1) {
            Vector position = m_target->m_mobile->m_renderObject->m_position;
            Vector behind(0.0f, 0.0f, -3.0f);
            Matrix rotation;
            // port: the direction of the car between two steps, like its position. Retail takes the one of the driver, which is a part
            // of a step off when the car turns. Not from the render object, that one leans.
            const cAtomPhysics *car = m_target->m_mobile->m_physics;
            Vector oldPosition;
            Quaternion oldFacing, facing;
            car->GetOldPQ(oldPosition, oldFacing);
            facing.LinearInterpolatation(oldFacing, *car->GetQuaternion(), gWorldSubFrame);
            rotation = facing;
            behind *= rotation;
            position += behind;
            centre = position;
        } else {
            centre = gWorldSubFrame == 0.0f ? *GetPosition() : m_renderObject->m_position;       // port
        }

        // port: turned and grown between two steps
        const float turnA = InSubFramePerSecond(m_f1b8, 2.0f), turnB = InSubFramePerSecond(m_f1b4, 1.0f), turnC = InSubFramePerSecond(m_f1bc, 2.6f);
        float drawnSize = m_f1a4;
        if (f188 == 2 || (f188 == 4 && m_f1a4 < m_WhorlMaxSize))
            drawnSize = InSubFramePerSecond(m_f1a4, m_growRate);
        else if (f188 == 5 && m_stateTime > 0.0f)
            drawnSize = InSubFramePerSecond(m_f1a4, -m_growRate);

        static Vector WhorlCentreLevels[8];    // 0x00575268
        static Vector WhorlPoints[8][16];      // 0x00574a28
        static Vector CirclePoints[7][14];     // 0x005744e0
        int i, j;

        float scale = drawnSize / m_WhorlMaxSizeAttached;
        if (scale > 1.0f)
            scale = 1.0f;
        for (j = 0; j < 8; j++) {
            float height = (float)j;
            float sway = (float)(j + 1) * 0.2f * scale;
            float angle = height * 0.6f + turnB;
            WhorlCentreLevels[j].x = (float)Cos(angle) * sway;
            WhorlCentreLevels[j].z = (float)Sin(angle) * sway;
            WhorlCentreLevels[j].y = height * drawnSize * 0.8f;
            WhorlCentreLevels[j] += centre;
        }

        float size = drawnSize;
        for (i = 0; i < 8; i++) {
            const Vector &middle = WhorlCentreLevels[i];
            float radius = size * 0.3f;
            size *= 1.5f;
            float angle = turnA;
            float wobble = turnC;
            Vector *point = WhorlPoints[i];
            for (j = 0; j < 16; j++, point++) {
                point->x = (float)Cos(angle) * radius + middle.x;
                point->y = (float)Cos(wobble) * radius * 0.1f + middle.y;
                point->z = (float)Sin(angle) * radius + middle.z;
                angle += m_WhorlCircleAngle;
                wobble += m_WhorlCircleAngle;
            }
            if (i != 7) {
                point = CirclePoints[i];
                radius = radius * 1.1f + 0.2f;
                angle = InSubFramePerSecond(m_angles[i], (float)(i + 6) * 1.1f);
                wobble = turnC;
                float height = radius * 0.2f;
                float toRadians = PI * (1.0f / 180.0f);
                float step = toRadians * 15.0f;
                for (j = 0; j < 7; j++) {
                    point->x = (float)Cos(angle) * radius * 1.1f + middle.x;
                    point->y = (float)Cos(wobble) * radius * 0.1f + middle.y;
                    point->z = (float)Sin(angle) * radius * 1.1f + middle.z;
                    point++;
                    *point = point[-1];
                    point->y += height;
                    point++;
                    angle += step;
                    wobble += step;
                }
            }
        }

        for (i = 0; i < 7; i++) {
            sRenderQuad *quad = m_ringQuads[i];
            for (j = 0; j < 16; j++, quad++) {
                int next = j + 1;
                if (next >= 16)
                    next = 0;
                quad->v[0].pos = WhorlPoints[i][j];
                quad->v[2].pos = WhorlPoints[i + 1][j];
                quad->v[1].pos = WhorlPoints[i][next];
                quad->v[3].pos = WhorlPoints[i + 1][next];
                quad->m_material = m_textures[(m_firstPicture + j) % 16];
                cRenderer *renderer = gpRenderer;
                renderer->AddSorted(RENDER_TYPE_3, 0, quad, 0x64);
            }
        }

        for (i = 0; i < 7; i++) {
            Vector *point = CirclePoints[i];
            sRenderQuad *quad = m_whispQuads[i];
            for (j = 0; j < 6; j++, quad++, point += 2) {
                quad->v[0].pos = point[0];
                quad->v[1].pos = point[2];
                quad->v[2].pos = point[1];
                quad->v[3].pos = point[3];
                cRenderer *renderer = gpRenderer;
                renderer->AddSorted(RENDER_TYPE_3, 0, quad, 0x64);
            }
        }
    }
}
