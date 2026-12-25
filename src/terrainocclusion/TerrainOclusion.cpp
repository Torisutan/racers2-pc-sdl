// TerrainOclusion.cpp — cOcclusionDeterminer teardown. PS2 twin Terrain Oclusion.cpp / cOcclusionDeterminer.
// Backend base.
//
// RENAMED FROM TerrainOcclusion.cpp AT t1251 — ONE `c`, BECAUSE THE ORACLE SPELLS IT THAT WAY.
// `Terrain Oclusion.cpp` occurs 133 times in docs/reference/LR2.MAP and `Terrain Occlusion` occurs
// ZERO times: the misspelling is the compiland's actual name, so the file takes it. All 23 rows here
// attest it, unanimously. Nothing moved between TUs; the one golden (0x004d34d0) keeps its path.
//
// ⚠ THIS FILE'S OWN FIRST LINE HAD SAID `Terrain Oclusion.cpp` ALL ALONG while the filename
// disagreed — the third time in three ticks that the right answer was sitting in prose beside a
// field that contradicted it.
//
// ⚠ THE DIRECTORY KEEPS `terrainocclusion` AND THE HEADER KEEPS `TerrainOcclusion.h`, deliberately:
// only the .cpp basename resolves to a compiland, six files include the header, and the goldens are
// addressed under src/terrainocclusion/goldens/. Renaming either would cost real edits to fix nothing.

#include "FloatBits.h"
#include "TerrainOcclusion.h"
#include "Point.h"
#include "Raytracing.h"   // RayTriangleIntersect 0x004f8470 (RayIntersectCell)
#include "Terrain2.h"
#include "FileRecord.h"
#include "MathsConstants.h"


// The static singleton pointer (LR2.MAP .sbss, this compiland); the dtor below clears it.
cOcclusionDeterminer *cOcclusionDeterminer::pOcclusionDeter;   // 0x0067bafc

// File-scope state, every name LR2.MAP `(object,local) found in Terrain Oclusion.cpp` -- hence `static`.
// PC addresses paired 16.12.2026 from the OG bodies: InvisibleGridCheck 0x004d4ec0 (gpTerrain, the 16-byte
// gInvisibleGrids records and their count), ExitGridCheck 0x004d3e60 (gpOccluder, gExitCluster,
// gMaxGridHeight = 2147483648.0f on a cluster change), cTerrain2::RayOccluded 0x004d6160 (stores Occluded,
// pRayPos, RayDir = to - from, the three out-pointers in argument order t/hit/normal) and ProcessTerrainCell
// 0x004d60e0 (Occluded = 1, then Normalise through pOcclusionNormal).
struct sInvisibleGrid {        // [inferred name] gInvisibleGrids element: 0x200 / 32 = 0x10 bytes
    int x;                     // +0x00  grid x (InvisibleGridCheck's first argument)
    int z;                     // +0x04  grid z
    int f8;                    // +0x08  cleared when the record is added [inferred name]
    int fc;                    // +0x0c  [unread here]
};
static cOcclusionDeterminer *gpOccluder;          // 0x0067b854
static int                   gExitCluster;        // 0x0067b85c
static cTerrain2            *gpTerrain;           // 0x0067b858
static float                 gMaxGridHeight;      // 0x0067ba70
static int                   gNumInvisibleGrids;  // 0x0067ba6c
static sInvisibleGrid        gInvisibleGrids[32]; // 0x0067b868 (0x200 B)
static const Vector         *pRayPos;             // 0x0067bae0
static Vector                RayDir;              // 0x0067baf0
static float                *pOcclusionDistance;  // 0x0067b864
static Vector               *pOcclusionNormal;    // 0x0067b848
static Vector               *pOcclusionPosition;  // 0x0067b84c
static int                   Occluded;            // 0x0067ba68

#include "Application.h"       // cApplication::GetApp -- IsEditor / DisplayStatus
#include "FMemset.h"
#include "PrimitiveBuffer.h"
#include "Renderer.h"          // gpRenderer
#include "Timing.h"            // gpTimer
#include "VertexBuffer.h"      // cSourceVertexBuffer
#include <stdlib.h>            // abs

#define MIN(a, b) (((a) < (b)) ? (a) : (b))   // [inferred], as in Fonts.cpp
#define MAX(a, b) (((a) > (b)) ? (a) : (b))

// [inferred] The same tests as in Terrain Generic.cpp and Waterfalls.cpp; the constructor expands them at 0x004d3088.
static inline float OcclusionAbs(float value)
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

static inline int SameVector(const Vector &a, const Vector &b)
{
    return OcclusionAbs(a.x - b.x) <= 0.0001f && OcclusionAbs(a.y - b.y) <= 0.0001f && OcclusionAbs(a.z - b.z) <= 0.0001f;
}

static inline int IsIdentity(const Quaternion &q)
{
    float w = q.w;
    return w == 1.0f && SameVector(Vector(0.0f, 0.0f, 0.0f), q);
}

// cOcclusionDeterminer::cOcclusionDeterminer(char*,cTerrain2&,int,int)  (OG 0x004d2cb0, 0x81b; PS2 0x0030c3f0) -- choose
// the size of the occlusion grid (at most `maxSize` cells a side), collect the terrain grids that can be hidden and join
// neighbouring ones to clusters, allocate the per-level tables, then load the stored visibility or, if `create` is set,
// work it out and save it. A grid less than two cells wide gets no tables. Parameter names [inferred].
// NEAR-OK: three of 611 instructions add base and index the other way round.
cOcclusionDeterminer::cOcclusionDeterminer(char *fileName, cTerrain2 &terrain, int maxSize, int create)
    : m_cellGroup(0), m_gridVertices(0), m_polygonVertices(0)
{
    if (!cApplication::GetApp()->IsEditor())
        pOcclusionDeter = this;
    m_terrain = &terrain;
    m_underground = 0;
    m_viewerIncrement = 5.0f;
    m_cellIncrement = 10.0f;
    const Vector &position = *terrain.m_physics->GetPosition();
    m_position = position;
    const Matrix &rotationMat = *terrain.m_physics->GetRotationMat();
    m_orientation = rotationMat;
    m_width = terrain.m_gridRows;
    m_depth = terrain.m_gridCols;
    int size = MAX(m_width, m_depth);
    if (size > maxSize) {
        int excess = size - maxSize;
        m_width -= excess;
        m_depth -= excess;
    }
    m_gridColMask = terrain.GetGridCols() - 1;
    m_gridColShift = Power2Shift(terrain.GetGridCols());
    m_levelShift = (unsigned int)(Power2Shift(terrain.GetGridRows()) - Power2Shift(m_width));

    m_visibleGrids = 0;
    m_gridCells = 0;
    m_numGridCells = 0;
    m_numVisibleGrids = 0;
    cMemorySystem *memory;
    int i;
    for (i = 0; i < terrain.m_numGrids; i++) {
        if (terrain.m_grids[i].GetKind() != 7)
            m_numGridCells++;
    }
    if (m_numGridCells > 0) {
        memory = cMemorySystem::GetMemorySys();
        m_gridCells = (sOcclusionGridCell *)memory->GetMemoryHigh((size_t)m_numGridCells * sizeof(sOcclusionGridCell), "List of invisible terrain grids");
        memory = cMemorySystem::GetMemorySys();
        m_visibleGrids = (sOcclusionLevelInfo **)memory->GetMemoryHigh((size_t)m_numGridCells * sizeof(sOcclusionLevelInfo *), "List of invisible terrain grids");
        int cell;
        int z;
        for (z = 0, cell = 0; z < terrain.m_gridCols; z++) {
            for (int x = 0; x < terrain.m_gridRows; x++) {
                if (terrain.GetGridInfo(x, z)->GetKind() != 7) {
                    m_gridCells[cell].x = x >> m_levelShift;
                    m_gridCells[cell].z = z >> m_levelShift;
                    cell++;
                }
            }
        }

        int numClusters = 0;
        for (i = 0; i < m_numGridCells; i++) {
            int j;
            for (j = 0; j < i; j++) {
                if (abs(m_gridCells[j].x - m_gridCells[i].x) < 2 && abs(m_gridCells[j].z - m_gridCells[i].z) < 2)
                    break;
            }
            m_gridCells[i].m_unknown8 = j;
            if (i == j)
                m_gridCells[i].m_cluster = numClusters++;
        }
        for (i = 0; i < m_numGridCells; i++) {
            int j = i;
            while (m_gridCells[j].m_unknown8 != j)
                j = m_gridCells[j].m_unknown8;
            m_gridCells[i].m_cluster = m_gridCells[j].m_cluster;
        }
    }

    size = MIN(m_width, m_depth);
    if (size < 2)
        return;

    m_gridsPerCell = terrain.m_gridRows / m_width;
    m_cellSizeX = (float)((terrain.m_gridSpanX - 1) * m_gridsPerCell) * terrain.m_scale.x;
    m_cellSizeZ = (float)((terrain.m_gridSpanZ - 1) * m_gridsPerCell) * terrain.m_scale.z;
    m_invCellX = 1.0f / m_cellSizeX;
    m_invCellZ = 1.0f / m_cellSizeZ;
    Matrix rotation;
    rotation = m_orientation;
    m_rotation.Transpose(rotation);
    m_transformed = !IsIdentity(m_orientation);
    m_cellOrigin.x = (float)m_width * m_cellSizeX * 0.5f;
    m_cellOrigin.y = 0.0f;
    m_cellOrigin.z = (float)m_depth * m_cellSizeZ * 0.5f;
    if (m_transformed == 1) {
        m_offset = m_cellOrigin;
    } else {
        m_offset = m_position;
        m_offset -= m_cellOrigin;
    }

    count = Power2Shift(size) + 1;
    m_numCells = m_width * m_depth + 1;
    m_visibilityBytes = 0;
    for (i = 0; i < count; i++) {
        sOcclusionLevelInfo level;
        level.m_level = (signed char)i;
        int width = m_width;
        int depth = m_depth;
        width >>= level.m_level;
        level.m_rowShift = (signed char)Power2Shift(width);
        depth >>= level.m_level;
        m_levelBytes[i] = (width * depth + 3) >> 2;
        m_visibilityBytes += m_levelBytes[i];
    }
    m_visibilityBytes *= m_numCells;
    memory = cMemorySystem::GetMemorySys();
    bufac = (sOcclusionLevelInfo *)memory->GetMemoryHigh((size_t)(m_numCells * count) * sizeof(sOcclusionLevelInfo), "Occlusion quad trees");
    memory = cMemorySystem::GetMemorySys();
    m_visibilityData = (unsigned char *)memory->GetMemoryHigh((size_t)m_visibilityBytes, "Occlusion quad tree visibility data");
    fmemset(m_visibilityData, 0, (size_t)m_visibilityBytes);
    unsigned char *states = m_visibilityData;
    sOcclusionLevelInfo *info = bufac;
    for (i = 0; i < m_numCells; i++) {
        for (int level = 0; level < count; level++) {
            int width = m_width;
            info->states = states;
            info->m_level = (signed char)level;
            info->m_rowShift = (signed char)Power2Shift(width >> info->m_level);
            states += m_levelBytes[level];
            info++;
        }
    }
    m_defaultTables = &bufac[m_width * m_depth * count];
    m_resultTables = m_defaultTables;

    int width = m_width;
    int depth = m_depth;
    m_rowShift = (unsigned int)Power2Shift(width);
    for (i = 0; i < count; i++) {
        grids[i] = (cOcclusionGridInfo *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)(width * depth) * sizeof(cOcclusionGridInfo), "Occlusion grid info");
        width >>= 1;
        depth >>= 1;
    }

    if (create == 0) {
        m_active = LoadInformation(fileName);
        if (m_active == 0) {
            SetupGridInformation(terrain);
            return;
        }
    } else {
        SetupGridInformation(terrain);
        CreateStaticInformation(terrain);
        SaveInformation(fileName);
        m_active = 1;
    }
    m_cellGroup = new cRenderGroup;
    m_cellGroup->SetVertexBuffer(gpRenderer->CreateVertexBuffer(1, 0x10, 0, 1));
    m_cellGroup->SetPrimitiveBuffer((cPrimitiveBuffer *)gpRenderer->CreatePrimitiveBuffer((ePrimitiveType)0, 0x60));
}

// cOcclusionDeterminer::~cOcclusionDeterminer()  (OG 0x004d34d0, 0xbc; PS2 __dt__20cOcclusionDeterminerFv) --
// tear down + free the render group (+0x1a0), return every live grid buffer (+0x68 array, [count-1..0]) plus the
// two unconditional buffers (+0xb8/+0xac) and two conditional buffers (+0x100/+0xf8) to the memory system, then
// clear the singleton pointer.
cOcclusionDeterminer::~cOcclusionDeterminer()
{
    cRenderGroup *rg = m_cellGroup;
    if (rg != 0) {
        ((cRenderGroup *)rg)->~cRenderGroup();
        operator delete(rg);
        m_cellGroup = 0;
    }
    for (int i = count - 1; i >= 0; i--) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(grids[i]);
    }
    cMemorySystem *m1 = cMemorySystem::GetMemorySys();
    m1->FreeMemory(m_visibilityData);
    cMemorySystem *m2 = cMemorySystem::GetMemorySys();
    m2->FreeMemory(bufac);
    if (m_visibleGrids != 0) {
        cMemorySystem *m3 = cMemorySystem::GetMemorySys();
        m3->FreeMemory(m_visibleGrids);
    }
    if (m_gridCells != 0) {
        cMemorySystem *m4 = cMemorySystem::GetMemorySys();
        m4->FreeMemory(m_gridCells);
    }
    pOcclusionDeter = 0;
}

#include <math.h>   // sqrt -- VC6's fsqrt intrinsic

// LR2.MAP names both as inlines of scShape.cpp (GetMinVector__FR6VectorRC6Vector, GetMaxVector__FR6VectorRC6Vector): lower or
// raise `a` to `b`, component by component. [inferred] that they are what SetupGridInformation 0x004d3590 expands.
static inline void GetMinVector(Vector &a, const Vector &b)
{
    if (a.x > b.x)
        a.x = b.x;
    if (a.y > b.y)
        a.y = b.y;
    if (a.z > b.z)
        a.z = b.z;
}

static inline void GetMaxVector(Vector &a, const Vector &b)
{
    if (a.x < b.x)
        a.x = b.x;
    if (a.y < b.y)
        a.y = b.y;
    if (a.z < b.z)
        a.z = b.z;
}

// cOcclusionDeterminer::SetupGridInformation(cTerrain2&)  (OG 0x004d3590, 0x4c9; PS2 0x0030cec0) -- bound
// every occlusion cell. Level 0: the box around the eight corners of each terrain grid the cell covers.
// Each higher level: the box around the 2x2 cells below it. Then every box becomes centre, half-extent
// and bounding radius.
void cOcclusionDeterminer::SetupGridInformation(cTerrain2 &terrain)
{
    int x, z, i, j, k, level;
    cOcclusionGridInfo *info = grids[0];
    for (z = 0; z < m_depth; z++) {
        for (x = 0; x < m_width; x++, info++) {
            info->m_center.x = 2147483648.0f;
            info->m_center.y = 2147483648.0f;
            info->m_center.z = 2147483648.0f;
            info->m_halfExtent.x = -2147483648.0f;
            info->m_halfExtent.y = -2147483648.0f;
            info->m_halfExtent.z = -2147483648.0f;
            for (j = 0; j < m_gridsPerCell; j++) {
                for (i = 0; i < m_gridsPerCell; i++) {
                    sGridInfo *grid = terrain.GetGridInfo(x * m_gridsPerCell + i, z * m_gridsPerCell + j);
                    for (k = 0; k < 8; k++) {
                        if (info->m_center.x > grid->corners[k].x)
                            info->m_center.x = grid->corners[k].x;
                        if (info->m_center.y > grid->corners[k].y)
                            info->m_center.y = grid->corners[k].y;
                        if (info->m_center.z > grid->corners[k].z)
                            info->m_center.z = grid->corners[k].z;
                        if (info->m_halfExtent.x < grid->corners[k].x)
                            info->m_halfExtent.x = grid->corners[k].x;
                        if (info->m_halfExtent.y < grid->corners[k].y)
                            info->m_halfExtent.y = grid->corners[k].y;
                        if (info->m_halfExtent.z < grid->corners[k].z)
                            info->m_halfExtent.z = grid->corners[k].z;
                    }
                }
            }
        }
    }

    for (level = 1; level < count; level++) {
        info = grids[level];
        for (z = 0; z < m_depth >> level; z++) {
            for (x = 0; x < m_width >> level; x++, info++) {
                info->m_center.x = 2147483648.0f;
                info->m_center.y = 2147483648.0f;
                info->m_center.z = 2147483648.0f;
                info->m_halfExtent.x = -2147483648.0f;
                info->m_halfExtent.y = -2147483648.0f;
                info->m_halfExtent.z = -2147483648.0f;
                for (j = 0; j < 2; j++) {
                    for (i = 0; i < 2; i++) {
                        cOcclusionGridInfo *child = GetGridInfo(level - 1, x * 2 + i, z * 2 + j);
                        GetMinVector(info->m_center, child->m_center);
                        GetMaxVector(info->m_halfExtent, child->m_halfExtent);
                    }
                }
            }
        }
    }

    for (level = 0; level < count; level++) {
        info = grids[level];
        for (z = 0; z < m_depth >> level; z++) {
            for (x = 0; x < m_width >> level; x++, info++) {
                Vector half = info->m_halfExtent;
                half -= info->m_center;
                Vector centre = info->m_center;
                half *= 0.5f;
                centre += half;
                info->m_center = centre;
                info->m_halfExtent = half;
                info->m_radius = half.GetLength();
            }
        }
    }
}

#include "Maths.h"   // Vector / Matrix / Quaternion -- Matrix::operator=(Quaternion),
                     // Vector::operator*=(const Matrix&) 0x004a4e00

// (cOcclusionGridInfo now lives in TerrainOcclusion.h: the class's inline GetGridInfo(level, x, z) needs it.)

// cOcclusionDeterminer::CreateStaticInformation2(cTerrain2&,int,int,int,int)  (OG 0x004d5310, 0x1dd bytes)
// Tests rays between the top corners of the two cells, first raised and then at ground level. When one
// ground ray is clear the cell is visible unless every viewing corner is behind all of its polygons.
int cOcclusionDeterminer::CreateStaticInformation2(cTerrain2 &terrain, int gx, int gz, int viewX, int viewZ)
{
    Vector viewerCorners[8];
    Vector targetCorners[8];
    cOcclusionGridInfo *viewer = &grids[0][(viewZ << m_rowShift) + viewX];
    cOcclusionGridInfo *target = &grids[0][(gz << m_rowShift) + gx];
    viewer->SetupCornersWithIncrement(viewerCorners, m_viewerIncrement);
    target->SetupCornersWithIncrement(targetCorners, m_cellIncrement);
    Vector hit;
    Vector normal;
    int polygons;
    float t;
    int from;
    for (from = 4; from < 8; from++) {
        int to;
        for (to = 4; to < 8; to++) {
            t = 1.0f;
            if (!terrain.RayOccluded(viewerCorners[from], targetCorners[to], t, hit, normal))
                break;
        }
        if (to < 8)
            break;
    }
    if (from == 8)
        return kOcclusionHidden;

    target->SetupCornersWithIncrement(targetCorners, 0.001f);
    for (from = 4; from < 8; from++) {
        for (int to = 4; to < 8; to++) {
            t = 1.0f;
            if (!terrain.RayOccluded(viewerCorners[from], targetCorners[to], t, hit, normal)) {
                GetPolygons(terrain, gx, gz, polygons);
                for (int polygon = 0; polygon < polygons; polygon++) {
                    for (int corner = 0; corner < 8; corner++) {
                        if (!IsPolygonBackFacing(polygon, viewerCorners[corner]))
                            return kOcclusionVisible;
                    }
                }
                return kOcclusionGroundHidden;
            }
        }
    }
    return kOcclusionGroundHidden;
}

// cOcclusionDeterminer::GetWorldGridCoordinates(int, int, Vector*)  (OG 0x004d5c30, 0x96; PS2
// GetWorldGridCoordinates__20cOcclusionDeterminerFiiP6Vector 0x30fa50) -- body-confirmed.
// Seed the caller buffer with one grid cell's eight local corners, then rotate each by the
// determiner's orientation quaternion (+0x34) and translate it by the world offset (+0x10..+0x18).
// NOTE the OG rebuilds the rotation matrix from the quaternion INSIDE the loop, once per corner --
// hoisting it out would be the obvious "improvement" and could never byte-match.
int cOcclusionDeterminer::GetWorldGridCoordinates(int gx, int gz, Vector *out)
{
    grids[0][(gx >> m_levelShift) + ((gz >> m_levelShift) << m_rowShift)]
        .SetupCornersWithIncrement(out, m_cellIncrement);
    int     n = 8;
    Vector *p = out;
    do {
        Matrix m;
        m = m_orientation;
        *p *= m;
        n--;
        p->x = p->x + m_position.x;
        p->y = p->y + m_position.y;
        p->z = p->z + m_position.z;
        p++;
    } while (n != 0);
    return 1;
}

// Version number at the start of an occlusion file. Name [inferred].
const int OcclusionFileVersion = 3;

static void ConvertGrids(cOcclusionGridInfo *grids, int number)
{
    static_assert(sizeof(cOcclusionGridInfo) == 0x20, "the file holds the structures as they are, all numbers of 4 bytes");
    ConvertFileInts(grids, (size_t)number * (sizeof(cOcclusionGridInfo) / 4));
}

// cOcclusionDeterminer::SaveInformation(char*)  (OG 0x004d5e50, 0xd6 bytes)
// Writes the version, the grid size, the visibility bits and every level of grid records.
void cOcclusionDeterminer::SaveInformation(char *fileName)
{
    int opened;
    cFile file(fileName, kFileWrite, &opened);
    int width = m_width;
    int depth = m_depth;
    int version = OcclusionFileVersion;
    unsigned char head[12];
    cFileWriter   headWriter(head);
    headWriter.Int(version);
    headWriter.Int(m_width);
    headWriter.Int(m_depth);
    file.Write(head, sizeof(head));
    file.Write(m_visibilityData, m_visibilityBytes);
    for (int level = 0; level < count; level++) {
        ConvertGrids(grids[level], depth * width);      // the other way round it is the same
        file.Write(grids[level], (int)((size_t)(depth * width) * sizeof(cOcclusionGridInfo)));
        ConvertGrids(grids[level], depth * width);
        width >>= 1;
        depth >>= 1;
    }
}

// cOcclusionDeterminer::LoadInformation(char*)  (OG 0x004d5f30, 0x118 bytes)
// Fails when the file is missing, has another version or was made for another grid size.
int cOcclusionDeterminer::LoadInformation(char *fileName)
{
    int opened;
    cFile file(fileName, kFileRead, &opened);
    if (opened == 0)
        return 0;
    if (ReadFileInt(file) != OcclusionFileVersion)
        return 0;
    int width = ReadFileInt(file);
    int depth = ReadFileInt(file);
    if (width != m_width || depth != m_depth)
        return 0;
    file.Read(m_visibilityData, m_visibilityBytes, 1);
    for (int level = 0; level < count; level++) {
        if (file.Read(grids[level], (int)((size_t)(depth * width) * sizeof(cOcclusionGridInfo)), 1))
            ConvertGrids(grids[level], depth * width);
        width >>= 1;
        depth >>= 1;
    }
    return 1;
}

// PC 0x004d5cd0, PS2 0x0030fb20 -- the cell's eight corners: 0 to 3 at the bottom, 4 to 7 above them.
void cOcclusionGridInfo::SetupCorners(Vector *out)
{
    Vector low(m_center.x - m_halfExtent.x, m_center.y - m_halfExtent.y, m_center.z - m_halfExtent.z);
    Vector high(m_center.x + m_halfExtent.x, m_center.y + m_halfExtent.y, m_center.z + m_halfExtent.z);
    out[2] = low;
    out[5] = high;
    out[0].x = out[4].x = out[6].x = low.x;
    out[1].x = out[3].x = out[7].x = high.x;
    out[4].y = out[6].y = out[7].y = high.y;
    out[0].y = out[1].y = out[3].y = low.y;
    out[3].z = out[6].z = out[7].z = low.z;
    out[0].z = out[1].z = out[4].z = high.z;
}

// PC 0x004d5da0, PS2 0x0030fbc0 -- the same corners with the top four raised.
void cOcclusionGridInfo::SetupCornersWithIncrement(Vector *out, float inc)
{
    Vector low(m_center.x - m_halfExtent.x, m_center.y - m_halfExtent.y, m_center.z - m_halfExtent.z);
    Vector high(m_center.x + m_halfExtent.x, m_center.y + m_halfExtent.y, m_center.z + m_halfExtent.z);
    out[0].x = out[2].x = out[4].x = out[6].x = low.x;
    out[1].x = out[3].x = out[5].x = out[7].x = high.x;
    out[4].y = out[5].y = out[6].y = out[7].y = high.y + inc;
    out[0].y = out[1].y = out[2].y = out[3].y = low.y;
    out[2].z = out[3].z = out[6].z = out[7].z = low.z;
    out[0].z = out[1].z = out[4].z = out[5].z = high.z;
}

// InvisibleGridCheck(int,int)  (OG 0x004d4ec0, 0x74 bytes; PS2 0x0030edd0) -- remember a grid cell the ray
// walk found hidden: skip cells of kind 7 and cells already listed, keep at most 32. Always reports 1 (go on).
int InvisibleGridCheck(int x, int z)
{
    sGridInfo *grid = gpTerrain->GetGridInfo(x, z);
    if (grid->GetKind() != 7 && gNumInvisibleGrids < 32) {
        for (int i = 0; i < gNumInvisibleGrids; i++) {
            if (gInvisibleGrids[i].x == x && gInvisibleGrids[i].z == z)
                return 1;
        }
        gInvisibleGrids[gNumInvisibleGrids].x = x;
        gInvisibleGrids[gNumInvisibleGrids].z = z;
        gInvisibleGrids[gNumInvisibleGrids].f8 = 0;
        gNumInvisibleGrids++;
    }
    return 1;
}


// cOcclusionDeterminer::CreateStaticInformation(cTerrain2&)  (OG 0x004d4a50, 0x465; PS2 0x0030e870) -- work out how every
// cell looks from every other one, reporting progress. Each coarser level then takes the state of the four cells below
// it, or 3 (mixed) if they differ.
void cOcclusionDeterminer::CreateStaticInformation(cTerrain2 &terrain)
{
    cApplication::GetApp()->DisplayStatus("Generating occlusion information, please wait ...");
    float start = (float)(int)gpTimer()->GetTimeInMilliSeconds();
    m_polygonVertices = new cSourceVertexBuffer(1, 0x1000, 0, 4);
    m_gridVertices = new cSourceVertexBuffer(1, 0x121, 0, 4);

    int total = m_width * m_depth;
    int x;
    int z;
    int done;
    for (z = 0, done = 0; z < m_depth; z++) {
        for (x = 0; x < m_width; x++, done++) {
            for (int gz = 0; gz < m_depth; gz++) {
                for (int gx = 0; gx < m_width; gx++)
                    CreateStaticInformation(terrain, gx, gz, x, z);
            }
            cTimer *timer = gpTimer();
            float fraction = (float)done / (float)total;
            float minutes = ((float)(int)timer->GetTimeInMilliSeconds() - start) * (1.0f / 60000.0f);
            if (minutes > 5.0f && fraction > 0.0f) {
                minutes = 1.0f / fraction * minutes;
                cApplication::GetApp()->DisplayStatus("Generating occlusion information, %0.1f%% complete, %0.0f minutes left",
                                                  (double)(fraction * 100.0f), (double)(minutes - minutes * fraction));
            } else {
                cApplication::GetApp()->DisplayStatus("Generating occlusion information, %0.1f%% complete", (double)(fraction * 100.0f));
            }
        }
    }

    for (int cell = 0; cell < m_numCells; cell++) {
        for (int level = 1; level < count; level++) {
            sOcclusionLevelInfo *info = &bufac[cell * count + level];
            sOcclusionLevelInfo *finer = info - 1;
            for (z = 0; z < m_depth >> level; z++) {
                for (x = 0; x < m_width >> level; x++) {
                    int same = 1;
                    int state = finer->GetState(x << 1, z << 1);
                    for (int dz = 0; dz < 2; dz++) {
                        for (int dx = 0; dx < 2; dx++) {
                            if (finer->GetState((x << 1) + dx, (z << 1) + dz) != state)
                                same = 0;
                        }
                    }
                    info->SetState(x, z, same == 1 ? state : 3);
                }
            }
        }
    }

    delete m_gridVertices;
    delete m_polygonVertices;
}

// cOcclusionDeterminer::CreateStaticInformation(cTerrain2&,int,int,int,int)  (OG 0x004d4f40, 0x3d0; PS2 0x0030eec0) -- how
// cell (gx, gz) looks from cell (viewX, viewZ). When it is hidden, look again from the hidden grids found on the lines
// between the two cells: if the viewer sees one of those cells and that cell sees the target, the target counts as seen.
void cOcclusionDeterminer::CreateStaticInformation(cTerrain2 &terrain, int gx, int gz, int viewX, int viewZ)
{
    sOcclusionLevelInfo *info = &bufac[(m_width * viewZ + viewX) * count];
    if (viewX == gx && viewZ == gz) {
        info->SetState(gx, gz, kOcclusionVisible);
        return;
    }

    Vector from;
    Vector to;
    from.y = 0.0f;
    to.y = 0.0f;
    gpTerrain = &terrain;
    int state = CreateStaticInformation2(terrain, gx, gz, viewX, viewZ);
    if (state != kOcclusionVisible) {
        int i;
        gNumInvisibleGrids = 0;
        for (i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                from.x = (float)((viewX + (i & 1)) << m_levelShift);
                from.z = (float)((viewZ + (j & 1)) << m_levelShift);
                to.x = (float)((gx + (i >> 1)) << m_levelShift);
                to.z = (float)((gz + (j >> 1)) << m_levelShift);
                to -= from;
                Rasterise(from.x, from.z, to.x, to.z, terrain.m_gridRows, terrain.m_gridCols, InvisibleGridCheck);
            }
        }

        int numGroups = 0;
        if (gNumInvisibleGrids > 0) {
            for (i = 0; i < gNumInvisibleGrids; i++) {
                int j;
                for (j = 0; j < i; j++) {
                    if (abs(gInvisibleGrids[j].x - gInvisibleGrids[i].x) < 2 && abs(gInvisibleGrids[j].z - gInvisibleGrids[i].z) < 2)
                        break;
                }
                if (j == i) {
                    gInvisibleGrids[i].f8 = 1;
                    numGroups++;
                }
            }
        }

        if (numGroups > 0) {
            Vector viewerCorners[8];
            Vector targetCorners[8];
            Vector hit;
            Vector normal;
            float t;
            cOcclusionGridInfo *viewer = GetGridInfo(0, viewX, viewZ);
            for (i = 0; i < gNumInvisibleGrids; i++) {
                int x = gInvisibleGrids[i].x >> m_levelShift;
                int z = gInvisibleGrids[i].z >> m_levelShift;
                cOcclusionGridInfo *target = GetGridInfo(0, x, z);
                viewer->SetupCornersWithIncrement(viewerCorners, m_viewerIncrement);
                target->SetupCornersWithIncrement(targetCorners, 0.0f);
                int first;
                for (first = 4; first < 8; first++) {
                    int second;
                    for (second = 4; second < 8; second++) {
                        t = 1.0f;
                        if (!terrain.RayOccluded(viewerCorners[first], targetCorners[second], t, hit, normal))
                            break;
                    }
                    if (second < 8)
                        break;
                }
                if (first != 8) {
                    int result = CreateStaticInformation2(terrain, gx, gz, x, z);
                    if (result == kOcclusionVisible) {
                        state = kOcclusionVisible;
                        break;
                    }
                    if (result == kOcclusionGroundHidden)
                        state = kOcclusionGroundHidden;
                }
            }
        }
    }
    info->SetState(gx, gz, state);
}

// RayIntersectCell  (OG 0x004d6050, 0x6e bytes; PC-only name from the Raytracing.h note) -- a terrain cell is
// two triangles over its four corners, (0,1,2) and (2,1,3); report whether the ray hits either. The two
// trailing out-arguments reach RayTriangleIntersect as (normal, hit): ProcessTerrainCell later Normalises
// the one it passed last, pOcclusionNormal.
static int RayIntersectCell(Vector *corners, const Vector &pos, const Vector &dir, float &t, Vector &hit,
                            Vector &normal)
{
    if (RayTriangleIntersect(pos, dir, corners[0], corners[1], corners[2], t, normal, hit))
        return 1;
    return RayTriangleIntersect(pos, dir, corners[2], corners[1], corners[3], t, normal, hit) != 0;
}

// ProcessTerrainCell(int,int)  (OG 0x004d60e0, 0x77 bytes; PS2 0x0030fec0) -- the Rasterise callback of
// RayOccluded: test the ray against one terrain cell; on a hit flag Occluded, normalise the hit normal and
// stop the walk (0), else keep walking (1).
int ProcessTerrainCell(int x, int z)
{
    Vector corners[4];
    if (gpTerrain->GetCornerPoints(x, z, corners)
        && RayIntersectCell(corners, *pRayPos, RayDir, *pOcclusionDistance, *pOcclusionPosition, *pOcclusionNormal)) {
        Occluded = 1;
        pOcclusionNormal->Normalise();
        return 0;
    }
    return 1;
}


// cOcclusionDeterminer::GetPolygons(cTerrain2&,int,int,int&)  (OG 0x004d54f0, 0x228; PS2 0x0030f520) -- gather
// the ground of level-0 cell (gx, gz): every terrain grid in the cell is read at mip 0 into m_gridVertices,
// and each of its quads is written to m_polygonVertices as four corners (x,z) (x+1,z) (x,z+1) (x+1,z+1);
// `count` receives the number of quads. IsPolygonBackFacing then reads them back four at a time.
void cOcclusionDeterminer::GetPolygons(cTerrain2 &terrain, int gx, int gz, int &numPolygons)
{
    gx <<= m_levelShift;
    gz <<= m_levelShift;
    numPolygons = 0;
    m_polygonVertices->SetVertex(0);
    for (int i = 0; i < m_gridsPerCell; i++) {
        for (int j = 0; j < m_gridsPerCell; j++) {
            int width, height;
            terrain.GetGridVertices(m_gridVertices, 0, gx + j, gz + i, width, height);
            for (int z = 0; z < height - 1; z++) {
                for (int x = 0; x < width - 1; x++) {
                    m_polygonVertices->SetVector(*m_gridVertices->GetVector(z * width + x));
                    m_polygonVertices->SetNextVertex();
                    m_polygonVertices->SetVector(*m_gridVertices->GetVector(z * width + x + 1));
                    m_polygonVertices->SetNextVertex();
                    m_polygonVertices->SetVector(*m_gridVertices->GetVector((z + 1) * width + x));
                    m_polygonVertices->SetNextVertex();
                    m_polygonVertices->SetVector(*m_gridVertices->GetVector((z + 1) * width + x + 1));
                    m_polygonVertices->SetNextVertex();
                    numPolygons++;
                }
            }
        }
    }
}

// ExitGridCheck(int,int)  (OG 0x004d3e60, 0x9c bytes; PS2 0x0030d920) -- Rasterise callback for the exit
// walk over the occlusion grid: over kind-7 terrain track the highest cell top seen and go on; otherwise
// go on only while the cell stays in the exit cluster, and reset the height when it leaves it.
int ExitGridCheck(int x, int z)
{
    int shift = (int)gpOccluder->m_levelShift;
    cTerrain2 *terrain = gpOccluder->m_terrain;
    sGridInfo *grid = terrain->GetGridInfo(x << shift, z << shift);
    if (grid->GetKind() == 7) {
        cOcclusionGridInfo *info = &gpOccluder->grids[0][(z << gpOccluder->m_rowShift) + x];
        float top = info->m_halfExtent.y + info->m_center.y;
        if (gMaxGridHeight < top)
            gMaxGridHeight = top;
    }
    else if (gpOccluder->GetGridCluster(x, z) != gExitCluster) {
        gMaxGridHeight = 2147483648.0f;
        return 0;
    }
    return 1;
}

// cOcclusionDeterminer::GetTerrainGridVisibility(int,int)  (OG 0x004d42e0, 0x23a; PS2 0x0030dfd0) -- how much of a terrain
// grid can be seen: the frustum state of its cell (4 = outside), with the stored visibility from the viewing cell, or from
// all the cells in m_visibleGrids when there is no viewing cell. A 3 in a table sends the search one level down.
// OPEN (57%): same instructions and branches as the OG but for two; the registers and stack slots differ (the OG keeps
// `state` in the first argument's slot).
int cOcclusionDeterminer::GetTerrainGridVisibility(int x, int z)
{
    int row = z >> m_levelShift;
    x >>= m_levelShift;

    int state;
    int level;
    for (level = count - 1; level >= 0; level--) {
        state = GetGridInfo(level, x >> level, row >> level)->m_state;
        if (state != 8)
            break;
    }
    if (level < 0)
        level = 0;
    if (state != 4) {
        if (m_resultTables != m_defaultTables) {
            sOcclusionLevelInfo *table = &m_resultTables[level];
            int cell = (x >> level) + ((row >> level) << table->m_rowShift);
            int visibility = (table->states[cell >> 2] >> ((cell & 3) << 1)) & 3;
            while (visibility == 3) {
                level--;
                table--;
                cell = (x >> level) + ((row >> level) << table->m_rowShift);
                visibility = (table->states[cell >> 2] >> ((cell & 3) << 1)) & 3;
            }
            return state | visibility;
        } else if (m_numVisibleGrids > 0) {
            int all = 0;
            sOcclusionLevelInfo **grid = m_visibleGrids;
            for (int i = 0; i < m_numVisibleGrids; i++, grid++) {
                int l = level;
                sOcclusionLevelInfo *table = *grid + l;
                int cell = (x >> l) + ((row >> l) << table->m_rowShift);
                int visibility = (table->states[cell >> 2] >> ((cell & 3) << 1)) & 3;
                while (visibility == 3) {
                    l--;
                    table--;
                    cell = (x >> l) + ((row >> l) << table->m_rowShift);
                    visibility = (table->states[cell >> 2] >> ((cell & 3) << 1)) & 3;
                }
                if (visibility == 0)
                    return state;
                all |= visibility;
            }
            if (all == 3)
                return state | 1;
            return state | all;
        }
    }
    return state;
}

// cOcclusionDeterminer::GetGridCluster(int,int)  (OG 0x004d3e10, 0x45 bytes).
int cOcclusionDeterminer::GetGridCluster(int x, int z)
{
    for (int i = 0; i < m_numGridCells; i++) {
        if (m_gridCells[i].x == x && m_gridCells[i].z == z)
            return m_gridCells[i].m_cluster;
    }
    return 0;
}

// cOcclusionDeterminer::SetupVisibleGridList(const Vector&)  (OG 0x004d3f00, 0x196; PS2 0x0030da40) -- rebuild
// the list of grid cells the viewer can see. For every cell that is not fully hidden (visibility bit 2),
// walk the grid from the viewer to each of the cell's four corners with ExitGridCheck, which raises
// gMaxGridHeight over the cells on the way; the cell is visible once a corner's walk peaks above the
// cell's top. Statement shape is the PS2 twin's; the PC keeps GetGridCluster out of line.
void cOcclusionDeterminer::SetupVisibleGridList(const Vector &viewer)
{
    float vx = m_invCellX * viewer.x;
    float vz = m_invCellZ * viewer.z;
    gpTerrain = m_terrain;
    gpOccluder = this;
    m_numVisibleGrids = 0;
    sOcclusionGridCell *cell = m_gridCells;
    for (int i = 0; i < m_numGridCells; i++, cell++) {
        int x = cell->x;
        int z = cell->z;
        cOcclusionGridInfo *info = &grids[0][x + (z << m_rowShift)];
        float top = info->m_halfExtent.y + info->m_center.y;
        if ((GetTerrainGridVisibility(x, z) & 4) == 0) {
            gExitCluster = GetGridCluster(x, z);
            for (int corner = 0; corner < 4; corner++) {
                gMaxGridHeight = -2147483648.0f;
                sPoint dir;   // a two-float aggregate: retail keeps both in adjacent slots and pushes them from there
                dir.x = (float)(x + (corner & 1)) - vx;
                dir.y = (float)(z + ((corner >> 1) & 1)) - vz;
                Rasterise(vx, vz, dir.x, dir.y, m_width, m_depth, ExitGridCheck);
                if (gMaxGridHeight > top)
                    break;
            }
            if (gMaxGridHeight > top)
                m_visibleGrids[m_numVisibleGrids++] = &bufac[(cell->x + cell->z * m_width) * count];
        }
    }
}

#include "FloatToInt.h"   // FloatToInt -- the approved round-to-nearest helper (the OG's fld/fistp pair)
#include "Camera.h"       // cCamera -- m_eyePos / m_eyeQuat / m_cameraPlanes (CreateViewingFrustumInformation)

// cOcclusionDeterminer::CompareGridToFrustum(cOcclusionGridInfo*)  (OG 0x004d4520, 0x165; PS2 0x0030e190) -- a cell
// against the five view planes: 4 = outside (its sphere, or all its corners behind one plane), 0 = inside, 8 = part
// of it is in view. The statics are the function's own on PS2 too (Corners$1979 ... ClipFlagsAnd$1988).
int cOcclusionDeterminer::CompareGridToFrustum(cOcclusionGridInfo *grid)
{
    if (!IsSphereInside(m_frustum, &grid->m_center, grid->m_radius))
        return 4;

    static Vector  Corners[8];                  // 0x0067ba80
    static Vector *pCorner;                     // 0x0067ba74
    static Vector *pCornerEnd = &Corners[7];    // 0x0054ab80
    static int     ClipFlags;                   // 0x0067ba78
    static int     ClipFlagsOr;                 // 0x0067bae8
    static int     ClipFlagsAnd;                // 0x0067b850
    ClipFlagsOr = 0;
    ClipFlagsAnd = -1;
    grid->SetupCorners(Corners);
    for (pCorner = Corners; pCorner <= pCornerEnd; pCorner++) {
        m_frustum.IsPointInside(pCorner, ClipFlags);
        ClipFlagsOr |= ClipFlags;
        ClipFlagsAnd &= ClipFlags;
    }
    if (ClipFlagsOr == 0)
        return 0;
    return ClipFlagsAnd ? 4 : 8;
}

// Both helpers are written out inline by the PS2 twin of CreateViewingFrustumInformation(cCamera&); the PC code keeps
// the plane block in its own register and re-reads the plane count it has just stored. Names [inferred].
static inline void SetNumPlanes(cCullingPlanes &planes, int num)
{
    planes.m_numPlanes = num;
    planes.m_normalEnd = &planes.m_normal[planes.m_numPlanes];
}

static inline void TransformPlanes(cCullingPlanes &out, const cCullingPlanes &in, const Matrix &rotation, const Vector &offset)
{
    for (int i = 0; i < out.m_numPlanes; i++) {
        Vector normal = in.m_normal[i];
        Vector point = in.m_point[i];
        normal *= rotation;
        point *= rotation;
        point += offset;
        out.m_normal[i] = normal;
        out.m_point[i] = point;
    }
}

// cOcclusionDeterminer::CreateViewingFrustumInformation(cCamera&)  (OG 0x004d46a0, 0x236; PS2 0x0030e3f0) --
// bring the camera's five view planes into the determiner's frame (rotate normals and points by the camera
// orientation times the inverse placement, then offset the points by the eye, itself moved into the frame), then
// classify every cell of the coarsest level against them, recursing one level down into the straddling ones (8).
// Statement order is the PS2 twin's; the cell cursor is the header-inline GetGridInfo(level, 0, 0).
int cOcclusionDeterminer::CreateViewingFrustumInformation(cCamera &cam)
{
    int level = count - 1;
    int nextLevel = level - 1;
    int width = m_width >> level;
    int depth = m_depth >> level;
    cOcclusionGridInfo *info = GetGridInfo(level, 0, 0);
    Vector eye = cam.m_eyePos;
    Matrix view;
    view = cam.m_eyeQuat;
    eye -= m_position;
    eye *= m_rotation;
    Matrix toFrame;
    toFrame.GetMatMul(view, m_rotation);
    SetNumPlanes(m_frustum, 5);
    TransformPlanes(m_frustum, cam.m_cameraPlanes, toFrame, eye);
    for (int z = 0; z < depth; z++) {
        for (int x = 0; x < width; x++) {
            int result = CompareGridToFrustum(info);
            if (result == 8 && nextLevel >= 0)
                CreateViewingFrustumInformation(nextLevel, x, z);
            info->m_state = result;
            info++;
        }
    }
    return 1;
}

// cOcclusionDeterminer::CreateViewingFrustumInformation(int, int, int)  (OG 0x004d48e0, 0x16f; PS2 0x0030e6b0) --
// classify the four children on `level` of cell (x, z) one level up, going down into those that are partly in view.
void cOcclusionDeterminer::CreateViewingFrustumInformation(int level, int x, int z)
{
    x <<= 1;
    z <<= 1;
    int nextLevel = level - 1;
    int x1 = x + 1;
    int z1 = z + 1;
    cOcclusionGridInfo *info = GetGridInfo(level, x, z);
    if (nextLevel >= 0) {
        int result;
        result = CompareGridToFrustum(info);
        info->m_state = result;
        if (result == 8)
            CreateViewingFrustumInformation(nextLevel, x, z);
        info++;
        result = CompareGridToFrustum(info);
        info->m_state = result;
        if (result == 8)
            CreateViewingFrustumInformation(nextLevel, x1, z);
        info += (m_width >> level) - 1;
        result = CompareGridToFrustum(info);
        info->m_state = result;
        if (result == 8)
            CreateViewingFrustumInformation(nextLevel, x, z1);
        info++;
        result = CompareGridToFrustum(info);
        info->m_state = result;
        if (result == 8)
            CreateViewingFrustumInformation(nextLevel, x1, z1);
    } else {
        info->m_state = CompareGridToFrustum(info);
        info++;
        info->m_state = CompareGridToFrustum(info);
        info += (m_width >> level) - 1;
        info->m_state = CompareGridToFrustum(info);
        info++;
        info->m_state = CompareGridToFrustum(info);
    }
}

// cOcclusionDeterminer::GetOcclusionLink(const Vector&,float,cOcclusionLink&)  (OG 0x004d40a0, 0x233; PS2
// 0x0030dc60) -- find the smallest grid cell that holds a sphere, so an object can look its visibility up.
// The point is moved into the determiner's frame, its level-0 cell found; then, level by level (x and z halve
// each time), the first cell whose box contains the sphere -- the box's top raised by m_cellIncrement --
// becomes the link: that level and the cell's two-bit slot in the level's result table. Returns 0 (link left
// at level -2) when the determiner is inactive, the point is off the grid, or no level contains it.
int cOcclusionDeterminer::GetOcclusionLink(const Vector &pos, float radius, cOcclusionLink &link)
{
    link.m_level = -2;
    link.m_shift = 0;
    link.m_index = 0;
    if (m_active != 1)
        return 0;

    Vector p = pos;
    if (m_transformed == 1) {
        p -= m_position;
        p *= m_rotation;
    }
    p -= m_offset;
    float gridX = p.x * m_invCellX - 0.5f;   // [inferred, known only from the bytes (owner OK 24.12.2026)]; gridZ too
    int x = FloatToInt(gridX);
    float gridZ = p.z * m_invCellZ - 0.5f;
    int z = FloatToInt(gridZ);
    if (x < 0 || z < 0 || x >= m_width || z >= m_depth)
        return 0;

    p.x -= m_cellOrigin.x;
    p.z -= m_cellOrigin.z;
    float minX = p.x - radius;
    float maxX = p.x + radius;
    float minZ = p.z - radius;
    float maxZ = p.z + radius;
    float maxY = p.y + radius;
    for (int level = 0; level < count; level++, x >>= 1, z >>= 1) {
        cOcclusionGridInfo *grid = GetGridInfo(level, x, z);
        Vector lo(grid->m_center.x - grid->m_halfExtent.x, grid->m_center.y - grid->m_halfExtent.y, grid->m_center.z - grid->m_halfExtent.z);
        Vector hi(grid->m_center.x + grid->m_halfExtent.x, grid->m_center.y + grid->m_halfExtent.y, grid->m_center.z + grid->m_halfExtent.z);
        if (minX >= lo.x && maxX <= hi.x && minZ >= lo.z && maxZ <= hi.z &&
            maxY >= lo.y && hi.y + m_cellIncrement >= maxY) {
            int cell = (z << bufac[level].m_rowShift) + x;
            link.m_shift = (unsigned char)((cell & 3) << 1);
            link.m_index = (short)(cell >> 2);
            link.m_level = (signed char)level;
            return 1;
        }
    }
    return 0;
}


// cOcclusionDeterminer::SetViewpoint(cCamera&)  (OG 0x004d3a60, 0x3a6; PS2 0x0030d390) -- the camera has moved. Find the
// cell it is in and, unless the camera is off the grid or above the cell, let that cell's stored visibility decide what
// is drawn. A viewer below the ground of the cell sees by the visible-grid list instead: below its box, or on the back
// of one of its triangles. Returns 1 if the stored visibility is used [inferred].
int cOcclusionDeterminer::SetViewpoint(cCamera &cam)
{
    m_numVisibleGrids = 0;
    m_resultTables = m_defaultTables;
    m_underground = 0;
    if (m_active == 0) {
        CreateViewingFrustumInformation(cam);
        return 0;
    }

    Vector p = cam.m_eyePos;
    if (m_transformed == 1) {
        p -= m_position;
        p *= m_rotation;
    }
    p -= m_offset;
    float gridX = p.x * m_invCellX - 0.5f;   // [inferred, known only from the bytes (owner OK 24.12.2026)]; gridZ too
    int x = FloatToInt(gridX);
    float gridZ = p.z * m_invCellZ - 0.5f;
    int z = FloatToInt(gridZ);
    if (x < 0 || z < 0 || x >= m_width || z >= m_depth) {
        CreateViewingFrustumInformation(cam);
        return 0;
    }
    cOcclusionGridInfo *grid = GetGridInfo(0, x, z);
    if (m_viewerIncrement + grid->m_center.y + grid->m_halfExtent.y < p.y) {
        CreateViewingFrustumInformation(cam);
        return 0;
    }

    p.x += m_offset.x;
    p.z += m_offset.z;
    if (grid->m_center.y - grid->m_halfExtent.y > p.y) {
        m_underground = 1;
    } else {
        cVertexBuffer *vertices = m_cellGroup->fc;
        cPrimitiveBuffer *primitives = m_cellGroup->f10;
        vertices->Open(0, 0, 1, 0);
        primitives->Open(0, 0, 1);
        Vector normal;
        gpRenderer->GetTerrainGeometry(*m_terrain, &normal, &cam.m_eyePos, 1, *m_cellGroup, 1);
        if (m_cellGroup->f0 > 1) {
            unsigned short *index = primitives->indexBase;
            for (int i = 0; i < m_cellGroup->f0; i++, index += 3) {
                Vector toViewer = p;
                toViewer -= *vertices->GetVector(index[0]);
                Vector edge1 = *vertices->GetVector(index[1]);
                edge1 -= *vertices->GetVector(index[0]);
                Vector edge2 = *vertices->GetVector(index[2]);
                edge2 -= *vertices->GetVector(index[0]);
                Vector cross;
                cross.CrossProduct(edge1, edge2);
                if (toViewer.Dot(cross) <= 0.0f) {
                    m_underground = 1;
                    break;
                }
            }
        } else {
            m_underground = 1;
        }
        primitives->Close(0, 1);
        vertices->Close(0);
    }
    if (m_underground == 0)
        m_resultTables = &bufac[(m_width * z + x) * count];
    CreateViewingFrustumInformation(cam);
    if (m_underground == 1) {
        SetupVisibleGridList(p);
        return 0;
    }
    return 1;
}

// cOcclusionDeterminer::IsPolygonBackFacing(int,Vector&)  (OG 0x004d5720, 0x4bc; PS2 0x0030f7f0) -- 1 if `point` is behind
// a quad of the cell (GetPolygons), tested in each of its four corners.
int cOcclusionDeterminer::IsPolygonBackFacing(int polygon, Vector &point)
{
    polygon <<= 2;
    Vector &a = *m_polygonVertices->GetVector(polygon++);
    Vector &b = *m_polygonVertices->GetVector(polygon++);
    Vector &c = *m_polygonVertices->GetVector(polygon++);
    Vector &d = *m_polygonVertices->GetVector(polygon);
    Vector edge1, edge2, origin, toPoint, normal;

    origin = a;
    edge1 = b;
    edge2 = c;
    edge1 -= origin;
    edge2 -= origin;
    toPoint = point;
    toPoint -= origin;
    normal.CrossProduct(edge2, edge1);
    if (normal.Dot(toPoint) >= 0.0f)
        return 0;

    origin = b;
    edge1 = d;
    edge2 = a;
    edge1 -= origin;
    edge2 -= origin;
    toPoint = point;
    toPoint -= origin;
    normal.CrossProduct(edge2, edge1);
    if (normal.Dot(toPoint) >= 0.0f)
        return 0;

    origin = d;
    edge1 = c;
    edge2 = b;
    edge1 -= origin;
    edge2 -= origin;
    toPoint = point;
    toPoint -= origin;
    normal.CrossProduct(edge2, edge1);
    if (normal.Dot(toPoint) >= 0.0f)
        return 0;

    origin = c;
    edge1 = a;
    edge2 = d;
    edge1 -= origin;
    edge2 -= origin;
    toPoint = point;
    toPoint -= origin;
    normal.CrossProduct(edge2, edge1);
    if (normal.Dot(toPoint) >= 0.0f)
        return 0;
    return 1;
}

// cTerrain2::RayOccluded(const Vector&,const Vector&,float&,Vector&,Vector&)  (OG 0x004d6160, 0x12e bytes;
// PS2 0x0030ffd0) -- does the terrain block the segment from -> to? Parks the ray and the three out-arguments
// in the file statics, then walks the heightmap cells under the segment with ProcessTerrainCell.
int cTerrain2::RayOccluded(const Vector &from, const Vector &to, float &t, Vector &hit, Vector &normal)
{
    Occluded = 0;
    pRayPos = &from;
    RayDir = to;
    RayDir -= from;
    pOcclusionDistance = &t;
    pOcclusionNormal = &normal;
    pOcclusionPosition = &hit;
    gpTerrain = this;
    if (RayDir.x * RayDir.x + RayDir.z * RayDir.z + RayDir.y * RayDir.y < 1e-05f)
        return 0;
    float invX = 1.0f / m_scale.x;
    float invZ = 1.0f / m_scale.z;
    float x = from.x;
    float z = from.z;
    x *= invX;
    z *= invZ;
    Rasterise(x + m_centerX, z + m_centerZ, RayDir.x * invX, RayDir.z * invZ, m_dimX, m_dimZ, ProcessTerrainCell);
    return Occluded;
}
