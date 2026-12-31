// Weapon Slizer.cpp — cWeaponSlizer. PS2 twin Weapon Slizer.cpp / cWeaponSlizer. Backend base.

#include "FloatBits.h"
#include "InitSoundEffect.h"   // sInitSoundEffect -- the four preload descriptors
#include "PortableMaths.h"
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830
#include "WeaponSlizer.h"
#include "SubFrame.h"
#include "LegoRacer.h"   // cLegoRacer::GetControlData (GetLaunchRotation)
#include "String24.h"   // String24(const char*) 0x004a2130 — the LoadSounds sound-name temporaries
#include "MathsConstants.h"
#include "MiniFigConstants.h"

const char *SlizerParticleTextureName = "game data\\common\\effects\\common\\textures\\star.tga";   // 0x00548c78
const char *SlizerPolygonTextureName = "game data\\common\\effects\\common\\textures\\disc trail\\trail01.tga";   // 0x00548c7c
int cWeaponSlizer::m_ParticleTextureIndex = -1;   // 0x00548c80
int cWeaponSlizer::m_PolygonTextureIndex = -1;    // 0x00548c84

// The slizer disk's spawn descriptor (LR2.MAP).
sInitWeaponSlizer DefaultLWSlizerInit = sInitLegoWeapon(sInitGeneralMobile(   // 0x00576490
    sInitCObject(2),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.0f, 1.0f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    sFileName("game data\\common\\weapons\\slizer disk\\slizer disk.md2")));

// Slizer flight: launched at top speed, slowing to its end speed over most of the flight.
// SLIZER_CARRIED_OFFSET and SLIZER_PARTICLE_COLOUR are in LR2.MAP; the other names are [inferred].
const float SLIZER_SPIN_TIME = 0.6f;                                          // 0x00533bb0
const float SLIZER_PARTICLE_START_SIZE = 0.0125f;                             // 0x00533bb4 [inferred]
const float SLIZER_PARTICLE_GROWTH = 0.8f;                                    // 0x00533bb8 [inferred]
const float SLIZER_PARTICLE_FADE = 1.5f;                                      // 0x00533bbc [inferred]
const float SLIZER_TRAIL_FADE = 1.0f;                                         // 0x00533bc0 [inferred]
const float SLIZER_TRAIL_SHRINK = -0.35f;                                     // 0x00533bc4 [inferred]
const float SLIZER_TRAIL_WIDTH = 1.8f;                                        // 0x00533bc8 [inferred]
static const float SlizerSpinRate = 1.0f / SLIZER_SPIN_TIME;                  // 0x00576218
static const Vector SLIZER_CARRIED_OFFSET(0.0f, 1.5f, 0.0f);                  // 0x00576360
static const cBGRA SLIZER_PARTICLE_COLOUR = 0xfff0e020;                       // 0x00576220  yellow
const float SLIZER_HIT_STANDOFF = 1.2f;                                       // 0x00533bcc [inferred]
const float SLIZER_TOP_SPEED = 80.0f;                                         // 0x00533bd4
const float SLIZER_END_SPEED = 70.0f;                                         // 0x00533bd8
static const float SlizerSpeedDrop = SLIZER_TOP_SPEED - SLIZER_END_SPEED;     // 0x00576358
const float SLIZER_FLIGHT_TIME = 5.0f;                                        // 0x00533bdc
static const float SlizerSlowdownTime = SLIZER_FLIGHT_TIME * 0.8f;            // 0x0057621c
static const float SlizerSlowdownRate = 1.0f / SlizerSlowdownTime;            // 0x00576488
static const float SlizerLaunchImpulse = SLIZER_TOP_SPEED * 30.0f;            // 0x00576210

const float SLIZER_ARM_TIME = 1.0f;                                           // 0x00533be0 [inferred]

// cWeaponSlizer::cWeaponSlizer(sInitWeaponSlizer*)  (OG 0x0048b850, 0x68 bytes; PS2 0x002fb550) -- the loop is the
// compiler's construction of the 64 trail quads in m_segments.
cWeaponSlizer::cWeaponSlizer(sInitWeaponSlizer *init) : cLegoWeapon(init)
{
    m_kind = 5;
}

// cWeaponSlizer::InitialiseObject()  (OG 0x0048b8d0, 0x14f bytes; PS2 0x002fb620) -- the first time, load the
// two trail textures and the sounds and make the ray sensor; every time, start hidden and idle and set up the
// trail quads.
void cWeaponSlizer::InitialiseObject()
{
    if (!m_State.flag23) {
        if (m_ParticleTextureIndex == -1)
            m_ParticleTextureIndex = gpRenderer->LoadTexture(SlizerParticleTextureName, (eMapType)0, -1, 1, 1);
        if (m_PolygonTextureIndex == -1)
            m_PolygonTextureIndex = gpRenderer->LoadTexture(SlizerPolygonTextureName, (eMapType)0, -1, 1, 1);
        LoadSounds();
        m_sensor = new cWeaponSensor;
        m_sensor->m_State.SetFlag22(1);
    }
    cLegoWeapon::InitialiseObject();
    m_sensor->InitialiseObject();
    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    m_State.SetFlag1(1);
    m_State.SetFlags13_20(4);

    int texture = m_PolygonTextureIndex;
    for (int i = 0; i < 0x40; i++) {
        sRenderQuad *quad = &m_segments[i];
        quad->m_material = texture;
        quad->v[0].u = 0.0f;
        quad->v[1].u = 1.0f;
        quad->v[2].u = 0.0f;
        quad->v[3].u = 1.0f;
        quad->v[0].v = 1.0f;
        quad->v[1].v = 1.0f;
        quad->v[2].v = 0.0f;
        quad->v[3].v = 0.0f;
        quad->m_mode = 2;
    }
    for (int j = 0; j < 0x30; j++)
        m_trailParticles[j] = 0;
    m_launched = 0;
}

// cWeaponSlizer::InitTrailPolys()  (OG 0x0048c9f0, 0x22 bytes) — zero the trail-poly array: 0x40 slots at
// +0x2d8 with stride 0x38, then clear the trail-poly count @+0x2ca4.
void cWeaponSlizer::InitTrailPolys()
{
    for (int i = 0; i < 0x40; i++)
        m_trailPolys[i].m_alpha = 0.0f;
    m_curTrailPoly = 0;
}

// cWeaponSlizer::FreeTrailParticles()  (OG 0x0048ca20, 0x29 bytes) — hand each of the 0x30 trail particles
// (@+0x1e0) back to gParticleManager and null the slot.
void cWeaponSlizer::FreeTrailParticles()
{
    for (int i = 0; i < 0x30; i++) {
        gParticleManager.FreeParticle(m_trailParticles[i]);
        m_trailParticles[i] = 0;
    }
}

// cWeaponSlizer::UpdateTrail(float)  (OG 0x0048ca50, 0x3f4; PS2 0x2fcd00) -- advance to the next trail slot and
// particle, launch that particle forward from just below the slizer, lay the slot at the slizer's position
// with a side direction (up x velocity), then age every particle (fade, tint, grow, drift) and every slot
// (fade; while alive widen and rebuild its two edges). Statement order is the PS2 twin's.
void cWeaponSlizer::UpdateTrail(float dt)
{
    m_curTrailPoly = (m_curTrailPoly + 1) % 0x40;
    sSlizerTrailPoly *poly = &m_trailPolys[m_curTrailPoly];
    cParticle *particle = m_trailParticles[++m_i2a0 % 0x30];
    Matrix rot;
    rot = quat;
    Vector up(rot.m[1], rot.m[4], rot.m[7]);
    if (particle) {
        Vector forward(rot.m[2], rot.m[5], rot.m[8]);
        Vector start = pos;
        start.y -= 0.5f;
        start += forward;
        particle->m_pos = start;
        gParticleManager.StartAnew(particle);      // port
        forward.y += 0.81525f;
        particle->m_vel = forward;
        particle->m_visible = 1;
        particle->m_f4c = SLIZER_PARTICLE_START_SIZE;
        particle->m_fade = 1.0f;
    }
    Vector side;
    side.CrossProduct(up, m_vel);
    side.Normalise();
    side *= SLIZER_TRAIL_WIDTH;
    poly->m_pos = pos;
    poly->m_dir = side;
    poly->m_width = 1.0f;
    poly->m_alpha = 1.0f;

    cParticle **pp = m_trailParticles;
    for (int i = 0; i < 0x30; i++, pp++) {
        cParticle *p = *pp;
        if (p) {
            p->m_fade -= SLIZER_PARTICLE_FADE * dt;
            if (p->m_fade < 0.0f)
                p->m_fade = 0.0f;
            cBGRA colour = SLIZER_PARTICLE_COLOUR;
            colour *= p->m_fade;
            p->m_tint = colour;
            p->m_f4c += SLIZER_PARTICLE_GROWTH * dt;
            p->m_f38 = p->m_f4c;
            p->m_f3c = p->m_f4c;
            Vector step = p->m_vel;
            step *= dt * 4.0f;
            p->m_pos += step;
            p->m_f40 = FloatToInt(256.0f / (PI + PI) * (m_spinAngle * 0.2f)) & 0xff;
        }
    }

    sSlizerTrailPoly *slot = m_trailPolys;
    for (int j = 0; j < 0x40; j++, slot++) {
        slot->m_alpha -= SLIZER_TRAIL_FADE * dt;
        if (slot->m_alpha < 0.0f) {
            slot->m_alpha = 0.0f;
        } else {
            slot->m_width -= SLIZER_TRAIL_SHRINK * dt;
            if (slot->m_width < 0.0f)
                slot->m_width = 0.0f;
            Vector offset = slot->m_dir;
            offset *= slot->m_width;
            slot->m_edgeA = slot->m_pos;
            slot->m_edgeA -= offset;
            slot->m_edgeB = slot->m_pos;
            slot->m_edgeB += offset;
        }
    }
}

// The four sounds LoadSounds registers (LR2.MAP names).
static sInitSoundEffect FlyInit("SL_FLY", "game data\\sounds\\weapons\\loops\\slfly.vag", "noname", 1);   // 0x00576228
static sInitSoundEffect BounceInit("SL_BOUNCE", "game data\\sounds\\weapons\\slbounce.vag", "noname", 1);   // 0x00576370
static sInitSoundEffect FireInit("SL_FIRE", "game data\\sounds\\weapons\\slfire.vag", "noname", 1);   // 0x005760f8
static sInitSoundEffect ExplodeInit("SL_EXPLODE", "game data\\sounds\\weapons\\slhit.vag", "noname", 1);   // 0x00576580

// cWeaponSlizer::LoadSounds()  (OG 0x0048d310, 0xcb bytes; PS2 0x002fd270) — preload the 4 slizer sound
// banks for this weapon (sound slot 13), then load its 4 named sounds (SL_FLY/BOUNCE/FIRE/EXPLODE via sound
// slot 17) and cache their handles @+0x2cac/+0x2cb0/+0x2ca8/+0x2cb4. Body-confirmed == PS2 LoadSounds.
void cWeaponSlizer::LoadSounds()
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxAddSound(&FlyInit, this, 0);
    ss->SfxAddSound(&BounceInit, this, 0);
    ss->SfxAddSound(&FireInit, this, 0);
    ss->SfxAddSound(&ExplodeInit, this, 0);
    m_sndFly    = ss->SfxGetSound(this, "SL_FLY");
    m_sndBounce = ss->SfxGetSound(this, "SL_BOUNCE");
    m_sndFire   = ss->SfxGetSound(this, "SL_FIRE");
    m_snd2cb4   = ss->SfxGetSound(this, "SL_EXPLODE");
}

// cWeaponSlizer::FreeSounds()  (OG 0x0048d3e0, 0x17 bytes; PS2 0x002fd3d0) — hand this weapon back to the
// sound system so it releases every sound the weapon still owns: fetch the sound singleton
// (GetSoundSystem(1)) and vcall slot 16 (+0x40) with `this` as the object argument.
void cWeaponSlizer::FreeSounds()
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveAllFromObj(this);
}

// cWeaponSlizer::ShutDownObject()  (OG 0x0048ba20, 0x79 bytes; PS2 0x002fb8c0, vtable slot 7) — tear the
// weapon down: first shut down the sub-object @+0x1dc (its own ShutDownObject, vtable slot 7), free the
// sounds and trail particles, unload the two shared slizer textures (guarded by the -1 sentinel and reset),
// run the cLegoWeapon base teardown, then delete the sub-object via its scalar-deleting-dtor (vtable slot 0).
void cWeaponSlizer::ShutDownObject()
{
    m_sensor->ShutDownObject();
    FreeSounds();
    FreeTrailParticles();
    if (m_ParticleTextureIndex != -1) { gpRenderer->UnloadTexture(m_ParticleTextureIndex, 1); m_ParticleTextureIndex = -1; }
    if (m_PolygonTextureIndex != -1) { gpRenderer->UnloadTexture(m_PolygonTextureIndex, 1); m_PolygonTextureIndex = -1; }
    cLegoWeapon::ShutDownObject();   // cLegoWeapon::ShutDownObject 0x00451be0 (PS2 0x002e7a40)
    delete m_sensor;
}

// cWeaponSlizer::ActivateWeapon(cLegoRacer*)  (OG 0x0048baa0, 0x3a bytes; PS2 0x002fb980) — run the cLegoWeapon
// base activate, disable collisions on this weapon's own collision object (@+0x60) and on the sub-object's
// (@+0x1dc ->+0x60), then seed the trail particles + polys. Body-confirmed == PS2 ActivateWeapon (same two
// DisableCollisions calls, InitTrailParticles + InitTrailPolys tail; PC +0x60 == PS2 +0x5c ABI shift).
void cWeaponSlizer::ActivateWeapon(cLegoRacer *racer)
{
    cLegoWeapon::ActivateWeapon(racer);
    cCollisionSystem::DisableCollisions(m_collObj);
    cCollisionSystem::DisableCollisions(m_sensor->m_collObj);
    InitTrailParticles();
    InitTrailPolys();
}

// cWeaponSlizer::UseWeapon()  (OG 0x0048bae0, 0x1e bytes; PS2 0x002fb9d0) — arm the weapon: set the weapon
// state @+0x184 = 5 and clear the three trail/aim scratch fields @+0x194/+0x19c/+0x198. Body-confirmed == PS2
// UseWeapon (identical stores + order).
void cWeaponSlizer::UseWeapon()
{
    state = 5;
    m_flightTime = 0.0f;
    m_spinTime = 0.0f;
    m_spinAngle = 0.0f;
}

// cWeaponSlizer::Launch()  (OG 0x0048bb00, 0x2fc bytes; PS2 0x002fb9f0) -- let the disk go from above the racer,
// along the racer's facing (or straight back) and on top of the racer's own momentum.
void cWeaponSlizer::Launch()
{
    const Matrix *racerRot = m_target->m_mobile->GetRotationMat();
    racerRot->GetColumn(2, m_forward);
    racerRot->GetColumn(1, m_v1b0);
    m_vel = m_forward;
    float angle = GetLaunchRotation();
    if (angle != 0.0f)
        RotVectorAroundAnAxis(m_forward, m_v1b0, angle, 0);

    m_forward *= SlizerLaunchImpulse * DeltaTime;
    m_linMomentum = m_target->m_mobile->GetVel() *= m_mass;
    m_linMomentum += m_forward;
    m_vel = m_linMomentum;
    m_v1c0 = m_linMomentum;

    pos = *m_target->GetPosition();
    Vector offset = SLIZER_CARRIED_OFFSET;
    Matrix rot;
    rot = *m_target->GetOrientation();
    offset *= rot;
    pos += offset;
    SetOrientation(*m_target->GetOrientation());
    m_sensorHit = m_v1b0;

    m_State.SetSleepingRender(0);
    m_State.SetFlag1(0);
    m_sensor->m_State.SetFlag1(0);
    m_launched = 1;
    state = 4;
    cCollisionSystem::EnableCollisions(GetCollisionObject());
    cCollisionSystem::EnableCollisions(m_sensor->GetCollisionObject());
    SetPhysicsGroup(m_target->m_i60);
    m_sensor->SetPhysicsGroup(m_target->m_i60);

    Vector ahead = pos;
    Vector &vel = GetVel();
    float step = DeltaTime;
    ahead.x += step * vel.x;
    ahead.y += step * vel.y;
    ahead.z += step * vel.z;
    m_sensor->SetSensorPosition(ahead, m_v1b0, vel);
    m_bounceCount = 0;
    m_flightTime = 0.0f;
    m_spring = SLIZER_TOP_SPEED;
    m_sndFire->StartSound();
    m_sndFly->StartSound();
}

// cWeaponSlizer::GetLaunchRotation()  (OG 0x0048bee0, 0x23 bytes) -- half a turn while the racer holds the
// look-back button, so the disk leaves backwards.
float cWeaponSlizer::GetLaunchRotation()
{
    // Port: only the player's own computer knows the keys of a car that has finished, so they do not count over the network.
    const bool isKnownToAll = gpRaceData->m_mode != 2 || m_target->m_racerControl != 2;
    if (isKnownToAll && (m_target->GetControlData(1)->m_buttons[1] & 0x40))
        return -PI;
    return 0.0f;
}

static sInitGeneralMobile DefaultSensorInit(   // 0x00576000
    sInitCObject(2),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    sFileName("game data\\common\\weapons\\slizer disk\\disk sensor.md2"));

// cWeaponSensor::cWeaponSensor()  (OG 0x0048d590, 0x2a bytes; PS2 0x002fd410)
cWeaponSensor::cWeaponSensor() : cGeneralMobile(0xb, &DefaultSensorInit)
{
}

// cWeaponSensor::~cWeaponSensor()  (OG 0x0048d5e0, 0x12 bytes) — restore both vtables (primary 0x00533cf4
// @+0, secondary 0x00533ca4 @+0x58) then tail-call (jmp) the cGeneralMobile base dtor 0x004bcea0.
// VC6 keeps it out-of-line so the ??_G thunk emits a real masked-reloc CALL.
// The body is EMPTY on purpose -- everything in those 0x12 bytes is compiler-generated from the class
// shape: MSVC restores this class's own two vptrs (primary at +0, cGeneralMobileFadable's at +0x58) and
// then tail-jumps the base dtor. VC6 keeps it out-of-line so the ??_G emits a real CALL.
// MSVC also derives ??_G (0x0048d5c0) and the adjustor{88} thunk (0x0048da10) from this one definition.
cWeaponSensor::~cWeaponSensor()
{
}

// cWeaponSensor::UpdatePhysics() / ::PreparePhysics()  (cObject slots 8/9 = cMobilePhysics slots 11/12).
// Retail's bodies are the shared `xor eax,eax; ret` stub -- trivial overrides that ICF-folded onto it
// (0x00473140 and 0x00403910; those addresses are rowed under their FOLD-WINNER names, which is why they
// read as "BuildCurveFormat" / "cTexture::IsAnimated" and must NOT be attributed to cWeaponSensor).
// Declaring them is what makes MSVC emit the two `@88@` adjustor thunks 0x0048d9f0 / 0x0048da00.
int cWeaponSensor::UpdatePhysics()  { return 0; }
int cWeaponSensor::PreparePhysics() { return 0; }

#include "CollisionSystem.h"   // cCollisionInfo (the sensor hit record)
#include "Maths.h"             // Vector::Normalise 0x004a4c80


// cWeaponSlizer::PreparePhysics()  (OG 0x0048c540, 0x1f6; PS2 PreparePhysics__13cWeaponSlizerFv 0x2fc730)
// -- body-confirmed. Once the weapon is in the homing state (+0x184 == 4), clear the accumulated physics
// state and aim this frame's drive velocity at whatever the sensor is currently seeing.
//
// With a sensor hit: record the contact vector at +0x1cc, then steer toward a point held back from the
// sensor along its facing (+0x194..+0x19c) by (hit distance - 1.2), take the unit vector from the slizer's
// own position to it, and scale by the drive speed at +0x1bc. With no hit, fall back to the stored
// heading at +0x118.
//
// PC/PS2 OFFSET SHIFT: the slizer's own position is +0x74/+0x78/+0x7c on PS2 but +0x78/+0x7c/+0x80 on PC
// (+4) -- the same shift seen in cWeaponCorkScrew::UpdateEngineEffect. Every other offset is identical.
int cWeaponSlizer::PreparePhysics()
{
    if (state == 4) {
        m_accum108 = Vector(0.0f, 0.0f, 0.0f);
        m_angVel = Vector(0.0f, 0.0f, 0.0f);
        m_angMomentum = Vector(0.0f, 0.0f, 0.0f);
        m_accumFC = Vector(0.0f, 0.0f, 0.0f);

        cCollisionInfo info;
        if (m_sensor->GetSensorInfo(&info) != 0) {
            m_sensorHit = info.normal;
            float dist = info.dist - SLIZER_HIT_STANDOFF;
            Vector v = *m_sensor->GetPosition();
            v.AddScaled(-dist, m_sensor->m_facing);
            v -= pos;
            v.Normalise();
            m_v1c0.SetScaled(v, m_spring);
        } else {
            m_v1c0 = m_vel;
        }
    }
    return 1;
}

#include "Maths.h"   // Vector(float,float,float) -- the ray origin/direction temporaries

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_10_533bd0 = 10.0f;   // 0x00533bd0


// cWeaponSensor::InitialiseObject()  (OG 0x0048d600, 0xb4 bytes; PS2 0x2fd510, vtable slot 4) -- run the
// cGeneralMobile base init, set three bitfields on the flags word @+0x8, then disable the sensor's collision
// object @+0x60 and re-arm it as a straight-down ray of length 10.
//
// SIZE 0xb4 RE-DERIVED AND CONFIRMED CORRECT: `ret` at 0x0048d6b3, twelve `90` bytes, next function at the
// 16-byte-aligned 0x0048d6c0.
//
// SAME BITFIELD FAMILY AS cScriptTrigger::InitialiseObject 0x0047e9d0 (banked 13l), including the REDUNDANT
// RE-TEST: here the OG SETS bit 3 and then tests bit 3 again, so the inner branch can never be taken. The
// twin has the same re-test, so it is source -- writing the obvious form would drop instructions. Note this
// is the mirror of 13l, which CLEARED the bit before re-testing it.
//
// THE CLOSING MASK IS THE cLegoCarBrick IDIOM: PS2 emits (f & 0xffe01fff) | 0x2000 -- clear the 8-bit field
// at bits 13..20, set it to 1 -- and the PC emits `and eax,0xffe03fff` + `or ah,0x20` because VC6 declines
// to clear the bit the OR will set. Source carries the honest PS2 mask and lets VC6 narrow it.
//
// SetupAsRay's ARGUMENTS come from the listing, not the twin's rendering: the pushes are right-to-left, so
// the ORIGIN {0,0,0} is the first parameter and the DIRECTION {0,-1,0} the second, with the 10.0f length
// last. The twin's decompile prints them scrambled; the mangling RC6VectorRC6Vectorf confirms two const
// Vector refs then a float.
void cWeaponSensor::InitialiseObject()
{
    cGeneralMobile::InitialiseObject();          // cGeneralMobile::InitialiseObject 0x004bced0
    m_State.SetFlag1(1);
    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    cCollisionSystem::DisableCollisions(m_collObj);
    Vector dir(0.0f, -1.0f, 0.0f);
    Vector origin(0.0f, 0.0f, 0.0f);
    m_collObj->SetupAsRay(origin, dir, g_10_533bd0);
    m_State.SetFlags13_20(1);
}

// cWeaponSensor::ShutDownObject()  (vtable slot 7, folded at 0x00451be0)
void cWeaponSensor::ShutDownObject()
{
    cGeneralMobile::ShutDownObject();
}

// cWeaponSlizer::Render()  (OG 0x0048c340, 0x1fa; PS2 0x2fc4b0) -- vtable 0x00533c34 slot 12 (+0x30).
// Run the cObject base render, draw the 0x30 trail PARTICLES (@+0x1e0), then emit the 0x40 trail-POLY
// quads (records @+0x2a4, stride 0x38; the alpha sits at +0x34 of each, i.e. the +0x2d8 field
// InitTrailPolys zeroes). Each quad fades by its own alpha and bridges to the previous segment.
//
// SIZE 0x1fa CONFIRMED: bare `ret` at 0x0048c539, six `90` bytes, next function at 0x0048c540.
// **A BARE `ret` (not `ret K`) means ZERO stack arguments** -- confirms the oracle's `Render()`.
//
// FRAME 0x1c = seven dwords: the spilled `this`, two 4-byte colour scratch slots, the loop index and the
// saved block cursor. `this` IS spilled here (`mov [esp+0x24],edi`) and reloaded for the previous-segment
// lookup -- expected, unlike tick 14t where a *missing* spill was the floor.
//
// THE PREVIOUS-SEGMENT STRIDE IS STRENGTH-REDUCED: the OG computes `prev * 0x38` as `(prev * 7) * 8`
// (`lea ebp,[eax*8]; sub ebp,eax`, then a scale-8 index `[this + eax*8 + 0x2d8]`). Plain `prev * 0x38`
// is written here because 56 = 7*8 is exactly the reduction VC6 performs itself.
//
// The dispatch is the established effect-batch pattern: **GetZOrder into a NAMED LOCAL first, then
// re-fetch gpRenderer for the DrawBatch** -- written as one nested expression MSVC hoists the
// device/vtable load above the inner call. gpRenderer is re-loaded at every one of the four dispatches.
//
// 0x0052f2f0 = 0.0f and 0x0052f89c = 255.0f (read from .rdata). The colour is ONE ftol'd byte SPLATTED
// across four adjacent bytes and then read back as a dword, which is why it needs an addressable scratch.
static void GetSubFrameEdges(const sSlizerTrailPoly &poly, Vector &a, Vector &b)       // port: as in UpdateTrail
{
    Vector offset = poly.m_dir;
    offset *= InSubFramePerSecond(poly.m_width, -SLIZER_TRAIL_SHRINK);
    a = poly.m_pos;
    a -= offset;
    b = poly.m_pos;
    b += offset;
}

void cWeaponSlizer::Render()
{
    cObject::Render();

    int i;
    for (i = 0; i < 0x30; i++) {
        cParticle *e = m_trailParticles[i];
        if (e != 0 && e->m_visible != 0) {
            int z = gpRenderer->GetZOrder(&e->m_pos);
            gpRenderer->AddSorted(RENDER_TYPE_2, 0, e, z);
        }
    }

    // One quad per live trail slot: this slot's edges, joined to the previous slot's. When that one is dead, or is
    // the slot being laid this frame, the quad repeats its own edges and collapses.
    sRenderQuad *seg = m_segments;
    sSlizerTrailPoly *poly = m_trailPolys;
    for (i = 0; i < 0x40; i++, seg++, poly++) {
        if (poly->m_alpha > 0.0f) {
            sQuadVertex *v = seg->v;
            unsigned char c = (unsigned char)(poly->m_alpha * 255.0f);
            cBGRA colour(c, c, c, c);
            // port: between two steps the trail is a little narrower, and ends at the slizer, not where that will be with the step
            Vector edgeA, edgeB, oldEdgeA, oldEdgeB;
            GetSubFrameEdges(*poly, edgeA, edgeB);
            v[0].pos = edgeA;
            v[1].pos = edgeB;
            v[0].colour = colour;
            v[1].colour = colour;
            int prev = i != 0 ? i - 1 : 0x3f;
            sSlizerTrailPoly &old = m_trailPolys[prev];
            if (old.m_alpha != 0.0f && prev != m_curTrailPoly) {
                unsigned char c2 = (unsigned char)(old.m_alpha * 255.0f);       // port: retail has poly here too
                cBGRA colour2(c2, c2, c2, c2);
                GetSubFrameEdges(old, oldEdgeA, oldEdgeB);
                v[2].pos = oldEdgeA;
                v[3].pos = oldEdgeB;
                if (i == m_curTrailPoly && gWorldSubFrame != 0.0f) {
                    v[0].pos.LinearInterpolation(oldEdgeA, edgeA, gWorldSubFrame);
                    v[1].pos.LinearInterpolation(oldEdgeB, edgeB, gWorldSubFrame);
                }
                v[2].colour = colour2;
                v[3].colour = colour2;
            } else {
                v[2].pos = edgeA;
                v[3].pos = edgeB;
                v[2].colour = colour;
                v[3].colour = colour;
            }
            int z = gpRenderer->GetZOrder(&v[0].pos);
            gpRenderer->AddSorted(RENDER_TYPE_3, 0, seg, z);
        }
    }
}

// cWeaponSlizer::PreventCollisionImpulse(cCollisionInfo*)
//   (OG 0x0048c8f0, 0x11 bytes; PS2 0x002fcb00, 20 bytes)
//
// Override of cMobilePhysics slot 13 (secondary vtable 0x00533be4), so `this` is the +0x58 subobject and
// the retail `[ecx+0x12c]` is cLegoWeapon::state (+0x184). Let the impulse through unless the weapon is
// in state 4. `ret 4`; the argument is never read.
int cWeaponSlizer::PreventCollisionImpulse(cCollisionInfo *)
{
    return state != 4;
}

// cWeaponSlizer::CollisionCallBack(cCollisionInfo*, cPhysicsCollInfo&)
//   (OG 0x0048c880, 0x6a, TWO `ret 8` exits) -- secondary vtable 0x00533be4 slot 15.
//
// Override of cMobilePhysics slot 15 (`this` = +0x58 subobject; every `-0x58` is `this` as the weapon
// object). While bouncing (state 4): tell the other party it was HIT BY SLIZER, then count the bounce --
// on the 50th the weapon deactivates (primary slot 24 = DeactivateWeapon 0x00481500), otherwise the
// bounce sound plays (cSoundEffect slot 13 = StartSound).
//
// THE COMPARE OPERAND ORDER IS THE OPPOSITE OF THE BLOODHOUND'S: here retail is `cmp ecx,edx` with the
// PARTICIPANT on the left. Read it per function.
#include "CollisionSystem.h"   // cCollisionInfo / cAtomPhysics::m_owner
#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

void cWeaponSlizer::CollisionCallBack(cCollisionInfo *info, cPhysicsCollInfo &)
{
    // PS2 0x2fca40 shape: two independent state-4 blocks, an if/else on the bounce count.
    if (state == 4) {
        cObject *other = info->bodyA->m_owner;
        if (other == this)
            other = info->bodyB->m_owner;
        other->ProcessMessage(LRMSG_HitBySlizer, this);
    }
    if (state == 4) {
        if (++m_bounceCount == 50)
            DeactivateWeapon();   // virtual (slot 24)
        else
            m_sndBounce->StartSound();
    }
}

// cWeaponSlizer::InitTrailParticles()  (OG 0x0048c910, 0xd2 bytes; declared-only in WeaponSlizer.h) --
// seed the 0x30 trail particles at +0x1e0. Each is pulled from gParticleManager and, when the pool
// returns one, stamped with the shared descriptor plus a few per-particle constants; the slot is written
// either way, so a pool miss stores a null. Finally the trail cursor at +0x2a0 is reset.
// The float at 0x00533bb4 READS 0.0125f (Ghidra, 2026-09-03).
void cWeaponSlizer::InitTrailParticles()
{
    cTextureRect tex(m_ParticleTextureIndex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    for (int i = 0; i < 0x30; i++) {
        cParticle *p = gParticleManager.GetParticle();
        if (p) {
            p->m_colour = SLIZER_PARTICLE_COLOUR;
            p->m_mode = (eTransparencyType)2;
            p->SetSize(SLIZER_PARTICLE_START_SIZE, SLIZER_PARTICLE_START_SIZE);
            p->m_tex = tex;
            p->m_visible = 0;
            p->m_fade = 1.0f;
        }
        m_trailParticles[i] = p;
    }
    m_i2a0 = 0;
}

// cWeaponSensor::Reset()  (OG 0x0048d830, 0x4d; the PS2 inlines it, LR2.MAP lists the name as unused) -- forget the
// last hit.
void cWeaponSensor::Reset()
{
    m_hitNormal = Vector(0.0f, 0.0f, 0.0f);
    m_hitDist = 3.402823466e+38f;
    m_hit = 0;
}

// cWeaponSensor::SetSensorPosition(const Vector&, const Vector&, const Vector&)  (OG 0x0048d8d0, PS2 0x002fd890)
// -- face the sensor along `dir` with its sideways component (across `vel` and world up) removed, place it two
// units ahead of `pos`, turn it from up onto that facing, and forget the last hit.
void cWeaponSensor::SetSensorPosition(const Vector &position, const Vector &dir, const Vector &vel)
{
    Vector up(0.0f, 1.0f, 0.0f);
    Vector side;
    side.CrossProduct(vel, up);
    side.Normalise();

    // The parentheses count: VC6 rounds each product to float, as retail does (the stores of `pos` stand where they do only then).
    float d = (side.x * dir.x) + (side.y * dir.y) + (side.z * dir.z);
    m_facing = dir;
    m_facing -= Vector(side.x * d, side.y * d, side.z * d);
    m_facing.Normalise();

    this->pos = position;
    this->pos.AddScaled(2.0f, m_facing);
    quat.CreateReorientationQuat(up, m_facing);
    Reset();
}

// cWeaponSensor::GetSensorInfo(cCollisionInfo*)  (OG 0x0048d880, 0x42) -- the last hit, if there is one.
int cWeaponSensor::GetSensorInfo(cCollisionInfo *out)
{
    if (m_hit) {
        out->normal = m_hitNormal;
        out->dist = m_hitDist;
        return 1;
    }
    return 0;
}

// cWeaponSlizer::UpdatePhysics()  (OG 0x0048c740, 0x138; PS2 UpdatePhysics__13cWeaponSlizerFv 0x2fc8e0) -- while
// homing (state 4), ease the velocity toward the drive velocity, integrate the position, and move the sensor
// one step ahead of it.
int cWeaponSlizer::UpdatePhysics()
{
    if (state == 4) {
        Vector d = m_v1c0;
        d -= m_vel;
        m_vel.AddScaled(DeltaTime * 10.0f, d);
        pos.AddScaled(DeltaTime, m_vel);
        m_linMomentum = m_vel;
        Vector ahead = pos;
        ahead.AddScaled(DeltaTime, m_vel);
        m_sensor->SetSensorPosition(ahead, m_v1b0, m_vel);
        return 1;
    }
    return 0;
}

#include "LegoBricks.h"   // cGeneralStatic -- the non-mobile body the sensor ray may touch

static inline float SensorAbs(float value)
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

// cWeaponSensor::PreventCollisionImpulse(cCollisionInfo*)  (OG 0x0048d6c0, 0x16a; PS2 0x002fd680) -- cMobilePhysics
// slot 13. The sensor never takes an impulse; when it touches a static body that does not veto the contact,
// keep the hit nearest the ray (smallest |y| in sensor space) and its normal turned to face along the ray.
int cWeaponSensor::PreventCollisionImpulse(cCollisionInfo *info)
{
    if (info->bodyA->m_owner == this) {
        cObject *other = info->bodyB->m_owner;
        if (other->m_physics->IsMobile(0) == 0 &&
            other->m_physics->PreventCollisionImpulse(info) != 1) {
            m_hit++;
            Vector p = info->hitPoint;
            Quaternion &q = quat;
            Quaternion inv = q;
            inv.x = -q.x;
            inv.y = -q.y;
            inv.z = -q.z;
            inv.w = q.w;
            Matrix m;
            m = inv;
            p *= m;
            float d = SensorAbs(p.y);
            if (m_hitDist > d) {
                m_hitDist = d;
                m_hitNormal = info->normal;
                if (m_hitNormal.Dot(m_facing) < 0.0f)
                    m_hitNormal *= -1.0f;
            }
        }
    }
    return 1;
}

#include "GameControl.h"      // gTheGameManager
#include "EffectsManager.h"   // cEffectsManager::explosion
#include "Explosion.h"        // cExplosionManager

// [inferred] Same helper as in CheckPoint.cpp: the OG copies the first point out before it subtracts.
static inline float DistanceSquared(const Vector &a, const Vector &b)
{
    Vector gap = a;
    gap -= b;
    float distance = gap.GetLengthSquared();
    return distance;
}

// cWeaponSlizer::DeactivateWeapon()  (OG 0x0048bf10, 0x14e; PS2 0x002fbe80, slot 24) -- blow the slizer up unless it is
// far from the racer who fired it, then put it and its sensor to sleep.
// The accessors of the two managers leave Vector::Dot too little inline budget, so it is called, as in retail.
void cWeaponSlizer::DeactivateWeapon()
{
    const Vector &racer = *m_target->GetPosition();
    if (DistanceSquared(*GetPosition(), racer) < 1000.0f * 1000.0f) {
        gTheGameManager.GetEffectsManager()->GetExplosionManager()->InitiateFireball(pos, 1.0f);
        gTheGameManager.GetEffectsManager()->GetExplosionManager()->InitiateHotFragments(pos, 1.5f, 3.0f, 256, cBGRA(64, 64, 255, 0), 1.0f);
        m_snd2cb4->StartSound();
    }
    m_State.SetSleepingRender(1);
    m_State.SetFlag1(1);
    m_sensor->m_State.SetFlag1(1);
    cCollisionSystem::DisableCollisions(m_collObj);
    cCollisionSystem::DisableCollisions(m_sensor->m_collObj);
    cLegoWeapon::DeactivateWeapon();
    FreeTrailParticles();
    m_sndFly->StopSound();
}

#include <math.h>   // sinf / cosf, expanded in place

// cWeaponSlizer::UpdateObject(float)  (OG 0x0048c060, 0x2d9; PS2 0x002fc0d0, slot 6) -- hold the disk until the fire button
// is let go, or for SLIZER_ARM_TIME at most. In flight, spin it round the normal of the ground, which its up axis follows,
// slow it down, and end it when its time is up or it is too far from the racer.
int cWeaponSlizer::UpdateObject(float dt)
{
    int active = cLegoWeapon::UpdateObject(dt);
    switch (state) {
    case 5:
        m_flightTime += dt;
        if (!(m_target->GetControlData(0)->m_buttons[1] & 8) || m_flightTime > SLIZER_ARM_TIME)
            Launch();
        return 1;
    case 4: {
        m_spinTime += dt;
        if (m_spinTime > SLIZER_SPIN_TIME)
            m_spinTime -= SLIZER_SPIN_TIME;
        m_spinAngle = m_spinTime * SlizerSpinRate * 2.0f * PI;

        m_v1b0.x += (m_sensorHit.x - m_v1b0.x) * dt * 10.0f;
        m_v1b0.y += (m_sensorHit.y - m_v1b0.y) * dt * 10.0f;
        m_v1b0.z += (m_sensorHit.z - m_v1b0.z) * dt * 10.0f;
        m_v1b0.Normalise();

        Vector spin((float)Sin(m_spinAngle), 0.0f, (float)Cos(m_spinAngle));
        Vector side;
        side.CrossProduct(m_v1b0, spin);
        side.Normalise();
        Vector ahead;
        ahead.CrossProduct(side, m_v1b0);
        Matrix rotation;
        rotation.SetColumn(0, side);
        rotation.SetColumn(1, m_v1b0);
        rotation.SetColumn(2, ahead);
        Quaternion orientation;
        orientation = rotation;
        SetOrientation(orientation);
        UpdateTrail(dt);

        m_flightTime += dt;
        if (m_flightTime > SLIZER_FLIGHT_TIME)
            DeactivateWeapon();
        if (DistanceSquared(*GetPosition(), *m_target->m_mobile->GetPosition()) > 1000.0f * 1000.0f)
            DeactivateWeapon();
        float time = m_flightTime < SlizerSlowdownTime ? m_flightTime : SlizerSlowdownTime;
        m_spring = SLIZER_TOP_SPEED - time * SlizerSlowdownRate * SlizerSpeedDrop;
        return 1;
    }
    }
    return active;
}
