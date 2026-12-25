// Weapon CorkScrew.cpp — cWeaponCorkScrew. PS2 twin Weapon CorkScrew.cpp / cWeaponCorkScrew. Backend base.

#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830
#include "WeaponCorkScrew.h"
#include "LegoRacer.h"
#include "LegoWeapon.h"       // DisableCollisions (0x4b9830, __cdecl)
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem
#include "SoundEffect.h"      // cSoundEffect::StopSound
#include "Renderer.h"         // cRenderer::UnloadTexture (0x4c0ee0)

#include "RenderContext.h"   // sRenderContext::DrawBatch (slot 0) -- the shared effect-batch entry
#include "Maths.h"           // complete Vector -- GetZOrder takes const Vector*
#include "Spinner.h"         // sInitSpinner
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "Skidmark.h"         // cEffectSkidmarks
#include "EffectsManager.h"   // cEffectsManager::corkFurrow
#include "GameControl.h"      // gTheGameManager
#include "WeaponSlizer.h"     // cWeaponSensor
#include <string.h>
#include "InitSoundEffect.h"

const float cWeaponCorkScrew::m_CorkBuildTime = 4.5f;   // 0x0053365c
const float cWeaponCorkScrew::m_CorkFireTime = 0.0f;    // 0x00533660

// Spins the drill tip about its long axis, 600 turns a minute.
static sInitSpinner MyInitSpinnerCO(sInitCObject(0, String24("NoName"), String24("")),   // 0x00573a80
                                    Vector(0.0f, 0.0f, 1.0f), 600.0f, Vector(0.0f, 0.0f, 0.0f), 0.0f, 0.0f, 0.0f);

// The drill tip and the corkscrew itself (LR2.MAP names).
static sInitGeneralMobile MyInitDrillTipGM = sInitGeneralMobile(   // 0x00573eb8
    sInitCObject(0),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 2.67f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.0f, 0.5f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    "game data\\common\\weapons\\corkscrew\\models\\corkscrew_drill.md2");
sInitWeaponCorkScrew DefaultLWCorkScrewInit = sInitLegoWeapon(sInitGeneralMobile(   // 0x00573fb0
    sInitCObject(0),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.0f, 1.0f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    sFileName("game data\\common\\weapons\\corkscrew\\models\\corkscrew_rocket.md2")));

// cWeaponCorkScrew::cWeaponCorkScrew(sInitLegoWeapon*)  (OG 0x00483a50, 0x6d bytes; PS2 0x0031b1f0)
cWeaponCorkScrew::cWeaponCorkScrew(sInitLegoWeapon *init) : cLegoWeapon(init)
{
    m_kind = 4;
    m_engineTex[0] = -1;
}

// cWeaponCorkScrew::InitialiseObject()  (OG 0x00483b20, 0xa05 bytes; PS2 0x0031b590) -- name the drill tip and its spinner
// after this weapon; the first time only, load the sounds, make the two parts and the sensor and load the trail
// textures. Every time: hide all of it.
void cWeaponCorkScrew::InitialiseObject()
{
    strcpy(MyInitDrillTipGM.owner.d, m_objName.d);
    strcpy(MyInitDrillTipGM.name.d, m_objName.d);
    strcat(MyInitDrillTipGM.name.d, "Drill");
    strcpy(MyInitSpinnerCO.owner.d, MyInitDrillTipGM.name.d);
    strcpy(MyInitSpinnerCO.name.d, MyInitDrillTipGM.name.d);
    strcat(MyInitSpinnerCO.name.d, "SPN");

    if (!m_State.flag23) {
        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
        String24 launchName("Launch");
        String24 flyName("FlyLoop");
        String24 explodeName("Explode");
        String24 drillName("Drill");
        static sFileName SFXFile1("Game Data\\sounds\\weapons\\csfire.vag");
        static sFileName SFXFile2("Game Data\\sounds\\weapons\\loops\\CSfly.vag");
        static sFileName SFXFile3("Game Data\\sounds\\weapons\\bhhit.vag");
        static sFileName SFXFile4("Game Data\\sounds\\weapons\\loops\\CSDrill.vag");
        static sInitSoundEffect SFXLaunch(launchName, SFXFile1, m_objName, 1);
        static sInitSoundEffect SFXFly(flyName, SFXFile2, m_objName, 1);
        static sInitSoundEffect SFXExplode(explodeName, SFXFile3, m_objName, 1);
        static sInitSoundEffect SFXDrill(drillName, SFXFile4, m_objName, 1);
        sound->SfxAddSound(&SFXLaunch, this, 0);
        sound->SfxAddSound(&SFXFly, this, 0);
        sound->SfxAddSound(&SFXExplode, this, 0);
        sound->SfxAddSound(&SFXDrill, this, 0);

        snd5ac = sound->SfxGetSound(this, &launchName);
        snd5ac->SetVol(1.0f, 1.0f);
        snd5ac->SetPitch(1.0f);
        snd5ac->SetFlags(0x1c0);
        snd5ac->StopSound();
        snd5b0 = sound->SfxGetSound(this, &flyName);
        snd5b0->SetVol(1.0f, 1.0f);
        snd5b0->SetPitch(1.0f);
        snd5b0->SetFlags(0x5c0);
        snd5b0->StopSound();
        snd5b4 = sound->SfxGetSound(this, &explodeName);
        snd5b4->SetVol(1.0f, 1.0f);
        snd5b4->SetPitch(1.0f);
        snd5b4->SetFlags(0x1c0);
        snd5b4->StopSound();
        snd5b8 = sound->SfxGetSound(this, &drillName);
        snd5b8->SetVol(1.0f, 1.0f);
        snd5b8->SetPitch(1.0f);
        snd5b8->SetFlags(0x5c0);
        snd5b8->StopSound();

        sub1f4 = new cGeneralMobile(12, &MyInitDrillTipGM);
        sub1f4->m_State.SetFlag22(1);
        sub1f8 = new cSpinner(MyInitSpinnerCO);
        sub1f8->m_State.SetFlag22(1);
        if (m_engineTex[0] == -1) {
            m_engineTex[0] = gpRenderer->LoadTexture("Game data\\common\\textures\\corkscrew_trail_01.tga", 0, -1, 1, 1);
            m_engineTex[1] = gpRenderer->LoadTexture("Game data\\common\\textures\\corkscrew_trail_02.tga", 0, -1, 1, 1);
            m_engineTex[2] = gpRenderer->LoadTexture("Game data\\common\\textures\\corkscrew_trail_03.tga", 0, -1, 1, 1);
            m_engineTex[3] = gpRenderer->LoadTexture("Game data\\common\\textures\\corkscrew_trail_04.tga", 0, -1, 1, 1);
        }
        sub208 = new cWeaponSensor;
        sub208->m_State.SetFlag22(1);
    }
    cLegoWeapon::InitialiseObject();
    sub208->InitialiseObject();

    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    m_State.SetFlag1(1);
    cCollisionSystem::DisableCollisions(m_collObj);
    cCollisionSystem::DisableCollisions(sub208->m_collObj);
    m_State.SetFlags13_20(4);

    sub1f4->InitialiseObject();
    sub1f8->InitialiseObject();
    sub1f4->m_State.SetSleepingRender(1);
    sub1f4->m_State.SetSleepingUpdate(1);
    sub1f4->m_State.SetFlag1(1);
    sub208->m_State.SetFlag1(1);
    sub208->m_State.SetSleepingUpdate(1);

    m_furrowUp = Vector(0.0f, 1.0f, 0.0f);
    m_furrow = -1;
    InitEngineEffect();
}

// cWeaponCorkScrew::DeactivateWeapon()  (OG 0x00484960, 0xf3 bytes) -- take the drill out of the collision
// system, hide the weapon and two of its three parts, and stop the engine and furrow sounds.
void cWeaponCorkScrew::DeactivateWeapon()
{
    cCollisionSystem::DisableCollisions(m_collObj);
    cCollisionSystem::DisableCollisions(sub208->m_collObj);
    m_State.SetSleepingRender(1);
    m_State.SetFlag1(1);
    sub1f4->m_State.SetSleepingRender(1);
    sub1f4->m_State.SetFlag1(1);
    sub208->m_State.SetSleepingRender(1);
    sub208->m_State.SetFlag1(1);
    cLegoWeapon::DeactivateWeapon();
    snd5b0->StopSound();
    snd5b8->StopSound();
    m_phase = 0;
}

// cWeaponCorkScrew::AddFurrow(const Vector&, int)  (OG 0x00485160, 0xd5 bytes; the PS2 build has it inside
// PreparePhysics, LR2.MAP lists the name as unused) -- open the furrow trail behind the drill, or lengthen it. A faint piece starts it.
void cWeaponCorkScrew::AddFurrow(const Vector &position, int faint)
{
    Vector place = position;
    cEffectSkidmarks *furrows = gTheGameManager.m_effectsMgr->corkFurrow;
    if (m_furrow == -1)
        m_furrow = furrows->StartSkidmark(1.5f, place, m_furrowUp, cBGRA(16, 16, 16, 32));
    else
        furrows->AddSkidmark(m_furrow, place, m_furrowUp, faint ? cBGRA(16, 16, 16, 32) : cBGRA(128, 128, 128, 255));
    snd5b8->StartSound();
}

// cWeaponCorkScrew::StopFurrow()  (OG 0x00485240, 0x2f bytes) -- close the open furrow trail, if there is one.
void cWeaponCorkScrew::StopFurrow()
{
    if (m_furrow == -1)
        return;
    gTheGameManager.m_effectsMgr->corkFurrow->CloseSkidmark(m_furrow);
    snd5b8->StopSound();
}

// cWeaponCorkScrew::Render()  (OG 0x00485110, 0x4d bytes; PS2 0x31d180, primary slot 12) -- run the cObject
// base render unconditionally, then, only while the weapon is in state 3, draw the eight 0x70-byte corkscrew
// segments starting at +0x22c, each depth-sorted by cRenderer::GetZOrder on the position at segment+0x10.
//
// *** THE ROW'S pc_size 0x4e IS OFF BY ONE; THE REAL SIZE IS 0x4d. *** The `ret` is at 0x0048515c, then
// three `90` bytes to the 16-byte-aligned next function at 0x00485160. The row's own pc_size_note says
// "Ends `c3` at 0x0048515d", which is the first PADDING byte, not the `ret`. An over-long size would have
// disassembled that `90` as a spurious trailing `nop` in the OG stream. Second bad size in two ticks.
//
// ONE WALKING POINTER, NOT TWO. The OG advances BOTH esi and edi by 0x70 each iteration, which looks like
// two source pointers. The PS2 twin has a single `iVar3` and passes `iVar3 + 0x10` to GetZOrder -- so the
// second register is VC6 STRENGTH-REDUCING the `+0x10` sub-expression into its own induction variable.
// Writing two pointers in source would be copying the optimiser.
//
// `seg` IS DECLARED BEFORE THE BASE CALL because the OG computes `lea esi,[edi+0x22c]` before
// `call cObject::Render` and keeps it in a callee-saved register across that call -- the twin declares it
// first too.
//
// gpRenderer IS RE-READ TWICE PER ITERATION (once for GetZOrder, once for the device) -- the OG reloads
// 0x00549dfc both times, so neither read is hoisted.
void cWeaponCorkScrew::Render()
{
    sRenderQuad *seg = m_quads;
    cObject::Render();                    // cObject::Render 0x004aa790
    if (m_phase == 3) {
        int i = 0;
        do {
            int z = gpRenderer->GetZOrder(&seg->v[0].pos);
            gpRenderer->AddSorted(3, 0, seg, z);
            i++;
            seg++;
        } while (i < 8);
    }
}
// cWeaponCorkScrew::~cWeaponCorkScrew()  (OG 0x00483b00, 0x12 bytes) — restore both vtables (primary
// 0x005336b4 @+0, secondary 0x00533664 @+0x58) then tail-call (jmp) the cGeneralMobile base dtor 0x004bcea0.
// The body is EMPTY on purpose: all 0x12 bytes are compiler-generated from the class shape, and MSVC
// derives ??_G (0x00483ae0) and the adjustor{88} thunk (0x00485a00) from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cWeaponCorkScrew::~cWeaponCorkScrew()
{
}

// cWeaponCorkScrew::ShutDownObject()  (OG 0x004845b0, 0x10e; slot 7) -- disable this weapon's collision object
// and the +0x208 sub-object's, stop all three sub-objects (slot 7), run the cLegoWeapon base teardown, unload
// the four textures (+0x224..+0x218), scalar-delete the three sub-objects (+0x208/+0x1f8/+0x1f4) if present,
// then stop the four active sounds (+0x5b8..+0x5ac) via the sound system.
void cWeaponCorkScrew::ShutDownObject()
{
    cCollisionSystem::DisableCollisions(m_collObj);
    cCollisionSystem::DisableCollisions(sub208->m_collObj);
    sub1f8->ShutDownObject();
    sub1f4->ShutDownObject();
    sub208->ShutDownObject();
    cLegoWeapon::ShutDownObject();   // cLegoWeapon::ShutDownObject 0x00451be0 (PS2 0x002e7a40)
    gpRenderer->UnloadTexture(m_engineTex[3], 1);
    gpRenderer->UnloadTexture(m_engineTex[2], 1);
    gpRenderer->UnloadTexture(m_engineTex[1], 1);
    gpRenderer->UnloadTexture(m_engineTex[0], 1);
    if (sub208 != 0)
        delete sub208;
    if (sub1f8 != 0)
        delete sub1f8;
    if (sub1f4 != 0)
        delete sub1f4;
    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
    snd->SfxRemoveSound(snd5b8);
    snd->SfxRemoveSound(snd5b4);
    snd->SfxRemoveSound(snd5b0);
    snd->SfxRemoveSound(snd5ac);
}

// cWeaponCorkScrew::GetTotalWeaponEffectTime()  (OG 0x00483ad0; PS2 cWeaponCorkScrew::GetTotalWeaponEffectTime)
// -- total on-screen time = build-up time + fire time. PS2 returns m_CorkBuildTime + m_CorkFireTime.
float cWeaponCorkScrew::GetTotalWeaponEffectTime()
{
    return m_CorkBuildTime + m_CorkFireTime;
}

#include "Maths.h"   // Vector::operator*=(const Matrix&) 0x004a4e00, Matrix

#include <stdlib.h>


// cWeaponCorkScrew::UpdateEngineEffect()  (OG 0x004852e0, 0x236; PS2
// UpdateEngineEffect__16cWeaponCorkScrewFv 0x31d3c0) -- body-confirmed. Rebuild the eight quads of the
// corkscrew's drill trail.
//
// The trail is a stack of 8 quads (base +0x238, stride 0x70) that taper and recede: the half-width starts
// at 0.75 and shrinks by 0.09 per quad, while the depth starts at -2.0 and recedes by a RANDOMISED step --
// ((rand() & 31) + 16) / 256, drawn ONCE before the loop so every quad in a rebuild shares it.
//
// Each quad writes its texture handle (picked from the +0x218 table by the ring counter >> 1) then four
// corners in the order (-w,+w), (+w,+w), (-w,-w), (+w,-w). Every corner is built in ONE reused stack
// Vector, transformed in place by the object's orientation matrix, and then offset by the object's world
// position (+0x78..+0x80) -- so the transform applies to the local corner offset, not the final point.
void cWeaponCorkScrew::UpdateEngineEffect()
{
    Matrix m = *GetRotationMat();   // cMobilePhysics slot 6 through the +0x58 base

    int r = rand();
    float w = 0.75f;
    float z = -2.0f;
    for (int i = 0; i < 8; i++) {
        float nw = -w;
        m_quads[i].m_material = m_engineTex[m_engineFrame >> 1];

        Vector v;
        v.Set(nw, w, z);
        v *= m;
        v += pos;
        m_quads[i].v[0].pos = v;

        v.Set(w, w, z);
        v *= m;
        v += pos;
        m_quads[i].v[1].pos = v;

        v.Set(nw, nw, z);
        v *= m;
        v += pos;
        m_quads[i].v[2].pos = v;

        v.Set(w, nw, z);
        v *= m;
        v += pos;
        m_quads[i].v[3].pos = v;

        z -= ((r & 0x1f) + 0x10) / 32.0f / 8.0f;
        w -= 0.09f;
    }

    m_engineFrame++;
    if (m_engineFrame == 8)
        m_engineFrame = 0;
}

#include "CollisionSystem.h"   // cCollisionInfo / cAtomPhysics::m_owner
#include "String24.h"
#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

// cWeaponCorkScrew::CollisionCallBack(cCollisionInfo*, cPhysicsCollInfo&)
//   (OG 0x00485980, 0xd bytes; PS2 0x0031dbf0, 12 bytes)
//
// Override of cMobilePhysics slot 15, so `this` arrives as the +0x58 subobject: the retail store at
// [ecx+0x14c] is m_collided (+0x1a4), immediately after the state field @+0x1a0 that Render keys off.
// BOTH PARAMETERS ARE UNREAD by the OG -- `ret 8` is the whole arity evidence, and it matches the
// oracle's FP14cCollisionInfoR16cPhysicsCollInfo (pointer + reference).
void cWeaponCorkScrew::CollisionCallBack(cCollisionInfo *, cPhysicsCollInfo &)
{
    m_collided = 1;
}

// cWeaponCorkScrew::PreventCollisionImpulse(cCollisionInfo*)
//   (OG 0x00485990, 0x4d bytes; PS2 0x0031dc00, 132 bytes)
//
// Override of cMobilePhysics slot 13 (`this` = +0x58 subobject; the retail `-0x58`s are the conversions
// of `this` to the weapon object). Of the two colliding bodies take the owner that is NOT this weapon and
// send it LRMSG_HitByCorkScrew; then, if that owner's physics body is mobile, let the impulse through
// unless its immobile bit (cAtomPhysics::flags bit 0) is set.
//
// ORDER DIFFERS FROM THE ICESPIKES TWIN: that one gates FIRST and notifies second; this one notifies
// unconditionally and gates after. The physics pointer is RE-READ for the flag test (the OG loads it
// twice). `ret 4`; both exits set eax explicitly, so the return is int.
int cWeaponCorkScrew::PreventCollisionImpulse(cCollisionInfo *info)
{
    cObject *other = info->bodyA->m_owner;
    if (this == other)
        other = info->bodyB->m_owner;

    other->ProcessMessage(LRMSG_HitByCorkScrew, this);

    if (other->m_physics->IsMobile(0))
        return other->m_physics->IsFree();
    return 0;
}

// cWeaponCorkScrew::ActivateWeapon(cLegoRacer*)  (OG 0x004846c0, 0x8d; PS2 0x0031c330)
void cWeaponCorkScrew::ActivateWeapon(cLegoRacer *racer)
{
    cLegoWeapon::ActivateWeapon(racer);
    SetPhysicsGroup(m_target->m_i60);
    cCollisionSystem::DisableCollisions(m_collObj);
    cCollisionSystem::DisableCollisions(sub1f4->m_collObj);
    cCollisionSystem::DisableCollisions(sub208->m_collObj);
    m_colour1fc = cBGRA(255, 255, 128, 128);
    m_colour200 = cBGRA(255, 255, 16, 128);
    m_phase = 0;
}

// cWeaponCorkScrew::InitEngineEffect()  (OG 0x00485270, 0x6a; PS2 0x0031d270) -- texture, corners and colour of
// the eight engine quads; UpdateEngineEffect moves them.
void cWeaponCorkScrew::InitEngineEffect()
{
    int texture = m_engineTex[0];
    cBGRA colour(255, 255, 255, 255);
    for (int i = 0; i < 8; i++) {
        m_quads[i].m_mode = 2;
        m_quads[i].m_material = texture;
        m_quads[i].v[0].u = 0.0f;
        m_quads[i].v[1].u = 1.0f;
        m_quads[i].v[2].u = 0.0f;
        m_quads[i].v[3].u = 1.0f;
        m_quads[i].v[0].v = 1.0f;
        m_quads[i].v[1].v = 1.0f;
        m_quads[i].v[2].v = 0.0f;
        m_quads[i].v[3].v = 0.0f;
        m_quads[i].v[0].colour = colour;
        m_quads[i].v[1].colour = colour;
        m_quads[i].v[2].colour = colour;
        m_quads[i].v[3].colour = colour;
    }
}

// cWeaponCorkScrew::UseWeapon()  (OG 0x00484750, 0x202 bytes; PS2 0x0031c3b0) -- let the drill go along the
// racer's facing with the racer's own momentum, wake its parts, and start its sounds.
void cWeaponCorkScrew::UseWeapon()
{
    state = 4;
    m_time = 0.0f;
    m_driveSpeed = 50.0f;
    m_phase = 1;
    m_State.SetSleepingRender(0);
    m_State.SetFlag1(0);
    sub1f4->m_State.SetSleepingRender(0);
    sub1f4->m_State.SetFlag1(0);
    sub208->m_State.SetFlag1(0);
    sub208->m_State.SetSleepingUpdate(0);
    m_hold.z = 0.0f;
    m_hold.x = 0.0f;
    m_hold.y = 2.0f;

    Matrix rot;
    rot = *m_target->GetOrientation();
    m_up.x = rot.Get(0, 1);
    m_up.y = rot.Get(1, 1);
    m_up.z = rot.Get(2, 1);
    m_drive.x = rot.Get(0, 2);
    m_drive.y = rot.Get(1, 2);
    m_drive.z = rot.Get(2, 2);
    m_drive *= 1500.0f;
    m_linMomentum = m_target->m_mobile->GetVel() *= m_mass;

    cCollisionSystem::EnableCollisions(GetCollisionObject());
    cCollisionSystem::EnableCollisions(sub208->GetCollisionObject());
    m_groundUp = m_up;
    m_i1f0 = 0;
    snd5ac->StartSound();
    snd5b0->StartSound();
    snd5b0->SetVol(0.0f, 0.0f);
    m_engineFrame = 0;
    m_released = 0;
}

// cWeaponCorkScrew::PreparePhysics()  (OG 0x00485520, 0x281 bytes; PS2 0x0031d6b0) -- while drilling, clear the
// accumulated physics state and head for a point held just off the ground the sensor sees, leaving the furrow at the
// ground itself; with no ground ahead, close the furrow and carry on as before.
int cWeaponCorkScrew::PreparePhysics()
{
    if (m_phase == 3) {
        m_accum108 = Vector(0.0f, 0.0f, 0.0f);
        m_angVel = Vector(0.0f, 0.0f, 0.0f);
        m_angMomentum = Vector(0.0f, 0.0f, 0.0f);
        m_accumFC = Vector(0.0f, 0.0f, 0.0f);

        cCollisionInfo info;
        if (sub208->GetSensorInfo(&info) != 0) {
            m_groundUp = info.normal;
            float height = info.dist - 1.2f;
            Vector way = *sub208->GetPosition();
            way.AddScaled(-height, sub208->m_facing);
            way -= pos;
            way.Normalise();
            m_wantedVel.SetScaled(way, m_driveSpeed);

            Vector ground = *sub208->GetPosition();
            ground.AddScaled(-info.dist, sub208->m_facing);
            m_furrowUp = m_groundUp;
            AddFurrow(ground, 0);
        } else {
            StopFurrow();
            m_collided = 1;
            m_wantedVel = m_vel;
        }
    }
    return 0;
}

#include "Random.h"       // cRandomWrapper
#include "DustPuffs.h"    // cEffectDustPuffs

// [inferred] A decision draw from 0 up to `scale`: UpdatePhysics 0x004857b0 returns 0 past the scaling while the draws are off.
static inline float CriticalRand(cRandomWrapper *random, float scale)
{
    if (random->m_randomEnabled == 0)
        return 0.0f;
    return random->a0.GetScaledRand(scale);
}

// cWeaponCorkScrew::UpdatePhysics()  (OG 0x004857b0, 0x1c5; PS2 0x0031d9b0) -- while drilling, ease the velocity towards
// the wanted one, move on, throw up some dust from below, and put the sensor one step ahead.
int cWeaponCorkScrew::UpdatePhysics()
{
    if (m_phase == 3) {
        float size = CriticalRand(cRandomWrapper::GetRandomWrapper(), 0.5f) + 0.5f;
        Vector d = m_wantedVel;
        d -= m_vel;
        m_vel.AddScaled(DeltaTime * 10.0f, d);
        pos.AddScaled(DeltaTime, m_vel);
        m_linMomentum = m_vel;
        Vector below = pos;
        below.y -= 0.5f;
        gTheGameManager.m_effectsMgr->dustPuffs->MakeDustParticle(below, cBGRA(128, 128, 128, 128), 0.5f, size);
        Vector ahead = pos;
        ahead.AddScaled(DeltaTime, m_vel);
        sub208->SetSensorPosition(ahead, m_up, m_vel);
        return 1;
    }
    return 0;
}

#include "ControlGeneric.h"
#include "ControlInterface.h"
#include "InputDevice.h"
#include "LegoNormalRacer.h"
#include "LegoCar.h"
#include "Explosion.h"

// cWeaponCorkScrew::UpdateObject(float)  (OG 0x00484a60, 0x6af; PS2 0x0031c910, slot 6) -- hold the drill over the racer for
// half a second, then let it go. In flight its up axis follows the ground, the racer rides along behind it for as long as the
// fire button is held, and it blows up after five seconds or when it hits something.
int cWeaponCorkScrew::UpdateObject(float dt)
{
    Matrix held;
    Matrix rotation;
    Quaternion orientation;
    Quaternion carried;
    Vector above;
    int active = cLegoWeapon::UpdateObject(dt);
    cControlData *data = m_target->GetControlData(0);
    cInputDevice *device = m_target->GetForceFeedbackDevice();

    m_time += dt;
    if (m_time <= 0.5f) {
        float volume = m_time + 0.5f;
        snd5b0->SetVol(volume, volume);
        snd5b0->SetPitch(1.5f - m_time);
    } else {
        snd5b0->SetVol(1.0f, 1.0f);
        snd5b0->SetPitch(1.0f);
    }

    switch (m_phase) {
    case 1:
        MobilePhysics()->SetOrientation(*m_target->GetOrientation());
        m_phase = 2;
        if (device != 0)
            device->ApplyJolt(1.0f);
        sub208->SetPhysicsGroup(m_target->m_i60);
    case 2: {
        pos = m_hold;
        held = *m_target->GetOrientation();
        pos *= held;
        pos += *m_target->GetPosition();
        m_hold.y += 0.1f;
        active = 1;
        if (m_time < 0.5f)
            break;
        if (device != 0)
            device->ApplyJolt(0.5f);
        m_linMomentum.AddScaled(dt, m_drive);
        m_vel.SetScaled(m_linMomentum, m_invMass);
        m_phase = 3;
        m_wantedVel = m_vel;
        m_collided = 0;
        Vector next;
        next = pos;
        next.AddScaled(dt, m_vel);
        sub208->SetSensorPosition(next, m_up, m_vel);
    }
    case 3: {
        int buttons = m_target->GetControlData(0)->GetButtons();
        m_up.x += (m_groundUp.x - m_up.x) * dt * 10.0f;
        m_up.y += (m_groundUp.y - m_up.y) * dt * 10.0f;
        m_up.z += (m_groundUp.z - m_up.z) * dt * 10.0f;
        m_up.Normalise();

        rotation = *MobilePhysics()->GetRotationMat();
        m_up.TransposedMatMul(rotation);
        m_up.x = 0.0f;
        m_up *= rotation;
        m_up.Normalise();
        Vector ahead;
        rotation.GetColumn(2, ahead);
        Vector side;
        side.CrossProduct(m_up, ahead);
        side.Normalise();
        ahead.CrossProduct(side, m_up);
        rotation.SetColumn(0, side);
        rotation.SetColumn(1, m_up);
        rotation.SetColumn(2, ahead);
        orientation = rotation;
        MobilePhysics()->SetOrientation(orientation);

        if (buttons & 8) {
            if (m_time > 0.6 && m_released == 0) {
                carried = *MobilePhysics()->GetQuaternion();
                Vector place(0.0f, 0.0f, -2.0f);
                place *= rotation;
                place += *MobilePhysics()->GetPosition();
                m_target->SetPosition(place, 0);
                m_target->SetOrientation(carried, 0);
            }
        } else {
            m_released = 1;
            if (m_target->m_cameraMode == 1)
                ((cLegoNormalRacer *)m_target)->m_car->f_22c = 0.5f;
        }

        if (m_time > 5.0f || m_collided != 0) {
            StopFurrow();
            DeactivateWeapon();
            gTheGameManager.m_effectsMgr->explosion->InitiateBlastRing(pos, 1.0f, 15.0f, 2.65f, 0.0f, m_colour1fc, m_colour200, 0);
            gTheGameManager.m_effectsMgr->explosion->InitiateFireball(pos, 1.0f);
            if (m_collided != 0 && gpRenderer->m_detailLevel >= 4) {
                above.Set(pos.x, pos.y + 1.0f, pos.z);
                gTheGameManager.m_effectsMgr->explosion->Initiate(above, 1.0f, 0x10);
            }
            snd5b4->StartSound();
        }
        m_driveSpeed = 50.0f - (m_time < 4.0f ? m_time : 4.0f) * 2.5f;
        UpdateEngineEffect();
        active = 1;
        break;
    }
    }
    return active;
}
