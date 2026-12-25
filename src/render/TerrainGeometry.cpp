// TerrainGeometry.cpp -- a part of the terrain as triangles, for shadows and the like. The same for all renderers; it stood in the
// DirectX renderer of the original (TerrainRendering.cpp).
#include "ObjectAt.h"
#include "Renderer.h"
#include "FloatToInt.h"
#include "RenderGroup.h"
#include "PrimitiveBuffer.h"
#include "VertexBuffer.h"
#include "Terrain2.h"
#include "MobilePhysics.h"

// 0x004eb9d0 (slot 63; PS2 0x0025f0d0). The part of the terrain below a set of points, as one group of triangles in the
// terrain's own space, and in `result` the terrain vertex nearest to their middle. With fullDetail the finest mip level
// is used for every grid, otherwise the level each grid is drawn at.
// OPEN: 45.3 %; the vertices of one row and the single result vertex are assembler in retail, written in C++ here.
void cRenderer::GetTerrainGeometry(cTerrain2 &terrain, Vector *result, const Vector *corners, int numCorners, cRenderGroup &group, int fullDetail)
{
    int numVertices = 0;
    int halfX = terrain.GetDimX() >> 1;
    int halfZ = terrain.GetDimZ() >> 1;
    float worldZ, offsetX, offsetZ, lift;
    const sHMapPoint *point;
    Vector low(2147483648.0f, 2147483648.0f, 2147483648.0f);
    Vector high(-2147483648.0f, -2147483648.0f, -2147483648.0f);
    Vector scale = terrain.m_scale;
    Vector corner;
    int lowX, lowZ, lastX, lastZ;

    cVertexBuffer *vertices = group.GetVertexBuffer();
    cPrimitiveBuffer *primitives = group.GetPrimitiveBuffer();
    int maxVertices = vertices->GetNumVertices();
    int vertexSize = vertices->GetVertexSize();
    group.SetNumPrimitives(0);
    group.SetNumVertices(0);
    unsigned short *firstIndex = primitives->indexBase;
    unsigned short *index = firstIndex;

    sGridInfo *grid = terrain.GetGridInfo(0, 0);
    float invSizeX = 1.0f / (grid->corners[2].x - grid->corners[0].x);
    float invSizeZ = 1.0f / (grid->corners[4].z - grid->corners[0].z);

    for (int i = 0; i < numCorners; i++) {
        corner = corners[i];
        if (terrain.m_rotated == 1) {
            corner -= *terrain.m_physics->GetPosition();
            corner *= terrain.m_invRotation;
        }
        corner -= terrain.m_origin;
        low.Min(corner);
        high.Max(corner);
    }

    // The grids below the points, and whether either end of the range lies on the terrain.
    int lowInside = 1;
    int lowGridX = FloatToInt(low.x * terrain.m_invGridSizeX - 0.5f);
    int lowGridZ = FloatToInt(low.z * terrain.m_invGridSizeZ - 0.5f);
    if (lowGridX < 0) {
        lowGridX = 0;
        lowInside = 0;
    } else if (lowGridX >= terrain.GetGridRows()) {
        lowGridX = terrain.GetGridRows() - 1;
        lowInside = 0;
    }
    if (lowGridZ < 0) {
        lowGridZ = 0;
        lowInside = 0;
    } else if (lowGridZ >= terrain.GetGridCols()) {
        lowGridZ = terrain.GetGridCols() - 1;
        lowInside = 0;
    }
    int highInside = 1;
    int highGridX = FloatToInt(high.x * terrain.m_invGridSizeX - 0.5f);
    int highGridZ = FloatToInt(high.z * terrain.m_invGridSizeZ - 0.5f);
    if (highGridX < 0) {
        highGridX = 0;
        highInside = 0;
    } else if (highGridX >= terrain.GetGridRows()) {
        highGridX = terrain.GetGridRows() - 1;
        highInside = 0;
    }
    if (highGridZ < 0) {
        highGridZ = 0;
        highInside = 0;
    } else if (highGridZ >= terrain.GetGridCols()) {
        highGridZ = terrain.GetGridCols() - 1;
        highInside = 0;
    }

    if (lowInside | highInside) {
        Vector middle = low;
        middle.x += high.x;
        middle.z += high.z;
        middle.x *= 0.5f;
        middle.z *= 0.5f;
        low.x -= terrain.m_halfSize.x;
        low.z -= terrain.m_halfSize.z;
        high.x -= terrain.m_halfSize.x;
        high.z -= terrain.m_halfSize.z;

        for (int gridZ = lowGridZ; gridZ <= highGridZ; gridZ++) {
            for (int gridX = lowGridX; gridX <= highGridX; gridX++) {
                grid = terrain.GetGridInfo(gridX, gridZ);
                int level;
                if (fullDetail == 1)
                    level = 0;
                else
                    level = grid->mipLevel;
                if (level > -1) {
                    sMapGrid *map = &grid->mip[level];
                    lastX = map->width - 1;
                    lastZ = map->height - 1;
                    lowX = FloatToInt((float)lastX * (invSizeX * (low.x - grid->corners[0].x)) - 0.5f);
                    lowZ = FloatToInt((float)lastZ * (invSizeZ * (low.z - grid->corners[0].z)) - 0.5f);
                    int highX = FloatToInt((float)lastX * (invSizeX * (high.x - grid->corners[0].x)) + 0.5f);
                    int highZ = FloatToInt((float)lastZ * (invSizeZ * (high.z - grid->corners[0].z)) + 0.5f);
                    lift = 0.01f;
                    offsetX = (float)(grid->originX - halfX);
                    offsetZ = (float)(grid->originZ - halfZ);
                    if (lowX < 0)
                        lowX = 0;
                    if (lowZ < 0)
                        lowZ = 0;
                    if (highX > lastX)
                        highX = lastX;
                    if (highZ > lastZ)
                        highZ = lastZ;

                    int columns = highX - lowX + 1;
                    int numGridVertices = columns * (highZ - lowZ + 1);
                    if (numVertices + numGridVertices <= maxVertices) {
                        Vector *vertex = vertices->GetVector(numVertices);
                        int step = 1 << level;
                        int firstMapX = lowX << level;
                        int lastMapX = highX << level;
                        vertices->SetVertex(numVertices);
                        int z;
                        for (z = lowZ; z <= highZ; z++) {
                            point = map->points + z * map->width + lowX;
                            worldZ = ((float)(z << level) + offsetZ) * scale.z;
                            int mapX = firstMapX;
                            do {
                                // Read with its sign, as retail does, although the member is unsigned.
                                vertex->y = (short)point->height * scale.y + lift;
                                vertex->x = ((float)mapX + offsetX) * scale.x;
                                vertex->z = worldZ;
                                mapX += step;
                                vertex = ObjectAt<Vector>((char *)vertex + vertexSize);
                                point++;
                            } while (mapX <= lastMapX);
                        }

                        if (grid->GetKind() != 7) {
                            for (z = lowZ; z < highZ; z++) {
                                unsigned short near0 = (unsigned short)(numVertices + (z - lowZ) * columns);
                                unsigned short far0 = (unsigned short)(near0 + columns);
                                point = map->points + (z + 1) * map->width + lowX + 1;
                                for (int x = lowX; x < highX; x++) {
                                    if (!point->topFlag) {
                                        *index++ = near0;
                                        *index++ = far0;
                                        *index++ = (unsigned short)(near0 + 1);
                                        *index++ = far0;
                                        *index++ = (unsigned short)(far0 + 1);
                                        *index++ = (unsigned short)(near0 + 1);
                                    }
                                    near0++;
                                    far0++;
                                    point++;
                                }
                            }
                        } else {
                            for (z = lowZ; z < highZ; z++) {
                                unsigned short near0 = (unsigned short)(numVertices + (z - lowZ) * columns);
                                unsigned short far0 = (unsigned short)(near0 + columns);
                                int x;
                                if (z & 1) {
                                    for (x = lowX; x < highX; x++) {
                                        *index++ = near0;
                                        *index++ = far0++;
                                        *index++ = far0;
                                        *index++ = near0++;
                                        *index++ = far0;
                                        *index++ = near0;
                                    }
                                } else {
                                    for (x = lowX; x < highX; x++) {
                                        *index++ = near0++;
                                        *index++ = far0;
                                        *index++ = near0;
                                        *index++ = far0++;
                                        *index++ = far0;
                                        *index++ = near0;
                                    }
                                }
                            }
                        }
                        numVertices += numGridVertices;
                    }
                }
            }
        }
        group.SetNumPrimitives((int)((index - firstIndex) / 3));
        group.SetNumVertices(numVertices);

        int middleGridX = FloatToInt(middle.x * terrain.m_invGridSizeX - 0.5f);
        int middleGridZ = FloatToInt(middle.z * terrain.m_invGridSizeZ - 0.5f);
        if (middleGridX < 0)
            middleGridX = 0;
        else if (middleGridX >= terrain.GetGridRows())
            middleGridX = terrain.GetGridRows() - 1;
        if (middleGridZ < 0)
            middleGridZ = 0;
        else if (middleGridZ >= terrain.GetGridCols())
            middleGridZ = terrain.GetGridCols() - 1;
        grid = terrain.GetGridInfo(middleGridX, middleGridZ);
        middle.x -= terrain.m_halfSize.x;
        middle.z -= terrain.m_halfSize.z;
        sMapGrid *map = &grid->mip[0];
        lastX = map->width - 1;
        lastZ = map->height - 1;
        lowX = FloatToInt((float)lastX * (invSizeX * (middle.x - grid->corners[0].x)));
        lowZ = FloatToInt((float)lastZ * (invSizeZ * (middle.z - grid->corners[0].z)));
        offsetX = (float)(grid->originX - halfX);
        offsetZ = (float)(grid->originZ - halfZ);
        if (lowX < 0)
            lowX = 0;
        if (lowZ < 0)
            lowZ = 0;
        if (lowX > lastX)
            lowX = lastX;
        if (lowZ > lastZ)
            lowZ = lastZ;
        point = map->points + lowZ * map->width + lowX;
        worldZ = ((float)lowZ + offsetZ) * scale.z;
        result->y = (short)point->height * scale.y + lift;
        result->x = ((float)lowX + offsetX) * scale.x;
        result->z = worldZ;
    }
}
