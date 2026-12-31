// Skidmark.cpp — cEffectSkidmarks (tyre skid-mark trail effect, a cEffectRenderer subclass; the three
// InitialiseObject slots +0x6c/+0x70/+0x74 are type-0/1/2 instances, new 0x34-ish, shared ctor FUN_0047a2d0
// installing vtable 0x00533100). PS2 twin Skidmark.cpp / cEffectSkidmarks. See [[effects-manager-family]].
//
// Base vtable 0x00533100: slot0 Initialise 0x47a3f0, slot1 Update 0x47a8d0, slot2 Render 0x47a8e0,
// slot3 RenderDirectly 0x47a920, slot4 Shutdown 0x47a6d0.

#ifndef SKIDMARK_H
#define SKIDMARK_H
#include "LayoutCheck.h"

#include "Renderer.h"          // cRenderer::UnloadTexture (0x4c0ee0) / UnloadMaterial (0x4c1050)
#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)

// cEffectSkidmarks — only the fields the reconstructed leaves touch are modelled (offsets shared with PS2).
//
// ROLES SETTLED 21.12.2026 from PS2 AddSkidmark 0x2fb230 / GenerateStrip 0x2fa6e0 / SetQuad 0x2fa280:
//   * the 0x50-byte records the effect owns (+0x04, one per live trail, handle = index) are **cWheelTrack**s;
//   * **sSkidQuad** is the 0x64-byte quad GenerateStrip fills on AddSkidmark's stack and SetQuad then writes
//     into the render group: a ring index, four corners, four colours, four UVs (PS2 runs the three array
//     ctor loops for it). This header used to hang the 0x50 layout on sSkidQuad.
#include "Maths.h"
#include "BGRA.h"
#include "TextureUV.h"
struct cEffectSkidmarks;
struct cRenderGroup;

struct sSkidQuad {
    int        m_index;        // +0x00 ring quad index (the track's m_quadIndex)
    Vector     m_pos[4];       // +0x04 last edge (two), then new edge (two)
    cBGRA      m_colour[4];    // +0x34
    cTextureUV m_uv[4];        // +0x44 (0,V0) (1,V0) (0,V1) (1,V1)
    int SetQuad(cRenderGroup *group);   // 0x00479bc0 (PS2 SetQuad__9sSkidQuadFP12cRenderGroup 0x2fa280)
};
LR2_CHECK(sizeof(sSkidQuad) == 0x64);

// cWheelTrack -- one wheel's trail (LR2.MAP Skidmark.cpp: __ct__11cWheelTrackFv, CalculateDirections,
// GenerateStrip). Layout from the ctor (PC 0x00479e80, PS2 0x002fa650) and GenerateStrip: the width the strip
// length is divided by, the last edge's two points and colour, three working Vectors, the in-use word
// StartSkidmark tests, the ring quad index and the running texture V. Member names [inferred].
struct cWheelTrack {
    float  m_width;        // +0x00 GenerateStrip divides the step length by it
    Vector m_points[2];    // +0x04 last edge (left, right)
    cBGRA  m_colour;       // +0x1c last edge colour
    Vector m_dirA;         // +0x20
    Vector m_dirB;         // +0x2c
    Vector m_dirC;         // +0x38
    int    m_inUse;        // +0x44 0 = free slot (StartSkidmark reuses the first free one)
    int    m_quadIndex;    // +0x48 GetNewQuadIndex result, copied into sSkidQuad::m_index
    float  m_texV;         // +0x4c running texture V along the trail
    cWheelTrack();         // 0x00479e80 (PS2 0x002fa650)
    void Open(float t, const Vector &a, const Vector &b, const cBGRA &c, cEffectSkidmarks *owner); // 0x00479f30
    void Close();          // 0x0047a200
    int  CalculateDirections(const Vector &a, const Vector &b, Vector &side, Vector &step);  // PS2 0x2fa3f0
    int  GenerateStrip(sSkidQuad &quad, const Vector &a, const Vector &b, const cBGRA &c,
                       cEffectSkidmarks *owner);   // 0x0047a000 (PS2 0x2fa6e0)
};
LR2_CHECK(sizeof(cWheelTrack) == 0x50);

#include "EffectRenderer.h"   // cEffectRenderer (converted 08.12.2026 from a flat view)
// port: the newest piece of a track, whose end is moved for a picture between two steps.
struct sTrackEnd {
    sSkidQuad    m_quad;        // as the last step has laid it; m_index -1 = none
    Vector       m_before[2];   // its end one step ago
    float        m_vBefore;     // texture V there
    unsigned int m_step;        // when it was laid
    float        m_back;        // how far back the end is in the vertex buffer (0 = as laid, 1 = one step ago)

    sTrackEnd();
    void Store(const sSkidQuad &quad, cRenderGroup *group);
    void Move(cRenderGroup *group, float back);
};

struct cEffectSkidmarks : cEffectRenderer {
    // CORRECTED 2026-07-29: +0x04 is the QUAD BUFFER POINTER, not a count — StartSkidmark walks it as
    // `*(this+4) + i*0x50` and the old comment ("0 until Initialise allocates") was already describing a
    // pointer. IsInitialised's `!= 0` test is unchanged in meaning (a null-buffer check).
    cWheelTrack *m_tracks;    // +0x04  one cWheelTrack per live trail, handle = index (0 until Initialise allocates)
    int          quadCount;   // +0x08  live-quad count
    unsigned int writeIndex;  // +0x0c  ring write cursor (GetNewQuadIndex)
    int          m_ringQuads; // +0x10  quad count Reset replays (x4 vertices); GetRealNumQuads clamps the cursor by it [inferred]
    int          quadCapacity;// +0x14  max quads the buffer can hold
    unsigned int indexMask;   // +0x18  ring mask (maxQuads - 1)
    cRenderGroup *m_renderGroup; // +0x1c  the trail geometry (Shutdown destroys it as a cRenderGroup; f0/f2 counts,
                                 //        f4 material id, recs[0].flags texture id, fc vertex buffer)
    int          m_material;  // +0x20  UnloadMaterial (Shutdown)
    int          m_texture;   // +0x24  trail texture (all types)
    int          m_texture2;  // +0x28  second texture (cork-furrow only; RenderDirectly's 2nd pass)
    int          type;        // +0x2c  eTrailType (0 skid, 1 cork-furrow, 2 ice-cracks)
    int          frame;       // +0x30  per-tick counter

    sTrackEnd   *m_ends;      // port: one for each of m_tracks

    int          GetRealNumQuads() const;      // 0x0047a810 (LR2.MAP, unused) quads written so far, at most m_ringQuads
    int          StartSkidmark(float t, const Vector &a, const Vector &b, const cBGRA &c);  // 0x0047a780
    // 0x0047a820 -- append to an existing trail rather than starting one. Sibling of StartSkidmark,
    // recovered alongside it. CORRECTED 16n: FOUR args, not five. Both arms of the AddSkidding tail push
    // exactly four; StartSkidmark's first is a FLOAT (the +0x0c field) where this one's is the int
    // handle, so the two differ only in that leading argument.
    // **SIGNATURE ORACLE-ATTESTED 2026-09-03** (was "[SIGNATURE FROM THE CALL SITE ONLY]"): LR2.MAP has
    // AddSkidmark__16cEffectSkidmarksFiRC6VectorRC6VectorRC5cBGRA in Skidmark.cpp -- (int, const Vector&,
    // const Vector&, const cBGRA&), exactly what the call site had implied. Row banked t270.
    void         AddSkidmark(int handle, const Vector &a, const Vector &b, const cBGRA &c); // 0x0047a820
    // 0x0047a8a0 (PS2 CloseSkidmark__16cEffectSkidmarksFRi 0x002fb330) -- end a trail; takes the handle
    // BY REFERENCE (callers push &handle).
    void         CloseSkidmark(int &handle);   // 0x0047a8a0
    void         Initialise();                 // 0x0047a3f0 (vtable slot 0) [declared-only]
    void         Shutdown();                   // 0x0047a6d0 (vtable slot 4)
    int          Update();                     // 0x0047a8d0 (PS2 cEffectSkidmarks::Update)  -- frame++; return 1
    // Slot 2, added 39v. The vtable map at the top of this header ALREADY named it; re-confirmed this tick
    // from .rdata and from the PS2 order (Update 0x2fb3c0 -> Render 0x2fb3e0 -> RenderDirectly 0x2fb430).
    void         Render();                     // 0x0047a8e0 (PS2 cEffectSkidmarks::Render 0x2fb3e0, slot 2)
    // Slot 3, the family's RenderDirectly. Takes a context it never reads, like the other four in-tree
    // RenderDirectly bodies. PS2 order Update 0x2fb3c0 -> Render 0x2fb3e0 -> RenderDirectly 0x2fb430.
    void         RenderDirectly(void *ctx);    // 0x0047a920 (slot 3)
    int          IsInitialised() const;         // 0x0047a9b0 (PS2 cEffectSkidmarks::IsInitialised const) -- quadCount!=0
    unsigned int GetNewQuadIndex();             // 0x0047a770 (PS2 cEffectSkidmarks::GetNewQuadIndex) -- ring index
    float        GetTextureAspectRatio() const; // 0x0047a990 (PS2 cEffectSkidmarks::GetTextureAspectRatio const)

    // 0x0047a2d0 (PS2 __ct__16cEffectSkidmarksF10eTrailTypeii) -- declared-only; the owning TU defines it.
    // cEffectsManager::InitialiseObject builds all three trail flavours through this one ctor.
    cEffectSkidmarks(int trailType, int maxQuads, int growth);

    void         Reset();                       // 0x0047a330 (PS2 cEffectSkidmarks::Reset)
};

// The two thin trail subclasses. Neither adds state, overrides a virtual, or has a ctor body: each
// base-constructs with its own (type, capacity, growth) triple. Their vtables (cEffectCorkFurrow 0x00532d00,
// cEffectIceCracks 0x00532cec) are slot-for-slot copies of the base one (read from .rdata 08.12.2026), i.e.
// compiler-emitted per-class vtables; the compiler's own vptr store follows the base ctor call, which is
// what cEffectsManager::InitialiseObject inlines at each site.
struct cEffectCorkFurrow : cEffectSkidmarks {
    cEffectCorkFurrow() : cEffectSkidmarks(1, 0x80, 0x10) {}
};

struct cEffectIceCracks : cEffectSkidmarks {
    cEffectIceCracks() : cEffectSkidmarks(2, 0x80, 0x10) {}
};

#endif // SKIDMARK_H
