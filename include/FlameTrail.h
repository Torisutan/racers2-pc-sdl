// Flame Trail.cpp — cEffectFlameTrails (a cEffectRenderer particle effect owned by cEffectsManager @+0x88).
// PS2 __ct__18cEffectFlameTrailsFv (Flame Trail.cpp). PC vtables cEffectRenderer 0x532a3c, cEffectFlameTrails
// 0x532f40. Object 0x4440; 32 trail records @+0x8 (stride 0x220) each buffer-initialised via FUN_00401020.
//
// HOW LOCATED (PC): coverage worklist orphan 0x475c90; identified by matching cEffectsManager::InitialiseObject
// sub-effect offsets/sizes PC(FUN_00470ce0) <-> PS2(0x2cf650): +0x88 / new(0x4440) = cEffectFlameTrails.

#ifndef FLAMETRAIL_H
#define FLAMETRAIL_H
#include "LayoutCheck.h"

// A single flame-trail record (0x220 bytes); the base ctor buffer-inits each via FUN_00401020(rec,0x20,0x10,desc).
#include "Maths.h"   // Vector -- IsFlameVertical takes one BY VALUE, so a fwd-decl will not do
struct cAtomPhysics;   // pointer-only here (spine owner: MobilePhysics.h)

// sFlameTrail -- one 0x220-byte flame-trail record (PS2 type name from the StartANewTrail/UpdateFlamePoint manglings).
// Layout from DropTrail (PS2 0x35acf0: state +0x200 == 1, owner +0x214, WORD count +0x204, points at stride 0x20 from
// the record base) and StartANewTrail (mode WORD +0x206, three floats +0x208.., prev +0x218, float +0x21c).
// Member names [inferred].
struct sFlameTrailPoint {
    Vector m_position;                  // +0x00 [inferred]; implicit point constructor
    float  m_length;                    // +0x0c [inferred] segment length (StartANewTrail: 0 / len / 3.0 clamp;
                                        //        the continuation sums it x0.25 / x0.05 into the trail's UVs)
    Vector m_side;                      // +0x10 [inferred] half-width offset across the trail: RenderDirectly
                                        //        emits pos, pos+side (y lifted), pos-side for each point
    float  m_width;                     // +0x1c [inferred] 3.0, halved for a half-width trail
};
struct sFlameTrail {
    sFlameTrailPoint m_points[16];      // +0x000 (16 * 0x20; implicit point-array construction)
    int              m_state;           // +0x200 1 = live, 2 = closed
    short            m_count;           // +0x204 points in use
    short            m_mode;            // +0x206 (RenderDirectly reads it signed: movsx)
    float            f208;              // +0x208
    float            f20c;              // +0x20c
    float            f210;              // +0x210
    cAtomPhysics    *m_phys;            // +0x214 owning emitter
    sFlameTrail     *m_prev;            // +0x218
    sFlameTrail     *m_next;            // +0x21c the trail that continues this one (StartANewTrail: prev->m_next = new) [inferred]

    // LR2.MAP, unused, Flame Trail.cpp, in this order after the constants of cEffectFlameTrails.
    static const float TextureScalar;       // 0x00532f34  u per unit of length
    static const float IntensityScalar1;    // 0x00532f38  run-in per unit of length
    static const float IntensityScalar2;    // 0x00532f3c  run-out per unit of length
};
LR2_CHECK(sizeof(sFlameTrail) == 0x220);

// sRenderContext — the render context/viewport hanging off cRenderer+0x7c. Render dispatches the trail batch
// through vtable slot 0; the last arg is a fold mask built from the context's +0x14/+0x1c fields.

// cRenderer — the resource-manager singleton (*(cRenderer**)0x00549dfc). Shutdown releases the flame trails'
// 8 textures + material back to it (same singleton as [[render-subsystem]] / cBonusGameManager::FreeTextures).
#include "Renderer.h"   // cRenderer spine (device @+0x7c, UnloadTexture, UnloadMaterial)

// The trail geometry batch Initialise builds at +0x4428 is a cRenderGroup: Shutdown destroys it through
// ~cRenderGroup (0x4a7cc0), RenderDirectly fills its vertex buffer (+0xc), sets its vertex/triangle counts
// and hands it to cRenderer::ProcessAndRenderGeometry (slot 19).
#include "RenderGroup.h"

#include "EffectRenderer.h"

// State belongs to the derived effect. PS2 0x359f20 constructs 32 trail
// arrays, each containing 16 points, before clearing the primitive.
// port: where the end of a burning trail was laid with the last step, and with the one before.
struct sFlameTrailEnd {
    const cAtomPhysics *m_phys;         // 0 = free
    Vector              m_now, m_before;
    unsigned int        m_step;
};

struct cEffectFlameTrails : cEffectRenderer {
    // LR2.MAP, unused, Flame Trail.cpp, in this order; the eleven values that need no code at start-up fill 0x00532f14 to
    // 0x00532f3c without a gap (with the three of sFlameTrail).
    static const float m_MaxSectionTime;       // 0x00532f14
    static const float m_InitialFade;          // 0x00572688
    static const float m_TerminalFade;         // 0x0057268c
    static const float m_MaxSectionLength;     // 0x00532f18
    static const float m_InvMaxSectionLength;  // 0x00572698
    static const float m_MaxSectionLengthSQ;   // 0x00572694
    static const float m_MaxLinkedLengthSQ;    // 0x00532f1c
    static const float m_FrameRate;            // 0x00532f20
    static const float m_MaxSectionHeight;     // 0x00532f24
    static const float m_Grow;                 // 0x00532f28
    static const float m_Hold;                 // 0x00532f2c
    static const float m_SegWidth;             // 0x00532f30

    int               field4;           // +0x04
    sFlameTrail       trails[32];       // +0x08..0x4407  (32 * 0x220)
    int               textures[8];      // +0x4408..0x4427 (8 texture handles, freed high->low by Shutdown)
    cRenderGroup     *primitive;        // +0x4428 (built by Initialise; was field4428)
    int               material;         // +0x442c (created by Initialise; freed by Shutdown)
    int               field4430;        // +0x4430
    int               field4434;        // +0x4434
    int               field4438;        // +0x4438
    int               field443c;        // +0x443c
    sFlameTrailEnd    m_ends[32];       // port

    // port: how much shorter a trail is between two steps, so that it ends at the car that is drawn.
    void  StoreEnd(const cAtomPhysics *phys, const Vector &position);
    float GetSubFrameEnd(const sFlameTrail &trail, sFlameTrailPoint &end) const;

    cEffectFlameTrails();               // 0x00475c90 (PS2 __ct__18cEffectFlameTrails)
    void Initialise();                  // 0x00475ce0
    int Update();                       // PS2 cEffectFlameTrails::Update
    void Render();                      // 0x004761e0 (PS2 cEffectFlameTrails::Render, vtable slot 2)
    void Shutdown();                    // 0x00475fe0 (PS2 cEffectFlameTrails::Shutdown, vtable slot 4)
    void Reset();                       // 0x00476040 (non-virtual; called by cGameManager reset, GameControl.h)
    virtual void RenderDirectly(void *pView);   // override (cEffectFlameTrails vtable slot)

    // 0x004767c0. SIGNATURE FROM THE PS2 MANGLING
    // (StartANewTrail__18cEffectFlameTrailsFR6VectorR6VectorP12cAtomPhysicsiP11sFlameTrail) -- Ghidra
    // typed the last parameter as a float. Begin a new trail in the next free slot; when `prev` is
    // given the new trail continues from that trail's last point.
    void StartANewTrail(Vector &pos, Vector &dir, cAtomPhysics *phys, int half, sFlameTrail *prev);
    // 0x00476d40 (IsFlameVertical__18cEffectFlameTrailsF6Vector) -- takes the Vector BY VALUE.
    int  IsFlameVertical(Vector d);
    // 0x00476dd0 (UpdateFlamePoint__18cEffectFlameTrailsFR6VectorP11sFlameTrail)
    void UpdateFlamePoint(Vector &dir, sFlameTrail *tr);
    // 0x004766c0 (DropTrail__18cEffectFlameTrailsFR6VectorR6VectorP12cAtomPhysicsi)
    void DropTrail(Vector &pos, Vector &dir, cAtomPhysics *phys, int half);
    // 0x00476a90 (ExtendTrail__18cEffectFlameTrailsFR6VectorR6VectoriP11sFlameTrail, named by the PS2 DropTrail call)
    void ExtendTrail(Vector &pos, Vector &dir, int half, sFlameTrail *tr);
};

#endif // FLAMETRAIL_H
