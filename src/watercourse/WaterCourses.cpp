// Water Courses.cpp — cWaterCourse object-registry factory. PS2 twin Water Courses.cpp. Backend base.

#include "Splashes.h"
#include "ObjectAt.h"
#include "WaterCourses.h"
#include "SubFrame.h"
#include "PortableMaths.h"
#include "MathsConstants.h"
#include "PrimitiveBuffer.h"

#include <new>

#include "Object.h"   // cObject::RenderDirectly(void*) -- vtable slot 13 at +0x34
#include "Renderer.h"

// [inferred] A setter of cMaterialProps (Textures.h); as a member it changes the accepted near row 0x004c5bb0. In both
// sInitWaterCourse's constructor 0x00500290 and cRenderer::RenderLink 0x004bda20 the store of the mode stands in retail's place
// only when it goes through a function.
static inline void SetBlendMode(cMaterialProps &material, int blendMode) { material.props.m_blendMode = blendMode; }

// sInitWaterCourse::sInitWaterCourse()  (OG 0x00500290, 0x24c bytes; PS2 0x003457e0) -- eight points in a straight line along x.
sInitWaterCourse::sInitWaterCourse()
    : sInitCObject(0, String24("NoName"), String24("")), m_position(0.0f, 0.0f, 0.0f)
{
    count = 8;
    Vector pos(-15.0f, 0.0f, 0.0f);
    for (int i = 0; i < count; i++) {
        points[i].pos = pos;
        points[i].uvLength = 1.0f;
        points[i].width = 5.0f;
        pos += Vector(10.0f, 0.0f, 0.0f);
    }
    m_material.props.m_colour0 = sColour(0.5f, 0.5f, 0.5f, 0.0f);
    m_material.props.m_colour10 = sColour(1.0f, 1.0f, 1.0f, 0.0f);
    m_material.props.m_colour20 = sColour(0.2f, 0.2f, 0.2f, 0.0f);
    m_material.SetLightColour(sColour(0.0f, 0.0f, 0.0f, 0.0f));
    m_material.props.m_unknown40 = 10.0f;
    m_material.props.m_unknown44 = 0.0f;
    SetBlendMode(m_material, 0);
    m_scrollSpeed[0] = 1.0f;
    m_scrollSpeed[1] = 1.0f;
    m_waveSize = 1.0f;
    m_textureWave = 1.0f;
    m_unknown1a8 = 0;
    m_textureName.name[0] = 0;
    m_secondaryTexture.name[0] = 0;
    m_gridDetail = 1;
    m_reverse = 0;
}

// cWaterCourse::cWaterCourse(sInitWaterCourse&)  (OG 0x005004e0, 0x9d) -- keep a copy of the descriptor and
// size the grid, one step coarser on renderers of detail level 4 and below.
cWaterCourse::cWaterCourse(sInitWaterCourse &init)
    : cObject(9, &init, 0)
{
    m_init = init;
    rg490 = 0;
    rg494 = 0;
    records = 0;
    if (gpRenderer->m_detailLevel <= 4) {
        m_init.m_gridDetail--;
        if (m_init.m_gridDetail < 1)
            m_init.m_gridDetail = 1;
    }
    m_gridSize = (1 << (m_init.m_gridDetail + 2)) + 1;
}

// cWaterCourse::InitialiseObject()  (OG 0x00500580, 0x79c bytes, vtable slot 4; PS2 0x00345a00) -- load the material and the
// textures, build the editor's centre line and the strips all grids share, then cut the course into one grid per control
// point, spread between its two banks. Each grid takes the texture up where the one before it ended.
void cWaterCourse::InitialiseObject()
{
    cObject::InitialiseObject();
    m_frame = 0;
    tex4a8 = tex4ac = -1;
    records = new cWaterCourseGrid[(size_t)m_init.count];

    mat4a4 = gpRenderer->LoadMaterial(&m_init.m_material, 1);
    if (m_init.m_textureName.name[0] != 0)
        tex4a8 = gpRenderer->LoadTexture(m_init.m_textureName.name, 0, -1, 1, 1);
    if (m_init.m_secondaryTexture.name[0] != 0)
        tex4ac = gpRenderer->LoadTexture(m_init.m_secondaryTexture.name, 4, -1, 1, 1);

    // The centre line, one line per pair of points, drawn in the editor.
    rg490 = new cRenderGroup;
    int i;
    int numLines = m_init.count - 1;
    int numLineIndices = numLines * 3;
    cVertexBuffer *vertexBuffer = gpRenderer->CreateVertexBuffer(0xb, m_init.count, 1, 1);
    cPrimitiveBuffer *primitiveBuffer = gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, numLineIndices);
    rg490->SetVertexBuffer(vertexBuffer);
    rg490->SetPrimitiveBuffer(primitiveBuffer);
    rg490->SetNumPrimitives(numLines);
    rg490->SetNumVertices(m_init.count);
    rg490->SetMaterial(mat4a4);
    rg490->m_textureBlends.Clear();
    rg490->m_textureBlends.AddBlend(0, tex4a8, 0, 3);
    if (vertexBuffer->Open(0, 0, 1, 0) == 1) {
        for (i = 0; i < m_init.count; i++) {
            vertexBuffer->SetVector(i, m_init.points[i].pos);
            vertexBuffer->SetNormal(i, Vector(0.0f, 0.0f, -1.0f));
            vertexBuffer->SetTextureCoord(i, 0, cTextureUV(0.0f, 0.0f));
        }
        vertexBuffer->Close(1);
    }
    if (primitiveBuffer->Open(0, 0, 1) == 1) {
        unsigned short *indices = (unsigned short *)cMemorySystem::GetMemorySys()->GetMemory((size_t)numLineIndices * sizeof(unsigned short), "Temp indices");
        unsigned short *index = indices;
        for (i = 0; i < numLines; i++) {
            *index++ = (unsigned short)i;
            *index++ = (unsigned short)(i + 1);
            *index++ = (unsigned short)(i + 1);
        }
        primitiveBuffer->AddIndices(indices, numLineIndices);
        cMemorySystem::GetMemorySys()->FreeMemory(indices);
        primitiveBuffer->Close(1, 1);
    }
    rg490->SetFlag2(1);
    rg490->SetFlag1(1);
    rg490->SetFlag5(1);
    gpRenderer->FinaliseRenderGroup(*rg490);

    // The water; every grid shares its strips.
    rg494 = new cRenderGroup;
    int numIndices = (m_gridSize * 2 + 1) * (m_gridSize - 1);
    int numPrimitives = numIndices - 2;
    int numVertices = m_gridSize * m_gridSize;
    primitiveBuffer = gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_1, numIndices);
    if (primitiveBuffer->Open(0, 0, 1) == 1) {
        primitiveBuffer->SetRectangleStripIndices(m_gridSize, m_gridSize);
        primitiveBuffer->Close(1, 1);
    }
    rg494->SetPrimitiveBuffer(primitiveBuffer);
    rg494->SetNumPrimitives(numPrimitives);
    rg494->SetNumVertices(numVertices);
    rg494->SetMaterial(mat4a4);
    rg494->m_textureBlends.Clear(2);
    rg494->m_textureBlends.AddBlend(0, tex4a8, 0, 3);
    if (tex4ac != -1)
        rg494->m_textureBlends.AddBlend(4, tex4ac, 1, 3);

    cTextureUV uv(0.0f, 0.0f);
    float start = 0.0f;
    for (i = 0; i < m_init.count; i++) {
        cWaterCourseGrid *grid = &records[i];
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        grid->m_heights = (float *)memory->GetMemoryHigh((size_t)m_gridSize * sizeof(float), "Water course grid heights");
        cVertexBuffer *gridBuffer = gpRenderer->CreateVertexBuffer(0xb, numVertices, 2, 1);
        grid->m_vertexBuffer = gridBuffer;
        grid->m_uv[0] = grid->m_uv[1] = uv;
        grid->m_uvSize = cTextureUV(0.0f, m_init.points[i].uvLength);
        float t = start;
        float step = 1.0f / (float)m_init.count;
        step *= (float)(i + 1);
        step -= start;
        step /= (float)(m_gridSize - 1);
        if (gridBuffer->Open(0, 0, 1, 0) == 1) {
            gridBuffer->SetVertex(0);
            Vector before[2];       // port
            for (int row = 0; row < m_gridSize; row++) {
                Vector edges[2];
                GetCurveNormal(t, edges);
                const Vector banks[2] = { Vector(edges[0].x + m_init.m_position.x, edges[0].y + m_init.m_position.y, edges[0].z + m_init.m_position.z),     // port
                                          Vector(edges[1].x + m_init.m_position.x, edges[1].y + m_init.m_position.y, edges[1].z + m_init.m_position.z) };
                if (row > 0)
                    gLiquids.AddPiece(this, tex4a8, { before[0], before[1], banks[1], banks[0] });
                before[0] = banks[0];
                before[1] = banks[1];
                Vector across = edges[1];
                across -= edges[0];
                across *= 1.0f / (float)(m_gridSize - 1);
                for (int column = 0; column < m_gridSize; column++) {
                    gridBuffer->SetVector(edges[0]);
                    gridBuffer->SetNormal(Vector(0.0f, 1.0f, 0.0f));
                    gridBuffer->SetNextVertex();
                    edges[0] += across;
                }
                start = t;
                t += step;
            }
            gridBuffer->Close(1);
        }
        uv += grid->m_uvSize;
        grid->m_size = m_gridSize;
        grid->f38 = 0;
        grid->CentreGeometry(m_init.m_position);
        gridBuffer->SetWater(tex4a8, &grid->m_centre, grid->m_radius, grid->m_radius, true);      // port
        grid->UpdateUVCoords(1, i, 0, m_init.m_textureWave * 0.05f, cTextureUV(0.0f, 0.0f));
    }
    rg494->SetVertexBuffer(records->m_vertexBuffer);
    gpRenderer->FinaliseRenderGroup(*rg494);
}

// cWaterCourse::Render()  (OG 0x00501230, 0x3e, vtable slot 12) -- an unbatched water course is drawn at once,
// a batched one is queued with the second to last depth of the sorted cache.
void cWaterCourse::Render()
{
    if (m_init.m_material.props.m_blendMode == 0) {
        RenderDirectly(0);
    } else {
        gpRenderer->AddSorted(RENDER_TYPE_5, 0, this, (gpRenderer->sortedCache->tableSize - 2) << gpRenderer->sortedCache->field14);
    }
}

// cWaterCourse::ShutDownObject()  (OG 0x00500d40, 0x115; PS2 0x346370, vtable slot 7) -- destroy each grid
// record (its +0x00 object via vtable slot 0, and free its +0x04 buffer through the memory system), tear down
// + free the two render groups (+0x494/+0x490), unload the two textures + material (+0x4ac..+0x4a4), free the
// record array (+0x498), then run the cObject base teardown.
void cWaterCourse::ShutDownObject()
{
    gLiquids.Remove(this);              // port
    if (records != 0) {
        for (int i = m_init.count - 1; i >= 0; i--) {
            if (records[i].m_vertexBuffer != 0)
                records[i].m_vertexBuffer->Delete();
            if (records[i].m_heights != 0) {
                cMemorySystem *ms = cMemorySystem::GetMemorySys();
                ms->FreeMemory(records[i].m_heights);
                records[i].m_heights = 0;
            }
        }
    }
    if (rg494 != 0) {
        rg494->fc = 0;
        delete rg494;
        rg494 = 0;
    }
    if (rg490 != 0) {
        delete rg490;
        rg490 = 0;
    }
    gpRenderer->UnloadTexture(tex4ac, 1);
    gpRenderer->UnloadTexture(tex4a8, 1);
    gpRenderer->UnloadMaterial(mat4a4);
    if (records != 0) {
        delete[] records;
        records = 0;
    }
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// cWaterCourse::UpdateObject(float)  (OG 0x00500e60, 0xce; PS2 0x003464d0, vtable slot 6) -- tick the water:
// bump the frame counter, then scroll each grid record's UV pair by the per-axis speed, wrapping at 8.0.
//
// SHAPES PINNED FROM THE OG (--dump-og), ALL LOAD-BEARING:
//  (1)+(2) 07.12.2026: written plainly as `cWaterCourseGrid &rec = records[i]` over the typed record array it
//      is BYTE-IDENTICAL -- VC6 itself strength-reduces the subscript into the OG's byte offset + counter
//      pair and re-reads count/records each pass (PS2 0x3464d0 shows the same reduced form). The earlier
//      `off += 0x3c` hand-reduction was not needed.
//  (3) `fsubr`, NOT `fsub`, IN THE ELSE ARM -- the OG computes `member - (speed * K)`, i.e. the accumulated
//      product is the SECOND operand. Writing `rec.u = rec.u - speed * 0.001f` gets the reverse form;
//      writing `-=` on the product does not.
//  (4) THE TWO ARMS SHARE THEIR FINAL STORE. The add arm ends `fadd [edx+24]` then JUMPS to the else arm's
//      `fstp [edx+24]` -- MSVC merged the second store while leaving the FIRST one duplicated per arm.
//      That falls out of writing both arms plainly; do not try to hand-merge or hand-duplicate it.
//  (5) `edi` IS SHRINK-WRAPPED -- pushed AFTER the `count <= 0` guard, so the early-out tail pops only esi.
//      Two `xor eax,eax / ... / ret 4` tails (24r/24y/25e; the inverse of 28b's case).
//  (6) THE WRAP IS `if (v >= 8.0f) v -= 8.0f;` -- the OG tests C0 (`test ah,1`, strict `<`) and SKIPS when
//      set, i.e. it subtracts on the >= side (27q's decode).
//  (7) `dt` IS DEAD -- never read, only balanced by `ret 4` (28a, 28c).
//
// Constants read from the image, not invented: 0.001f @0x00530658 (the speed scale) and 8.0f @0x00530478
// (the UV wrap point). Both are .rdata literals, so folding is not a concern here.
int cWaterCourse::UpdateObject(float /*dt*/)
{
    ++m_frame;

    for (int i = 0; i < m_init.count; ++i) {
        cWaterCourseGrid &rec = records[i];

        if (m_init.m_reverse == 0) {
            rec.m_uv[0].v = m_init.m_scrollSpeed[0] * 0.001f + rec.m_uv[0].v;
            rec.m_uv[1].v = m_init.m_scrollSpeed[1] * 0.001f + rec.m_uv[1].v;
        } else {
            rec.m_uv[0].v = rec.m_uv[0].v - m_init.m_scrollSpeed[0] * 0.001f;
            rec.m_uv[1].v = rec.m_uv[1].v - m_init.m_scrollSpeed[1] * 0.001f;
        }

        if (rec.m_uv[0].v >= 8.0f)
            rec.m_uv[0].v -= 8.0f;
        if (rec.m_uv[1].v >= 8.0f)
            rec.m_uv[1].v -= 8.0f;

        rec.f38 = 0;
    }
    return 0;
}

// cRegisterWaterCourse::MakeGameObj(int, void*)  (OG 0x501af0, 0x25 bytes) — allocate a cWaterCourse (0x4b0) and construct it from
// the init data; null on allocation failure. Correlated to PS2 cRegisterWaterCourse::MakeGameObj by unique object size 0x4b0.
void *cRegisterWaterCourse::MakeGameObj(int /*version*/, void *initData)
{
    return new cWaterCourse(*(sInitWaterCourse *)initData);
}

// cWaterCourseGrid::cWaterCourseGrid()  (OG 0x00500d20, 0x1b; PS2 __ct__16cWaterCourseGridFv 0x346340) —
// zero the grid record, seeding the +0x08 sentinel byte to 0xff.
cWaterCourseGrid::cWaterCourseGrid()
    : m_vertexBuffer(0), m_heights(0), m_radius(0.0f), f38(0)
{
}

// cRegisterWaterCourse::cRegisterWaterCourse()  (OG 0x00501ad0, 0x1a bytes; `ret` at 0x00501ae9, then SIX
// `90` before cRegisterWaterCourse::MakeGameObj at 0x00501af0 -- the +0x20 spacing.)
// ORACLE: LR2.MAP 8028 places gRegisterWaterCourse in `Water Courses.cpp`, this TU; the .bss line at
// 24126 gives the object 0x1c bytes, exactly sizeof(cClassRegistration).
//
// The fifteenth instance of the 0x1a registration idiom, and the SIXTH in the absolute-addressing
// encoding: `b9 <imm32>` receiver (5B) + `c7 05 <abs32> <imm32>` store (10B). 5+5+5+10+1 == 0x1a.
// The call displacement is NEGATIVE (0x00501adf - 0x448df == 0x004bd200), as in cRegisterWaterSheet --
// so a backward call is not a one-off, just a consequence of where the TU lands relative to 0x004bd200.
//
// The pushed literal is at 0x0054ba7c and READS "cWaterCourse".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// Corroboration independent of the codegen: MakeGameObj at +0x20 opens `push 0x4b0` (imm32 form; 0x4b0 is
// far outside the sign-extended `6a imm8` range), the cWaterCourse object size the already-byte-matched
// factory 0x00501af0 records.

inline cRegisterWaterCourse::cRegisterWaterCourse()
    : cClassRegistration("cWaterCourse")
{
}

cRegisterWaterCourse gRegisterWaterCourse;    // 0x006f9ba8
cClassRegistration *pRegisterWaterCourse = &gRegisterWaterCourse;   // 0x0054ba5c

#include <math.h>   // pow (VC6 _CIpow 0x0051b2a0)

// cWaterCourse::GetBezierPoint(sInitWaterCourse&,Vector&,float&,float)  (OG 0x00501460, 0x116; PS2 0x00346d80) --
// the point and width at t along the Bezier curve over the descriptor's control points (Bezier.cpp's
// GetBezierPoint, with the width blended alongside).
void cWaterCourse::GetBezierPoint(sInitWaterCourse &init, Vector &pos, float &width, float t)
{
    int n = init.count - 1;
    pos = Vector(0.0f, 0.0f, 0.0f);
    width = 0.0f;
    for (int i = 0; i < n + 1; i++) {
        float weight = Factorial(n);
        weight /= Factorial(i);
        weight /= Factorial(n - i);
        weight *= FpuPow((double)t, i);
        weight *= FpuPow((double)(1.0f - t), n - i);
        pos.x += init.points[i].pos.x * weight;
        pos.y += init.points[i].pos.y * weight;
        pos.z += init.points[i].pos.z * weight;
        width += init.points[i].width * weight;
    }
}

#include "Application.h"   // cApplication::GetApp / IsEditor
#include "Camera.h"        // gCurrentCamera

// cWaterCourse::RenderDirectly(void*)  (OG 0x00501270, 0x1ef bytes; PS2 0x00346b60) -- link the grids to the
// occlusion table the first time, then draw every grid that is on screen and not hidden, waves and all; the
// editor also gets the course's own geometry.
void cWaterCourse::RenderDirectly(void * /*ctx*/)
{
    float waveSize = m_init.m_waveSize * 0.1f;
    // port: how far the two textures move from the last step to this picture, see UpdateObject
    const float direction = m_init.m_reverse == 0 ? 0.001f : -0.001f;
    const cTextureUV scroll(InSubFrame(0.0f, m_init.m_scrollSpeed[0] * direction), InSubFrame(0.0f, m_init.m_scrollSpeed[1] * direction));
    cOcclusionDeterminer *occlusion = cOcclusionDeterminer::pOcclusionDeter;
    if (occlusion && records->m_occlusionLink.m_level == -1) {
        cWaterCourseGrid *grid = records;
        for (int i = 0; i < m_init.count; i++, grid++)
            occlusion->GetOcclusionLink(grid->m_centre, grid->m_radius, grid->m_occlusionLink);
    }

    cWaterCourseGrid *grid = records;
    for (int i = 0; i < m_init.count; i++, grid++) {
        if (!gCurrentCamera->IsSphereInside(&grid->m_centre, grid->m_radius))
            continue;
        if (occlusion && occlusion->IsHidden(grid->m_occlusionLink))
            continue;
        grid->UpdateUVCoords(0, i, m_frame, waveSize, scroll);
        rg494->fc = grid->m_vertexBuffer;
        Quaternion level(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        gpRenderer->SetWorldMatrix(&level, &grid->m_centre);
        gpRenderer->ProcessAndRenderGeometry(*rg494);
    }
    rg494->fc = 0;

    if (cApplication::GetApp()->IsEditor()) {
        Quaternion level(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        gpRenderer->SetWorldMatrix(&level, &m_init.m_position);
        gpRenderer->ProcessAndRenderGeometry(*rg490);
    }
}

// cWaterCourseGrid::CentreGeometry(Vector&)  (OG 0x00501880, 0x238 bytes; PS2 0x00347220) -- move the vertices so
// that they lie around their own middle, note the resting height of each row, and keep the middle (moved by
// `offset`) and a radius for culling.
void cWaterCourseGrid::CentreGeometry(Vector &offset)
{
    Vector min(2147483648.0f, 2147483648.0f, 2147483648.0f);
    Vector max(-2147483648.0f, -2147483648.0f, -2147483648.0f);
    int count = m_vertexBuffer->GetNumVertices();
    if (m_vertexBuffer->Open(0, 0, 0, 0) == 1) {
        m_vertexBuffer->SetVertex(0);
        for (int i = 0; i < count; i++) {
            Vector *v = m_vertexBuffer->GetVector();
            if (min.x > v->x)
                min.x = v->x;
            if (min.y > v->y)
                min.y = v->y;
            if (min.z > v->z)
                min.z = v->z;
            if (max.x < v->x)
                max.x = v->x;
            if (max.y < v->y)
                max.y = v->y;
            if (max.z < v->z)
                max.z = v->z;
            m_vertexBuffer->SetNextVertex();
        }

        max -= min;
        max *= 0.5f;
        min += max;
        m_vertexBuffer->SetVertex(0);
        for (int i = 0; i < count; i++) {
            *m_vertexBuffer->GetVector() -= min;
            m_vertexBuffer->SetNextVertex();
        }
        for (int row = 0; row < m_size; row++)
            m_heights[row] = m_vertexBuffer->GetVector(m_size * row)->y;

        m_centre = min;
        m_centre += offset;
        m_radius = max.GetLength() * 1.2f;
        m_vertexBuffer->Close(1);
    }
}

#include "FloatToInt.h"

int WaveFrequencies[4] = { 0x10000, 0x8000, 0x4000, 50000 };   // 0x0054ba4c

// cWaterCourseGrid::UpdateUVCoords(int, int, int, float)  (OG 0x00500f30, 0x2f6 bytes; PS2 0x003465e0) -- with `wave` 1
// lay both texture layers over the grid, the columns waved sideways. Otherwise, once per tick, move the texture along
// by its scrolled origin and raise and lower the vertices around their resting height.
// port: `scroll` is new, as pictures between two steps are written, too.
void cWaterCourseGrid::UpdateUVCoords(int wave, int grid, int frame, float scale, const cTextureUV &scroll)
{
    if (wave == 1) {
        if (m_vertexBuffer->Open(0, 0, 0, 0) != 1)
            return;
        cTextureUV uv0 = m_uv[0];
        cTextureUV uv1 = m_uv[1];
        cTextureUV step(1.0f / (float)(m_size - 1), m_uvSize.v / (float)(m_size - 1));
        m_vertexBuffer->SetVertex(0);
        for (int row = 0; row < m_size; row++) {
            uv0.u = m_uv[0].u;
            uv1.u = m_uv[1].u;
            for (int column = 0; column < m_size; column++) {
                cTextureUV waved = uv0;
                float frequency = (float)WaveFrequencies[column & 3] * (1.0f / 65536.0f);
                waved.u = (float)Sin(frequency * (float)((m_size - 1) * grid + row)) * scale + uv0.u;
                m_vertexBuffer->SetTextureCoord(0, waved);
                waved = uv1;
                frequency = (float)WaveFrequencies[(column + 1) & 3] * (1.0f / 65536.0f);
                waved.u = (float)Sin(frequency * (float)((m_size - 1) * grid + row)) * scale + uv1.u;
                m_vertexBuffer->SetTextureCoord(1, waved);
                m_vertexBuffer->SetNextVertex();
                uv0.u += step.u;
                uv1.u += step.u;
            }
            uv0.v += step.v;
            uv1.v += step.v;
        }
        m_vertexBuffer->Close(1);
    } else if (f38 == 0 || gSubFrame != 0.0f) {
        if (m_vertexBuffer->Open(0, 0, 0, 0) == 1) {
            float v0 = m_uv[0].v + scroll.u;
            float v1 = m_uv[1].v + scroll.v;
            float dv = m_uvSize.v / (float)(m_size - 1);
            char *vertex = m_vertexBuffer->GetVertexOffset(0);
            char *coords = m_vertexBuffer->GetVertexOffset(0) + m_vertexBuffer->GetTextureCoordsOffset() + 4;
            int stride = m_vertexBuffer->GetVertexSize();
            float start = (float)((m_size - 1) * grid) + (float)frame * 0.05f;
            const float startBefore = (float)((m_size - 1) * grid) + (float)(frame - 1) * 0.05f;       // port
            for (int row = 0; row < m_size; row++) {
                float height = m_heights[row];
                const unsigned int angle = (unsigned int)FloatToInt(((float)row + start) * (256.0f / (PI + PI)));
                const unsigned int angleBefore = (unsigned int)FloatToInt(((float)row + startBefore) * (256.0f / (PI + PI)));
                for (int column = 0; column < m_size; column++) {
                    float lift = SineLut((int)(((unsigned int)WaveFrequencies[column & 3] * angle) >> 16 & 0xff)) * scale;
                    if (gSubFrame != 0.0f) {        // port: between the heights of two steps, as the table is too coarse for less
                        const float before = SineLut((int)(((unsigned int)WaveFrequencies[column & 3] * angleBefore) >> 16 & 0xff)) * scale;
                        lift = InSubFrame(lift, lift - before);
                    }
                    ObjectAt<Vector>(vertex)->y = lift + height;
                    ObjectAt<float>(coords)[0] = v0;
                    ObjectAt<float>(coords)[2] = v1;
                    vertex += stride;
                    coords += stride;
                }
                v0 += dv;
                v1 += dv;
            }
            m_vertexBuffer->Close(1);
        }
        f38 = gSubFrame == 0.0f;        // port: what lies between two steps has to be written again
    }
}

// cWaterCourse::GetCurveNormal(float, Vector*)  (OG 0x00501580, 0x2fa bytes; PS2 0x00346ef0) -- the two banks of the
// course at t: half the width to either side of the centre line, level with it. At both ends the direction comes
// from the one neighbour there is.
void cWaterCourse::GetCurveNormal(float t, Vector *edges)
{
    Vector points[3];   // on the curve, and a little before and after
    Vector direction;
    float width;
    float unused;
    float step = 0.01f;
    if (t < 0.0f)
        t = 0.0f;
    else if (t > 1.0f)
        t = 1.0f;
    if (t < step) {
        GetBezierPoint(m_init, points[0], width, t);
        GetBezierPoint(m_init, points[1], unused, t + step);
        direction = Vector(points[1].x - points[0].x, points[1].y - points[0].y, points[1].z - points[0].z);
    } else if (t > 1.0f - step) {
        GetBezierPoint(m_init, points[0], width, t);
        GetBezierPoint(m_init, points[1], unused, t - step);
        direction = Vector(points[0].x - points[1].x, points[0].y - points[1].y, points[0].z - points[1].z);
    } else {
        GetBezierPoint(m_init, points[0], width, t);
        GetBezierPoint(m_init, points[1], unused, t - step);
        GetBezierPoint(m_init, points[2], unused, t + step);
        direction = Vector(points[0].x - points[1].x, points[0].y - points[1].y, points[0].z - points[1].z);
        direction += Vector(points[2].x - points[0].x, points[2].y - points[0].y, points[2].z - points[0].z);
    }
    direction.Normalise();
    direction = Vector(direction.z, 0.0f, -direction.x);
    direction *= (float)(width * 0.5f);
    edges[1] = points[0];
    edges[0] = points[0];
    edges[0] -= direction;
    edges[1] += direction;
    edges[0].y = edges[1].y = points[0].y;
}
