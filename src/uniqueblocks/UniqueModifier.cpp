// Unique Modifier.cpp — cLegoUniqueBlocks seat-position query. PS2 twin Unique Modifier.cpp. Backend base.
//
// NEW TU, created 2026-08-12 (tick 14r). status.json had one row owning `src/uniqueblocks/UniqueModifier.cpp`
// and the file did not exist; this is that file. (The screen that nominated it filtered on the DIRECTORY
// having goldens, not the FILE existing — worth tightening.)

#include "UniqueBlocks.h"
#include "Maths.h"           // Vector — the out-parameter and the per-vertex position
#include "Models.h"          // cModel / cDetailLevel — the seat model's group list
#include "RenderGroup.h"     // cRenderGroup (0x3c) — the element walked per seat
#include "MathsConstants.h"

#include "VertexBuffer.h"   // cVertexBuffer: Open/Close, SetVertex/SetNextVertex, GetVector() (slot 22)
#include "Renderer.h"
#include "Texture.h"          // cTexture::m_name

// cLegoUniqueBlocks::FindSeatPosition(int, int, Vector &, int)  (OG 0x00405cf0, 0x1db bytes; PS2 0x002bd770) -- where the
// driver sits on a chassis block: the middle of the first group with the seat texture, at the height of its highest vertex.
// Returns 0 when the block is no chassis or has no such group. `applyOffset` adds the rotation's own seat offset.
int cLegoUniqueBlocks::FindSeatPosition(int block, int seat, Vector &out, int applyOffset)
{
    out = Vector(0.0f, 0.0f, 0.0f);
    sUniqueBlockData *data = &m_blocks[block];
    if (data->type != 0)
        return 0;

    int found = 0;
    cModel *model = data->rot[seat].model;
    int numGroups = model->m_detailLevels->groupCount;
    for (int i = 0; i < numGroups; i++) {
        cRenderGroup *group = &model->m_detailLevels->groups[i];
        int numVertices = UniqueSeatPosTextureExists(group);
        if (numVertices != 0) {
            cVertexBuffer *vb = group->fc;
            found = 1;
            float top = -3.402823466e+38f;
            vb->Open(0, numVertices, 0, 0);
            vb->SetVertex(0);
            for (int v = 0; v < numVertices; v++) {
                Vector *vertex = vb->GetVector();
                out += *vertex;
                if (vertex->y > top)
                    top = vertex->y;
                vb->SetNextVertex();
            }
            vb->Close(0);
            float scale = 1.0f / numVertices;
            out.x *= scale;
            out.y = top;
            out.z *= scale;
            break;
        }
    }

    if (applyOffset && found) {
        Vector offset = m_blocks[block].rot[seat].seatOffset;
        out += offset;
    }
    return found;
}


// ---- MOVED HERE AT t252 from src/uniqueblocks/UniqueBlocks.cpp ----
// LR2.MAP attributes these four to the *Unique Modifier.cpp* compiland, i.e. THIS TU, which already
// owned FindSeatPosition above. Their addresses (0x00404e00, 0x004059a0, 0x00405a00, 0x00405ed0) are
// contiguous with it -- the file they came from looked "interleaved" only because of a 6-byte COMDAT
// accessor elsewhere in its range (see t251).
// They are appended AFTER FindSeatPosition on purpose: it CALLS UniqueSeatPosTextureExists through
// the declaration in include/UniqueBlocks.h, and a definition placed later cannot be inlined into it.
// The preambles below travelled whole -- every symbol they declare is used only by these bodies.
//
// Models.h comes from the source file HEAD, which is shared infrastructure rather than a movable
// block: ShutDownUniqueModelBlocks needs gModelTracker::DeleteModel and sModelDelDtor from it.
// It is included HERE rather than at the top so nothing above this point is affected.
#include "Models.h"   // cModelTracker::DeleteModel (0x4a7a70)

#include "RaceData.h"         // sBrickCreationWrapper: the cars whose bricks are loaded
#include "GameControl.h"      // gTheGameManager: the loading screen
#include "LoadingScreens.h"

// cLegoUniqueBlocks::InitialiseUniqueModelBlocks(int)  (OG 0x00404a40, 0x3b3 bytes; PS2 0x002bbab0) -- load the models
// of the bricks that the two lists and the cars name. Bit 0 of a block's mask asks for the model itself, bits 1..3 for
// its copies turned by that many quarters; those are only made on request, and never for a chassis. The loading bar
// moves from m_progressFrom to m_progressTo, when both are set.
void cLegoUniqueBlocks::InitialiseUniqueModelBlocks(int rotations)
{
    static int BlockMask[0x200];   // 0x00553a50  PS2 BlockMask$1247

    float progress = m_progressTo - m_progressFrom;
    cLoadingScreensManager *loadingScreens = 0;
    if (m_progressFrom >= 0.0f && m_progressTo >= 0.0f)
        loadingScreens = gTheGameManager.m_loadingScreensMgr;

    int i;
    for (i = 0; i < m_numBlocks; i++)
        BlockMask[i] = 0;
    SetUniqueBlockMask(m_maskFile1, BlockMask, -1);
    SetUniqueBlockMask(m_maskFile2, BlockMask, -1);

    if (m_numCars1 + m_numCars2 != 0) {
        for (i = 0; i < m_numCars1 + m_numCars2; i++) {
            sBrickCreationWrapper **cars;
            int index;
            if (i < m_numCars1) {
                cars = m_cars1;
                index = i;
            } else {
                cars = m_cars2;
                index = i - m_numCars1;
            }
            sBrickCreationWrapper *car = cars[index];
            for (int j = 0; j < car->m_lead; j++) {
                BlockMask[car->m_bricks[j].uniqueId] |= 1;
                BlockMask[car->m_bricks[j].uniqueId] |= 1 << car->m_bricks[j].rotation;
            }
        }
    }

    m_numModelBlocks = m_numBlocks;
    float step = 0.8f / m_numBlocks;
    for (i = 0; i < m_numBlocks; i++) {
        if (loadingScreens != 0) {
            loadingScreens->SetLoadingProgress(m_progressFrom + progress * step * (i + 1));
            loadingScreens->Update(0);
        }
        sUniqueBlockData *data = &m_blocks[i];
        if (BlockMask[i] == 0) {
            data->active = 0;
            for (int j = 0; j < 4; j++)
                data->rot[j].model = 0;
        } else {
            data->active = 1;
            int type;
            data->rot[0].model = cModel::Read(GetName(i, type), 1, 0, 1);
            data->index = i;
            CentreUniqueModel(data);
            cModel *model = data->rot[0].model;
            for (int j = 1; j < 4; j++) {
                if (rotations != 0 && (BlockMask[i] & (1 << j)) != 0 && type != 0) {
                    data->rot[j].boundsMin = data->rot[0].boundsMin;
                    data->rot[j].boundsMax = data->rot[0].boundsMax;
                    data->rot[j].model = new cModel;
                    *data->rot[j].model = *model;
                    RotateUniqueModel(data, j);
                    GridAlignUniqueModel(data, j);
                } else
                    data->rot[j].model = 0;
            }
            GridAlignUniqueModel(data, 0);
        }
    }

    if (loadingScreens != 0) {
        loadingScreens->SetLoadingProgress(progress * 0.9f + m_progressFrom);
        loadingScreens->Update(0);
    }
    if (m_useCollision != 0)
        m_collision->ReadBrickCollisionData();
    if (loadingScreens != 0) {
        loadingScreens->SetLoadingProgress(progress + m_progressFrom);
        loadingScreens->Update(0);
    }
}

// cLegoUniqueBlocks::ShutDownUniqueModelBlocks()  (OG 0x00404e00, 0x64 bytes) — release the loaded models
// for every unique-block record. Walk the records back-to-front (rec = &record[N-1], stride 0x13c); each
// record holds 4 model slots at +0x8c + k*0x28 (k = 3..0). Slot 0 is a shared, ref-counted model -> release
// it through the global model tracker (DeleteModel); slots 1..3 are owned cModel instances -> destruct
// (~cModel) + engine op-delete. Null slots are skipped.
void cLegoUniqueBlocks::ShutDownUniqueModelBlocks()
{
    int i = m_numBlocks - 1;                      // last record index (N - 1)
    if (i >= 0) {
        sUniqueBlockData *rec = &m_blocks[i];
        int n = i + 1;                            // record count (N)
        do {
            for (int k = 3; k >= 0; k--) {
                cModel *p = rec->rot[k].model;
                if (p != 0) {
                    if (k == 0)
                        gModelTracker.DeleteModel(p);
                    else {
                        p->~cModel();
                        ::operator delete(p);
                    }
                }
            }
            rec--;
        } while (--n != 0);
    }
}

#include <string.h>
#pragma intrinsic(strlen)

#include "RenderGroup.h"   // cRenderGroup — the texture-slot table UniquePinTypeTextureExists walks

// Texture-name fragments matched by the two *TextureExists predicates. Pushed by ADDRESS, so these are the
// string bodies themselves, not pointers. The CONTENTS are read straight out of the binary, so the names
// are attested rather than inferred: the pin-type test is "contains PIN but not PINK, or HOLE, or UND"
// — the PINK exclusion is there to stop the colour name matching the stud name.

// cLegoUniqueBlocks::UniquePinTypeTextureExists(cRenderGroup*)  (OG 0x00405a00, 0xa5 bytes; PS2 0x002bd260) --
// whether the group's base texture is one of the pin types, by its name. Yields the group's vertex count, 0 if not.
int cLegoUniqueBlocks::UniquePinTypeTextureExists(cRenderGroup *group)
{
    cTextureBlend *blend = group->m_textureBlends.GetBlend(0);
    int texture = blend != 0 ? blend->m_state.m_texture : -1;
    char *name = gpRenderer->GetTexture(texture)->m_name;
    if ((FindStringInString("PIN", name) && !FindStringInString("PINK", name))
        || FindStringInString("HOLE", name)
        || FindStringInString("UND", name))
        return group->GetVertexBuffer()->GetNumVertices();
    return 0;
}

// cLegoUniqueBlocks::UniqueSeatPosTextureExists(cRenderGroup*)  (OG 0x00405ed0, 0x6e bytes; PS2 0x002bda10) --
// the same for the texture that marks a seat position.
int cLegoUniqueBlocks::UniqueSeatPosTextureExists(cRenderGroup *group)
{
    cTextureBlend *blend = group->m_textureBlends.GetBlend(0);
    int texture = blend != 0 ? blend->m_state.m_texture : -1;
    if (FindStringInString("SEAT_POS", gpRenderer->GetTexture(texture)->m_name))
        return group->GetVertexBuffer()->GetNumVertices();
    return 0;
}

// cLegoUniqueBlocks::FindStringInString(const char*, const char*)  (OG 0x004059a0, 0x5c bytes; PS2 0x002bd1b0;
// a static member: the callers set no ecx) — naive substring search: slide the first string across the second; return 1 if the first is
// found fully as a substring of the second, else 0. Both lengths via inline strlen.
int cLegoUniqueBlocks::FindStringInString(const char *haystack, const char *needle)
{
    int alen = (int)strlen(haystack);
    int blen = (int)strlen(needle);
    int start = 0, m = 0;
    if (blen > 0) {
        do {
            if (haystack[m] == needle[m + start])
                m++;
            else {
                start = m + start + 1;
                m = 0;
            }
            if (m == alen)
                return 1;
        } while (start < blen);
    }
    return 0;
}

// cLegoUniqueBlocks::GetUniqueModel(int block, int rotation)  (OG 0x00404fd0, 0x20 bytes;
// PS2 0x002BC250 GetUniqueModel__17cLegoUniqueBlocksFii -- LR2.MAP:16851; PC 32 / PS2 48 B).
// Leaf accessor, no frame, no call, one epilogue: `ret 0x8` at 0x00404fed (two stack dwords),
// ZERO pad, next body 0x00404ff0 (RotateUniqueModel). Every operand is ESP/ECX-relative.
// OFFSETS, each re-read from retail in the implementation run:
//   record stride 0x13c  -- `add ebx,0x13c` @0x00404d71 (InitialiseUniqueModelBlocks record cursor)
//   slot base this+0x288 -- `lea ebx,[esi+0x288]` @0x00404bb2 (record array base is this+0x1fc, so
//                          the slots run record+0x8c .. record+0x12c, flush against brickScale)
//   slot stride 0x28 and FOUR slots -- `add eax,0x28` @0x00404d41 with `cmp ebx,0x4`/`jl` @0x00404d4b
// ARGUMENT ORDER IS ATTESTED, not inferred: the PS2 twin takes the 0x13c stride from its FIRST int
// argument and the 0x28 stride from its SECOND
// (`*(undefined4 *)(param_3 * 0x28 + param_1 + param_2 * 0x13c + 0x288)`, param_1 = this there).
// CODEGEN: the *4 is folded into the SIB scale, so the block term is the strength-reduced INDEX
// (`lea edx,[eax+eax*4] / shl edx,4 / sub edx,eax` = block*79, read back as `[ecx+edx*4+0x288]`) --
// the same reduction the byte-DONE sibling GetName 0x00404830 emits for the same class at
// src/uniqueblocks/UniqueBlocks.cpp:88 -- and the rotation term folds into the BASE in ECX
// (`lea ecx,[ecx+eax*8]`). Spelling the 0x13c addend before the 0x28 addend is what makes MSVC pick
// that assignment of the two terms.
struct cModel *cLegoUniqueBlocks::GetUniqueModel(int block, int rotation)
{
    return m_blocks[block].rot[rotation].model;
}

#include "FloatToInt.h"

// cLegoUniqueBlocks::RotateUniqueModel(sUniqueBlockData*,int)  (OG 0x00404ff0, 0x335 bytes; PS2 0x002bc280) -- turn
// the model of one rotation by that many quarter turns about y: positions and normals of every group, the texture
// coordinates of the pin groups, and the bounds, which start from the unrotated model's and are sorted again.
void cLegoUniqueBlocks::RotateUniqueModel(sUniqueBlockData *data, int rotation)
{
    cModel *model = data->rot[rotation].model;
    int count = model->m_detailLevels->groupCount;
    int i;
    for (i = 0; i < count; i++) {
        cVertexBuffer *vb = model->m_detailLevels->groups[i].fc;
        vb->Open(0, vb->GetNumVertices(), 0, 0);
        vb->SetVertex(0);
        int n = vb->GetNumVertices();
        for (int j = 0; j < n; j++) {
            Vector *v = vb->GetVector();
            Vector *normal = vb->GetNormal();
            switch (rotation) {
            case 1: {
                float z = v->z;
                v->z = -v->x;
                v->x = z;
                float nz = normal->z;
                normal->z = -normal->x;
                normal->x = nz;
                break;
            }
            case 2:
                v->x = -v->x;
                v->z = -v->z;
                normal->x = -normal->x;
                normal->z = -normal->z;
                break;
            case 3: {
                float z = v->z;
                v->z = v->x;
                v->x = -z;
                float nz = normal->z;
                normal->z = normal->x;
                normal->x = -nz;
                break;
            }
            }
            vb->SetNextVertex();
        }
        vb->Close(1);
    }
    for (i = 0; i < count; i++) {
        cRenderGroup *group = &model->m_detailLevels->groups[i];
        if (UniquePinTypeTextureExists(group)) {
            cTextureBlend *blend = group->m_textureBlends.GetBlend(0);
            cVertexBuffer *vb = group->fc;
            int stage = blend->m_state.m_b6 & 0xf;
            vb->Open(0, vb->GetNumVertices(), 0, 0);
            vb->SetVertex(0);
            int n = vb->GetNumVertices();
            for (int j = 0; j < n; j++) {
                Vector *v = vb->GetVector();   // not used
                cTextureUV *uv = vb->GetTextureCoord(stage);
                switch (rotation) {
                case 1: {
                    float v = uv->v;
                    uv->v = -uv->u;
                    uv->u = v;
                    break;
                }
                case 2:
                    uv->u = -uv->u;
                    uv->v = -uv->v;
                    break;
                case 3: {
                    float v = uv->v;
                    uv->v = uv->u;
                    uv->u = -v;
                    break;
                }
                }
                vb->SetNextVertex();
            }
            vb->Close(1);
        }
    }

    Vector low = data->rot[0].boundsMin;
    Vector high = data->rot[0].boundsMax;
    switch (rotation) {
    case 1: {
        float z = low.z;
        low.z = -low.x;
        low.x = z;
        float highZ = high.z;
        high.z = -high.x;
        high.x = highZ;
        break;
    }
    case 2:
        low.x = -low.x;
        low.z = -low.z;
        high.x = -high.x;
        high.z = -high.z;
        break;
    case 3: {
        float z = low.z;
        low.z = low.x;
        low.x = -z;
        float highZ = high.z;
        high.z = high.x;
        high.x = -highZ;
        break;
    }
    }
    Vector old = high;
    if (low.x > high.x) {
        high.x = low.x;
        low.x = old.x;
    }
    if (low.z > high.z) {
        high.z = low.z;
        low.z = old.z;
    }
    data->rot[rotation].boundsMin = low;
    data->rot[rotation].boundsMax = high;
}

// cLegoUniqueBlocks::GridAlignUniqueModel(sUniqueBlockData*,int)  (OG 0x00405330, 0x4e6 bytes; PS2 0x002bc750) --
// place one rotation of the model on the brick grid. A pin group that lies on the grid gives the offset; without one
// the model is centred, half a cell off for an odd size. The bounds then grow to whole cells around the model, and
// the offset from the model's origin to the grid cell's is stored with them.
void cLegoUniqueBlocks::GridAlignUniqueModel(sUniqueBlockData *data, int rotation)
{
    float cellsPerUnit = 1.0f / m_gridSize;
    cModel *model = data->rot[rotation].model;
    int count = model->m_detailLevels->groupCount;
    int aligned = 0;
    Vector offset(0.0f, 0.0f, 0.0f);
    Vector low = data->rot[rotation].boundsMin;
    Vector size = data->rot[rotation].boundsMax;
    float layersPerUnit = 1.0f / m_gridHeight;
    size -= low;

    int onGrid[2];
    int i;
    for (i = 0; i < 2; i++) {
        float extent = i == 0 ? size.x : size.z;
        if (FloatToInt(extent * cellsPerUnit) * m_gridSize != extent)
            onGrid[i] = 0;
    }

    Vector centre = size;
    centre *= 0.5f;
    centre += low;
    centre.y = low.y;

    for (i = 0; i < count; i++) {
        cRenderGroup *group = &model->m_detailLevels->groups[i];
        Vector pin;
        if (UniquePinTypeTextureExists(group) && GetPointOnGridFromRenderGroup(group, pin)) {
            pin -= centre;
            float cellX = pin.x * cellsPerUnit;
            float cellY = pin.y * layersPerUnit;
            float cellZ = pin.z * cellsPerUnit;
            int nearestX = FloatToInt(cellX);
            int nearestY = FloatToInt(cellY);
            int nearestZ = FloatToInt(cellZ);
            float x = cellX - nearestX;
            float y = cellY - nearestY;
            float z = cellZ - nearestZ;
            if (x > 0.0f)
                x -= 1.0f;
            if (y > 0.4f)
                y -= 1.0f;
            if (y < -0.6f)
                y += 1.0f;
            if (z > 0.0f)
                z -= 1.0f;
            offset.x = x * m_gridSize;
            offset.y = y * m_gridHeight;
            offset.z = z * m_gridSize;
            aligned = 1;
            break;
        }
    }
    if (!aligned) {
        if (FloatToInt(size.x * cellsPerUnit) & 1)
            offset.x = -(m_gridSize * 0.5f);
        if (FloatToInt(size.z * cellsPerUnit) & 1)
            offset.z = -(m_gridSize * 0.5f);
    }

    Vector seat;
    if (data->type == 0) {
        if (FindSeatPosition(data->index, rotation, seat, 0)) {
            float layers = (seat.y - low.y) * layersPerUnit;
            offset.y = -((FloatToInt(layers + 0.49f) - layers) * m_gridHeight);
        }
    }

    Vector gridLow = centre;
    gridLow.x += offset.x;
    gridLow.z += offset.z;
    while (gridLow.x > data->rot[rotation].boundsMin.x + 0.01f)
        gridLow.x -= m_gridSize;
    while (gridLow.z > data->rot[rotation].boundsMin.z + 0.01f)
        gridLow.z -= m_gridSize;
    data->rot[rotation].boundsMin = gridLow;

    Vector gridHigh = centre;
    gridHigh.x += offset.x;
    gridHigh.z += offset.z;
    while (gridHigh.x < data->rot[rotation].boundsMax.x - 0.01f)
        gridHigh.x += m_gridSize;
    while (gridHigh.y < data->rot[rotation].boundsMax.y)
        gridHigh.y += m_gridHeight;
    while (gridHigh.z < data->rot[rotation].boundsMax.z - 0.01f)
        gridHigh.z += m_gridSize;
    data->rot[rotation].boundsMax = gridHigh;

    int cellsX = FloatToInt((gridHigh.x - gridLow.x) * cellsPerUnit);
    int cellsZ = FloatToInt((gridHigh.z - gridLow.z) * cellsPerUnit);
    data->rot[rotation].seatOffset = gridLow;
    data->rot[rotation].seatOffset.x += (cellsX >> 1) * m_gridSize;
    data->rot[rotation].seatOffset.y += offset.y;
    data->rot[rotation].seatOffset.z += (cellsZ >> 1) * m_gridSize;
    data->rot[rotation].seatOffset *= -1.0f;
}

#include "File.h"          // cFile
#include "MemorySystem.h"

// cLegoUniqueBlocks::SetUniqueBlockMask(const sFileName &, int *, int)  (OG 0x00404e70, 0x116 bytes; PS2
// 0x002bc040) -- a text file names the bricks a place offers: flag them in the caller's table, when there is one,
// and as belonging to the world, when that is 0..4. Returns 0 without a file name.
int cLegoUniqueBlocks::SetUniqueBlockMask(const sFileName &file, int *masks, int world)
{
    if (file.name[0] == 0)
        return 0;

    cFile list(file.name, kFileRead, 0);
    int   size = list.Size();
    char *buf  = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 0x40, "temp buffer for Unique Blocks mask");
    list.Read(buf, size, 1);
    list.CloseFile();

    char *p   = buf;
    char *end = buf + size - 1;
    *end = 0;

    sUniqueBlockDataFromUBFile line;
    int done;
    do {
        done = ParseUniqueBricksLine(p, end, &line, 1);
        if (line.name[0] != 0) {
            int id = GetUniqueIDFromName(line.name);
            if (id > -1) {
                if (masks != 0)
                    masks[id] |= 0xf;
                if (world >= 0 && world < 5)
                    m_blocks[id].worldMask |= 1 << world;
            }
        }
    } while (done == 0);

    cMemorySystem::GetMemorySys()->FreeMemory(buf);
    return 1;
}

// cLegoUniqueBlocks::SetWorldMask(int, const sFileName &, const sFileName &, const sFileName &)  (OG 0x00404f90,
// 0x38 bytes; PS2 0x002bc1d0)
void cLegoUniqueBlocks::SetWorldMask(int world, const sFileName &file1, const sFileName &file2, const sFileName &file3)
{
    SetUniqueBlockMask(file1, 0, world);
    SetUniqueBlockMask(file2, 0, world);
    SetUniqueBlockMask(file3, 0, world);
}

// cLegoUniqueBlocks::CentreUniqueModel(sUniqueBlockData*)  (OG 0x00405820, 0x17a; PS2 0x002bcf60) -- the
// bounding box of the record's unrotated model: walk every vertex of every render group of detail level 0.
void cLegoUniqueBlocks::CentreUniqueModel(sUniqueBlockData *data)
{
    Vector mn(9999.9f, 9999.9f, 9999.9f);
    Vector mx(-9999.9f, -9999.9f, -9999.9f);
    cModel *model = data->rot[0].model;
    int count = model->m_detailLevels->groupCount;
    for (int i = 0; i < count; i++) {
        cVertexBuffer *vb = model->m_detailLevels->groups[i].fc;
        vb->Open(0, vb->GetNumVertices(), 0, 0);
        vb->SetVertex(0);
        int n = vb->GetNumVertices();
        for (int j = 0; j < n; j++) {
            Vector *v = vb->GetVector();
            if (v->x < mn.x)
                mn.x = v->x;
            if (v->x > mx.x)
                mx.x = v->x;
            if (v->y < mn.y)
                mn.y = v->y;
            if (v->y > mx.y)
                mx.y = v->y;
            if (v->z < mn.z)
                mn.z = v->z;
            if (v->z > mx.z)
                mx.z = v->z;
            vb->SetNextVertex();
        }
        vb->Close(0);
    }
    data->rot[0].boundsMin = mn;
    data->rot[0].boundsMax = mx;
}

#include <math.h>
#pragma intrinsic(fabs)

// cLegoUniqueBlocks::GetPointOnGridFromRenderGroup(cRenderGroup*, Vector&)  (OG 0x00405ab0, 0x240; PS2
// 0x002bd360) -- bound the group's vertices; per horizontal axis the extent must be a near-whole number of
// grid cells (snap to the min corner) or under 0.9 of one (snap to the centre + half a cell).
int cLegoUniqueBlocks::GetPointOnGridFromRenderGroup(cRenderGroup *rg, Vector &out)
{
    cVertexBuffer *vb = rg->fc;
    int n = vb->GetNumVertices();
    if (n != 0) {
        Vector mn(3.4028235e+38f, 3.4028235e+38f, 3.4028235e+38f);
        Vector mx(-3.4028235e+38f, -3.4028235e+38f, -3.4028235e+38f);
        vb->Open(0, n, 0, 0);
        for (int i = 0; i < n; i++) {
            vb->SetVertex(i);
            Vector *v = vb->GetVector();
            if (v->x < mn.x)
                mn.x = v->x;
            if (v->y < mn.y)
                mn.y = v->y;
            if (v->z < mn.z)
                mn.z = v->z;
            if (v->x > mx.x)
                mx.x = v->x;
            if (v->y > mx.y)
                mx.y = v->y;
            if (v->z > mx.z)
                mx.z = v->z;
        }
        vb->Close(0);
        Vector centre = mn;
        centre += mx;
        centre *= 0.5f;
        Vector size = mx;
        size -= mn;
        float cells = size.x * (1.0f / m_gridSize);
        if (!(cells < 0.02f)) {
            if (cells < 0.9f)
                out.x = centre.x + m_gridSize * 0.5f;
            else {
                if (!(fabs(cells - FloatToInt(cells)) < 0.05f))
                    return 0;
                out.x = mn.x;
            }
            out.y = mx.y;
            float cellsZ = size.z * (1.0f / m_gridSize);
            if (!(cellsZ < 0.02f)) {
                if (cellsZ < 0.9f)
                    out.z = centre.z + m_gridSize * 0.5f;
                else {
                    if (!(fabs(cellsZ - FloatToInt(cellsZ)) < 0.05f))
                        return 0;
                    out.z = mn.z;
                }
                return 1;
            }
        }
    }
    return 0;
}