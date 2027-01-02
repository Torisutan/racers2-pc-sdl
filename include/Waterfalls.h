#ifndef LR2_WATERFALLS_H
#define LR2_WATERFALLS_H
#include "LayoutCheck.h"

#include "String24.h"
#include "Maths.h"     // Vector
#include "BGRA.h"      // cBGRA (m_splashColour)
#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)

// Waterfalls.cpp — cWaterFall / cSteamPoint object-registry factories (PS2 twin Waterfalls.cpp). Each
// cRegisterX::MakeGameObj correlated to the PS2 factory by unique object size. Backend base.
// cWaterFall — a waterfall game object (cObject subclass, size 0x4dc). Field evidence from
// ShutDownObject (PS2 0x325c70): two texture handles @+0x4a0/+0x4a4 (freed via cRenderer::UnloadTexture)
// and three state slots @+0x4bc/+0x4c0/+0x4c4 zeroed on teardown.
#include "Renderer.h"      // cRenderer::LoadTexture (0x4c0b70)
#include "Application.h"   // GetApp (0x49a760)
// sInitWaterFall -- cWaterFall's spawn descriptor (LR2.MAP __ct__10cWaterFallFP14sInitWaterFall). The object keeps
// a VERBATIM copy at +0x58 (the ctor's `mov ecx,0x1f / rep movsd`, 0x7c bytes), so the field offsets below are
// the object's minus 0x58. Same embedded-descriptor shape as sInitSea / cSea::initData. Names [inferred].
struct sInitWaterFall : sInitCObject {
    String24 attachNameA;   // +0x34 (object +0x8c)  optional object resolved into cWaterFall::attachA
    int      edgeCount;     // +0x4c (object +0xa4)  passed to FindWaterfallEdges
    cRGBA    colour;        // +0x50 (object +0xa8)  splash colour, converted to cWaterFall::m_splashColour
    float    f_ac;          // +0x54 (object +0xac)  clamped 0..1 (UpdateWaterDrops), ROLE TODO
    float    f_b0;          // +0x58 (object +0xb0)  texture scroll u step
    float    f_b4;          // +0x5c (object +0xb4)  texture scroll v step
    String24 attachNameB;   // +0x60 (object +0xb8)  optional cWaterSheet resolved into cWaterFall::attachB
    float    scale;         // +0x78 (object +0xd0)  particle size scale

    // Inlined into cWaterFall::cWaterFall 0x004ce3c0: the base's temporaries, then the two String24().
    sInitWaterFall() : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24("")) {}
};
LR2_CHECK(sizeof(sInitWaterFall) == 0x7c);
struct cParticle;
struct cMobilePhysics;
struct cWaterFall : cObject {
    // LAYOUT APPLIED 2026-10-17 from docs/evidence/_audit/layout-cwaterfall-cwheel-lay1-2026-10-17.md.
    // sizeof == 0x4dc CONFIRMED: cRegisterWaterFall::MakeGameObj `push 0x4dc` at PC 0x004cfe30 (NOTE the
    // inherited citation "0x004cfe35" is off by 5 -- that is the CALL, not the PUSH), and the highest
    // dword touched anywhere in the class is +0x4d8, so 0x4d8+4 = 0x4dc. Single inheritance: the ctor
    // writes exactly ONE vptr (+0x00) and calls exactly one base ctor (cObject 0x004a2e20), and cObject is
    // 0x58 -> this class's OWN field region begins at +0x58 and tiles +0x58..+0x4db with ZERO gaps.
    //
    // The base is modelled as explicit BYTE FILLER, not `: cObject`. That is deliberate: cObject declares
    // virtuals, so deriving would make MSVC emit a vptr + vtable for cWaterFall and change codegen in
    // src/waterfalls/Waterfalls.cpp, whose existing goldens are byte-DONE. Filler pins the layout with zero
    // codegen risk. Likewise String24/Vector are spelled as byte/float ARRAYS here rather than as the spine
    // types, so this header pulls in no new includes and cannot create an include cycle. Sizes are identical.
    //
    // Nothing holds a cWaterFall by value and nothing news one (measured across src/ + include/).
    // 03.12.2026: NOW DERIVED from the real polymorphic cObject (vtable 0x005368fc written at PC
    // 0x004ce45b by the declared-only ctor). None of the members below share a cObject virtual's name,
    // so they stay non-virtual views and their manglings are unchanged.

    // +0x58..+0xd3 is a VERBATIM 0x7c-byte inline copy of the sInitWaterFall ctor argument: the ctor does
    // `MOV ECX,0x1F` + `REP MOVSD` into [EBX+0x58] (0x004ce454/0x004ce463), and PS2 agrees object =
    // descriptor + 0x58 on every sampled field. The named rows below are READS OUT OF THAT COPY.
    sInitWaterFall m_init;           // +0x058 the descriptor copy (0x7c bytes, ends +0x0d4)
    cObject *attachA;                // +0x0d4 from cObject::GetcObject 0x004a37f0 [CONFIRMED]; Render reads its +0x48 m_renderObject
    struct cWaterSheet *attachB;     // +0x0d8 [CONFIRMED 0x004ce5ba]; Render calls cWaterSheet::GetZOrder 0x004f81b0 on it
    cParticle *particlesA[32];       // +0x0dc REP STOSD ECX=0x20; freed via 0x004bd590 [CONFIRMED] (edge bank, count +0x4bc)
    cParticle *particlesB[32];       // +0x15c [CONFIRMED] (splash bank, count +0x4c0)
    cParticle *particlesC[64];       // +0x1dc REP STOSD ECX=0x40 [CONFIRMED] (drop bank, count +0x4c4)
    // 16 edge records, stride 0x1c, base +0x2dc: 16 * 0x1c = 0x1c0 = 0x49c - 0x2dc EXACTLY.
    // ALL SEVEN dwords are addressed record-relative -- the interior is ZERO BYTES. Measured
    // 2026-10-20: 92 resolved record accesses, every dword touched, and no odd (byte-granular)
    // displacement anywhere in the band [0x2dc,0x49c). Census + witnesses:
    // docs/evidence/Waterfalls.cpp/adjudicate-waterfalls-h-record-plus08-2026-10-20.md sections 1-2.
    //   +0x00/+0x04/+0x08  position, passed IN PLACE as a Vector* to Vector::operator*=(const Matrix&)
    //                      0x004a4e00 (0x004cec95/0x004cec9c: lea of the triple, then `mov ecx,edi`)
    //   +0x0c/+0x10/+0x14  unit normal, the second such call (0x004ceca6/0x004cecaa `lea ecx,[esi+8]`),
    //                      written as a triple at 0x004cea9e/0x004ceaa3/0x004ceaa9
    //   +0x18              dist: zeroed 0x004ceccb, set from the fsqrt chain 0x004ced0c, summed into
    //                      totalEdgeLength +0x4ac
    // stride MUST be 0x1c and is proven twice: the 6 whole-record swaps are `mov ecx,7` + `rep movsd`
    // (= 7 dwords), and PS2 cWaterFall::GetEdgePosition builds this + 28*k explicitly as sll 3 /
    // subu / sll 2 (SLES_504.43 0x00326c48..0x00326c54), then reads 0x2f4(that) = record[k]+0x18.
    // THESE FIELD NAMES ARE OURS, NOT ORACLE NAMES. LR2.MAP is a linker map and carries no field
    // records, and the retail exe carries no debug info, so x/y/z/nx/ny/nz/dist are [inferred] role
    // names. What the oracles DO pin is the TYPE and the ROLE: each triple is passed in place to a
    // routine the tree identifies as Vector::operator*=(const Matrix&) (LR2.MAP:17504) and Vector is
    // {float x,y,z} (include/Maths.h); +0x18 is a float by the fsqrt/totalEdgeLength chain.
    // CLOSING CHECK for the inference: PS2 cWaterFall::FindWaterfallEdges (LR2.MAP:18378,
    // 0x00325E90, size 0xA34 INCLUSIVE-end) must show the same 3+3+1 dword grouping at 28-byte
    // stride -- NOT disassembled yet, so the NAMES stay TODO; the offsets/sizes/stride are the fact.
    // ROOT CAUSE of the old claim (it said only +0x00/+0x04/+0x18 were ever addressed and modelled a
    // 16-byte interior): docs/evidence/_audit/layout-cwaterfall-cwheel-lay1-2026-10-17.md lines
    // 151-153 book LEA [EBX+0x2e0] as record+0x00 and LEA [EBX+0x2e4] as record+0x04 -- against the
    // +0x2dc base that SAME table fixes on its line 145 and uses on line 149 those are record+0x04
    // and record+0x08. The slot table was ONE DWORD off, so +0x08 looked never-addressed. See the
    // appended correction at the end of that packet (append-only; lines 151-155 were NOT edited).
    struct sWaterfallEdge {
        Vector m_pos;       // +0x00 position    [inferred name], rotated in place by the holder
        Vector m_normal;    // +0x0c unit normal [inferred name], rotated in place
        float dist;         // +0x18 gap to the previous record; 0.0f for record 0 [inferred]
    };                      // 7 dwords = 0x1c, no padding; still copied with rep movsd
    sWaterfallEdge edges[16];                  // +0x2dc, stride 0x1c, 16 * 0x1c = 0x1c0
    int   recordCount;               // +0x49c capped at 0x10 [CONFIRMED]
    int   textureHandleA;            // +0x4a0 LoadTexture 0x004c0b70 / UnloadTexture 0x004c0ee0
    int   textureHandleB;            // +0x4a4 [CONFIRMED]
    float minYAccumulator;           // +0x4a8 seed is 2147483648.0f (0x4f000000), NOT FLT_MAX (5.2)
    float totalEdgeLength;           // +0x4ac [CONFIRMED]
    float accumB0;                   // +0x4b0 angle/phase accumulator, ROLE TODO
    float accumB4;                   // +0x4b4 [CONFIRMED]
    float radius;                    // +0x4b8 from an FSQRT chain [CONFIRMED]
    int   spawnCountA;               // +0x4bc [CONFIRMED]
    int   spawnCountB;               // +0x4c0 (s*32) and (s*32)&~1 [CONFIRMED]
    int   spawnCountC;               // +0x4c4 (s*64) [CONFIRMED]
    cBGRA m_splashColour;            // +0x4c8 copy of +0xa8, alpha (+0x4cb) forced 0xff [CONFIRMED]; UpdateWaterSplashes fades it per particle [name inferred]
    Vector vecCC;                    // +0x4cc Vector [CONFIRMED]; Render's cull centre
    int   m_isEditor;                // +0x4d8 [inferred] cached GetApp()->IsEditor(); highest dword -> ends 0x4dc [CONFIRMED]
    cWaterFall(sInitWaterFall *init);   // 0x004ce3c0 (PS2 0x003257c0)
    void InitialiseObject();            // 0x004ce500 (PS2 InitialiseObject__10cWaterFallFv, slot 4)
    void FreeParticles();               // 0x004ce640 [DONE base; PS2 FreeParticles__10cWaterFallFv]
    void ShutDownObject();              // 0x004ce5f0 (PS2 0x325c70)
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    int  UpdateObject(float dt);        // 0x004ce6c0 (PS2 UpdateObject__10cWaterFallFf 0x00325d90)
    void Render();                      // 0x004cfc00 (slot 12) LOD + cull gates, then key and submit
    void RenderDirectly(void *ctx);     // 0x004cfcf0 (PS2 RenderDirectly__10cWaterFallFPv 0x00327d20)

    // The five per-frame workers UpdateObject drives, plus the edge scan. All declared-only (masked
    // relocs); every one is name-confirmed by the PS2 twin of UpdateObject, which calls them in exactly
    // this order. FindWaterfallEdges was previously the placeholder `Helper4ce7a0`.
    void FindWaterfallEdges(int edge);  // 0x004ce7a0 (PS2 FindWaterfallEdges__10cWaterFallFi)
    // 0x004cf1f0: edge index and fraction at a distance along the edge.
    void GetEdgePosition(float distance, int &edge, float &fraction);
    // port: the picture of the waterfalls between two steps. It is moved in the model itself, so this comes before any drawing.
    static void MoveModelsToSubFrame();
    cVertexBuffer *GetTextureStep(float &du, float &dv, int &offset) const;   // from UpdateModel; 0 = the picture stands still
    static void ShiftTexture(cVertexBuffer &vb, int offset, float du, float dv);
    void UpdateModel();                 // 0x004cef80 (PS2 UpdateModel__10cWaterFallFv)
    void UpdateWaterSplashes();         // 0x004cf740 (PS2 UpdateWaterSplashes__10cWaterFallFv)
    void CreateWaterSplashes();         // 0x004cf2b0 (PS2 CreateWaterSplashes__10cWaterFallFv)
    void UpdateWaterDrops();            // 0x004cfb80 (PS2 UpdateWaterDrops__10cWaterFallFv)
    void Land();                        // port: for the modern renderer
    void CreateWaterDrops();            // 0x004cf900 (PS2 CreateWaterDrops__10cWaterFallFv)
};
LR2_CHECK(offsetof(cWaterFall, attachA) == 0xd4);
LR2_CHECK(offsetof(cWaterFall, edges) == 0x2dc);
LR2_CHECK(sizeof(cWaterFall) == 0x4dc);
// **THE cClassRegistration BASE IS REQUIRED, NOT COSMETIC (36y, as 36u-36x):** the dynamic initializer
// at 0x004cfe10 runs the base ctor 0x004bd200 with the name "cWaterFall" (@0x0054aaf8) and then
// overwrites the installed vtable with this class's own (0x00536958) at the global 0x0067b6d8. Without
// the base there is no `m_vt` to overwrite and no ctor to call. cRegisterWaterFall has NO data members
// of its own, so this adds the base's 0x1c bytes and nothing else. **Waterfalls.h has exactly ONE
// includer (src/waterfalls/Waterfalls.cpp) -- counted before editing.**
//
// **THIS TU HAS TWO REGISTRIES** (LR2.MAP 7985 gRegisterWaterFall, 8010 gRegisterSteamPoint, both in
// `Waterfalls.cpp`). cRegisterSteamPoint below still needs the same treatment; its initializer has NOT
// been located yet.
#include "ClassRegistration.h"   // cClassRegistration + its ctor 0x004bd200 (declared-only)

struct cRegisterWaterFall : cClassRegistration {
    cRegisterWaterFall();                             // 0x004cfe10  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004cfe30  new(0x4dc) + cWaterFall ctor
};

// cSteamPoint — a steam-jet game object (cObject subclass, size 0x150). Field evidence from
// ShutDownObject (PS2 0x328a00): a heap-allocated cParticle* array @+0xf8 with its live count @+0xfc
// (each particle returned to gParticleManager, then the array freed through cMemorySystem), and one
// texture handle @+0x100.
#include "InitCObject.h"
#include "RGBA.h"
// The init record. Layout from the constructor (PS2 0x00327ea0 copies it to +0x58..+0xf7 of the object) and
// cThrusterMobile::InitialiseObject 0x00451d80, whose frame it fills exactly. Member names [inferred] from the
// constructor's arithmetic.
struct sInitSteamPoint : sInitCObject {
    Vector     m_pos;            // +0x34
    Quaternion m_ori;            // +0x40
    cRGBA      m_colour;         // +0x50
    float      m_life;           // +0x54  seconds
    float      m_spreadRate;     // +0x58
    float      m_spread;         // +0x5c
    float      m_size;           // +0x60
    float      m_rise;           // +0x64
    float      m_density;        // +0x68  16 particles per unit
    float      m_emitSpeed;      // +0x6c  cSteamPoint::m_emitSpeed
    float      m_f70;            // +0x70  turn speed of a puff, radians per second (UpdateObject)
    float      m_opacity;        // +0x74
    String24   m_attachName;     // +0x78  cSteamPoint::m_attachName
    Vector     m_attachOffset;   // +0x90
    int        m_sleeping;       // +0x9c  non-zero: neither updated nor drawn (InitialiseObject 0x004d02e0)

    // The copy a cSteamPoint keeps (0x004cfe60) and cThrusterMobile's (0x00451d80).
    sInitSteamPoint() : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24("")) {}
};
LR2_CHECK(sizeof(sInitSteamPoint) == 0xa0);

// The renderer batch-vtable view moved to the shared spine header: a binary-wide scan found the
// same three slots vcalled from at least 10 TUs, so it is no longer private to this one.

struct cSteamPoint : cObject {
    // LAYOUT 03.12.2026 (Waterfalls.cpp raw cleanup); sizeof 0x150 = cRegisterSteamPoint::MakeGameObj
    // `push 0x150`. Names [inferred] unless noted; the unknown spans are never read by the bodies here.
    sInitSteamPoint m_init;      // +0x58  copy of the descriptor; m_pos follows the attached body
    cParticle **m_particles;     // +0xf8  heap array "Steam point particles"
    int       m_numParticles;    // +0xfc
    int       m_texture;         // +0x100 smoke1.tga
    cBGRA     m_colour;          // +0x104 opaque
    cBGRA     m_fadedColour;     // +0x108 m_colour by the descriptor's opacity, for the middle of a puff's life
    Vector    m_emitVel;         // +0x10c emission velocity: m_emitDir rotated by the body, * m_emitSpeed [inferred]
    Vector    m_emitDir;         // +0x118 local emission direction [inferred]
    Vector    m_pos;             // +0x124 cull centre (Render)
    float     m_radius;          // +0x130 cull radius (Render)
    float     m_riseSpeed;       // +0x134 per physics step
    int       m_fadeInEnd;       // +0x138 ages in 1/256 seconds: a fifth, three fifths and the whole life
    int       m_fadeOutStart;    // +0x13c
    int       m_lifeEnd;         // +0x140
    int       m_fadeInRate;      // +0x144 opacity gained in 1/256 second, 8.8
    int       m_fadeOutRate;     // +0x148
    cAtomPhysics *m_attachPhysics; // +0x14c the attach target's m_physics (cObject +0x54)
    cSteamPoint(sInitSteamPoint *init);   // 0x004cfe60 (PS2 0x00327ea0)
    // 0x004d02e0 (PS2 InitialiseObject__11cSteamPointFv 0x328860, slot 4) -- base init, load the smoke
    // texture (+0x100), allocate and zero the particle array (+0xf8, count @+0xfc), resolve the optional
    // attach-target object (+0x14c) when the name @+0xd0 is not the engine default, then two bitfield
    // syncs on the flags word @+8 driven by whether +0xf4 is set.
    void InitialiseObject();              // 0x004d02e0
    void ShutDownObject();                // 0x004d0400 (PS2 0x328a00)
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    int  UpdateObject(float dt);          // 0x004d0480 (PS2 0x00328aa0)
    void Render();                        // 0x004d0890 (vtable slot 12; PS2 Render__11cSteamPointFv)
    void RenderDirectly(void *ctx);       // 0x004d0940 (PS2 0x00329230)
    void AttachToObject(cMobilePhysics *physics, Vector &offset);   // 0x004d09d0
    void UpdatePosAndOri();               // 0x004d0a00 (PS2 0x00329320)
};
LR2_CHECK(offsetof(cSteamPoint, m_init.m_attachName) == 0xd0);
LR2_CHECK(offsetof(cSteamPoint, m_texture) == 0x100);
LR2_CHECK(offsetof(cSteamPoint, m_pos) == 0x124);
LR2_CHECK(sizeof(cSteamPoint) == 0x150);
// The SECOND registry in this TU (36z). Its initializer is 0x004d0af0: base ctor 0x004bd200 with the
// name "cSteamPoint" (@0x0054ab1c), then this class's own vtable (0x005369bc) into the global
// 0x0067b6b8 -- which sits 0x20 BELOW cRegisterWaterFall's 0x0067b6d8, i.e. the two registries of one
// TU are adjacent even though registries of DIFFERENT TUs are scattered.
// ClassRegistration.h is already included above for cRegisterWaterFall.
struct cRegisterSteamPoint : cClassRegistration {
    cRegisterSteamPoint();                            // 0x004d0af0  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004d0b10  new(0x150) + cSteamPoint ctor
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterWaterFall;   // 0x0054aaa0  (Waterfalls.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterSteamPoint_vt;   // 0x005369bc -- slots NOT read
extern int cRegisterWaterFall_vt;    // 0x00536958 -- slots NOT read

#endif // LR2_WATERFALLS_H
