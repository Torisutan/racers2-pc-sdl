// Splines.cpp - cSpline, cCubicSpline and cRegisterSpline (PS2 oracle Splines.cpp, LR2.MAP).

#include "ClassRegistration.h"   // cClassRegistration + m_vt (0x004bd200, DONE)


#include "Spline.h"
#include "PrimitiveBuffer.h"   // cPrimitiveBuffer::nextIndex (MakeModel index writes)
#include "FileName.h"
#include "MathsConstants.h"
#include "Splines.h"
#include "SplinePoint.h"
#include "Application.h"       // cApplication::IsEditor
#include "DebugHandling.h"     // Fatal
#include "RenderObject.h"
#include "Renderer.h"
#include "Models.h"            // cModel -- the preview model
#include "Textures.h"          // cShadeProps

// cRegisterSpline - the object-registry factory for cSpline. Its identity is measured, not guessed: the
// name literal its ctor pushes (0x0054ab2c) reads "cSpline", and the vtable it stores (0x005369d8) has
// slot 1 = 0x004d0b90 = cRegisterSpline::MakeGameObj (PS2 0x0021C820, MAP 13984). LR2.MAP attests
// __vt__15cRegisterSpline in Splines.cpp (MAP 1856) and the .bss global RegisterSpline, size 0x1c
// (MAP 23694). There is NO PS2 __ct__15cRegisterSpline symbol: the ctor is inlined into
// __sinit_Splines.cpp (MAP 21685, @0038D960) -- the PS2 has no counterpart body for row 0x004d0b70.
struct cRegisterSpline : cClassRegistration {
    cRegisterSpline();
    void *MakeGameObj(int version, void *initData);   // 0x004d0b90 (PS2 0x0021c820)
};

// cRegisterSpline::cRegisterSpline()  (OG 0x004d0b70, 0x1a bytes; PS2 twin: none -- ctor inlined into
// __sinit_Splines.cpp) - the file-scope registry global's DYNAMIC INITIALIZER: run the
// cClassRegistration base ctor with the registry name "cSpline" (literal 0x0054ab2c), then overwrite the
// base vtable with cRegisterSpline's own (0x005369d8). Same idiom, same size and byte-DONE precedent as
// src/splineskeleton/SplineSkeleton.cpp:162-170 (cRegisterSplineSkeleton / RegisterSplineSkeleton).

inline cRegisterSpline::cRegisterSpline()
    : cClassRegistration("cSpline")
{
}

cRegisterSpline RegisterSpline;                   // 0x0067b7a8 (MAP 23694 .bss RegisterSpline, sz 0x1c)
cClassRegistration *pRegisterSpline = &RegisterSpline;   // 0x0054ab28


// cRegisterSpline::MakeGameObj(int, void *)  (PC 0x004d0b90, PAL 0x0021c820). Bit 2 of the control word is
// forced on for every spline.
void *cRegisterSpline::MakeGameObj(int /*version*/, void *initData)
{
    sInitSpline *init = (sInitSpline *)initData;
    init->SetSleepingUpdate(1);
    return new cSpline(init);
}

cCubicSpline gMySpline(3, 1.2f);                  // 0x0067b710 (MAP, 0x88 bytes)

Quaternion DefaultOrientation(Vector(0.0f, 0.0f, 0.0f), 1.0f);   // 0x0067b700

// Model shown for a control point in the editor (PS2 DummyFilename).
sFileName DummyFilename(
    "Game Data\\Editor Only\\Control Point\\Models\\1 meter white diamond.MD2");   // 0x0067b7c8

// PC 0x004d0ee0, deleting destructor 0x004d0e70, PAL 0x0021a3a0. Only the editor shows splines as models.
cSpline::~cSpline()
{
    if (cApplication::GetApp()->IsEditor() && m_renderObject) {
        m_renderObject->ShutDown();
        DeleteRenderObject();
        gpRenderer->UnloadMaterial(MaterialIndex);
        gpRenderer->UnloadTexture(BitMapNum, 1);
    }
    delete m_cubic;
    delete[] m_sections;
}

// cSpline::cSpline(sInitSpline*)  (OG 0x004d0c80, 0x1e7; PS2 0x00219f90) -- take the control points and the basis from
// the spawn record. In the editor every spline also gets a marker object and a model of its own.
cSpline::cSpline(sInitSpline *init)
    : cObject(7, init, 0), m_sections(0), m_closed(init->closed), m_numSections(init->numSections),
      m_tension(init->tension), m_model(0)
{
    m_cachedSteps = -1;
    m_cachedSection = -1;
    m_sections = new cSplSection[(size_t)m_numSections];
    m_cubic = new cCubicSpline(3, m_tension);
    for (int i = 0; i < m_numSections; i++)
        m_sections[i] = init->sections[i];
    CalculateSplineLength();
    if (cApplication::GetApp()->IsEditor()) {
        if (m_numSections < 2)
            Fatal("Not enough control points");
        const Vector origin(0.0f, 0.0f, 0.0f);
        CreateRenderObject(DummyFilename, &origin, &DefaultOrientation, 1);
        m_model = new cModel;
        MakeModel(m_model);
        m_renderObject->m_model = m_model;
    }
}

// cSpline::InitialiseObject()  (OG 0x004d0e90, 0x4b bytes; PS2 0x0021a2e0) -- base init, copy the spawn
// record's sections into m_sections, then cache the total arc length.
void cSpline::InitialiseObject()
{
    cObject::InitialiseObject();
    for (int i = 0; i < m_numSections; i++)
        m_sections[i] = ((sInitSpline *)m_objInit)->sections[i];
    CalculateSplineLength();
    m_cachedSteps = -1;
    m_cachedSection = -1;
}

// cSpline::ShutDownObject()  (vtable slot 7, folded at 0x004ba270)
void cSpline::ShutDownObject()
{
    cObject::ShutDownObject();
}

// PC 0x004d15e0, PAL 0x0021ad20.
cCubicSpline::cCubicSpline(int type, float tension)
    : m_type(type), m_tension(tension)
{
    CreateBasisMatrix();
}

// PC 0x004d17d0, PAL 0x0021af30. Each row is a cubic in ascending powers of t.
void cCubicSpline::CreateFirstDerivative()
{
    for (int i = 0; i < 4; ++i) {
        m_firstDerivative[i][0] = 0.0f;
        m_firstDerivative[i][1] = m_basis[i][1];
        m_firstDerivative[i][2] = 2.0f * m_basis[i][2];
        m_firstDerivative[i][3] = 3.0f * m_basis[i][3];
    }
}

// cSpline::UpdateNormal(Vector&, Vector*)  (OG 0x004d1800, 0xbc bytes) -- LR2.MAP lists the name as unused; the PS2 build
// has it in place. Turns the normal square to the direction; a normal along the direction is left as it was. Static:
// retail passes no object.
void cSpline::UpdateNormal(Vector &direction, Vector *normal)
{
    Vector old = *normal;
    Vector side;
    side.CrossProduct(direction, *normal);
    normal->CrossProduct(side, direction);
    if (normal->x * normal->x + normal->y * normal->y + normal->z * normal->z != 0.0f)
        normal->Normalise();
    else
        *normal = old;
}

// PC 0x004d18c0. The material and texture of the editor's direction arrows; the caller
// 0x004d2670 passes cSpline::MaterialIndex and BitMapNum.
void LoadSplineMaterial(short &material, short &texture)
{
    cShadeProps shade;
    shade.f04 = cRGBA(46, 46, 46, 46);
    shade.f08 = cRGBA(255, 255, 255, 255);
    shade.f0c = cRGBA(255, 255, 255, 255);
    shade.f10 = 1.0f;
    shade.f14 = 0.2f;
    shade.f18 = 0.0f;
    shade.f00 = 0;
    material = (short)gpRenderer->LoadMaterial(shade, 1);
    sFileName fileName;
    texture = (short)gpRenderer->LoadTexture("Game Data\\Editor Only\\Common\\Textures\\Arrow.tga", 0, -1, 1, 1);
}

// cSpline::MakeSectionVertices(int &, int) const  (PC 0x004d1980, PAL 0x0021af80) -- eight cross-sections per
// section; the one at its start belongs to the previous section.
void cSpline::MakeSectionVertices(int &idx, int seg) const
{
    for (int i = 1; i <= 8; i++) {
        float t = (float)i * 0.125f;
        Vector pos;
        Vector normal;
        Vector dir;
        GetPoint(pos, seg, t);
        GetNormal(normal, seg, t);
        GetDirection(dir, seg, t);
        UpdateNormal(dir, &normal);
        AddVerticesForCrossSection(idx, pos, dir, normal);
    }
}

// 0x004d1a20 (PS2 0x0021b0f0). A closed spline includes the section joining its last point to its first.
float cSpline::CalculateSplineLength()
{
    int sections = m_numSections;
    float length = 0.0f;
    if (!m_closed)
        --sections;

    for (int section = 0; section < sections; ++section)
        length += CalculateCurveLength(section, 1.0f, 0.0f, 1);

    m_length = length;
    return length;
}

// cSpline::ReCalculateSplineLength()  (OG 0x004d1a70, 0x27 bytes; PS2 0x0021B180) - re-sum the cached
// per-segment floats: start from 0.0f, drop the last segment when the mode word (+0x5c) is zero, then add
// +0x20-stride floats from (+0x58 -> base)+0x18 for the remaining segment count (+0x60) and publish the
// total at +0x68. PS2 agrees on EVERY offset (+0x5c/+0x60/+0x58/+0x18/+0x20/+0x68) -- no ABI shift, so the
// PS2 body is a trustworthy shape guide here.
// LAST-INSTRUCTION TRAP: the OG terminator is `FST [ecx+68h]`, not FSTP -- the accumulator must stay in
// ST0, so the function RETURNS the length. Declaring it void makes MSVC emit FSTP at 0x004d1a93.
float cSpline::ReCalculateSplineLength()
{
    int mode = m_closed;
    int segs = m_numSections;
    float total = 0.0f;
    if (mode == 0)
        segs--;
    if (segs > 0) {
        cSplSection *p = m_sections;
        do {
            total += p->m_length;
            p++;
            segs--;
        } while (segs != 0);
    }
    m_length = total;
    return total;
}

// cSpline::MakeInitialVertices(int&) const  (OG 0x004d1f70, 0x48 bytes) - the cross-section that closes the start of
// an open spline. LR2.MAP lists the name as unused.
void cSpline::MakeInitialVertices(int &idx) const
{
    Vector pos;
    Vector dir;
    GetPoint(pos, 0, 0.0f);
    GetDirection(dir, 0, 0.0f);
    AddVerticesForCrossSection(idx, pos, dir, m_sections[0].b);
}

#include "Maths.h"
#include "RenderGroup.h"
#include "VertexBuffer.h"
#include "TextureStage.h"

// The preview material and texture, LR2.MAP 9322.
void LoadSplineMaterial(short &materialIndex, short &bitMapNum);   // 0x004d18c0

short cSpline::MaterialIndex;                      // 0x0067b798 (LR2.MAP 23190)
short cSpline::BitMapNum;                          // 0x0067b7c4 (LR2.MAP 23191)

// The stage writer 0x004b5fd0 belongs to AISystem.cpp, where it is described; its real name is not known.

// The helpers below are header inlines in the original. cAIQuad::MakeModel in AISystem.cpp and Models.cpp use the same
// ones; LR2.MAP names GetNumIndices(ePrimitiveType) for this file, the other names are [inferred].
static inline cRenderGroup &RenderGroup(cModel *model, int level, int index)
{
    return model->m_detailLevels[level].groups[index];
}
static inline unsigned short NumVertices(const cRenderGroup &group)
{
    return group.f2;
}
static inline void SetRadius(cModel *model, float radius) // retail passes the radius through the FPU (0x004d2c72)
{
    model->m_radius = radius;
}
// [inferred names] cTextureBlends::AddBlend with the stage written by 0x004b5fd0, which retail calls for the first group.
static inline void AddBlend(cTextureBlends &blends, int mapType, int texture, int b6, int b7)
{
    if (blends.m_count < 4) {
        ((cTextureStage *)&blends.m_blends[blends.m_count++])->Set(mapType, texture, b6, b7);
        blends.m_mapTypes |= 1 << mapType;
    }
}

// cSpline::MakeModel(cModel *) -- PC 0x004d2670, PS2 0x0021bfb0. The preview model: group 0 is a tube with eight sides
// around the spline, group 1 a line strip from every section to the end of its second vector.
static inline unsigned short Index(int index) { return (unsigned short)index; }   // [ours] of a vertex

void cSpline::MakeModel(cModel *pModel)
{
    if (m_numSections < 2)
        return;

    LoadSplineMaterial(MaterialIndex, BitMapNum);

    pModel->m_magic = 0x314c444d;   // "MDL1"
    pModel->AllocateDetailLevels(1);
    pModel->DetailLevel(0).groupCount = 2;
    pModel->DetailLevel(0).groups = new cRenderGroup[2];

    RenderGroup(pModel, 0, 0).SetMaterial(MaterialIndex);
    RenderGroup(pModel, 0, 0).m_textureBlends.Clear();
    AddBlend(RenderGroup(pModel, 0, 0).m_textureBlends, 0, BitMapNum, 0, 3);

    int numTubes = m_closed ? m_numSections : m_numSections - 1;
    int numSides = numTubes * 8;
    RenderGroup(pModel, 0, 0).SetNumPrimitives(numSides * 4);
    RenderGroup(pModel, 0, 0).SetNumVertices(numSides * 8);
    if (!m_closed)
        RenderGroup(pModel, 0, 0).f2 += 8;
    RenderGroup(pModel, 0, 0).SetVertexBuffer(gpRenderer->CreateVertexBuffer(0xb, NumVertices(RenderGroup(pModel, 0, 0)), 1, 1));

    unsigned short k;
    int vertex = 0;
    if (!m_closed)
        MakeInitialVertices(vertex);
    for (int i = 0; i < m_numSections - 1; i++)
        MakeSectionVertices(vertex, i);
    if (m_closed)
        MakeSectionVertices(vertex, m_numSections - 1);

    RenderGroup(pModel, 0, 0).SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer((ePrimitiveType)0, RenderGroup(pModel, 0, 0).GetNumIndices((ePrimitiveType)0)));
    if (RenderGroup(pModel, 0, 0).GetPrimitiveBuffer()->Open(0, RenderGroup(pModel, 0, 0).GetNumIndices((ePrimitiveType)0), 1) == 1) {
        int numQuads = numTubes << 3;
        if (m_closed)
            numQuads--;
        for (k = 0; k < numQuads; k++) {
            unsigned short indices[12] = {
                Index(k * 8 + 2), Index(k * 8 + 8), Index(k * 8 + 6), Index(k * 8 + 6), Index(k * 8 + 8), Index(k * 8 + 12),
                Index(k * 8 + 3), Index(k * 8 + 7), Index(k * 8 + 9), Index(k * 8 + 9), Index(k * 8 + 7), Index(k * 8 + 13)
            };
            RenderGroup(pModel, 0, 0).GetPrimitiveBuffer()->AddIndices(indices, 12);
        }
        if (m_closed) {
            unsigned short indices[12] = {
                Index(k * 8 + 2), 0, Index(k * 8 + 6), Index(k * 8 + 6), 0, 4,
                Index(k * 8 + 3), Index(k * 8 + 7), 1, 1, Index(k * 8 + 7), 5
            };
            RenderGroup(pModel, 0, 0).GetPrimitiveBuffer()->AddIndices(indices, 12);
        }
        RenderGroup(pModel, 0, 0).GetPrimitiveBuffer()->Close(1, 1);
    }

    cRenderGroup &line = RenderGroup(pModel, 0, 1);
    line.SetMaterial(MaterialIndex);
    line.m_textureBlends.Clear();
    line.m_textureBlends.AddBlend(0, -1, 0, 3);
    line.SetNumPrimitives(m_numSections);
    line.SetNumVertices(m_numSections * 2);
    line.SetVertexBuffer(gpRenderer->CreateVertexBuffer(0xb, NumVertices(line), 1, 0));
    if (line.GetVertexBuffer()->Open(0, 0, 1, 0) == 1) {
        line.GetVertexBuffer()->SetVertex(0);
        for (k = 0; k < m_numSections; k++) {
            line.GetVertexBuffer()->SetVector(m_sections[k].a);
            line.GetVertexBuffer()->SetNormal(Vector(0.0f, 0.0f, 1.0f));
            line.GetVertexBuffer()->SetTextureCoord(0, cTextureUV(0.0f, 0.0f));
            line.GetVertexBuffer()->SetNextVertex();
            line.GetVertexBuffer()->SetVector(Vector(m_sections[k].a.x + m_sections[k].b.x, m_sections[k].a.y + m_sections[k].b.y,
                                      m_sections[k].a.z + m_sections[k].b.z));
            line.GetVertexBuffer()->SetNormal(Vector(0.0f, 0.0f, 1.0f));
            line.GetVertexBuffer()->SetTextureCoord(0, cTextureUV(0.0f, 0.0f));
            line.GetVertexBuffer()->SetNextVertex();
        }
        line.GetVertexBuffer()->Close(1);
    }

    line.SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer((ePrimitiveType)3, line.GetNumIndices((ePrimitiveType)3)));
    if (line.GetPrimitiveBuffer()->Open(0, 0, 1) == 1) {
        for (k = 0; k < m_numSections; k++) {
            unsigned short indices[2] = { Index(k * 2), Index(k * 2 + 1) };
            line.GetPrimitiveBuffer()->AddIndices(indices, 2);
        }
        line.GetPrimitiveBuffer()->Close(1, 1);
    }

    SetRadius(pModel, cModel::MAX_RADIUS);
}


static inline void Subtract(Vector &v, const Vector &other)   // [inferred]
{
    v.x -= other.x;
    v.y -= other.y;
    v.z -= other.z;
}

static inline void Scale(Vector &v, float scale)   // [inferred]
{
    v.x *= scale;
    v.y *= scale;
    v.z *= scale;
}

static inline void AddScaled(Vector &v, const Vector &other, float scale)   // [inferred]
{
    v.x += other.x * scale;
    v.y += other.y * scale;
    v.z += other.z * scale;
}

// The point at `t` (0 to 1) between control point `section` and the next one. (PC 0x004d0f60, PAL 0x0021a480)
void cSpline::GetPoint(Vector &out, int section, float t) const
{
    int next = section + 1;
    if (next >= m_numSections) {
        if (m_closed)
            next = 0;
        else
            next = m_numSections - 1;
    }
    if (m_sections[section].m_straight) {
        out = m_sections[next].a;
        Subtract(out, m_sections[section].a);
        Scale(out, t);
        out += m_sections[section].a;
        return;
    }

    int previous;
    if (section > 0)
        previous = section - 1;
    else if (m_closed)
        previous = m_numSections - 1;
    else
        previous = 0;
    int afterNext = next + 1;
    if (afterNext >= m_numSections) {
        if (m_closed)
            afterNext = 0;
        else
            afterNext = m_numSections - 1;
    }

    float w0 = m_cubic->m_basis[0][0];
    float w1 = m_cubic->m_basis[1][0];
    float w2 = m_cubic->m_basis[2][0];
    float w3 = m_cubic->m_basis[3][0];
    if (t != 0.0f) {
        float t2 = t * t;
        float t3 = t2 * t;
        w0 += m_cubic->m_basis[0][3] * t3 + m_cubic->m_basis[0][2] * t2 + m_cubic->m_basis[0][1] * t;
        w1 += m_cubic->m_basis[1][3] * t3 + m_cubic->m_basis[1][2] * t2 + m_cubic->m_basis[1][1] * t;
        w2 += m_cubic->m_basis[2][3] * t3 + m_cubic->m_basis[2][2] * t2 + m_cubic->m_basis[2][1] * t;
        w3 += m_cubic->m_basis[3][3] * t3 + m_cubic->m_basis[3][2] * t2 + m_cubic->m_basis[3][1] * t;
    }
    out = m_sections[previous].a;
    Scale(out, w0);
    AddScaled(out, m_sections[section].a, w1);
    AddScaled(out, m_sections[next].a, w2);
    AddScaled(out, m_sections[afterNext].a, w3);
}

// The first derivative at `t`, not of unit length. (PC 0x004d11c0, PAL 0x0021a7a0)
void cSpline::GetDirection(Vector &out, int section, float t) const
{
    int next = section + 1;
    if (next >= m_numSections) {
        if (m_closed)
            next = 0;
        else
            next = m_numSections - 1;
    }
    if (m_sections[section].m_straight) {
        out = m_sections[next].a;
        Subtract(out, m_sections[section].a);
        return;
    }

    int previous;
    if (section > 0)
        previous = section - 1;
    else if (m_closed)
        previous = m_numSections - 1;
    else
        previous = 0;
    int afterNext = next + 1;
    if (afterNext >= m_numSections) {
        if (m_closed)
            afterNext = 0;
        else
            afterNext = m_numSections - 1;
    }

    float t2 = t * t;
    float w0 = m_cubic->m_firstDerivative[0][3] * t2 + m_cubic->m_firstDerivative[0][2] * t + m_cubic->m_firstDerivative[0][1];
    float w1 = m_cubic->m_firstDerivative[1][3] * t2 + m_cubic->m_firstDerivative[1][2] * t + m_cubic->m_firstDerivative[1][1];
    float w2 = m_cubic->m_firstDerivative[2][3] * t2 + m_cubic->m_firstDerivative[2][2] * t + m_cubic->m_firstDerivative[2][1];
    float w3 = m_cubic->m_firstDerivative[3][3] * t2 + m_cubic->m_firstDerivative[3][2] * t + m_cubic->m_firstDerivative[3][1];
    out = m_sections[previous].a;
    Scale(out, w0);
    AddScaled(out, m_sections[section].a, w1);
    AddScaled(out, m_sections[next].a, w2);
    AddScaled(out, m_sections[afterNext].a, w3);
}

// PC 0x004d1610, PAL 0x0021ad50. Each row holds the weights of one control point for 1, t, t^2 and t^3.
void cCubicSpline::CreateBasisMatrix()
{
    switch (m_type) {
    case 1:   // B-spline
        m_basis[0][0] = 0.166667f;
        m_basis[0][1] = -0.5f;
        m_basis[0][2] = 0.5f;
        m_basis[0][3] = -0.166667f;
        m_basis[1][0] = 0.666667f;
        m_basis[1][1] = 0.0f;
        m_basis[1][2] = -1.0f;
        m_basis[1][3] = 0.5f;
        m_basis[2][0] = 0.166667f;
        m_basis[2][1] = 0.5f;
        m_basis[2][2] = 0.5f;
        m_basis[2][3] = -0.5f;
        m_basis[3][0] = 0.0f;
        m_basis[3][1] = 0.0f;
        m_basis[3][2] = 0.5f;
        m_basis[3][3] = 0.166667f;
        break;
    case 2:   // Catmull-Rom
        m_basis[0][0] = 0.0f;
        m_basis[0][1] = -0.5f;
        m_basis[0][2] = 1.0f;
        m_basis[0][3] = -0.5f;
        m_basis[1][0] = 1.0f;
        m_basis[1][1] = 0.0f;
        m_basis[1][2] = -2.5f;
        m_basis[1][3] = 1.5f;
        m_basis[2][0] = 0.0f;
        m_basis[2][1] = 0.5f;
        m_basis[2][2] = 2.0f;
        m_basis[2][3] = -1.5f;
        m_basis[3][0] = 0.0f;
        m_basis[3][1] = 0.0f;
        m_basis[3][2] = -0.5f;
        m_basis[3][3] = 0.5f;
        break;
    case 4:   // Bezier
        m_basis[0][0] = 1.0f;
        m_basis[0][1] = -3.0f;
        m_basis[0][2] = 3.0f;
        m_basis[0][3] = -1.0f;
        m_basis[1][0] = 0.0f;
        m_basis[1][1] = 3.0f;
        m_basis[1][2] = -6.0f;
        m_basis[1][3] = 3.0f;
        m_basis[2][0] = 0.0f;
        m_basis[2][1] = 0.0f;
        m_basis[2][2] = 3.0f;
        m_basis[2][3] = -3.0f;
        m_basis[3][0] = 0.0f;
        m_basis[3][1] = 0.0f;
        m_basis[3][2] = 0.0f;
        m_basis[3][3] = 1.0f;
        break;
    default: {   // cardinal, shaped by the tension
        float t = m_tension;
        m_basis[0][0] = 0.0f;
        m_basis[0][1] = -1.0f / t;
        m_basis[0][2] = 2.0f / t;
        m_basis[0][3] = -1.0f / t;
        m_basis[1][0] = 1.0f;
        m_basis[1][1] = 0.0f;
        m_basis[1][2] = 1.0f / t - 3.0f;
        m_basis[1][3] = 2.0f - 1.0f / t;
        m_basis[2][0] = 0.0f;
        m_basis[2][1] = 1.0f / t;
        m_basis[2][2] = 3.0f - 2.0f / t;
        m_basis[2][3] = 1.0f / t - 2.0f;
        m_basis[3][0] = 0.0f;
        m_basis[3][1] = 0.0f;
        m_basis[3][2] = -1.0f / t;
        m_basis[3][3] = 1.0f / t;
        break;
    }
    }
    CreateFirstDerivative();
}

// PC 0x004d1d90, PAL 0x0021b4c0. Finds the point that lies `distance` along the curve: first its section, then
// the place in it by measuring up to six guesses. Returns the place in the section, 0 to 1.
float cSpline::GetPointAtDistance(Vector &out, float distance, int &section)
{
    if (distance > m_length) {
        if (m_closed)
            distance -= m_length;
        else
            distance = m_length;
    } else if (!(distance >= 0.0f)) {   // NaN counts as less, see below
        if (m_closed)
            distance += m_length;
        else
            distance = 0.0f;
    }

    int sections = m_numSections;
    float total = 0.0f;
    float start = 0.0f;
    int i = 0;
    if (!m_closed)
        sections--;
    while (!(total > distance)) {   // NaN counts as less, see below
        start = total;
        total += m_sections[i].m_length;
        i++;
        if (i == sections)
            break;
    }
    i--;

    float rest = distance - start;
    float scale = 1.0f / m_sections[i].m_length;
    float t = scale * rest;
    float lastT;
    float length = rest;
    float error = 0.0f;
    for (int guess = 0; guess < 6; guess++) {
        float lastError = error;
        error = rest - length;
        if (guess < 2) {
            lastT = t;
            t = error * scale + t;
        } else {
            float newT;
            if (!(error < lastError || error > lastError)) {   // NaN counts as equal
                newT = (lastT + t) * 0.5f;
            } else {
                float ratio = error / lastError;
                newT = (t - lastT * ratio) / (1.0f - ratio);
            }
            lastT = t;
            t = newT;
        }
        if (!(t >= 0.0f))   // as in the original, where NaN (a section without length) counts as less, too
            t = 0.0f;
        else if (t > 1.0f)
            t = 1.0f;
        length = CalculateCurveLength(i, t, 0.0f, 0);
        if (length <= rest + 0.01f && length >= rest - 0.01f)
            break;
    }
    GetPoint(out, i, t);
    section = i;
    return t;
}
// cSpline::AddVerticesForCrossSection(int&, const Vector&, const Vector&, const Vector&) const  (OG 0x004d1fc0,
// 0x6ab; PS2 0x0021b770) -- one cross-section of the spline's preview ribbon: eight vertices, four either side
// of `pos` along dir x up (half a unit out), alternately facing up and down, appended to group 0's vertex
// buffer at `idx`. The PS2 twin works the side vector out as
// Vector::CrossProduct does. The vertex counter is inferred: with the numbers written out VC6's inline budget ends before the
// last SetTextureCoord, which retail expands.
#include "TextureUV.h"
void cSpline::AddVerticesForCrossSection(int &idx, const Vector &pos, const Vector &dir, const Vector &up) const
{
    Vector side;
    side.CrossProduct(dir, up);
    if (side.GetLengthSquared() == 0.0f)
        side = Vector(0.0f, 1.0f, 0.0f);
    else
        side.Normalise();
    side *= 0.5f;

    cSourceVertexBuffer vb(0xb, 8, 2, 4);
    int vertex = 0;
    vb.SetVector(vertex, Vector(pos.x + side.x, pos.y + side.y, pos.z + side.z));
    vb.SetNormal(vertex, up);
    vb.SetTextureCoord(vertex++, 0, cTextureUV(0.0f, 1.0f));
    vb.SetVector(vertex, Vector(pos.x + side.x, pos.y + side.y, pos.z + side.z));
    vb.SetNormal(vertex, Vector(-up.x, -up.y, -up.z));
    vb.SetTextureCoord(vertex++, 0, cTextureUV(0.89f, 0.88f));
    vb.SetVector(vertex, Vector(pos.x + side.x, pos.y + side.y, pos.z + side.z));
    vb.SetNormal(vertex, up);
    vb.SetTextureCoord(vertex++, 0, cTextureUV(0.0f, 0.0f));
    vb.SetVector(vertex, Vector(pos.x + side.x, pos.y + side.y, pos.z + side.z));
    vb.SetNormal(vertex, Vector(-up.x, -up.y, -up.z));
    vb.SetTextureCoord(vertex++, 0, cTextureUV(0.88f, 0.88f));
    vb.SetVector(vertex, Vector(pos.x - side.x, pos.y - side.y, pos.z - side.z));
    vb.SetNormal(vertex, up);
    vb.SetTextureCoord(vertex++, 0, cTextureUV(1.0f, 1.0f));
    vb.SetVector(vertex, Vector(pos.x - side.x, pos.y - side.y, pos.z - side.z));
    vb.SetNormal(vertex, Vector(-up.x, -up.y, -up.z));
    vb.SetTextureCoord(vertex++, 0, cTextureUV(0.89f, 0.89f));
    vb.SetVector(vertex, Vector(pos.x - side.x, pos.y - side.y, pos.z - side.z));
    vb.SetNormal(vertex, up);
    vb.SetTextureCoord(vertex++, 0, cTextureUV(1.0f, 0.0f));
    vb.SetVector(vertex, Vector(pos.x - side.x, pos.y - side.y, pos.z - side.z));
    vb.SetNormal(vertex, Vector(-up.x, -up.y, -up.z));
    vb.SetTextureCoord(vertex++, 0, cTextureUV(0.88f, 0.89f));
    m_model->DetailLevel(0).groups->fc->AddVertices(vb, idx);
    idx += 8;
}

// The normal at `t`, not of unit length: the same blend as GetPoint. (PC 0x004d1390, PAL 0x0021aa10)
void cSpline::GetNormal(Vector &out, int section, float t) const
{
    int next = section + 1;
    if (next >= m_numSections) {
        if (m_closed)
            next = 0;
        else
            next = m_numSections - 1;
    }
    if (m_sections[section].m_straight) {
        out = m_sections[next].b;
        Subtract(out, m_sections[section].b);
        Scale(out, t);
        out += m_sections[section].b;
        return;
    }

    int previous;
    if (section > 0)
        previous = section - 1;
    else if (m_closed)
        previous = m_numSections - 1;
    else
        previous = 0;
    int afterNext = next + 1;
    if (afterNext >= m_numSections) {
        if (m_closed)
            afterNext = 0;
        else
            afterNext = m_numSections - 1;
    }

    float t2 = t;
    t2 *= t;
    float t3 = t2;
    t3 *= t;
    float w0 = m_cubic->m_basis[0][3] * t3 + m_cubic->m_basis[0][2] * t2 + m_cubic->m_basis[0][1] * t + m_cubic->m_basis[0][0];
    float w1 = m_cubic->m_basis[1][3] * t3 + m_cubic->m_basis[1][2] * t2 + m_cubic->m_basis[1][1] * t + m_cubic->m_basis[1][0];
    float w2 = m_cubic->m_basis[2][3] * t3 + m_cubic->m_basis[2][2] * t2 + m_cubic->m_basis[2][1] * t + m_cubic->m_basis[2][0];
    float w3 = m_cubic->m_basis[3][3] * t3 + m_cubic->m_basis[3][2] * t2 + m_cubic->m_basis[3][1] * t + m_cubic->m_basis[3][0];
    out = m_sections[previous].b;
    Scale(out, w0);
    AddScaled(out, m_sections[section].b, w1);
    AddScaled(out, m_sections[next].b, w2);
    AddScaled(out, m_sections[afterNext].b, w3);
}

// The length of section `section` from `start` to `end` (0 to 1). (PC 0x004d1aa0, PAL 0x0021b1d0)
// The end point is copied before the test for a straight section, as in the PS2 twin. `from`, `to`, `count` and `following` are
// [inferred, known only from the bytes (owner OK 24.12.2026)], as is setting the vectors in a statement of their own; other
// combinations of such locals may give the same bytes.
float cSpline::CalculateCurveLength(int section, float end, float start, int cacheLength)
{
    if (end == 0.0f) {
        if (cacheLength)
            m_sections[section].m_length = 0.0f;
        return 0.0f;
    }
    if (section != m_cachedSection)
        m_cachedSteps = -1;
    m_cachedSection = section;

    const cSplSection &from = m_sections[section];
    Vector origin;
    origin = from.a;
    int count = m_numSections;
    int following = section + 1;
    int next;
    if (following < count)
        next = following;
    else if (m_closed)
        next = 0;
    else
        next = count - 1;
    if (next == section) {
        if (cacheLength)
            m_sections[section].m_length = 0.0f;
        return 0.0f;
    }
    const cSplSection &to = m_sections[next];
    Vector target;
    target = to.a;
    if (from.m_straight) {
        Vector line;
        line = target;
        line -= origin;
        line *= end;
        float length = SquareRoot(line.x * line.x + line.z * line.z + line.y * line.y);
        if (cacheLength)
            m_sections[section].m_length = length;
        return length;
    }

    const float numSteps = 16.0f;
    static float Stepper = 1.0f / numSteps;
    float length = 0.0f;
    float t = start;
    Vector last;
    last = origin;
    int inside = 1;
    for (int i = 0; t < end; i++) {
        t += Stepper;
        if (t > end) {
            t = end;
            inside = 0;
        }
        if (i <= m_cachedSteps && inside) {
            length += m_cachedLengths[i];
            last = m_cachedPoints[i];
        } else {
            Vector point;
            GetPoint(point, section, t);
            Vector step;
            step = point;
            step -= last;
            float distance = SquareRoot(step.x * step.x + step.z * step.z + step.y * step.y);
            length += distance;
            last = point;
            if (inside) {
                m_cachedPoints[i] = point;
                m_cachedLengths[i] = distance;
                m_cachedSteps = i;
            }
        }
    }
    if (cacheLength)
        m_sections[section].m_length = length;
    return length;
}
