// Sparkles.cpp — cEffectSparkles (sparkle particle effect, a cEffectRenderer subclass owned by
// cEffectsManager @+0x60, new 0x7dc). PS2 twin Sparkles.cpp / cEffectSparkles. PC vtable 0x00532d14
// (slot0 Initialise 0x47a9e0, slot1 Update 0x47aa60, slot2 Render 0x47aba0, slot4 Shutdown 0x47aa10).
// See [[effects-manager-family]] for how the class was identified (InitialiseObject offset+size map).

#ifndef SPARKLES_H
#define SPARKLES_H
#include "LayoutCheck.h"

// gParticleManager (@0x0067a318) — Shutdown hands every live sparkle back to it. FreeParticle 0x4bd590.
#include "Particles.h"   // cParticleManager + gParticleManager (spine owner: Particles.cpp)

// sRenderContext — the render context/viewport hanging off cRenderer+0x7c; Render dispatches the effect batch
// through its vtable slot 0.
#include "RenderContext.h"   // sRenderContext (DrawBatch slot 0) — spine value

// cRenderer (@0x00549dfc) — Initialise loads the sparkle texture, Shutdown returns it, Render draws through +0x7c.
#include "Renderer.h"   // cRenderer spine (device @+0x7c, UnloadTexture/LoadTexture)

#include "Maths.h"   // Vector — StartSparkle takes the spawn position by reference and assigns it by VALUE

// cEffectSparkles : cEffectRenderer (converted 08.12.2026 from a flat view with a hand vptr store; same lever
// as cEffectCarSmoke). 500 live-sparkle slots. Vtable 0x00532d14: [0] 0x0047a9e0 [1] 0x0047aa60
// [2] 0x0047aba0 [3] 0x0047abc0 [4] 0x0047aa10 (re-read from .rdata at 39t).
#include "EffectRenderer.h"   // cEffectRenderer
struct cEffectSparkles : cEffectRenderer {
    cParticle *particles[500];  // +0x04 .. +0x7d3  (StartSparkle stores GetParticle()'s cParticle*)
    int   count;           // +0x7d4  live sparkle count
    int   tex;             // +0x7d8  sparkle texture handle
    // size 0x7dc

    // Inlined at its only construction site (cEffectsManager::InitialiseObject). Mem-initialiser list:
    // VC6 writes the field before the vptr, the OG order.
    cEffectSparkles() : count(0) {}

    void Initialise();               // slot 0  0x0047a9e0
    int  Update();                   // slot 1  0x0047aa60
    void Render();                   // slot 2  0x0047aba0
    void RenderDirectly(void *ctx);  // slot 3  0x0047abc0
    void Shutdown();                 // slot 4  0x0047aa10
    void StartSparkle(Vector &pos);  // 0x0047ac40 (PS2 StartSparkle__15cEffectSparklesFR6Vector 0x002da240)
    void FreeAllParticles();         // LR2.MAP FreeAllParticles__15cEffectSparklesFv; return type as in cEffectDustPuffs
};
LR2_CHECK(sizeof(cEffectSparkles) == 0x7dc);

#endif // SPARKLES_H
