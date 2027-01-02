// Sea.cpp - cSea and its object-registry factory.

#include "Splashes.h"
#include "ObjectAt.h"
#include "FloatBits.h"
#include <math.h>
#include "PortableMaths.h"
#include "Sea.h"
#include "SubFrame.h"
#include "MobilePhysics.h"   // cAtomPhysics::Physics30FPSRatio and Maths.h PI
#include "MathsConstants.h"


// The render group (+0x1bc) is torn down through its shared teardown helper (0x004a7cc0) before being freed.
#include "VertexBuffer.h"     // cVertexBuffer -- the +0x1c0 vertex buffer
#include "PrimitiveBuffer.h"  // cPrimitiveBuffer -- the +0x1c4 index buffer
#include "TerrainOcclusion.h"  // cOcclusionDeterminer
#include "ReverbArea.h"        // cObject::GetcObject
#include "FloatToInt.h"
#include "Terrain2.h"         // cTerrain2 (+0x248): m_physics, its cAtomPhysics base, m_occlusion
#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)
#include "Renderer.h"
#include "Textures.h"          // cMaterialProps

// cSea::InitialiseObject()  (OG 0x004fde10, 0x50b bytes; PS2 0x0036a1b0, vtable slot 4) -- choose the size of the two
// meshes, cut the sea into grids, and load the material, the textures and one buffer of each kind that the grids are
// batched into. The vertex buffer gives the colour back in its own format.
void cSea::InitialiseObject()
{
    cMaterialProps props;
    cObject::InitialiseObject();

    wavePhase = 0.0f;
    threshold2 = 2.0f;
    packedColor.Convert(initData.colour);
    packedColor.a = 255;

    isHighDetail = 1;
    plainMesh.columns = 3;
    plainMesh.rows = 3;
    if (gpRenderer->m_detailLevel <= 2) {
        waveMesh.columns = 3;
        waveMesh.rows = 3;
        isHighDetail = 0;
    } else {
        waveMesh.columns = 9;
        waveMesh.rows = 9;
    }
    plainMesh.numVertices = plainMesh.columns * plainMesh.rows;
    waveMesh.numVertices = waveMesh.columns * waveMesh.rows;
    plainMesh.numIndices = (plainMesh.columns * 2 + 1) * (plainMesh.rows - 1);
    waveMesh.numIndices = (waveMesh.columns * 2 + 1) * (waveMesh.rows - 1);
    plainMesh.step = cTextureUV(1.0f / (float)(plainMesh.columns - 1), 1.0f / (float)(plainMesh.rows - 1));
    waveMesh.step = cTextureUV(1.0f / (float)(waveMesh.columns - 1), 1.0f / (float)(waveMesh.rows - 1));
    vertexCount = 0;
    vertexCapacity = waveMesh.numVertices * 16;
    indexCount = 0;
    indexCapacity = waveMesh.numIndices * 16;
    texelStep = 1.0f / 64.0f;
    CreateRequiredGrids();

    props.props.m_colour0 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_colour10 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_colour20 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_lightColour = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_unknown40 = 0.0f;
    props.props.m_unknown44 = 0.0f;   // unset in retail (docs/BUGS.md); opaque like the water courses
    props.props.m_blendMode = 1;
    material = gpRenderer->LoadMaterial(&props, 1);
    tex1dc = tex1e0 = -1;
    tex1dc = gpRenderer->LoadTexture(initData.textureName.name, 0, -1, 1, 1);
    if (initData.secondaryTexture.name[0] != 0)
        tex1e0 = gpRenderer->LoadTexture(initData.secondaryTexture.name, 4, tex1dc, 1, 1);

    renderGroup = new cRenderGroup;
    renderGroup->SetMaterial(material);
    renderGroup->SetNumPrimitives(0);
    renderGroup->SetNumVertices(0);
    renderGroup->SetVertexBuffer(gpRenderer->CreateVertexBuffer(0xd, vertexCapacity, 1, 1));
    renderGroup->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_1, indexCapacity));
    renderGroup->m_textureBlends.Clear();
    renderGroup->m_textureBlends.AddBlend(0, tex1dc, 0, 3);
    if (tex1e0 != -1)
        renderGroup->m_textureBlends.AddBlend(4, tex1e0, 0, 3);
    renderGroup->SetFlag6(1);
    gpRenderer->FinaliseRenderGroup(*renderGroup);

    vertexBuffer = renderGroup->GetVertexBuffer();
    vertexBuffer->SetWater(tex1dc, 0, 0.0f, 0.0f);      // port
    for (int i = 0; i < gridCount; i++) {               // where the ground is low enough, and around the world
        const float x = buffer[i].pos.x, z = buffer[i].pos.z, right = x + buffer[i].size.x, front = z + buffer[i].size.z, y = initData.seaHeight;
        gLiquids.AddPiece(this, tex1dc, { Vector(x, y, z), Vector(right, y, z), Vector(right, y, front), Vector(x, y, front) });
    }
    indexBuffer = renderGroup->GetPrimitiveBuffer();
    colorOffsetInVertex = vertexBuffer->GetColourOffset() - vertexBuffer->GetVectorOffset();
    texcoordOffsetInVertex = vertexBuffer->GetTextureCoordsOffset() - vertexBuffer->GetVectorOffset();
    vertexStride = vertexBuffer->GetVertexSize();
    if (vertexBuffer->Open(0, 1, 0, 0) == 1) {
        vertexBuffer->SetVertex(0);
        vertexBuffer->SetColour(packedColor);
        packedColor = *vertexBuffer->GetColour();
        vertexBuffer->Close(0);
    }
    UpdateObject(0.0f);
}

// cSea::ShutDownObject()  (OG 0x004fe320, 0x89; PS2 ShutDownObject__4cSeaFv 0x36a6e0, vtable slot 7) -- tear
// down + free the render group (+0x1bc), unload the two sea textures (+0x1e0 then +0x1dc) and the material
// (+0x1d8), free the owned buffer (+0x1b4), then run the cObject base teardown.
void cSea::ShutDownObject()
{
    gLiquids.Remove(this);              // port
    cRenderGroup *rg = renderGroup;
    if (rg != 0) {
        rg->~cRenderGroup();
        operator delete(rg);
        renderGroup = 0;
    }
    gpRenderer->UnloadTexture(tex1e0, 1);
    gpRenderer->UnloadTexture(tex1dc, 1);
    gpRenderer->UnloadMaterial(material);
    if (buffer != 0) {
        delete[] buffer;
        buffer = 0;
    }
    cObject::ShutDownObject();
}


// cSea::UpdateObject(float), PC 0x004fe3b0 / PAL 0x0036a770.
static const float SEA_PHASE_STEP = 0.02f;       // [inferred name]

// port: from UpdateObject, so that RenderDirectly can do the same for a picture between two steps.
void cSea::MoveToPhase(float phase)
{
    sinAmp = initData.waveAmplitude * (float)Sin(phase);
    m_uvOffset.u = 0.075f * (float)Sin(phase);
    m_uvOffset.v = 0.15f * (float)Sin(phase + 1.0f);
}

int cSea::UpdateObject(float)
{
    wavePhase += SEA_PHASE_STEP * cAtomPhysics::Physics30FPSRatio;
    if (wavePhase > 2.0f * PI)
        wavePhase -= 2.0f * PI;

    MoveToPhase(wavePhase);
    return 0;
}

// cSea::cSea(sInitSea *)  (PC 0x004fdd30) -- the descriptor is built empty and then replaced by the caller's.
cSea::cSea(sInitSea *init) : cObject(9, init, 0)
{
    initData = *init;
    buffer = 0;
    m_unk1b8 = 0;
    renderGroup = 0;
    terrain = 0;
}

// cRegisterSea::MakeGameObj(int, void*), PC 0x004ff880 / PAL 0x0036c2b0.
void *cRegisterSea::MakeGameObj(int, void *initData)
{
    return new cSea((sInitSea *)initData);
}

// PC 0x004ff8b0 / PAL 0x0036c5b0. Older sea records use the terrain as their parent.
int cRegisterSea::ConvertInitDataToNewFormat(void *data, unsigned int &, int version,
                                              unsigned int)
{
    if (version < 2) {
        sInitSea *init = (sInitSea *)data;
        init->owner = init->terrainName;
        return 1;
    }
    return 0;
}

// The vertex/index buffers at +0x1c0/+0x1c4 are the real cVertexBuffer / cPrimitiveBuffer (Sea.h; pinned by
// their vtable slot use), so no interface views are needed for them.

// FlushVertexBatch's two queries are cAtomPhysics slot 6 GetRotationMat (on the terrain's m_physics,
// cObject+0x54) and slot 5 GetPosition (on the terrain's own cAtomPhysics base at +0x58), fed to
// cRenderer::SetWorldMatrix (emitted slot 12); the submit is slot 19 ProcessAndRenderGeometry.

// cSea::Render()  (OG 0x004fe440, 0x35 bytes; PS2 0x36a840, vtable slot 12) -- hand the sea's batch to the
// render context, but only once the resource block @+0x248 exists.
// The sort key is the third to last depth of the cache.
void cSea::Render()
{
    if (terrain) {
        gpRenderer->AddSorted(RENDER_TYPE_5, 0, this, (gpRenderer->sortedCache->tableSize - 3) << gpRenderer->sortedCache->field14);
    }
}

// cSea::FlushVertexBatch()  (OG 0x004fe600, 0xfa; PS2 FlushVertexBatch__4cSeaFv 0x36aac0) --
// body-confirmed. If any indices were queued (+0x21c > 0): unlock both buffers, stamp the
// primitive block at +0x1bc with the vertex count (+0x214) and the triangle count (indices - 3),
// set the world matrix from the terrain (its physics body's rotation + its own position; 07.12.2026, was
// misread as a material/texture pair) and submit the block, then re-lock both buffers. Either way the
// counters are reset and the vertex-buffer write cursor (+0x25c) and index-buffer state (+0x244)
// are re-cached.
void cSea::FlushVertexBatch()
{
    if (indexCount > 0) {
        indexBuffer->Close(1, 0);
        vertexBuffer->Close(1);
        renderGroup->SetNumVertices(vertexCount);
        renderGroup->SetNumPrimitives(indexCount - 3);
        const Matrix *rot = terrain->m_physics->GetRotationMat();
        gpRenderer->SetWorldMatrix(rot, terrain->GetPosition());
        gpRenderer->ProcessAndRenderGeometry(*renderGroup);
        vertexBuffer->Open(0, 0, 1, 0);
        indexBuffer->Open(0, 0, 1);
    }
    vertexCount = 0;
    indexCount = 0;
    vertexWriteCursor = vertexBuffer->GetVertexOffset(0) + vertexBuffer->GetVectorOffset();
    idxWriteCursor = indexBuffer->indexBase;
}

// cSea::RenderDirectly(void*)  (OG 0x004fe480, 0x17b; PS2 0x0036a890) -- open the vertex and index buffers, write every
// sea grid that the terrain's occlusion determiner does not hide (its four corner cells all hidden), and flush.
void cSea::RenderDirectly(void *)
{
    // port: the sea between two steps; put back below
    const float height = sinAmp;
    const cTextureUV uvOffset = m_uvOffset;
    if (gSubFrame != 0.0f)
        MoveToPhase(InSubFrame(wavePhase, SEA_PHASE_STEP * cAtomPhysics::Physics30FPSRatio));

    cOcclusionDeterminer *det = terrain->m_occlusion;

    vertexCount = 0;
    indexCount = 0;
    vertexBuffer->SetDirectAccess(1);
    indexBuffer->SetDirectAccess(1);
    vertexBuffer->Open(0, 0, 1, 0);
    indexBuffer->Open(0, 0, 1);
    vertexWriteCursor = vertexBuffer->GetVertexOffset(0) + vertexBuffer->GetVectorOffset();
    idxWriteCursor = indexBuffer->indexBase;

    if (det != 0) {
        cSeaGrid *g = buffer;
        for (int i = 0; i < gridCount; i++, g++) {
            int visible = 1;
            int vis = -1;
            if (g->flags & 0x20) {
                for (int j = 0; j < 4; j++)
                    vis &= det->GetTerrainGridVisibility(g->gx + (j & 1), g->gz + (j >> 1));
                if (vis & 6)
                    visible = 0;
            }
            if (visible)
                RenderGrid(g);
        }
    } else {
        int i;
        cSeaGrid *g;
        for (i = 0, g = buffer; i < gridCount; i++, g++)
            RenderGrid(g);
    }

    FlushVertexBatch();
    indexBuffer->Close(1, 0);
    vertexBuffer->Close(1);
    indexBuffer->SetDirectAccess(0);
    vertexBuffer->SetDirectAccess(0);
    sinAmp = height;
    m_uvOffset = uvOffset;
}

// cSea::RenderGrid(cSeaGrid*)  (OG 0x004fe700, 0x688 bytes; PS2 0x0036ac20) -- write one grid into the open batch, flushing
// it first if the grid does not fit. The opacity of a vertex follows the depth of the water over the terrain, is full, or
// (type 2) fades between the grid's corners. Then the strip, joined to the one before it, running back and forth.
void cSea::RenderGrid(cSeaGrid *g)
{
    int type = g->type;
    sSeaMesh *mesh;
    if (type == 0)
        mesh = &waveMesh;
    else
        mesh = &plainMesh;
    if (vertexCount + mesh->numVertices > vertexCapacity)
        FlushVertexBatch();
    else if (indexCount + mesh->numIndices + 2 > indexCapacity)
        FlushVertexBatch();

    int columns = mesh->columns;
    int numIndices = mesh->numIndices;
    int numVertices = mesh->numVertices;
    Vector pos;
    pos.y = initData.seaHeight + sinAmp;
    pos.z = g->pos.z;
    Vector step;
    step.x = g->size.x * mesh->step.u;
    step.y = g->size.z * mesh->step.v;
    cTextureUV start = g->uv;
    cTextureUV uv;
    start.u += m_uvOffset.u;
    uv.v = start.v + m_uvOffset.v;
    cTextureUV uvStep;
    uvStep.u = step.x * texelStep;
    uvStep.v = step.y * texelStep;
    if (type < 2) {
        if (g->flags & 0x10) {
            int gx = g->gx;
            int gz = g->gz;
            int halfColumns = columns >> 1;
            int halfRows = mesh->rows >> 1;
            int stride = terrain->GetGridInfo(0, 0)->mip[2].width;
            for (int k = 0; k < 2; k++) {
                sHMapPoint *heights[2];
                sMapGrid *grid = &terrain->GetGridInfo(gx, gz + k)->mip[2];
                heights[0] = grid->points;
                grid = &terrain->GetGridInfo(gx + 1, gz + k)->mip[2];
                heights[1] = grid->points;
                int offset = 0;
                for (int row = halfRows; row > 0; row--) {
                    pos.x = g->pos.x;
                    uv.u = start.u;
                    for (int j = 0; j < 2; j++, halfColumns++) {
                        sHMapPoint *height = heights[j] + offset;
                        for (int column = halfColumns; column > 0; column--, height++) {
                            float depth = pos.y - f_228 * height->height;
                            if (HasSignBit(depth))
                                packedColor.a = 0x40;
                            else if (depth > threshold2)
                                packedColor.a = 0xff;
                            else
                                packedColor.a = (unsigned char)(FloatToInt(depth * 95.0f) + 0x40);
                            *ObjectAt<Vector>(vertexWriteCursor) = pos;
                            *(cBGRA *)(vertexWriteCursor + colorOffsetInVertex) = packedColor;
                            *ObjectAt<cTextureUV>(vertexWriteCursor + texcoordOffsetInVertex) = uv;
                            vertexWriteCursor += vertexStride;
                            pos.x += step.x;
                            uv.u += uvStep.u;
                        }
                    }
                    halfColumns -= 2;
                    pos.z += step.y;
                    uv.v += uvStep.v;
                    offset += stride;
                }
                halfRows++;
            }
        } else {
            packedColor.a = 0xff;
            for (int row = mesh->rows; row > 0; row--) {
                pos.x = g->pos.x;
                uv.u = start.u;
                for (int column = columns; column > 0; column--) {
                    *ObjectAt<Vector>(vertexWriteCursor) = pos;
                    *(cBGRA *)(vertexWriteCursor + colorOffsetInVertex) = packedColor;
                    *ObjectAt<cTextureUV>(vertexWriteCursor + texcoordOffsetInVertex) = uv;
                    vertexWriteCursor += vertexStride;
                    pos.x += step.x;
                    uv.u += uvStep.u;
                }
                pos.z += step.y;
                uv.v += uvStep.v;
            }
        }
    } else {
        int left = g->alpha[0] << 16;
        int right = g->alpha[1] << 16;
        int leftStep = FloatToInt(mesh->step.v * (float)((g->alpha[2] - g->alpha[0]) * 65536));
        int rightStep = FloatToInt(mesh->step.v * (float)((g->alpha[3] - g->alpha[1]) * 65536));
        for (int row = mesh->rows; row > 0; row--) {
            pos.x = g->pos.x;
            uv.u = start.u;
            int alpha = left;
            int alphaStep = FloatToInt(mesh->step.u * (float)(right - left));
            for (int column = columns; column > 0; column--) {
                packedColor.a = (unsigned char)(alpha >> 16);
                *ObjectAt<Vector>(vertexWriteCursor) = pos;
                *(cBGRA *)(vertexWriteCursor + colorOffsetInVertex) = packedColor;
                *ObjectAt<cTextureUV>(vertexWriteCursor + texcoordOffsetInVertex) = uv;
                alpha += alphaStep;
                vertexWriteCursor += vertexStride;
                pos.x += step.x;
                uv.u += uvStep.u;
            }
            pos.z += step.y;
            left += leftStep;
            right += rightStep;
            uv.v += uvStep.v;
        }
    }

    unsigned short upper = (unsigned short)vertexCount;
    unsigned short lower = (unsigned short)(upper + columns);
    if (indexCount != 0) {
        *idxWriteCursor = idxWriteCursor[-1];
        idxWriteCursor++;
        *idxWriteCursor++ = upper;
        numIndices += 2;
    }
    for (int strip = (mesh->rows - 1) >> 1; strip > 0; strip--) {
        int i;
        for (i = 0; i < columns; i++) {
            *idxWriteCursor++ = upper++;
            *idxWriteCursor++ = lower++;
        }
        *idxWriteCursor = idxWriteCursor[-1];
        idxWriteCursor++;
        unsigned short backLower = (unsigned short)(lower - 1);
        unsigned short backUpper = (unsigned short)(backLower + columns);
        for (i = 0; i < columns; i++) {
            *idxWriteCursor++ = backLower--;
            *idxWriteCursor++ = backUpper--;
        }
        *idxWriteCursor = idxWriteCursor[-1];
        idxWriteCursor++;
        upper = (unsigned short)(backUpper + 1);
        lower = (unsigned short)(upper + columns);
    }
    vertexCount += numVertices;
    indexCount += numIndices;
}

// cSea::CreateRequiredGrids()  (OG 0x004fed90, 0xaa4 bytes; PS2 0x0036b670) -- find the 2 x 2 blocks of terrain grids that
// reach below the highest wave and put a sea grid on each; then two rings of plain grids around the terrain, and a border
// that fades out at the horizon with its four corners. Last, the texture position of every grid.
void cSea::CreateRequiredGrids()
{
    float lowest = initData.seaHeight - initData.waveAmplitude;
    float highest = initData.waveAmplitude + initData.seaHeight;
    gridCount = numTerrainGrids = numBorderGrids = numFadeGrids = 0;
    if (initData.terrainName.d[0] == 0)
        return;
    terrain = (cTerrain2 *)cObject::GetcObject(initData.terrainName, 1, 0);
    if (terrain == 0)
        return;

    int columns = terrain->GetGridRows() >> 1;
    int rows = terrain->GetGridCols() >> 1;
    int *cells = (int *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(rows * columns * 4), "Sea level testing");
    cOcclusionDeterminer *determiner = terrain->m_occlusion;
    float worldHighest = highest + terrain->GetPosition()->y;
    f_228 = terrain->m_scale.y;

    sGridInfo *info;
    int i, j, k;
    for (i = 0; i < terrain->GetGridCols(); i += 2) {
        for (j = 0; j < terrain->GetGridRows(); j += 2) {
            int below = 0;
            for (k = 0; k < 2; k++) {
                for (int l = 0; l < 2; l++) {
                    info = terrain->GetGridInfo(j + l, i + k);
                    for (int m = 0; m < 8; m++) {
                        if (info->corners[m].y < highest) {
                            below = 1;
                            break;
                        }
                    }
                    if (below)
                        break;
                }
                if (below)
                    break;
            }
            if (below)
                cells[numTerrainGrids++] = (i << 16) | j;
        }
    }

    rows += 4;
    numBorderGrids += columns * 4;
    numBorderGrids += rows * 4;
    numFadeGrids += (columns + 4) * 2;
    numFadeGrids += rows * 2;
    numFadeGrids += 4;
    gridCount += numTerrainGrids;
    gridCount += numBorderGrids;
    gridCount += numFadeGrids;
    buffer = new cSeaGrid[(size_t)gridCount];

    cSeaGrid *g = buffer;
    sSeaPoint size;
    info = terrain->GetGridInfo(0, 0);   // all are the same size; the port: unset in retail for a sea without grids
    size = sSeaPoint(info->corners[6].x, info->corners[6].z);
    size -= sSeaPoint(info->corners[0].x, info->corners[0].z);
    size *= 2.0f;
    for (i = 0; i < numTerrainGrids; i++) {
        int x = cells[i] & 0xffff;
        int z = cells[i] >> 16;
        info = terrain->GetGridInfo(x, z);
        g->pos = sSeaPoint(info->corners[0].x, info->corners[0].z);
        g->size = size;
        for (j = 0; j < 4; j++) {
            if (lowest - terrain->GetGridInfo(x + (j & 1), z + (j >> 1))->corners[1].y < threshold2)
                break;
        }
        g->flags = j < 4 && isHighDetail == 1 ? 0x10 : 0;
        if (determiner) {
            float top = -2147483648.0f;
            static Vector GridVectors[8];   // 0x006f9a58
            for (j = 0; j < 4; j++) {
                determiner->GetWorldGridCoordinates(x + (j & 1), z + (j >> 1), GridVectors);
                for (k = 0; k < 8; k++) {
                    if (top < GridVectors[k].y)
                        top = GridVectors[k].y;
                }
            }
            if (worldHighest < top)
                g->flags |= 0x20;
        }
        g->gx = (signed char)x;
        g->gz = (signed char)z;
        g->type = 0;
        g++;
    }
    cMemorySystem::GetMemorySys()->FreeMemory(cells);

    columns = terrain->GetGridRows() >> 1;
    rows = terrain->GetGridCols() >> 1;
    sSeaPoint start, pos;

    info = terrain->GetGridInfo(0, 0);
    start = sSeaPoint(info->corners[0].x, info->corners[0].z);
    start.z -= size.z;
    pos.z = start.z;
    for (i = 0; i < 2; i++) {
        pos.x = start.x;
        for (j = 0; j < columns; j++) {
            g->pos = pos;
            g->size = size;
            g->gx = -1;
            g->type = 1;
            g->flags = 3;
            pos.x += size.x;
            g++;
        }
        pos.z -= size.z;
    }

    info = terrain->GetGridInfo(0, (rows - 1) * 2);
    start = sSeaPoint(info->corners[0].x, info->corners[0].z);
    start.z += size.z;
    pos.z = start.z;
    for (i = 0; i < 2; i++) {
        pos.x = start.x;
        for (j = 0; j < columns; j++) {
            g->pos = pos;
            g->size = size;
            g->gx = -1;
            g->type = 1;
            g->flags = 0xc;
            pos.x += size.x;
            g++;
        }
        pos.z += size.z;
    }

    rows += 4;
    info = terrain->GetGridInfo(0, 0);
    start = sSeaPoint(info->corners[0].x, info->corners[0].z);
    start.x -= size.x;
    start.z = start.z - size.z - size.z;
    pos.x = start.x;
    for (i = 0; i < 2; i++) {
        pos.z = start.z;
        for (j = 0; j < rows; j++) {
            g->pos = pos;
            g->size = size;
            g->gx = -1;
            g->type = 1;
            g->flags = 5;
            pos.z += size.z;
            g++;
        }
        pos.x -= size.x;
    }

    info = terrain->GetGridInfo((columns - 1) * 2, 0);
    start = sSeaPoint(info->corners[0].x, info->corners[0].z);
    start.x += size.x;
    start.z = start.z - size.z - size.z;
    pos.x = start.x;
    for (i = 0; i < 2; i++) {
        pos.z = start.z;
        for (j = 0; j < rows; j++) {
            g->pos = pos;
            g->size = size;
            g->gx = -1;
            g->type = 1;
            g->flags = 0xa;
            pos.z += size.z;
            g++;
        }
        pos.x += size.x;
    }

    columns += 4;
    info = terrain->GetGridInfo(0, 0);
    start = sSeaPoint(info->corners[0].x, info->corners[0].z);
    start.x -= size.x * 2.0f;
    // UNPROVEN: the two steps instead of one expression; PS2 fits both. 0x004fed90 needs them with the grid accessors.
    start.z -= size.z * 2.0f;
    start.z -= initData.outerGridWidth;
    sSeaPoint nearLeft = start;
    nearLeft.x -= initData.outerGridWidth;
    for (i = 0; i < columns; i++) {
        g->pos = start;
        g->size = sSeaPoint(size.x, initData.outerGridWidth);
        g->gx = -1;
        g->type = 2;
        g->flags = 0x13;
        g->alpha[0] = 0;
        g->alpha[1] = 0;
        g->alpha[2] = 255;
        g->alpha[3] = 255;
        start.x += size.x;
        g++;
    }
    sSeaPoint nearRight = start;

    info = terrain->GetGridInfo(0, terrain->GetGridCols() - 2);
    start = sSeaPoint(info->corners[0].x, info->corners[0].z);
    start.x -= size.x * 2.0f;
    start.z += size.z * 3.0f;
    sSeaPoint farLeft = start;
    farLeft.x -= initData.outerGridWidth;
    for (i = 0; i < columns; i++) {
        g->pos = start;
        g->size = sSeaPoint(size.x, initData.outerGridWidth);
        g->gx = -1;
        g->type = 2;
        g->flags = 0x1c;
        g->alpha[0] = 255;
        g->alpha[1] = 255;
        g->alpha[2] = 0;
        g->alpha[3] = 0;
        start.x += size.x;
        g++;
    }
    sSeaPoint farRight = start;

    info = terrain->GetGridInfo(0, 0);
    start = sSeaPoint(info->corners[0].x, info->corners[0].z);
    start.x -= size.x * 2.0f;
    start.x -= initData.outerGridWidth;
    start.z -= size.z * 2.0f;
    for (i = 0; i < rows; i++) {
        g->pos = start;
        g->size = sSeaPoint(initData.outerGridWidth, size.z);
        g->gx = -1;
        g->type = 2;
        g->flags = 0x15;
        g->alpha[0] = 0;
        g->alpha[1] = 255;
        g->alpha[2] = 0;
        g->alpha[3] = 255;
        start.z += size.z;
        g++;
    }

    info = terrain->GetGridInfo(terrain->GetGridRows() - 2, 0);
    start = sSeaPoint(info->corners[0].x, info->corners[0].z);
    start.x += size.x * 3.0f;
    start.z -= size.z * 2.0f;
    for (i = 0; i < rows; i++) {
        g->pos = start;
        g->size = sSeaPoint(initData.outerGridWidth, size.z);
        g->gx = -1;
        g->type = 2;
        g->flags = 0x1a;
        g->alpha[0] = 255;
        g->alpha[1] = 0;
        g->alpha[2] = 255;
        g->alpha[3] = 0;
        start.z += size.z;
        g++;
    }

    g->pos = nearLeft;
    g->size = sSeaPoint(initData.outerGridWidth, initData.outerGridWidth);
    g->gx = -1;
    g->type = 2;
    g->flags = 0x10;
    g->alpha[0] = 0;
    g->alpha[1] = 0;
    g->alpha[2] = 0;
    g->alpha[3] = 255;
    g++;

    g->pos = nearRight;
    g->size = sSeaPoint(initData.outerGridWidth, initData.outerGridWidth);
    g->gx = -1;
    g->type = 2;
    g->flags = 0x10;
    g->alpha[0] = 0;
    g->alpha[1] = 0;
    g->alpha[2] = 255;
    g->alpha[3] = 0;
    g++;

    g->pos = farLeft;
    g->size = sSeaPoint(initData.outerGridWidth, initData.outerGridWidth);
    g->gx = -1;
    g->type = 2;
    g->flags = 0x10;
    g->alpha[0] = 0;
    g->alpha[1] = 255;
    g->alpha[2] = 0;
    g->alpha[3] = 0;
    g++;

    g->pos = farRight;
    g->size = sSeaPoint(initData.outerGridWidth, initData.outerGridWidth);
    g->gx = -1;
    g->type = 2;
    g->flags = 0x10;
    g->alpha[0] = 255;
    g->alpha[1] = 0;
    g->alpha[2] = 0;
    g->alpha[3] = 0;

    g = buffer;
    for (i = 0; i < gridCount; i++, g++) {
        short u = (short)FloatToInt(65536.0f * texelStep * g->pos.x);
        short v = (short)FloatToInt(65536.0f * texelStep * g->pos.z);
        g->uv.u = u * (1.0f / 65536.0f);
        g->uv.v = v * (1.0f / 65536.0f);
    }
}

// cRegisterSea::cRegisterSea()  (OG 0x004ff860, 0x1a bytes; `ret` at 0x004ff879, then SIX `90` before
// MakeGameObj at 0x004ff880). ORACLE: LR2.MAP lists gRegisterSea and pRegisterSea in `Sea.cpp`, this TU.
//
// The fifth instance of the 0x1a registration idiom (cRegisterMiniFig 0x0043c590, cRegisterFlare
// 0x0043c5e0, cRegisterFlareCircle 0x0043c730, cRegisterSkeleton 0x004c2d70, cRegisterSpinner
// 0x004d7840): run the cClassRegistration base ctor with the registry name, then overwrite the base
// vtable with this class's own.
//
// The pushed literal is at 0x0054b9c4 and READS "cSea".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// Corroboration that this is the right class, independent of the codegen: MakeGameObj immediately after
// pushes 0x260, the cSea object size this header already records.

inline cRegisterSea::cRegisterSea()
    : cClassRegistration("cSea")
{
}

cRegisterSea gRegisterSea;   // 0x006f9ac0
cClassRegistration *pRegisterSea = &gRegisterSea;   // 0x0054b9ac

