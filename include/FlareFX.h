// FlareFX.cpp — cEffectFlares (lens-flare particle effect, a cEffectRenderer subclass owned by
// cEffectsManager @+0x84, new 0x1818). PS2 twin FlareFX.cpp / cEffectFlares. PC vtable 0x00532cd8
// (slot0 Initialise 0x476f30, slot1 Update 0x476fc0, slot2 Render 0x476ff0, slot4 Shutdown 0x476f70).
// See [[effects-manager-family]] for how the class was identified (InitialiseObject offset+size map).

#ifndef FLAREFX_H
#define FLAREFX_H

// gParticleManager (@0x0067a318) — Shutdown hands every live flare particle back to it. FreeParticle 0x4bd590.
#include "Maths.h"      // Vector -- sInitFlare's leading position (spine owner: Maths.cpp)
#include "Particles.h"   // cParticleManager + gParticleManager (spine owner: Particles.cpp)
#include "Renderer.h"     // cRenderer::UnloadTexture (0x4c0ee0)
// cRenderer::LoadTexture view (loads a named texture -> handle); uniquely named to avoid touching the spine.

// sInitFlare -- 0x1c-byte descriptor StartFlare takes by reference. UNIFIED 2026-10-16 (queue
// spine-unify-sinitflare): now the ONE definition -- include/cFlare.h includes this header. Layout
// 0x1c PROVEN by two exact frame tilings: 0x0043c650 (sub esp,1ch -- the sInitFlare temp fills it) and
// 0x0043c7a0 (sub esp,28h = 1ch temp + 3 dwords); PC 0x00477170 and the PS2 twin 0x32F660 read only
// +0x00..+0x18. Field names [inferred] from cFlare.h's proven members + LR2.MAP; the layout
// is evidence. See docs/evidence/_audit/spine-dup-unification-2026-10-15.md. The sFlareContainer
// nesting note below still stands (TODO(nest)).
// NOTE the PS2 mangling of PositionFlareAtParent renders the container as
// `Q213cEffectFlares15sFlareContainer`, i.e. the oracle has sFlareContainer NESTED inside cEffectFlares.
// It is left top-level here because nesting it would retitle the extern in an already-blessed TU; recorded
// so the eventual promotion pass knows the attested shape.  [TODO(nest)]
struct sInitFlare {
    Vector        pos;      // +0x00  world position (parent-relative with a parent)
    struct cObject *parent;    // +0x0c  parent pointer; 0 = free-standing; zeroed by the ctor
    unsigned char col[4];   // +0x10  colour; ctor-initialised to 0xffffffff (callers channel-swap)
    float         size;     // +0x14  ctor default 0.5f; written to BOTH particle scale fields
    int           type;     // +0x18  flare texture index (0..2)
    sInitFlare();           // default ctor is image-real on the PC (cFlare::InitialiseObject 0x0043c650)
};
inline sInitFlare::sInitFlare()
{
    parent = 0;
    col[0] = col[1] = col[2] = col[3] = 0xff;
    size = 0.5f;
    type = 0;
}

// sFlareContainer — one flare slot (0x18 bytes). Deliberately POD: cEffectFlares holds flares[256], so
// giving this a member with a constructor (e.g. a Vector) would make MSVC emit a per-element ctor loop in
// cEffectFlares' constructor -- which the PC build provably does NOT have (see cEffectsManager::
// InitialiseObject 0x00470ce0, byte-matched). Plain floats keep it trivially constructible.
struct sFlareContainer {
    cParticle   *particle;      // +0x00  (StartFlare stores GetParticle(); Shutdown hands it to FreeParticle)
    struct cObject *parent;     // +0x04  copied from sInitFlare::parent (+0x0c)
    Vector       offset;        // +0x08..+0x13  parent-relative position (only written when parent != 0)
    cBGRA        colour;        // +0x14  full-brightness colour
};

// cEffectFlares : cEffectRenderer (converted 08.12.2026 from a flat view with a hand vptr store; same lever as
// cEffectCarSmoke). 256 flare slots @+0x04.
#include "EffectRenderer.h"   // cEffectRenderer
struct cEffectFlares : cEffectRenderer {
    sFlareContainer  flares[256];    // +0x04 .. +0x1803 (stride 0x18)
    int              field1804;      // +0x1804  live flare count
    int              textures[3];    // +0x1808..+0x1813  one handle per flare type, -1 until loaded
    int              field1814;      // +0x1814
    // size 0x1818

    // Inlined at its only construction site (cEffectsManager::InitialiseObject): clear +0x1804 and install
    // the vtable. The PS2 twin additionally runs an empty per-slot ctor loop over the 256 flare containers;
    // the PC build eliminates that loop entirely (the element ctor is trivial), so nothing models it here.
    cEffectFlares() : field1804(0) {}   // mem-initialiser: field before vptr, the OG order

    void Initialise();                    // 0x00476f30 (PS2 cEffectFlares::Initialise, vtable slot 0)
    // Slot 1, added 39u. Vtable read from .rdata at 0x00532cd8 this tick: [0] 0x00476f30 Initialise,
    // [1] 0x00476fc0 Update, [2] 0x00476ff0 Render, [3] 0x00403930 (a SHARED STUB -- this class does NOT
    // override RenderDirectly), [4] 0x00476f70 Shutdown. That is the effect-object order confirmed on a
    // FOURTH class. The slot comments already on Initialise/Shutdown/Render were checked against it and
    // are CORRECT -- this class does not carry cGeyserObject's rotation defect.
    int  Update();                        // 0x00476fc0 (PS2 cEffectFlares::Update 0x32f3a0, vtable slot 1)
    void Shutdown();                      // 0x00476f70 (PS2 cEffectFlares::Shutdown, vtable slot 4)
    void LoadFlareTexture(int type, int load);  // 0x004770d0 (PS2 cEffectFlares::LoadFlareTexture(FlareEnum,int))
    int  StartFlare(sInitFlare &init);          // 0x00477170 (PS2 StartFlare__13cEffectFlaresFR10sInitFlare)
    // 0x00477350 (PS2 StopFlare__13cEffectFlaresFi) -- release the flare in a slot.
    // MOVED IN AT t1244 from src/flare/cFlare.cpp, where it was defined on the repo-local
    // duplicate class `cFlareEffect`. Same object: this header's own flares[256]/field1804
    // layout is exactly what the body indexes.
    void StopFlare(int handle);
    void StopFlaresOf(const struct cObject *parent);    // port only
    void SetBrightness(int handle, float brightness);   // 0x004773a0 (PS2 0x0032fa30)
    void PositionFlareAtParent(sFlareContainer *c);  // 0x00477440 (PS2 PositionFlareAtParent, declared-only)
    void Render();                        // 0x00476ff0 -- per-flare alpha from screen angle, then draw
};


#endif // FLAREFX_H
