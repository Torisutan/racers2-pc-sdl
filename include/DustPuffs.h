// Dust Puffs.cpp — cEffectDustPuffs (dust-puff particle effect, a cEffectRenderer subclass owned by
// cEffectsManager @+0x78, new 0x810). PS2 twin Dust Puffs.cpp / cEffectDustPuffs. PC vtable 0x00532c68
// (slot0 Initialise 0x470740, slot1 Update 0x470850, slot2 Render 0x4709e0, slot3 RenderDirectly 0x470a00,
// slot4 Shutdown 0x470810). See [[effects-manager-family]] (InitialiseObject offset+size map) for identification.

#ifndef DUSTPUFFS_H
#define DUSTPUFFS_H

// gParticleManager (@0x0067a318) — effects register/unregister as particle renderers + return particles.
#include "Particles.h"   // cParticleManager + gParticleManager (spine owner: Particles.cpp)

// sRenderContext — the render context hanging off cRenderer+0x7c; Render dispatches through its vtable slot 0.
#include "RenderContext.h"   // sRenderContext (DrawBatch slot 0) — spine value

// cRenderer (@0x00549dfc) — Shutdown returns the dust texture; Render draws through the +0x7c context.
#include "Renderer.h"   // cRenderer spine (device @+0x7c, UnloadTexture)

// The shared batch-draw vtable view RenderDirectly vcalls (SetBatchMode/BeginBatch/DrawItem).

extern void Fatal(const char *fmt, ...);        // 0x004ab2a0 (assert/fatal-error printf)
// cRenderer::LoadTexture view (loads a named texture -> handle); uniquely named to avoid touching the spine.

// cEffectDustPuffs — flat layout (the cEffectRenderer base is abstract, vtable-only). 512 particle slots.
#include "EffectRenderer.h"

struct cEffectDustPuffs : cEffectRenderer {
    // The slots hold cParticle*, not raw memory. THREE oracle signatures say so and they agree:
    // cEffectDustPuffs::ParticleIsValid(cParticle*) and ::UpdateParticle(cParticle*) (this class), and
    // cParticleManager::FreeParticle(cParticle*), which is handed particles[index] directly. Typing the
    // array removes the `(cParticle *)` cast FreeParticle needed only because the array was untyped.
    cParticle *particles[512];  // +0x04 .. +0x803
    unsigned int field804;        // +0x804
    unsigned int field808;        // +0x808
    int   tex;             // +0x80c  dust texture handle (-1 when unloaded)
    // size 0x810

    // 0x00470710 (PS2 __ct__16cEffectDustPuffsFv) -- declared-only; the owning TU defines it. Called from
    // cEffectsManager::InitialiseObject, which is the only site that constructs one.
    cEffectDustPuffs();

    void Initialise();                    // 0x00470740 (vtable slot 0): zero all 512 slots, load the dust texture
    int Update();                        // 0x00470850, PS2 0x00300120
    void Render();                        // 0x004709e0 (PS2 cEffectDustPuffs::Render, vtable slot 2)
    void RenderDirectly(void *ctx);       // 0x00470a00 (PS2 RenderDirectly__16cEffectDustPuffsFPv 0x00300400)
    int  IsInitialised();                 // 0x004707b0 (PS2 cEffectDustPuffs::IsInitialised const) -- tex != -1
    void Shutdown();                      // 0x00470810 (PS2 cEffectDustPuffs::Shutdown, vtable slot 4)
    void FreeAllParticles();              // 0x004707c0 (PS2 cEffectDustPuffs::FreeAllParticles)
    int  ParticleIsValid(cParticle *p) const;// 0x00470ba0 (PS2 ParticleIsValid(cParticle*) const) -- p != 0
    int  FreeParticle(unsigned int index);// 0x00470bb0 (PS2 cEffectDustPuffs::FreeParticle)
    int  UpdateParticle(cParticle *p);    // 0x004708c0 (PS2 0x003001d0)
    cParticle *GetFreeParticle();         // 0x00470c00 (PS2 0x00300760)
    void MakeDustParticle(const Vector &pos, const cBGRA &colour, float scale, float alpha);   // 0x00470ad0 (PS2 0x00300540)
};

#endif // DUSTPUFFS_H
