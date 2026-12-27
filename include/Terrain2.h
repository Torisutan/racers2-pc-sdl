#ifndef LR2_TERRAIN2_H
#define LR2_TERRAIN2_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject::RealDtor 0x004a2ed0 (the real base destructor body)
#include "MobilePhysics.h"   // cMobilePhysics -- the ATTESTED secondary MI base @+0x58 (the `88` in @88@)

// cTerrain2 spans Terrain Generic.cpp, Terrain Collision.cpp and Terrain Editor.cpp.
// The PC factory allocates 0x4af0 bytes for the object.
#include "FileName.h"   // sDirectoryName dataDir @+0xb4
struct cFile;
#include "Maths.h"      // Vector (GetVertexPos out param; GetPmin/GetPmax return by value)

// The cTerrain2 init block, on the tree's sInitX : sInitCObject chain (cf. sInitGeneralStatic, sInitHUD).
// Fields from the cTerrain2 ctor 0x004c81e0, which copies them one after the other. Names [inferred].
#include "InitCObject.h"
#include "Textures.h"   // cShadeProps
struct sTerrainTextureArea {      // [inferred] the part of the texture the terrain covers: RenderTerrain 0x004ea690 takes the
    float x0, y0, x1, y1;         // differences for its texture scale. Copied as one block (0x004c841a)
};
struct sInitTerrain2 : sInitCObject {
    sInitAtomPhysics    atomPhysics;            // +0x34
    sDirectoryName      dataDir;                // +0x5c
    int                 _unkdc;
    Vector              scale;                  // +0xe0
    int                 gridRows, gridCols;     // +0xec
    sTerrainTextureArea textureArea;            // +0xf4
    cShadeProps         shade;                  // +0x104  copied as one block of seven words (0x004c844c)
    unsigned int        useTemporaryName : 1;   // +0x120 bit 0
    unsigned int        _bit1 : 1;
    unsigned int        useTemporaryHoles : 1;  // bit 2
    int                 surfaceIds[16];         // +0x124
    sInitTerrain2(int control, const String24 &newName, const String24 &newOwner) : sInitCObject(control, newName, newOwner) {}
};

// InterpolateHMapPoints names this type in LR2.MAP. Field names are [inferred].
// InitialiseObject scales each surface normal component by 127 before storing it.
struct sHMapPoint {
    unsigned short height;
    signed char normal[3];
    // Bitfields, as both builds treat them: PS2 InterpolateHMapPoints 0x00309b20 stores the four layer weights
    // nibble by nibble (byte 6 low/high, byte 7 low/high) and the top flag bit alone; PC 0x004cace0 copies that
    // bit with VC6's xor/and/xor bitfield insert. Names [inferred].
    // Bit 0 is its own field: GetTerrainHoles 0x004cbd10 (PS2 0x0030b370) sets it and topFlag as two separate
    // one-bit stores (PS2 & 0xfe | 1, & 0x7f | 0x80). Names [inferred].
    unsigned char hollow : 1;      // the point is hollow (TerrainCollision; GetTerrainHoles from newholes.tga)
    unsigned char flags : 6;
    unsigned char topFlag : 1;
    unsigned short weight0 : 4;    // layer weights, one per surface layer (GetSurfacePropsCoverage)
    unsigned short weight1 : 4;
    unsigned short weight2 : 4;
    unsigned short weight3 : 4;
};
LR2_CHECK(sizeof(sHMapPoint) == 8);

// A heightmap grid element (0x120 bytes; returned by GetHeightMapGrid/GetGridInfo). The mip sub-block
// (PS2 sMapGrid, embedded @elem+0x90) is fully named for SetMipEdges: dst vertex grid @+0, dims @+4/+6,
// edge-source buffer @+8, two banks of 4 source offsets @+0xc/+0x14 (indexed left/top/right/bottom),
// and the 4 stored edge mip levels @+0x1c.
struct sMapGrid {
    sHMapPoint *points;               // +0x00  vertex-grid base (8-byte verts)  [param_1[0]]
    short       width;                // +0x04  columns  [(short)param_1[1]]
    short       height;               // +0x06  rows      [*(short*)(this+6)]
    unsigned short *src;                // +0x08  edge source buffer (2-byte entries)  [param_1[2]]
    short       srcOff0[4];           // +0x0c  source offset per edge when level==0 {left,top,right,bottom}
    short       srcOff1[4];           // +0x14  source offset per edge when level!=0 {left,top,right,bottom}
    signed char edge[4];              // +0x1c  stored edge mip levels {left,top,right,bottom}
    void SetMipEdges(signed char *edges);   // FUN_004cb340 (289B; PS2 sMapGrid::SetMipEdges @0x30a470)
    void CreateMipEdgeData(sMapGrid *coarse);   // 0x004cb100 (PS2 CreateMipEdgeData__8sMapGridP8sMapGrid 0x30a050)
};

// **REAL MULTIPLE INHERITANCE 2026-08-06.** cTerrain2 is `cTerrain2 : cObject, cMobilePhysics` -- the same
// direct shape as cCamera and cGeneralMobile, all three identified by the shared dtor tail (a branchless
// `this ? this+0x58 : 0` guarded store of cFadableBase_vt58 = an INLINED ~cMobilePhysics, then a CALL to
// ~cObject 0x004a2ed0). Deriving for real is what makes MSVC emit the adjustor thunk at 0x004cc7f0
// (`83 e9 58` SUB ECX,0x58 + `e9` JMP 0x0044b190), attested as @88@__dt__9cTerrain2Fv, unwritable by hand.
// LAYOUT: the base subobject is 0x5c (cObject 0x58 + cMobilePhysics's vptr), so the old `pad0[0xb4]`
// placeholder shrinks to the bytes that remain before dataDir at +0xb4. Static-asserted below.
// ** SECONDARY BASE CORRECTED 27.11.2026 (skeleton spine run): it is retail cAtomPhysics, NOT cMobilePhysics. **
// The OG ctor 0x004c81e0 inlines exactly the cAtomPhysics constructor on this+0x58 (owner=this @+0x5c, 0 @+0x60,
// quat/pos from the init block, vptr 0x00531c3c = cAtomPhysics's vtable, Quaternion::Normalise, Matrix=Quaternion)
// and then installs its own secondary vtable 0x00536744 -- it never runs cMobilePhysics's ctor 0x004a6070 nor
// installs 0x00535398. And dataDir sits at +0xb4 = 0x58 + 0x5c, i.e. right after a 0x5c-byte cAtomPhysics,
// which a 0x128-byte cMobilePhysics would overlap. So the base region is cAtomPhysics-sized.
// The cAtomPhysics base now models the inline destructor and the surface query in slot 3.

// One corner of a grid's box: CreateGridInfo (PS2 0x00308020) fills eight of these through GetVertexPos at a
// 0x10 stride and never writes the last word; SetupGridInformation 0x004d3590 reads them back the same way.
struct sGridCorner {
    float x, y, z;
    float _unk0c;
    void operator=(const Vector &v) { x = v.x; y = v.y; z = v.z; }
};
struct sGridInfo {
    sGridInfo() {}
    Vector centre;                // +0x00 the grid's middle at its middle height (CreateGridInfo 0x004c99b6) [inferred name]
    short originX, originZ;
    sGridCorner corners[8];       // +0x10..+0x8f; [0] is the low corner, [7] the high one [inferred]
    sMapGrid mip[4];              // +0x90 mip levels 0..3 (level n+1 built from level n by CreateMipLevels)
    char pad110[0x118 - 0x110];
    signed char terrainLayers[4]; // +0x118 indices into cTerrain2's surface map, -1 terminates
    signed char mipLevel;         // +0x11c mip level the renderer draws the grid at, -1 = not drawn (0x004ea589) [inferred]
    char pad11d;
    signed char m_layersAndKind;  // +0x11e bit 0: the layers are those of the grid before it in m_gridList (CreateGridInfo), bits 1-7: kind.
                                  // Not bit fields, whose order differs between compilers. [names inferred]

    int  HasSameLayers() const { return m_layersAndKind & 1 ? -1 : 0; }
    void SetSameLayers(bool same) { m_layersAndKind = (signed char)((m_layersAndKind & ~1) | (same ? 1 : 0)); }
    // From -64 to 63; 7 = never occluded (InvisibleGridCheck 0x004d4ec0)
    signed char GetKind() const { return (signed char)((m_layersAndKind - (m_layersAndKind & 1)) / 2); }
    void SetKind(int kind) { m_layersAndKind = (signed char)((kind & 0x7f) << 1 | (m_layersAndKind & 1)); }

    signed char numLayers;        // +0x11f used entries of terrainLayers (CreateGridInfo 0x004c9efb) [inferred name]
};
LR2_CHECK(sizeof(sGridInfo) == 0x120);

// Embedded terrain mip/accel record (0x48 bytes; cTerrain2::m_mips[256]). Moved here from TerrainGeneric.cpp
// 03.12.2026. Its dtor is the thiscall sub-object cleanup 0x004a7cc0 -- an ICF-FOLD HUB it shares with
// cRenderGroup (0x3c): DO NOT collapse it onto cRenderGroup, the 0x48 stride is load-bearing (~cTerrain2's
// `sub edi,0x48`). ShutDownObject (PC 0x004c8fe0 / PS2 0x307840) Delete()s +0x0c of every record and +0x10 of
// record 0 and only nulls +0x10 of records 1..255: a per-mip vertex buffer and ONE shared index buffer. Both
// types are cRenderGroup's at the same offsets; slot 0 = Delete() in both interfaces, and the PS2 calls go
// through vptr +4 / +0x14, exactly where the PS2 ABI puts those two classes' vptrs.
#include "RenderGroup.h"
struct sTerrMip4Accel {
    short        m_x0, m_z0;       // +0x00 first heightmap cell of this 16x16 block [inferred names]
    short        m_x1, m_z1;       // +0x04 one past its last cell
    cRenderGroup m_group;          // +0x08 the block's vertices + the shared strip index buffer
    int          _unk44;           // +0x44
};
struct cTerrain2 : cObject, cAtomPhysics {
    sDirectoryName dataDir;                       // +0xb4  (source directory for terrain data)
    // ===== DATA +0x134..+0x4aef (03.12.2026; was `char pad134[0x4a58 - 0x134]`) =====
    // Offsets from the bodies in src/terrain/TerrainGeneric.cpp (grid accessors, GetVertexPos, SetupMipDists,
    // ShutDownObject's teardown, ~cTerrain2). Names [inferred] from that use unless noted; `_unkNNN` = bytes no
    // reconstructed body reads (TODO). Size 0x4af0 = cRegisterTerrain2::MakeGameObj's allocation.
    int            m_numTextures;                 // +0x134 count of m_textures (ShutDownObject unloads them back to front)
    Vector         m_scale;                       // +0x138 axis scales X/Y/Z (GetVertexPos)
    Vector         m_invScale;                    // +0x144 reciprocals of the axis scales
    Vector         m_unscaled;                    // +0x150 original scale before TDF height multiplier
    int            m_dimX;                        // +0x15c heightmap dims (GetVertexPos centres on >>1; GetHeightMapGrid
    int            m_dimZ;                        // +0x160   divides by them)
    float          m_centerX, m_centerZ;           // +0x164/+0x168 heightmap origin in sample coordinates
    int            m_minHeight;                   // +0x16c lowest height sample (GetPmin: * m_scale.y)
    int            m_maxHeight;                   // +0x170 highest height sample (GetPmax: * m_scale.y)
    // +0x174..+0x1bb: InitialiseObject 0x004c8c41..0x004c8df1. Names [inferred].
    int            m_rotated;                     // +0x174 the terrain's orientation is not the identity
    Vector         m_origin;                      // +0x178 the low corner; half the size when the terrain is rotated
    Vector         m_halfSize;                    // +0x184 half the extents, no height
    Matrix         m_invRotation;                 // +0x190 the transposed rotation
    float          m_invGridSizeX, m_invGridSizeZ; // +0x1b4/+0x1b8 one over the size of a grid
    int            m_gridRows;                    // +0x1bc grid cells along the first axis (GetHeightMapGrid scale)
    int            m_gridCols;                    // +0x1c0 grid row stride (GetGridInfo / GetHeightMapGrid)
    int            m_numGrids;                    // +0x1c4 grid-info element count (SetupMipDists)
    int            m_gridSpanX, m_gridSpanZ;        // +0x1c8/+0x1cc sample extents [inferred]
    struct sGridInfo *m_grids;                    // +0x1d0 grid-info array (stride 0x120; ShutDownObject deletes it)
    int            m_maxMipLevels;                // +0x1d4 one past the highest mip level any grid built (CreateMipLevels) [inferred name]
    int            m_holeMipShift;                // +0x1d8 GetTerrainHoles: 3/2/1 for a hole map 8/4/2 samples per pixel [inferred name]
    float          m_mipDists[4];                 // +0x1dc squared mip switch distances, each level 2x the last (SetupDynamicMipDists) [inferred name]
    float          m_mipNegHalfDiag;              // +0x1ec -(m_mipMaxDiag / 2)  (SetupMipDists)
    float          m_mipMaxDiag;                  // +0x1f0 largest 3D grid diagonal (SetupMipDists)
    float          m_mipMaxFlat;                  // +0x1f4 largest XZ grid diagonal (SetupMipDists)
    sTerrMip4Accel m_mips[0x100];                 // +0x1f8 .. +0x49f8 16x16 blocks (CreateMip4Accels)
    sTerrainTextureArea m_textureArea;
    struct cRenderGroup *m_renderGroup;           // +0x4a08 (ShutDownObject: ~cRenderGroup + delete)
    int            m_groupMaterial;               // +0x4a0c UnloadMaterial (last)
    int            m_baseMaterial;                // +0x4a10 UnloadMaterial (first)
    int            m_mipTexture;                  // +0x4a14 blend texture of every mip4 block (PS2 CreateMip4Accels loads
                                                  //         TerrainMipped.tga into it; the PC never writes it there) [inferred name]
    int            m_textures[0x10];              // +0x4a18 .. +0x4a57 (m_numTextures used)
    int            m_debrisTexture;               // +0x4a58 texture id the explosion manager re-skins its default
                                                  //         debris model with (-1 = none); ShutDownObject unloads it [inferred]
    cShadeProps    m_shade;                       // +0x4a5c shading of the ground; InitialiseObject 0x004c8564 loads it as a material
    sHMapPoint    *m_heightMap;                   // +0x4a78  one point per heightmap sample
    sGridInfo    **m_gridList;                    // +0x4a7c m_numGrids pointers into m_grids (WriteTerrainData stores
                                                  //         them relative to m_grids) [inferred name]; heap block
    struct cCollisionShell *m_collShell;                   // +0x4a80 collision shell (must exist at shutdown; cCollisionSystem frees it by ref)
    struct cOcclusionDeterminer *m_occlusion;     // +0x4a84 owned occlusion determiner
    short         *m_heightOffsets;               // +0x4a88  signed ModData.hmd samples
    unsigned short *m_preOffsetHeights;           // +0x4a8c  heights before applying ModData.hmd
    int            m_surfaceIds[16];              // +0x4a90 per-layer SurfaceManager indices
    int            m_unknown4ad0, m_unknown4ad4;  // ctor 0
    int            m_editDirty;                   // +0x4ad8
    int            m_useTemporaryName;            // +0x4adc  use the temporary ModData.hmd filename
    int            m_useTemporaryHoles;           // +0x4ae0 use the temporary newholes.tga filename (GetTerrainHoles) [inferred name]
    sHMapPoint    *m_mip0Points;                  // +0x4ae4 the points of all grids at mip level 0
    int            m_numGridBufsA;                // +0x4ae8 per-grid heap buffers @grid+0x98 (stride 0x20 walk)
    int            m_numGridBufsB;                // +0x4aec per-grid heap buffers @grid+0x90

    static unsigned int s_revision;               // port: another number, never 0, for each terrain that is made. Its points stay as they are
    cTerrain2(sInitTerrain2 &init);               // 0x004c81e0
    void  InitialiseObject();                     // 0x004c84c0 (PS2 0x00306b70, vtable slot 4)
    // [inferred] InitialiseObject 0x004c89c4 and 0x004c8a87.
    int GetDimX() const { return m_dimX; }
    int GetDimZ() const { return m_dimZ; }
    sHMapPoint &GetHMapPoint(int x, int z) { return m_heightMap[z * GetDimX() + x]; }
    void  CreateGridInfo(unsigned char **weights); // 0x004c95b0 (PS2 0x00308020)
    void  CreateMipLevels();                      // 0x004ca6a0 (PS2 CreateMipLevels__9cTerrain2Fv 0x3093a0)
    void  CreateMipEdges();                       // 0x004caeb0 (PS2 CreateMipEdges__9cTerrain2Fv 0x309d70)
    void  CalcSurfaceNormal(Vector &normal, int x, int z);   // 0x004c9260 (PS2 CalcSurfaceNormal__9cTerrain2FR6Vectorii 0x307b80)
    void  ShutDownObject();                       // 0x004c8fe0 (PS2 0x307840, vtable slot 7): free all terrain resources
    void  CreateLayerAlphaTempInf(unsigned char **weights); // 0x004c9370 (PS2 0x00307cd0)
    void  ApplyOffsetHeights();                   // 0x004cbb80 (PAL 0x0030b150)
    void  FillGridPixels(struct cTGABitmap &bitmap, int grid, int value);   // 0x004cbaa0 [inferred]
    void  GetTerrainHoles();                      // 0x004cbd10 (PS2 0x0030b370)
    void  eInitEditorData();                      // 0x004f6df0 (PS2 0x306460) [TerrainEditor.cpp slice]
    void  eWriteDataToDisk(int mode);             // 0x004f6eb0 (PS2 0x306590) [TerrainEditor.cpp slice]
    // ??1 0x004c9210 + ??_G 0x0044b190 + adjustor{88} thunk 0x004cc7f0, all three from this declaration.
    virtual ~cTerrain2();
    // [inferred] The grid counts, read through accessors: cSea::CreateRequiredGrids 0x004fed90 (`add eax, -2` at 0x004ff4a0 and
    // 0x004ff5f2: the count is a value of its own) and the constructor of cOcclusionDeterminer 0x004d2cb0.
    int GetGridRows() const { return m_gridRows; }
    int GetGridCols() const { return m_gridCols; }
    sGridInfo *GetGridInfo(int a, int b);         // FUN_004ca850  (PS2 0x309610)
    void  CreateMip4Accels(cFile *file);          // 0x004c9fa0 (PS2 0x00308980)
    sGridInfo *GetHeightMapGrid(int a, int b) const;   // FUN_004cb680  (PS2 0x30A920)
    void  SetupMipDists();                        // 0x004cb470 (PS2 0x30a660) -- tail-calls the next
    void  SetupDynamicMipDists();                 // 0x004cb530 (PS2 0x30a740) [declared-only]
    sHMapPoint *GetHeightmapPoint(int a, int b) const; // FUN_004cb630 (PS2 0x30A8A0)
    // Fill `out` with the four corner Vectors of grid cell (gx, gz); returns 0 when the cell is out of
    // range or its far corner is flagged as a hole.
    int   GetCornerPoints(int gx, int gz, struct Vector *out);   // 0x004c3f40 (PS2 0x310110)
    // Non-zero when the ground blocks the line from `from` to `to`; `t` is the fraction to test up to.
    int   RayOccluded(const Vector &from, const Vector &to, float &t, Vector &hit, Vector &normal); // 0x004d6160 (PS2 0x30ffd0)
    // LR2.MAP: unused in Terrain Oclusion.cpp, so it has no body here. Return type [inferred] from RayOccluded.
    int   RayOccludedWorld(const Vector &from, const Vector &to, float &t, Vector &hit, Vector &normal);
    int   DataFileExists();                       // FUN_004cc7b0  (PS2 0x30C280)
    void  ReadTerrainData();                      // 0x004cc300 (PS2 0x0030bc30)
    void  WriteTerrainData();                     // 0x004cbf30 (PS2 WriteTerrainData__9cTerrain2Fv 0x30b6d0)
    // 0x004ca880 (PS2 GetGridVertices__9cTerrain2FP19cSourceVertexBufferiiiRiRi 0x309640)
    void  GetGridVertices(struct cSourceVertexBuffer *vb, int mip, int x, int z, int &width, int &height);
    void  GetVertexPos(int gx, int gz, unsigned short h, Vector &out); // FUN_004ca630 (PS2 0x309300)
    Vector GetPmin() const;                       // FUN_004c4140  (PS2 0x310430)  [Terrain Collision.cpp]
    Vector GetPmax() const;                       // FUN_004c41a0  (PS2 0x3104B0)  [Terrain Collision.cpp]
    int GetTerrainCoverage(const Vector &pos, float radius, int &minX, int &minZ,
                            int &maxX, int &maxZ); // PC 0x004c4d30, PAL 0x00311220
    int GetSupportPoint(const Vector &pos, Vector &support, Vector &normal); // 0x004c4200, PAL 0x00310530
    // LR2.MAP, unused (Terrain Generic.cpp, and the editor's in Terrain Editor.cpp); return types [inferred]
    void GetSurfaceProps(int x, int z, sPhysicalSurfaceProps &props);
    void eGetClosestPoint(const Vector &pos, int &x, int &z);
    void eGetHeight(int x, int z, unsigned short &height);
    void eSetHeight(int x, int z, const unsigned short &height);
    void eSetOffset(int x, int z, short offset);
    void eGetVertPosition(int x, int z, Vector &pos);
    void eSetVertPosition(int x, int z, const Vector &pos);
    void eResetOffsetFlags();
    void eCreateOcclusion();
    virtual void GetSurfacePropsAtPos(sPhysicalSurfaceProps &out, const Vector &pos, float radius);
    void GetSurfacePropsCoverage(int minX, int minZ, int maxX, int maxZ, sPhysicalSurfaceProps &out);
    // Both methods use terrain-local coordinates. The mesh builder takes grid bounds.
    void  BuildCollisionTerrain(struct scTerrain &t, const Vector &centre, float radius); // PC 0x004c4cb0, PAL 0x00311170
    void  BuildCollisionMesh(struct scTerrain &t, int minX, int minZ, int maxX, int maxZ,
                             float minHeight); // PC 0x004c4bf0, PAL 0x00311070
    int   BuildCollisionVertices(struct scTerrain &t, int minX, int minZ, int maxX, int maxZ,
                                 float minHeight); // PC 0x004c46e0, PAL 0x00310b00
    void  BuildCollisionTriangles(struct scTerrain &t, int width, int depth,
                                  float minHeight); // PC 0x004c4970, PAL 0x00310e80
};

// Build-time guard for the layout note above: the base subobject must be exactly 0x5c so dataDir keeps its
// attested +0xb4. A negative array size is the VC6-era static assert. (No total-size assert: this view is
// deliberately under-modelled -- it stops at the highest raw offset touched, 0x174, while the real object
// is 0x4af0 and MakeGameObj allocates that via a literal.)
LR2_CHECK(sizeof(cObject) + sizeof(cAtomPhysics) == 0xb4);
LR2_CHECK((unsigned)&((cTerrain2 *)0)->dataDir == 0xb4);
LR2_CHECK(sizeof(cTerrain2) >= 0x174);
LR2_CHECK(sizeof(cTerrain2) == 0x4af0);
LR2_CHECK((unsigned)&((cTerrain2 *)0)->m_grids == 0x1d0);
LR2_CHECK((unsigned)&((cTerrain2 *)0)->m_mips == 0x1f8);
LR2_CHECK((unsigned)&((cTerrain2 *)0)->m_heightMap == 0x4a78);
LR2_CHECK((unsigned)&((cTerrain2 *)0)->m_heightOffsets == 0x4a88);
LR2_CHECK((unsigned)&((cTerrain2 *)0)->m_preOffsetHeights == 0x4a8c);
LR2_CHECK((unsigned)&((cTerrain2 *)0)->m_useTemporaryName == 0x4adc);
LR2_CHECK((unsigned)&((cTerrain2 *)0)->m_debrisTexture == 0x4a58);

void SetGridMipEdges(cTerrain2 *terrain);   // 0x004ea550

#endif // LR2_TERRAIN2_H
