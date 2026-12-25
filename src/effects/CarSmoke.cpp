// Car Smoke.cpp — cEffectCarSmoke. PS2 twin Car Smoke.cpp / cEffectCarSmoke. Backend base.

#include "CarSmoke.h"
#include "PortableMaths.h"
#include "GameControl.h"     // gTheGameManager.m_effectsMgr
#include "EffectsManager.h"  // cEffectsManager::wind
#include "Random.h"
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaTime
#include "MathsConstants.h"
#include <math.h>

// The smoke particle texture is ONE shared pool entry with three callers (this TU, cWaterFall and
// cSteamPoint). The text here already matched the OG, so this is
// a VA-only repoint: the OG pushes 0x005473a8 at 0x00470121, an inline literal costs a TU-private copy.

// cEffectCarSmoke::Initialise()  (OG 0x00470110, vtable slot 0; PS2 cEffectCarSmoke::Initialise) -- load the
// smoke particle texture ("game data\common\effects\common\textures\smoke1...") and clear the live count.
void cEffectCarSmoke::Initialise()
{
    tex = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\smoke1.tga", 0, -1, 1, 1);
    count = 0;
}

// cEffectCarSmoke::Update()  (OG 0x00470190, 0x1f8; PS2 0x002d01d0) -- every puff grows, follows the change of the wind,
// and lives through two phases: m_frame 1 waits m_f4c seconds, 2 fades out over m_fade seconds. A dead puff is replaced
// by the last one, which then waits for the next update.
int cEffectCarSmoke::Update()
{
    cParticle **slot = particles;
    Vector lastWind = gTheGameManager.m_effectsMgr->wind->m_lastWind;
    Vector wind = gTheGameManager.m_effectsMgr->wind->m_wind;
    for (int i = 0; i < count; i++) {
        cParticle *p = *slot;
        p->SetSize(p->m_f38 + 0.005f, p->m_f3c + 0.005f);
        Vector vel = p->m_vel;
        vel -= lastWind;
        vel += wind;
        p->m_vel = vel;
        if (p->m_frame == 1) {
            p->m_f4c -= cAtomPhysics::PhysicsDeltaTime;
            if (p->m_f4c <= 0.0f) {
                p->m_f4c = p->m_fade;
                p->m_frame = 2;
            }
        } else if (p->m_frame == 2) {
            p->m_f4c -= cAtomPhysics::PhysicsDeltaTime;
            if (p->m_f4c <= 0.0f) {
                count--;
                *slot = particles[count];
                gParticleManager.FreeParticle(p);
                continue;
            }
            cBGRA tint = p->m_colour;
            tint *= p->m_f4c / p->m_fade;
            p->m_tint = tint;
        }
        slot++;
        p->m_pos += p->m_vel;
    }
    return 1;
}

// [inferred] One draw of 0 to 1 from the second stream, through cRandqfloat::rand: the OG passes the stream as
// `lea ecx,[eax+14h]` at the first draw below.
static inline float NonCriticalRand(cRandomWrapper *random)
{
    return random->a1.rand();
}

// cEffectCarSmoke::StartSmokeParticle(Vector&,float,unsigned int)  (OG 0x00470430, 0x1f9; PS2 0x002d05f0) -- one puff of
// random size, already fading. A life of 0 means the default: up to six of three seconds. Returns 0 when no slot or
// particle is free.
int cEffectCarSmoke::StartSmokeParticle(Vector &pos, float life, unsigned int colour)
{
    if (count == 256)
        return 0;
    cParticle *p = gParticleManager.GetParticle();
    if (p == 0)
        return 0;
    particles[count] = p;
    count++;
    float draw = NonCriticalRand(cRandomWrapper::GetRandomWrapper());
    float size = draw * 0.5f;
    size += 0.5f;
    p->m_tint = colour;
    p->m_colour = colour;
    p->m_mode = (eTransparencyType)2;
    p->m_pos = pos;
    p->m_f38 = size;
    p->m_f3c = size;
    p->m_size = 1.0f / 3.0f;
    p->m_tex = cTextureRect(tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    cEffectsManager *effects = gTheGameManager.m_effectsMgr;
    const Vector &gust = effects->wind->GetGust(3.0f);
    Vector vel = gust;
    vel.y += 0.01f;
    p->m_vel = vel;
    if (life == 0.0f) {
        p->m_f4c = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 4.0f + 2.0f;
        p->m_fade = 3.0f;
    } else {
        p->m_fade = life;
        life *= 0.5f;
        cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
        float extra = random->GetNonCriticalRandFloat(life);
        p->m_f4c = extra + life;
    }
    p->m_frame = 2;
    return 1;
}

// cEffectCarSmoke::Render()  (OG 0x00470390, vtable slot 2; PS2 cEffectCarSmoke::Render) -- when any smoke is
// live, dispatch the batch through the renderer's context (cRenderer+0x7c) vtable slot 0.
void cEffectCarSmoke::Render()
{
    if (count != 0)
        gpRenderer->AddSorted(RENDER_TYPE_4, 0, this, 0);
}

// cEffectCarSmoke::Shutdown()  (OG 0x00470140, vtable slot 4; PS2 cEffectCarSmoke::Shutdown) -- return every
// live smoke particle to the global manager (zeroing each slot), reset the count, then unload the smoke texture.
void cEffectCarSmoke::Shutdown()
{
    cParticle **p = particles;
    int n = count;
    for (int i = 0; i < n; i++) {
        gParticleManager.FreeParticle(p[i]);
        p[i] = 0;
    }
    count = 0;
    gpRenderer->UnloadTexture(tex, 1);
}

// cEffectCarSmoke::MakeSmokeMask(Vector &, float, unsigned int)  (PC 0x004706d0, PAL 0x002d0a10) -- one puff;
// a plain forward to StartSmokeParticle, which returns 0 when all 256 slots are in use.
int cEffectCarSmoke::MakeSmokeMask(Vector &pos, float life, unsigned int colour)
{
    return StartSmokeParticle(pos, life, colour);
}

// cEffectCarSmoke::RenderDirectly(void*)  (OG 0x004703b0, 0x7f; PS2 0x002d0530)
void cEffectCarSmoke::RenderDirectly(void * /*ctx*/)
{
    cParticle **p = particles;
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);
    gpRenderer->SetupParticleRendering((*p)->m_tex.m_handle, (*p)->m_mode, ((*p)->m_f38), ((*p)->m_size));
    for (int i = 0; i < count; i++, p++)
        gpRenderer->RenderParticle(**p);
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
}

// cEffectCarSmoke::MakeSmokeCloud(Vector&)  (OG 0x00470630, 0x94; PS2 0x002d0930) -- a ring of 64 puffs, three
// units around the point.
void cEffectCarSmoke::MakeSmokeCloud(Vector &pos)
{
    float angle = 0.0f;
    float step = (PI + PI) * (1.0f / 64.0f);
    for (int i = 0; i < 64; i++) {
        Vector p = pos;
        p.x += (float)Sin(angle) * 3.0f;
        p.z += (float)Cos(angle) * 3.0f;
        StartSmokeParticle(p, 0.0f, 0x7f7f7f7f);
        angle += step;
    }
}
