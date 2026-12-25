// Terrain drawing of the PC renderer (file name [inferred]). Its .obj is 0x004ea530..0x004ec3c1: opened by its start-up
// code after AVIVideoFile.cpp, closed by the start-up code of DInputMouse.cpp at 0x004ec3d0. In between lie the terrain
// functions of the renderer.
#include "Textures.h"
#include "PS2Renderer.h"
#include "FloatToInt.h"
#include "MathsConstants.h"
#include "Terrain2.h"
#include "Application.h"
#include "Camera.h"
#include "ActiveLights.h"
#include "TerrainOcclusion.h"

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
                signed char edges[4];
                *(int *)edges = 0;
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

// [inferred] What the terrain vertices are made with, set by RenderTerrain.
struct sTerrainFactors {
    float x, y, z, w;
    void Set(float newX, float newY, float newZ, float newW) { x = newX; y = newY; z = newZ; w = newW; }   // [inferred]
};
static sTerrainFactors s_terrainScale;     // 0x006e4518
static sTerrainFactors s_terrainUvScale;   // 0x006e4528
static sTerrainFactors s_normalScale;      // 0x006e4538
static float s_originX;                    // 0x006e4548
static float s_originZ;                    // 0x006e454c
// 0x0054b07c. The weight of a further layer as a grey.
static DWord s_layerColours[16] = {
    0xff000000, 0xff101010, 0xff202020, 0xff303030, 0xff404040, 0xff505050, 0xff606060, 0xff707070,
    0xff808080, 0xff909090, 0xffa0a0a0, 0xffb0b0b0, 0xffc0c0c0, 0xffd0d0d0, 0xffe0e0e0, 0xfff0f0f0
};
// 0x0054b0bc. The first layer weight as a grey.
static DWord s_layerGreys[16] = {
    0xff000000, 0xff101010, 0xff202020, 0xff303030, 0xff404040, 0xff505050, 0xff606060, 0xff707070,
    0xff808080, 0xff909090, 0xffa0a0a0, 0xffb0b0b0, 0xffc0c0c0, 0xffd0d0d0, 0xffe0e0e0, 0xfff0f0f0
};

// [inferred] The weight of a layer out of a point, as a grey level or as an alpha value.
static inline void SetLayerColour(sTerrainVertex *vertex, const sHMapPoint *point, int shift)
{
    __asm {
        mov  edx, point
        mov  ecx, shift
        mov  ax, word ptr [edx + 6]
        mov  edx, vertex
        shr  eax, cl
        and  eax, 15
        mov  eax, s_layerColours[eax * 4]
        mov  dword ptr [edx + 0x18], eax
    }
}
static inline void SetLayerAlpha(sTerrainScreenVertex *vertex, const sHMapPoint *point, int shift)
{
    __asm {
        mov  edx, point
        mov  ecx, shift
        mov  ax, word ptr [edx + 6]
        mov  edx, vertex
        shr  eax, cl
        shl  eax, 4
        mov  byte ptr [edx + 0x13], al
    }
}

// cPS2Renderer::RenderTerrain(cTerrain2 *)  (OG 0x004ea690, 0xe9d; PS2 0x0025c0a0 and RenderTerrainNewMethod 0x0025c850)
// Three pieces are assembler in retail too (tools/user_rulings.py, render-terrain-asm): the depth of a grid and the layer
// weight as a grey level and as an alpha value. Still open: the order of the locals in front of the second loop.
void cPS2Renderer::RenderTerrain(cTerrain2 *terrain)
{
    int i;
    cActiveLights lights;
    sColour oldAmbient = ambientColour;
    sColour ambient(terrain->m_shade.f04.r * (1.0f / 255.0f), terrain->m_shade.f04.g * (1.0f / 255.0f), terrain->m_shade.f04.b * (1.0f / 255.0f), 1.0f);

    const Vector *position = terrain->m_physics->GetPosition();
    const Matrix *rotation = terrain->m_physics->GetRotationMat();
    SetWorldMatrix(rotation, position);
    CalculateMatrices();
    ApplyMaterial(field_c7ed8);
    SetAmbientColour(ambient);
    SetZBuffer(1);
    SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, 1);
    SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, 1);
    SetRenderState(D3DRS_COLORVERTEX, 1);
    SetStreamSource(terrainVB0, sizeof(sTerrainVertex), 0x152);
    GetDevice()->SetIndices((IDirect3DIndexBuffer8 *)field_c7ee8->GetHardwareBuffer(), 0);
    PrepareMovieTexture(-1);
    for (i = 0; i < 8; i++) {
        SetTextureStageState(i, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
        SetTextureStageState(i, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
    }
    const Vector *eye = gCurrentCamera->GetPosition();
    SetupLights(eye, 1000.0f, 0, lights);
    if (!UsingHardwareTransformation()) {
        float brightness = GetDirectionalBrightness();
        sColour colour(1.0f, 1.0f, 1.0f, 1.0f);
        cMaterial *material = GetMaterial(field_c7ed8);
        if (brightness > 1.0f)
            colour *= brightness;
        material->props.m_colour10 = colour;
    }

    s_terrainScale.Set(terrain->m_scale.x, terrain->m_scale.y, terrain->m_scale.z, 0.0f);
    int width = terrain->m_gridSpanX;
    int depth = terrain->m_gridSpanZ;
    s_terrainUvScale.Set(1.0f / (width - 1), 1.0f / (depth - 1), 0.0f, 0.0f);
    s_terrainUvScale.x *= terrain->m_textureArea.x1 - terrain->m_textureArea.x0;
    s_terrainUvScale.y *= terrain->m_textureArea.y1 - terrain->m_textureArea.y0;
    s_normalScale.Set(1.0f / 127.0f, 1.0f / 127.0f, 1.0f / 127.0f, 0.0f);

    int numDrawn = 0;
    int bias = 0;
    int numIndices = field_c7ee8->GetNumIndices();
    sGridInfo *grid = terrain->m_grids;
    int maxLevel = terrain->m_maxMipLevels - 1;
    float *maxDist = &terrain->m_mipDists[maxLevel - 1];
    cOcclusionDeterminer *occlusion = terrain->m_occlusion;
    float nearDepth = terrain->m_mipNegHalfDiag;
    nearDepth = transforms.worldView._43 - nearDepth;
    terrain->SetupDynamicMipDists();
    if (m_detailLevel <= 3) {
        maxLevel--;
        maxDist--;
        bias = 1;
        numIndices >>= 3;
    }
    for (i = 0; i < terrain->m_numGrids; i++, grid++) {
        float depth;
        __asm {
            mov  edx, grid
            fld  dword ptr [edx]
            fmul dword ptr [gMDRenderer.transforms.worldView._13]
            fld  dword ptr [edx + 4]
            fmul dword ptr [gMDRenderer.transforms.worldView._23]
            fld  dword ptr [edx + 8]
            fmul dword ptr [gMDRenderer.transforms.worldView._33]
            fxch st(1)
            faddp st(2), st
            faddp st(1), st
            fadd nearDepth
            fstp depth
        }
        if (!(*(unsigned int *)&depth & 0x80000000)
            && !(occlusion->GetTerrainGridVisibility(i >> occlusion->m_gridColShift, i & occlusion->m_gridColMask) & 7)) {
            int level = maxLevel;
            float *dist = maxDist;
            Vector view;
            TransformVector(grid->centre, view);
            float distance = view.GetLengthSquared();
            while (distance < *dist) {
                level--;
                dist--;
                if (level <= 0)
                    break;
            }
            grid->mipLevel = __min((signed char)((char)bias + (char)level), grid->kind);
            numDrawn++;
        } else {
            grid->mipLevel = -1;
        }
    }

    if (numDrawn > 0) {
        SetGridMipEdges(terrain);
        sGridInfo **gridList = terrain->m_gridList;
        int numGrids = terrain->m_numGrids;
        int halfX = terrain->m_dimX >> 1;
        int maxVertices = field_c7edc - 0x121;
        int halfZ = terrain->m_dimZ >> 1;
        int sameLayers = -1;
        int count = 0;
        int indices = 0;
        int vertices = 0;
        int batchVertices = 0;
        sGridInfo *batch[32];
        int textures[16];
        BYTE *data;
        sTerrainVertex *vertex;
        for (i = 0; i < terrain->m_numTextures; i++)
            textures[i] = terrain->m_textures[i];

        for (i = 0; i <= numGrids; i++) {
            if (i < numGrids) {
                grid = gridList[i];
                if (grid->mipLevel < 0) {
                    sameLayers &= grid->sameLayers;
                    continue;
                }
                if (sameLayers == -1)
                    sameLayers = grid->sameLayers;
            }
            if (i >= numGrids || sameLayers == 0 || count == 32 || batchVertices > maxVertices) {
                if (count > 0) {
                    int numLayers = batch[0]->numLayers;
                    sGridInfo **end = &batch[count];
                    if (field_c7ee8->Open(0, numIndices, 1) == 1) {
                        BindTextureHandle(0, stageTexPool[textures[batch[0]->terrainLayers[0]] + 1]);
                        if (terrainVB0->Lock(0, batchVertices * sizeof(sTerrainVertex), &data, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK) == 0) {
                            vertex = (sTerrainVertex *)data;
                            for (sGridInfo **g = batch; g < end; g++) {
                                sGridInfo *info = *g;
                                s_originX = (float)(info->originX - halfX);
                                s_originZ = (float)(info->originZ - halfZ);
                                AddTerrainGrid(vertex, &info->mip[info->mipLevel], info->mipLevel, indices, vertices, info->kind);
                            }
                            terrainVB0->Unlock();
                        }
                        field_c7ee8->Close(1, 1);
                        int primitives = indices - 3;
                        if (primitives > 0) {
                            if (UsingHardwareTransformation() == 1) {
                                SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
                                GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertices, 0, primitives);
                                SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
                                for (int layer = 1; layer < numLayers; layer++) {
                                    int shift = layer * 4;
                                    BindTextureHandle(0, stageTexPool[textures[batch[0]->terrainLayers[layer]] + 1]);
                                    if (terrainVB0->Lock(0, batchVertices * sizeof(sTerrainVertex), &data, D3DLOCK_NOSYSLOCK) == 0) {
                                        vertex = (sTerrainVertex *)data;
                                        for (sGridInfo **g = batch; g < end; g++) {
                                            sMapGrid *mip = &(*g)->mip[(*g)->mipLevel];
                                            sHMapPoint *point = (sHMapPoint *)mip->points;
                                            sTerrainVertex *last = vertex + mip->height * mip->width;
                                            for (; vertex < last; vertex++, point++)
                                                SetLayerColour(vertex, point, shift);
                                        }
                                        terrainVB0->Unlock();
                                        GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertices, 0, primitives);
                                    }
                                }
                            } else {
                                GetDevice()->ProcessVertices(0, 0, vertices, terrainVB1, 0);
                                SetStreamSource(terrainVB1, sizeof(sTerrainScreenVertex), 0x144);
                                SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
                                GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertices, 0, primitives);
                                SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
                                for (int layer = 1; layer < numLayers; layer++) {
                                    int shift = layer * 4;
                                    BindTextureHandle(0, stageTexPool[textures[batch[0]->terrainLayers[layer]] + 1]);
                                    if (terrainVB1->Lock(0, batchVertices * sizeof(sTerrainScreenVertex), &data, D3DLOCK_NOSYSLOCK) == 0) {
                                        sTerrainScreenVertex *out = (sTerrainScreenVertex *)data;
                                        for (sGridInfo **g = batch; g < end; g++) {
                                            sMapGrid *mip = &(*g)->mip[(*g)->mipLevel];
                                            sHMapPoint *point = (sHMapPoint *)mip->points;
                                            sTerrainScreenVertex *last = out + mip->height * mip->width;
                                            for (; out < last; out++, point++)
                                                SetLayerAlpha(out, point, shift);
                                        }
                                        terrainVB1->Unlock();
                                        GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertices, 0, primitives);
                                    }
                                }
                                SetStreamSource(terrainVB0, sizeof(sTerrainVertex), 0x152);
                            }
                            if (cApplication::GetApp()->DrawLines()) {
                                SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
                                SetMaterialColourOverride(cRGBA(0xff00ffff));
                                ApplyMaterial(field_c7ed8);
                                SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
                                BindTextureHandle(0, stageTexPool[0]);
                                SetZBufferBias(2);
                                GetDevice()->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, vertices, 0, primitives);
                                SetZBufferBias(0);
                                RemoveMaterialColourOverride();
                                ApplyMaterial(field_c7ed8);
                                SetRenderState(D3DRS_COLORVERTEX, 1);
                                SetZBuffer(1);
                                SetRenderState(D3DRS_FILLMODE, field_c626c);
                            }
                        }
                    }
                    batchVertices = 0;
                    vertices = 0;
                    indices = 0;
                    count = 0;
                }
                sameLayers = -1;
            }
            batch[count++] = grid;
            sMapGrid *mip = &grid->mip[grid->mipLevel];
            batchVertices += mip->height * mip->width;
        }
    }

    SetTransparency(0);
    SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, 0);
    SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, 0);
    SetRenderState(D3DRS_COLORVERTEX, 0);
    SetAmbientColour(oldAmbient);
}

// 0x004eb530 [inferred name, no PS2 twin]. Writes the vertices of one grid at one mip level and joins its triangles to
// the strip drawn so far. Squares with a hole are left out. The vertex sums and the strip without holes are inline assembler.
void cPS2Renderer::AddTerrainGrid(sTerrainVertex *&vertex, sMapGrid *map, int level, int &numIndices, int &numVertices, int kind)
{
    int width = map->width;
    int height = map->height;
    int count = height * width;
    int lastRow = height - 1;
    unsigned short near0 = numVertices;
    unsigned short far0 = near0 + width;
    unsigned short *index = field_c7ee8->indexBase + numIndices;
    const sHMapPoint *point = (const sHMapPoint *)map->points;
    int step = 1 << level;
    int rows = height << level;
    int columns = width << level;
    sTerrainVertex start;
    int x, z;

    if (UsingHardwareTransformation() == 1) {
        for (z = 0; z < rows; z += step) {
            sTerrainVertex *line = &start;
            int row = z;
            // Assembler: two x87 sums interleaved with fxch, a chain no compiled row has; start's address goes through a slot.
            __asm {
                fild  row
                mov   edx, line
                fld   st(0)
                fadd  s_originZ
                fxch  st(1)
                fmul  s_terrainUvScale.y
                fxch  st(1)
                fmul  s_terrainScale.z
                fxch  st(1)
                fstp  dword ptr [edx+20h]
                fstp  dword ptr [edx+8]
            }
            for (x = 0; x < columns; x += step, vertex++, point++) {
                int normalX, normalY, normalZ;
                int column = x;
                sTerrainVertex *target = vertex;
                // Assembler: fild of a 16-bit height from memory (VC6 widens it first), sums interleaved with fxch, stores in pairs.
                __asm {
                    mov   ecx, point
                    fild  word ptr [ecx]
                    movsx eax, byte ptr [ecx+2]
                    fmul  s_terrainScale.y
                    mov   normalX, eax
                    fild  column
                    movsx eax, byte ptr [ecx+3]
                    mov   edx, target
                    mov   normalY, eax
                    fld   st(0)
                    fadd  s_originX
                    fxch  st(1)
                    fmul  s_terrainUvScale.x
                    fxch  st(1)
                    fmul  s_terrainScale.z
                    fxch  st(1)
                    fstp  dword ptr [edx+1ch]
                    movsx eax, byte ptr [ecx+4]
                    fstp  dword ptr [edx]
                    mov   normalZ, eax
                    fstp  dword ptr [edx+4]
                    mov   ax, word ptr [ecx+6]
                    fild  normalX
                    fmul  s_normalScale.x
                    fild  normalY
                    fmul  s_normalScale.y
                    fild  normalZ
                    fmul  s_normalScale.z
                    fxch  st(1)
                    fstp  dword ptr [edx+10h]
                    and   eax, 0fh
                    fstp  dword ptr [edx+14h]
                    mov   eax, dword ptr s_layerGreys[eax*4]
                    fstp  dword ptr [edx+0ch]
                    mov   dword ptr [edx+18h], eax
                }
                vertex->z = start.z;
                vertex->v = start.v;
            }
        }
    } else {
        for (z = 0; z < rows; z += step) {
            sTerrainVertex *line = &start;
            int row = z;
            // Assembler: as in the branch above.
            __asm {
                fild  row
                mov   edx, line
                fld   st(0)
                fadd  s_originZ
                fxch  st(1)
                fmul  s_terrainUvScale.y
                fxch  st(1)
                fmul  s_terrainScale.z
                fxch  st(1)
                fstp  dword ptr [edx+20h]
                fstp  dword ptr [edx+8]
            }
            for (x = 0; x < columns; x += step, vertex++, point++) {
                int normalX, normalY, normalZ;
                int column = x;
                sTerrainVertex *target = vertex;
                // Assembler: as in the branch above, only the colour differs.
                __asm {
                    mov   ecx, point
                    fild  word ptr [ecx]
                    movsx eax, byte ptr [ecx+2]
                    fmul  s_terrainScale.y
                    mov   normalX, eax
                    fild  column
                    movsx eax, byte ptr [ecx+3]
                    mov   edx, target
                    mov   normalY, eax
                    fld   st(0)
                    fadd  s_originX
                    fxch  st(1)
                    fmul  s_terrainUvScale.x
                    fxch  st(1)
                    fmul  s_terrainScale.z
                    fxch  st(1)
                    fstp  dword ptr [edx+1ch]
                    movsx eax, byte ptr [ecx+4]
                    fstp  dword ptr [edx]
                    mov   normalZ, eax
                    fstp  dword ptr [edx+4]
                    mov   ax, word ptr [ecx+6]
                    fild  normalX
                    fmul  s_normalScale.x
                    fild  normalY
                    fmul  s_normalScale.y
                    fild  normalZ
                    fmul  s_normalScale.z
                    fxch  st(1)
                    fstp  dword ptr [edx+10h]
                    shl   eax, 1ch
                    fstp  dword ptr [edx+14h]
                    or    eax, 0ffffffh
                    fstp  dword ptr [edx+0ch]
                    mov   dword ptr [edx+18h], eax
                }
                vertex->z = start.z;
                vertex->v = start.v;
            }
        }
    }

    int joined;
    if (numIndices != 0) {
        *index = index[-1];
        index++;
        *index++ = near0;
        joined = 2;
    } else {
        joined = 0;
    }

    if (kind != 7) {
        unsigned short *stripStart;
        if (joined == 0)
            stripStart = index;
        else
            stripStart = index - 1;
        unsigned short *firstIndex = index;
        const sHMapPoint *corner = (const sHMapPoint *)map->points + width + 1;
        int hole = corner->topFlag;
        for (z = 0; z < lastRow; z++) {
            for (x = 0; x < width - 1; x++) {
                if (hole != corner->topFlag) {
                    hole = corner->topFlag;
                    if (hole == 0) {
                        if (index > stripStart) {
                            *index = index[-1];
                            index++;
                            *index++ = near0;
                            *index++ = near0;
                            *index++ = near0;
                        }
                    } else {
                        *index++ = near0;
                        *index++ = far0;
                    }
                }
                if (hole == 0) {
                    *index++ = near0;
                    *index++ = far0;
                }
                corner++;
                near0++;
                far0++;
            }
            if (hole == 0) {
                *index++ = near0;
                *index++ = far0;
            }
            hole = 1;
            corner++;
            near0++;
            far0++;
        }
        int added = index - firstIndex;
        if (added > 0) {
            *index = index[-1];
            index++;
            *index = index[-1];
            index++;
            joined += added + 2;
        } else {
            joined = 0;
        }
    } else {
        joined += (width * 2 + 1) * lastRow;
        // Assembler: dword stores that overlap in the 16-bit strip, movzx from the slots of near0 and far0 (VC6: mov + and),
        // index loaded again although its register still holds it.
        __asm {
            movzx eax, near0
            movzx ebx, far0
            mov   edi, index
            mov   edx, lastRow
            shr   edx, 1
            mov   ecx, width
        there:
            mov   dword ptr [edi], eax
            mov   dword ptr [edi+2], ebx
            add   edi, 4
            inc   eax
            inc   ebx
            dec   ecx
            jnz   there
            dec   ebx
            mov   ecx, width
            mov   dword ptr [edi], ebx
            add   edi, 2
            mov   eax, ebx
            add   ebx, ecx
        back:
            mov   dword ptr [edi], eax
            mov   dword ptr [edi+2], ebx
            add   edi, 4
            dec   eax
            dec   ebx
            dec   ecx
            jnz   back
            inc   ebx
            mov   ecx, width
            mov   dword ptr [edi], ebx
            add   edi, 2
            mov   eax, ebx
            add   ebx, ecx
            dec   edx
            jnz   there
        }
    }
    numIndices += joined;
    numVertices += count;
}

// 0x004eb9d0 (slot 63; PS2 0x0025f0d0). The part of the terrain below a set of points, as one group of triangles in the
// terrain's own space, and in `result` the terrain vertex nearest to their middle. With fullDetail the finest mip level
// is used for every grid, otherwise the level each grid is drawn at.
// OPEN: 45.3 %; the vertices of one row and the single result vertex are assembler in retail, written in C++ here.
void cPS2Renderer::GetTerrainGeometry(cTerrain2 &terrain, Vector *result, const Vector *corners, int numCorners, cRenderGroup &group, int fullDetail)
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
                    lowX = FloatToInt(lastX * (invSizeX * (low.x - grid->corners[0].x)) - 0.5f);
                    lowZ = FloatToInt(lastZ * (invSizeZ * (low.z - grid->corners[0].z)) - 0.5f);
                    int highX = FloatToInt(lastX * (invSizeX * (high.x - grid->corners[0].x)) + 0.5f);
                    int highZ = FloatToInt(lastZ * (invSizeZ * (high.z - grid->corners[0].z)) + 0.5f);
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
                            point = (const sHMapPoint *)map->points + z * map->width + lowX;
                            worldZ = ((z << level) + offsetZ) * scale.z;
                            int mapX = firstMapX;
                            do {
                                // Read with its sign, as retail does, although the member is unsigned.
                                vertex->y = (short)point->height * scale.y + lift;
                                vertex->x = (mapX + offsetX) * scale.x;
                                vertex->z = worldZ;
                                mapX += step;
                                vertex = (Vector *)((char *)vertex + vertexSize);
                                point++;
                            } while (mapX <= lastMapX);
                        }

                        if (grid->kind != 7) {
                            for (z = lowZ; z < highZ; z++) {
                                unsigned short near0 = numVertices + (z - lowZ) * columns;
                                unsigned short far0 = near0 + columns;
                                point = (const sHMapPoint *)map->points + (z + 1) * map->width + lowX + 1;
                                for (int x = lowX; x < highX; x++) {
                                    if (!point->topFlag) {
                                        *index++ = near0;
                                        *index++ = far0;
                                        *index++ = near0 + 1;
                                        *index++ = far0;
                                        *index++ = far0 + 1;
                                        *index++ = near0 + 1;
                                    }
                                    near0++;
                                    far0++;
                                    point++;
                                }
                            }
                        } else {
                            for (z = lowZ; z < highZ; z++) {
                                unsigned short near0 = numVertices + (z - lowZ) * columns;
                                unsigned short far0 = near0 + columns;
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
        group.SetNumPrimitives((index - firstIndex) / 3);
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
        lowX = FloatToInt(lastX * (invSizeX * (middle.x - grid->corners[0].x)));
        lowZ = FloatToInt(lastZ * (invSizeZ * (middle.z - grid->corners[0].z)));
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
        point = (const sHMapPoint *)map->points + lowZ * map->width + lowX;
        worldZ = (lowZ + offsetZ) * scale.z;
        result->y = (short)point->height * scale.y + lift;
        result->x = (lowX + offsetX) * scale.x;
        result->z = worldZ;
    }
}

// OG 0x004ec2c0: the black terrain material and the shared list of terrain indices, made (1) or freed (0).
void cPS2Renderer::FUN_004ec2c0(int mode)
{
    if (mode == 1) {
        cMaterialProps props;
        cShadeProps shade;
        shade.f04.r = shade.f04.g = shade.f04.b = shade.f04.a = FloatToInt(0.0f);
        shade.f08 = cRGBA(0xffffffff);
        shade.f10 = 0.0f;
        shade.f14 = 0.0f;
        shade.f0c.r = shade.f0c.g = shade.f0c.b = shade.f0c.a = FloatToInt(0.0f);
        shade.f18 = 0.0f;
        shade.f00 = UsingHardwareTransformation() == 1 ? 4 : 3;
        props.Convert(shade);
        field_c7ed8 = LoadMaterial(&props, 0);
        field_c7edc = 0x2420;
        field_c7ee8 = CreatePrimitiveBuffer(PRIMITIVE_TYPE_1, 19040);
        field_c7ee8->SetDirectAccess(1);
    } else {
        field_c7ee8->SetDirectAccess(0);
        field_c7ee8->Delete();
    }
}
