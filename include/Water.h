#ifndef LR2_WATER_H
#define LR2_WATER_H
#include "LayoutCheck.h"

#include "Renderer.h"   // cRenderer spine + the attested singleton gpRenderer (0x00549dfc)

#include "Maths.h"    // Vector members
#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)
#include "FileName.h"          // sFileName (the two texture paths of sInitWaterSheet)
#include "Textures.h"          // cMaterialProps
#include "PrimitiveBuffer.h"   // cPrimitiveBuffer (one index buffer per LOD)
#include "TextureUV.h"         // cTextureUV

// Water.cpp — cWaterSheet object-registry factory (PS2 twin Water.cpp / cRegisterWaterSheet). cRegisterWaterSheet::MakeGameObj
// correlated to the PS2 factory by unique object size 0x3a8. Backend base.

// ShutDownObject callees (declared-only, reloc-masked): the renderer (unload textures @+0xb0/+0xac, material @+0xa8),
// the shared render-group teardown helper (@+0xd0), and the 4 sub-objects @+0xbc..+0xc8 (each shut down via vtable slot 0).
#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)

// The construction record; cWaterSheet keeps a copy at +0xd4. The ctor 0x004f6f70 default-constructs it there (the
// sInitCObject head with "NoName" and "", two sFileNames, the cMaterialProps defaults), then copies 0x75 dwords over
// it -> sizeof 0x1d4. Type name PS2-attested (ctor signature); field names [inferred] from use.
struct sInitWaterSheet : sInitCObject {
    sFileName      m_texture;        // +0x034
    sFileName      m_reflectTexture; // +0x0b4  "" = no reflection layer
    Vector         m_centre;         // +0x134
    Quaternion     m_orientation;    // +0x140  RenderDirectly passes it to SetWorldMatrix
    int            m_columns;        // +0x150  given as log2 - 3; the ctor replaces it with the point count
    int            m_rows;           // +0x154  likewise, plus one
    float          m_size[2];        // +0x158
    cTextureUV     m_uvScale;        // +0x160  the ctor divides these by m_size
    float          m_dropDepth;      // +0x168  Drop pushes nine cells down by it [inferred]
    int            _unk16c;          // +0x16c  copied to cWaterSheet+0x80
    float          m_damping;        // +0x170  per-step velocity decay
    cMaterialProps m_materialProps;  // +0x174  m_blendMode 0 = opaque, drawn at once; else the sorted pass
    float          m_reflection;     // +0x1cc  reflection strength; RenderDirectly draws with alpha 1 - this
    float          m_stiffness;      // +0x1d0  ripple acceleration factor
    sInitWaterSheet() : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24("")) {}   // inlined in the cWaterSheet ctor
};
LR2_CHECK(sizeof(sInitWaterSheet) == 0x1d4);

// One cell of the water-height simulation: {height, velocity}, stride 8 (cWaterSheet::m_cells).
struct sRipplePair { float h, v; };

// 03.12.2026: a real cObject subclass (size 0x3a8 = MakeGameObj). Members are the offsets the PC bodies
// below read; names [inferred] from use (the PS2 twin's InitialiseObject/Render read the same offsets).
struct cWaterSheet : cObject {
    float         m_width;           // +0x058  the descriptor's m_size [inferred]
    float         m_length;          // +0x05c
    cTextureUV    m_uvPerUnit;       // +0x060  texture repeats per unit of width and length [inferred]
    float         m_radius;          // +0x068  cull radius, also the LOD distance scale
    float         m_aspect;          // +0x06c  length over width [inferred]; Drop picks the edge to disturb by it
    float         m_totalHeight;     // +0x070  accumulated by the ripple step
    int           m_numCells;        // +0x074  columns * rows
    int           _unk78;            // +0x078  columns - 1
    int           m_rowShift;        // +0x07c  cell index = col + (row << shift)
    int           m_dropTimer;       // +0x080  steps since the last drop; UpdateObject compares it with m_init._unk16c [inferred]
    int           m_lodCountA[4];    // +0x084  per-LOD primitive count (stamped as count - 2)
    int           m_lodCountB[4];    // +0x094  per-LOD vertex count
    int           m_lod;             // +0x0a4
    int           m_material;        // +0x0a8
    int           m_texture1;        // +0x0ac
    int           m_texture0;        // +0x0b0
    int           m_visible;         // +0x0b4
    sRipplePair  *m_cells;           // +0x0b8
    cPrimitiveBuffer *m_buffers[4];  // +0x0bc  per-LOD index buffers
    cVertexBuffer *m_vertexBuffer;   // +0x0cc
    cRenderGroup *m_renderGroup;     // +0x0d0
    sInitWaterSheet m_init;          // +0x0d4  copy of the construction record
    unsigned char m_reflectTable[256];   // +0x2a8  (i * i >> 8) * m_reflection

    cWaterSheet(sInitWaterSheet &init);   // 0x4f6f70 [declared-only ctor; masked reloc]
    // 0x004f7c90 (0x7a) -- one ripple step of one cell, an inline of Water.cpp: UpdateObject expands it five times and
    // calls the copy behind it for the last three. ADDRESS-NAMED on purpose: the PS2 twin has no copy, so no symbol exists.
    // Arguments are (col, row, colLeft, colRight, rowUp, rowDown); the cell index is `col + (row << shift)` with the
    // shift @+0x7c over the {h,v} pair array @+0xb8.
    void Fn4f7c90(int col, int row, int cl, int cr, int ru, int rd);   // 0x004f7c90
    void StepInnerCell(sRipplePair *cell);   // [inferred] inline, 0x004f7aec in UpdateObject
    int  UpdateObject(float dt); // 0x004f78b0 (slot 6; PS2 0x002c85c0)
    void InitialiseObject();     // 0x004f71f0 (slot 4; PS2 0x2c7bf0)
    void ShutDownObject();       // 0x004f75c0 (slot 7) free render group/textures/material/buffer + 4 sub-objs + base
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    virtual ~cWaterSheet();              // ??_G 0x004f71c0 compiler-generated; 0x004f71e0 vptr = 0x005370f4 + tail-jmp ~cObject
    // 0x004f8050 (0x157; vtable slot 12) -- cull, pick a LOD from distance, stamp the per-LOD counts
    // into the primitive block, then draw immediately or queue for the sorted pass.
    void  Render();
    void  Drop();                // 0x004f7690 (PS2 0x002c8200)
    float GetSubFrameHeight(int cell, float back) const;     // port, inline in Water.cpp
    void  UpdateVertexBuffer();  // 0x004f7d10 (0x333) -- rebuild the vertex buffer for the current LOD
    // 0x004f81b0 (0x12) -- the sort key for this sheet, derived from the render device's depth
    // parameters: `(device->field1c - 1) << device->field14`. NON-VIRTUAL (absent from the class
    // vtable 0x005370f4, whose 20 slots are all accounted for) and it never touches `this`.
    int   GetZOrder();
    // 0x004f81d0 (0x8f; vtable slot 13) -- draw the sheet: hand the renderer the two vertex blocks at
    // +0x208/+0x214, submit with the mode word at +0x68, set a depth bias of `1.0f - +0x2a0`, then
    // bind the material at +0xd0.
    void  RenderDirectly(void *ctx);
};
LR2_CHECK(sizeof(cWaterSheet) == 0x3a8);
#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// cRegisterWaterSheet derives from cClassRegistration: its file-scope initializer 0x004f8270 runs the base
// ctor with the name "cWaterSheet" (@0x0054b944) and then overwrites the base vtable with its own
// (0x00537148). The registry object itself is gRegisterWaterSheet @0x006e4eb0.
// The version 1 record: one point per cell for the UVs, the old material settings, and the length and rows added
// at the end. Read by ConvertInitDataToNewFormat 0x004f82c0; names [inferred] from where each field goes.
struct sInitWaterSheetVersion1 : sInitCObject {
    sFileName   m_texture;         // +0x034
    sFileName   m_reflectTexture;  // +0x0b4
    Vector      m_centre;          // +0x134
    int         m_columns;         // +0x140
    float       m_width;           // +0x144
    float       m_dropDepth;       // +0x148
    int         _unk14c;           // +0x14c
    float       m_damping;         // +0x150
    cShadeProps m_shadeProps;      // +0x154
    float       m_reflection;      // +0x170
    float       m_stiffness;       // +0x174
    Quaternion  m_orientation;     // +0x178
    float       m_uvScale;         // +0x188
    int         m_rows;            // +0x18c
    float       m_length;          // +0x190
};
LR2_CHECK(sizeof(sInitWaterSheetVersion1) == 0x194);

struct cRegisterWaterSheet : cClassRegistration {
    int  ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int bufferSize);  // 0x004f82c0 (PS2 0x002c94f0)
    cRegisterWaterSheet();                            // 0x004f8270  the file-scope initializer
    int  GetVersionNum() { return 2; }                // folded onto 0x0049a730 (PS2 multidef)
    void *MakeGameObj(int version, void *initData);   // 0x4f8290  new(0x3a8) + cWaterSheet ctor
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterWaterSheet;   // 0x0054b940  (Water.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterWaterSheet_vt;      // 0x00537148 -- slots NOT read

#endif // LR2_WATER_H