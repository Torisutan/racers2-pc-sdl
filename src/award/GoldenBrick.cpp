// Golden Brick.cpp - cGoldenBrick. PS2 twin Golden Brick.cpp / cGoldenBrick. Backend base.

#include "GoldenBrick.h"
#include "SubFrame.h"
#include "PortableMaths.h"
#include "CollisionSystem.h"   // cCollisionInfo
#include "Models.h"
#include <math.h>
#include "StoryControl.h"   // g_storyMgr @0x554484 + cStoryManager::UnregisterGoldenBrick (0x411230)



// cGoldenBrick base-ctor scaffolding. On PS2 the base is one call cGeneralStatic::cGeneralStatic(eObjType,
// sInitGeneralStatic*); the PC build constructs the eObjType value-class temp inline (its ctor 0x00401410 does
// id = category<<8, so eObjType(9) == 0x900, matching the PS2 arg) and passes it by value to the base ctor
// 0x004a3cd0. eObjType is the shared cObject type tag (include/Object.h).
// 0x004a3cd0 is cGeneralStatic::Construct, already declared in LegoBricks.h. This TU used to invent
// `struct cGeneralStaticCtorView { void CtorBase(eObjType, sInitGeneralStatic *); }` for it -- one function
// under two class names, so a duplicate mangled symbol. Collapsed 2026-07-30 (alias closure).
#include "LegoBricks.h"   // cGeneralStatic::Construct 0x004a3cd0 (+ the sInitGeneralStatic fwd decl)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaTime

// Fade, shard tilt and bobbing values. Names [inferred].
const float BrickFadeTime = 0.2f;                                    // 0x00530ebc
static const float BrickFadeRate = 1.0f / BrickFadeTime;             // 0x0056cbf8
const int cGoldenBrick::m_NumShards = 6;                             // 0x00530ec0
const float cGoldenBrick::m_ShardRotSpeed = 40.0f;                   // 0x00530ec4  turns a minute
const float cGoldenBrick::m_ShardRadius = 1.3f;                      // 0x00530ec8
const float cGoldenBrick::m_ShardOffsetY = 1.5f;                     // 0x00530ecc
const float BrickBobHeight = 0.2f;                                   // 0x00530ed0 [inferred]
const float BrickBobStep = 4.0f;                                     // 0x00530ed4 [inferred]
const float BrickShardTiltTurns = 1.0f / 12.0f;                      // 0x00530ed8
const float cGoldenBrick::m_ShardTiltAngle = (PI + PI) * BrickShardTiltTurns; // 0x0056cc00
static const float BrickBobRate = (PI + PI) * 2.0f;                  // 0x0056cbf0


// cGoldenBrick::cGoldenBrick(sInitGoldenBrick&)  (OG 0x0043b4e0, 0x5a bytes; PS2 0x351300) — construct a
// collectable golden-brick: run the cGeneralStatic base ctor with eObjType(9)=0x900 + the init data, zero the
// runtime fields (+0xb4/+0xb8/+0xc4/+0x108/+0x124 then +0xbc/+0xc0), and install the two vtables (+0 primary,
// +0x58 secondary). Body-confirmed == PS2 cGoldenBrick ctor.
// 20s: the base is now NAMED IN THE MEM-INITIALIZER LIST (cGoldenBrick really does derive from
// cGeneralStatic -- sizeof(cGeneralStatic) == 0xb4 and the first own-field store is at exactly +0xb4).
// That makes the compiler emit BOTH vptr stores itself, in the OG's position, and it splits the field
// stores into two register-allocation regions: the five init-list members are stored BEFORE the vptrs
// (20r's rule) out of one zeroed register, and the two body assignments AFTER them out of a second.
cGoldenBrick::cGoldenBrick(sInitGoldenBrick &init)
    : cGeneralStatic(9, (sInitGeneralStatic *)&init)
    , m_state(0)
    , m_alpha(0)
    , m_shardObject(0)
    , m_bobAngle(0)
    , m_124(0)
{
    for (int i = 0; i < 2; i++)
        m_models[i] = 0;
}

// cGoldenBrick::InitialiseObject()  (OG 0x0043b550, 0x30f bytes; PS2 0x003513a0, vtable slot 4) -- the first time: show the
// brick and set up its ring of shards, unless the player already has it; then make room for the sparkles.
void cGoldenBrick::InitialiseObject()
{
    if (!m_State.flag23) {
        if (gTheGameManager.m_storyMgr->RegisterGoldenBrick(this)) {
            StartFade(1);
            m_shardObject = new cRenderObject(this, "");
            char name[] = "game data\\common\\models\\Pickups\\gbshard_01.MD2";
            for (int i = 0; i < 2; i++) {
                name[40] = (char)((i + 1) / 10 + '0');
                name[41] = (char)((i + 1) % 10 + '0');
                m_models[i] = cModel::Read(name, 0, 0, 0);
            }
            m_shardOrient = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
            m_124 = 0;
            CalculateRotationQuat(m_shardStep, Vector(0.0f, 1.0f, 0.0f), (PI + PI) / m_NumShards);
            float ringSpeed = m_ShardRotSpeed * PI * 2.0f;   // turns to radians, a minute
            ringSpeed /= 60.0f;                      // to a second
            CalculateRotationQuat(m_shardTurn, Vector(0.0f, -1.0f, 0.0f),
                                  ringSpeed * cAtomPhysics::PhysicsDeltaTime);
            CalculateRotationQuat(m_shardSpin, Vector(1.0f, 0.0f, 0.0f), m_ShardTiltAngle);
        } else {
            SwitchVisOnOff(0);
        }
        m_emitTimer = 0.0f;
        m_emitInterval = 20.0f;
        m_nextParticle = 0;
        m_numParticles = 85;
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        m_particles = (cParticle **)ms->GetMemoryHigh((size_t)m_numParticles * sizeof(cParticle *),
                                                      "Golden brick dust particles");
        for (int i = 0; i < m_numParticles; i++)
            m_particles[i] = 0;
        m_texture = gpRenderer->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", (eMapType)0, -1, 1, 1);
    }
    cGeneralStatic::InitialiseObject();
}

// cGoldenBrick::ShutDownObject()  (OG 0x0043b8c0, 0xc0 bytes; slot 7) — full teardown: base teardown, free
// the brick's texture (@+0x120), free + null every particle in the pooled array (@+0x11c, count @+0x118)
// then release the array itself, delete the two cached models (@+0xc0, @+0xbc, walked backward), scalar-
// delete the sub-object @+0xc4 (vtable slot 0), and finally, if the game-manager singleton exists,
// unregister this brick from it. Body-confirmed vs PS2 0x351770.
void cGoldenBrick::ShutDownObject()
{
    cGeneralStatic::ShutDownObject();   // PC 0x004bcef0 / PS2 0x00303170
    gpRenderer->UnloadTexture(m_texture, 1);
    for (int i = 0; i < m_numParticles; i++) {
        gParticleManager.FreeParticle(m_particles[i]);
        m_particles[i] = 0;
    }
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(m_particles);
    for (int j = 1; j >= 0; j--) {
        if (m_models[j] != 0) {
            gModelTracker.DeleteModel(m_models[j]);
            m_models[j] = 0;
        }
    }
    if (m_shardObject != 0) {
        delete m_shardObject;
        m_shardObject = 0;
    }
    if (gTheGameManager.m_storyMgr != 0)
        gTheGameManager.m_storyMgr->UnregisterGoldenBrick(this);
}
// cRegisterGoldenBrick::MakeGameObj(int, void*)  (OG 0x0043b4b0, 0x25 bytes) — allocate a cGoldenBrick
// (0x128 = its GetObjectSize) and construct it from the init data; null on allocation failure. Correlated to
// the PS2 cRegisterGoldenBrick::MakeGameObj by unique object size 0x128 (== cGoldenBrick::GetObjectSize).
void *cRegisterGoldenBrick::MakeGameObj(int /*version*/, void *initData)
{
    return new cGoldenBrick(*(sInitGoldenBrick *)initData);
}

cRegisterGoldenBrick RegisterGoldenBrick;   // 0x0056cbd0
cClassRegistration *pRegisterGoldenBrick = &RegisterGoldenBrick;   // 0x00541e68

// cGoldenBrick::GoldenBrickCollected()  (OG 0x0043c190, 0x8 bytes; PS2 0x003525c0) — the brick was collected:
// kick off the fade-out (StartFade(0), which sets the fade state @+0xb4=3 and clears the alpha @+0xb8).
void cGoldenBrick::GoldenBrickCollected()
{
    StartFade(0);
}

#include "Random.h"   // cRandqfloat -- the multidef float RNG; the linker homed its copy in THIS compiland

// cRandqfloat::rand()  (OG 0x0043bcb0, 0x27 bytes, ends 0x0043bcd7 then NINE `90`; PS2
// rand__11cRandqfloatFv, listed multidef) -- one step of the bit-stuffed LCG, returning a float in [0, 1).
//
// **HOMED HERE BY ADDRESS, NOT BY TOPIC (the 32m rule).** The RNG has nothing to do with golden bricks, but
// LR2.MAP marks this symbol MULTIDEF -- it is emitted into several TUs and the linker keeps ONE copy -- and
// 0x0043bcb0 lands between cGoldenBrick::UpdateObject (0x0043b980) and cGoldenBrick::Render (0x0043bce0),
// both of which this file owns. The surviving copy is this compiland's, so the definition goes here.
// Random.h itself is unchanged: the stream fields are reached by offset cast, so no layout is claimed and
// none of Random.h's many other includers is disturbed.
//
// Stream layout, already documented in src/random/Random.cpp: +0 multiplier, +4 increment, +8 exponent
// or-bits, +0xc mantissa and-mask, +0x10 current seed.
//
// THE ENTRY `push ecx` IS A PLAIN 4-BYTE LOCAL, not an argument slot and not a `this` spill (the next
// instruction is `mov eax,[ecx]`, not `mov ecx,esp`) -- it is the scratch word the bit-pun stores through
// before `fld` reads it back as a float.
//
// The pooled 1.0f at 0x0052f2d0 is the ONLY constant in the expression, so the 31p lever applies and it is
// written as a LITERAL: that is what produces `fld [esp]` / `fsub [pool]` rather than the reverse order.
//
float cRandqfloat::rand()
{
    m_state = m_mult * m_state + m_inc;
    union { unsigned int bits; float value; } result;
    result.bits = (m_mask & m_state) | m_biasBits;
    return result.value - 1.0f;
}

#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaMS / Physics30FPSRatio
#include "FloatToInt.h"

// cGoldenBrick::UpdateObject(float)  (OG 0x0043b980, 0x328; PS2 UpdateObject__12cGoldenBrickFf 0x00351890; slot 6)
// -- while the brick is active: turn the shard ring by its per-frame step (renormalising every 0x2000 frames),
// advance the bob angle, and for every elapsed sparkle interval recycle the next particle of the ring buffer
// onto a random point of a 1.5-unit sphere round the brick; age every sparkle; then run the fade (3 = in,
// 2 = out). Statement order of the sparkle = the PS2 twin's, which calls sinf and cosf.
int cGoldenBrick::UpdateObject(float dt)
{
    if (m_state != 0) {
        m_shardOrient *= m_shardTurn;
        if (++m_124 >= 0x2000) {
            m_shardOrient.Normalise();
            m_124 = 0;
        }
        m_bobAngle += BrickBobRate * dt;
        if (m_bobAngle > PI + PI)
            m_bobAngle -= PI + PI;
        m_emitTimer += cAtomPhysics::PhysicsDeltaMS;
        while (m_emitTimer > m_emitInterval) {
            m_emitTimer -= m_emitInterval;
            cParticle **slot = &m_particles[m_nextParticle];
            if (++m_nextParticle == m_numParticles)
                m_nextParticle = 0;
            if (*slot == 0)
                *slot = gParticleManager.GetParticle();
            cParticle *p = *slot;
            if (p != 0) {
                cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
                const float range = PI + PI;
                float azimuth = random->a1.rand() * range;
                random = cRandomWrapper::GetRandomWrapper();
                float elevation = random->GetNonCriticalRandFloat(PI + PI);
                float s = (float)Sin(elevation);
                Vector offset(((float)Sin(azimuth) * s) * 1.5f, (float)Cos(elevation) * -1.5f, ((float)Cos(azimuth) * s) * 1.5f);
                offset += *GetPosition();
                p->m_f38 = 0.25f;
                p->m_f3c = 0.25f;
                p->m_size = 0.5f;
                p->m_colour = cBGRA(0xffffff00u);
                p->m_mode = (eTransparencyType)4;
                p->m_pos = offset;
                gParticleManager.StartAnew(p);     // port
                p->m_tex = cTextureRect(m_texture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
                p->m_age = 0x800000;
                p->m_live = p->m_age / FloatToInt(cAtomPhysics::Physics30FPSRatio * 50.0f);
            }
        }
        cParticle **pp = m_particles;
        for (int i = 0; i < m_numParticles; i++, pp++) {
            if (*pp != 0)
                (*pp)->m_age -= (*pp)->m_live;
        }
        switch (m_state) {
        case 3:
            m_alpha += BrickFadeRate * dt;
            if (m_alpha > 1.0f) {
                m_state = 0;
                m_alpha = 1.0f;
                SwitchVisOnOff(0);
            }
            break;
        case 2:
            m_alpha -= BrickFadeRate * dt;
            if (m_alpha < 0.0f) {
                m_state = 1;
                m_alpha = 0.0f;
            }
            break;
        }
    }
    return 0;
}

// cGoldenBrick::StartFade(int fade)  (OG 0x0043c140, 0x42 bytes; PS2 0x003524d0) — begin a fade: fade in (fade!=0)
// makes the brick visible (helper sets the vis bits), state @+0xb4 = 2, alpha @+0xb8 = 1.0f; fade out (fade==0)
// sets state @+0xb4 = 3 and clears the alpha @+0xb8. The vis-bit helper is cGoldenBrick::SwitchVisOnOff(int)
// (ORACLE-ATTESTED t322, PS2 0x00352400) -- ICF-folded with cBonusVortex::SwitchVisOnOff onto 0x00439b50.
void cGoldenBrick::StartFade(int fade)
{
    if (fade != 0) {
        SwitchVisOnOff(1);
        m_state = 2;
        m_alpha = 1.0f;
    } else {
        m_state = 3;
        m_alpha = 0;
    }
}

// cGoldenBrick::SwitchVisOnOff(int)  (PS2 0x00352400; PC 0x00439b50, folded with the same function of cBonusVortex, whose
// source file has the row) -- sets the three bits that keep an object from being drawn, updated and hit.
void cGoldenBrick::SwitchVisOnOff(int on)
{
    m_State.SetFlag1(on == 0);

    m_State.SetSleepingRender(on == 0);

    m_State.SetSleepingUpdate(on == 0);
}

#include "LegoObjectMessages.h"   // LRMSG_HitGoldenBrick

// cGoldenBrick::Render()  (OG 0x0043bce0, 0x1f4; PS2 0x00351d90) -- the brick, and the ring of six shards that
// bob around it; the sparkles are queued for RenderDirectly.
void cGoldenBrick::Render()
{
    if (m_state != 0 && m_renderObject != 0 && IsVisible()) {
        if (m_alpha > 0.0f)
            m_renderObject->m_fadeAmount = (m_alpha);
        m_renderObject->Render();

        Vector centre = gWorldSubFrame == 0.0f ? *GetPosition() : m_renderObject->m_position;       // port
        centre.y += m_ShardOffsetY;
        Vector offset(0.0f, 0.0f, m_ShardRadius);
        Quaternion ring = m_shardOrient;
        if (gSubFrame != 0.0f) {        // port: between two steps
            Quaternion before = m_shardOrient;
            before *= Quaternion(Vector(-m_shardTurn.x, -m_shardTurn.y, -m_shardTurn.z), m_shardTurn.w);
            ring.LinearInterpolatation(before, m_shardOrient, gSubFrame);
        }
        Matrix rotation;
        rotation = ring;
        offset *= rotation;
        float bob = InSubFramePerSecond(m_bobAngle, BrickBobRate);
        for (int i = 0; i < 6; i++) {
            Vector position = centre;
            position += offset;
            position.y += (float)Sin(bob) * BrickBobHeight;
            Quaternion orientation = ring;
            orientation *= m_shardSpin;
            RenderShard(position, orientation, m_models[i & 1]);
            if (i == 5)
                break;
            rotation = m_shardStep;
            offset *= rotation;
            ring *= m_shardStep;
            bob += BrickBobStep;
        }
        int z = gpRenderer->GetZOrder(GetPosition());
        gpRenderer->AddSorted(RENDER_TYPE_5, 0, this, z);
    }
}

// cGoldenBrick::RenderDirectly(void*)  (OG 0x0043bee0, 0x180; PS2 0x00352040) -- the sparkles, faded in and out along a sine.
// The first live one sets the texture and size for all.
void cGoldenBrick::RenderDirectly(void * /*ctx*/)
{
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);
    cParticle **p = m_particles;
    int i;
    for (i = 0; i < m_numParticles; i++, p++) {
        if (*p != 0) {
            cParticle *particle = *p;
            float a = particle->m_f38;
            float b = particle->m_size;
            gpRenderer->SetupParticleRendering(particle->m_tex.m_handle, particle->m_mode, a, b);
            break;
        }
    }
    for (; i < m_numParticles; i++, p++) {
        if (*p != 0 && (*p)->m_age > 0) {
            cBGRA tint = (*p)->m_colour;
            tint *= SineLut(((*p)->m_age >> 16) & 0xff);
            (*p)->m_tint = tint;
            gpRenderer->RenderParticle(**p);
        }
    }
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
}

// cGoldenBrick::RenderShard(const Vector&,const Quaternion&,cModel*)  (OG 0x0043c060, 0x9b; PS2 0x003522d0) --
// draw one piece of the brick through the shard render object.
void cGoldenBrick::RenderShard(const Vector &position, const Quaternion &orientation, cModel *model)
{
    cRenderObject *brick = m_renderObject;
    m_renderObject = m_shardObject;
    m_renderObject->SetPosition(position);
    m_renderObject->SetOrientation(orientation);
    m_renderObject->m_model = model;
    if (IsVisible() == 1) {
        cRenderObject *shard = m_renderObject;
        float depth = shard->m_depth;
        float radius = model->m_radius;
        m_renderObject->m_shadowSignificance = gpRenderer->GetProjectedSize(radius, depth);
        m_renderObject->m_activeLights.mask = 0xffffffff;
        model->RenderDirectly(*m_renderObject);
    }
    m_renderObject->m_model = 0;
    m_renderObject = brick;
}

// cGoldenBrick::PreventCollisionImpulse(cCollisionInfo*)  (OG 0x0043c100, 0x37; PS2 0x003523a0) -- tell whoever
// touched the brick, and let them pass through it.
int cGoldenBrick::PreventCollisionImpulse(cCollisionInfo *info)
{
    if (m_state == 1) {
        cObject *other = info->bodyA->m_owner;
        if (this == other)
            other = info->bodyB->m_owner;
        other->ProcessMessage(LRMSG_HitGoldenBrick, this);
    }
    return 1;
}

// cGoldenBrick::CalculateRotationQuat(Quaternion&,const Vector&,float)  (OG 0x0043c1a0, 0x8b; PS2 0x003525d0)
void cGoldenBrick::CalculateRotationQuat(Quaternion &orientation, const Vector &axis, float angle)
{
    Vector v = axis;
    angle *= 0.5f;
    v.Normalise();
    float s = (float)Sin(angle);
    v.x *= s;
    v.y *= s;
    v.z *= s;
    orientation = Quaternion(v, (float)Cos(angle));
}
