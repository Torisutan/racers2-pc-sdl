// Models.cpp — cModelResources (per-model texture/material ID tables). PS2 twin: Models.cpp /
// cModelResources (LR2.MAP). PC cluster 0x4a97d0-0x4a9847, anchored BEHAVIORALLY: the accessor set
// (Reset/GetTexture/GetMaterial/SetTexture/SetMaterial) matches cModelResources's LR2.MAP inventory
// name-for-name with identical field model (class MEDIUM-HIGH, per-method HIGH).
//
// Layout: a single u16[] ID table @+0 (short *base); the material IDs live in the same table after the
// textures, offset by matBase@+4 (short). +6 holds a second short count. Getters sign-extend (movsx),
// so the element type is signed short.

// The model resource memory system: cMemorySystem::GetMemorySys() @0x4a3ed0 returns the allocator; its
// GetMemoryHigh(size,name)/FreeMemory(ptr) are @0x4a4050/0x4a4150. The u16-per-id table is tagged
// "Model resources". All three come from MemorySystem.h (included below).
// This TU used to invent `struct cMemSys { Alloc 0x4a4050; Free 0x4a4150; }` plus a FREE function
// `cMemSys *GetMemSys()` 0x4a3ed0 for the allocator -- while ALSO calling the real thing four times below
// (cMemorySystem::GetMemorySys()->FreeMemory, lines ~756/757/938/987). One TU using both spellings of the
// same three functions is the clearest possible proof they are the same functions. The canonicals are in
// MemorySystem.h (already included below) and are DEFINED in src/memory/Memory.cpp, so the view was pure
// duplicate mangling: ?GetMemSys@@YAPAUcMemSys@@XZ, ?Alloc@cMemSys@@..., ?Free@cMemSys@@...
// Note GetMemorySys is a STATIC MEMBER, not a free function, and Alloc's real name/signature is
// GetMemoryHigh(unsigned, char *). Collapsed 2026-07-30 (alias closure).

#include "TextCase.h"
#include "FloatBits.h"
#include "FMemcpy.h"   // fmemcpy -- the OG copies with the jecxz-guarded rep movsd/movsb helper
#include "RenderGroup.h"   // cRenderGroup spine (this TU is its PS2 home; def moved to the shared header)
#include "RenderObject.h"  // canonical cBoundingBox
#include "Camera.h"
#include "PrimitiveBuffer.h" // cPrimitiveBuffer/cPS2PrimitiveBuffer
#include "VertexBuffer.h"    // cVertexBuffer/cSourceVertexBuffer
#include "FileRecord.h"
#include "MathsConstants.h"

#include "ShadowInfo.h"     // sShadowInfo (0x38; hoisted 2026-12-04 from the local views here + Shadows.cpp)

// cApplication viewed via its vtable: GetApp()@0x4a760 returns the singleton; slot 5 (byte +0x14) is a
// no-arg int mode query the model-name compare consults (0 => case-insensitive exact match; else prefix +
// '~' wildcard). Placeholder-virtual view; semantics of slot 5 unconfirmed -> vq5 name.
#include "Application.h"   // canonical cApplication view + GetApp() 0x0049a760; slot 5 = IsEditor (model-name mode query)

#include <string.h>

#include "Models.h"   // cModel spine (this TU is its LR2.MAP home; def moved to the shared header 2026-07-20)

// ---- cModel::Read scaffolding (the model-load factory streams a .MDL file's chunks) ----
#include "Renderer.h"   // cRenderer::SetDelayedTextureLoading (Read's delayed-tex bracket)
#include "File.h"        // cFile (ctor/Read/SeekCurrent/CloseFile/~) — Read streams the .MDL chunks
#include "CollisionSystem.h"   // cCollisionShell::Read, Copy
#include <string.h>      // (kept for parity with the OG's inline string ops)


// cRenderSkin — canonical definition lives in SkinProcess.h (its own TU's home). This was a .cpp-LOCAL
// duplicate until 2026-08-01; the spine ratchet flagged it as soon as the real header appeared.
#include "SkinProcess.h"   // cRenderSkin (ctor 0x004e7f10 parses the SKN0 chunk against the model)

// MyPrintf — global debug printf (declared-only, cdecl varargs).
#include "DebugHandling.h"

const float cModel::MAX_RADIUS = 10000.0f;   // 0x00535458 (LR2.MAP)
// The .MDL debug format string used by the collision-regen path (@0x00549bdc).

// cModel::ReplaceTexture(oldId, newId)  (OG 0x004a95b0, 0x7e bytes) — PS2 cModel::ReplaceTexture 0x20cb40.
// For every render group of every detail level, rewrite each texstage slot whose texture id equals oldId
// (or every slot, when oldId == -1) to newId. Walks the texstage entries back-to-front.
void cModel::ReplaceTexture(int oldId, int newId)
{
    for (int i = 0; i < m_detailCount; ++i) {
        int n = m_detailLevels[i].groupCount;
        cRenderGroup *group = m_detailLevels[i].groups;
        for (; n > 0; --n, ++group) {
            for (int j = group->m_textureBlends.m_count - 1; j >= 0; --j) {
                short &texture = group->m_textureBlends.m_blends[j].m_state.m_texture;
                if (oldId == -1 || texture == oldId)
                    texture = (short)newId;
            }
        }
    }
}

// cModelFileInfo::IsModelSame(name)  (OG 0x004a7900, 0x91 bytes) — PS2 cModelFileInfo::IsModelSame 0x20a3d0.
// mode 0: plain case-insensitive whole-string match against the record name @+4. Otherwise: a
// case-insensitive PREFIX match of length strlen(name), accepted when the lengths are equal, or when the
// record name ends in '~' and is exactly one char longer (a truncation wildcard).
int cModelFileInfo::IsModelSame(const char *otherName)
{
    if (cApplication::GetApp()->IsEditor() == 0)
        return CompareIgnoringCase(otherName, this->name) == 0;
    int nameLen = (int)strlen(otherName);
    int recLen = (int)strlen(this->name);
    if (CompareIgnoringCase(otherName, this->name, (size_t)nameLen) == 0) {
        if (nameLen == recLen)
            return 1;
        if (this->name[recLen - 1] == '~' && nameLen == recLen - 1)
            return 1;
    }
    return 0;
}

// 0x004a79a0. LR2.MAP StoreNewRecord__14cModelFileInfoFP6cModelPCc;
// PAL Read 0x20a860 inlines the model assignment, strcpy, and initial reference.
void cModelFileInfo::StoreNewRecord(cModel *newModel, const char *newName)
{
    this->model = newModel;
    strcpy(this->name, newName);
    refcount = 1;
}

// 0x004a79e0. LR2.MAP GetLoadedModelPointer; inlined into PAL Read.
cModel *cModelTracker::GetLoadedModelPointer(const char *name)
{
    for (unsigned int i = 0; i < (unsigned int)count; ++i) {
        if (entries[i].model == 0)
            return 0;
        if (entries[i].IsModelSame(name))
            return entries[i].model;
    }
    return 0;
}

// 0x004a7a30. LR2.MAP StoreNewModel; PAL Read scans the same 512 slots.
void cModelTracker::StoreNewModel(cModel *model, const char *name)
{
    unsigned int i;
    for (i = 0; i < 512; ++i) {
        if (entries[i].model == 0)
            break;
    }
    entries[i].StoreNewRecord(model, name);
    ++count;
}

// 0x004a7b20. LR2.MAP AddNewReference; inlined into the PAL Read cache hit.
void cModelTracker::AddNewReference(cModel *model)
{
    unsigned int i;
    for (i = 0; i < (unsigned int)count; ++i) {
        if (entries[i].model == model)
            break;
    }
    ++entries[i].refcount;
}

cModelTracker gModelTracker;   // 0x00579168

// cModel::FinaliseRenderGroups()  (OG 0x004a9020, 0x50 bytes) — PS2 cModel::FinaliseRenderGroups 0x20c010.
// For every render group of every detail level, hand the group record to the manager (slot 18) to finalise
// its platform buffers. detailCount@+0x20 is re-read each outer pass (aliased across the manager vcall).
void cModel::FinaliseRenderGroups()
{
    for (int i = 0; i < m_detailCount; ++i) {
        cRenderGroup *group = m_detailLevels[i].groups;
        int count = m_detailLevels[i].groupCount;
        for (int j = 0; j < count; ++j, ++group)
            gpRenderer->FinaliseRenderGroup(*group);
    }
}

// cModel::Read(name, a, b, c)  (OG 0x004a7d40, 0x373 bytes; PS2 cModel::Read 0x20a860) — the model-load factory.
// STATIC. When caching is enabled (b==0) a cached copy is ref-bumped and returned. Otherwise allocate + default-
// init the model header ('MDL2' magic @+0, +0x24=1, rest zeroed), open the .MDL file, and stream its chunk list:
// SHA0 -> ReadShadowInfo, SKN0 -> build a cRenderSkin @+0x18 and recentre the 8 shadow verts about their AABB
// centre, COLD (only when a==1) -> ReadCollisionData (a 0 result flags a regen). Finalise the render groups,
// optionally ask the app to regenerate collision, register the model in the cache (b==0), and return it.
// The staged Vector midpoint and inferred reading-completion flag reproduce the PC's float stores
// and shared read head. Source-shape evidence: docs/evidence/render/ModelLoading.md.
cModel *cModel::Read(const char *name, int a, int b, int c)
{
    cModel *m;
    if (b == 0) {
        m = gModelTracker.GetLoadedModelPointer(name);
        if (m != 0) {
            gModelTracker.AddNewReference(m);
            return m;
        }
    }
    m = new cModel;
    int ok;
    cFile file(name, (FileAccessType)0, &ok);
    if (ok == 0)
        return 0;
    gpRenderer->SetDelayedTextureLoading(1);
    m->ReadModel(name, file, b, c);
    int colFail = 0;
    unsigned int tag, size;
    bool reading = true; // [inferred] ordinary chunk-reader completion state
    while (reading) {
        cFileRecord<4> tagRecord(file);
        tag = tagRecord.Unsigned();
        if (tagRecord.found == 0 || tag == 0) {
            reading = false;
            continue;
        }
        cFileRecord<4> sizeRecord(file);
        size = sizeRecord.Unsigned();
        if (sizeRecord.found == 0) {
            reading = false;
            continue;
        }
        switch (tag) {
        case 0x30414853: {                            // 'SHA0'
            m->ReadShadowInfo(file, 0x30414853, (int)size);
            break;
        }
        case 0x304e4b53: {                     // 'SKN0'
            m->m_skin = new cRenderSkin(m, file);
            Vector *verts = m->m_boundingBox ? m->m_boundingBox->m_corners : 0;
            if (verts != 0) {
                Vector low(2147483647.0f, 2147483647.0f, 2147483647.0f);
                Vector high(-2147483647.0f, -2147483647.0f, -2147483647.0f);
                int i;
                for (i = 0; i < 8; ++i) {
                    const Vector &corner = verts[i];
                    if (low.x > corner.x) low.x = corner.x;
                    if (low.y > corner.y) low.y = corner.y;
                    if (low.z > corner.z) low.z = corner.z;
                    if (high.x < corner.x) high.x = corner.x;
                    if (high.y < corner.y) high.y = corner.y;
                    if (high.z < corner.z) high.z = corner.z;
                }
                Vector centre = high;
                centre.x -= low.x; centre.y -= low.y; centre.z -= low.z;
                centre.x *= 0.5f; centre.y *= 0.5f; centre.z *= 0.5f;
                centre += low;
                for (i = 0; i < 8; ++i) {
                    verts[i].x -= centre.x;
                    verts[i].y -= centre.y;
                    verts[i].z -= centre.z;
                }
            }
            break;
        }
        case 0x444c4f43:
          if (a == 1) {           // 'COLD' (collision, only when requested)
            if (m->ReadCollisionData(file, 0x444c4f43, (int)size) == 0)
                colFail = 1;
          } else {
            file.SeekCurrent((int)size);
          }
          break;
        default:
            file.SeekCurrent((int)size);
            break;
        }
    }
    file.CloseFile();
    gpRenderer->SetDelayedTextureLoading(0);
    m->FinaliseRenderGroups();
    if (colFail) {
        MyPrintf("Regenerate Collision for Model %s.", name);
        cApplication::GetApp()->RegenerateCollisionData(name, m);
    }
    if (b == 0)
        gModelTracker.StoreNewModel(m, name);
    return m;
}

// cModel::ResetCollData(void* shell, int size)  (OG 0x004a7d00, 0x3b bytes; oracle
// `ResetCollData__6cModelFP15cCollisionShellUi`. PC-outlined, PS2 inlines it into
// ReadCollisionData) — free any existing collision shell (@+0x40) through the collision system, then store the new
// shell and its size (@+0x44).
void cModel::ResetCollData(void *shell, int size)
{
    if (m_collShell != 0)
        cCollisionSystem::FreeMemory(m_collShell);
    m_collShell = (cCollisionShell *)shell;
    m_collSize = (unsigned int)size;
}

// cModel::ReadCollisionData(cFile&, tag, size)  (OG 0x004a80c0, 0x71 bytes; PS2 cModel::ReadCollisionData 0x20ad90) —
// consume a COLD chunk: drop any existing collision shell, and (for a non-empty COLD chunk) allocate `size` bytes,
// stream the shell in, and build the shell from it. Returns 2 for an empty chunk, 0 for a damaged one.
int cModel::ReadCollisionData(cFile &f, unsigned tag, int size)
{
    ResetCollData(0, 0);
    if (tag != 0x444c4f43)                 // 'COLD'
        return 0;
    if (size == 0)
        return 2;
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    void *chunk = ms->GetMemory((size_t)size, "Temporary collision data");
    f.Read(chunk, size, 1);
    m_collShell = cCollisionShell::Read(chunk, size, m_collSize);
    ms->FreeMemory(chunk);
    return m_collShell != 0;
}

// cModel::SetShadowable(enable, name, flag)  (OG 0x004a9630, 0x4f bytes) — PS2 cModel::SetShadowable 0x20cbf0.
// enable==0 tears down existing shadow info; otherwise (re)build it, but force flag off if the manager
// reports shadow volumes unavailable (slot 100). On a solid-shadow build (flag==1) mark the model @+4.
void cModel::SetShadowable(int enable, const char *name, int flag)
{
    if (enable != 0) {
        if (gpRenderer->UsesShadowVolumes() == 0)
            flag = 0;
        ProduceShadowInfo(flag, name);
        if (flag == 1)
            m_solidShadow = 1;
    } else {
        DeleteShadowInfo();
    }
}

// cModelResources::Initialise(int,int) — OG 0x4a9710. Store the texture/material counts (@+4/+6) and
// allocate the (numTex+numMat) u16 ID table @+0, tagged "Model resources".
void cModelResources::Initialise(int numTextures, int numMaterials)
{
    m_numTextures = (short)numTextures;
    m_numMaterials = (short)numMaterials;
    cMemorySystem *m = cMemorySystem::GetMemorySys();
    m_ids = (short *)m->GetMemoryHigh((size_t)(((int)m_numMaterials + (int)m_numTextures) * 2), "Model resources");
}

// cModelResources::Shutdown() — OG 0x4a9750. Free the ID table (if allocated) then Reset the header.
void cModelResources::Shutdown()
{
    if (m_ids != 0) {
        cMemorySystem *m = cMemorySystem::GetMemorySys();
        m->FreeMemory(m_ids);
    }
    Reset();
}

// cModelResources::UnloadResources() — OG 0x4a9770. Release every material then every texture back to the
// global resource manager, then clear the counts. (Keeps the ID table allocated; Shutdown frees that.)
void cModelResources::UnloadResources()
{
    if (m_ids != 0) {
        int i = m_numMaterials;
        while (--i >= 0)
            gpRenderer->UnloadMaterial(GetMaterial(i));
        int j = m_numTextures;
        while (--j >= 0)
            gpRenderer->UnloadTexture(GetTexture(j), 1);
        m_numMaterials = 0;
        m_numTextures = 0;
    }
}

// cModelResources::GetTexture(int) const — OG 0x4a97e0. base[index] from the ID table @+0.
int cModelResources::GetTexture(int index) const
{
    short *base = m_ids;
    return base[index];
}

// cModelResources::GetMaterial(int) const — OG 0x4a97f0. base[matBase@+4 + index] (materials follow the
// textures in the same table).
int cModelResources::GetMaterial(int index) const
{
    return m_ids[m_numTextures + index];
}

// cModelResources::SetTexture(int,int) — OG 0x4a9810. base[index] = (short)id.
void cModelResources::SetTexture(int index, int id)
{
    short *base = m_ids;
    base[index] = (short)id;
}

// cModelResources::SetMaterial(int,int) — OG 0x4a9830. base[matBase@+4 + index] = (short)id.
void cModelResources::SetMaterial(int index, int id)
{
    m_ids[m_numTextures + index] = (short)id;
}

// cModelResources::Reset() — OG 0x4a97d0. Clear the table ptr@+0 and the two shorts @+6/+4.
void cModelResources::Reset()
{
    m_ids = 0;
    m_numMaterials = 0;
    m_numTextures = 0;
}

// Absolute value of a float with its sign bit masked off. Name [inferred].
static inline float ModelsAbs(float value)
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

// Two vectors equal within 0.0001. Name [inferred]; expanded in CopyWithOffset with a zero vector on the left, which is
// why each component of the offset is negated first (0x004a933b).
static inline int IsSameVector(const Vector &a, const Vector &b)
{
    return ModelsAbs(a.x - b.x) <= 0.0001f && ModelsAbs(a.y - b.y) <= 0.0001f &&
           ModelsAbs(a.z - b.z) <= 0.0001f;
}

// cRenderGroup::CopyWithOffset(const cRenderGroup &, const Vector &)  (OG 0x004a9300, 0x276 bytes; PS2 0x0020c5b0) --
// copy a group and give it vertex and index buffers of its own. With an offset the new vertices are moved by it; the
// vertex buffer is made modifiable for that and then gets the setting of the first one.
cRenderGroup &cRenderGroup::CopyWithOffset(const cRenderGroup &o, const Vector &off)
{
    fmemcpy(this, &o, sizeof(cRenderGroup));
    if (fc != 0) {
        if (IsSameVector(Vector(0.0f, 0.0f, 0.0f), off)) {
            fc = gpRenderer->CreateVertexBuffer((unsigned int)fc->GetFlags(), fc->GetNumVertices(), fc->GetNumTextureCoords(),
                                                fc->m_modifiable);
            fc->AddVertices(*o.fc, 0);
        } else {
            fc = gpRenderer->CreateVertexBuffer((unsigned int)fc->GetFlags(), fc->GetNumVertices(), fc->GetNumTextureCoords(), 1);
            fc->AddVertices(*o.fc, 0);
            if (fc->Open(0, fc->GetNumVertices(), 0, 0) == 1) {
                fc->SetVertex(0);
                for (int i = 0; i < fc->GetNumVertices(); i++) {
                    Vector *vertex = fc->GetVector();
                    *vertex += off;
                    fc->SetNextVertex();
                }
                fc->Close(1);
            }
            fc->SetModifiable(fc->m_modifiable);
        }
    }
    if (f10 != 0) {
        f10 = gpRenderer->CreatePrimitiveBuffer(o.f10->GetType(), o.f10->GetNumIndices());
        if (f10->Open(0, o.f10->GetNumIndicesUsed(), 1) == 1) {
            f10->AddIndices(o.f10->GetIndices(), o.f10->GetNumIndicesUsed());
            f10->Close(1, 1);
        }
    }
    if (m_bumpVectors != 0)
        m_bumpVectors = 0;
    gpRenderer->FinaliseRenderGroup(*this);
    return *this;
}

// cRenderGroup::operator=(const cRenderGroup&) — OG 0x4a9580. Assignment is a zero-offset copy: build a
// Vector(0,0,0) on the stack and forward to CopyWithOffset(other, zero), returning its result.
// PS2 twin __as__12cRenderGroupFRC12cRenderGroup 0x20cb10 (identical: zero Vector then call CopyWithOffset).
cRenderGroup &cRenderGroup::operator=(const cRenderGroup &o)
{
    Vector zero(0.0f, 0.0f, 0.0f);
    return CopyWithOffset(o, zero);
}

// cRenderGroup::~cRenderGroup() — OG 0x4a7cc0 (non-deleting RealDtor; PS2 __dt__12cRenderGroupFv 0x20a750).
// Free the id buffer @+8 (via the memory system), then Delete each live polymorphic sub-resource
// @+0x10 then @+0xc (the last is a tail-call). ICF-fold hub: same-shaped dtors in other TUs (terrain
// sTerrMip4Accel::Dtor, FlameTrail) fold onto this address and alias it.
cRenderGroup::~cRenderGroup()
{
    if (m_bumpVectors != 0) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(m_bumpVectors);
    }
    if (f10 != 0)
        f10->Delete();
    if (fc != 0)
        fc->Delete();
}

// cDetailLevel::cDetailLevel() — OG 0x4a8ec0. Zero the three dword fields @+8/+0xc/+0x10.
cDetailLevel::cDetailLevel()
{
    groupCount = 0;
    groupData = 0;
    groups = 0;
}

// cDetailLevel::Delete()  (OG 0x004a7c60, 0x5a bytes; PS2 Delete__12cDetailLevelFv) — release the two
// owned arrays and reset the count. The pairing with the ctor is exact: the ctor zeroes +8/+0xc/+0x10 and
// this frees +0x10 and +0xc, then zeroes +8. The +0x10 array is cRenderGroup[] (0x3c stride, and it HAS a
// destructor, so new[] left an element count in the cookie at p-4 and delete[] walks the array backwards
// before freeing p-4); the +0xc array's element type has no destructor, so its delete[] degenerates to a
// bare operator delete on the pointer itself. Callees: cRenderGroup::~cRenderGroup 0x004a7cc0 and
// operator delete 0x004a41b0. Sole caller: cModel::~cModel's LOD walk (Models.cpp ~1096).
void cDetailLevel::Delete()
{
    if (groups != 0) {
        delete[] groups;
        groups = 0;
    }
    if (groupData != 0) {
        ::operator delete(groupData);
        groupData = 0;
    }
    groupCount = 0;
}



// ============================================================================
// cModel::ReadModel — the .MDL model-geometry parser (OG 0x004a8140, 0xcfc = 3324 bytes;
// PS2 cModel::ReadModel 0x0020ae70). The last and by far the largest cModel::Read callee.
// ============================================================================
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys/GetMemory/FreeMemory — the temp texture/vertex tables
#include <math.h>

// The render/resource god-object viewed through ITS vtable (the same singleton @0x549dfc as gpRenderer /
// gpRenderer / gpRenderer). ReadModel threads ~9 slots through it; only those carry real signatures
// (placeholder virtual view). Slot index = vtable byte offset / 4. PS2 threads the
// identical calls through a +0x4f8 sub-object at slot = PC-slot + 8; on PC they are direct gpRenderer vcalls.
//   0x44 s17  build the vertex/render buffer      0x48 s18  finalise a render group
//   0x70 s28  texture-state query (detail pass)   0x74 s29  texture-valid query (colour pass)
//   0x78 s30  is-texture-loaded query             0x100 s64 make a primitive (index) buffer
//   0x110 s68 vertex-format flag                  0x15c s87 collision-embed (G2G) chunk handler
//   0x164 s89 make an index buffer (colour path)
#include "Textures.h"        // cMaterialProps/cShadeProps and renderer material overload

// One serialized texture record in the .MDL table (0x108-byte stride).
struct sModelBitmapRecord {
    char name[0x100];
    int mapType;       // +0x100
    int sourceIndex;   // +0x104; self-index means this record owns the texture load
};
static_assert(sizeof(sModelBitmapRecord) == 0x108, "the table is read as a whole");

// cBoundingBox::CalculateCircular 0x004a8ed0 is a header inline (RenderObject.h).

// .MDL bounding-box math (declared-only; behavioural — reconstructed as an x87-FP floor). RotAnglesToMatrix
// builds the box orientation from a single yaw angle; each of the 8 corners is transformed by it; the
// circular (bounding-sphere) radius is the half-diagonal length; CalculateCircular finalises the box.
// cModel::ReadModel(name, f, b, c)  (OG 0x004a8140; PS2 cModel::ReadModel 0x0020ae70). Streams the body of a
// .MDL file into `this`: header + version-gated bounding box, the texture table (loading each bitmap through
// the renderer), the cModelResources id tables, the material list, and the GE0/GE1 render-group tree (detail
// levels -> render groups -> per-group texstage remap + vertex/index buffers). `b` (param4) seeds the per-group
// colour flag; `c` (param5) rides through to the collision-embed handler; `name` is unused by the parser.
// Not matched (61 %; 92 % with registers and stack slots left out): retail keeps `this` and the file on the stack from
// the texture loop on, ours holds them in ebx and ebp.
// See docs/evidence/render/ModelLoading.md.
// CalculateBoundingBox__6cModelFR6VectorR6VectorR6VectorRf in LR2.MAP (stripped on PS2; parameter names [inferred]):
// the eight corners of a box turned about y and moved, then its centre and radius. Expanded in ReadModel, its one use.
inline void cModel::CalculateBoundingBox(Vector &low, Vector &high, Vector &offset, float &angle)
{
    Matrix orientation;
    orientation.RotAnglesToMatrix(Vector(0.0f, angle, 0.0f));
    cBoundingBox *box = m_boundingBox;
    box->m_corners[0] = Vector(low.x, high.y, low.z);
    box->m_corners[1] = Vector(low.x, low.y, low.z);
    box->m_corners[2] = Vector(high.x, high.y, low.z);
    box->m_corners[3] = Vector(high.x, low.y, low.z);
    box->m_corners[4] = Vector(low.x, high.y, high.z);
    box->m_corners[5] = Vector(low.x, low.y, high.z);
    box->m_corners[6] = Vector(high.x, high.y, high.z);
    box->m_corners[7] = Vector(high.x, low.y, high.z);
    for (int i = 0; i < 8; i++) {
        box->m_corners[i] *= orientation;
        box->m_corners[i] += offset;
    }
    box->m_centre = box->m_corners[6];
    box->m_centre -= box->m_corners[1];
    box->m_centre *= 0.5f;
    box->m_unk70 = box->m_centre.GetLengthSquared() > 0.0f ? (float)sqrt(box->m_centre.GetLengthSquared()) : 0.0f;
    box->m_centre += box->m_corners[1];
    box->CalculateCircular();
}

// The records of a model file. They are the structures of the 32-bit original with its pointers, which mean nothing in a file.
static Vector ReadVector(cFileReader &file)
{
    float x = file.Float(), y = file.Float(), z = file.Float();
    return Vector(x, y, z);
}

static sColour ReadColour(cFileReader &file)
{
    sColour colour;
    colour.r = file.Float();
    colour.g = file.Float();
    colour.b = file.Float();
    colour.a = file.Float();
    return colour;
}

static cRGBA ReadRGBA(cFileReader &file)
{
    cRGBA colour;
    colour.r = file.Byte();
    colour.g = file.Byte();
    colour.b = file.Byte();
    colour.a = file.Byte();
    return colour;
}

static void ReadMaterial(cFile &file, cMaterialProps &material)
{
    cFileRecord<0x58> record(file);
    material.props.m_colour0 = ReadColour(record);
    material.props.m_colour10 = ReadColour(record);
    material.props.m_colour20 = ReadColour(record);
    material.props.m_lightColour = ReadColour(record);
    material.props.m_unknown40 = record.Float();
    material.props.m_unknown44 = record.Float();
    material.props.m_blendMode = record.Int();
    record.Bytes(material.name, sizeof(material.name));
    material.animator = 0;
}

static void ReadShadeProps(cFile &file, cShadeProps &shade)
{
    cFileRecord<0x1c> record(file);
    shade.f00 = record.Int();
    shade.f04 = ReadRGBA(record);
    shade.f08 = ReadRGBA(record);
    shade.f0c = ReadRGBA(record);
    shade.f10 = record.Float();
    shade.f14 = record.Float();
    shade.f18 = record.Float();
}

// Returns whether positions of the groups follow.
static bool ReadDetailLevel(cFile &file, cDetailLevel &level)
{
    cFileRecord<0x14> record(file);
    level.f0 = record.Int();
    level.f4 = record.Int();
    level.groupCount = record.Int();
    return record.Unsigned() != 0;
}

static void ReadRenderGroup(cFile &file, cRenderGroup &group)
{
    cFileRecord<0x3c> record(file);
    group.f0 = record.Word();
    group.f2 = record.Word();
    group.f4 = record.Word();
    group.m_flags.SetWord(record.Word());
    record.Skip(3 * 4);
    group.m_bumpVectors = 0;
    group.SetVertexBuffer(0);
    group.SetPrimitiveBuffer(0);
    cTextureBlends &blends = group.m_textureBlends;
    blends.m_mapTypes = record.Unsigned();
    blends.m_count = record.Short();
    blends.m_b6 = record.Byte();
    blends.m_b7 = record.Byte();
    for (cTextureBlend &blend : blends.m_blends) {
        blend.m_mapType = record.Int();
        blend.m_state.m_texture = record.Short();
        blend.m_state.m_b6 = record.Byte();
        blend.m_state.m_b7 = record.Byte();
    }
}

static void ReadVertexFormat(cFile &file, cSourceVertexBuffer &vertices)
{
    cFileRecord<0x28> record(file);
    vertices.offset00 = record.Int();
    vertices.offset04 = record.Int();
    vertices.offset08 = record.Int();
    vertices.offset0c = record.Int();
    vertices.size10 = record.Int();
    vertices.count14 = record.Int();
    vertices.flags18 = record.Word();
    vertices.field1a = record.Word();
    vertices.m_ownsData = 0;
    vertices.m_unknown1e = 0;
    vertices.m_data = 0;
    vertices.m_currentVertex = 0;
}

// The colours are single bytes, everything else in a vertex is floats.
static void ConvertVertices(cSourceVertexBuffer &vertices)
{
    int flags = vertices.GetFlags();
    for (int i = 0; i < vertices.GetNumVertices(); i++) {
        char *vertex = vertices.GetVertexOffset(i);
        if (flags & 1)
            ConvertFileInts(vertex + vertices.offset00, 3);
        if (flags & 2)
            ConvertFileInts(vertex + vertices.offset04, 3);
        if (flags & 8)
            ConvertFileInts(vertex + vertices.offset0c, (size_t)(vertices.count14 * 2));
    }
}

inline void cModel::AllocateRenderGroups(int level, int count)
{
    DetailLevel(level).groups = new cRenderGroup[(size_t)count];
}

void cModel::ReadModel(const char *, cFile &file, int dynamic, int c)
{
    int platformGeometry = 0;
    unsigned tag;
    int size;

    m_magic = (unsigned)ReadFileInt(file);
    if (m_magic >= 0x314c444d) { // "MDL1"
        size = ReadFileInt(file);
    }
    cFileRecord<16> header(file);
    m_unknown34 = header.Int();
    m_unknown38 = header.Int();
    m_unknown3c = header.Int();
    m_radius = header.Float();

    if (m_magic >= 0x314c444d) {
        m_referenceCount = ReadFileInt(file);
        if (ReadFileInt(file) != 0) {
            m_boundingBox = new cBoundingBox;
            cFileRecord<0x28> extent(file);
            Vector low = ReadVector(extent), high = ReadVector(extent), offset = ReadVector(extent);
            float angle = extent.Float();
            CalculateBoundingBox(low, high, offset, angle);
        }
        char spare[0x40];
        file.Read(spare, 0x40, 1);
    } else {
        m_referenceCount = 0;
    }

    // The textures, through a table of names.
    int numTextures = ReadFileInt(file);
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    sModelBitmapRecord *bitmaps = (sModelBitmapRecord *)memory->GetMemory(
        (size_t)numTextures * sizeof(sModelBitmapRecord), "Temporary model bitmaps");
    memory = cMemorySystem::GetMemorySys();
    int *textures = (int *)memory->GetMemory((size_t)(numTextures * 4), "Temporary model bitmap indices");
    file.Read(bitmaps, (int)((size_t)numTextures * sizeof(sModelBitmapRecord)), 1);
    int i;
    for (i = 0; i < numTextures; i++) {
        ConvertFileInts(&bitmaps[i].mapType, 1);
        ConvertFileInts(&bitmaps[i].sourceIndex, 1);
        if (gpRenderer->IsEffectAvailable((eMapType)bitmaps[i].mapType) == 1) {
            if (bitmaps[i].sourceIndex == i)
                textures[i] = gpRenderer->LoadTexture(bitmaps[i].name, bitmaps[i].mapType, -1, 1, 1);
            else {
                // Some models name a texture their table does not have; the original used the memory behind it.
                int source = bitmaps[i].sourceIndex;
                textures[i] = gpRenderer->LoadTexture(bitmaps[i].name, bitmaps[i].mapType, source >= 0 && source < i ? textures[source] : -1,
                                                      1, 1);
            }
        } else {
            textures[i] = -1;
        }
    }
    int numMaterials = ReadFileInt(file);
    m_resources.Initialise(numTextures, numMaterials);
    for (i = 0; i < numTextures; i++)
        m_resources.SetTexture(i, textures[i]);
    cMemorySystem::GetMemorySys()->FreeMemory(textures);
    cMemorySystem::GetMemorySys()->FreeMemory(bitmaps);

    for (i = 0; i < numMaterials; i++) {
        cShadeProps shade;
        cMaterialProps props;
        if (m_magic >= 0x324c444d) { // "MDL2"
            ReadMaterial(file, props);
        } else {
            ReadShadeProps(file, shade);
            props.Convert(shade);
        }
        m_resources.SetMaterial(i, gpRenderer->LoadMaterial(&props, 1));
    }

    if (m_magic >= 0x314c444d) {
        tag = (unsigned)ReadFileInt(file);
        size = ReadFileInt(file);
    } else {
        tag = 0x304f4547; // "GEO0"
    }
    if (tag == 0x30473250) { // "P2G0", geometry for one platform
        if (gpRenderer->InitialisePlatformSpecificGeometry(&file, this, tag, size, dynamic, c) != 0)
            platformGeometry = 1;
        else
            file.SeekCurrent(size);
        tag = (unsigned)ReadFileInt(file);
        size = ReadFileInt(file);
    }

    if (tag == 0x304f4547 || tag == 0x314f4547) { // "GEO0", "GEO1"
        m_detailCount = ReadFileInt(file);
        AllocateDetailLevels(m_detailCount);
        for (int level = 0; level < m_detailCount; level++) {
            int numGroups;
            if (tag == 0x314f4547) {
                bool hasPositions = ReadDetailLevel(file, DetailLevel(level));
                numGroups = DetailLevel(level).groupCount;
                if (hasPositions) {
                    DetailLevel(level).groupData = new Vector[(size_t)numGroups];
                    file.Read(DetailLevel(level).groupData, (int)((size_t)numGroups * sizeof(Vector)), 1);
                    ConvertFileInts(DetailLevel(level).groupData, (size_t)(numGroups * 3));
                }
            } else {
                numGroups = ReadFileInt(file);
                DetailLevel(level).groupCount = numGroups;
            }
            AllocateRenderGroups(level, numGroups);
            cRenderGroup *group = DetailLevel(level).groups;

            for (int g = 0; g < numGroups; g++, group++) {
                cTextureBlends &blends = group->m_textureBlends;
                int changes = dynamic;
                int stage;
                int modified = 0;
                ReadRenderGroup(file, *group);
                for (stage = 0; stage < blends.m_count; stage++) {
                    if (gpRenderer->DoesMapTypeModifyVertices(blends.m_blends[stage].m_mapType) == 1)
                        modified = 1;
                    if (blends.m_blends[stage].m_state.m_texture != -1)
                        blends.m_blends[stage].m_state.m_texture =
                            (short)m_resources.GetTexture(blends.m_blends[stage].m_state.m_texture);
                }
                if (modified == 1)
                    changes = 1;
                group->SetMaterial(m_resources.GetMaterial((short)group->f4));

                // The coordinate set of each stage: 15 stands for none, and the first free one is taken.
                for (stage = 0; stage < blends.m_count; stage++)
                    if (gpRenderer->DoesMapTypeHaveCoordSet(blends.m_blends[stage].m_mapType) == 0)
                        blends.m_blends[stage].m_state.m_b6 = 0xf;
                int highest = 0;
                for (short used = 0; used < blends.m_count; used++) {
                    int set = blends.m_blends[used].m_state.m_b6 & 0xf;
                    if (set != 0xf && set > highest)
                        highest = set;
                }
                blends.m_b7 = (unsigned char)(highest + 1);
                for (stage = 0; stage < blends.m_count; stage++) {
                    cTextureBlend &blend = blends.m_blends[stage];
                    int set = 0;
                    if (gpRenderer->DoesMapTypeHaveCoordSet(blend.m_mapType) == 1) {
                        set = blend.m_state.m_b6 & 0xf;
                        if (set == 0xf) {
                            for (set = 0; set < 4; set++) {
                                int other;
                                for (other = 0; other < blends.m_count; other++)
                                    if ((blends.m_blends[other].m_state.m_b6 & 0xf) == set)
                                        break;
                                if (other == blends.m_count)
                                    break;
                            }
                            if (set >= (char)blends.m_b7)
                                blends.m_b7 = (unsigned char)(set + 1);
                        }
                    }
                    blend.m_state.m_b6 = (unsigned char)set;
                }

                cSourceVertexBuffer source;
                ReadVertexFormat(file, source);
                if (platformGeometry == 1) {
                    file.SeekCurrent(source.GetNumVertices() * source.GetVertexSize());
                    group->SetVertexBuffer(0);
                    source.m_data = 0;
                    source.m_ownsData = 0;
                } else {
                    int vertexSize = source.GetVertexSize();   // loaded before the call, 0x004a8ada
                    cMemorySystem *vertexMemory = cMemorySystem::GetMemorySys();
                    source.m_data = (char *)vertexMemory->GetMemory((size_t)(source.GetNumVertices() * vertexSize), "Temporary vertex buffer");
                    source.m_ownsData = 0;
                    file.Read(source.m_data, source.GetNumVertices() * source.GetVertexSize(), 1);
                    ConvertVertices(source);
                    int flags = gpRenderer->GetAdditionalVertexFlags(blends.m_mapTypes);
                    group->SetVertexBuffer(gpRenderer->CreateVertexBuffer(
                        (unsigned int)(source.GetFlags() | flags), source.GetNumVertices(), (char)blends.m_b7, changes));
                    group->GetVertexBuffer()->AddVertices(source, 0);
                    vertexMemory = cMemorySystem::GetMemorySys();
                    vertexMemory->FreeMemory(source.m_data);
                }

                int type;
                int numIndices;
                if (m_magic >= 0x314c444d) {
                    cFileRecord<12> indexHeader(file);
                    indexHeader.Skip(4);
                    type = indexHeader.Int();
                    numIndices = indexHeader.Int();
                    switch (type) {
                    case 0: group->SetNumPrimitives((numIndices / 3)); break;
                    case 1:
                    case 2: group->SetNumPrimitives((numIndices - 2)); break;
                    case 3: group->SetNumPrimitives((numIndices / 2)); break;
                    case 4: group->SetNumPrimitives((numIndices - 1)); break;
                    case 5: group->SetNumPrimitives(numIndices); break;
                    }
                } else {
                    type = ReadFileInt(file);
                    numIndices = group->GetNumIndices((ePrimitiveType)type);
                }

                if (platformGeometry == 1) {
                    unsigned short *geometry = gpRenderer->GetPlatformSpecificGeometry(m_unknown1c, level, g);
                    file.SeekCurrent(numIndices * 2);
                    group->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer((ePrimitiveType)6, 0));
                    group->GetPrimitiveBuffer()->indexBase = geometry;
                } else {
                    group->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer((ePrimitiveType)type, numIndices));
                    cPrimitiveBuffer *primitives = group->GetPrimitiveBuffer();
                    if (primitives->Open(0, numIndices, 1) == 1) {
                        primitives->AddIndicesFromFile(file, numIndices);
                        primitives->Close(1, 1);
                    }
                }
                gpRenderer->FinaliseRenderGroup(*group);
                if (blends.m_mapTypes & 8)
                    m_solidShadow = 1;
            }
        }
    }
    m_fadeGroups = GetDetailLevel(3);
}

// cModelTracker::DeleteModel(cModel*)  (OG 0x004a7a70, 0xaf bytes; PS2 0x0020a4b0) — find the model's entry,
// drop a reference; if it was the last (refcount < 2) remove the entry (compacting the array down over it),
// null the vacated slot, and free the model. Returns 1 if freed, 0 if only the refcount dropped.
int cModelTracker::DeleteModel(cModel *model)
{
    unsigned n = (unsigned int)count;
    unsigned i = 0;
    for (; i < n; ++i) {
        if (entries[i].model == model) break;
    }
    if ((unsigned)entries[i].refcount > 1) {
        --entries[i].refcount;
        return 0;
    }
    count = (int)(n - 1);
    for (; i < (unsigned)count; ++i)
        entries[i] = entries[i+1];
    cModelFileInfo *entry = &entries[i];
    entry->model = 0;
    entry->refcount = 0;
    delete model;
    return 1;
}

// cModel::~cModel()  (OG 0x004a7ba0, 0xb1 bytes; PS2 __dt__6cModelFv 0x0020a5c0) -- release everything the
// model owns: the embedded resource block (@+0x2c), the collision shell (@+0x40), the shadow registration,
// the render skin (@+0x18), the detail-level array (@+0x0c, count @+0x20, stride 0x14, walked BACKWARD),
// then hand the model back to the renderer (slot 88) , shut the resource block down and free @+0x14.
// NON-VIRTUAL: the body stores no vtable, so this is the plain real dtor; the ??_G thunk is separate.
// The PS2 twin frees the detail-level array with operator delete[] on (ptr - 0x10) (a GCC array cookie);
// the PC build calls plain operator delete on the pointer itself -- follow the PC.
cModel::~cModel()
{
    m_resources.UnloadResources();
    if (m_collShell != 0) {
        cCollisionSystem::FreeMemory(m_collShell);
        m_collShell = 0;
    }
    SetShadowable(0, 0, 1);
    if (m_skin != 0) {
        delete m_skin;
        m_skin = 0;
    }
    if (m_detailLevels != 0) {
        for (int i = m_detailCount - 1; i >= 0; --i)
            m_detailLevels[i].Delete();
        delete[] m_detailLevels;
    }
    gpRenderer->DeletePlatformSpecificGeometry(this);
    m_resources.Shutdown();
    if (m_boundingBox != 0)
        ::operator delete(m_boundingBox);
}


// PC 0x004a9070 / PAL 0x0020c0d0: copy the flat model header, then
// replace its owned bounding box, detail groups, shadow descriptor and shell.
cModel &cModel::operator=(const cModel &other)
{
    fmemcpy(this, &other, sizeof(cModel));
    if (m_boundingBox) {
        m_boundingBox = new cBoundingBox;
        fmemcpy(m_boundingBox, other.m_boundingBox, sizeof(cBoundingBox));
    }
    m_resources.Reset();
    AllocateDetailLevels(m_detailCount);
    for (int level = 0; level < m_detailCount; ++level) {
        DetailLevel(level).groupCount = other.DetailLevel(level).groupCount;
        AllocateRenderGroups(level, DetailLevel(level).groupCount);
        cRenderGroup *src = other.DetailLevel(level).groups;
        cRenderGroup *dst = DetailLevel(level).groups;
        for (int group = 0; group < DetailLevel(level).groupCount; ++group)
            *dst++ = *src++;
    }
    if (m_shadowInfo) {
        m_shadowInfo = new sShadowInfo;
        *m_shadowInfo = *other.m_shadowInfo;
    }
    if (m_collShell && m_collSize > 0) {
        m_collShell = other.m_collShell->Copy("New Collision Data", m_collSize);
    } else {
        m_collShell = 0;
        m_collSize = 0;
    }
    return *this;
}

#include "CullingPlanes.h"

// PC 0x004a74b0 / PAL 0x00209df0. Two parallel plane arrays; the clipped
// test uses the positive radius and strict <, unlike IsSphereInside below.
int cCullingPlanes::IsSphereClipped(const Vector *pos, float radius)
{
    const Vector *normal = m_normal;
    const Vector *point = m_point;
    while (normal < m_normalEnd) {
        float distance = (pos->x - point->x) * normal->x;
        distance += (pos->y - point->y) * normal->y;
        distance += (pos->z - point->z) * normal->z;
        if (distance < radius)
            return 1;
        ++normal;
        ++point;
    }
    return 0;
}

// cModel::RenderShadowVolume(cRenderObject&) const -- PC 0x004a9680,
// PAL 0x0020cc80. The cCullingPlanes member is header-inline (MAP multidef).
void cModel::RenderShadowVolume(cRenderObject &object) const
{
    if (m_shadowInfo) {
        float radius = m_radius;
        radius += 50.0f;
        if (IsSphereInside(gCurrentCamera->m_cullingPlanes, &object.m_position, radius)) {
            cRenderer *renderer = gpRenderer;
            renderer->shadowCache->Add(RENDER_TYPE_1, &object, 0, 0);
        }
    }
}

// ---------------------------------------------------------------------------------------------------
// PC 0x004a7250 / PAL 0x00209a90: choose the detail level and submit
// material groups through the sorted or grouped render cache.
#include "Object.h"
#include "Textures.h"
float cModel::MipScreenSize = 0.2f; // 0x00549bd8
int cModel::NoMipping = 0;          // 0x0058a170

static inline int SphereClipped(cCamera *camera, const Vector *position, float radius)
{
    return camera->m_cullingPlanes.IsSphereClipped(position, radius);
}

static inline int FirstTexture(cTextureBlends &blends)
{
    cTextureBlend *blend = blends.GetBlend(0);
    if (blend != 0) {
        int id = blend->m_state.m_texture;
        if (id != -1)
            return id;
    }
    return 0;
}

void cModel::Render(cRenderObject &obj)
{
    Vector position;
    int clipped = SphereClipped(gCurrentCamera, &obj.m_position, m_radius);
    obj.m_sphereClip = (unsigned int)clipped & 1;
    int zOrder;
    if (obj.m_bbox != 0)
        zOrder = gpRenderer->GetZOrder(obj.GetCentreOffset());
    else
    {
        float depth = obj.m_depth;
        zOrder = gpRenderer->GetZOrder(depth);
    }
    obj.m_owner->PreRenderFunc();
    int level = obj.m_shadowSignificance < MipScreenSize ? 1 : 0;
    if (NoMipping == 1 && m_radius > 25.0f) level = 0;
    if (level >= m_detailCount) level = m_detailCount - 1;
    cDetailLevel *detail = m_detailLevels + level;
    int fade = FloatBits(obj.m_fadeAmount);
    if (fade != 0) {
        if (m_fadeGroups != 0) detail = m_fadeGroups;
        cRenderGroup *group = detail->groups;
        cRenderGroup *end = group + detail->groupCount;
        const Vector *offset = detail->groupData;
        if (offset != 0) {
            for (; group < end; ++group, ++offset) {
                position = Vector(offset->x + obj.m_position.x,
                                  offset->y + obj.m_position.y,
                                  offset->z + obj.m_position.z);
                int z = gpRenderer->GetZOrder(gCurrentCamera->GetZOrder(&position));
                gpRenderer->AddSorted(RENDER_TYPE_0, &obj, group, z);
            }
        } else {
            for (; group < end; ++group)
                gpRenderer->AddSorted(RENDER_TYPE_0, &obj, group, zOrder);
        }
    } else {
        cRenderGroup *group = detail->groups;
        cRenderGroup *end = group + detail->groupCount;
        for (; group < end; ++group) {
            cMaterial *material = gpRenderer->GetMaterial((short)group->f4);
            if (material->props.m_blendMode != 0)
                gpRenderer->AddSorted(RENDER_TYPE_0, &obj, group, zOrder);
            else
                gpRenderer->groupedCache->Add(RENDER_TYPE_0, &obj, group, FirstTexture(group->m_textureBlends));
        }
    }
}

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

// cModel::RenderDirectly(cRenderObject&) const -- PC 0x004a7510, PAL 0x00209e80.
// Both twins cull before PreRenderFunc, choose the second detail level from shadow significance,
// set the renderer's current object/world matrix, and prepare lights before walking the selected
// groups. The group loop and fade-material save/restore follow the PS2 body; PC uses the same group
// and material offsets with its +4 ABI shift.
void cModel::RenderDirectly(cRenderObject &object) const
{
    int clipped = SphereClipped(gCurrentCamera, &object.m_position, m_radius);
    object.m_owner->PreRenderFunc();

    int level = object.m_shadowSignificance < MipScreenSize ? 1 : 0;
    if (NoMipping == 1 && m_radius > 25.0f)
        level = 0;
    if (level >= m_detailCount)
        level = m_detailCount - 1;

    cDetailLevel *detail = &m_detailLevels[level];
    gpRenderer->currentObject = &object;
    gpRenderer->SetWorldMatrix(&object.m_orientation, &object.m_position);
    if (object.m_bbox != 0) {
        int solidShadow = m_solidShadow;
        float extent = m_boundingBox->m_unk70;
        gpRenderer->SetupLights(object.GetCentreOffset(), extent, solidShadow, object.m_activeLights);
    } else {
        gpRenderer->SetupLights(&object.m_position, object.m_model->m_radius, m_solidShadow, object.m_activeLights);
    }

    cRenderGroup *group;
    cRenderGroup *end;
    if (IsFading(object)) {
        if (m_fadeGroups != 0)
            detail = m_fadeGroups;
        group = detail->groups;
        end = group + detail->groupCount;
        for (; group < end; group++) {
            group->m_flags.m_flag8 = clipped == 0;
            int blendMode;
            float alpha;
            cMaterial *material = gpRenderer->GetMaterial(GetMaterialIndex(*group));
            StartFade(*material, object, blendMode, alpha);
            gpRenderer->ProcessAndRenderGeometry(*group);
            EndFade(*material, blendMode, alpha);
        }
    } else {
        group = detail->groups;
        end = group + detail->groupCount;
        for (; group < end; group++) {
            group->m_flags.m_flag8 = clipped == 0;
            if (!object.m_forcedOverride) {
                gpRenderer->ProcessAndRenderGeometry(*group);
            } else {
                if (object.m_flag5 == 1)
                    gpRenderer->ProcessAndRenderGeometry(*group);

                cTextureBlends oldBlends;
                const cTextureBlend &forcedTexture = object.m_forcedTexture;
                int oldMaterial;
                int forcedMaterial = object.m_forcedMaterial;
                if (forcedMaterial != -1) {
                    oldMaterial = GetMaterialIndex(*group);
                    group->SetMaterial(forcedMaterial);
                }
                if (forcedTexture.m_mapType != -1) {
                    oldBlends = group->m_textureBlends;
                    group->m_textureBlends.Clear();
                    AddBlend(group->m_textureBlends, forcedTexture);
                    gpRenderer->CreateRenderSetup(*group);
                }
                gpRenderer->ProcessAndRenderGeometry(*group);
                if (forcedTexture.m_mapType != -1)
                    group->m_textureBlends = oldBlends;
                if (forcedMaterial != -1)
                    group->SetMaterial(oldMaterial);
            }
        }
    }
}
