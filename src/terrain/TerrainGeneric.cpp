
#include "MinMax.h"
#include "FloatBits.h"
#include "FileData.h"
#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)
// TerrainGeneric.cpp — cTerrain2 (terrain subsystem, bulk). PS2 twin: Terrain Generic.cpp / cTerrain2 (LR2.MAP).
// PC cluster anchored by FUN_004ca630 = cTerrain2::GetVertexPos (VERIFIED; PS2 0x309300).
// Correlation oracle = LR2.MAP address-ordered section (cTerrain2 block ~line 17984-18019).
// Fields are large + scattered, so methods access this-relative fields by explicit offset (F macro)
// rather than a fully-named struct. Backend: TBD (determine via sweep before blessing).
//
// Known cTerrain2 fields (from GetVertexPos + grid accessors):
//   +0x138/+0x13c/+0x140  float axis scales (X, Y, Z)
//   +0x15c/+0x160         int grid dims (X, Z), used as >>1 centering and world/cell divisors
//   +0x1bc                int
//   +0x1c0                int grid width (row stride)
//   +0x1d0                char* grid-info array base (element stride 0x120)

// File-subsystem value types (sFileName / sDirectoryName, both 128-byte; ctors ICF-folded at
// FUN_004a2360, GetFileName FUN_004a2480) from the spine header — was a local mis-sized copy before the
// 2026-07-18 keystone fix. The ctor calls stay reloc-masked (declared-only in the header).
#include "File.h"
#include "Application.h"
int FileExists(const char *name);                                        // FUN_004a2300 (free fn, File.cpp)

#include "Maths.h"   // Vector - spine type (was a local POD copy; the OG Vector has ctors)

// sMapGrid was promoted to include/Terrain2.h on 2026-07-31 (it is needed by TerrainCollision.cpp too;
// defining it in both .cpp files tripped the spine duplicate ratchet). sGridInfo below embeds it, so
// the spine header has to come in HERE rather than at its old position further down.
#include "Terrain2.h"   // sMapGrid + cTerrain2 spine
#include "SurfaceManager.h"

#include "Terrain2.h"   // cTerrain2 spine (god-object split across Terrain Generic.cpp / Terrain Collision.cpp)

#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// cRenderTerrain -- the terrain's render object (discovery docs/ai/discovery/TerrainGeneric.md). All its
// symbols are LR2.MAP multidef under cTerrain2::InitialiseObject and no other compiland names it, so it is a
// class of this TU with in-class bodies [placement inferred: Terrain2.h is equally possible]. 0xe8 B:
// cTerrain2::InitialiseObject does new(0xe8) + the inline ctor, stores it in cObject::m_renderObject (+0x48).
// Vtable 0x005367f0 = PS2 0x0039ede0 (sib #39900), 2 slots; slot 0 ICF-folds onto ??_GcRenderObject, so no
// user-declared dtor.
#include "RenderObject.h"
#include "TimerBars.h"     // TimeBar_Start / TimeBar_Stop (Render)
#include "Renderer.h"      // gpRenderer->RenderTerrain (Render)
struct cRenderTerrain : cRenderObject {
    cTerrain2 *m_terrain;   // +0xe4 [name inferred]
    cRenderTerrain(cTerrain2 *terrain)
        : cRenderObject(terrain, "", 0),
          m_terrain(terrain) {}
    // slot 1, 0x004c8f90 (PS2 0x0030c340; multidef = in-class): h = TimeBar_Start(String24(<m_terrain name>));
    // gpRenderer->RenderTerrain(m_terrain); TimeBar_Stop(h);
    void Render();
};
LR2_CHECK(sizeof(cRenderTerrain) == 0xe8);

// cRenderTerrain::Render()  (OG 0x004c8f90, 0x4d bytes; PS2 0x0030c340) -- time the terrain draw under the
// terrain object's own name. MAP multidef says in-class, but the inline ctor is not reconstructed yet, so
// nothing would emit an in-class body: defined here, in its only TU, for the same code.
void cRenderTerrain::Render()
{
    String24 name(m_terrain->m_objName.d);
    sTimeBarHandle *bar = TimeBar_Start(name);
    gpRenderer->RenderTerrain(m_terrain);
    TimeBar_Stop(bar);
}

// cRegisterTerrain2 — object-registry factory for cTerrain2 (PS2 cRegisterTerrain2, Terrain Generic.cpp).
// The cClassRegistration base was added 2026-09-02 so the file-scope initialiser 0x004c8190 could be
// emitted; MakeGameObj below never reads `this` (it is ::operator new + placement new), so the added base
// cannot move its codegen — re-verified byte-identical after the change.
struct cRegisterTerrain2 : cClassRegistration {
    cRegisterTerrain2();                              // 0x004c8190  the file-scope initialiser
    void *MakeGameObj(int version, void *initData);   // 0x004c81b0  new(0x4af0) + cTerrain2 ctor
};


#include "CollisionSystem.h"   // cCollisionSystem::Delete / FreeMemory, placement new
#include "TerrainOcclusion.h"  // cOcclusionDeterminer
#include <iterator>      // std::size

// cRegisterTerrain2::MakeGameObj(int, void*)  (OG 0x004c81b0, 0x25 bytes) — allocate a cTerrain2 (0x4af0) and
// construct from init data; null on alloc fail. Size 0x4af0 collides with cLegoTerrain; disambiguated by the
// factory's ctor 0x004c81e0 == cTerrain2::cTerrain2 (status.json IDENTIFIED).
void *cRegisterTerrain2::MakeGameObj(int /*version*/, void *initData)
{
    return new cTerrain2(*(sInitTerrain2 *)initData);
}

// File-scope 2*PI global with a DYNAMIC initializer (OG 0x004c8170, 0xf bytes:
// `fld <pi>; fadd st,st; fstp <gTerrain2TwoPi>`). Fourth instance of a shape byte-matched three times
// already (gSplineSkeletonTwoPi 0x004d6af0, gWheelTwoPi 0x004cc810, gCarTwoPi 0x004c77c0): `PI` being an
// extern const is what forces the doubling to run at load time instead of folding to a literal.
//
// DEFINED BEFORE gRegisterTerrain2 TO PRESERVE THE OG'S INITIALISER ORDER -- the image runs this one at
// 0x004c8170 and the cRegisterTerrain2 initialiser at 0x004c8190, and MSVC numbers the `$E` thunks by
// definition order within the object file.
//
// The OG loads its pi from 0x00536728, this TU's OWN copy of the constant (it reads 0x40490fdb), not the
// copy Maths.h declares; the emitted instruction is identical either way because the operand is a masked
// reloc, so the spine PI is reused rather than inventing a second symbol. The name is [inferred]:
// LR2.MAP does not name the object. Destination 0x0067b668 -- distinct from every sibling's, so this is
// a separate object and not an ICF fold.
float gTerrain2TwoPi = PI + PI;   // 0x0067b668

// cRegisterTerrain2::cRegisterTerrain2()  (OG 0x004c8190, 0x1a bytes; `ret` at 0x004c81a9, then SIX 0x90
// onto the 16-aligned 0x004c81b0 -- which is MakeGameObj above, so the two bound each other's extents.)
// Another instance of the 0x1a registration idiom, absolute-addressing encoding:
//   `68 <imm32>` string + `b9 <imm32>` receiver + `e8 <rel32>` base call + `c7 05 <abs32> <imm32>` + ret.
//
// EVERY OPERAND DECODED FROM THE BYTES -- four of the five instructions are masked relocs, so the score
// cannot tell this apart from any other registration initialiser in the image:
//   push 0x0054a7c0  -- the string there READS "cTerrain2"
//   mov  ecx,0x0067b670  -- gRegisterTerrain2
//   call 0x004bd200  -- cClassRegistration::cClassRegistration
//   mov  dword ptr [0x0067b670],0x00536734  -- the REGISTRY's own vtable at object+0; NO SLOTS READ
// ORACLE: LR2.MAP attests __vt__17cRegisterTerrain2 and MakeGameObj__17cRegisterTerrain2FiPv in
// "Terrain Generic.cpp" = this TU. The ctor itself has NO oracle address row (inlined on PS2).

inline cRegisterTerrain2::cRegisterTerrain2()
    : cClassRegistration("cTerrain2")
{
}

cRegisterTerrain2 gRegisterTerrain2;    // 0x0067b670

// cTerrain2::cTerrain2(sInitTerrain2*)  (OG 0x004c81e0, 0x2d7; PS2 __ct__9cTerrain2FP13sInitTerrain2 0x00306630).
cTerrain2::cTerrain2(sInitTerrain2 &init)
    : cObject(9, &init, this), cAtomPhysics(this, &init.atomPhysics), m_minHeight(-1), m_maxHeight(-1), m_holeMipShift(-1),
      m_renderGroup(0), m_groupMaterial(-1), m_baseMaterial(-1), m_mipTexture(-1), m_debrisTexture(-1), m_collShell(0),
      m_occlusion(0), m_heightOffsets(0), m_preOffsetHeights(0), m_unknown4ad0(0), m_unknown4ad4(0), m_editDirty(0)
{
    cAtomPhysics::SetPosition(init.atomPhysics.pos);
    cAtomPhysics::SetOrientation(init.atomPhysics.quat);
    m_scale = init.scale;
    m_invScale = Vector(1.0f / m_scale.x, 1.0f / m_scale.y, 1.0f / m_scale.z);
    m_gridRows = init.gridRows;
    m_gridCols = init.gridCols;
    m_numGrids = m_gridRows * m_gridCols;
    m_textureArea = init.textureArea;
    dataDir = init.dataDir;
    m_shade = init.shade;
    m_shade.f00 = m_shade.f18 != 0.0f;
    m_useTemporaryName = (int)init.useTemporaryName;
    m_useTemporaryHoles = (int)init.useTemporaryHoles;
    for (int i = 0; i < 16; i++)
        m_surfaceIds[i] = init.surfaceIds[i];
}

// cTerrain2::~cTerrain2()  (OG 0x004c9210, 0x48 bytes) — MI dtor. Install cTerrain2's vtables (primary
// 0x00536794 @+0, derived secondary 0x00536744 @+0x58), destroy the embedded sTerrMip4Accel[256] array
// @+0x1f8 (stride 0x48; ~cRenderGroup 0x004a7cc0 on each record's group at +8) in REVERSE, then RESTORE
// the base secondary interface vtable (0x00531c3c @+0x58) via the branchless `this ? this+0x58 : 0`
// null-guard, then CALL the cObject base dtor 0x004a2ed0. Combines the array-destruction + null-guard
// levers proven on cCheckPointSupervisor + cGeneralMobile. VC6 keeps it out-of-line.
// The vtables (primary 0x00536794 @+0, secondary 0x00536744 @+0x58) and the cFadableBase_vt58 restore are
// no longer named here: since 2026-08-06 cTerrain2 REALLY derives from cObject + cMobilePhysics, so MSVC
// emits both vptr stores and the null-guarded secondary restore itself.

// The sTerrMip4Accel[256] teardown is the compiler's: each record holds a real cRenderGroup at +8 (PS2
// sTerrMip4Accel ctor 0x306b20 / dtor 0x306ac0), so destroying the member array calls ~cRenderGroup 0x004a7cc0
// on +0x200, +0x248, ... in reverse -- byte-identical to the old hand-written loop, which is gone.

cTerrain2::~cTerrain2()
{
}

// cTerrain2 scalar deleting destructor — OG FUN_0044b190. Run the real ~cTerrain2 (0x4c9210, ecx=this, not
// reloaded), then if the low bit of the hidden flag is set free the object; return this. Confirmed cTerrain2:
// the real dtor stores cTerrain2's vtable 0x536794 @+0 (also installed by the cTerrain2 ctor FUN_004c81e0).
// (No hand-written body: MSVC auto-emits ??_GcTerrain2@@UAEPAXI@Z from the virtual destructor above.)

// InterpolateHMapPoints(sHMapPoint*,sHMapPoint**,int*,int,int)  (OG 0x004cace0, 0x182 bytes; PS2 0x00309b20)
// Weighted average of `count` heightmap points into `out`: height, the three normal bytes and the four
// 4-bit layer weights; the top flag bit is taken from the centre point.
void InterpolateHMapPoints(sHMapPoint *out, sHMapPoint **points, int *weights, int count, int centre)
{
    int height = 0;
    int total = 0;
    int n0 = 0, n1 = 0, n2 = 0;
    int w0 = 0, w1 = 0, w2 = 0, w3 = 0;
    for (int i = 0; i < count; i++) {
        int w = weights[i];
        sHMapPoint *p = points[i];
        total += w;
        height += p->height * w;
        n0 += p->normal[0] * w;
        n1 += p->normal[1] * w;
        n2 += p->normal[2] * w;
        w0 += p->weight0 * w;
        w1 += p->weight1 * w;
        w2 += p->weight2 * w;
        w3 += p->weight3 * w;
    }
    out->height = (unsigned short)(height / total);
    out->normal[0] = (signed char)(n0 / total);
    out->normal[1] = (signed char)(n1 / total);
    out->normal[2] = (signed char)(n2 / total);
    out->weight0 = (unsigned int)(w0 / total) & 0xf;
    out->weight1 = (unsigned int)(w1 / total) & 0xf;
    out->weight2 = (unsigned int)(w2 / total) & 0xf;
    out->weight3 = (unsigned int)(w3 / total) & 0xf;
    out->topFlag = points[centre]->topFlag;
}

// CreateMipVertex (OG 0x004cab90) -- vertex (x, z) of a coarser mip from the 3x3 block around it in the
// finer one. Edge vertices only use neighbours along their own edge, so adjoining grids still meet.
void CreateMipVertex(sMapGrid *grid, sMapGrid *finer, int x, int z)
{
    int kernel[3][3] = { { 1, 2, 1 }, { 2, 4, 2 }, { 1, 2, 1 } };
    sHMapPoint *points[9];
    int weights[9];
    int count = 0;
    int centre = 1;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            int fx = x * 2 + i - 1;
            int fz = z * 2 + j - 1;
            if (fx < 0 || fz < 0 || fx >= finer->width || fz >= finer->height)
                continue;
            if ((x == 0 || x == grid->width - 1) && i != 1)
                continue;
            if ((z == 0 || z == grid->height - 1) && j != 1)
                continue;
            if (i == 1 && j == 1)
                centre = count;
            points[count] = finer->points + finer->width * fz + fx;
            weights[count] = kernel[i][j];
            count++;
        }
    }
    InterpolateHMapPoints(grid->points + grid->width * z + x, points, weights, count, centre);
}

#include "MemorySystem.h"   // cMemorySystem::GetMemorySys 0x004a3ed0 / GetMemoryHigh 0x004a4050
#include "FMemcpy.h"           // fmemcpy -- the engine's header-inline fast copy (the OG's rep movs/jecxz runs)
#include "PrimitiveBuffer.h"   // cPrimitiveBuffer -- the shared strip index buffer
#include "VertexBuffer.h"      // cVertexBuffer -- each block's vertices
#include "Textures.h"          // cShadeProps -- the blocks' material
#include "DebugHandling.h"     // Fatal 0x004ab2a0
#include <string.h>

// cTerrain2::CreateMip4Accels(cFile*)  (OG 0x004c9fa0, 0x68d; PS2 0x00308980) -- the far-distance terrain:
// cut the heightmap into 16x16 blocks and give each one a cRenderGroup of (dim/128+1)^2 vertices drawn as
// one zig-zag triangle strip. The strip's indices are the same for every block, so one index buffer is
// built and shared. Each vertex comes from `file` (position, normal, UV records) when one is given, else
// it is sampled from mip level 3 of the grid that holds it.
void cTerrain2::CreateMip4Accels(cFile *file)
{
    int cellsX = m_gridRows / 16;
    int cellsZ = m_gridCols / 16;
    sTerrMip4Accel *accel = m_mips;
    int i, j;
    for (i = 0; i < 16; i++) {
        for (j = 0; j < 16; j++) {
            accel->m_x0 = (short)(i * cellsX);
            accel->m_z0 = (short)(cellsZ * j);
            accel->m_x1 = (short)(accel->m_x0 + cellsX);
            accel->m_z1 = (short)(accel->m_z0 + cellsZ);
            accel++;
        }
    }

    int vertsX = m_dimX / 16 / 8 + 1;
    int vertsZ = m_dimZ / 16 / 8 + 1;
    accel = m_mips;   // set here, before CreatePrimitiveBuffer, as on PS2 (0x308ac4)
    int numIndices = (vertsX * 2 + 1) * (vertsZ - 1) - 1;
    cPrimitiveBuffer *indexBuffer = gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_1, numIndices);
    unsigned short *indices =
        (unsigned short *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(numIndices * 2), "Temp Mip4Accel PrimBuffer");
    int b = vertsX;
    int a = 0;
    int count = 0;
    unsigned short *index = indices;
    for (i = vertsZ >> 1; i > 0; i--) {
        int n;
        for (n = vertsX; n > 0; n--) {
            *index++ = (unsigned short)(a++);
            *index++ = (unsigned short)(b++);
            count += 2;
        }
        *index = index[-1];
        index++;
        count++;
        a = (unsigned short)(b - 1);
        b = (unsigned short)(a + vertsX);
        for (n = vertsX; n > 0; n--) {
            *index++ = (unsigned short)(a--);
            *index++ = (unsigned short)(b--);
            count += 2;
        }
        if (i == 1) {
            *index = index[-1];
            index++;
            count++;
        }
        a = (unsigned short)(b + 1);
        b = (unsigned short)(a + vertsX);
    }
    if (count != numIndices)
        Fatal("Wrong amount of indices allocated");
    indexBuffer->Open(0, 0, 1);
    fmemcpy(indexBuffer->nextIndex, indices, (size_t)(numIndices * 2));
    indexBuffer->nextIndex += numIndices;
    indexBuffer->Close(1, 1);
    cMemorySystem::GetMemorySys()->FreeMemory(indices);

    cShadeProps shade;
    shade.f00 = 0;
    shade.f04 = cRGBA(0, 0, 0, 0);
    shade.f08 = cRGBA(0x70, 0x70, 0x70, 0x70);
    shade.f0c = cRGBA(0, 0, 0, 0);
    shade.f10 = 0;
    shade.f14 = 0;
    shade.f18 = 0;
    m_baseMaterial = gpRenderer->LoadMaterial(shade, 0);

    // The PS2 loads this texture into m_mipTexture; the PC builds the name and stops there.
    char fileName[128];
    strcpy(fileName, "TerrainMipped.tga");
    sFileName name;
    dataDir.GetFileName(name, fileName);

    void *fileData = 0;
    const int fileSize = file != 0 ? vertsZ * vertsX * 0x100 * 0x20 : 0;
    if (file != 0) {
        fileData = cMemorySystem::GetMemorySys()->GetMemory((size_t)fileSize, "Temporary file Mip4 data");
        file->Read(fileData, fileSize, 1);
    }
    cFileReader data(fileData, (size_t)fileSize);

    int numVerts = vertsZ * vertsX;
    int numPrims = numIndices - 2;
    for (i = 0; i < 0x100; i++, accel++) {
        sTerrMip4Accel &mip = *accel;
        mip.m_group.SetNumVertices(numVerts);
        mip.m_group.f0 = (unsigned short)numPrims;
        mip.m_group.SetMaterial(m_baseMaterial);
        mip.m_group.SetVertexBuffer(gpRenderer->CreateVertexBuffer(0xb, mip.m_group.GetNumVertices(), 1, 0));
        mip.m_group.SetPrimitiveBuffer(indexBuffer);
        mip.m_group.m_textureBlends.Clear();
        mip.m_group.m_textureBlends.AddBlend(0, m_mipTexture, 0, 0);

        cVertexBuffer *vb = mip.m_group.fc;
        vb->Open(0, 0, 1, 0);
        vb->SetVertex(0);
        int x, z;
        for (x = 0; x < vertsX; x++) {
            for (z = 0; z < vertsZ; z++) {
                if (file == 0) {
                    int gridX = mip.m_x0;
                    int gridZ = mip.m_z0;
                    int px = x;
                    int pz = z;
                    sGridInfo *grid;
                    int found;
                    do {
                        grid = GetGridInfo(gridX, gridZ);
                        found = 1;
                        if (px >= grid->mip[3].width) {
                            gridX++;
                            px = px - grid->mip[3].width + 1;
                            found = 0;
                        }
                        if (pz >= grid->mip[3].height) {
                            gridZ++;
                            pz = pz - grid->mip[3].height + 1;
                            found = 0;
                        }
                    } while (!found);
                    sHMapPoint *point = grid->mip[3].points + grid->mip[3].width * pz + px;
                    int sx = grid->originX + px * 8;
                    int sz = grid->originZ + pz * 8;
                    Vector position;
                    GetVertexPos(sx, sz, point->height, position);
                    vb->SetVector(position);
                    Vector normal;
                    normal.x = point->normal[0] * 127.0f;
                    normal.y = point->normal[1] * 127.0f;
                    normal.z = point->normal[2] * 127.0f;
                    normal.Normalise();
                    vb->SetNormal(normal);
                    cTextureUV uv((float)sx / (float)m_dimX, (float)sz / (float)m_dimZ);
                    vb->SetTextureCoord(0, uv);
                } else {
                    Vector position;
                    Vector normal;
                    cTextureUV uv;
                    position.x = data.Float();
                    position.y = data.Float();
                    position.z = data.Float();
                    normal.x = data.Float();
                    normal.y = data.Float();
                    normal.z = data.Float();
                    uv.u = data.Float();
                    uv.v = data.Float();
                    vb->SetVector(position);
                    vb->SetNormal(normal);
                    vb->SetTextureCoord(0, uv);
                }
                vb->SetNextVertex();
            }
        }
        vb->Close(1);
        gpRenderer->FinaliseRenderGroup(mip.m_group);
    }

    if (file != 0)
        cMemorySystem::GetMemorySys()->FreeMemory(fileData);
}


// cTerrain2::CreateMipLevels()  (OG 0x004ca6a0, 0x1a3; PS2 CreateMipLevels__9cTerrain2Fv 0x3093a0) -- build mip
// levels 1..3 of every grid, each half the previous one's resolution, out of one shared point block per level.
// Stops at the first level whose source (judged on grid 0) has 4 cells or fewer; m_numGridBufsB is the level count.
void cTerrain2::CreateMipLevels()
{
    int level;
    for (level = 1; level < 4; level++) {
        sMapGrid *src = &m_grids[0].mip[level - 1];
        if ((src->width - 1) * (src->height - 1) <= 4)
            break;
        if (level >= m_maxMipLevels)
            m_maxMipLevels = level + 1;
        int width = (src->width - 1) / 2 + 1;
        int height = (src->height - 1) / 2 + 1;
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        sHMapPoint *points = (sHMapPoint *)memory->GetMemoryHigh(
            (size_t)(width * height * m_numGrids) * sizeof(sHMapPoint), "MipX sHMapPoint Data");
        sGridInfo *grid = m_grids;
        for (int g = 0; g < m_numGrids; g++, grid++) {
            sMapGrid *mip = &grid->mip[level];
            sMapGrid *prev = &grid->mip[level - 1];
            mip->width = (short)width;
            mip->height = (short)height;
            mip->points = &points[g * width * height];
            mip->src = 0;
            for (int e = 0; e < 4; e++) {
                mip->srcOff1[e] = 0;
                mip->srcOff0[e] = 0;
            }
            for (int x = 0; x < width; x++)
                for (int z = 0; z < height; z++)
                    CreateMipVertex(mip, prev, x, z);
        }
    }
    m_numGridBufsB = level;
}

// InterpolateHMapHeights (OG 0x004cae70). Both calls in CreateMipEdgeData pass five arguments.
// The PAL build inlines the weighted average and lists the signature in Terrain Generic.cpp.
void InterpolateHMapHeights(unsigned short *out, unsigned short *heights, int *weights, int count, int)
{
    int sum = 0;
    int totalWeight = 0;
    for (int i = 0; i < count; ++i) {
        totalWeight += *weights;
        sum += *heights * *weights;
        ++heights;
        ++weights;
    }
    *out = (unsigned short)(sum / totalWeight);
}

// AddHeightAndOffset (OG 0x004cbb50). PAL ApplyOffsetHeights inlines the same saturation.
int AddHeightAndOffset(const unsigned short &height, short offset)
{
    int result = height + offset;
    if (result < 0)
        return 0;
    if (result > 0xffff)
        result = 0xffff;
    return result;
}

#include "DebugHandling.h"   // Fatal 0x004ab2a0

// cTerrain2::CalcSurfaceNormal(Vector&,int,int)  (OG 0x004c9260, 0x103; PS2 CalcSurfaceNormal__9cTerrain2FR6Vectorii
// 0x307b80) -- the surface normal at heightmap sample (x, z) from central differences of the neighbouring heights
// (an edge sample stands in for its missing neighbour), scaled into world units and normalised. A normal that
// points down is a fatal data error.
void cTerrain2::CalcSurfaceNormal(Vector &normal, int x, int z)
{
    sHMapPoint *p = &m_heightMap[z * m_dimX + x];
    int h = p->height;
    int left = (x == 0) ? h : p[-1].height;
    int up = (z == 0) ? h : p[-m_dimZ].height;
    int right = (x == m_dimX - 1) ? h : p[1].height;
    int down = (z == m_dimZ - 1) ? h : p[m_dimZ].height;
    // The two tangents across the sample (x and z); the normal is their cross product with the zero terms left out.
    Vector across(m_scale.x * 2.0f, (float)(right - left) * m_scale.y, 0.0f);
    Vector along(0.0f, (float)(down - up) * m_scale.y, m_scale.z * 2.0f);
    normal.z = -(across.x * along.y);
    normal.x = -(along.z * across.y);
    normal.y = along.z * across.x;
    normal.Normalise();
    if (normal.y < 0.0f)
        Fatal("Negative y?");
}

// cTerrain2::GetGridInfo(int,int)  — OG FUN_004ca850 (34B).
// Returns &gridInfo[(width*a + b)] with element stride 0x120.
sGridInfo *cTerrain2::GetGridInfo(int a, int b)
{
    return &m_grids[m_gridCols * a + b];
}

// cTerrain2::GetGridVertices(cSourceVertexBuffer*,int,int,int,int&,int&)  (OG 0x004ca880, 0x30b; PS2 0x00309640)
// -- write the world positions of one grid's height points into `vb`, from its cursor reset to vertex 0, and
// hand back the point-grid size. mip -1 asks for just the four corners (mip level 0's), in the order (0,0),
// (w-1,0), (0,h-1), (w-1,h-1); otherwise every point of that mip level, row by row, each step covering
// 1 << mip heightmap cells. Positions are centred on the heightmap middle and scaled per axis (GetVertexPos).
void cTerrain2::GetGridVertices(cSourceVertexBuffer *vb, int mip, int x, int z, int &width, int &height)
{
    sGridInfo *grid = GetGridInfo(x, z);
    int level = mip < 0 ? 0 : mip;
    sMapGrid &map = grid->mip[level];
    sHMapPoint *points = map.points;
    int ox = grid->originX - (m_dimX >> 1);
    int oz = grid->originZ - (m_dimZ >> 1);
    width = map.width;
    height = map.height;
    vb->SetVertex(0);

    if (mip == -1) {
        vb->SetVector(Vector((float)ox * m_scale.x, map.points[0].height * m_scale.y, (float)oz * m_scale.z));
        vb->SetNextVertex();
        vb->SetVector(Vector((float)(ox + width - 1) * m_scale.x, map.points[width - 1].height * m_scale.y, (float)oz * m_scale.z));
        vb->SetNextVertex();
        vb->SetVector(Vector((float)ox * m_scale.x, map.points[(height - 1) * width].height * m_scale.y, (float)(oz + height - 1) * m_scale.z));
        vb->SetNextVertex();
        vb->SetVector(Vector((float)(ox + width - 1) * m_scale.x, map.points[height * width - 1].height * m_scale.y, (float)(oz + height - 1) * m_scale.z));
    } else {
        for (int j = 0; j < height; j++) {
            for (int i = 0; i < width; i++) {
                vb->SetVector(Vector((float)((i << level) + ox) * m_scale.x, points->height * m_scale.y, (float)((j << level) + oz) * m_scale.z));
                points++;
                vb->SetNextVertex();
            }
        }
    }
}

// cTerrain2::GetHeightMapGrid(int,int) const — OG FUN_004cb680 (66B).
// Maps (a,b) through the grid dims to a grid cell pointer.
sGridInfo *cTerrain2::GetHeightMapGrid(int a, int b) const
{
    return &m_grids[(m_gridRows * a) / m_dimX * m_gridCols + (m_gridCols * b) / m_dimZ];
}

// cTerrain2::GetVertexPos(int,int,unsigned short,Vector&) — OG FUN_004ca630 (110B).
// Grid cell (gx,gz) + height h -> centred, axis-scaled object-space position.
void cTerrain2::GetVertexPos(int gx, int gz, unsigned short h, Vector &out)
{
    out.x = (float)(gx - (m_dimX >> 1));
    out.z = (float)(gz - (m_dimZ >> 1));
    out.y = (float)h;
    out.x = m_scale.x * out.x;
    out.y = (float)h * m_scale.y;   // (was a FLOOR note; byte-identical since the 03.12.2026 member rewrite)
    out.z = m_scale.z * out.z;
}

// cTerrain2::GetHeightmapPoint(int,int) const — OG FUN_004cb630 (68B).
// Look up the grid cell, sync its edge data, then return &points[width*dz + dx].
sHMapPoint *cTerrain2::GetHeightmapPoint(int a, int b) const
{
    sGridInfo *g = GetHeightMapGrid(a, b);
    int dx = a - g->originX;
    int dz = b - g->originZ;
    sMapGrid *m = &g->mip[0];
    static signed char NullMip[4] = {0, 0, 0, 0};   // 0x0067b68c
    m->SetMipEdges(NullMip);
    return m->points + (m->width * dz + dx);
}

// PC 0x004cb6d0, PAL 0x0030a990. The argument is in world coordinates.
void cTerrain2::GetSurfacePropsAtPos(sPhysicalSurfaceProps &out, const Vector &position, float radius)
{
    Vector local = position;
    const Vector &origin = *m_physics->GetPosition();
    local.x -= origin.x;
    local.y -= origin.y;
    local.z -= origin.z;
    local.TransposedMatMul(*m_physics->GetRotationMat());
    int minX, minZ, maxX, maxZ;
    if (GetTerrainCoverage(local, radius, minX, minZ, maxX, maxZ))
        GetSurfacePropsCoverage(minX, minZ, maxX, maxZ, out);
}

// PC 0x004cb780, PAL 0x0030aaa0. Blend the physical surfaces by their packed layer weights.
void cTerrain2::GetSurfacePropsCoverage(int minX, int minZ, int maxX, int maxZ, sPhysicalSurfaceProps &out)
{
    float grip = 0.0f, slow = 0.0f, magnitude = 0.0f;
    float red = 0.0f, green = 0.0f, blue = 0.0f;
    int surfaceId = 0;
    float ice = 0.0f, skid = 0.0f, noIce = 0.0f, noSkid = 0.0f;
    float weightSum = 0.0f;
    float strongest = -1.0f;
    for (int x = minX; x <= maxX; ++x) {
        for (int z = minZ; z <= maxZ; ++z) {
            const sHMapPoint *point = GetHeightmapPoint(x, z);
            const sGridInfo *grid = GetHeightMapGrid(x, z);
            for (int i = 0; i < 4; ++i) {
                int layer = grid->terrainLayers[i];
                if (layer == -1)
                    break;
                int weight4;
                switch (i) {
                case 0: weight4 = point->weight0; break;
                case 1: weight4 = point->weight1; break;
                case 2: weight4 = point->weight2; break;
                case 3: weight4 = point->weight3; break;
                }
                float weight = (float)weight4;
                weightSum += weight;
                sPhysicalSurfaceProps *material = cSurfaceManagerBase::pSurfaceManager->GetpSurface(m_surfaceIds[layer]);
                grip += material->m_f00 * weight;
                slow += material->m_f04 * weight;
                magnitude += material->m_magnitude * weight;
                red += material->m_colour.r * weight;
                green += material->m_colour.g * weight;
                blue += material->m_colour.b * weight;
                if (material->m_bit0)
                    ice += weight;
                else
                    noIce += weight;
                if (material->m_bit1)
                    skid += weight;
                else
                    noSkid += weight;
                if (weight > strongest) {
                    strongest = weight;
                    surfaceId = material->m_surfaceId;
                }
            }
        }
    }

    if (weightSum < 0.0001f) {
        out = sPhysicalSurfaceProps();
        return;
    }
    float inverse = 1.0f / weightSum;
    out.m_f00 = inverse * grip;
    out.m_f04 = inverse * slow;
    out.m_magnitude = inverse * magnitude;
    out.m_colour.r = (unsigned char)FloatToInt(inverse * red);
    out.m_colour.g = (unsigned char)FloatToInt(inverse * green);
    out.m_colour.b = (unsigned char)FloatToInt(inverse * blue);
    out.m_surfaceId = (short)surfaceId;
    out.m_bit0 = ice > noIce;
    out.m_bit1 = skid > noSkid;
}

// cTerrain2::CreateMipEdges()  (OG 0x004caeb0, 0x243; PS2 CreateMipEdges__9cTerrain2Fv 0x309d70) -- give
// every mip level below the coarsest its edge stitching data. Per level one "Terrain Edge Mip Data" block
// holds, for each grid, its right column and bottom row twice (bank 0 for a neighbour at the same level,
// bank 1 for one a level coarser); a grid's left/top edges point at the neighbour's right/bottom runs, as
// offsets from its own block (-1 where it has no neighbour). Each grid then fills its runs from the next
// level (CreateMipEdgeData). m_numGridBufsA ends as the number of levels given a block, which
// ShutDownObject frees. The PC keeps a GetGridInfo(x, z) call whose result is unused; PS2 inlines it away.
void cTerrain2::CreateMipEdges()
{
    int level;
    for (level = 0; level < 4; level++) {
        sGridInfo *grids = m_grids;
        if (level + 1 >= m_maxMipLevels)
            break;
        int width = grids[0].mip[level].width;
        int height = grids[0].mip[level].height;
        int stride = (width + height) * 2;
        int run = width + height;
        size_t bytes = (size_t)stride * (size_t)m_numGrids * sizeof(unsigned short);
        unsigned short *data = (unsigned short *)cMemorySystem::GetMemorySys()->GetMemoryHigh(
            bytes, "Terrain Edge Mip Data");
        int n = 0;
        for (int x = 0; x < m_gridRows; x++) {
            for (int z = 0; z < m_gridCols; z++, n++) {
                sGridInfo *grid = &m_grids[n];
                sMapGrid *left = 0;
                sMapGrid *top = 0;
                if (x > 0)
                    left = &GetGridInfo(x - 1, z)->mip[level];
                if (z > 0)
                    top = &GetGridInfo(x, z - 1)->mip[level];
                sMapGrid *mip = &grid->mip[level];
                mip->srcOff0[0] = mip->srcOff0[1] = mip->srcOff1[0] = mip->srcOff1[1] = -1;
                mip->src = data + n * stride;
                mip->srcOff0[2] = 0;
                mip->srcOff0[3] = (short)height;
                mip->srcOff1[2] = (short)run;
                mip->srcOff1[3] = (short)(run + height);
                if (left) {
                    mip->srcOff0[0] = (short)(left->src + left->srcOff0[2] - mip->src);
                    mip->srcOff1[0] = (short)(left->src + left->srcOff1[2] - mip->src);
                }
                if (top) {
                    mip->srcOff0[1] = (short)(top->src + top->srcOff0[3] - mip->src);
                    mip->srcOff1[1] = (short)(top->src + top->srcOff1[3] - mip->src);
                }
                mip->CreateMipEdgeData(&grid->mip[level + 1]);
            }
        }
    }
    m_numGridBufsA = level;
}

// sMapGrid::CreateMipEdgeData(sMapGrid *coarse)  (OG 0x004cb100, 0x235; PS2 0x0030a050) -- fill this grid's
// right (2) and bottom (3) edge runs in the source buffer: bank 0 (srcOff0) with its own edge heights, bank 1
// (srcOff1) with the heights the edge must take to meet a neighbour drawn one mip level coarser -- every even
// sample straight from `coarse`, every odd one the even-weighted average of the two coarse samples either side.
// The interior bank-1 samples are raised by one (`++`). All stored edge levels start at 0.
void sMapGrid::CreateMipEdgeData(sMapGrid *coarse)
{
    int i;
    edge[0] = edge[1] = edge[2] = edge[3] = 0;

    for (i = 0; i < height; i++)
        src[srcOff0[2] + i] = points[(i + 1) * width - 1].height;
    for (i = 0; i < width; i++)
        src[srcOff0[3] + i] = points[(height - 1) * width + i].height;

    unsigned short *right = src + srcOff1[2];
    for (i = 0; i < height; i += 2) {
        right[i] = coarse->points[(i / 2 + 1) * coarse->width - 1].height;
        if (i != 0 && i + 2 < height)
            right[i]++;
    }
    for (i = 1; i < height; i += 2) {
        int weights[2];
        unsigned short heights[2];
        weights[0] = 1;
        weights[1] = 1;
        heights[0] = coarse->points[(i / 2 + 1) * coarse->width - 1].height;
        heights[1] = coarse->points[((i + 1) / 2 + 1) * coarse->width - 1].height;
        InterpolateHMapHeights(&right[i], heights, weights, 2, 1);
        right[i]++;
    }

    unsigned short *bottom = src + srcOff1[3];
    for (i = 0; i < width; i += 2) {
        bottom[i] = coarse->points[(coarse->height - 1) * coarse->width + i / 2].height;
        if (i != 0 && i + 2 < width)
            bottom[i]++;
    }
    for (i = 1; i < width; i += 2) {
        int weights[2];
        unsigned short heights[2];
        weights[0] = 1;
        weights[1] = 1;
        heights[0] = coarse->points[(coarse->height - 1) * coarse->width + i / 2].height;
        heights[1] = coarse->points[(coarse->height - 1) * coarse->width + (i + 1) / 2].height;
        InterpolateHMapHeights(&bottom[i], heights, weights, 2, 1);
        bottom[i]++;
    }
}

// sMapGrid::SetMipEdges(signed char *edges)  (OG 0x004cb340, 0x121 bytes; PS2 0x30a470) — re-stitch the four
// shared mip-edges of this grid cell when a neighbour's edge mip level changed. `edges` points at 4 signed bytes
// {left,top,right,bottom}; each is compared with the stored level (@+0x1c). For each edge that changed, pick the
// source run offset (bank srcOff0 when the new level is 0, else srcOff1), copy that edge's `height` (columns) or
// `width` (rows) 16-bit vertices from the source buffer into the destination grid, and store the new level.
// Left/right walk down a column (stride width*8); top/bottom walk across a row (stride 8). Pure integer.
void sMapGrid::SetMipEdges(signed char *edges)
{
    if (memcmp(edges, edge, sizeof(edge)) == 0)
        return;

    signed char e;
    // Left column (edge 0)
    e = edges[0];
    if (e != edge[0]) {
        int off = srcOff0[0];
        if (e != 0)
            off = srcOff1[0];
        unsigned short *sp = src + off;
        edge[0] = e;
        for (int i = 0; i < height; i++, sp++)
            points[width * i].height = *sp;
    }
    // Right column (edge 2)
    e = edges[2];
    if (e != edge[2]) {
        int off = srcOff0[2];
        if (e != 0)
            off = srcOff1[2];
        unsigned short *sp = src + off;
        edge[2] = e;
        for (int i = 0; i < height; i++, sp++)
            points[(width * i + width - 1)].height = *sp;
    }
    // Top row (edge 1)
    e = edges[1];
    if (e != edge[1]) {
        int off = srcOff0[1];
        if (e != 0)
            off = srcOff1[1];
        unsigned short *sp = src + off;
        edge[1] = e;
        for (int i = 0; i < width; i++, sp++)
            points[i].height = *sp;
    }
    // Bottom row (edge 3)
    e = edges[3];
    if (e != edge[3]) {
        int off = srcOff0[3];
        if (e != 0)
            off = srcOff1[3];
        unsigned short *sp = src + off;
        edge[3] = e;
        for (int i = 0; i < width; i++, sp++)
            points[((height - 1) * width + i)].height = *sp;
    }
}

// (0x004c8010 / 0x004c8020 are cCar::GetSteerAngle / GetBrakeTorqueMagnitude -- LR2.MAP Car.cpp; src/car/Car.cpp)

#include "File.h"           // cFile (kFileWrite, Write)
#include "VertexBuffer.h"   // cVertexBuffer (the mip4 blocks' vertices)


// The sizes in TerrData.tdf, which are those of the structures in the 32-bit original.
enum {
    FILE_HEADER_SIZE = 0x20,
    FILE_POINT_SIZE = 8,
    FILE_GRID_SIZE = 0x120
};
static_assert(sizeof(sHMapPoint) == FILE_POINT_SIZE, "the points are converted where they are");

static void PointsFromFile(sHMapPoint *points, int count)
{
    for (int i = 0; i < count; i++) {
        unsigned char image[FILE_POINT_SIZE];
        memcpy(image, &points[i], FILE_POINT_SIZE);
        cFileReader file(image, FILE_POINT_SIZE);
        sHMapPoint &point = points[i];
        point.height = file.Word();
        for (int k = 0; k < 3; k++)
            point.normal[k] = file.SignedByte();
        const unsigned int bits = file.Byte();
        point.hollow = bits & 1;
        point.flags = bits >> 1 & 0x3f;
        point.topFlag = bits >> 7 & 1;
        const unsigned int weights = file.Word();
        point.weight0 = weights & 0xf;
        point.weight1 = weights >> 4 & 0xf;
        point.weight2 = weights >> 8 & 0xf;
        point.weight3 = weights >> 12 & 0xf;
    }
}

static void WritePoints(cFile &file, const sHMapPoint *points, int count)
{
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    void *image = memory->GetMemory((size_t)(count * FILE_POINT_SIZE), "Temporary terrain points");
    cFileWriter out(image);
    for (int i = 0; i < count; i++) {
        const sHMapPoint &point = points[i];
        out.Short(point.height);
        for (int k = 0; k < 3; k++)
            out.Byte((unsigned char)point.normal[k]);
        out.Byte((unsigned int)(point.hollow | point.flags << 1 | point.topFlag << 7));
        out.Short((unsigned int)(point.weight0 | point.weight1 << 4 | point.weight2 << 8 | point.weight3 << 12));
    }
    file.Write(image, count * FILE_POINT_SIZE);
    memory->FreeMemory(image);
}

static void WriteVector(cFileWriter &out, const Vector &v)
{
    out.Float(v.x);
    out.Float(v.y);
    out.Float(v.z);
}

// `points` and `srcs` are the blocks of the mip levels; the file has the distance to their start in bytes.
static void WriteGrid(cFileWriter &out, const sGridInfo &grid, int levels, sHMapPoint *const *points,
                      unsigned short *const *srcs)
{
    WriteVector(out, grid.centre);
    out.Short((unsigned short)grid.originX);
    out.Short((unsigned short)grid.originZ);
    for (int i = 0; i < 8; i++) {
        out.Float(grid.corners[i].x);
        out.Float(grid.corners[i].y);
        out.Float(grid.corners[i].z);
        out.Int(0);
    }
    for (int i = 0; i < 4; i++) {
        const sMapGrid &mip = grid.mip[i];
        const bool used = i < levels;
        out.Int(used && points[i] ? (uint32_t)((mip.points - points[i]) * FILE_POINT_SIZE) : 0);
        out.Short((unsigned short)mip.width);
        out.Short((unsigned short)mip.height);
        out.Int(used && srcs[i] ? (uint32_t)((mip.src - srcs[i]) * 2) : 0);
        for (int k = 0; k < 4; k++)
            out.Short((unsigned short)mip.srcOff0[k]);
        for (int k = 0; k < 4; k++)
            out.Short((unsigned short)mip.srcOff1[k]);
        for (int k = 0; k < 4; k++)
            out.Byte((unsigned char)mip.edge[k]);
    }
    out.Zeros(sizeof(grid.pad110));
    for (int i = 0; i < 4; i++)
        out.Byte((unsigned char)grid.terrainLayers[i]);
    out.Byte((unsigned char)grid.mipLevel);
    out.Byte(0);
    out.Byte((unsigned char)grid.m_layersAndKind);
    out.Byte((unsigned char)grid.numLayers);
}

static void ReadGrid(cFileReader &file, sGridInfo &grid, int levels, sHMapPoint *const *points, unsigned short *const *srcs)
{
    grid.centre.x = file.Float();
    grid.centre.y = file.Float();
    grid.centre.z = file.Float();
    grid.originX = file.Short();
    grid.originZ = file.Short();
    for (int i = 0; i < 8; i++) {
        grid.corners[i].x = file.Float();
        grid.corners[i].y = file.Float();
        grid.corners[i].z = file.Float();
        grid.corners[i]._unk0c = file.Float();
    }
    for (int i = 0; i < 4; i++) {
        sMapGrid &mip = grid.mip[i];
        const bool used = i < levels;
        const uint32_t point = file.Unsigned() / FILE_POINT_SIZE;
        mip.points = used && points[i] ? points[i] + point : 0;
        mip.width = file.Short();
        mip.height = file.Short();
        const uint32_t src = file.Unsigned() / 2;
        mip.src = used && srcs[i] ? srcs[i] + src : 0;
        for (int k = 0; k < 4; k++)
            mip.srcOff0[k] = file.Short();
        for (int k = 0; k < 4; k++)
            mip.srcOff1[k] = file.Short();
        for (int k = 0; k < 4; k++)
            mip.edge[k] = file.SignedByte();
    }
    file.Bytes(grid.pad110, sizeof(grid.pad110));
    for (int i = 0; i < 4; i++)
        grid.terrainLayers[i] = file.SignedByte();
    grid.mipLevel = file.SignedByte();
    grid.pad11d = 0;
    file.Skip(1);
    grid.m_layersAndKind = file.SignedByte();
    grid.numLayers = file.SignedByte();
}

// cTerrain2::WriteTerrainData()  (OG 0x004cbf30, 0x3d0; PS2 WriteTerrainData__9cTerrain2Fv 0x0030b6d0) -- save the
// built terrain to "<dataDir>\TerrData.tdf" so later loads can skip the build: the 'TDF1' tag, the counts and
// the height scale, the mip point blocks (the ones after level 0 hang off grid 0) and edge-source blocks,
// then the grid array and the grid list with every pointer as the distance to its block, and last every mip4
// block's vertices (position, normal, first UV). Retail writes its structures as they are; the port writes the
// same file number by number.
void cTerrain2::WriteTerrainData()
{
    sFileName name;
    dataDir.GetFileName(name, "TerrData.tdf");
    cFile file(name.name, kFileWrite, 0);

    unsigned char header[FILE_HEADER_SIZE];
    cFileWriter head(header);
    head.Int(0x31464454);   // 'TDF1'
    head.Int(m_numTextures);
    head.Int(m_dimX);
    head.Int(m_dimZ);
    head.Float(m_scale.y / m_unscaled.y);
    head.Int(m_numGridBufsB);
    head.Int(m_maxMipLevels);
    head.Int(m_numGridBufsA);
    file.Write(header, sizeof(header));

    sHMapPoint *points[4] = { m_mip0Points, 0, 0, 0 };
    int i;
    WritePoints(file, points[0], (m_dimX / m_gridRows + 1) * (m_dimZ / m_gridCols + 1) * m_numGrids);
    for (i = 1; i < m_numGridBufsB; i++) {
        const sMapGrid &prev = m_grids->mip[i - 1];
        points[i] = m_grids->mip[i].points;
        WritePoints(file, points[i], ((prev.width - 1) / 2 + 1) * ((prev.height - 1) / 2 + 1) * m_numGrids);
    }

    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    unsigned short *srcs[4] = { 0, 0, 0, 0 };
    for (i = 0; i < 4 && i + 1 < m_maxMipLevels; i++) {
        const sMapGrid &mip = m_grids->mip[i];
        srcs[i] = mip.src;
        const int count = (mip.width + mip.height) * 2 * m_numGrids;
        void *image = memory->GetMemory((size_t)(count * 2), "Temporary terrain edges");
        cFileWriter out(image);
        for (int j = 0; j < count; j++)
            out.Short(srcs[i][j]);
        file.Write(image, count * 2);
        memory->FreeMemory(image);
    }

    const int gridBytes = m_numGrids * (FILE_GRID_SIZE + 4);
    void *image = memory->GetMemory((size_t)gridBytes, "Temporary terrain grids");
    cFileWriter out(image);
    for (i = 0; i < m_numGrids; i++)
        WriteGrid(out, m_grids[i], m_maxMipLevels, points, srcs);
    for (i = 0; i < m_numGrids; i++)
        out.Int((uint32_t)((m_gridList[i] - m_grids) * FILE_GRID_SIZE));
    file.Write(image, gridBytes);
    memory->FreeMemory(image);

    for (i = 0; i < 0x100; i++) {
        cVertexBuffer *vb = m_mips[i].m_group.fc;
        vb->SetVertex(0);
        for (int j = 0; j < vb->GetNumVertices(); j++) {
            unsigned char vertex[0x20];
            cFileWriter one(vertex);
            WriteVector(one, *vb->GetVector());
            WriteVector(one, *vb->GetNormal());
            const cTextureUV &uv = *vb->GetTextureCoord(0);
            one.Float(uv.u);
            one.Float(uv.v);
            file.Write(vertex, sizeof(vertex));
            vb->SetNextVertex();
        }
    }
}

// cTerrain2::ReadTerrainData()  (OG 0x004cc300, 0x4a2; PS2 0x0030bc30) -- load what
// WriteTerrainData saved, allocating the blocks on the way and turning the stored offsets back into pointers.
void cTerrain2::ReadTerrainData()
{
    sFileName name;
    dataDir.GetFileName(name, "TerrData.tdf");
    cFile file(name.name, kFileRead, 0);

    unsigned char header[FILE_HEADER_SIZE] = { 0 };
    file.Read(header, sizeof(header), 1);
    cFileReader head(header, sizeof(header));
    head.Skip(4);
    m_numTextures = head.Int();
    m_dimX = head.Int();
    m_dimZ = head.Int();
    m_centerX = (float)(m_dimX >> 1);
    m_centerZ = (float)(m_dimZ >> 1);
    m_gridSpanX = (m_dimX - 1) / m_gridRows + 1;
    m_gridSpanZ = (m_dimZ - 1) / m_gridCols + 1;
    const float heightScale = head.Float();
    m_unscaled = m_scale;
    m_scale.y *= heightScale;
    m_invScale.y = 1.0f / m_scale.y;
    m_numGridBufsB = head.Int();
    m_maxMipLevels = head.Int();
    m_numGridBufsA = head.Int();

    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    sHMapPoint *points[4] = { 0, 0, 0, 0 };
    unsigned short *srcs[4] = { 0, 0, 0, 0 };
    m_grids = new sGridInfo[(size_t)m_numGrids];
    m_gridList = (sGridInfo **)memory->GetMemoryHigh((size_t)m_numGrids * sizeof(sGridInfo *), "Texture ordering for terrain - loaded");

    int width = m_dimX / m_gridRows + 1;
    int height = m_dimZ / m_gridCols + 1;
    int i;
    for (i = 0; i == 0 || (i < m_numGridBufsB && i < 4); i++) {
        const int count = width * height * m_numGrids;
        points[i] = (sHMapPoint *)memory->GetMemoryHigh((size_t)count * sizeof(sHMapPoint),
                                                        i == 0 ? "Mip0 sHMapPoint Data - loaded" : "MipX sHMapPoint Data - loaded");
        file.Read(points[i], count * FILE_POINT_SIZE, 1);
        PointsFromFile(points[i], count);
        width = (width - 1) / 2 + 1;
        height = (height - 1) / 2 + 1;
    }
    m_mip0Points = points[0];

    width = m_dimX / m_gridRows + 1;
    height = m_dimZ / m_gridCols + 1;
    for (i = 0; i < 4 && i + 1 < m_maxMipLevels; i++) {
        const int count = (width + height) * m_numGrids * 2;
        srcs[i] = (unsigned short *)memory->GetMemoryHigh((size_t)count * sizeof(unsigned short), "Terrain Edge Mip Data - loaded");
        file.Read(srcs[i], count * 2, 1);
        for (int j = 0; j < count; j++) {
            cFileReader edge(&srcs[i][j], 2);
            srcs[i][j] = edge.Word();
        }
        width = (width - 1) / 2 + 1;
        height = (height - 1) / 2 + 1;
    }

    const int gridBytes = m_numGrids * (FILE_GRID_SIZE + 4);
    void *image = memory->GetMemory((size_t)gridBytes, "Temporary terrain grids");
    file.Read(image, gridBytes, 1);
    cFileReader grids(image, (size_t)gridBytes);
    for (i = 0; i < m_numGrids; i++)
        ReadGrid(grids, m_grids[i], m_maxMipLevels, points, srcs);
    for (i = 0; i < m_numGrids; i++)
        m_gridList[i] = &m_grids[grids.Unsigned() / FILE_GRID_SIZE];
    memory->FreeMemory(image);
    CreateMip4Accels(&file);
}

// cTerrain2::DataFileExists() — OG FUN_004cc7b0 (60B).
// Build "<dataDir>\TerrData.tdf" into a scratch buffer, then test whether the file exists.
int cTerrain2::DataFileExists()
{
    sFileName fullPath;
    dataDir.GetFileName(fullPath, "TerrData.tdf");
    return FileExists(fullPath.name);
}

// --- cTerrain2::ShutDownObject teardown callee views (declared-only, reloc-masked) ---
#include "Renderer.h"   // cRenderer spine + gpRenderer (0x00549dfc): UnloadTexture /
                       // UnloadMaterial / RemoveTerrainFromShadowList
#include "VertexBuffer.h"   // cVertexBuffer::Delete (slot 0)
#include "PrimitiveBuffer.h"   // cPrimitiveBuffer::Delete (slot 0)
#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)
// This TU used to invent `struct cTerrMemSys { void FreeMemory(void *); }` + a FREE function
// `cTerrMemSys *GetTerrMemSys()` for the allocator -- while the comment above already named the real
// thing ("via GetMemorySys->FreeMemory"). Both are cMemorySystem members declared in MemorySystem.h and
// DEFINED in src/memory/Memory.cpp, so the view was pure duplicate mangling. Note GetMemorySys is a
// STATIC MEMBER, not a free function. Collapsed 2026-07-30 (alias closure).
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys 0x004a3ed0 / ::FreeMemory 0x004a4150

unsigned int cTerrain2::s_revision = 1;

// cTerrain2::ShutDownObject()  (OG 0x004c8fe0, 0x22a bytes; PS2 0x307840, vtable slot 7) — free every terrain
// resource: base ShutDownObject, remove from the renderer shadow list, delete the occlusion determiner, tear
// down the collision object/shell, clear the two mip-record arrays (@+0x258 fwd / @+0x49c4 back, stride 0x48),
// unload the base material + the +0x210 render object, free the per-record heap buffers (loops over +0x4ae8 /
// +0x4aec via GetMemorySys->FreeMemory), op-delete the vertex block @+0x1d0, unload all textures, optionally
// write dirty data to disk, free the two side buffers, delete the render group @+0x4a08 and its material, then
// DeleteRenderObject. Guarded by the already-shutdown bit @+8.
void cTerrain2::ShutDownObject()
{
    cObject::ShutDownObject();
    if (!m_State.active) {
        gpRenderer->RemoveTerrainFromShadowList(this);
        if (m_occlusion != 0) {
            delete m_occlusion;
            m_occlusion = 0;
        }
        if (m_collShell == 0)
            Fatal("Terrain should have a collision shell.");
        cCollisionSystem::Delete(m_physics->m_collObj);
        cCollisionSystem::FreeMemory(m_collShell);

        int i;
        for (i = 1; i < 0x100; i++)
            m_mips[i].m_group.SetPrimitiveBuffer(0);
        for (i = 0xff; i >= 0; i--) {
            m_mips[i].m_group.GetVertexBuffer()->Delete();
            m_mips[i].m_group.SetVertexBuffer(0);
        }
        gpRenderer->UnloadMaterial(m_baseMaterial);
        m_mips[0].m_group.GetPrimitiveBuffer()->Delete();
        m_mips[0].m_group.SetPrimitiveBuffer(0);

        for (i = m_numGridBufsA - 1; i >= 0; i--) {
            sMapGrid &grid = m_grids->mip[i];
            cMemorySystem *memory = cMemorySystem::GetMemorySys();
            memory->FreeMemory(grid.src);
        }
        for (i = m_numGridBufsB - 1; i >= 1; i--)
            cMemorySystem::GetMemorySys()->FreeMemory(m_grids->mip[i].points);
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(m_gridList);
        memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(m_mip0Points);
        delete[] m_grids;

        for (i = m_numTextures - 1; i >= 0; i--)
            gpRenderer->UnloadTexture(m_textures[i], 1);
        gpRenderer->UnloadTexture(m_debrisTexture, 1);

        if (m_preOffsetHeights != 0) {
            if (m_editDirty != 0)
                eWriteDataToDisk(0);
            cMemorySystem *heap = cMemorySystem::GetMemorySys();
            heap->FreeMemory(m_preOffsetHeights);
            m_preOffsetHeights = 0;
        }
        if (m_heightOffsets != 0) {
            cMemorySystem *heap = cMemorySystem::GetMemorySys();
            heap->FreeMemory(m_heightOffsets);
            m_heightOffsets = 0;
        }
        delete m_renderGroup;
        gpRenderer->UnloadMaterial(m_groupMaterial);
    }
    DeleteRenderObject();
}

#include <math.h>

// PS2 takes the length of the corner difference, clears its height and takes the length again.
// cTerrain2::SetupMipDists()  (OG 0x004cb470, 0xbd; PS2 SetupMipDists__9cTerrain2Fv 0x30a660) --
// body-confirmed. Walk the grid-info array (+0x1d0, stride 0x120) and find the largest grid
// diagonal (3D) and the largest flat diagonal (XZ only); store them at +0x1f0 and +500, put minus
// half the 3D diagonal at +0x1ec, then hand off to SetupDynamicMipDists.
// **PC/PS2 STRUCTURAL DIFFERENCE:** the PS2 twin INLINES SetupDynamicMipDists, so its body is far
// longer than this one; on PC the two are separate functions and this ends in a TAIL CALL.
void cTerrain2::SetupMipDists()
{
    float maxDiag = 0.0f;
    float maxFlat = 0.0f;
    for (int i = 0; i < m_numGrids; i++) {
        Vector gap(m_grids[i].corners[7].x - m_grids[i].corners[0].x,
                   m_grids[i].corners[7].y - m_grids[i].corners[0].y,
                   m_grids[i].corners[7].z - m_grids[i].corners[0].z);
        float d = gap.GetLength();
        if (maxDiag < d)
            maxDiag = d;
        gap.y = 0.0f;
        float f = gap.GetLength();
        if (maxFlat < f)
            maxFlat = f;
    }
    m_mipMaxFlat = maxFlat;
    m_mipMaxDiag = maxDiag;
    m_mipNegHalfDiag = -(maxDiag * 0.5f);
    SetupDynamicMipDists();
}

// cTerrain2::SetupDynamicMipDists()  (OG 0x004cb530, 0xf3; PS2 0x30a740, inlined there into SetupMipDists).
// The base mip distance is the larger of the projected horizontal grid scale (at the detail level's field of
// view) and 1.1 x half the largest grid diagonal; each further level doubles it, and all four are squared.
// PS2 multiplies half the diagonal and 1.1 one after the other. The larger values come from __max, as in cWaterSheet::cWaterSheet.
void cTerrain2::SetupDynamicMipDists()
{
    float projected = gpRenderer->GetProjectedSize(Larger(m_scale.x, m_scale.z), 1.0f);
    float fov;
    if (gpRenderer->m_detailLevel >= 8)
        fov = (float)(gpRenderer->m_detailLevel - 8) * 30.0f + 68.0f;
    else
        fov = 68.0f - (float)(8 - gpRenderer->m_detailLevel) * 8.0f;
    float dist = projected / (2.0f / fov);
    float radius = m_mipMaxDiag * 0.5f;
    m_mipDists[0] = Larger(radius * 1.1f, dist);
    int i;
    for (i = 1; i < 4; i++)
        m_mipDists[i] = m_mipDists[i - 1] * 2.0f;
    for (i = 0; i < 4; i++)
        m_mipDists[i] = m_mipDists[i] * m_mipDists[i];
}
// cTerrain2::ApplyOffsetHeights (OG 0x004cbb80, PAL 0x0030b150).
void cTerrain2::ApplyOffsetHeights()
{
    sFileName name;
    dataDir.GetFileName(name, "ModData.hmd");
    if (m_useTemporaryName)
        name.MakeNameTemporary();
    int size = (int)((size_t)(m_dimX * m_dimZ) * sizeof(*m_heightOffsets));
    m_heightOffsets = static_cast<short *>(
        cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)size, "Terrain Mod Data"));
    int opened = 1;
    cFile file(name.name, kFileRead, &opened);
    if (opened) {
        file.Read(m_heightOffsets, size, 1);
        ConvertFileShorts(m_heightOffsets, (size_t)(size / 2));
        for (int x = 0; x < m_dimX; ++x) {
            for (int z = 0; z < m_dimZ; ++z) {
                sHMapPoint &point = m_heightMap[z * m_dimX + x];
                short offset = m_heightOffsets[z * m_dimX + x];
                point.height = (unsigned short)AddHeightAndOffset(point.height, offset);
            }
        }
    } else if (cApplication::GetApp()->IsEditor()) {
        short *offset = m_heightOffsets;
        for (int x = 0; x < m_dimX; ++x) {
            for (int z = 0; z < m_dimZ; ++z)
                *offset++ = 0;
        }
    }
    if (!cApplication::GetApp()->IsEditor()) {
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(m_heightOffsets);
        m_heightOffsets = 0;
    }
}

#include "TGAReader.h"   // cTGABitmap (header-inline ctor), LoadFile / GetPixelColor / ~cTGABitmap

// PC 0x004cbaa0, called from CreateGridInfo 0x004c9b9f. Fill a grid's part of an 8-bit picture of the terrain with one value.
// Name [inferred]; the comparison of the level count at 0x004cbaeb is cBitmap::GetPixels.
void cTerrain2::FillGridPixels(cTGABitmap &bitmap, int grid, int value)
{
    int width = (bitmap.m_width - 1) / m_gridRows;
    int height = (bitmap.m_height - 1) / m_gridCols;
    int row = grid % m_gridRows;
    int column = grid / m_gridRows;
    char *pixels = (char *)bitmap.GetMipMapData() + bitmap.m_width * row * height + column * width;
    for (int i = 0; i < height; i++) {
        for (int j = 0; j < width; j++)
            pixels[j] = (char)value;
        pixels += bitmap.m_width;
    }
}

// cTerrain2::GetTerrainHoles()  (OG 0x004cbd10, 0x212; PS2 GetTerrainHoles__9cTerrain2Fv 0x0030b370) -- mark the
// hollow height-map points from newholes.tga: with no image every point is solid; otherwise the image covers the
// map at 2/4/8 points per pixel (stored as the shift +0x1d8), the first row and column stay solid, and a point is
// hollow where its pixel's brightness times its alpha reaches one half. Statement shape is the PS2 twin's.
#include <stdio.h>       // sprintf
// [inferred helper] The caller reads the colour through the pointer GetPixelColor returns (0x004cbea3).
static inline float GetOpaqueBrightness(const cBGRA &colour)
{
    float brightness = (float)(colour.r + colour.g + colour.b) * (1.0f / 765.0f);
    float alpha = colour.a * (1.0f / 255.0f);
    return brightness * alpha;
}

void cTerrain2::GetTerrainHoles()
{
    sFileName name;
    dataDir.GetFileName(name, "newholes.tga");
    if (m_useTemporaryHoles)
        name.MakeNameTemporary();
    cTGABitmap bitmap;
    if (bitmap.LoadFile(name.name, 0) == 0) {
        for (int x = 0; x < m_dimX; x++) {
            for (int z = 0; z < m_dimZ; z++) {
                sHMapPoint &point = m_heightMap[z * m_dimX + x];
                point.hollow = 0;
                point.topFlag = 0;
            }
        }
    } else {
        int scaleX = (m_dimX - 1) / bitmap.m_width;
        int scaleZ = (m_dimZ - 1) / bitmap.m_height;
        if (scaleX == 8)
            m_holeMipShift = 3;
        else if (scaleX == 4)
            m_holeMipShift = 2;
        else if (scaleX == 2)
            m_holeMipShift = 1;
        for (int x = 0; x < m_dimX; x++) {
            for (int z = 0; z < m_dimZ; z++) {
                sHMapPoint &point = m_heightMap[z * m_dimX + x];
                if (x == 0 || z == 0) {
                    point.hollow = 0;
                    point.topFlag = 0;
                } else {
                    if (GetOpaqueBrightness(bitmap.GetPixelColor((x - 1) / scaleX, (z - 1) / scaleZ)) >= 0.5f) {
                        point.hollow = 1;
                        point.topFlag = 1;
                    } else {
                        point.hollow = 0;
                        point.topFlag = 0;
                    }
                }
            }
        }
    }
}

// cTerrain2::CreateLayerAlphaTempInf(unsigned char**)  (OG 0x004c9370, 0x238; PS2 0x00307cd0) -- the weight, 0..15, of
// each texture layer at every height-map point: a layer's Alpha<n>.tga brightness covers the layers below it.
void cTerrain2::CreateLayerAlphaTempInf(unsigned char **weights)
{
    cTGABitmap bitmaps[16];
    int i;
    for (i = 0; i < m_numTextures; i++) {
        char fileName[128];
        snprintf(fileName, std::size(fileName), "Alpha%i.tga", i + 1);
        sFileName name;
        dataDir.GetFileName(name, fileName);
        bitmaps[i].LoadFile(name.name, 1);
    }
    for (int x = 0; x < m_dimX; x++) {
        for (int z = 0; z < m_dimZ; z++) {
            float alphas[16];
            memset(alphas, 0, sizeof(alphas));
            for (i = 0; i < m_numTextures; i++) {
                int index = ((unsigned char *)bitmaps[i].GetBuffer())[m_dimX * z + x];
                cBGRA *palette = (cBGRA *)bitmaps[i].buf0;
                float alpha = (float)(palette[index].r + palette[index].g + palette[index].b) * (1.0f / 3.0f);
                alpha *= 1.0f / 255.0f;
                alphas[i] = alpha;
                float rest = 1.0f - alpha;
                for (int j = 0; j < i; j++)
                    alphas[j] *= rest;
            }
            for (i = 0; i < 16; i++)
                weights[i][m_dimX * z + x] = (unsigned char)(int)(alphas[i] * 15.5f);
        }
    }
}

#include "DebugHandling.h"
// cTerrain2::CreateGridInfo(unsigned char**)  (OG 0x004c95b0, 0x9dc; PS2 0x00308020) -- split the height map into grids: the
// box, the four layers and the points of each, the points with their layer weights packed in. The list that sorts grids with
// the same layers next to each other saves the renderer texture changes. PC only: "terrain layers.tga", a picture of the
// number of layers in each grid (red from five on, where layers get lost), made on top of alpha1.tga.
void cTerrain2::CreateGridInfo(unsigned char **weights)
{
    int tooMany = 0;
    sGridInfo *grids = new sGridInfo[(size_t)m_numGrids];
    m_grids = grids;
    int sizeX = m_dimX - 1;
    int sizeZ = m_dimZ - 1;
    int stepX = sizeX / m_gridRows;
    int stepZ = sizeZ / m_gridCols;
    int i = 0;

    cTGABitmap bitmap;
    char alphaName[512];
    strcpy(alphaName, dataDir.path);
    strcat(alphaName, "\\alpha1.tga");
    bitmap.LoadFile(alphaName, 1);
    unsigned int k;
    for (k = 0; k <= 4; k++)
        ((cBGRA *)bitmap.GetPalette())[k] = cBGRA((unsigned char)(k * 30), (unsigned char)(k * 30), (unsigned char)(k * 30), 255);
    for (; k < 16; k++)
        ((cBGRA *)bitmap.GetPalette())[k] = cBGRA(0, 0, (unsigned char)(k * 30), 255);

    m_gridSpanX = stepX + 1;
    m_gridSpanZ = stepZ + 1;
    int x, z;
    for (x = 0; x < sizeX; x += stepX) {
        for (z = 0; z < sizeZ; z += stepZ) {
            grids[i].originX = (short)x;
            grids[i].originZ = (short)z;
            grids[i].SetKind(7);
            i++;
        }
    }

    int g;
    sGridInfo *grid = m_grids;
    for (g = 0; g < m_numGrids; g++, grid++) {
        unsigned short high = 0;
        unsigned short low = 0xffff;
        for (x = grid->originX; x < grid->originX + m_gridSpanX; x++) {
            for (z = grid->originZ; z < grid->originZ + m_gridSpanZ; z++) {
                sHMapPoint &point = m_heightMap[z * m_dimX + x];
                if (point.height > high)
                    high = point.height;
                if (point.height < low)
                    low = point.height;
                if (x != grid->originX && z != grid->originZ && point.topFlag)
                    grid->SetKind(m_holeMipShift);
            }
        }
        Vector corner;
        GetVertexPos(grid->originX, grid->originZ, low, corner);
        grid->corners[0] = corner;
        GetVertexPos(grid->originX, grid->originZ, high, corner);
        grid->corners[1] = corner;
        GetVertexPos(grid->originX + stepX, grid->originZ, low, corner);
        grid->corners[2] = corner;
        GetVertexPos(grid->originX + stepX, grid->originZ, high, corner);
        grid->corners[3] = corner;
        GetVertexPos(grid->originX, grid->originZ + stepZ, low, corner);
        grid->corners[4] = corner;
        GetVertexPos(grid->originX, grid->originZ + stepZ, high, corner);
        grid->corners[5] = corner;
        GetVertexPos(grid->originX + stepX, grid->originZ + stepZ, low, corner);
        grid->corners[6] = corner;
        GetVertexPos(grid->originX + stepX, grid->originZ + stepZ, high, corner);
        grid->corners[7] = corner;
        GetVertexPos(grid->originX + m_gridSpanX / 2, grid->originZ + m_gridSpanZ / 2, (unsigned short)((high + low) / 2), grid->centre);
    }

    grid = m_grids;
    int gridPoints = (stepX + 1) * (stepZ + 1);
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    sHMapPoint *points = (sHMapPoint *)memory->GetMemoryHigh((size_t)(gridPoints * m_numGrids) * sizeof(sHMapPoint), "Mip0 sHMapPoint Data");
    m_mip0Points = points;
    int offset = 0;
    for (g = 0; g < m_numGrids; g++, offset += gridPoints, grid++) {
        int used[16];
        for (k = 0; k < 16; k++)
            used[k] = 0;
        for (x = grid->originX; x < grid->originX + m_gridSpanX; x++) {
            for (z = grid->originZ; z < grid->originZ + m_gridSpanZ; z++) {
                for (i = 0; i < m_numTextures; i++) {
                    if (weights[i][z * m_dimX + x] > 1)
                        used[i] = 1;
                }
            }
        }
        for (k = 0; k < 4; k++)
            grid->terrainLayers[k] = -1;
        int numLayers = 0;
        for (i = 0; i < m_numTextures; i++) {
            if (used[i]) {
                if (numLayers >= 4)
                    tooMany++;
                else
                    grid->terrainLayers[numLayers] = (signed char)i;
                numLayers++;
            }
        }
        if (numLayers > 4) {
            MyPrintf("Too many layers in grid box %d:", g);
            for (i = 0; i < m_numTextures; i++) {
                if (used[i])
                    MyPrintf("\tlayer %d", i);
            }
        }
        FillGridPixels(bitmap, g, numLayers);
        grid->mip[0].points = &points[offset];
        grid->mip[0].width = (short)m_gridSpanX;
        grid->mip[0].height = (short)m_gridSpanZ;
        sHMapPoint *point = grid->mip[0].points;
        for (z = grid->originZ; z < grid->originZ + m_gridSpanZ; z++) {
            for (x = grid->originX; x < grid->originX + m_gridSpanX; x++) {
                *point = m_heightMap[z * m_dimX + x];
                for (i = 0; i < 4; i++) {
                    int layer = grid->terrainLayers[i];
                    if (layer == -1)
                        break;
                    unsigned char *weight = &weights[layer][z * m_dimX + x];
                    switch (i) {
                    case 0: point->weight0 = (unsigned int)(*weight) & 0xf; break;
                    case 1: point->weight1 = (unsigned int)(*weight) & 0xf; break;
                    case 2: point->weight2 = (unsigned int)(*weight) & 0xf; break;
                    case 3: point->weight3 = (unsigned int)(*weight) & 0xf; break;
                    }
                }
                point++;
            }
        }
    }

    char layersName[512];
    strcpy(layersName, dataDir.path);
    strcat(layersName, "\\terrain layers.tga");
    bitmap.SaveFile(layersName);
    if (tooMany > 0)
        ShowFatalMessageBox("Too many layers in a grid");
    bitmap.ReleaseBitmap();

    grid = m_grids;
    memory = cMemorySystem::GetMemorySys();
    m_gridList = (sGridInfo **)memory->GetMemoryHigh((size_t)m_numGrids * sizeof(sGridInfo *), "Texture ordering for terrain");
    m_gridList[0] = grid;
    int j;
    for (g = 0; g < m_numGrids; g++)
        m_gridList[g] = &m_grids[g];
    for (g = 0; g < m_numGrids - 1; g++) {
        sGridInfo *current = m_gridList[g];
        for (j = g + 1; j < m_numGrids; j++) {
            sGridInfo *candidate = m_gridList[j];
            for (k = 0; k < 4; k++) {
                if (current->terrainLayers[k] != candidate->terrainLayers[k])
                    break;
            }
            if (k == 4)
                break;
        }
        if (j < m_numGrids && j != g + 1) {
            sGridInfo *other = m_gridList[g + 1];
            m_gridList[g + 1] = m_gridList[j];
            m_gridList[j] = other;
        }
    }
    grid = m_gridList[0];
    grid->SetSameLayers(false);
    for (k = 0; k < 4; k++) {
        if (grid->terrainLayers[k] == -1)
            break;
    }
    grid->numLayers = (signed char)k;
    for (g = 1; g < m_numGrids; g++) {
        sGridInfo *previous = m_gridList[g - 1];
        sGridInfo *next = m_gridList[g];
        for (k = 0; k < 4; k++) {
            if (previous->terrainLayers[k] != next->terrainLayers[k])
                break;
        }
        next->SetSameLayers(k == 4);
        for (k = 0; k < 4; k++) {
            if (next->terrainLayers[k] == -1)
                break;
        }
        next->numLayers = (signed char)k;
    }
}

#include "FloatToInt.h"

static inline float TerrainAbs(float value)
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

// [inferred] The same two tests as in Waterfalls.cpp (cSteamPoint's constructor); InitialiseObject 0x004c8ced expands them.
static inline int SameVector(const Vector &a, const Vector &b)
{
    return TerrainAbs(a.x - b.x) <= 0.0001f && TerrainAbs(a.y - b.y) <= 0.0001f && TerrainAbs(a.z - b.z) <= 0.0001f;
}

static inline int IsIdentity(const Quaternion &q)
{
    float w = q.w;
    return w == 1.0f && SameVector(Vector(0.0f, 0.0f, 0.0f), q);
}

// [inferred] InitialiseObject keeps the physics object's address across the call at 0x004c87da and 0x004c8bc3.
static inline void AddCollisionObject(cAtomPhysics *physics, cCollisionShell *shell)
{
    physics->m_collObj = (cCollisionObject *)cCollisionSystem::Add(shell, physics);
}

// [inferred] Copies the first vector, then takes the second away (0x004c8db9): the address of the result is taken after the call.
static inline void SetDifference(Vector &result, const Vector &a, const Vector &b)
{
    result = a;
    result -= b;
}

// cTerrain2::InitialiseObject()  (OG 0x004c84c0, 0x9d0 bytes; PS2 0x00306b70, slot 4) -- load the terrain: its textures and
// either the ready data file or, in the editor or without that file, everything worked out from HeightMap.tga and the alpha
// maps and written back to the file.
void cTerrain2::InitialiseObject()
{
    if (!m_State.flag23) {
        s_revision++;
        sFileName name;
        cObject::m_renderObject = new cRenderTerrain(this);
        m_groupMaterial = gpRenderer->LoadMaterial(m_shade, 1);
        m_renderGroup = new cRenderGroup;
        m_renderGroup->SetMaterial(m_groupMaterial);

        int useDataFile = 1;
        if (cApplication::GetApp()->IsEditor())
            useDataFile = 0;
        if (!DataFileExists())
            useDataFile = 0;

        char fileName[0x80];
        if (useDataFile) {
            ReadTerrainData();
        } else {
            int opened = 1;
            m_numTextures = 0;
            while (opened) {
                snprintf(fileName, std::size(fileName), "Texture%i.tga", m_numTextures + 1);
                dataDir.GetFileName(name, fileName);
                {
                    cFile file(name.name, kFileRead, &opened);
                }
                if (!opened)
                    break;
                snprintf(fileName, std::size(fileName), "Alpha%i.tga", m_numTextures + 1);
                dataDir.GetFileName(name, fileName);
                {
                    cFile file(name.name, kFileRead, &opened);
                }
                if (!opened)
                    break;
                m_numTextures++;
            }
            if (m_numTextures < 1)
                Fatal("NumTexLayers < 1");
        }

        dataDir.GetFileName(name, "DRILLER_ROCK.TGA");
        m_debrisTexture = gpRenderer->LoadTexture(name.name, 0, -1, 1, 1);
        for (int i = 0; i < m_numTextures; i++) {
            snprintf(fileName, std::size(fileName), "Texture%i.tga", i + 1);
            dataDir.GetFileName(name, fileName);
            m_textures[i] = gpRenderer->LoadTexture(name.name, 0, -1, 1, 1);
        }
        m_renderGroup->m_textureBlends.AddBlend(0, m_textures[0], 0, 0);

        if (useDataFile) {
            m_collShell = (cCollisionShell *)cCollisionSystem::AddTerrain(this);
            AddCollisionObject(m_physics, m_collShell);
            UpdateCollObjectPosition();
            sFileName occlusionName;
            dataDir.GetFileName(occlusionName, "Occlusion Data");
            m_occlusion = new cOcclusionDeterminer(occlusionName.name, *this, 0x20, 0);
            SetupMipDists();
        } else {
            cTGABitmap bitmap;
            sFileName heightName;
            dataDir.GetFileName(heightName, "HeightMap.tga");
            bitmap.LoadFile(heightName.name, 1);
            m_dimX = bitmap.GetWidth();
            m_dimZ = bitmap.GetHeight();
            m_centerX = (float)(m_dimX >> 1);
            m_centerZ = (float)(m_dimZ >> 1);
            cMemorySystem *memory = cMemorySystem::GetMemorySys();
            m_heightMap = (sHMapPoint *)memory->GetMemory((size_t)(m_dimZ * m_dimX) * sizeof(sHMapPoint), "Terrain Height Data");
            unsigned char *pixels = (unsigned char *)bitmap.GetMipMapData();
            int x, z;
            Vector normal;
            // Each height is the sum of the nine pixels around the point, spread over 14 bits.
            for (x = 0; x < GetDimX(); x++) {
                for (z = 0; z < GetDimZ(); z++) {
                    int sum = 0;
                    for (int i = -1; i < 2; i++) {
                        int px = x + i;
                        if (px < 0)
                            px = 0;
                        if (px >= GetDimX())
                            px = GetDimX() - 1;
                        for (int j = -1; j < 2; j++) {
                            int pz = z + j;
                            if (pz < 0)
                                pz = 0;
                            if (pz >= GetDimZ())
                                pz = GetDimZ() - 1;
                            sum += pixels[pz * GetDimZ() + px];
                        }
                    }
                    GetHMapPoint(x, z).height =
                        (unsigned short)(FloatToInt((float)sum * (16383.0f / (9.0f * 255.0f))) + 0x1fff);
                }
            }
            m_unscaled = m_scale;
            m_scale.y *= 255.0f / 16383.0f;
            m_invScale.y = 1.0f / m_scale.y;
            ApplyOffsetHeights();
            for (x = 0; x < GetDimX(); x++) {
                for (z = 0; z < GetDimZ(); z++) {
                    CalcSurfaceNormal(normal, x, z);
                    normal *= 127.0f;
                    sHMapPoint &point = GetHMapPoint(x, z);
                    point.normal[0] = (signed char)normal.x;
                    point.normal[1] = (signed char)normal.y;
                    point.normal[2] = (signed char)normal.z;
                }
            }
            GetTerrainHoles();

            unsigned char *weights[16];
            int size = m_dimZ * m_dimX;
            int i;
            for (i = 0; i < 16; i++)
                weights[i] = (unsigned char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)size, "Temp Alpha Levels");
            CreateLayerAlphaTempInf(weights);
            CreateGridInfo(weights);
            m_maxMipLevels = 1;
            eInitEditorData();
            for (i = 15; i >= 0; i--) {
                memory = cMemorySystem::GetMemorySys();
                memory->FreeMemory(weights[i]);
            }
            memory = cMemorySystem::GetMemorySys();
            memory->FreeMemory(m_heightMap);
            m_heightMap = 0;
            SetupMipDists();
            CreateMipLevels();
            CreateMipEdges();
            CreateMip4Accels(0);
            m_collShell = (cCollisionShell *)cCollisionSystem::AddTerrain(this);
            AddCollisionObject(m_physics, m_collShell);
            UpdateCollObjectPosition();
            sFileName occlusionName;
            dataDir.GetFileName(occlusionName, "Occlusion Data");
            m_occlusion = new cOcclusionDeterminer(occlusionName.name, *this, 0x20, 0);
            WriteTerrainData();
        }

        m_invGridSizeX = 1.0f / ((float)(m_gridSpanX - 1) * m_scale.x);
        m_invGridSizeZ = 1.0f / ((float)(m_gridSpanZ - 1) * m_scale.z);
        m_invRotation.Transpose(*m_physics->GetRotationMat());
        m_halfSize.x = 0.5f * ((float)(m_gridSpanX - 1) * m_scale.x * (float)m_gridRows);
        m_halfSize.y = 0.0f;
        m_halfSize.z = 0.5f * ((float)(m_gridSpanZ - 1) * m_scale.z * (float)m_gridCols);
        m_rotated = !IsIdentity(*m_physics->GetQuaternion());
        if (m_rotated == 1) {
            m_origin = m_halfSize;
        } else {
            SetDifference(m_origin, *m_physics->GetPosition(), m_halfSize);
        }
        gpRenderer->AddTerrainToShadowList(this);
    }

    cObject::InitialiseObject();
    cCollisionSystem::EnableCollisions(GetCollisionObject());
    m_minHeight = 10000000;
    m_maxHeight = -10000000;
    for (int x = 0; x < GetDimX(); x++) {
        for (int z = 0; z < GetDimZ(); z++) {
            const int height = GetHeightmapPoint(x, z)->height;
            if (height < m_minHeight)
                m_minHeight = height;
            if (height > m_maxHeight)
                m_maxHeight = height;
        }
    }
}

// OG 0x004ea550 [name inferred]: sews every drawn grid to its neighbours. A neighbour at a coarser mip level makes the
// grid use the coarse edge on that side.
void SetGridMipEdges(cTerrain2 *terrain)
{
    int cols = terrain->m_gridCols;
    sGridInfo *grid = terrain->m_grids;
    for (int x = 0; x < terrain->m_gridRows; x++) {
        for (int z = 0; z < terrain->m_gridCols; z++, grid++) {
            int level = grid->mipLevel;
            if (level != -1 && level < terrain->m_maxMipLevels - 1) {
                signed char edges[4] = { 0, 0, 0, 0 };
                if (x > 0) {
                    int neighbour = grid[-cols].mipLevel;
                    if (neighbour != -1 && neighbour > level)
                        edges[0] = 1;
                }
                if (x < terrain->m_gridRows - 1) {
                    int neighbour = grid[cols].mipLevel;
                    if (neighbour != -1 && neighbour > level)
                        edges[2] = 1;
                }
                if (z > 0) {
                    int neighbour = grid[-1].mipLevel;
                    if (neighbour != -1 && neighbour > level)
                        edges[1] = 1;
                }
                if (z < terrain->m_gridCols - 1) {
                    int neighbour = grid[1].mipLevel;
                    if (neighbour != -1 && neighbour > level)
                        edges[3] = 1;
                }
                grid->mip[level].SetMipEdges(edges);
            }
        }
    }
}
