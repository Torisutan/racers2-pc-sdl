// Sparkles.cpp — cEffectSparkles. PS2 twin Sparkles.cpp / cEffectSparkles. Backend base.

#include "Sparkles.h"
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaTime
#include "MathsConstants.h"

// The sparkle particle texture. This file used to pass
// "...common\\textures\\sparkle.tga", which occurs 0 times in the whole image: the OG pushes 0x00547a74 at
// 0x0047a9f1, i.e. it loads star.tga. The class therefore draws the star sprite, not a sparkle one.

// cEffectSparkles::Initialise()  (OG 0x0047a9e0, vtable slot 0; PS2 cEffectSparkles::Initialise) -- load the
// sparkle particle texture and clear the live count.
void cEffectSparkles::Initialise()
{
    tex = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\star.tga", 0, -1, 1, 1);
    count = 0;
}

// [inferred] The colour goes through a by-value argument, as in cParticle::SetColour and in FlareFX.cpp: PS2 Update copies
// it once more before it stores the four bytes.
static inline void SetTint(cParticle *particle, cBGRA tint)
{
    particle->m_tint = tint;
}

// cEffectSparkles::Update()  (OG 0x0047aa60, 0x13c bytes; PS2 0x002d9f00, vtable slot 1) -- age and move every sparkle:
// a tenth of a second to fade in, four tenths to fade out. A finished one makes room for the last.
int cEffectSparkles::Update()
{
    cParticle **slot = particles;
    for (int i = 0; i < count; i++) {
        cParticle *p = *slot;
        p->m_f4c += cAtomPhysics::PhysicsDeltaTime;
        if (p->m_f4c > 0.5f) {
            count--;
            *slot = particles[count];
            gParticleManager.FreeParticle(p);
        } else {
            float fade;
            if (p->m_f4c < 0.1f)
                fade = p->m_f4c * 10.0f;
            else
                fade = (0.4f - (p->m_f4c - 0.1f)) * 2.5f;
            cBGRA colour(0xfffae01e);
            colour *= fade;
            SetTint(p, colour);
            slot++;
            p->m_pos += p->m_vel;
        }
    }
    return 1;
}

// cEffectSparkles::Render()  (OG 0x0047aba0, vtable slot 2; PS2 cEffectSparkles::Render) -- when any sparkle is
// live, dispatch the batch through the renderer's context (cRenderer+0x7c) vtable slot 0.
void cEffectSparkles::Render()
{
    if (count > 0)
        gpRenderer->AddSorted(RENDER_TYPE_4, 0, this, 0);
}


// cEffectSparkles::RenderDirectly(void *)  (OG 0x0047abc0, 0x75 bytes; vtable slot 3 -- VTABLE-ATTESTED at
// 0x00532d20; PS2 `RenderDirectly__15cEffectSparklesFPv` 0x2da190, 0xa8) -- open the batch (mode 5), bind it
// from the FIRST sparkle's parameters, draw all `count` live sparkles, close (mode 6).
//
// **SAME TEMPLATE AS cEffectDustPuffs::RenderDirectly 0x00470a00** (DustPuffs.cpp) -- identical BeginBatch
// argument shape, right down to the float-local lever. It is SIMPLER than the DustPuffs one in two ways:
// the slots here are a plain prefix (no `& 0x1ff` ring wrap, no two-counter span), and there is NO scan for
// the first valid particle -- this effect binds unconditionally from slot 0, so it has one loop, not two.
// It is also simpler than cGeyserObject::RenderDirectly 0x00477f50, which needs a bound-yet FLAG.
//
// EXTENT: entry is at the very start of the hole (NO leading filler this time), `c2 04 00` at +0x72, then
// 11 bytes of 0x90 before StartSparkle at 0x0047ac40. No trailing jump table.
//
// **THE TWO FLOATS ARE NAMED LOCALS, NOT INLINE `*(float *)` READS** -- the float-local lever, exactly as
// DustPuffs.cpp documents it: a memory-to-memory float copy compiles to an integer `mov`, where a named
// float local routes it through the FPU and emits the OG's `fld`/`fstp` pair (the `push ecx` before each
// `fstp [esp]` is the 4-byte stack reservation for a by-value float argument, not a real push of ecx).
// Declaration order is load-bearing: `b` (+0x34) is read BEFORE `a` (+0x38), matching the OG's fld order.
void cEffectSparkles::RenderDirectly(void *ctx)
{
    cParticle **slot = particles;
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);

    cParticle *p = slot[0];
    float b = p->m_size;
    float a = p->m_f38;
    gpRenderer->SetupParticleRendering(p->m_tex.m_handle, (eTransparencyType)p->m_mode, a, b);

    int n = count;
    for (int i = 0; i < n; i++)
        gpRenderer->RenderParticle(*slot[i]);

    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
}

// cEffectSparkles::Shutdown()  (OG 0x0047aa10, vtable slot 4; PS2 cEffectSparkles::Shutdown) -- return every
// live sparkle to the global manager (no per-slot zeroing, unlike CarSmoke), reset the count, then unload the
// sparkle texture.
void cEffectSparkles::Shutdown()
{
    cParticle **p = particles;
    if (count > 0) {
        int n = count;
        do {
            gParticleManager.FreeParticle(*p);
            p++;
        } while (--n);
    }
    count = 0;
    gpRenderer->UnloadTexture(tex, 1);
}

// cEffectSparkles::StartSparkle(Vector&)  (OG 0x0047ac40, 0x11e bytes; PS2
// StartSparkle__15cEffectSparklesFR6Vector 0x002da240) -- spawn one sparkle at `pos`. Skipped entirely
// below detail level 4 (renderer+0x4d0) or once all 500 slots are live; a null particle from the global
// pool also aborts. The new particle gets: velocity (0, 0.01, 0), the spawn position, colour 0xfffae01e,
// mode 2 (+0x48), life/scale constants 0.1f (+0x34) and 0.2f (+0x38/+0x3c), the sparkle texture quad
// (+0x20), and a cleared +0x4c. Body-confirmed 1:1 vs PS2 0x2da240.
// Renderer detail level is read by RAW OFFSET rather than added to the cRenderer spine -- one field on a
// god-object header would force a re-verify of every dependent TU for no gain here.
void cEffectSparkles::StartSparkle(Vector &pos)
{
    if (gpRenderer->m_detailLevel > 3 && count != 500) {
        cParticle *p = gParticleManager.GetParticle();
        if (p != 0) {
            particles[count] = p;
            count = count + 1;
            *(unsigned *)&p->m_tint = 0xfffae01e;   // b 0x1e, g 0xe0, r 0xfa, a 0xff (one dword store)
            p->m_mode = (eTransparencyType)2;
            p->m_pos = pos;
            p->m_vel = Vector(0.0f, 0.01f, 0.0f);
            p->m_f38 = 0.2f;
            p->m_f3c = 0.2f;
            p->m_size = 0.1f;
            p->m_tex = cTextureRect(tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
            p->m_age = 0;
        }
    }
}
