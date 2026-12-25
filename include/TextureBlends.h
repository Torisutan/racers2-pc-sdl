#ifndef LR2_TEXTUREBLENDS_H
#define LR2_TEXTUREBLENDS_H

// cTextureBlend / cTextureBlends -- the per-render-group texture-blend block. TYPE NAMES ARE ORACLE-ATTESTED:
// LR2.MAP carries cTextureBlends::cTextureBlends() (PS2 0x2c80d0, Water.cpp, `multidef` = header-inline, also
// emitted by Weapons Manager / Weapon Shockwave / Rain / Renderer / Skidmark / ... ), cTextString::Render(
// cTextureBlends&), cPS2Renderer::RenderOverlay(sOverlayProps&,cTextureBlends&) and
// cRenderObject::SetForcedTexture(cTextureBlend&). FIELD NAMES ARE [inferred]; the layout is from the ctor
// (PC 0x00479490 / PS2 0x2c80d0) and from the PC readers cPS2Renderer::CreateRenderSetup (0x004e24f0) and
// cTextureBlends::RemoveMapType (0x004e2750).
//
// cRenderGroup embeds this block at +0x14 (PC/PAL constructor and readers).

// The second dword of a stage. A sub-struct because the OG moves it as ONE dword wherever a stage is copied
// (cTextureBlend::operator= 0x004e2730, cTextureBlends::RemoveMapType 0x004e2750): a 4-byte struct
// assignment is exactly that single `mov`, member-wise stores would be three.
struct sTextureBlendState {
    short          m_texture;   // +0x00 texture handle, -1 = none (cTextString::Render reads stage 0's); signed: movsx loads 0x004dfd28, 0x00405a91
    unsigned char  m_b6;        // +0x02 ctor 0xf  [role unknown]
    unsigned char  m_b7;        // +0x03 ctor 3    [role unknown]
};

// One texture stage (8 bytes).
struct cTextureBlend {
    int                m_mapType;   // +0x00 eMapType of this stage, -1 = unused; bit (1 << m_mapType) in the mask
    sTextureBlendState m_state;     // +0x04

    // 0x004e2730 -- out-of-line member-wise copy (COMDAT in the render-setup TU; caller 0x004e2667 shifts
    // m_blends[i+1] down onto m_blends[i] with it). Declared, so it is a CALL wherever a blend is assigned.
    cTextureBlend &operator=(const cTextureBlend &o);

    // 0x0043b860. Header-inline: five InitialiseObject/Initialise bodies call it in the m_blends[4] construction
    // loop of `new cRenderGroup`, others pass it to the vector constructor iterator; 0x00479490 expands it.
    cTextureBlend()
    {
        m_mapType = -1;
        m_state.m_texture = -1;
        m_state.m_b6 = 0xf;
        m_state.m_b7 = 3;
    }
};

struct cTextureBlends {
    unsigned int   m_mapTypes;  // +0x00 bit mask of the stages' eMapTypes (the render-setup cache key)
    short          m_count;     // +0x04 used stages (read with movsx -> signed short)
    unsigned char  m_b6;        // +0x06 ctor 0    [role unknown]
    unsigned char  m_b7;        // +0x07 ctor 1    [role unknown]
    cTextureBlend  m_blends[4]; // +0x08

    // Header-inline per LR2.MAP multidef. PC 0x479490 / PAL 0x2c80d0: the scalars, then the compiler's own
    // four-stage construction loop.
    cTextureBlends() : m_mapTypes(0), m_count(0), m_b6(0), m_b7(1) {}

    // [inferred names] Header inlines expanded in cWaterSheet::InitialiseObject 0x004f71f0 (one Clear, three
    // AddBlend) and cShootingStars::InitialiseObject 0x00479100.
    // cWaterCourse::InitialiseObject 0x00500580 clears for two stages with one store of 2 (0x005009f8; PS2 the same).
    void Clear(int numStages = 1)
    {
        m_mapTypes = 0;
        m_count = 0;
        m_b7 = (unsigned char)numStages;
    }
    void AddBlend(int mapType, int texture, int b6, int b7)
    {
        if (m_count < 4) {
            cTextureBlend &blend = m_blends[m_count++];
            blend.m_mapType = mapType;
            blend.m_state.m_texture = (short)texture;
            blend.m_state.m_b6 = (unsigned char)b6;
            blend.m_state.m_b7 = (unsigned char)b7;
            m_mapTypes |= 1 << mapType;
        }
    }
    void RemoveMapType(unsigned int mapType);  // 0x004e2750 [name inferred; inline-header method, no oracle line]
    // [inferred name] PC 0x4a7450..0x4a7472 returns an entry or null before
    // the caller tests its texture handle; PAL 0x209a90 retains the same scan.
    cTextureBlend *GetBlend(int mapType) {
        for (short i = 0; i < m_count; ++i)
            if (m_blends[i].m_mapType == mapType)
                return &m_blends[i];
        return 0;
    }
};

#endif // LR2_TEXTUREBLENDS_H
