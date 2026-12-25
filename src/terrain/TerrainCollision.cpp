// TerrainCollision.cpp — cTerrain2 collision/query methods. PS2 twin: Terrain Collision.cpp (LR2.MAP).
// PC cluster = 0x4c3d70..~0x4c4fff (anchored: FUN_004c3f40 = cTerrain2::GetCornerPoints, reads the
// grid corners via GetHeightMapGrid/GetHeightmapPoint). Order within the class block matches PS2:
// GetCornerPoints (0x310110) -> GetPmin (0x310430) -> GetPmax (0x3104B0).
// Fields shared with cTerrain2 (see TerrainGeneric.cpp): +0x138/13c/140 axis scales,
// +0x15c/160 grid dims, +0x16c min height, +0x170 max height.

#include "Maths.h"   // Vector - spine type (was a local POD copy; the OG Vector has ctors)
#include "MathsConstants.h"
#include "FloatToInt.h"

#include "Terrain2.h"   // cTerrain2 spine (god-object split; this TU owns GetPmin/GetPmax)
#include "scFileRead.h"  // scTerrain and its embedded scMesh

#include <limits.h>
#include <math.h>
#pragma intrinsic(sqrt)

static int TerrainCollisionHollowedPoints[90]; // 0x0067a51c

// PC 0x004c46e0, PAL 0x00310b00.
int cTerrain2::BuildCollisionVertices(scTerrain &terrain, int minX, int minZ, int maxX, int maxZ,
                                      float minHeight)
{
    static signed char NullMip[4] = {0, 0, 0, 0}; // 0x0067a68c
    float highest = (float)INT_MIN;
    int *hollow = TerrainCollisionHollowedPoints;
    terrain.m_mesh.m_numVertices = (maxX - minX + 1) * (maxZ - minZ + 1);
    scVertex *vertex = terrain.m_mesh.m_vertices;
    float scaleX = m_scale.x;
    float scaleY = m_scale.y;
    float scaleZ = m_scale.z;
    int solidCount = 0;
    sGridInfo *grid = 0;
    sGridInfo *previousGrid = 0;
    sMapGrid *mip = 0;
    sMapGrid *previousMip = 0;
    for (int x = minX; x <= maxX; ++x) {
        float column = (float)x;
        for (int z = minZ; z <= maxZ; ++z) {
            if (grid && (x < grid->originX || x >= grid->originX + m_gridSpanX ||
                         z < grid->originZ || z >= grid->originZ + m_gridSpanZ)) {
                // Both builds use the X span for the last bound of the secondary grid.
                // PS2 has the last arm twice: without a previous grid, and when that grid does not hold the point either.
                if (previousGrid) {
                    if (x >= previousGrid->originX && x < previousGrid->originX + m_gridSpanX &&
                        z >= previousGrid->originZ && z < previousGrid->originZ + m_gridSpanX) {
                        sGridInfo *savedGrid = previousGrid;
                        previousGrid = grid;
                        grid = savedGrid;
                        sMapGrid *savedMip = previousMip;
                        previousMip = mip;
                        mip = savedMip;
                    } else {
                        previousGrid = grid;
                        previousMip = mip;
                        grid = 0;
                    }
                } else {
                    previousGrid = grid;
                    previousMip = mip;
                    grid = 0;
                }
            }
            if (grid == 0) {
                grid = (sGridInfo *)GetHeightMapGrid(x, z);
                mip = &grid->mip[0];
                mip->SetMipEdges(NullMip);
            }
            const sHMapPoint &point = ((const sHMapPoint *)mip->points)
                                     [(z - grid->originZ) * mip->width + x - grid->originX];
            *hollow = point.hollow;
            if (*hollow == 0)
                ++solidCount;
            Vector &position = vertex->m_a;
            Vector &normal = vertex->m_b;
            position.x = (column - m_centerX) * scaleX;
            position.y = (float)point.height * scaleY;
            position.z = ((float)z - m_centerZ) * scaleZ;
            normal.x = (float)point.normal[0] * (1.0f / 127.0f);
            normal.y = (float)point.normal[1] * (1.0f / 127.0f);
            normal.z = (float)point.normal[2] * (1.0f / 127.0f);
            if (position.y > highest)
                highest = position.y;
            ++vertex;
            ++hollow;
        }
    }
    if (minHeight > highest)
        return 0;
    return solidCount >= 3;
}

// PC 0x004c4970, PAL 0x00310e80.
void cTerrain2::BuildCollisionTriangles(scTerrain &terrain, int width, int depth, float)
{
    int rowStride = depth + 2;
    scTriangle *triangle = terrain.m_mesh.m_triangles;
    scVertex *a = terrain.m_mesh.m_vertices;
    scVertex *b = a + 1;
    scVertex *c = b + rowStride - 1;
    scVertex *d = c - 1;
    const int *hollow = TerrainCollisionHollowedPoints + rowStride;
    terrain.m_mesh.m_numTriangles = width * depth * 2;
    for (; width > 0; --width) {
        for (int z = depth; z > 0; --z) {
            if (*hollow != 0) {
                terrain.m_mesh.m_numTriangles -= 2;
            } else {
                float originX = a->m_a.x;
                float originY = a->m_a.y;
                float originZ = a->m_a.z;
                float dx = d->m_a.x - originX;
                float dy = d->m_a.y - originY;
                float dz = d->m_a.z - originZ;
                float bx = b->m_a.x - originX;
                float by = b->m_a.y - originY;
                float bz = b->m_a.z - originZ;
                float cx = c->m_a.x - originX;
                float cy = c->m_a.y - originY;
                float cz = c->m_a.z - originZ;
                triangle->v0 = a;
                triangle->v1 = b;
                triangle->v2 = c;
                float nx, ny, nz, inverseLength;
                nx = (float)(by * cz) - (float)(bz * cy);
                ny = (float)(bz * cx) - (float)(bx * cz);
                nz = (float)(bx * cy) - (float)(by * cx);
                inverseLength = 1.0f / (float)sqrt((float)(nx * nx) + (float)(ny * ny) + (float)(nz * nz));
                nx *= inverseLength;
                ny *= inverseLength;
                nz *= inverseLength;
                triangle->planeK = (float)(nx * originX) + (float)(ny * originY) + (float)(nz * originZ);
                triangle->normal.x = nx;
                triangle->normal.y = ny;
                triangle->normal.z = nz;
                ++triangle;
                triangle->v0 = a;
                triangle->v1 = c;
                triangle->v2 = d;
                nx = (float)(cy * dz) - (float)(cz * dy);
                ny = (float)(cz * dx) - (float)(cx * dz);
                nz = (float)(cx * dy) - (float)(cy * dx);
                inverseLength = 1.0f / (float)sqrt((float)(nx * nx) + (float)(ny * ny) + (float)(nz * nz));
                nx *= inverseLength;
                ny *= inverseLength;
                nz *= inverseLength;
                triangle->planeK = (float)(nx * originX) + (float)(ny * originY) + (float)(nz * originZ);
                triangle->normal.x = nx;
                triangle->normal.y = ny;
                triangle->normal.z = nz;
                ++triangle;
            }
            ++a;
            ++b;
            ++c;
            ++d;
            ++hollow;
        }
        ++a;
        ++b;
        ++c;
        ++d;
        ++hollow;
    }
}

// PC 0x004c4bf0, PAL 0x00311070.
void cTerrain2::BuildCollisionMesh(scTerrain &terrain, int minX, int minZ, int maxX, int maxZ,
                                    float minHeight)
{
    terrain.m_mesh.m_numTriangles = 0;
    terrain.m_mesh.m_numVertices = 0;

    int width = maxX - minX;
    int depth = maxZ - minZ;
    if (width * depth > 72) {
        if (width > 9) {
            width = 9;
            minX = (maxX + minX - 9) / 2;
            maxX = minX + 9;
        }
        if (depth > 8) {
            depth = 8;
            minZ = (minZ + maxZ - 8) / 2;
            maxZ = minZ + 8;
        }
    }

    if (!BuildCollisionVertices(terrain, minX, minZ, maxX, maxZ, minHeight)) {
        terrain.m_mesh.m_numVertices = 0;
        terrain.m_mesh.m_numTriangles = 0;
    } else {
        BuildCollisionTriangles(terrain, width, depth, minHeight);
    }
}

// PC 0x004c4cb0, PAL 0x00311170.
void cTerrain2::BuildCollisionTerrain(scTerrain &terrain, const Vector &centre, float radius)
{
    int minX, minZ, maxX, maxZ;
    GetTerrainCoverage(centre, radius, minX, minZ, maxX, maxZ);
    if (maxX > minX && maxZ > minZ) {
        BuildCollisionMesh(terrain, minX, minZ, maxX, maxZ, centre.y - radius);
    } else {
        terrain.m_mesh.m_numVertices = 0;
        terrain.m_mesh.m_numTriangles = 0;
    }
}

// PC 0x004c4d30.
int cTerrain2::GetTerrainCoverage(const Vector &pos, float radius, int &minX, int &minZ,
                                   int &maxX, int &maxZ)
{
    Vector centre = pos;
    float x = centre.x * m_invScale.x;
    x += m_centerX;
    float z = centre.z * m_invScale.z;
    z += m_centerZ;
    float rx = radius * m_invScale.x;
    float rz = radius * m_invScale.z;
    minX = FloatToInt(x - rx - 0.5f);
    maxX = FloatToInt(x + rx + 0.5f);
    minZ = FloatToInt(z - rz - 0.5f);
    maxZ = FloatToInt(z + rz + 0.5f);
    int outside = maxX <= 0 || maxZ <= 0;
    if (minX < 0)
        minX = 0;
    if (minZ < 0)
        minZ = 0;
    if (maxX >= m_dimX)
        maxX = m_dimX - 1;
    if (maxZ >= m_dimZ)
        maxZ = m_dimZ - 1;
    return !((minX >= m_dimX - 1 || minZ >= m_dimZ - 1) | outside);
}

// PC 0x004c4200, PAL 0x00310530.
// [inferred] fabs on the bits of the float, as the other collision files do it.
static inline float SupportFAbs(float value)
{
    int magnitude = *(int *)&value & 0x7fffffff;
    return *(float *)&magnitude;
}

// PC 0x004c4200, PAL 0x00310530.
// The support point is where the vertical line through pos meets the triangle's plane.
int cTerrain2::GetSupportPoint(const Vector &pos, Vector &support, Vector &normal)
{
    Vector local = pos;
    local -= *m_physics->GetPosition();
    local.TransposedMatMul(*m_physics->GetRotationMat());
    int x, z, maxX, maxZ;
    if (!GetTerrainCoverage(local, 0.0f, x, z, maxX, maxZ)) {
        support = local;
        normal = Vector(0.0f, 1.0f, 0.0f);
        support *= *m_physics->GetRotationMat();
        support += *m_physics->GetPosition();
        normal *= *m_physics->GetRotationMat();
        return 0;
    }

    const sHMapPoint *points[4];
    Vector corners[4];
    const sHMapPoint **point = points;
    Vector *corner = corners;
    for (int i = x; i <= x + 1; i++) {
        for (int j = z; j <= z + 1; j++) {
            *point = (const sHMapPoint *)GetHeightmapPoint(i, j);
            corner->x = ((float)i - m_centerX) * m_scale.x;
            corner->y = (float)(*point)->height * m_scale.y;
            corner->z = ((float)j - m_centerZ) * m_scale.z;
            point++;
            corner++;
        }
    }
    if (points[3]->hollow) {
        support = local;
        normal = Vector(0.0f, 1.0f, 0.0f);
        support *= *m_physics->GetRotationMat();
        support += *m_physics->GetPosition();
        normal *= *m_physics->GetRotationMat();
        return 0;
    }
    // Which of the square's two triangles pos lies in. PS2 keeps the answer in a variable, too, and tests it afterwards.
    float dx = local.x - corners[0].x;
    float dz = local.z - corners[0].z;
    int lower = 1;
    if (dx > 0.0001f && dz / dx > (corners[3].z - corners[0].z) / (corners[3].x - corners[0].x))
        lower = 0;
    if (!lower)
        corners[2] = corners[3];
    else
        corners[1] = corners[3];
    Vector a = corners[1];
    a -= corners[0];
    Vector b = corners[2];
    b -= corners[1];
    Vector plane;
    plane.CrossProduct(a, b);
    Vector up(0.0f, 1.0f, 0.0f);
    // PS2 works out both of these before the test.
    float distance = corners[0].DotProduct(plane);
    float slope = plane.DotProduct(up);
    if (SupportFAbs(slope) < 0.00001f)
        return 0;
    support = local;
    // The locals height and t are known only from the bytes (owner OK 24.12.2026).
    float height = local.DotProduct(plane);
    float t = (distance - height) / slope;
    support.AddScaled(t, up);
    plane.Normalise();
    normal = plane;
    support *= *m_physics->GetRotationMat();
    support += *m_physics->GetPosition();
    normal *= *m_physics->GetRotationMat();
    return 1;
}


// [inferred] free helper — OG FUN_004c4f30 (60B, __stdcall). Compare a 0-terminated short key
// against a candidate; on full match write the match length and return 1. No PS2 map symbol
// (inlined on PS2). Used by the surface-property table search (FUN_004c4f70).
// NEAR-MATCH FLOOR 68%/CF-100: whole-fn register-COLORING (OG key->ecx/count->esi/temp->di vs
// ours key->esi/count->edi/temp->cx) — the documented search-loop coloring floor, invariant. No golden.
extern "C" int __stdcall TerrainMatchKey(short *key, short *cand, int *outLen)
{
    int n = 0;
    while (true) {
        short k = *key;
        if (k == 0) { *outLen = n; return 1; }
        short c = *cand;
        ++cand; ++key;
        if (k != c) break;
        ++n;
    }
    return 0;
}

// cTerrain2::GetPmin() const — OG FUN_004c4140 (85B). Min corner of the terrain AABB.
Vector cTerrain2::GetPmin() const
{
    return Vector((float)(-((m_dimX + 1) / 2)) * m_scale.x,
                  (float)m_minHeight * m_scale.y,
                  (float)(-((m_dimZ + 1) / 2)) * m_scale.z);
}

// cTerrain2::GetPmax() const — OG FUN_004c41a0 (81B). Max corner of the terrain AABB.
Vector cTerrain2::GetPmax() const
{
    return Vector((float)((m_dimX + 1) / 2) * m_scale.x,
                  (float)m_maxHeight * m_scale.y,
                  (float)((m_dimZ + 1) / 2) * m_scale.z);
}

#include "Maths.h"   // Vector

// sMapGrid (the +0x90 mip sub-block) now comes from include/Terrain2.h.

// cTerrain2::GetCornerPoints(int, int, Vector*)  (OG 0x004c3f40, 0x1fa; PS2
// GetCornerPoints__9cTerrain2FiiP6Vector 0x310110) -- body-confirmed.
// Fill `out` with the four world-space corners of grid cell (gx, gz). Rejects negative or
// out-of-range cells. The height samples come either from the generic heightmap accessor, or -- when
// the cell lies inside the currently-resident mip grid returned by GetHeightMapGrid and within its
// +0x1c8/+0x1cc extents -- directly out of that grid's sample block at +0x90 (row stride +0x94
// entries of 8 bytes), after re-stitching its mip edges. X and Z come from the cell index scaled by
// the tile size (+0x138 / +0x140) about the origin (+0x164 / +0x168); Y is the raw sample scaled by
// +0x13c. Returns 0 when the far corner carries the hole flag (bit 0 of its byte 5).
int cTerrain2::GetCornerPoints(int gx, int gz, Vector *out)
{
    if (gx < 0)
        return 0;
    if (gz < 0)
        return 0;
    if (gx >= m_dimX - 1)
        return 0;
    if (gz >= m_dimZ - 1)
        return 0;
    sGridInfo *grid = (sGridInfo *)GetHeightMapGrid(gx, gz);
    if (gx - grid->originX + 1 >= m_gridSpanX || gz - grid->originZ + 1 >= m_gridSpanZ)
        grid = 0;
    float x0 = ((float)gx - m_centerX) * m_scale.x;
    float x1 = x0 + m_scale.x;
    float z0 = ((float)gz - m_centerZ) * m_scale.z;
    float z1 = z0 + m_scale.z;
    sHMapPoint *points[2][2];
    if (grid == 0) {
        points[0][0] = (sHMapPoint *)GetHeightmapPoint(gx, gz);
        points[0][1] = (sHMapPoint *)GetHeightmapPoint(gx, gz + 1);
        points[1][0] = (sHMapPoint *)GetHeightmapPoint(gx + 1, gz);
        points[1][1] = (sHMapPoint *)GetHeightmapPoint(gx + 1, gz + 1);
    } else {
        gx -= grid->originX;
        gz -= grid->originZ;
        sMapGrid *map = &grid->mip[0];
        static signed char NullMip[4] = {0, 0, 0, 0};   // 0x0067a688
        map->SetMipEdges(NullMip);
        points[0][0] = (sHMapPoint *)map->points + map->width * gz + gx;
        points[0][1] = (sHMapPoint *)map->points + map->width * (gz + 1) + gx;
        points[1][0] = (sHMapPoint *)map->points + map->width * gz + gx + 1;
        points[1][1] = (sHMapPoint *)map->points + map->width * (gz + 1) + gx + 1;
    }
    out->x = x0;
    out->z = z0;
    out->y = (float)points[0][0]->height * m_scale.y;
    out++;
    out->x = x0;
    out->z = z1;
    out->y = (float)points[0][1]->height * m_scale.y;
    out++;
    out->x = x1;
    out->z = z0;
    out->y = (float)points[1][0]->height * m_scale.y;
    out++;
    out->x = x1;
    out->z = z1;
    out->y = (float)points[1][1]->height * m_scale.y;
    out++;
    return !points[1][1]->hollow;
}
