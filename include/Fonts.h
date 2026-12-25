// Fonts.cpp — cFont (bitmap font: a char->glyph index table @+0x1c30, glyph records @+0x30 stride 0x1c, plus
// font metrics @+0x14/+0x18/+0x2c). PS2 twin Fonts.cpp / cFont (LR2.MAP). Modelled method-only (raw-offset
// field access) since the object is large and only GetCharacter is reconstructed so far. Backend base.

#ifndef LR2_FONTS_H
#define LR2_FONTS_H

// sOverlayProps is DEFINED in include/Overlay.h (sizeof 0x54, toolchain-PROVEN); forward-declared here only
// so cFont::GetCharacter can take it by reference without pulling the whole overlay spine header.
// TWO CORRECTIONS 2026-10-18 (docs/evidence/render/evidence-004df260-renderoverlay-soverlayprops-layout-
// 2026-10-18-ovl1.md, tested at 0x004c3db0 -- the address this file's own file owns):
//   (1) this line used to claim "quad pos @+0x8/+0xc" -- REFUTED. Position is +0x00/+0x04 (GetCharacter
//       READS them: `fadd [EDX]` 0x004c3e11, `fadd [EDX+4]` 0x004c3e21) and +0x08/+0x0c is the FAR CORNER
//       = position + glyph size (GetCharacter WRITES them: 0x004c3e13 / 0x004c3e24).
//   (2) it called +0x2c.. the "glyph UVs" -- IMPRECISE. GetCharacter writes FIVE dwords +0x2c..+0x3c
//       (0x004c3dd6/de0/de6/df3/dfc); the UV RECT starts at +0x30 (u_min,v_min,u_max,v_max) and +0x2c is
//       the glyph record's first dword, not a UV.
struct sOverlayProps;

// RENAMED 2026-07-31 from the repo-local `cFontData` to the ORACLE name (LR2.MAP: cFont, Fonts.cpp). Two
// sites, no goldens in src/fonts, so the rename is free -- and it means cLegoFontManager::LoadFonts emits
// ?Load@cFont@@... rather than a knowingly-wrong class name for the two externs it adds.
// One glyph record (stride 0x1c; 256 of them fill +0x30..+0x1c2f). Field roles from cFont::GetCharacter's
// copies into sOverlayProps and GetCharacterWidth's advance read. Names [inferred].
struct sFontGlyph {
    int   texture;         // +0x00  texture handle: GetCharacter moves it (integer) into props.textureRect.m_handle
    float u, v;            // +0x04  UV origin
    float width;           // +0x0c  advance width (scaled by scaleX)
    float height;          // +0x10  glyph height (scaled by scaleY)
    float du, dv;          // +0x14  UV extent (added to u/v)
};
struct cFont {
    // LAYOUT PREFIX (2026-11-30). sizeof 0x1D54 is MEASURED (DuplicateFont's `rep movsd` literal count 0x755,
    // src/fonts/Fonts.cpp). Only the metric dwords with attested READERS are named; names are [inferred]
    // from those readers. Nothing in the tree holds a cFont by value or in an array, so sizing it changes
    // no allocation.
    int   slot;           // +0x00  per-instance; DuplicateFont overwrites it with `mode` after the copy
    // The next four are written by Load alone; names [inferred].
    int   m_bitsPerPixel; // +0x04  of the font bitmap
    int   m_numGlyphs;    // +0x08
    int   m_unknown0c;    // +0x0c  Load stores 0
    int   m_textureSize;  // +0x10  edge length of a texture page
    float scaleX;         // +0x14  multiplies every advance (GetCharacter, GetCharacterWidth)
    float scaleY;         // +0x18  multiplies the glyph height (GetCharacter); cTextString::GetStringHeight
    float maxCharWidth;   // +0x1c  width of the widest character (Load); no other user
    float charHeight;     // +0x20  unscaled line height (cTextString::GetStringHeight = charHeight*scaleY*scale)
    float digitWidth;     // +0x24  width of the widest digit (Load)
    float spaceWidth;     // +0x28  advance of a literal space (GetCharacterWidth)
    float baseline;       // +0x2c  added to every glyph advance (GetCharacter)
    sFontGlyph glyphs[256];       // +0x30
    unsigned char charMap[0x100]; // +0x1c30  character -> glyph index
    int   m_textures[8];  // +0x1d30  [inferred] texture handles; DuplicateFont re-references each
    int   m_numTextures;  // +0x1d50  [inferred] count of m_textures (last dword: sizeof 0x1d54)

    int GetCharacter(unsigned short ch, sOverlayProps &props, float &outWidth);  // 0x004c3db0 (cFont::GetCharacter)

    // 0x004c3e30 (PS2 GetCharacterWidth__5cFontFPUsRiRf) -- advance width of the next character.
    int GetCharacterWidth(unsigned short *text, int &len, float &outWidth);

    // Signatures are the oracle's: PS2 Load__5cFontFiPcPUcii and DuplicateFont__5cFontFiR5cFont.
    // Load returns 0 when a texture page cannot be created, else 1.
    int  Load(int fontSlot, const char *name, const unsigned char *charOrder, int charWidth, int ignoreCase);  // 0x004c3540
    void DuplicateFont(int mode, cFont &src);                            // 0x004c3ed0

    // Inline constructors, so LR2.MAP has no symbol for them: cLegoFontManager::LoadFonts null-tests the new block
    // and calls Load / DuplicateFont on it, on both platforms; `new cFont` in cTimeBar::cTimeBar 0x004e7528 only
    // calls Load.
    cFont(int fontSlot, const char *name, const unsigned char *charOrder, int charWidth, int ignoreCase)
    {
        Load(fontSlot, name, charOrder, charWidth, ignoreCase);
    }
    cFont(int mode, cFont &src) { DuplicateFont(mode, src); }

    // [inferred] names. LoadFonts reads the size twice and copies both metrics through the FPU, as inlined float
    // parameters do.
    void SetSize(float w, float h)
    {
        scaleX = w / 640.0f;
        scaleY = h / 480.0f;
    }
    void SetBaseline(float b) { baseline = b; }
};

#endif // LR2_FONTS_H
