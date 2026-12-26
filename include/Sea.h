#ifndef LR2_SEA_H
#define LR2_SEA_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// Sea.cpp — cSea object-registry factory (PS2 twin Sea.cpp / cRegisterSea). cRegisterSea::MakeGameObj
// correlated to the PS2 factory by its 0x260-byte allocation.
#include "Renderer.h"   // cRenderer::UnloadTexture (0x4c0ee0) + UnloadMaterial (0x4c1050)

#include "FileName.h"
#include "VisualizationObjects.h"    // cRGBA
#include "BGRA.h"
#include "TextureUV.h"

// PAL cRegisterSea::MakeGameObj (0x0036c2b0) constructs each name, then copies the
// descriptor into cSea+0x58. The PC cSea constructor (0x004fdd30) copies 0x57 dwords.
// Field names are [inferred] from CreateRequiredGrids, InitialiseObject and UpdateObject.
struct sInitSea : sInitCObject {
    String24  terrainName;        // +0x34  GetcObject terrain lookup
    sFileName textureName;        // +0x4c  LoadTexture
    sFileName secondaryTexture;   // +0xcc  optional secondary map
    float     seaHeight;          // +0x14c
    float     waveAmplitude;      // +0x150
    float     outerGridWidth;     // +0x154  extent of the border cells
    cRGBA     colour;             // +0x158  converted to vertex colour during initialisation

    // Inlined into cSea::cSea 0x004fdd30: the base's temporaries, then one String24() and two sFileName().
    sInitSea() : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24("")) {}
};
LR2_CHECK(sizeof(sInitSea) == 0x15c);

// cSeaGrid -- one patch of the sea, 32 bytes; the array is owned at cSea+0x1b4 with cSea+0x1c8 live entries. The class
// name is attested (LR2.MAP lists cSeaGrid::cSeaGrid()); member names [inferred] from RenderGrid 0x004fe700.
// A point or an extent on the water. Type, member and operator names [inferred]: CreateRequiredGrids 0x004fed90 builds one from a
// corner of a terrain grid, copies it whole, and subtracts and scales it (0x004fefbc..0x004feffb).
struct sSeaPoint {
    float x, z;
    sSeaPoint() {}
    sSeaPoint(float X, float Z) : x(X), z(Z) {}
    sSeaPoint &operator-=(const sSeaPoint &p) { x -= p.x; z -= p.z; return *this; }
    sSeaPoint &operator*=(float s) { x *= s; z *= s; return *this; }
};
struct cSeaGrid {
    sSeaPoint     pos;       // +0x00  position of the first corner
    sSeaPoint     size;      // +0x08  extent along x and z
    cTextureUV    uv;        // +0x10  texture position of the first corner
    signed char   gx;        // +0x18  terrain grid under it (movsx)
    signed char   gz;        // +0x19
    signed char   type;      // +0x1a  0 = waveMesh, else plainMesh; 2 fades between the corners' opacities
    unsigned char flags;     // +0x1b  bit 5: ask the occlusion determiner; bit 4: opacity follows the depth of the water
    unsigned char alpha[4];  // +0x1c  opacity at the corners: near left, near right, far left, far right
};
LR2_CHECK(sizeof(cSeaGrid) == 0x20);

struct cTerrain2;

// One grid of points; filled in by cSea::InitialiseObject 0x004fde83..0x004fdf7b. Type and member names [inferred].
struct sSeaMesh {
    int        columns;       // +0x00
    int        rows;          // +0x04
    int        numVertices;   // +0x08  columns * rows
    int        numIndices;    // +0x0c  one strip: (2 * columns + 1) * (rows - 1)
    cTextureUV step;          // +0x10  distance between neighbours, for a whole grid of 1
};
LR2_CHECK(sizeof(sSeaMesh) == 0x18);

struct cSea : cObject {
    sInitSea initData;            // +0x58
    cSeaGrid *buffer;             // +0x1b4  owned cSeaGrid array (freed; RenderDirectly walks gridCount of them)
    int   m_unk1b8;               // +0x1b8  cleared by the ctor [meaning TODO]
    struct cRenderGroup *renderGroup;  // +0x1bc  render group (torn down + freed; FlushVertexBatch stamps f0/f2 and submits it)
    // +0x1c0 / +0x1c4: the sea's vertex and index buffers. CLASSES PINNED 07.12.2026 BY VTABLE SLOT USE
    // (Sea.cpp): +0x1c0 calls slot 1 Open(4 args) / 2 Close(1) / 7 SetDirectAccess / 11 GetVertexSize (the
    // +0x258 stride) / 14 GetVertexOffset(int) / 15 GetVectorOffset -- exactly cVertexBuffer's order
    // (VertexBuffer.h); +0x1c4 calls slot 1 Open(3) / 2 Close(2) / 4 SetDirectAccess and its +0x10 field
    // (indexBase) seeds the index cursor -- exactly cPrimitiveBuffer (PrimitiveBuffer.h). Names [inferred].
    struct cVertexBuffer    *vertexBuffer;  // +0x1c0
    struct cPrimitiveBuffer *indexBuffer;   // +0x1c4
    int   gridCount;              // +0x1c8  live cSeaGrid entries in buffer (RenderDirectly loop bound) [inferred]
    int   numTerrainGrids;        // +0x1cc  grids over the terrain [names inferred from CreateRequiredGrids]
    int   numBorderGrids;         // +0x1d0  plain grids in two rings around it
    int   numFadeGrids;           // +0x1d4  outermost grids, fading out
    int   material;               // +0x1d8  material handle (UnloadMaterial)
    int   tex1dc;                 // +0x1dc  texture handle
    int   tex1e0;                 // +0x1e0  texture handle
    // TABLE B APPLIED 2026-10-17 (spine-apply-legocar-csea-lay3) from
    // docs/evidence/_audit/layout-legocar-csea-lay3-2026-10-17.md. The struct previously ENDED at +0x1e4
    // (last member tex1e0), so these append without moving anything above them, and 31 dwords here is
    // exactly 0x7c bytes: 0x1e4 + 0x7c = 0x260 == sizeof(cSea). Extent is PROVEN, not assumed: the only
    // "push 0x260" in all of .text is 0x004ff880 inside cRegisterSea::MakeGameObj (row DONE, 0x25).
    // The point grids a sea cell is drawn with: a plain 3 x 3 one, and one with waves whose size follows the detail level.
    sSeaMesh plainMesh;  // +0x1e4
    sSeaMesh waveMesh;   // +0x1fc
    // Live vertex/index batch accounting + the wave terms.
    int   vertexCount;   // +0x214 batch vertex count; read as a WORD (0x004fec0c) into a buffer header +2
    int   vertexCapacity;// +0x218 N*N*16 (shl at 0x004fdf45)
    int   indexCount;    // +0x21c batch index count (0x004fe608)
    int   indexCapacity; // +0x220 (2N+1)(N-1)*16 (shl at 0x004fdf27)
    float texelStep;     // +0x224 0.015625f = 1/64 (0x004fdf51)
    float f_228;         // +0x228 terrain-derived amplitude/scale, read off the +0x248 object (0x004fee64); ROLE TODO
    float wavePhase;     // +0x22c advances and wraps at 2*pi (0x004fe3bc..0x004fe3df)
    float sinAmp;        // +0x230 sin(wavePhase) * amplitude(+0x1a8) (0x004fe3eb)
    float threshold2;    // +0x234 2.0f, a compare threshold (0x004fde32 / fcomp 0x004fe8da)
    cTextureUV m_uvOffset; // +0x238 sways with the waves; RenderGrid adds it to the grid's texture position [inferred]
    cBGRA packedColor;   // +0x240 the descriptor's colour, opaque, as the vertex buffer stores it (InitialiseObject 0x004fde47..0x004fde76, 0x004fe2fe)
    unsigned short *idxWriteCursor; // +0x244 index write cursor, BYTE address, steps += 2 (0x004fec20..0x004fec3a)
    cTerrain2 *terrain;  // +0x248  CreateRequiredGrids calls cTerrain2::GetGridInfo on this object
    int   isHighDetail;  // +0x24c bool: 1 in the high-detail path, 0 in the N=3 path (0x004fde7d / 0x004fdeaf)
    int   colorOffsetInVertex;    // +0x250 byte offset of colour within a vertex, computed at runtime from vcalls on +0x1c0
    int   texcoordOffsetInVertex; // +0x254 byte offset of texcoord within a vertex, same source
    int   vertexStride;  // +0x258 vertex stride, from call [2Ch] on the +0x1c0 object (0x004fe2bb)
    char *vertexWriteCursor;      // +0x25c vertex write cursor into the locked vertex buffer; re-armed by RenderDirectly
                         // 0x004fe509 and FlushVertexBatch 0x004fe6e6. Vertex FORMAT is NOT pinned (U-6).
    cSea(sInitSea *init);         // 0x004fdd30, PAL __ct__4cSeaFP8sInitSea
    virtual void InitialiseObject();       // InitialiseObject, PC 0x004fde10 / PAL 0x0036a1b0
    virtual int ReInitialisable() { return 0; }   // ReInitialisable, PC 0x00403910 (folded) / PAL 0x0036c2a0
    virtual int UpdateObject(float dt);  // cSea::UpdateObject, slot 6, PC 0x004fe3b0 / PAL 0x0036a770
    virtual void ShutDownObject();       // ShutDownObject, PC 0x004fe320 / PAL 0x0036a6e0
    // 0x004fe440 (vtable slot 12; PS2 Render__4cSeaFv 0x36a840) -- submit the sea's vertex batch, but only
    // once the resource block @+0x248 exists (the same block FlushVertexBatch reads +0x54/+0x58 through).
    virtual void Render();      // Render
    void FlushVertexBatch();      // 0x004fe600 (PS2 FlushVertexBatch__4cSeaFv 0x36aac0)
    // 0x004fe480 (vtable slot 13; PS2 RenderDirectly__4cSeaFPv 0x36A890) -- open both buffers, walk the
    // grid array and submit every cell the occlusion determiner does not reject, then close the buffers.
    void RenderDirectly(void *ctx);  // cObject currently declares slot 13 with an int argument
    // 0x004fe700 (PS2 RenderGrid__4cSeaFP8cSeaGrid 0x36AC20) -- emit one grid cell into the open batch.
    void RenderGrid(cSeaGrid *g);
    void MoveToPhase(float phase);       // port: from UpdateObject
    void CreateRequiredGrids();   // 0x004fed90 (PS2 0x0036b670)
};
LR2_CHECK(sizeof(cSea) == 0x260);

// PC cRegisterSea vtable 0x00537304, PAL cRegisterSea::__vt 0x003a0f60.
#include "ClassRegistration.h"   // cClassRegistration + its ctor 0x004bd200 (declared-only)

struct cRegisterSea : cClassRegistration {
    cRegisterSea();                                   // 0x004ff860  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004ff880
    int GetVersionNum() { return 2; }                 // PC 0x0049a730 (folded), PAL 0x0036c5a0
    int ConvertInitDataToNewFormat(void *data, unsigned int &size, int version,
                                   unsigned int avail);   // 0x004ff8b0
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterSea;   // 0x0054b9ac  (Sea.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterSea_vt;      // 0x00537304, registration vtable identity for the relocation checker

#endif // LR2_SEA_H