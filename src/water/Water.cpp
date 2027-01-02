// Water.cpp — cWaterSheet object-registry factory. PS2 twin Water.cpp. Backend base.

#include "Splashes.h"
#include "ObjectAt.h"
#include "MinMax.h"
#include "ActiveLights.h"   // cActiveLights (SetupLights 4th arg)
#include "Water.h"
#include "SubFrame.h"
#include "TextureBlends.h"   // cTextureBlends / cTextureBlend (promoted from a .cpp-local view 03.12.2026)
#include "MathsConstants.h"
#include "FMemset.h"         // fmemset -- the engine's fast fill
#include "FloatToInt.h"
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsFPS
#include "VertexBuffer.h"

#include <new>

// cRegisterWaterSheet::MakeGameObj(int, void*)  (OG 0x4f8290, 0x25 bytes) — allocate a cWaterSheet (0x3a8) and construct it from
// the init data; null on allocation failure. Correlated to PS2 cRegisterWaterSheet::MakeGameObj by unique object size 0x3a8.
void *cRegisterWaterSheet::MakeGameObj(int /*version*/, void *initData)
{
    return new cWaterSheet(*(sInitWaterSheet *)initData);
}

// cWaterSheet::cWaterSheet(sInitWaterSheet&)  (OG 0x004f6f70, 0x243 bytes; PS2 0x002c74d0) -- keep a copy of the
// descriptor, one step coarser on slow renderers and one finer on fast ones, and work out the grid from it.
cWaterSheet::cWaterSheet(sInitWaterSheet &init) : cObject(9, &init, 0)
{
    m_init = init;
    if (gpRenderer->m_detailLevel <= 3) {
        if (m_init.m_columns > 1 && m_init.m_rows > 1) {
            m_init.m_columns--;
            m_init.m_rows--;
            m_init.m_stiffness *= 0.5f;
        }
    } else if (gpRenderer->m_detailLevel > 9) {
        if (m_init.m_columns < 4 && m_init.m_rows < 4) {
            m_init.m_columns++;
            m_init.m_rows++;
            m_init.m_stiffness *= 2.0f;
        }
    }

    m_init.m_columns = 1 << (m_init.m_columns + 3);
    m_init.m_rows = (1 << (m_init.m_rows + 3)) + 1;
    m_dropTimer = m_init._unk16c;
    m_aspect = (float)m_init.m_columns / (float)m_init.m_rows;
    m_numCells = m_init.m_rows * m_init.m_columns;
    _unk78 = m_init.m_columns - 1;
    m_rowShift = 0;
    int columns = m_init.m_columns;
    while (!(columns & 1)) {
        columns >>= 1;
        m_rowShift++;
    }

    m_width = init.m_size[0];
    m_uvPerUnit.u = init.m_uvScale.u / init.m_size[0];
    m_length = init.m_size[1];
    m_uvPerUnit.v = init.m_uvScale.v / init.m_size[1];
    float half = Larger(m_width, m_length) * 0.5f;
    m_radius = (float)sqrt(half * half * 2.0f);

    for (int i = 0; i < 4; i++) {
        m_lodCountA[i] = 0;
        m_lodCountB[i] = 0;
        m_buffers[i] = 0;
    }
    m_cells = 0;
    m_vertexBuffer = 0;
    m_renderGroup = 0;
    m_lod = -1;
    m_totalHeight = 0.0f;       // port: read by GetSubFrameHeight before the first step
}

// cWaterSheet::InitialiseObject()  (OG 0x004f71f0, 0x3c8 bytes; PS2 0x002c7bf0, vtable slot 4) -- build one strip index
// buffer per LOD, the flat height grid, the material, the vertex buffer and the render group with its texture stages,
// then let the simulation run for a second so the water starts out moving.
void cWaterSheet::InitialiseObject()
{
    cObject::InitialiseObject();

    int i;
    for (i = 0; i < 4; i++) {
        m_lodCountA[i] = ((m_init.m_columns >> i) * 2 + 1) * ((m_init.m_rows - 1) >> i);
        m_lodCountB[i] = (((m_init.m_rows - 1) >> i) + 1) * (m_init.m_columns >> i);
        m_buffers[i] = (cPrimitiveBuffer *)gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_1, m_lodCountA[i]);
        if (m_buffers[i] != 0 && m_buffers[i]->Open(0, 0, 1) == 1) {
            m_buffers[i]->SetRectangleStripIndices(m_init.m_columns >> i, ((m_init.m_rows - 1) >> i) + 1);
            m_buffers[i]->Close(1, 1);
        }
    }

    m_cells = new sRipplePair[(size_t)m_numCells];
    fmemset(m_cells, 0, (size_t)m_numCells * sizeof(sRipplePair));

    m_init.m_materialProps.props.m_blendMode = m_init.m_materialProps.props.m_unknown44 < 0.01f ? 0 : 1;
    m_material = gpRenderer->LoadMaterial(&m_init.m_materialProps, 1);

    m_renderGroup = new cRenderGroup;
    m_texture0 = -1;
    m_texture1 = -1;
    m_vertexBuffer = gpRenderer->CreateVertexBuffer(0xf, m_lodCountB[0], 1, 1);
    m_vertexBuffer->SetDirectAccess(1);
    m_renderGroup->SetVertexBuffer(m_vertexBuffer);
    m_renderGroup->SetPrimitiveBuffer(m_buffers[0]);
    m_renderGroup->SetNumPrimitives(m_lodCountA[0] - 2);
    m_renderGroup->SetNumVertices(m_lodCountB[0]);
    m_texture1 = gpRenderer->LoadTexture(m_init.m_texture.name, 0, -1, 1, 1);
    m_vertexBuffer->SetWater(m_texture1, &m_init.m_centre, m_width, m_length);     // port
    gLiquids.AddSheet(this, m_texture1, m_init.m_centre, m_init.m_orientation, m_width, m_length);
    m_renderGroup->SetMaterial(m_material);
    m_renderGroup->m_textureBlends.Clear();
    m_renderGroup->m_textureBlends.AddBlend(0, m_texture1, 0, 3);

    if (m_init.m_reflection < 0.05f)
        m_init.m_reflectTexture.name[0] = 0;
    if (m_init.m_reflectTexture.name[0] != 0) {
        m_texture0 = gpRenderer->LoadTexture(m_init.m_reflectTexture.name, 9, m_texture1, 1, 1);
        m_renderGroup->m_textureBlends.AddBlend(9, m_texture0, 1, 0);
        m_renderGroup->m_textureBlends.AddBlend(6, 0xffff, 0, 0);
    } else {
        m_init.m_reflection = 1.0f;
    }
    gpRenderer->FinaliseRenderGroup(*m_renderGroup);

    for (i = 0; i < 256; i++)
        m_reflectTable[i] = (unsigned char)FloatToInt((float)((i * i) >> 8) * m_init.m_reflection);

    for (i = 0; i < cAtomPhysics::PhysicsFPS; i++) {
        m_visible = 1;
        UpdateObject(0);
    }
}

// cWaterSheet::ShutDownObject()  (OG 0x004f75c0, 0xc3 bytes; PS2 0x002c8120, vtable slot 7) — unless suppressed
// (flag @+8 bit0), unload the two water textures (@+0xb0/+0xac), tear down + free the render group (@+0xd0, its
// +0x10 cleared first), free the material (@+0xa8) and the owned buffer (@+0xb8), then shut down the 4 sub-objects
// (@+0xbc..+0xc8, backward, vtable slot 0). Always run the cObject base teardown.
void cWaterSheet::ShutDownObject()
{
    gLiquids.Remove(this);              // port
    if (!m_State.active) {
        gpRenderer->UnloadTexture(m_texture0, 1);
        gpRenderer->UnloadTexture(m_texture1, 1);
        m_renderGroup->f10 = 0;
        cRenderGroup *rg = m_renderGroup;
        if (rg != 0) {
            rg->~cRenderGroup();
            operator delete(rg);
        }
        m_renderGroup = 0;
        gpRenderer->UnloadMaterial(m_material);
        delete[] m_cells;
        m_cells = 0;
        for (int i = 3; i >= 0; i--) {
            if (m_buffers[i] != 0) {
                m_buffers[i]->Delete();
                m_buffers[i] = 0;
            }
        }
    }
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// cWaterSheet::~cWaterSheet()  (OG 0x004f71e0, 0x0b bytes) — restore the vtable (0x005370f4) @+0 then tail-call
// (jmp) the cObject base dtor 0x004a2ed0. (ShutDownObject already freed the owned resources.) VC6
// keeps it out-of-line so the ??_G thunk emits a real masked-reloc CALL.
// 03.12.2026: a REAL destructor on the cObject base -- the compiler emits the vptr store and the jump.
cWaterSheet::~cWaterSheet()
{
}

// One cell of the water-height simulation: {height, velocity}, stride 8. The array base lives at
// cWaterSheet+0xb8 and the row shift at +0x7c, so a cell index is `col + (row << shift)`.
// sRipplePair: include/Water.h (03.12.2026).

// cRegisterWaterSheet::cRegisterWaterSheet()  (OG 0x004f8270, 0x1a bytes; `ret` at 0x004f8289, then SIX
// `90` before cRegisterWaterSheet::MakeGameObj at 0x004f8290 -- the +0x20 spacing.)
// ORACLE: LR2.MAP 1368 places gRegisterWaterSheet in `Water.cpp`, this TU; the .bss line at 23916 gives
// the object 0x1c bytes, exactly sizeof(cClassRegistration).
//
// The fourteenth instance of the 0x1a registration idiom, and the FIFTH in the absolute-addressing
// encoding: `b9 <imm32>` receiver (5B) + `c7 05 <abs32> <imm32>` store (10B). 5+5+5+10+1 == 0x1a.
// The call displacement here is NEGATIVE (0x004f827f - 0x3b07f == 0x004bd200): the registration ctor sits
// BELOW this TU in the image, unlike every earlier instance in this vein.
//
// The pushed literal is at 0x0054b944 and READS "cWaterSheet".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// Corroboration independent of the codegen: MakeGameObj at +0x20 opens `push 0x3a8` -- and note the
// encoding is `68 a8 03 00 00`, the imm32 form, because 0x3a8 does not fit the SIGN-EXTENDED `6a imm8`
// range at all (37h).
// ---- TU-local views + globals for cWaterSheet::Render ---------------------------------------
#include "Random.h"

// cWaterSheet::Drop()  (OG 0x004f7690, 0x212 bytes; PS2 0x002c8200) -- let a drop fall somewhere along the sheet's
// long side, or on either edge when it is about square: push the cell and the eight around it down.
void cWaterSheet::Drop()
{
    unsigned int alongRow;
    if (m_aspect > 2.0f)
        alongRow = 1;
    else if (m_aspect < 0.5f)
        alongRow = 0;
    else
        alongRow = cRandomWrapper::GetRandomWrapper()->b1.Rand();

    int col, row;
    if (alongRow & 1) {
        cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
        col = FloatToInt(random->GetNonCriticalRandFloat((float)m_init.m_columns - 3.1f) + 1.1f);
        row = 2;
    } else {
        col = 2;
        cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
        row = FloatToInt(random->GetNonCriticalRandFloat((float)m_init.m_rows - 3.1f) + 1.1f);
    }

    m_cells[((row - 1) << m_rowShift) + col - 1].v -= m_init.m_dropDepth;
    m_cells[((row - 1) << m_rowShift) + col].v -= m_init.m_dropDepth;
    m_cells[((row - 1) << m_rowShift) + col + 1].v -= m_init.m_dropDepth;
    m_cells[(row << m_rowShift) + col - 1].v -= m_init.m_dropDepth;
    m_cells[(row << m_rowShift) + col].v -= m_init.m_dropDepth;
    m_cells[(row << m_rowShift) + col + 1].v -= m_init.m_dropDepth;
    m_cells[((row + 1) << m_rowShift) + col - 1].v -= m_init.m_dropDepth;
    m_cells[((row + 1) << m_rowShift) + col].v -= m_init.m_dropDepth;
    m_cells[((row + 1) << m_rowShift) + col + 1].v -= m_init.m_dropDepth;
}

// cWaterSheet::Fn4f7c90(col, row, cl, cr, ru, rd)  (OG 0x004f7c90, 0x7a) -- the per-cell ripple
// step: average the four neighbours, accelerate the cell toward that average, damp it, and accumulate the
// resulting surface height into the running total @+0x70.
//
// SIZE 0x7a CONFIRMED: `ret 0x18` at 0x004f7d07, six `90` bytes, next function at 0x004f7d10. **`ret 0x18`
// IS the argument count** -- 24 bytes = six dwords, with `this` in ECX.
//
// NO FRAME AT ALL: four register pushes and no `sub esp`, so there are no locals -- every intermediate
// lives in a register or on the x87 stack.
//
// NOT AN x87 REJECT: one value is threaded through ST0 from the first `fld` to the final `fstp` -- no FXCH,
// no FLD STn, nothing left across a branch (there are no branches). The two non-popping `fst [edi+4]`
// stores are what keep it in ST0 across the decay multiply.
//
// OPERAND ORDER IS PER-INDEX AND NOT UNIFORM -- taken from the listing, not normalised:
//   ru/rd:  (r << shift) + col     (`add ebx,ebp` / `add ebp,ecx`)
//   cl:     cl + (row << shift)    (`add ecx,edx`)
//   cr:     (row << shift) + cr    (`add edx,ecx`)
//   cell:   col + (row << shift)   (`add edi,edx`)
// The neighbour sum is accumulated in the order ru, rd, cl, cr.
//
// The final line is likewise written in the OG's order -- `fadd [edi]` then `fadd [eax+0x70]` means the new
// velocity is the LEFT operand, so `total = v + cell->h + total`, not `total += v + cell->h`.
//
// 0x0052f49c = 0.25f (the same pooled constant tick 14i verified); +0x2a4 is the acceleration/stiffness
// factor and +0x244 the per-step decay. Both are read straight off `this`, so no naming is needed.
// An inline: UpdateObject 0x004f78b0 expands it five times and calls this copy, laid out right behind it, for the last three.
inline void cWaterSheet::Fn4f7c90(int col, int row, int cl, int cr, int ru, int rd)
{
    int          shift   = m_rowShift;
    int          rowBase = row << shift;
    sRipplePair *pairs   = m_cells;
    sRipplePair *cell    = &pairs[col + rowBase];

    float v = pairs[(ru << shift) + col].h
            + pairs[(rd << shift) + col].h
            + pairs[cl + rowBase].h
            + pairs[rowBase + cr].h;

    v = v * 0.25f;
    v = (v - cell->h) * m_init.m_stiffness + cell->v;
    cell->v = v;
    v = v * m_init.m_damping;
    cell->v = v;

    // SPLIT DELIBERATELY. As one expression -- `total = v + cell->h + total` -- VC6 RE-ASSOCIATES it into
    // `(total + cell->h) + v`: it emits `fld [total]; fadd [cell->h]`, then `fadd st,st(1)` against the
    // still-live v, and needs a trailing `fstp st(0)` to drop the spare register. Completing `v + cell->h`
    // in its own statement keeps the whole chain on ST0 exactly as the OG does.
    v = v + cell->h;
    m_totalHeight = v + m_totalHeight;
}

// The same step for a cell away from the edges, whose neighbours lie around it in memory. Expanded at 0x004f7aec, its
// only use; name [inferred].
inline void cWaterSheet::StepInnerCell(sRipplePair *cell)
{
    float v = cell[m_init.m_columns].h + cell[-m_init.m_columns].h + cell[-1].h + cell[1].h;
    v = v * 0.25f;
    v = (v - cell->h) * m_init.m_stiffness + cell->v;
    cell->v = v;
    v = v * m_init.m_damping;
    cell->v = v;
    v = v + cell->h;
    m_totalHeight = v + m_totalHeight;
}

// cWaterSheet::UpdateObject(float)  (OG 0x004f78b0, 0x3d6 bytes; PS2 0x002c85c0, vtable slot 6) -- one step of the ripples
// while the sheet is seen and the detail level allows it. The sheet wraps round on both axes, so its edges are stepped
// one by one. Afterwards the cells move, less the mean height, so the water neither rises nor sinks.
int cWaterSheet::UpdateObject(float /*dt*/)
{
    if (m_visible) {
        m_visible = 0;
        if (gpRenderer->m_detailLevel > 2) {
            int columns = m_init.m_columns;
            if (m_init._unk16c != 0) {
                m_dropTimer++;
                if (m_dropTimer >= m_init._unk16c) {
                    m_dropTimer = 0;
                    Drop();
                }
            }

            m_totalHeight = 0.0f;
            int column;
            Fn4f7c90(0, 0, columns - 1, 1, m_init.m_rows - 1, 1);
            for (column = 1; column < m_init.m_columns - 1; column++)
                Fn4f7c90(column, 0, column - 1, column + 1, m_init.m_rows - 1, 1);
            Fn4f7c90(column, 0, column - 1, 0, m_init.m_rows - 1, 1);

            sRipplePair *cell = &m_cells[m_init.m_columns];
            int row;
            for (row = 1; row < m_init.m_rows - 1; row++) {
                Fn4f7c90(0, row, columns - 1, 1, row - 1, row + 1);
                cell++;
                for (column = 1; column < m_init.m_columns - 1; column++) {
                    StepInnerCell(cell);
                    cell++;
                }
                Fn4f7c90(columns - 1, row, columns - 2, 0, row - 1, row + 1);
                cell++;
            }

            Fn4f7c90(0, row, columns - 1, 1, m_init.m_rows - 2, 0);
            for (column = 1; column < m_init.m_columns - 1; column++)
                Fn4f7c90(column, row, column - 1, column + 1, m_init.m_rows - 2, 0);
            Fn4f7c90(column, row, column - 1, 0, m_init.m_rows - 2, 0);

            int count = m_lodCountB[0];
            cell = m_cells;
            m_totalHeight /= (float)count;
            for (int i = 0; i < count; i++) {
                cell->h += cell->v - m_totalHeight;
                cell++;
            }
            m_lod = -1;
        }
    }
    return 0;
}

#include <math.h>

// cWaterSheet::UpdateVertexBuffer()  (OG 0x004f7d10, 0x333; PS2 UpdateVertexBuffer__11cWaterSheetFv 0x002c8d40) -- write the
// grid for the current level of detail: position, normal from the height difference to the next column and row, the
// material's colour with the reflection strength for that slope as alpha, and texture coordinates shifted by the normal.
// port: the height of a cell between two steps: take back a part of what UpdateObject has added last.
inline float cWaterSheet::GetSubFrameHeight(int cell, float back) const
{
    return m_cells[cell].h - (m_cells[cell].v - m_totalHeight) * back;
}

void cWaterSheet::UpdateVertexBuffer()
{
    const float back = gpRenderer->m_detailLevel > 2 ? gSubFrame : 0.0f;       // port: below that the water stands still
    int step = 1 << m_lod;
    float left = m_width * -0.5f;
    int rowStep = m_init.m_columns << m_lod;
    int columns = m_init.m_columns >> m_lod;
    int rows = ((m_init.m_rows - 1) >> m_lod) + 1;
    float columnScale = 1.0f / (float)(columns - 1);
    float rowScale = 1.0f / (float)(rows - 1);
    float stepX = columnScale * m_width;
    float stepZ = rowScale * m_length;
    float stepU = columnScale * m_init.m_uvScale.u;
    float stepV = rowScale * m_init.m_uvScale.v;

    if (m_vertexBuffer->Open(0, columns * rows, 1, 0) == 1) {
        int vertexSize = m_vertexBuffer->GetVertexSize();
        char *vertex = (char *)m_vertexBuffer->GetVector(0);
        int normalOffset = m_vertexBuffer->GetNormalOffset();
        int colourOffset = m_vertexBuffer->GetColourOffset();
        int uvOffset = m_vertexBuffer->GetTextureCoordsOffset();
        int vOffset = uvOffset + 4;
        cBGRA colour;
        colour.r = (unsigned char)FloatToInt(Smaller(1.0f, m_init.m_materialProps.props.m_colour10.r) * 255.0f);
        colour.g = (unsigned char)FloatToInt(Smaller(1.0f, m_init.m_materialProps.props.m_colour10.g) * 255.0f);
        colour.b = (unsigned char)FloatToInt(Smaller(1.0f, m_init.m_materialProps.props.m_colour10.b) * 255.0f);

        Vector position;
        position.z = m_length * -0.5f;
        float v = 0.0f;
        int row = 0;
        int nextRow = rowStep;
        do {
            position.x = left;
            float u = 0.0f;
            int column = step;
            float height = GetSubFrameHeight(row, back);
            do {
                position.y = height;
                height = GetSubFrameHeight(row + column, back);
                Vector normal;
                normal.x = position.y - height;
                normal.z = position.y - GetSubFrameHeight(nextRow + column, back);
                float scale = 1.0f / sqrtf(1.0f + (normal.x * normal.x + normal.z * normal.z));
                normal.x *= scale;
                normal.y = scale;
                normal.z *= scale;
                colour.a = m_reflectTable[FloatToInt(scale * 255.0f)];
                *ObjectAt<Vector>(vertex) = position;
                *ObjectAt<Vector>(vertex + normalOffset) = normal;
                *(cBGRA *)(vertex + colourOffset) = colour;
                float du = normal.x * -0.05f;
                *ObjectAt<float>(vertex + uvOffset) = du + u;
                float dv = normal.z * -0.05f;
                *ObjectAt<float>(vertex + vOffset) = dv + v;
                vertex += vertexSize;
                position.x += stepX;
                u += stepU;
                column = (column + step) & _unk78;
            } while (column != step);
            position.z += stepZ;
            v += stepV;
            row = nextRow;
            nextRow += rowStep;
            if (nextRow >= m_numCells)
                nextRow -= m_numCells;
        } while (row != 0);
        m_vertexBuffer->Close(1);
    }
}

#include "Camera.h"   // gCurrentCamera (cCamera*, 0x00679ef0): m_cullingPlanes @+0x270, cMobilePhysics @+0x58

// 0x004aa730 -- RESOLVED 2026-09-02 (tick 178). Tick 177 left this address-named because the oracle has
// two methods with the identical signature, cCullingPlanes::IsSphereClipped and
// cCullingPlanes::IsSphereInside, both 132 bytes and both unassigned, and the call site's `== 1` only
// told me the polarity I would EXPECT. Reading the callee's own body settled it: it returns 0 the moment
// one plane gives dot(pos - point, normal) <= -radius and 1 only if every plane passes, so 1 means
// NOT CLIPPED -- IsSphereInside. It is now declared in include/CullingPlanes.h and defined in
// src/models/Models.cpp, the oracle owner TU.
#include "CullingPlanes.h"




// cWaterSheet::Render()  (OG 0x004f8050, 0x157; PS2 0x2c9220; vtable slot 12) -- when the sheet's sphere is in view, pick the level of
// detail from the camera distance in radii (under 2, 4, 8, else the coarsest), rebuild the buffer if it changed,
// then draw at once or queue the sheet for the sorted pass. Nothing is drawn when the sheet is culled.
void cWaterSheet::Render()
{
    if (gCurrentCamera->IsSphereInside(&m_init.m_centre, m_radius) == 1) {
        m_visible = 1;
        float limit = 2.0f;
        Vector v = m_init.m_centre;
        v -= *gCurrentCamera->GetPosition();
        float ratio = v.GetLengthSquared();
        ratio = (float)sqrt(ratio) / m_radius;
        int lod = 3;
        for (int i = 0; i < 4; i++) {
            if (ratio < limit) {
                lod = i;
                break;
            }
            limit *= 2.0f;
        }
        if (m_lod != lod) {
            m_lod = lod;
            UpdateVertexBuffer();
            int numPrims = m_lodCountA[m_lod] - 2;
            m_renderGroup->f0 = (unsigned short)numPrims;
            int numVerts = m_lodCountB[m_lod];
            m_renderGroup->f2 = (unsigned short)numVerts;
            m_renderGroup->f10 = m_buffers[m_lod];
            if (gSubFrame != 0.0f)
                m_lod = -1;             // port: written for this picture only
        }
        if (m_init.m_materialProps.props.m_blendMode == 0) {
            RenderDirectly(0);
        } else {
            int zOrder = GetZOrder();
            gpRenderer->AddSorted(RENDER_TYPE_5, 0, this, zOrder);
        }
    }
}

// cWaterSheet::GetZOrder()  (OG 0x004f81b0, 0x12; PS2 GetZOrder__11cWaterSheetFv 0x2c93d0) -- the sheet's
// depth sort key, read straight off the render device.
//
// NAMED BY A BRACKETED RUN WHOSE PRECONDITIONS HOLD: the oracle runs Render -> GetZOrder ->
// RenderDirectly, and on the PC the already-rowed Render 0x004f8050 and RenderDirectly 0x004f81d0 bracket
// exactly this one unrowed extent, in that order. Of the unassigned Water.cpp symbols only GetZOrder is
// anywhere near 18 bytes and not a constant-returning stub, and the bare `ret` gives zero arguments.
//
// CORROBORATED BY AN ALREADY BYTE-MATCHED FUNCTION IN ANOTHER TU: cSea::Render 0x004fe440 computes its
// DrawBatch sort key as `(dev->field1c - 3) << dev->field14` off the same two sRenderContext fields. This
// is the same expression with 1 instead of 3, so those fields really are the depth-sort pair and this
// really is a z-order.
int cWaterSheet::GetZOrder()
{
    const cSortedRenderCache *cache = gpRenderer->sortedCache;
    return (cache->tableSize - 1) << cache->field14;
}

// RenderDirectly drives four real cRenderer virtuals (Renderer.h): SetWorldMatrix(const Quaternion*,const Vector*)
// slot 11, SetupLights slot 15, SetCustomAlpha slot 75 (float: slot 74 reads the stored dword back as a float),
// ProcessAndRenderGeometry slot 19.

// cWaterSheet::RenderDirectly(void*)  (OG 0x004f81d0, 0x8f; PS2 RenderDirectly__11cWaterSheetFPv
// 0x2c93f0) -- vtable slot 13 of 0x005370f4, with the table pinned to the cObject layout by both anchor
// slots (slot1 cObject::StoreSubFrameState 0x004a3010, slot18 cObject::LinkToOcclusion 0x004a30e0).
//
// **The `void *` argument is NEVER READ** -- nothing touches the incoming stack slot; the signature is
// (void*) because the terminator is `ret 4` and slot 13 is RenderDirectly(void*).
//
// gpRenderer is re-read at EVERY call (four separate `mov ecx,[0x00549dfc]`), so it is deliberately NOT
// hoisted into a local here -- the usual "a global read more than once wants a local" lever points the
// other way in this body, and the OG says which way.
void cWaterSheet::RenderDirectly(void *)
{
    cActiveLights lights;

    lights.mask = ~0u;
    lights.direction.x = 0.0f;
    lights.direction.y = 0.0f;
    lights.direction.z = 0.0f;
    gpRenderer->SetWorldMatrix(&m_init.m_orientation, &m_init.m_centre);
    gpRenderer->SetupLights(&m_init.m_centre, m_radius, 0, lights);
    gpRenderer->SetCustomAlpha(1.0f - m_init.m_reflection);
    gpRenderer->ProcessAndRenderGeometry(*m_renderGroup);
}


inline cRegisterWaterSheet::cRegisterWaterSheet()
    : cClassRegistration("cWaterSheet")
{
}

cRegisterWaterSheet gRegisterWaterSheet;    // 0x006e4eb0
cClassRegistration *pRegisterWaterSheet = &gRegisterWaterSheet;   // 0x0054b940

// cRegisterWaterSheet::ConvertInitDataToNewFormat(void*, unsigned int&, int, unsigned int)  (OG 0x004f82c0, 0x185
// bytes; PS2 0x002c94f0) -- turn a version 1 record into the current one, in place, if the buffer has room.
int cRegisterWaterSheet::ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int bufferSize)
{
    if (version == 1 && bufferSize >= sizeof(sInitWaterSheet)) {
        size = sizeof(sInitWaterSheet);
        sInitWaterSheetVersion1 old = *(sInitWaterSheetVersion1 *)data;
        sInitWaterSheet *init = (sInitWaterSheet *)data;
        init->_unk16c = old._unk14c;
        init->m_texture = old.m_texture;
        init->m_uvScale.u = old.m_uvScale;
        init->m_uvScale.v = old.m_uvScale;
        init->m_columns = old.m_columns;
        init->m_rows = old.m_rows;
        init->m_materialProps.Convert(old.m_shadeProps);
        init->m_orientation = old.m_orientation;
        init->m_centre = old.m_centre;
        init->m_reflectTexture = old.m_reflectTexture;
        init->m_stiffness = old.m_stiffness;
        init->m_reflection = old.m_reflection;
        init->m_damping = old.m_damping;
        init->m_dropDepth = old.m_dropDepth;
        init->m_size[0] = old.m_width;
        init->m_size[1] = old.m_length;
        return 1;
    }
    return 0;
}
