// FlareFX.cpp — cEffectFlares. PS2 twin FlareFX.cpp / cEffectFlares. Backend base.

#include "FlareFX.h"
#include "Sparkles.h"
#include "Maths.h"      // Vector -- position and the zero velocity move as whole Vectors, not scalars
#include "Object.h"       // cObject::m_renderObject (+0x48) -- a flare's parent object
#include "RenderObject.h" // cRenderObject::m_orientation (+0x8c) / m_position (+0x9c)
#include "Random.h"     // cRandomWrapper -- the flare rotation seed draws from full stream a1 (@+0x14)
#include "MathsConstants.h"
#include "FloatToInt.h"

// The three flare textures. The case -> texture mapping was READ
// off the OG switch at 0x004770d0 rather than derived from our source: `sub eax,0 / jz 0x0047712e` is
// case 0 (push 0x00547734, store +0x1808), `dec eax / jz 0x0047710c` is case 1 (push 0x0054775c,
// +0x180c), and the fallthrough is case 2 (push 0x0054779c, +0x1810) -- the store offsets already matched
// our three cases, so only the texts change. The texts this file passed for cases 1 and 2
// ("Game Data/Common/Effects/Common/flare1" and ".../flare2") occur 0 times in the whole image.

// cEffectFlares::Initialise()  (OG 0x00476f30, vtable slot 0; PS2 cEffectFlares::Initialise) -- stop the 3
// flare channels, clear the two housekeeping fields, then clear the particle handle (+0) and +4 field of all
// 256 flare slots.
void cEffectFlares::Initialise()
{
    for (int i = 0; i < 3; i++)
        LoadFlareTexture(i, 1);
    field1804 = 0;
    field1814 = 0;
    for (int i = 0; i < 256; i++) {
        sFlareContainer *r = &flares[i];
        r->particle = 0;
        r->parent = 0;
    }
}

// cEffectFlares::Update()  (OG 0x00476fc0, 0x28 bytes; vtable slot 1 -- VTABLE-ATTESTED at 0x00532cdc;
// PS2 `Update__13cEffectFlaresFv` 0x32f3a0, 0x3c) -- walk the 256 flare containers until `field1804` LIVE
// ones have been seen, then return 1.
//
// **THE LOOP BODY IS GENUINELY EMPTY APART FROM THE COUNTER, AND THAT IS WHAT THE BYTES SAY.** There is no
// call, no store and no other read in the whole function: the only work is `cmp dword [eax],0` per slot.
// Note the counter is what the loop test uses, and it advances ONLY on a live slot -- `for (i = 0; i < n; )`
// with the increment INSIDE the `if`, not a plain `for (i = 0; i < 256; i++)`. The pointer advances every
// iteration; the counter does not. Do not "tidy" this into a normal for-loop.
//
// EXTENT: TEN bytes of 0x90 filler precede the entry (Shutdown ends at 0x00476fb6, the entry is
// 0x00476fc0), and 8 bytes follow before Render at 0x00476ff0. So the HOLE is 0x3a and the CODE EXTENT is
// 0x28. Zero x87 bytes. No trailing jump table.
//
// The two exits each get their OWN `mov eax,1 / ret` -- VC6 duplicated the tail rather than jumping to a
// shared epilogue, which is why the byte count is 0x28 and not 0x22.
int cEffectFlares::Update()
{
    sFlareContainer *r = flares;
    int n = field1804;

    for (int i = 0; i < n; ) {
        if (r->particle != 0)
            i++;
        r++;
    }

    return 1;
}

// cEffectFlares::Shutdown()  (OG 0x00476f70, vtable slot 4; PS2 cEffectFlares::Shutdown) -- return every live
// flare particle to the global manager (zeroing each slot), reset the housekeeping field, then stop the 3 flare
// channels (high->low).
void cEffectFlares::Shutdown()
{
    for (int i = 0; i < 256; i++) {
        gParticleManager.FreeParticle((cParticle *)flares[i].particle);
        flares[i].particle = 0;
    }
    field1804 = 0;
    for (int i = 2; i >= 0; i--)
        LoadFlareTexture(i, 0);
}

// cEffectFlares::LoadFlareTexture(FlareEnum, int)  (OG 0x004770d0, 0x9d bytes; PS2 0x0032f560) — load (load!=0)
// or unload (load==0) one of the 3 flare textures (@+0x1808/+0x180c/+0x1810, indexed by type 0/1/2). The load
// path is a type switch (distinct texture name per case); the unload path indexes the handle directly.
void cEffectFlares::LoadFlareTexture(int type, int load)
{
    if (load != 0) {
        switch (type) {
        case 0:
            textures[0] = gpRenderer->LoadTexture("game data\\common\\textures\\bh_flare.tga", 0, -1, 1, 1);
            break;
        case 1:
            textures[1] = gpRenderer->LoadTexture("Game Data\\Common\\Effects\\Common\\Textures\\flares\\light_flare.tga", 0, -1, 1, 1);
            break;
        case 2:
            textures[2] = gpRenderer->LoadTexture("Game Data\\Common\\Effects\\Common\\Textures\\flares\\floaty_flare.tga", 0, -1, 1, 1);
            break;
        }
    } else {
        gpRenderer->UnloadTexture(textures[type], 1);
    }
}

// [inferred] The colour goes through a by-value argument, as in cParticle::SetColour. Retail expands it here; the copy at
// 0x0048b0c0 (cParticle::SetTint) is called elsewhere.
static inline void SetTint(cParticle *particle, cBGRA tint)
{
    particle->m_tint = tint;
}

// cEffectFlares::StartFlare(sInitFlare&)  (OG 0x00477170, 0x1d7; PS2 StartFlare__13cEffectFlaresFR10sInitFlare
// @0x32f660) -- claim a free flare slot and arm a particle for it; returns the slot index, or -1 if the bank
// is full or the global particle pool is empty.
//
// Where the PC and the twin DIVERGE (the PC is the simpler build on both counts):
//   * the twin INLINES a 3-way type switch that loads one of three named textures; the PC OUTLINES the whole
//     thing into cEffectFlares::LoadFlareTexture(type, 1), so this body just tests the handle and calls it.
//   * the twin copies the colour as FOUR separate bytes into both destinations; the PC copies it as one dword.
// The twin's empty per-slot ctor loop is likewise absent from the PC build.
int cEffectFlares::StartFlare(sInitFlare &init)
{
    sFlareContainer *slot = flares;
    int i;
    for (i = 0; i < 0x100; i++, slot++) {
        if (slot->particle == 0)
            break;
    }
    if (i == 0x100)
        return -1;

    cParticle *p = gParticleManager.GetParticle();
    if (p == 0)
        return -1;

    field1804++;
    slot = &flares[i];
    slot->particle = p;
    slot->parent = init.parent;

    if (textures[init.type] == -1)
        LoadFlareTexture(init.type, 1);

    SetTint(p, *(cBGRA *)init.col);
    slot->colour = *(cBGRA *)init.col;
    p->m_mode = (eTransparencyType)2;
    p->SetSize(init.size, init.size);
    p->m_size = 1.0f;

    p->m_tex = cTextureRect(textures[init.type], cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

    // Whole-Vector assignments, not scalar stores: the OG builds the zero velocity in a stack temp and
    // copies it out (three 0-stores followed by three reloads), and moves each position as a lea + 3 dwords.
    p->m_vel = Vector(0.0f, 0.0f, 0.0f);

    if (init.parent != 0) {
        slot->offset = init.pos;
        PositionFlareAtParent(slot);
    } else {
        p->m_pos = init.pos;
    }

    p->m_f4c = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 0.5f;
    p->m_fade = 0.5f;
    p->m_frame = i;
    return i;
}

#include "Renderer.h"        // cRenderer spine + sRenderContext (device @+0x7c) + GetZOrder


// cEffectFlares::Render()  (OG 0x00476ff0, 0xde bytes; PS2 0x0032f640) -- draw every live flare, turned by the angle of
// its place on the screen. The slots may have holes, so only live flares count.
void cEffectFlares::Render()
{
    if (field1804 != 0) {
        sFlareContainer *flare = flares;
        gpRenderer->CalculateMatrices();              // slot 26 (+0x68)
        for (int i = 0; i != field1804; flare++) {
            cParticle *particle = flare->particle;
            if (particle != 0) {
                if (flare->parent != 0)
                    PositionFlareAtParent(flare);
                const Vector &position = particle->m_pos;
                Vector out;
                gpRenderer->TransformAndProject(position, out);   // slot 24 (+0x60)
                particle->m_f40 = FloatToInt(256.0f / (PI + PI) * (0.5f * (PI * (out.x + out.y)))) & 255;
                int z = gpRenderer->GetZOrder(&position);
                cRenderer *renderer = gpRenderer;
                renderer->AddSorted(RENDER_TYPE_2, 0, particle, z);
                i++;
            }
        }
    }
}

// cEffectFlares::PositionFlareAtParent(sFlareContainer*)  (OG 0x00477440, 0x8f bytes; PS2
// PositionFlareAtParent__13cEffectFlaresFPQ213cEffectFlares15sFlareContainer) -- re-anchor a parented
// flare: take the slot's parent-relative offset, rotate it into world space by the parent's orientation,
// add the parent's world position, and write the result into the particle.
//
// The parent's render sub-object hangs off its +0x48, and carries the orientation QUATERNION at +0x8c and
// the world POSITION at +0x9c. THE OG RE-READS BOTH `c->parent` AND ITS +0x48 after the operator*= call
// rather than keeping either in a callee-saved register, so neither is cached in a local here.
//
// BOTH VECTOR MOVES ARE STRUCT COPIES, NOT THREE FLOAT STORES -- the OG shifts all three components with
// INTEGER movs, which is what a Vector assignment compiles to (the same tell src/force/MaterialPoint.cpp
// documents for GetWorldAcceleration's `Vector w = *(const Vector *)(body + 0x108);`).
void cEffectFlares::PositionFlareAtParent(sFlareContainer *c)
{
    Vector v = c->offset;
    Matrix m;

    m = c->parent->m_renderObject->m_orientation;
    v *= m;

    const Vector *pos = &c->parent->m_renderObject->m_position;
    v.x = v.x + pos->x;
    v.y = v.y + pos->y;
    v.z = v.z + pos->z;
    ((cParticle *)c->particle)->m_pos = v;
    gParticleManager.StartAnew(c->particle);   // port: what it hangs on is already drawn between two steps
}

// ---------------------------------------------------------------------------------------------------
// MOVED HERE FROM src/flare/cFlare.cpp AT t1244, and RENAMED off the repo-local duplicate class
// `cFlareEffect` onto the oracle's `cEffectFlares`. LR2.MAP attests StopFlare__13cEffectFlaresFi
// in FlareFX.cpp, PS2 .text 0x0032F9B0 between StartFlare (0x0032F660) and SetBrightness
// (0x0032FA30) -- and the PC holds the same three in the same order at 0x00477170 / 0x00477350 /
// 0x004773a0. The golden was already named cEffectFlares.StopFlare.match.
//
// 04.12.2026: on the header members (flares[handle], field1804) and the real
// cParticleManager::FreeParticle 0x004bd590 -- the former cFlareReleaser view is retired.
// cEffectFlares::StopFlare(int)  (OG 0x00477350, 0x41 bytes) — release the flare in slot `handle` (records @+4,
// stride 0x18): if the handle is in [0,0x100), release the slot's flare via the global helper, clear the slot,
// and drop the active-flare count (@+0x1804).
void cEffectFlares::StopFlare(int handle)
{
    if (handle >= 0 && handle < 0x100) {
        sFlareContainer *slot = &flares[handle];
        gParticleManager.FreeParticle((cParticle *)slot->particle);
        slot->particle = 0;
        field1804 -= 1;
    }
}

// Port: for objects that go while their flares are still on.
void cEffectFlares::StopFlaresOf(const cObject *parent)
{
    for (int i = 0; i < 0x100; i++) {
        if (flares[i].particle != 0 && flares[i].parent == parent)
            StopFlare(i);
    }
}

// PC 0x004773a0, PAL 0x0032fa30.
void cEffectFlares::SetBrightness(int handle, float brightness)
{
    cBGRA colour = flares[handle].colour;
    colour *= brightness;
    flares[handle].particle->m_tint = colour;
}
