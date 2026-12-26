#ifndef LR2_WATERCOURSES_H
#define LR2_WATERCOURSES_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// Water Courses.cpp — cWaterCourse object-registry factory (PS2 twin Water Courses.cpp / cRegisterWaterCourse). cRegisterWaterCourse::MakeGameObj
// correlated to the PS2 factory by unique object size 0x4b0. Backend base.
#include "Renderer.h"       // cRenderer::UnloadTexture (0x4c0ee0) / UnloadMaterial (0x4c1050)
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys / FreeMemory (0x4a3ed0 / 0x4a4150)

// A water-course grid record (0x3c bytes): +0x00 owned object (destroyed via vtable slot 0), +0x04 memory buffer.
#include "TextureUV.h"
#include "TerrainOcclusion.h"   // cOcclusionLink
#include "VertexBuffer.h"
#include "Textures.h"      // cMaterialProps
#include "FileName.h"
#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)

// cWaterCourseGrid — a small grid record cleared by its ctor (byte @+0x08 = 0xff sentinel, rest zeroed).
struct cWaterCourseGrid {
    cVertexBuffer *m_vertexBuffer;   // +0x00  m_size x m_size vertices around m_centre
    float         *m_heights;        // +0x04  the resting height of each row's first vertex; memory-system buffer
    cOcclusionLink m_occlusionLink;  // +0x08  level -1 until RenderDirectly links the grids
    // The scrolled origin of both texture layers; the v halves wrap at 8.0 (UpdateObject). Names [inferred].
    cTextureUV     m_uv[2];          // +0x0c
    cTextureUV     m_uvSize;         // +0x1c  texture covered by the grid; UpdateUVCoords divides v by the row count [inferred]
    int            m_size;           // +0x24  grid points along one side
    Vector         m_centre;         // +0x28  (CentreGeometry)
    float          m_radius;         // +0x34  1.2 x half the diagonal (CentreGeometry)
    int            f38;              // +0x38
    void CentreGeometry(Vector &offset);                              // 0x00501880 (PS2 0x00347220)
    void UpdateUVCoords(int wave, int grid, int frame, float scale, const cTextureUV &scroll);  // 0x00500f30 (PS2 0x003465e0)
    cWaterCourseGrid();    // 0x00500d20
};
LR2_CHECK(sizeof(cWaterCourseGrid) == 0x3c);


// How fast each column of a grid waves, 16.16; every fourth column shares one. Name [inferred].
extern int WaveFrequencies[4];   // 0x0054ba4c

// The init record a cWaterCourse is built from. The ctor (0x005004e0) default-constructs it at this+0x58
// (`lea edi,[ebx+0x58]; call 0x00500290`) and then copies the argument over it with `rep movsd`,
// ecx = 0x10e dwords -> sizeof == 0x438. Only the fields the PC bodies read are named; names [inferred].
// The head is an sInitCObject: the ctor sets it to 0, "NoName" and "" and hands it to cObject::cObject.
#include "Maths.h"   // Vector (sWaterCoursePoint::pos)
// One control point of the course's centre-line curve (stride 0x14; 32 of them fill +0x1b8..+0x438).
// GetBezierPoint reads pos and width. Names [inferred].
struct sWaterCoursePoint {
    Vector pos;     // +0x00
    float  uvLength;   // +0x0c  texture v covered by this point's grid (InitialiseObject)
    float  width;   // +0x10  blended like the position
};

float FpuPow(double base, int exponent);   // pow as the original computes it (Bezier.cpp)
float Factorial(int n);   // 0x0050d860 (Bezier.cpp; no header of its own yet)

struct sInitWaterCourse : sInitCObject {
    sFileName m_textureName;      // +0x034  [these two and m_material: names inferred from InitialiseObject]
    sFileName m_secondaryTexture; // +0x0b4  the second layer (map type 4); empty for none
    Vector m_position;            // +0x134  RenderDirectly draws the editor geometry here [inferred]
    cMaterialProps m_material;    // +0x140  Render: blend mode 0 -> RenderDirectly now, else submit batch 5
    float m_scrollSpeed[2];       // +0x198  per-axis UV scroll speed, *0.001 per tick (UpdateObject)
    float m_waveSize;             // +0x1a0  UpdateUVCoords gets a tenth of it [inferred]
    float m_textureWave;          // +0x1a4  sideways wave of the texture, *0.05 (InitialiseObject) [inferred]
    int   m_unknown1a8;           // +0x1a8  cleared by the constructor, not read
    int   m_gridDetail;           // +0x1ac  log2 of the grid resolution, less two; one lower on slow renderers
    int   m_reverse;              // +0x1b0  UpdateObject: nonzero scrolls backwards
    int   count;                  // +0x1b4  grid-record count
    sWaterCoursePoint points[32]; // +0x1b8  centre-line control points (first `count` used)
    sInitWaterCourse();           // 0x00500290 (PS2 0x003457e0)
};
LR2_CHECK(sizeof(sInitWaterCourse) == 0x438);

// cWaterCourse : cObject -- the ctor calls cObject::cObject (0x004a2e20) directly and stores its own vptr
// 0x00537438; PS2 overrides InitialiseObject/ReInitialisable/Render/RenderDirectly/ShutDownObject/
// UpdateObject. Allocated 0x4b0 (cRegisterWaterCourse::MakeGameObj).
struct cWaterCourse : cObject {
    sInitWaterCourse m_init;      // +0x058  copy of the construction record (see above)
    cRenderGroup *rg490;          // +0x490  render group 2
    cRenderGroup *rg494;          // +0x494  render group 1
    cWaterCourseGrid *records;    // +0x498  grid-record array (0x3c stride)
    int   m_gridSize;             // +0x49c  grid points along one side [inferred]
    int   m_frame;                // +0x4a0  bumped once per UpdateObject [inferred]
    int   mat4a4;                 // +0x4a4  material
    int   tex4a8;                 // +0x4a8  texture
    int   tex4ac;                 // +0x4ac  texture
    cWaterCourse(sInitWaterCourse &init);   // 0x005004e0
    void InitialiseObject();      // 0x00500580 (slot 4; PS2 0x00345a00)
    void ShutDownObject();        // 0x00500d40
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void GetBezierPoint(sInitWaterCourse &init, Vector &pos, float &width, float t);   // 0x00501460 (PS2 0x00346d80)
    void GetCurveNormal(float t, Vector *edges);      // 0x00501580 (PS2 0x00346ef0; `edges` [inferred])
    int  UpdateObject(float dt);  // 0x00500e60 (slot 6; PS2 0x3464d0) scroll every grid record's UV pair
    void RenderDirectly(void *ctx);   // 0x00501270 (slot 13; PS2 0x00346b60)
    void Render();                // 0x00501230 (slot 2) submit the water batch, or defer via cObject slot 13
};
LR2_CHECK(sizeof(cWaterCourse) == 0x4b0);
#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// cRegisterWaterCourse derives from cClassRegistration: its file-scope initializer 0x00501ad0 runs the
// base ctor with the name "cWaterCourse" (@0x0054ba7c) and then overwrites the base vtable with its own
// (0x0053748c). The registry object itself is gRegisterWaterCourse @0x006f9ba8.
struct cRegisterWaterCourse : cClassRegistration {
    cRegisterWaterCourse();                           // 0x00501ad0  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x501af0  new(0x4b0) + cWaterCourse ctor
};


// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterWaterCourse;   // 0x0054ba5c  (Water Courses.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterWaterCourse_vt;      // 0x0053748c -- slots NOT read

#endif // LR2_WATERCOURSES_H