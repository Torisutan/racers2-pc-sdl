// Car Smoke.cpp — cEffectCarSmoke (car exhaust/skid smoke particle effect, a cEffectRenderer subclass owned by
// cEffectsManager @+0x58, new 0x40c). PS2 twin Car Smoke.cpp / cEffectCarSmoke. PC vtable 0x00532d28
// (slot0 Initialise 0x470110, slot1 Update 0x470190, slot2 Render 0x470390, slot4 Shutdown 0x470140).
// See [[effects-manager-family]] for how the class was identified (InitialiseObject offset+size map).

#ifndef CARSMOKE_H
#define CARSMOKE_H
#include "LayoutCheck.h"

// gParticleManager (@0x0067a318) — Shutdown hands every live smoke particle back to it. FreeParticle 0x4bd590.
#include "Particles.h"   // cParticleManager + gParticleManager (spine owner: Particles.cpp)

// sRenderContext — the render context/viewport hanging off cRenderer+0x7c; Render dispatches the effect batch
// through its vtable slot 0.
#include "RenderContext.h"   // sRenderContext (DrawBatch slot 0) — spine value

// cRenderer (@0x00549dfc) — Initialise loads the smoke texture, Shutdown returns it, Render draws through +0x7c.
#include "Renderer.h"   // cRenderer spine (device @+0x7c, UnloadTexture/LoadTexture)

// cEffectCarSmoke : cEffectRenderer (PS2: the ctor stores the abstract cEffectRenderer vtable, then this one;
// the PC drops the first store as dead). 256 live-particle slots. Converted 08.12.2026 from a flat view with a
// hand vptr store: the inline ctor is a MEM-INITIALISER list, which VC6 emits field-first, vptr-second (the OG
// order, same lever as cWeaponShockwave's sub-effects).
#include "EffectRenderer.h"   // cEffectRenderer
struct cEffectCarSmoke : cEffectRenderer {
    cParticle *particles[256];  // +0x04 .. +0x403
    int   count;           // +0x404  live particle count
    int   tex;             // +0x408  smoke texture handle
    // size 0x40c

    int StartSmokeParticle(Vector &pos, float life, unsigned int colour);   // 0x00470430 (PS2 0x002d05f0)
    void MakeSmokeCloud(Vector &pos);                                       // 0x00470630 (PS2 0x002d0930)
    int MakeSmokeMask(Vector &pos, float life, unsigned int colour);        // 0x004706d0 (PS2 0x002d0a10)

    // Inlined at its only construction site (cEffectsManager::InitialiseObject).
    cEffectCarSmoke() : count(0) {}

    void Initialise();               // slot 0  0x00470110
    int  Update();                   // slot 1  0x00470190
    void Render();                   // slot 2  0x00470390
    void RenderDirectly(void *ctx);  // slot 3  0x004703b0
    void Shutdown();                 // slot 4  0x00470140
};
LR2_CHECK(sizeof(cEffectCarSmoke) == 0x40c);

#endif // CARSMOKE_H
