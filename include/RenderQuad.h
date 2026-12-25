#ifndef LR2_RENDERQUAD_H
#define LR2_RENDERQUAD_H
#include "LayoutCheck.h"

// The 0x70-byte textured-quad record handed to sRenderContext::DrawBatch in mode 3. SHARED by cQuadRing
// (Laser.cpp, 8 records) and cExplosionBlastRing (24 records @+0x08): both lay out 4 vertices at stride
// 0x18 after a 0x10-byte header, both construct the vertex array with ArrayConstruct(rec+0x10, 0x18, 4)
// and store 2 at +0x00. Type and member NAMES are ours [inferred]; cBGRA is PS2-attested
// (cQuadRing::Build(const cVectorRing&,const cVectorRing&,const cBGRA&)).
#include "Point.h"        // sPoint
#include "Maths.h"
#include "BGRA.h"
#include "Overlay.h"   // cTextureRect

struct sQuadVertex {
    Vector pos;               // +0x00
    cBGRA  colour;            // +0x0c  (alpha = +0x0f)
    float  u, v;              // +0x10 / +0x14
};
LR2_CHECK(sizeof(sQuadVertex) == 0x18);

// The 0x10-byte head every record of this family starts with. The flags word is a member with its own
// constructor, and the kind comes in as an argument: PC 0x00485d00 (11 bytes) is this constructor out of line,
// and every inlined copy clears the flags only after the first argument of the vertex-array call is pushed,
// which plain assignments do not give. Type and member names [inferred].
struct sRenderPolyFlags {
    sRenderPolyFlags() : m_bits(0) {}
    unsigned short m_bits;    // +0x00
    unsigned short m_unk02;   // +0x02
};

// PS2 cPolygon, the argument of cPS2Renderer::RenderPolygon. Its members are [inferred] from PC 0x004e0db0.
struct cPolygon {
    cPolygon(int kind) : m_kind(kind) {}
    int              m_kind;       // +0x00  0 = triangle, 2 = quad; 1/3 with two textures; 4..7 the same in screen space
    int              m_mode;       // +0x04  transparency; BlastRing::Initialise 4, cQuadRing::Build 1
    sRenderPolyFlags m_flags;      // +0x08  0x80: bind the textures only, leave the texture stages alone
};

struct sRenderPolyHeader : cPolygon {
    sRenderPolyHeader(int kind) : cPolygon(kind) {}
    int              m_material;   // +0x0c, material handle
};
LR2_CHECK(sizeof(sRenderPolyHeader) == 0x10);

// PC cExplosionBlastRing ctor 0x00473b80; PS2 0x002efd40 has the corresponding nested construction loops.
struct sRenderQuad : sRenderPolyHeader {
    sRenderQuad() : sRenderPolyHeader(2) {}
    sQuadVertex v[4];         // +0x10
    // [inferred names] Both expanded in cWeaponNemesis::InitialiseObject 0x004874c7 and 0x00487549, where the PS2 builds a
    // texture rectangle and hands the colour on by value.
    void SetTexture(const cTextureRect &rect)
    {
        m_material = rect.m_handle;
        v[0].u = rect.m_uv[0].u;
        v[1].u = rect.m_uv[1].u;
        v[2].u = rect.m_uv[0].u;
        v[3].u = rect.m_uv[1].u;
        v[0].v = rect.m_uv[0].v;
        v[1].v = rect.m_uv[0].v;
        v[2].v = rect.m_uv[1].v;
        v[3].v = rect.m_uv[1].v;
    }
    void SetColour(cBGRA colour)
    {
        v[0].colour = colour;
        v[1].colour = colour;
        v[2].colour = colour;
        v[3].colour = colour;
    }
    // Expanded in cPS2Renderer::EraseBackSurface 0x004dc9b0. Defined inline in Rendering.cpp, their only user: more
    // symbols in this header tip a scheduling tie in cLegoMiniFig::SetupLegodudeFootsteps 0x00450e70.
    // SetTexture: name [inferred]; the same nine stores stand in cExplosionBlastRing::Initialise and cWeaponSlizer::InitialiseObject,
    // both byte-identical with it.
    void SetTexture(int material, const cTextureUV &low, const cTextureUV &high);
    // [inferred, inlining evidence only], kept by owner ruling 23.12.2026: with the corners and the depth written out,
    // EraseBackSurface has about ten inline calls fewer than retail, and Vector's own constructor or Set do not make up
    // for them. That there were helpers is measured; how they were divided and named is not.
    void SetCorners(const sPoint &low, const sPoint &high);
    void SetDepth(float z);
};
LR2_CHECK(sizeof(sRenderQuad) == 0x70);

// Its vertex. The coordinates are one object: cWeaponBloodhound::InitialiseObject 0x0048205a copies each pair whole. Type and
// member names [inferred].
struct sTriVertex {
    Vector     pos;           // +0x00
    cBGRA      colour;        // +0x0c
    cTextureUV uv;            // +0x10
};
LR2_CHECK(sizeof(sTriVertex) == 0x18);

// The three-vertex record: the cWeaponBloodhound ctor 0x00481910 builds eight of them at stride 0x58.
struct sRenderTri : sRenderPolyHeader {
    sRenderTri() : sRenderPolyHeader(0) {}
    sTriVertex v[3];          // +0x10
};
LR2_CHECK(sizeof(sRenderTri) == 0x58);

// The records with two textures (kinds 1, 3, 5, 7), read by RenderPolygon 0x004e0db0 [inferred names].
struct sQuadVertex2 {
    Vector     pos;           // +0x00
    cBGRA      colour;        // +0x0c
    cTextureUV uv, uv2;       // +0x10 / +0x18
};
LR2_CHECK(sizeof(sQuadVertex2) == 0x20);

struct sRenderPoly2 : cPolygon {
    short        m_texture;   // +0x0c
    short        m_texture2;  // +0x0e
    int          m_mapType;   // +0x10  how the second texture is applied
    sQuadVertex2 v[4];        // +0x14  three of them in a triangle
};

#endif // LR2_RENDERQUAD_H
