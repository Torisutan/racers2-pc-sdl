// Shadows.cpp — cRenderer's projected-terrain-shadow surface of LR2.MAP's Shadows.cpp .obj (PC /
// Direct3D8 reconstruction). PS2 oracle: Shadows.cpp (LR2.MAP, class cRenderer). Byte-match target,
// base (SP6) backend.
//
// ⛔⛔ CORRECTED AT t1238. This header used to say: "Opened 2026-07-08 by the render/textures
// de-dup: AddTerrainToShadowList was reconstructed in src/render/PCRendering.cpp as a naming-session
// byproduct but belongs to the Shadows.cpp .obj, not Rendering.cpp. Moved here so one OG .obj maps
// to one src file." **THE ORACLE SAYS RENDERER.CPP**, so that move fixed one one-.obj-one-src
// violation by creating another:
//
//     AddTerrainToShadowList__9cRendererFP9cTerrain2       (func,global) found in Renderer.cpp
//     RemoveTerrainFromShadowList__9cRendererFP9cTerrain2  (func,global) found in Renderer.cpp
//     PS2 .text 0x2F7620 / 0x2F7650 -- inside Renderer.cpp's block, NOT Shadows.cpp's
//     (Shadows.cpp's own .text is 0x265FB0..0x2686A0, nine functions, listed below).
//
// Both moved to src/render/Renderer.cpp at t1238, where four of their six PC neighbours
// (0x004be460 ConvertHSVToBGR, 0x004be650 InitialiseProjectedShadows, ...) already live.
//
// ⭐ THE EVIDENCE THAT SETTLES THIS TU: Shadows.cpp's nine oracle .text entries and their PC
// addresses form a NINE-LONG ORDER-PRESERVING RUN, the whole compiland in order on both sides --
//     0x004c5bb0 ProduceShadowInfo     0x00265FB0      0x004c6fe0 RenderShadowTexture  0x00267C40
//     0x004c6980 BuildShadowVolume     0x00267230      0x004c75d0 SetDimensions        0x00268570
//     0x004c6c90 DeleteShadowInfo      0x00267600      0x004c7700 SetNoOffset          0x00268690
//     0x004c6d60 sShadowInfo::operator= 0x00267720     0x004c7740 GetCorners           0x002686A0
//     0x004c6e80 ReadShadowInfo        0x00267A60
// -- so this TU is 0x004c5bb0..0x004c77d4 and nothing outside that span belongs in this file.
// ⚠ The Ghidra render-naming pass had listed Add/RemoveTerrainShadowList among "Shadows.cpp
// methods"; that list was the evidence for the old move, and it was wrong.

typedef unsigned long DWord;

// cRenderer god-object spine (this TU owns the shadow-list slice: terrainShadowList @+0x4c4).
#include "ObjectAt.h"
#include "FloatBits.h"
#include "FileRecord.h"
#include "Renderer.h"
#include "MathsConstants.h"

// ---- cModel::ReadShadowInfo scaffolding (this TU is its LR2.MAP owner) ----
#include "Models.h"        // cModel (ReadShadowInfo is a cModel method)
#include "RenderObject.h"  // cBoundingBox
#include "ShadowInfo.h"    // sShadowInfo (cModel::m_shadowInfo @+0x28)
#include "File.h"          // cFile::Read / SeekCurrent
#include "MemorySystem.h"  // cMemorySystem::GetMemorySys()->GetMemoryHigh (shadow face/edge tables)
#include <string.h>      // memcpy -- the two variable-length shadow-table copies the OG inlines
#include "FMemcpy.h"     // fmemcpy -- sShadowInfo::operator=
#include "Terrain2.h"     // the terrains of the shadow list
#include "RenderGroup.h"   // cRenderGroup
#include "PrimitiveBuffer.h"
#include "VertexBuffer.h"


// The global is gpRenderer (from Renderer.h, included above). `gRendererShadow` was a second symbol
// on 0x00549dfc; the VIEW TYPE stays, reached by cast (alias collapse 2026-07-30).

// Work tables of cModel::ProduceShadowInfo ("Temp shadow faces", "Temp shadow edges"). Names [inferred]; sizes and
// offsets from the allocations and strides in 0x004c5bb0.
struct sTempShadowFace {
    int    live;                // +0x00
    short  vertex[3];           // +0x04
    Vector normal;              // +0x0c
};

struct sTempShadowEdge {
    unsigned short vertex[2];   // +0x00
    short face[16];             // +0x04  at most 8 are used
    short reversed[8];          // +0x24
    int   unused;               // +0x34
    int   count;                // +0x38
};

// One entry of sShadowInfo's edge table (PS2 sShadowEdge). Member names [inferred].
struct sShadowEdge {
    Vector point[2];            // +0x00
    short  reversed[2];         // +0x18
    short  face[2];             // +0x1c
    int    count;               // +0x20
};
static_assert(sizeof(sShadowEdge) == 0x24, "the table is read from the file as a whole");

static inline float ShadowAbs(float value)   // [inferred]
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

static inline int SameVector(const Vector &a, const Vector &b)   // [inferred]
{
    if (ShadowAbs(b.x - a.x) > 0.0001f)
        return 0;
    if (ShadowAbs(b.y - a.y) > 0.0001f)
        return 0;
    if (ShadowAbs(b.z - a.z) > 0.0001f)
        return 0;
    return 1;
}

// cModel::ProduceShadowInfo (0x004c5bb0, PS2 0x00265fb0): the shadow volume tables of a model, from its triangles.
void cModel::ProduceShadowInfo(int flag, const char *name)
{
    int bad = 0;
    int level = 2;

    gpRenderer->InitialiseProjectedShadows();
    if (m_shadowInfo == 0)
        m_shadowInfo = new sShadowInfo;
    int instance = m_shadowInfo->m_refCount;
    m_shadowInfo->m_refCount = instance + 1;

    if (name != 0) {
        m_shadowInfo->m_texture = gpRenderer->LoadTexture(name, 0, -1, 1, 1);
        if (instance < 32)
            m_shadowInfo->m_texMask |= 1 << instance;
    }

    if (flag != 0) {
        if (m_shadowInfo->m_faces == 0) {
            int i, j;

            if (GetDetailLevel(level) == 0)
                level = 1;
            int numFaces;
            for (i = 0, numFaces = 0; i < GetNumRenderGroups(level); i++)
                numFaces += GetRenderGroups(level)[i].f0;
            if (numFaces > 1000)
                return;

            sTempShadowFace *faces = (sTempShadowFace *)cMemorySystem::GetMemorySys()->GetMemory(
                1000 * sizeof(sTempShadowFace), "Temp shadow faces");
            sTempShadowEdge *edges = (sTempShadowEdge *)cMemorySystem::GetMemorySys()->GetMemory(
                3000 * sizeof(sTempShadowEdge), "Temp shadow edges");
            Vector *vectors = (Vector *)cMemorySystem::GetMemorySys()->GetMemory(
                3000 * sizeof(Vector), "Temp shadow vectors");
            int numEdges, numVectors;

            do {
                numEdges = 0;
                numFaces = 0;
                numVectors = 0;
                int base = 0;
                for (int group = 0; group < GetNumRenderGroups(level); group++) {
                    cVertexBuffer *vertices = GetRenderGroups(level)[group].GetVertexBuffer();
                    cPrimitiveBuffer *primitives = GetRenderGroups(level)[group].GetPrimitiveBuffer();
                    int numTriangles = GetRenderGroups(level)[group].f0;
                    int count = vertices->GetNumVertices();
                    if (primitives->GetType() == 0) {
                        if (vertices->Open(0, count, 0, 0) == 1) {
                            vertices->SetVertex(0);
                            for (j = 0; j < count; j++) {
                                vectors[numVectors++] = *vertices->GetVector();
                                vertices->SetNextVertex();
                            }
                            vertices->Close(0);
                        }
                        if (primitives->Open(0, primitives->GetNumIndicesUsed(), 0) == 1) {
                            for (j = 0; j < numTriangles; j++) {
                                faces[numFaces].vertex[0] = (short)(primitives->GetIndices()[j * 3] + base);
                                faces[numFaces].vertex[1] = (short)(primitives->GetIndices()[j * 3 + 1] + base);
                                faces[numFaces].vertex[2] = (short)(primitives->GetIndices()[j * 3 + 2] + base);
                                const Vector &v0 = vectors[faces[numFaces].vertex[0]];
                                const Vector &v1 = vectors[faces[numFaces].vertex[1]];
                                const Vector &v2 = vectors[faces[numFaces].vertex[2]];
                                Vector a = v0;
                                a -= v1;
                                Vector b = v1;
                                b -= v2;
                                faces[numFaces].normal.CrossProduct(a, b);
                                faces[numFaces].normal.Normalise();
                                faces[numFaces].live = 1;
                                numFaces++;
                            }
                            primitives->Close(0, 1);
                        }
                        base += count;
                    }
                }

                // Weld the vertices that share a place.
                if (bad == 0) {
                    for (i = 0; i < numVectors; i++) {
                        for (j = i + 1; j < numVectors; j++) {
                            if (SameVector(vectors[i], vectors[j])) {
                                for (int f = 0; f < numFaces; f++)
                                    for (int k = 0; k < 3; k++)
                                        if (faces[f].vertex[k] == j)
                                            faces[f].vertex[k] = (short)i;
                            }
                        }
                    }
                }

                // Drop a face that covers another one and looks the same way.
                for (i = 0; i < numFaces; i++) {
                    if (faces[i].live) {
                        for (j = i + 1; j < numFaces; j++) {
                            if (faces[j].live) {
                                int k;
                                for (k = 0; k < 3; k++) {
                                    int m;
                                    for (m = 0; m < 3; m++)
                                        if (faces[i].vertex[k] == faces[j].vertex[m])
                                            break;
                                    if (m == 3)
                                        break;
                                }
                                if (k == 3 && faces[j].normal.Dot(faces[i].normal) > 0.0f)
                                    faces[j].live = 0;
                            }
                        }
                    }
                }

                // Every edge once, with the faces that meet in it.
                for (i = 0; i < numFaces; i++) {
                    if (faces[i].live) {
                        for (j = 0; j < 3; j++) {
                            int next = (j + 1) % 3;
                            int k;
                            for (k = 0; k < numEdges; k++) {
                                if (((edges[k].vertex[0] == faces[i].vertex[j] &&
                                      edges[k].vertex[1] == faces[i].vertex[next]) ||
                                     (edges[k].vertex[0] == faces[i].vertex[next] &&
                                      edges[k].vertex[1] == faces[i].vertex[j])) &&
                                    edges[k].count < 8) {
                                    edges[k].reversed[edges[k].count] = edges[k].vertex[0] != faces[i].vertex[j];
                                    edges[k].face[edges[k].count] = (short)i;
                                    edges[k].count++;
                                    break;
                                }
                            }
                            if (k == numEdges) {
                                edges[numEdges].reversed[0] = 0;
                                edges[numEdges].vertex[0] = (unsigned short)faces[i].vertex[j];
                                edges[numEdges].vertex[1] = (unsigned short)faces[i].vertex[next];
                                edges[numEdges].face[0] = (short)i;
                                edges[numEdges].count = 1;
                                numEdges++;
                            }
                        }
                    }
                }

                // An edge with more than two faces: once more, without the weld.
                if (bad != 0)
                    break;
                for (i = 0; i < numEdges; i++)
                    if (edges[i].count > 2)
                        bad++;
            } while (bad != 0);

            // An edge between faces of one plane throws no shadow.
            for (i = 0; i < numEdges; i++) {
                for (j = 1; j < edges[i].count; j++)
                    if (!SameVector(faces[edges[i].face[0]].normal, faces[edges[i].face[j]].normal))
                        break;
                if (j == edges[i].count && edges[i].count > 1) {
                    edges[i] = edges[numEdges - 1];
                    numEdges--;
                    i--;
                }
            }

            // Keep each normal that an edge uses once.
            int numNormals = 0;
            for (i = 0; i < numFaces; i++) {
                if (faces[i].live == 1) {
                    int used = 0;
                    for (j = 0; j < numEdges; j++)
                        for (int k = 0; k < edges[j].count; k++)
                            if (edges[j].face[k] == i)
                                used = 1;
                    if (used == 1) {
                        int index;
                        for (j = 0; j < numNormals; j++)
                            if (i != j && SameVector(faces[i].normal, faces[j].normal))
                                break;
                        if (j >= numNormals) {
                            faces[numNormals] = faces[i];
                            index = numNormals++;
                        } else {
                            index = j;
                        }
                        if (i != index) {
                            for (j = 0; j < numEdges; j++)
                                for (int k = 0; k < edges[j].count; k++)
                                    if (edges[j].face[k] == i)
                                        edges[j].face[k] = (short)index;
                        }
                    }
                }
            }

            int total = 0;
            for (i = 0; i < numEdges; i++) {
                if (edges[i].count > 2)
                    total += edges[i].count;
                else
                    total++;
            }

            m_shadowInfo->m_faces = cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)numNormals * sizeof(Vector),
                                                                                 "Shadow face info");
            Vector *normal = (Vector *)m_shadowInfo->m_faces;
            m_shadowInfo->m_edges = cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)total * sizeof(sShadowEdge),
                                                                                 "Shadow edge info");
            sShadowEdge *edge = (sShadowEdge *)m_shadowInfo->m_edges;
            m_shadowInfo->m_numEdges = total;
            m_shadowInfo->m_numFaces = numNormals;

            for (i = 0; i < numNormals; i++)
                *normal++ = faces[i].normal;

            for (i = 0; i < numEdges; i++) {
                if (edges[i].count > 2) {
                    for (j = 0; j < edges[i].count; j++) {
                        for (int k = 0; k < 2; k++)
                            edge->point[k] = vectors[edges[i].vertex[k]];
                        edge->face[0] = edges[i].face[j];
                        edge->reversed[0] = edges[i].reversed[j];
                        edge->count = 1;
                        edge++;
                    }
                } else {
                    for (j = 0; j < 2; j++)
                        edge->point[j] = vectors[edges[i].vertex[j]];
                    for (j = 0; j < edges[i].count; j++) {
                        edge->face[j] = edges[i].face[j];
                        edge->reversed[j] = edges[i].reversed[j];
                    }
                    edge->count = edges[i].count;
                    edge++;
                }
            }

            cMemorySystem::GetMemorySys()->FreeMemory(vectors);
            cMemorySystem::GetMemorySys()->FreeMemory(edges);
            cMemorySystem::GetMemorySys()->FreeMemory(faces);
        }
        if (instance < 32)
            m_shadowInfo->m_allocMask |= 1 << instance;
    }
}

// cModel::BuildShadowVolume(cRenderObject&) const  (OG 0x004c6980, 0x305 bytes; PS2 0x00267230) -- draw the volume that the
// model throws away from the light: a quad, drawn out along the light, from every edge between a lit face and one that
// is not (or none).
void cModel::BuildShadowVolume(cRenderObject &object) const
{
    Matrix rotation;
    rotation = object.m_orientation;
    Vector light = object.m_activeLights.direction;
    if (gpRenderer->UsesShadowVolumes() && HasShadowVolume() && m_shadowInfo->m_enabled) {
        Matrix inverse;
        inverse.Transpose(rotation);
        light *= inverse;
        Vector away = light;
        away *= 50.0f;

        // How far each face looks towards the light. Up to the next object, RegisterCar 0x0067b638, there is room for
        // exactly 1000. PS2 has the same function-local static.
        static float Facing[1000];   // 0x0067a698
        int numFaces = m_shadowInfo->m_numFaces;
        const Vector *normal = (const Vector *)m_shadowInfo->m_faces;
        float *facing = Facing;
        for (; numFaces > 0; numFaces--) {
            *facing = normal->Dot(light);
            normal++;
            facing++;
        }

        sShadowEdge *end = (sShadowEdge *)m_shadowInfo->m_edges + m_shadowInfo->m_numEdges;
        cVertexBuffer *buffer = (cVertexBuffer *)gpRenderer->GetShadowBuffer();
        int numVertices = 0;
        if (buffer && buffer->Open(0, 0, 1, 1) == 1) {
            char *vertex = buffer->GetVertexOffset(0) + buffer->GetVectorOffset();
            int stride = buffer->GetVertexSize();
            buffer->SetVertex(0);
            int start;
            for (sShadowEdge *edge = (sShadowEdge *)m_shadowInfo->m_edges; edge < end; edge++) {
                int lit = 0;
                if (!HasSignBit(Facing[edge->face[0]])) {
                    lit = 1;
                    start = edge->reversed[0];
                }
                if (edge->count == 2 && !HasSignBit(Facing[edge->face[1]])) {
                    if (lit == 0) {
                        start = edge->reversed[1];
                        lit = 1;
                    } else {
                        lit = 0;
                    }
                }
                if (lit == 1) {
                    Vector *a = &edge->point[start];
                    Vector *b = &edge->point[1 - start];
                    Vector farA(away.x + a->x, away.y + a->y, away.z + a->z);
                    Vector farB(away.x + b->x, away.y + b->y, away.z + b->z);
                    *ObjectAt<Vector>(vertex) = *a;
                    vertex += stride;
                    *ObjectAt<Vector>(vertex) = *b;
                    vertex += stride;
                    *ObjectAt<Vector>(vertex) = farA;
                    vertex += stride;
                    *ObjectAt<Vector>(vertex) = farB;
                    vertex += stride;
                    numVertices += 4;
                }
            }
            buffer->Close(1);
            if (numVertices > 0) {
                gpRenderer->SetWorldMatrix(&object.m_orientation, &object.m_position);
                gpRenderer->RenderShadowVolume(numVertices);
            }
        }
    }
}

// cModel::ReadShadowInfo(cFile&, tag, size)  (OG 0x004c6e80, 0x15e bytes; PS2 cModel::ReadShadowInfo 0x267a60) —
// consume a SHA0 chunk. Only when the renderer reports shadow volumes available (slot 100 == 1): build the shared
// shadow material (PrepareShadow), allocate a 0x38-byte shadow-info record (@this+0x28), and stream in its face
// table (count @rec+0xc, faces @rec+4, stride 0xc) then edge table (count @rec+8, edges @rec+0, stride 0x24),
// mark the model shadowable (@this+4). Otherwise skip the chunk. `rec` is re-read from this+0x28 per access.
void cModel::ReadShadowInfo(cFile &f, unsigned tag, int size)
{
    if (tag == 0x30414853) {           // 'SHA0'
        if (gpRenderer->UsesShadowVolumes() == 1) {
            gpRenderer->InitialiseProjectedShadows();
            m_shadowInfo = new sShadowInfo;
            m_shadowInfo->m_numFaces = ReadFileInt(f);
            cMemorySystem *ms = cMemorySystem::GetMemorySys();
            m_shadowInfo->m_faces = ms->GetMemoryHigh((size_t)(m_shadowInfo->m_numFaces * 0xc), "Shadow face info");
            f.Read(m_shadowInfo->m_faces, m_shadowInfo->m_numFaces * 0xc, 1);
            ConvertFileInts(m_shadowInfo->m_faces, (size_t)(m_shadowInfo->m_numFaces * 3));
            m_shadowInfo->m_numEdges = ReadFileInt(f);
            ms = cMemorySystem::GetMemorySys();
            m_shadowInfo->m_edges = ms->GetMemoryHigh((size_t)m_shadowInfo->m_numEdges * sizeof(sShadowEdge), "Shadow edge info");
            f.Read(m_shadowInfo->m_edges, m_shadowInfo->m_numEdges * 0x24, 1);
            sShadowEdge *edge = (sShadowEdge *)m_shadowInfo->m_edges;
            for (int i = 0; i < m_shadowInfo->m_numEdges; i++, edge++) {
                ConvertFileInts(edge->point, 6);
                ConvertFileShorts(edge->reversed, 2);
                ConvertFileShorts(edge->face, 2);
                ConvertFileInts(&edge->count, 1);
            }
            m_shadowInfo->m_allocMask |= 1 << m_shadowInfo->m_refCount;
            m_shadowInfo->m_refCount += 1;
            m_solidShadow = 1;
        } else {
            f.SeekCurrent(size);
        }
    }
}


// ---------------------------------------------------------------------------------------------------
// cModel::DeleteShadowInfo  (OG 0x004c6c90)
//
// MOVED HERE FROM src/models/Models.cpp AT t1239. It is the third entry of the nine-long
// Shadows.cpp run documented at the top of this file (PS2 0x00267600), so this file is its home;
// it had been in Models.cpp because cModel is declared there, which is a CLASS argument and not a
// COMPILAND one.
//
// Its tail call goes to 0x004be860 (cRenderer::ShutdownProjectedShadows), which moved the other way in the same tick (to
// src/render/Renderer.cpp, Renderer.cpp's own compiland). The view below is a DECLARATION only --
// one definition, in that file, reached across the TU boundary exactly as before.



// cModel::DeleteShadowInfo()  (OG 0x004c6c90, 0xc1 bytes) — drop one reference on the model's shadow-info
// block (@+0x28; refcount slot @si+0x34). When the slot's alloc-bit (bit si->f34 in the mask @si+0x30) is
// still set, clear it and — if the whole mask is now empty — free the two shadow buffers @si+0 / @si+4 via
// the model memory system. Then, if the texture-bit (mask @si+0x2c) is set, unload the shadow texture @si+0x28
// through the global resource manager. When the refcount slot @si+0x34 hits 0 the block is deleted and the
// pointer nulled. Finally release the renderer's projected-shadow resources
// (cRenderer::ShutdownProjectedShadows, 0x004be860). All this->0x28 re-reads are kept
// as fresh reloads (the intervening FreeMemory/GetMemorySys calls clobber the cached pointer) — matches the OG.
void cModel::DeleteShadowInfo()
{
    if (m_shadowInfo != 0) {
        m_shadowInfo->m_refCount = m_shadowInfo->m_refCount - 1;
        if (m_shadowInfo->m_refCount <= 0x1f) {
            unsigned u = 1u << m_shadowInfo->m_refCount;
            if ((u & m_shadowInfo->m_allocMask) != 0) {
                m_shadowInfo->m_allocMask = ~u & m_shadowInfo->m_allocMask;
                if (m_shadowInfo->m_allocMask == 0) {
                    if (m_shadowInfo->m_edges != 0) {
                        cMemorySystem *m = cMemorySystem::GetMemorySys();
                        m->FreeMemory(m_shadowInfo->m_edges);
                    }
                    if (m_shadowInfo->m_faces != 0) {
                        cMemorySystem *m = cMemorySystem::GetMemorySys();
                        m->FreeMemory(m_shadowInfo->m_faces);
                    }
                }
            }
            if ((m_shadowInfo->m_texMask & (1u << m_shadowInfo->m_refCount)) != 0)
                gpRenderer->UnloadTexture(m_shadowInfo->m_texture, 1);
            if (m_shadowInfo->m_refCount == 0) {
                operator delete(m_shadowInfo);
                m_shadowInfo = 0;
            }
        }
        gpRenderer->ShutdownProjectedShadows();
    }
}


// ---------------------------------------------------------------------------------------------------
// sShadowInfo::operator=(const sShadowInfo &)  (OG 0x004c6d60, 0x120 bytes; PS2 0x00267720)
//
// Fourth entry of the nine-long Shadows.cpp run documented at the top of this file. It is NOT a
// whole-struct copy: four dwords are field-copied (+0x8/+0xc/+0x10/+0x28), three are zeroed
// (+0x2c/+0x30/+0x34), five are left untouched (+0x14..+0x24), and the two heap tables @+0x00/+0x04 are
// freshly allocated and then copied (+0x08 * 0x24 and +0x0c * 0xc bytes). The gate tests the SOURCE's
// +0x04 only -- when o.f04 == 0 the whole alloc/copy half is skipped and the destination keeps its stale
// tables (an OG behaviour, reproduced as-is, not "fixed"); +0x00 is never tested. There is also no free()
// of the destination's existing tables -- an OG leak, reproduced as-is.
//
// +0x2c / +0x30 / +0x34 are [inferred] texture-mask / alloc-mask / refcount (from the DONE
// DeleteShadowInfo below); the refcount is ALSO the shift count for both mask bits and is bumped
// unconditionally on both paths.
//
// sShadowInfo is a .cpp-LOCAL view here, deliberately: the spine has no sShadowInfo (the owning compiland
// keeps its own at src/models/Models.cpp, whose size comment states 0x38), and hoisting it to include/
// would trip the dup-type ratchet. Both views state the same 14 dwords, so the mangled name -- and the
// cast call at src/models/Models.cpp:1135 -- still line up. sizeof 0x38 is attested independently by the
// `push 0x38 / call operator new` inside the byte-PASS ReadShadowInfo above.

// (sShadowInfo now lives in include/ShadowInfo.h -- hoisted 2026-12-04, both local views retired.)


sShadowInfo &sShadowInfo::operator=(const sShadowInfo &o)
{
    m_numEdges = o.m_numEdges;
    m_numFaces = o.m_numFaces;
    m_enabled = o.m_enabled;
    m_texture = o.m_texture;
    m_texMask = 0;
    m_allocMask = 0;
    m_refCount = 0;
    if (o.m_texture != -1) {
        gpRenderer->LoadTexture(m_texture);
        m_texMask = m_texMask | (1 << m_refCount);
    }
    if (o.m_faces != 0) {
        cMemorySystem *m = cMemorySystem::GetMemorySys();
        m_faces = m->GetMemoryHigh((size_t)(m_numFaces * 0xc), "Shadow face info");
        m = cMemorySystem::GetMemorySys();
        m_edges = m->GetMemoryHigh((size_t)(m_numEdges * 0x24), "Shadow edge info");
        fmemcpy(m_edges, o.m_edges, (size_t)(m_numEdges * 0x24));
        fmemcpy(m_faces, o.m_faces, (size_t)(m_numFaces * 0xc));
        m_allocMask = m_allocMask | (1 << m_refCount);
    }
    m_refCount = m_refCount + 1;
    return *this;
}

// cRenderer::RenderShadowTexture(cRenderObject &)  (OG 0x004c6fe0, 0x5e1 bytes; PS2 0x00267c40) -- lay the model's shadow
// picture over the terrain below the object: take the ground under the four turned corners from every terrain in the
// shadow list, and give its vertices the picture's coordinates and a colour that fades with the drop.
// OPEN (461 of 463): the last dot product adds x before y.
void cRenderer::RenderShadowTexture(cRenderObject &object)
{
    cBGRA colour(0xa0a0a0a0);
    Vector work(0.0f, 0.0f, 0.0f);
    sShadowInfo *info = object.m_model->m_shadowInfo;
    if (info->m_enabled == 0 || m_shadowRefCount < 1)
        return;

    int texture = info->m_texture;
    if (texture == -1)
        texture = m_shadowTexture;
    m_shadowGroup->m_textureBlends.m_blends[0].m_state.m_texture = (short)texture;
    cVertexBuffer *vertices = m_shadowGroup->GetVertexBuffer();
    cPrimitiveBuffer *primitives = m_shadowGroup->GetPrimitiveBuffer();

    Matrix orientation;
    orientation = object.m_orientation;
    Vector up;
    orientation.GetColumn(1, up);
    Vector position;
    position = object.m_position;
    float alpha;
    if ((alpha = up.DotProduct(Vector(0.0f, 1.0f, 0.0f))) < 0.5f)
        return;
    alpha = (alpha - 0.5f) * 2.0f;
    float fade = object.m_fadeAmount;
    alpha *= 1.0f - fade;
    colour *= alpha;

    // The two ground axes of the picture.
    Vector along;
    orientation.GetColumn(2, along);
    along.y = 0.0f;
    along.Normalise();
    Vector across;
    across.CrossProduct(along, Vector(0.0f, 1.0f, 0.0f));

    Vector corners[4];
    info->GetCorners(corners);
    Vector scale;
    scale.x = 1.0f / (info->m_halfX * 2.0f);
    scale.z = 1.0f / (info->m_halfZ * 2.0f);
    int i;
    for (i = 0; i < 4; i++) {
        Vector &corner = corners[i];
        work.x = corner.Dot(across);
        work.z = corner.Dot(along);
        corner = work;
        corner += position;
    }

    float top, bottom;
    if (object.m_model->m_boundingBox) {
        top = object.m_model->m_boundingBox->m_corners[0].y;
        top += position.y;
        bottom = object.m_model->m_boundingBox->m_corners[1].y;
        bottom += position.y;
    } else {
        top = position.y + object.m_model->GetRadius();
        bottom = position.y - object.m_model->GetRadius();
    }

    Vector offset;
    offset = Vector(0.0f, 0.0f, 0.0f);
    cTextureUV uv;
    Vector vertex;
    Matrix rotation;
    Vector ground;
    cBGRA vertexColour;
    vertices->SetDirectAccess(1);
    primitives->SetDirectAccess(1);
    for (i = 0; i < terrainShadowList->count; i++) {
        cTerrain2 *terrain = *(cTerrain2 **)terrainShadowList->GetElement(i);
        const Vector *terrainPosition = terrain->m_physics->GetPosition();
        ground = *terrainPosition;
        const Matrix *terrainRotation = terrain->m_physics->GetRotationMat();
        rotation = *terrainRotation;
        m_shadowGroup->f0 = 0;
        if (vertices->Open(0, 0, 0, 0) == 1) {
            if (primitives->Open(0, 0, 1) == 1) {
                GetTerrainGeometry(*terrain, &offset, corners, 4, *m_shadowGroup, 0);
                int numVertices = m_shadowGroup->GetNumVertices();
                offset *= rotation;
                offset += ground;
                ground -= position;
                if (numVertices > 0 && top > offset.y) {
                    float depth = bottom - offset.y;
                    if (depth < 0.0f)
                        depth = 0.0f;
                    else if (depth > 10.0f)
                        depth = 10.0f;
                    vertexColour = colour;
                    vertexColour *= alpha * (1.0f - depth * 0.1f);
                    vertices->SetVertex(0);
                    for (; numVertices > 0; numVertices--) {
                        vertex = *vertices->GetVector();
                        vertex *= rotation;
                        vertex += ground;
                        uv.u = vertex.Dot(across) * scale.x + 0.5f;
                        uv.v = vertex.Dot(along) * scale.z + 0.5f;
                        vertices->SetTextureCoord(0, uv);
                        vertices->SetColour(vertexColour);
                        vertices->SetNextVertex();
                    }
                } else {
                    m_shadowGroup->f0 = 0;
                }
                primitives->Close(1, 0);
            }
            vertices->Close(1);
        }
        if (m_shadowGroup->GetNumPrimitives() > 0) {
            terrainPosition = terrain->m_physics->GetPosition();
            terrainRotation = terrain->m_physics->GetRotationMat();
            SetWorldMatrix(terrainRotation, terrainPosition);
            ProcessAndRenderGeometry(*m_shadowGroup);
        }
    }
    primitives->SetDirectAccess(0);
    vertices->SetDirectAccess(0);
}

// sShadowInfo::SetNoOffset()  (PC 0x004c7700, PAL 0x00268690) -- centre the shadow on the model's origin.
void sShadowInfo::SetNoOffset()
{
    m_offset = Vector(0.0f, 0.0f, 0.0f);
}

// PC 0x004c75d0, PAL 0x00268570 -- fit the shadow to a model's box: half extents scaled by (sx, sz), centre on
// the ground plane.
void sShadowInfo::SetDimensions(cBoundingBox &box, float sx, float sz)
{
    Vector low(2147483647.0f, 2147483647.0f, 2147483647.0f);
    Vector high(-2147483647.0f, -2147483647.0f, -2147483647.0f);
    for (int i = 0; i < 8; ++i) {
        if (low.x > box.m_corners[i].x) low.x = box.m_corners[i].x;
        if (low.y > box.m_corners[i].y) low.y = box.m_corners[i].y;
        if (low.z > box.m_corners[i].z) low.z = box.m_corners[i].z;
        if (high.x < box.m_corners[i].x) high.x = box.m_corners[i].x;
        if (high.y < box.m_corners[i].y) high.y = box.m_corners[i].y;
        if (high.z < box.m_corners[i].z) high.z = box.m_corners[i].z;
    }
    float halfX = (high.x - low.x) * 0.5f;
    float halfZ = (high.z - low.z) * 0.5f;
    m_offset = Vector(halfX + low.x, 0.0f, halfZ + low.z);
    m_halfX = halfX * sx;
    m_halfZ = halfZ * sz;
}

// PC 0x004c7740, PAL 0x002686a0 -- the four ground corners, as a strip.
void sShadowInfo::GetCorners(Vector *out)
{
    out->x = m_offset.x - m_halfX;
    out->y = 0.0f;
    out->z = m_offset.z + m_halfZ;
    out++;
    out->x = m_offset.x + m_halfX;
    out->y = 0.0f;
    out->z = m_offset.z + m_halfZ;
    out++;
    out->x = m_offset.x - m_halfX;
    out->y = 0.0f;
    out->z = m_offset.z - m_halfZ;
    out++;
    out->x = m_offset.x + m_halfX;
    out->y = 0.0f;
    out->z = m_offset.z - m_halfZ;
}
