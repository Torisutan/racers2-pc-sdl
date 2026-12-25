#ifndef LR2_RENDERGROUP_H
#define LR2_RENDERGROUP_H
#include "RenderEnums.h"
#include "LayoutCheck.h"

// cRenderGroup — a renderable primitive group (a material-slot header + 4 slot records). Canonical spine home.
// PS2 oracle owner: Models.cpp (cRenderGroup::cRenderGroup 0x20bdf0 / ~cRenderGroup 0x20a750 / operator= 0x20cb10
// / CopyWithOffset 0x20c5b0; PC 0x4a8e70 / 0x4a7cc0 / 0x4a9580 / 0x4a9300). Definition moved here from Models.cpp
// so consuming TUs (Models, WeaponShockwave, ...) share one definition instead of local views.

#include "Maths.h"   // Vector
#include "TextureBlends.h"

// The draw flags. A struct of its own with a constructor [name and member names inferred]: in all nine places that build a
// render group with the array helper for its texture blends (0x0046b716, 0x00475e22, 0x0047a548, 0x0048e5b1, 0x004be74a,
// 0x004be90f, 0x004c82be, 0x004fc82c, 0x00500671) VC6 stores the three counts before it pushes the element count, and it
// does that only when the fourth word is cleared by a nested constructor. PC 0x4dd477 passes the word by value.
struct sRenderGroupFlags {
    unsigned short m_flag0 : 1; // cEffectSkidmarks::Initialise sets it alone (PC 0x47a5e6, PS2 0x2faba0)
    unsigned short m_flag1 : 1; // PC 0x4dd629: draw the group again as a wireframe
    unsigned short m_flag2 : 1; // PC 0x4dd5a6: skip the textured passes
    unsigned short m_noZTest : 1; // bit 3: cGreenHudArrowThing::SetZTesting (PC 0x433400, PS2 0x33e6b0) stores !enabled [inferred name]
    unsigned short m_flag4 : 1;
    unsigned short m_flag5 : 1;
    unsigned short m_flag6 : 1;
    unsigned short m_flag7 : 1;
    unsigned short m_flag8 : 1; // RenderDirectly: sphere does not need clipping
    unsigned short m_flag9 : 1; // FinaliseRenderGroup: vertex-buffer flags include bit 2
    unsigned short m_flags10_15 : 6;
    // The flags as one number, m_flag0 as bit 0.
    unsigned short GetWord() const
    {
        return (unsigned short)(m_flag0 | m_flag1 << 1 | m_flag2 << 2 | m_noZTest << 3 | m_flag4 << 4 | m_flag5 << 5 | m_flag6 << 6 |
                                m_flag7 << 7 | m_flag8 << 8 | m_flag9 << 9 | m_flags10_15 << 10);
    }
    void SetWord(unsigned int word)
    {
        m_flag0 = (unsigned short)word;
        m_flag1 = (unsigned short)(word >> 1);
        m_flag2 = (unsigned short)(word >> 2);
        m_noZTest = (unsigned short)(word >> 3);
        m_flag4 = (unsigned short)(word >> 4);
        m_flag5 = (unsigned short)(word >> 5);
        m_flag6 = (unsigned short)(word >> 6);
        m_flag7 = (unsigned short)(word >> 7);
        m_flag8 = (unsigned short)(word >> 8);
        m_flag9 = (unsigned short)(word >> 9);
        m_flags10_15 = (unsigned short)(word >> 10);
    }
    sRenderGroupFlags() { SetWord(0); }
};
LR2_CHECK(sizeof(sRenderGroupFlags) == 2);

// PAL 0x20bdf0 and PC 0x4a8e70 initialise the scalar header followed by
// the texture-blend member. Header-inline: Models.cpp emits an addressable
// constructor for its new[] expression; other callers can inline it.
struct cRenderGroup {
    unsigned short  f0, f2, f4;   // +0 triangle count, +2 vertex count
    sRenderGroupFlags m_flags;   // +6 draw flags
    Vector         *m_bumpVectors;   // +0x08, two directions per vertex, built by CreateBumpMapDirections 0x004de460 [inferred name]
    struct cVertexBuffer *fc;       // +0x0c, vertex buffer
    struct cPrimitiveBuffer *f10;    // +0x10, index buffer, consumed by vizReset and vizAddMesh
    cTextureBlends m_textureBlends;   // +0x14..+0x3b [member name inferred]

    cRenderGroup() : f0(0), f2(0), f4(0), m_bumpVectors(0), fc(0), f10(0) {}

    // [inferred names] int setters: cWaterSheet::InitialiseObject 0x004f71f0 loads the whole int and stores its low
    // word, where a direct assignment loads the word.
    void SetNumPrimitives(int n) { f0 = (unsigned short)n; }
    void SetNumVertices(int n) { f2 = (unsigned short)n; }
    void SetMaterial(int material) { f4 = (unsigned short)material; }
    void SetVertexBuffer(cVertexBuffer *buffer) { fc = buffer; }
    void SetPrimitiveBuffer(cPrimitiveBuffer *buffer) { f10 = buffer; }
    cVertexBuffer *GetVertexBuffer() { return fc; }
    cPrimitiveBuffer *GetPrimitiveBuffer() { return f10; }
    // [inferred names] The matching getters. ProcessAndRenderGeometryNoSetup 0x004dd9a0 loads both counts as words and
    // masks them after, which VC6 does for a returned unsigned short; ProcessAndRenderGeometry 0x004dd5b8 loads the map
    // types before the address of the cache it passes them to, and 0x004dd5a2 the whole flag word for a one-bit test.
    // LR2.MAP multidef (PS2 0x00204a80), a header inline: Splines, AI System and Models expand it.
    int GetNumIndices(ePrimitiveType type) const
    {
        int numIndices;
        switch (type) {
        case 0: numIndices = f0 * 3; break;
        case 1:
        case 2: numIndices = f0 + 2; break;
        case 3: numIndices = f0 * 2; break;
        case 4: numIndices = f0 + 1; break;
        case 5: numIndices = f0; break;
        default: numIndices = 0; break;   // the port: unset in retail
        }
        return numIndices;
    }
    unsigned short GetNumPrimitives() const { return f0; }
    unsigned short GetNumVertices() const { return f2; }
    unsigned int GetMapTypes() const { return m_textureBlends.m_mapTypes; }
    sRenderGroupFlags GetFlags() const { return m_flags; }
    void SetFlag1(int on) { m_flags.m_flag1 = (unsigned short)on; }   // cWaterCourse::InitialiseObject 0x00500580; PS2 masks, then sets
    void SetFlag2(int on) { m_flags.m_flag2 = (unsigned short)on; }
    void SetFlag5(int on) { m_flags.m_flag5 = (unsigned short)on; }
    void SetFlag6(int on) { m_flags.m_flag6 = (unsigned short)on; }

    // NON-VIRTUAL, and deliberately so: this struct has no vtable, so `((cRenderGroup *)rg)->~cRenderGroup()`
    // compiles to a DIRECT thiscall to 0x4a7cc0. Eleven TUs used to reach it through a locally invented
    // field-less view (sBandPrim/sBoltPrim/sOccPrim/sRainPrim/sSeaPrim/sSkidRenderPrim/sStarPrim/
    // sTBRenderPrim/sWCPrim/sWaterPrim::Teardown, cTerrRGDtor::Dtor) -- eleven duplicate mangled names for
    // this one function, all collapsed here 2026-07-30. Include this header and cast; do not re-invent one.
    // CAVEAT: 0x4a7cc0 is an ICF-FOLD HUB. Other TUs' same-shaped dtors fold onto it WITHOUT being
    // cRenderGroup. A shared address alone does NOT make something a cRenderGroup; the TYPE must agree too.
    // (terrain's 0x48-byte sTerrMip4Accel is not one of them: it CONTAINS a cRenderGroup at +8, per its PS2
    // ctor 0x306b20 / dtor 0x306ac0, so ~cTerrain2 reaches 0x4a7cc0 through that member.)
    ~cRenderGroup();                                                   // 0x4a7cc0 (declared-only; masked reloc)
    cRenderGroup &CopyWithOffset(const cRenderGroup &o, const Vector &off); // 0x4a9300
    cRenderGroup &operator=(const cRenderGroup &o);                    // 0x4a9580
    void Setup(int numPrimitives, int numVertices, unsigned short *indices, int material, struct cVertexBuffer *buffer);   // LR2.MAP, unused; return type, names [inferred]
    int  FindSupportVertex(const Vector &direction, Vector &vertex, float &distance) const;   // LR2.MAP, unused; return type, names [inferred]
};

LR2_CHECK(sizeof(cRenderGroup) == 0x3c);

#endif // LR2_RENDERGROUP_H
