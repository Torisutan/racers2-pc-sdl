// Renderer.cpp -- cRenderer core (PS2 owner: Renderer.cpp, LR2.MAP).
// First reconstructed member: cRenderer::InitialiseGeneric().
//   PS2 twin: cRenderer::InitialiseGeneric() @ SLES 0x002f6f80 (Renderer.cpp, own .obj).
//   PC OG:    FUN_004be0a0 (0x24d bytes code). Called first from InitialiseEngine
//             (FUN_004f6310 @0x4f6316); returns whatever the renderer's vtable[0]
//             (Initialise) returns.
//
// The function brings up the renderer's per-frame bookkeeping before the D3D8 device:
//   * the material, texture-bind and animated-texture arrays,
//   * three animator lists allocated through the tagged engine heap,
//   * three embedded render-group caches (cRenderCache::Initialise, factored out
//     on PC = FUN_004bd5f0; inlined on PS2),
//   * a 0x400-byte table cleared one dword at a time,
//   * a cSimpleList header,
// then calls its virtual Initialise entry point.

#include "CmdLine.h"
#include "RaceData.h"
#include "ObjectAt.h"
#include "FloatBits.h"
#include "MemorySystem.h"
#include "PortableMaths.h"

// Engine operator-new wrapper (tagged "Memory for New" heap alloc). OG FUN_004a4190.

#include "Renderer.h"   // cRenderer god-object spine
#include "File.h"
#include "PrimitiveBuffer.h"
#include "Textures.h"   // cMaterialProps (the attested 0x58 record) for the 0x004be050 frame local
#include "MathsConstants.h"   // TWOPI: start-up code 0x004bd5e0 -> 0x0067a3cc
#include <new>
#include "FMemclear.h"
#include "FileData.h"
#include "VertexBuffer.h"

// cPrimitiveBuffer::AddIndicesFromFile(cFile&, int) (OG 0x004be020) -- read `count` 16-bit indices
// behind the ones already in the buffer.
void cPrimitiveBuffer::AddIndicesFromFile(cFile &file, int count)
{
    file.Read(nextIndex, (int)((size_t)count * sizeof(unsigned short)), 1);
    ConvertFileShorts(nextIndex, (size_t)count);
    nextIndex += count;
}

// cPrimitiveBuffer::SetRectangleStripIndices(int,int)  (OG 0x004bdf80, 0x9e bytes; PS2 0x002f6da0)
// Fills the index stream with a strip covering a width x height grid of rectangles: each row writes
// `width` vertex pairs, then a degenerate join, then `width` more pairs walking back, then another join.
void cPrimitiveBuffer::SetRectangleStripIndices(int width, int height)
{
    int rows = height - 1;
    unsigned short *p = indexBase;
    unsigned short top = 0;
    unsigned short bottom = (unsigned short)(top + width);
    int needed = (2 * width + 1) * rows;
    int used = (int)(nextIndex - p);
    if (used < needed)
        nextIndex = p + needed;

    // The counters are 16 bits wide on both targets (PC `add cx-reg,0ffffh`, PS2 `andi 0xffff`), and the row that walks
    // back has its own pair. The same strip loop stands in cSea::RenderGrid 0x004fe700.
    int j;
    for (int i = 0; i < rows >> 1; i++) {
        for (j = 0; j < width; j++) {
            *p++ = top++;
            *p++ = bottom++;
        }
        *p = p[-1];
        p++;
        unsigned short low = (unsigned short)(bottom - 1);
        unsigned short high = (unsigned short)(low + width);
        for (j = 0; j < width; j++) {
            *p++ = low--;
            *p++ = high--;
        }
        *p = p[-1];
        p++;
        top = (unsigned short)(high + 1);
        bottom = (unsigned short)(top + width);
    }
}

// cRenderer::LoadMaterial(const cShadeProps&,int)  (OG 0x004be050, 0x49 bytes; PS2 0x002f6f30) -- turn the shade
// properties into a full material record and load that. The cMaterialProps constructor is expanded here: it stores
// +0x48, +0x54 and +0x4c in that order (0x004be06e..0x004be076).
int cRenderer::LoadMaterial(const cShadeProps &props, int flag)
{
    cMaterialProps material;
    material.Convert(props);
    return LoadMaterial(&material, flag);
}

// [inferred] The tables of materials and textures.
inline void cRenderer::InitialiseTextures()
{
    materials = new cMaterial[125];
    binds = new sTextureBind[832];
    multiFrameTextures = new cMultiFrameTexture[32];
}

int cRenderer::InitialiseGeneric()
{
    m_detailLevel = CmdLine_HasArg("/graphicsdetail") ? CmdLine_GetArgInt("/graphicsdetail") : 8;     // port: the option
    field_4d4 = CmdLine_HasArg("/effectsdetail") ? CmdLine_GetArgInt("/effectsdetail") : 8;           // port: the option
    field_4d8 = 3;
    InitialiseTextures();

    releaseList = (sTextureBind **)cMemorySystem::GetMemorySys()->GetMemoryHigh(32 * sizeof(*releaseList), "Animated textures");
    resourceList = (cMaterial **)cMemorySystem::GetMemorySys()->GetMemoryHigh(32 * sizeof(*resourceList), "Animated materials");
    animators = (sMatAnimEntry *)cMemorySystem::GetMemorySys()->GetMemoryHigh(32 * sizeof(*animators), "Material animators");
    animatorCount = 0;
    resourceCount = 0;
    releaseCount = 0;
    bindCount = 0;

    sortedRenderCache.Initialise(0x800, 3000, 2, 0);
    groupedRenderCache.Initialise(0x321, 0x200, 0, 1);
    shadowRenderCache.Initialise(2, 0x100, 0, 0);
    sortedCache = &sortedRenderCache;
    groupedCache = &groupedRenderCache;
    shadowCache = &shadowRenderCache;

    delayedFlag = 0;
    field_4dc = 0;
    fmemclear(m_textureHash, sizeof(m_textureHash));

    cSimpleList *list = new cSimpleList(sizeof(void *));
    terrainShadowList = list;
    list->capacity = 16;
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    list->data = (char *)memory->GetMemoryHigh((size_t)(list->stride * list->capacity), "Elements in a cSimpleList");

    m_shadowRefCount = 0;
    m_shadowGroup = 0;
    return Initialise();
}

// Expanded in ShutdownGeneric (0x004be3b9), behind the null test of the delete.
inline cSimpleList::~cSimpleList()
{
    if (data != 0) {
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(data);
        data = 0;
    }
}

// 0x004be330. Unloads what is still loaded and frees all that InitialiseGeneric made. Called when the game closes
// (0x004f6392). No PS2 counterpart; name [inferred].
void cRenderer::ShutdownGeneric()
{
    int i;

    for (i = 0; i < 800; i++) {
        if (GetTexture(i)->IsInUse()) {
            if (GetTextureBind(i, 1) != 0)
                UnloadTexture(i, 1);
            else {
                GetTexture(i)->Remove();
                cTexture *texture = GetTexture(i);
                texture->m_inUse = 0;
            }
        }
    }
    for (i = 0; i < 125; i++) {
        if (GetMaterial(i)->inUse)
            UnloadMaterial(i);
    }
    Shutdown();

    delete terrainShadowList;
    shadowRenderCache.Shutdown();
    groupedRenderCache.Shutdown();
    sortedRenderCache.Shutdown();
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    memory->FreeMemory(animators);
    memory = cMemorySystem::GetMemorySys();
    memory->FreeMemory(resourceList);
    memory = cMemorySystem::GetMemorySys();
    memory->FreeMemory(releaseList);
    delete[] multiFrameTextures;
    delete[] binds;
    delete[] materials;
}

// cRenderer::ConvertHSVToBGR(int, int, int)  (OG 0x004be460, 0x144; PS2 ConvertHSVToBGR__9cRendererFiii
// @0x2f74a0) -- the standard HSV->RGB sector algorithm in 10-bit fixed point (0x400 == 1.0), returning a
// packed BGRA with alpha forced opaque. The result goes through a hidden pointer because cBGRA has constructors.
//
// `sec` is the hue sector already SCALED by 0x400 -- it is both the switch key and the term subtracted to
// get the fractional part, which is why the OG compares against 0, 0x400 ... 0x1400 rather than 0..5.
// The switch has NO default: for any other sector both binaries read the three channels uninitialised (the PC
// loads all three from one dead argument slot, PS2 0x2f74a0 uses whatever the registers held).
cBGRA cRenderer::ConvertHSVToBGR(int h, int s, int v)
{
    int sec  = (h / 60) * 0x400;
    int frac = (h * 0x400) / 60 - sec;
    int p = (0x400 - s) * v / 0x400;
    int q = (0x400 - frac * s / 0x400) * v / 0x400;
    int t = (0x400 - (0x400 - frac) * s / 0x400) * v / 0x400;

    int r, g, b;
    switch (sec) {
    default:   // the port: unset in retail, for example for 360 degrees
    case 0x0000: r = v; g = t; b = p; break;
    case 0x0400: r = q; g = v; b = p; break;
    case 0x0800: r = p; g = v; b = t; break;
    case 0x0c00: r = p; g = q; b = v; break;
    case 0x1000: r = t; g = p; b = v; break;
    case 0x1400: r = v; g = p; b = q; break;
    }

    cBGRA out;
    out.r = (unsigned char)(r >> 2);
    out.g = (unsigned char)(g >> 2);
    out.b = (unsigned char)(b >> 2);
    out.a = 0xff;
    return out;
}


// ---------------------------------------------------------------------------------------------------
// THE PROJECTED-SHADOW TERRAIN LIST  (OG 0x004be5b0 / 0x004be5e0)
//
// MOVED HERE FROM src/shadows/Shadows.cpp AT t1238, and the move is the oracle's, not a preference:
// LR2.MAP records both as `(func,global) found in Renderer.cpp`, PS2 .text 0x2F7620 and 0x2F7650 --
// inside Renderer.cpp's block, not Shadows.cpp's (0x265FB0..0x2686A0). Four of their six PC
// neighbours (0x004be460 ConvertHSVToBGR, 0x004be650 InitialiseProjectedShadows) are already in this
// file. Neither carries a golden, so nothing was blessed or re-blessed by the move; the gate was run
// on src/shadows and src/render regardless, because moving a body between TUs changes what each TU
// compiles.

// cRenderer::AddTerrainToShadowList(cTerrain2*)  (OG 0x004be5b0) — append to the projected-shadow
// terrain growable-array. Twin of PS2 @SLES 0x2f7620.
// The slot pointer is formed before the count bump, the same append idiom as cForceObjects' contact records
// (src/force/ForceObjects.cpp, byte-identical); that gives the OG's imul/add before the inc. Writing count first
// (the PS2 decompile's order; GCC is free to reorder it) was the old 26% 'instruction-selection floor'.
// Lever evidence: PC idiom precedent only, the PS2 twin cannot show it [unevidenced in PS2].
void cRenderer::AddTerrainToShadowList(void *terrain)
{
    cSimpleList *l = terrainShadowList;
    void **slot = ObjectAt<void *>(l->GetElement(l->count));
    l->count++;
    *slot = terrain;
}

// cRenderer::RemoveTerrainFromShadowList(cTerrain2*)  (OG 0x004be5e0, 0x62 bytes; PS2 @SLES 0x2f7650) -- the
// erase half of the pair above: find `terrain` in the projected-shadow list and take it out.
void cRenderer::RemoveTerrainFromShadowList(void *terrain)
{
    for (int i = 0; i < terrainShadowList->count; i++) {
        if (*(void **)terrainShadowList->GetElement(i) == terrain) {
            terrainShadowList->RemoveElement(i);
            return;
        }
    }
}


// ---------------------------------------------------------------------------------------------------
// cRenderer::ShutdownProjectedShadows()  (OG 0x004be860, 0x66 bytes; PS2 0x002f7930, Renderer.cpp)
//
// LR2.MAP: ShutdownProjectedShadows__9cRendererFv (func,global) found in Renderer.cpp. Statement shape
// is the PS2 twin's: decrement the refcount only when non-zero, and on the 1->0 edge delete the shadow
// render group (non-virtual dtor -> dtor 0x4a7cc0 + operator delete 0x4a41b0), then release the texture
// and material through gpRenderer (both bodies reload the global for those receivers, like the PS2).
// Sole caller: cModel::DeleteShadowInfo 0x004c6c90 (src/shadows/Shadows.cpp, tail step).

#include "RenderGroup.h"   // cRenderGroup (the projected-shadow render group deleted here)


// cRenderer::InitialiseProjectedShadows()  (OG 0x004be650, 0x206 bytes; PS2 InitialiseProjectedShadows__9cRendererFv
// 0x002f7740, Renderer.cpp) -- the counterpart of ShutdownProjectedShadows below. Refcounted: only the first
// caller builds the shared shadow resources (a blend-mode-6 material, the shadow texture and one render group
// with a 0x400-vertex / 0x1686-index buffer pair), every caller bumps the count.
// Statement shape is the PS2 twin's: the material record is constructed before the test (its three inline-ctor
// stores lead the PC body), the group is filled through the renderer's own virtuals, then the blend block is
// cleared and given the one texture stage, and the group is finalised. Same header inlines as
// cShootingStars::InitialiseObject 0x00479100 (cMaterialProps / cRenderGroup / cTextureBlends).
void cRenderer::InitialiseProjectedShadows()
{
    cMaterialProps props;
    if (m_shadowRefCount == 0) {
        props.props.m_colour0 = sColour(0, 0, 0, 0);
        props.props.m_colour10 = sColour(0, 0, 0, 0);
        props.props.m_colour20 = sColour(0, 0, 0, 0);
        props.props.m_lightColour = sColour(0, 0, 0, 0);
        props.props.m_unknown40 = 0;
        props.props.m_unknown44 = 0.5f;
        props.props.m_blendMode = 6;
        m_shadowMaterial = LoadMaterial(&props, 0);
        m_shadowTexture = LoadTexture("game data\\common\\effects\\shadow\\shadow.tga", 0, -1, 1, 1);
        m_shadowGroup = new cRenderGroup;
        m_shadowGroup->SetVertexBuffer(CreateVertexBuffer(0xd, 0x400, 1, 1));
        m_shadowGroup->SetPrimitiveBuffer(CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, 0x1686));
        m_shadowGroup->SetFlag6(1);
        m_shadowGroup->SetMaterial(m_shadowMaterial);
        m_shadowGroup->m_textureBlends.Clear();
        m_shadowGroup->m_textureBlends.AddBlend(0, m_shadowTexture, 0, 0);
        FinaliseRenderGroup(*m_shadowGroup);
    }
    m_shadowRefCount++;
}

// [inferred] One row of the strip: pairs of vertices from two rings, onwards (step 1) or back (step -1), and the last one
// again to turn round. The same code twice, 0x004beb51 and 0x004beb77, apart from the direction.
static inline void AddIndexRow(unsigned short *&index, unsigned short &first, unsigned short &second, int count,
                               unsigned short step)
{
    for (int i = 0; i < count; i++) {
        *index++ = first;
        first += step;
        *index++ = second;
        second += step;
    }
    *index = index[-1];
    index++;
}

// cRenderer::MakeSphere(cRenderGroup*&, int, int, int, float, float)  (OG 0x004be8d0, 0x353 bytes; PS2 0x002f79a0)
// Build a sphere of `detail` rings (made even) and twice as many columns as one strip that runs back and forth.
void cRenderer::MakeSphere(cRenderGroup *&group, int material, int texture, int detail, float radius, float tiling)
{
    int columns = detail * 2;
    int rings = detail & ~1;
    int numIndices = rings * (columns * 2 + 3);
    int rowVertices = columns + 1;
    int numVertices = (rings + 1) * rowVertices;
    group = new cRenderGroup;
    group->SetMaterial(material);
    group->SetNumPrimitives(numIndices - 3);
    group->SetNumVertices(numVertices);
    group->SetVertexBuffer(gpRenderer->CreateVertexBuffer(0xb, numVertices, 1, 0));
    group->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_1, numIndices));
    group->m_textureBlends.Clear();
    group->m_textureBlends.AddBlend(0, texture, 0, 3);
    cVertexBuffer *vertices = group->GetVertexBuffer();
    if (vertices->Open(0, numVertices, 1, 0) == 1) {
        float columnStep = (PI + PI) / (float)columns;
        float ringStep = PI / (float)rings;
        vertices->SetVertex(0);
        for (int ring = 0; ring <= rings; ring++) {
            float ringAngle = (float)ring * ringStep;
            float ringRadius = (float)Sin(ringAngle) * radius;
            for (int column = 0; column <= columns; column++) {
                float columnAngle = (float)column * columnStep;
                Vector pos;
                pos.x = (float)Sin(columnAngle) * ringRadius;
                pos.y = -((float)Cos(ringAngle) * radius);
                pos.z = -((float)Cos(columnAngle) * ringRadius);
                vertices->SetVector(pos);
                pos.Normalise();
                vertices->SetNormal(pos);
                vertices->SetTextureCoord(0, cTextureUV((float)column / (float)columns * tiling, (float)ring / (float)rings));
                vertices->SetNextVertex();
            }
        }
        cPrimitiveBuffer *primitives = group->GetPrimitiveBuffer();
        if (primitives->Open(0, numIndices, 1) == 1) {
            unsigned short *indices = (unsigned short *)cMemorySystem::GetMemorySys()->GetMemory((size_t)numIndices * sizeof(unsigned short), "Temp indices");
            unsigned short *index = indices;
            unsigned short upper = 0;
            unsigned short lower = (unsigned short)(columns + 1);
            for (int i = 0; i < rings >> 1; i++) {
                AddIndexRow(index, upper, lower, rowVertices, 1);
                upper = (unsigned short)(lower - 1);
                lower = (unsigned short)(upper + columns + 1);
                AddIndexRow(index, upper, lower, rowVertices, 0xffff);
                upper = (unsigned short)(lower + 1);
                lower = (unsigned short)(upper + columns + 1);
            }
            primitives->AddIndices(indices, numIndices);
            cMemorySystem::GetMemorySys()->FreeMemory(indices);
            vertices->Close(1);
            primitives->Close(1, 1);
        }
    }
    gpRenderer->FinaliseRenderGroup(*group);
}

void cRenderer::ShutdownProjectedShadows()
{
    if (m_shadowRefCount != 0 && --m_shadowRefCount == 0) {
        if (m_shadowGroup != 0) {
            delete m_shadowGroup;
            m_shadowGroup = 0;
        }
        gpRenderer->UnloadTexture(m_shadowTexture, 1);
        gpRenderer->UnloadMaterial(m_shadowMaterial);
    }
}

// =============================================================================================
// THE HEAD OF THIS TU's RUN, MOVED HERE FROM src/particles/Particles.cpp AT t1299.
// Owed since t1189, which corrected the NAMES and deferred the filing in as many words;
// t1247 recorded it as a FILING DEBT (not a naming question). 110 ticks.
//
// EVIDENCE. LR2.MAP: `Clear__12cRenderCacheFv (func,global) found in Renderer.cpp` -- a
// (func,global) symbol is out-of-line and exists in exactly ONE compiland, so 0x004bd710 is
// this compiland's. `Initialise__12cRenderCacheFiiii` and `Shutdown__12cRenderCacheFv` carry no
// address (they sit in the .mwcats_ discarded-COMDAT list, header inlines on PS2), so they are
// placed by POSITION rather than attestation: the three are consecutive and sit immediately
// before the six cRenderCache-derived cache methods at 0x004bd770..0x004bda1f.
//
// THE WALL AGREES: marker 0x004bd5e0 .. marker 0x004becd0 holds 26 bodies and EVERY attested one
// says Renderer.cpp -- 22 attested, of which 20 are (func,global) and 2 are COMDATs that cannot
// vote (t1298). Below the marker is a solid run of eight
// cParticleManager bodies all attesting Particles.cpp, ending at 0x004bd590. The marker is the
// boundary between the two, and a TU's marker sits at the HEAD of its own run -- so it is ours.
//
// NOT DONE HERE, DELIBERATELY: the CLASS is still spelled cParticleManager. The oracle's class is
// cRenderCache (`__ct__12cRenderCacheFv`, `__vt__12cRenderCache`, both PS2 Rendering.cpp) and the
// real fix embeds a cRenderCache at +0x04 and rewrites field access in every byte-DONE body of
// Particles.cpp. That is a RENAME, it changes three mangled labels and forces a re-bless, and
// t1189 already separated it from the filing. Keeping the spelling is what makes this move
// byte-neutral and golden-preserving. THE NAMING DEBT REMAINS OWED.
// =============================================================================================

#include "Particles.h"   // cParticleManager -- these are its methods by SPELLING; the oracle
                         // calls the class cRenderCache. See the note above.

// 0x004bd5f0; MAP Initialise__12cRenderCacheFiiii, inlined into PAL InitialiseGeneric.
void cRenderCache::Initialise(int a, int b, int c, int d)
{
    capacity = b;                                 // +0x18
    tableSize = a;                                     // +0x1c
    field14 = c;                                       // +0x14
    field10 = d;                                       // +0x10
    pool = new cRenderLink[(size_t)b];                     // +0x0c : b records of 16 bytes

    // The memory system in a local of its own: the size is worked out after the call (tableSize is read again).
    cMemorySystem *ms1 = cMemorySystem::GetMemorySys();
    orderTable = (cRenderLink **)ms1->GetMemoryHigh(((size_t)(tableSize + 1)) * sizeof(*orderTable), "Render group cache order table");
    cMemorySystem *ms2 = cMemorySystem::GetMemorySys();
    lookupTable = (cRenderLink **)ms2->GetMemoryHigh(((size_t)(tableSize + 1)) * sizeof(*lookupTable), "Render group cache lookup table");
    fmemclear(orderTable, ((size_t)(tableSize + 1)) * sizeof(*orderTable));
    fmemclear(lookupTable, ((size_t)(tableSize + 1)) * sizeof(*lookupTable));
    count = 1;                                   // +0x20
    Clear();
}

// 0x004bd6d0; LR2.MAP names Shutdown__12cRenderCacheFv in Renderer.cpp.
// Release the two tagged heap tables, then the link pool.
void cRenderCache::Shutdown()
{
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(lookupTable);
    cMemorySystem *ms2 = cMemorySystem::GetMemorySys();
    ms2->FreeMemory(orderTable);
    delete[] pool;
}

// 0x004bd710; PAL 0x2f6120.
void cRenderCache::Clear()
{
    if (count > 0) {
        fmemclear(lookupTable, (size_t)tableSize * sizeof(*lookupTable));
        count = 0;
        groupCount = 0;
        *orderTable = 0;
    }
}

// 0x004bd830; PAL 0x2f62e0. Shadow submissions form one reverse-order list.
void cShadowRenderCache::Add(eRenderType type, void *object, void *context, int)
{
    cRenderLink *item = &pool[count++];
    item->type = type;
    item->next = *orderTable;
    item->context = context;
    item->object = object;
    *orderTable = item;
}

// 0x004bd770; PAL 0x2f61b0. The shifted depth selects a reverse-order bucket.
void cSortedRenderCache::Add(eRenderType type, void *object, void *context, int key)
{
    cRenderLink *item = &pool[count++];
    cRenderLink **head = &lookupTable[key >> field14];
    item->type = type;
    item->next = *head;
    item->context = context;
    item->object = object;
    *head = item;
}

// 0x004bd7c0; PAL 0x2f6200. Each new group appends a head to the order table.
void cGroupedRenderCache::Add(eRenderType type, void *object, void *context, int key)
{
    if (count >= capacity)
        Render();
    cRenderLink *item = &pool[count++];
    cRenderLink ***entry = &groupLookupTable[key + 1];
    cRenderLink **head = *entry;
    if (head == 0) {
        head = &orderTable[groupCount++];
        head[1] = 0;
        *entry = head;
    }
    item->type = type;
    item->next = *head;
    item->context = context;
    item->object = object;
    *head = item;
}

// 0x004bd870; PAL 0x2f6320. Render highest depth bucket first.
void cSortedRenderCache::Render()
{
    if (count > 0) {
        for (int bucket = tableSize - 1; bucket >= 0; bucket--)
            for (cRenderLink *item = lookupTable[bucket]; item != 0; item = item->next)
                gpRenderer->RenderLink(*item);
    }
}

// 0x004bd8c0; PAL 0x2f63c0. Traverse each group, then clear the cache.
void cGroupedRenderCache::Render()
{
    cRenderLink **head = orderTable;
    if (count > 0) {
        cRenderLink *item = *head;
        while (item != 0) {
            do {
                gpRenderer->RenderLink(*item);
                item = item->next;
            } while (item != 0);
            ++head;
            item = *head;
        }
        Clear();
    }
}

#include "Models.h"
#include "RenderObject.h"
#include "ShadowInfo.h"

// 0x004bd900; PAL 0x2f64c0. Texture shadows precede the volume pass.
void cShadowRenderCache::Render()
{
    cRenderLink **head = orderTable;
    if (gpRenderer->m_detailLevel >= 3 && count > 0) {
        if (gpRenderer->UsesShadowVolumes() == 1) {
            cRenderLink *item = *head;
            while (item != 0) {
                do {
                    cRenderObject *object = (cRenderObject *)item->object;
                    int hasVolume = object->m_model->HasShadowVolume();
                    if (hasVolume == 0)
                        gpRenderer->RenderShadowTexture(*object);
                    item = item->next;
                } while (item != 0);
                ++head;
                item = *head;
            }
            gpRenderer->SetRenderPipeline((eRenderPipeline)3);
            for (head = orderTable; *head != 0; ++head) {
                cRenderLink *link = *head;
                do {
                    cRenderObject *object = (cRenderObject *)link->object;
                    cModel *model = object->m_model;
                    int hasVolume = model->HasShadowVolume();
                    if (hasVolume == 1)
                        model->BuildShadowVolume(*object);
                    link = link->next;
                } while (link != 0);
            }
            gpRenderer->RenderShadow();
            gpRenderer->SetRenderPipeline((eRenderPipeline)4);
        } else {
            for (; *head != 0; ++head) {
                for (cRenderLink *item = *head; item != 0; item = item->next)
                    gpRenderer->RenderShadowTexture(*(cRenderObject *)item->object);
            }
        }
    }
}

#include "EffectRenderer.h"
#include "Object.h"

// [inferred names] What a render object says about its fade; both builds test the word, not the float.
static inline float GetFadeAmount(const cRenderObject &object) { return object.m_fadeAmount; }
static inline int IsFading(const cRenderObject &object) { return FloatBits(object.m_fadeAmount) != 0; }
// [inferred] The matching getter of cRenderGroup::SetMaterial. cRenderer::RenderLink 0x004bda20 and cModel::RenderDirectly
// 0x004a7510 both need it as a function that returns the short: only then the material gets its register before the object.
static inline short GetMaterialIndex(const cRenderGroup &group) { return (short)group.f4; }
// [inferred] A whole texture stage added to a group's blends, beside cTextureBlends::AddBlend for the single values.
static inline void AddBlend(cTextureBlends &blends, const cTextureBlend &blend)
{
    if (blends.m_count < 4) {
        cTextureBlend &entry = blends.m_blends[blends.m_count++];
        entry = blend;
        blends.m_mapTypes |= 1 << blend.m_mapType;
    }
}
// [inferred] A setter of cMaterialProps (Textures.h); as a member it changes the accepted near row 0x004c5bb0. In both
// sInitWaterCourse's constructor 0x00500290 and cRenderer::RenderLink 0x004bda20 the store of the mode stands in retail's place
// only when it goes through a function.
static inline void SetBlendMode(cMaterialProps &material, int blendMode) { material.props.m_blendMode = blendMode; }
// [inferred] Blend the material of a render object that fades, on top of the transparency it has, and put it back. The
// same lines stand three times: twice in cRenderer::RenderLink 0x004bda20, once in cModel::RenderDirectly 0x004a7510.
static inline void StartFade(cMaterial &material, const cRenderObject &object, int &oldBlendMode, float &oldAlpha)
{
    oldBlendMode = material.props.m_blendMode;
    oldAlpha = material.props.m_unknown44;
    SetBlendMode(material, 1);
    material.props.m_unknown44 =
        oldBlendMode == 1 ? 1.0f - (1.0f - oldAlpha) * (1.0f - GetFadeAmount(object)) : GetFadeAmount(object);
}
static inline void EndFade(cMaterial &material, int oldBlendMode, const float &oldAlpha)
{
    SetBlendMode(material, oldBlendMode);
    material.props.m_unknown44 = oldAlpha;
}

// [inferred] Close the pipeline phase that is open. The block stands four times in RenderLink, its only user (inlining evidence:
// RenderLink is byte-identical only with this level).
static inline void EndPipeline(cRenderer &renderer)
{
    if (renderer._unk4c8 != 0) {
        renderer._unk4c8 = 0;
        renderer.SetRenderPipeline(RENDER_PIPELINE_END_CURRENT);
    }
}

// cRenderer::RenderLink(cRenderLink&)  (0x004bda20, PS2 0x002f6650). Draw one queued entry: 0 a render group of an object,
// with its fade and forced material/texture, 1 an object's whole model, 2 a particle, 3 a polygon, 4 an effect renderer,
// 5 an effect object. _unk4c8 holds the pipeline phase that is open, so it is only switched between unlike entries.
// The forced texture is named once, where the old blends are made: PS2 takes its address there, and in the twin of 0x004a7510.
void cRenderer::RenderLink(cRenderLink &link)
{
    if (link.type == 0) {
        cRenderObject *object = (cRenderObject *)link.object;
        cRenderGroup *group = (cRenderGroup *)link.context;
        group->m_flags.m_flag8 = !object->m_sphereClip;
        EndPipeline(*this);
        if (currentObject != object) {
            currentObject = object;
            SetWorldMatrix(&object->m_orientation, &object->m_position);
            SetupLights(&object->m_position, object->m_model->GetRadius(), object->m_model->m_solidShadow, object->m_activeLights);
        }
        if (!object->m_forcedOverride) {
            if (!IsFading(*object)) {
                ProcessAndRenderGeometry(*group);
            } else {
                int blendMode;
                float alpha;
                cMaterial *material = GetMaterial(GetMaterialIndex(*group));
                StartFade(*material, *object, blendMode, alpha);
                ProcessAndRenderGeometry(*group);
                EndFade(*material, blendMode, alpha);
            }
        } else {
            cTextureBlends oldBlends;
            const cTextureBlend &forcedTexture = object->m_forcedTexture;
            cMaterial *material = 0;
            int blendMode = 0;
            float alpha = 0.0f;
            int oldMaterial = -1;
            if (IsFading(*object)) {
                material = GetMaterial(GetMaterialIndex(*group));
                StartFade(*material, *object, blendMode, alpha);
            }
            if (object->m_flag5 == 1)
                ProcessAndRenderGeometry(*group);
            int forcedMaterial = object->m_forcedMaterial;
            if (forcedMaterial != -1) {
                oldMaterial = GetMaterialIndex(*group);
                group->SetMaterial(forcedMaterial);
            }
            if (forcedTexture.m_mapType != -1) {
                oldBlends = group->m_textureBlends;
                group->m_textureBlends.Clear();
                AddBlend(group->m_textureBlends, forcedTexture);
                CreateRenderSetup(*group);
            }
            ProcessAndRenderGeometry(*group);
            if (forcedTexture.m_mapType != -1)
                group->m_textureBlends = oldBlends;
            if (forcedMaterial != -1)
                group->SetMaterial(oldMaterial);
            if (IsFading(*object)) {
                EndFade(*material, blendMode, alpha);
            }
        }
    } else {
        switch (link.type) {
            case 1: {
                cRenderObject *object = (cRenderObject *)link.object;
                cModel *model = object->m_model;
                float depth = object->m_depth;
                float radius = model->m_radius;
                object->m_shadowSignificance = GetProjectedSize(radius, depth);
                EndPipeline(*this);
                model->RenderDirectly(*object);
                currentObject = object;
                break;
            }
            case 2: {
                cParticle *particle = (cParticle *)link.context;
                if (_unk4c8 != 5) {
                    _unk4c8 = 5;
                    SetRenderPipeline(RENDER_PIPELINE_END_CURRENT);
                    SetRenderPipeline((eRenderPipeline)5);
                }
                currentObject = 0;
                RenderParticleSetup(*particle);
                break;
            }
            case 4: {
                cEffectRenderer *effect = (cEffectRenderer *)link.context;
                EndPipeline(*this);
                currentObject = 0;
                effect->RenderDirectly(link.object);
                _unk4c8 = 0;
                break;
            }
            case 3: {
                cPolygon *polygon = (cPolygon *)link.context;
                if (_unk4c8 != 7) {
                    _unk4c8 = 7;
                    SetRenderPipeline(RENDER_PIPELINE_END_CURRENT);
                    SetRenderPipeline((eRenderPipeline)7);
                }
                currentObject = 0;
                RenderPolygon(*polygon);
                break;
            }
            case 5: {
                cObject *effect = (cObject *)link.context;
                EndPipeline(*this);
                currentObject = 0;
                effect->RenderDirectly(link.object);
                break;
            }
            case RENDER_TYPE_0:
                break;
        }
    }
}

#include "Camera.h"       // gCurrentCamera
#include "FloatToInt.h"

// PC 0x004bdf00, PAL 0x002f6c90.
int cRenderer::GetZOrder(const Vector *pos)
{
    return GetZOrder(gCurrentCamera->GetZOrder(pos));
}

// PC 0x004bdf30, PAL 0x002f6cd0. Near depths get most of the 0..8192 sort keys.
int cRenderer::GetZOrder(float depth)
{
    if (HasSignBit(depth))   // behind the camera: the sign bit
        return 0;
    float t = 8192.0f - depth;
    t = t * t;
    return FloatToInt(8192.0f - t * t * (1.0f / (8192.0f * 8192.0f * 8192.0f)));
}

// In a network race it is the highest for everyone, because all computers have to calculate the same race.
int cRenderer::GetRaceDetailLevel() const { return gpRaceData->m_mode == 2 ? 10 : m_detailLevel; }

// PC 0x004bec30, PAL 0x002f7f00. The two low detail levels use the smallest mips everywhere, the
// highest ones the full textures.
void cRenderer::SetOptions(int detailLevel, int option4d4, int option4d8)
{
    if (CmdLine_HasArg("/graphicsdetail"))      // port: for tests
        detailLevel = CmdLine_GetArgInt("/graphicsdetail");
    if (CmdLine_HasArg("/effectsdetail"))
        option4d4 = CmdLine_GetArgInt("/effectsdetail");
    m_detailLevel = detailLevel;
    field_4d4 = option4d4;
    field_4d8 = option4d8;
    cRenderObject::ChangeDetailLevel(detailLevel);
    int level = m_detailLevel;
    if (level <= 2) {
        cModel::MipScreenSize = 2147483648.0f;
        cModel::NoMipping = 1;
    } else {
        cModel::MipScreenSize = 0.2f;
        if (level > 8)
            cModel::MipScreenSize = 0.0f;
        cModel::NoMipping = 0;
    }
    SetVideoRAMScheme(GetVideoRAMScheme());
}
