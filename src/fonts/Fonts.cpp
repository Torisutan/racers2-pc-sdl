// Fonts.cpp — cFont. PS2 twin Fonts.cpp / cFont. Backend base. See include/Fonts.h.

#include "Fonts.h"
#include "SpecialChars.h"   // cSpecialCharManager (IsCharASpecialCharIcon / GetSpecialCharIconWidth)
#include "Renderer.h"       // gpRenderer @0x00549dfc (LoadTexture)
#include "Overlay.h"        // gOverlayManager.specialMgr (+0x2494c = 0x00679b74), the registered manager
#include "MathsConstants.h"
#include "FloatToInt.h"
#include "FMemcpy.h"
#include "FMemset.h"
#include "Maths.h"          // Power2
#include "MemorySystem.h"
#include "Texture.h"        // cTexture::UploadBitmap
#include "TGAReader.h"
#include <math.h>
#include <string.h>

// 0x004c3460, defined at the end of this file (LR2.MAP: global, Fonts.cpp).
int FindFirstPixelInCharacter(int bitsPerPixel, unsigned char *pixels, int lineStep, int numLines, int pixelStep,
                              int numPixels);

#define MIN(a, b)   (((a) < (b)) ? (a) : (b))   // [inferred], as in FlameTrail.cpp: retail asks the renderer twice

// cFont::Load(int, char*, unsigned char*, int, int)  (OG 0x004c3540, 0x82f bytes; PS2 0x0022fd00) -- read a font image, one
// character per cell of `charWidth`, trim the cells and pack them into square texture pages. `charOrder` names the character
// of each cell; without one it is A-Z a-z 0-9 and LastCharacters. Parameter and local names [inferred].
// OPEN (journal font-load-bitmap-sites): same calls and control flow as retail; registers and stack slots still differ.
int cFont::Load(int fontSlot, const char *name, const unsigned char *charOrder, int charWidth, int ignoreCase)
{
    // The characters after the letters and digits in a font without an order of its own.
    static unsigned char LastCharacters[] =
        "()?.,':!-\xa1\xbf\xe1\xe0\xe4\xe9\xe8\xeb\xea\xed\xec\xef\xf3\xf2\xf6\xf4\xf9@/\\_+#%\xb0*\xc8~\xdf\xfa\xfc"
        "\xe2\xee\xc1\xf1\xc4\xd6\xdc^<";
    int maxWidth = 0;
    int count = 0;
    int hasAlpha;
    cBitmap texturePage;
    cTGABitmap bitmap;
    unsigned char order[256];
    memset(order, 0xff, sizeof(order));
    if (charOrder == 0) {
        unsigned char index = 0;
        for (int upper = 'A'; upper <= 'Z'; upper++, index++)
            order[upper] = index;
        for (int lower = 'a'; lower <= 'z'; lower++, index++)
            order[lower] = index;
        for (int number = '0'; number <= '9'; number++, index++)
            order[number] = index;
        for (unsigned int j = 0; j < sizeof(LastCharacters) - 1; j++, index++)
            order[LastCharacters[j]] = index;
    } else {
        int length = (int)strlen((const char *)charOrder);
        unsigned char index = 0;
        for (int i = 0; i < length; i++, index++) {
            order[charOrder[i]] = index;
            if (ignoreCase == 1) {
                char c = (char)charOrder[i];
                int offset = -1000000;
                if (c >= 'a' && c <= 'z')
                    offset = 'A' - 'a';
                else if (c >= 'A' && c <= 'Z')
                    offset = 'a' - 'A';
                else if (c >= '\xe0' && c <= '\xff')
                    offset = -0x20;
                else if (c >= '\xc0' && c <= '\xdf')
                    offset = 0x20;
                else if (c == '\x8c')
                    offset = 0x10;
                else if (c == '\x9c')
                    offset = -0x10;
                else if (c == '\xb0')
                    offset = 10;
                else if (c == '\xba')
                    offset = -10;
                if (offset != -1000000)
                    order[(unsigned char)(c + offset)] = index;
            }
        }
    }
    m_numTextures = 0;
    int texture = gpRenderer->LoadTexture("", 0, 0, 0, 1);
    int y = 0;
    int x = 0;
    m_textures[m_numTextures++] = texture;
    bitmap.LoadFile(name, 1);
    m_textureSize = FloatToInt((float)sqrt((float)bitmap.GetWidth() * (float)bitmap.GetHeight()));
    int size = Power2(m_textureSize);
    if (m_textureSize < (size >> 1) + (size >> 3))
        m_textureSize = size >> 1;
    else
        m_textureSize = size;
    int textureSize = m_textureSize;
    m_textureSize = MIN(textureSize, gpRenderer->GetMaxTextureSize());
    int bytes = bitmap.GetBitsPerPixel() >> 3;
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    unsigned char *page = (unsigned char *)memory->GetMemory(
        (size_t)(m_textureSize * m_textureSize * bytes), "Temp Font Bitmap");
    fmemset(page, 0, (size_t)(m_textureSize * m_textureSize * bytes));
    texturePage.SetPalette(bitmap.GetPalette());
    texturePage.SetType(bitmap.GetType());
    texturePage.SetBitsPerPixel(bitmap.GetBitsPerPixel());
    texturePage.SetNumColours(bitmap.m_numColours);
    texturePage.SetData(page);
    texturePage.SetWidth(m_textureSize);
    texturePage.SetHeight(m_textureSize);
    texturePage.SetMipMaps(1);
    unsigned char *pixels = (unsigned char *)bitmap.GetData();
    m_numGlyphs = bitmap.GetWidth() / charWidth;
    int top = FindFirstPixelInCharacter(texturePage.GetBitsPerPixel(), pixels, bitmap.GetWidth(), bitmap.GetHeight() - 1, 1,
                                        bitmap.GetWidth());
    int bottom = bitmap.GetHeight() - 1 -
                 FindFirstPixelInCharacter(texturePage.GetBitsPerPixel(),
                                           pixels + (bitmap.GetHeight() - 1) * bitmap.GetWidth() * bytes, -bitmap.GetWidth(),
                                           bitmap.GetHeight() - 1, 1, bitmap.GetWidth());
    int height = bottom - top;
    int cellHeight = height + 3;
    sFontGlyph *glyph = glyphs;
    for (int cell = 0; cell < m_numGlyphs; cell++, glyph++) {
        unsigned char *source = (unsigned char *)bitmap.GetData() + cell * charWidth * bytes;
        int left = FindFirstPixelInCharacter(texturePage.GetBitsPerPixel(), source, 1, charWidth - 1, bitmap.GetWidth(),
                                             bitmap.GetHeight() - 1);
        if (left == -1)
            break;
        int right = charWidth - 1 -
                    FindFirstPixelInCharacter(texturePage.GetBitsPerPixel(), source + (charWidth - 1) * bytes, -1,
                                              charWidth - 1, bitmap.GetWidth(), bitmap.GetHeight() - 1);
        int width = right - left;
        int cellWidth = width + 3;
        if (maxWidth < cellWidth)
            maxWidth = cellWidth;
        if (x + cellWidth > m_textureSize) {
            x = 0;
            y += cellHeight;
        }
        if (y + cellHeight > m_textureSize) {
            if (!gpRenderer->CreateTexture((eBitmapType)texturePage.GetType(), texture, texturePage.GetWidth(), texturePage.GetHeight(), 1,
                                           hasAlpha, 0))
                return 0;
            gpRenderer->GetTexture(texture)->UploadBitmap(texturePage);
            fmemset(page, 0, (size_t)(m_textureSize * m_textureSize * bytes));
            texture = gpRenderer->LoadTexture("", 0, 0, 0, 1);
            y = 0;
            x = 0;
            m_textures[m_numTextures++] = texture;
        }
        for (int row = 0; row < cellHeight - 2; row++)
            fmemcpy((unsigned char *)texturePage.GetData() + ((y + row + 1) * m_textureSize + x + 1) * bytes,
                    source + ((bottom - row) * bitmap.GetWidth() + left) * bytes, (size_t)((cellWidth - 2) * bytes));
        glyph->texture = texture;
        glyph->u = (float)(x + 1);
        glyph->v = (float)(y + 1);
        glyph->width = (float)(width + 1);
        glyph->height = (float)(cellHeight - 2);
        x += cellWidth;
        count++;
    }
    if (x > 0 || y > 0) {
        int usedHeight = 1;
        while (usedHeight < y + cellHeight)
            usedHeight <<= 1;
        texturePage.SetHeight(usedHeight);
        if (!gpRenderer->CreateTexture((eBitmapType)texturePage.GetType(), texture, texturePage.GetWidth(), texturePage.GetHeight(), 1,
                                       hasAlpha, 0))
            return 0;
        gpRenderer->GetTexture(texture)->UploadBitmap(texturePage);
    }
    cMemorySystem::GetMemorySys()->FreeMemory(page);
    bitmap.ReleaseBitmap();
    glyph = glyphs;
    for (int n = 0; n < count; n++) {
        glyph->u = glyph->u * (1.0f / (float)m_textureSize) + 0.49f / (float)m_textureSize;
        glyph->du = (glyph->width - 1.0f) * (1.0f / (float)m_textureSize);
        if (glyph->texture == texture) {
            glyph->v = glyph->v / (float)texturePage.GetHeight() + 0.49f / (float)texturePage.GetHeight();
            glyph->dv = (glyph->height - 1.0f) * (1.0f / (float)texturePage.GetHeight());
        } else {
            glyph->v = glyph->v * (1.0f / (float)m_textureSize) + 0.49f / (float)m_textureSize;
            glyph->dv = (glyph->height - 1.0f) * (1.0f / (float)m_textureSize);
        }
        glyph++;
    }
    slot = fontSlot;
    m_bitsPerPixel = bytes * 8;
    m_numGlyphs = count;
    maxCharWidth = (float)(maxWidth - 2);
    charHeight = (float)height;
    SetSize(1.0f, 1.0f);
    spaceWidth = maxCharWidth * 0.25f;
    SetBaseline(1.0f);
    m_unknown0c = 0;
    digitWidth = 0.0f;
    for (unsigned char digit = '0'; digit <= '9'; digit++) {
        if (order[digit] != 0xff) {
            float width = glyphs[order[digit]].width;
            if (digitWidth < width)
                digitWidth = width;
        }
    }
    fmemcpy(charMap, order, sizeof(charMap));
    return 1;
}

// cFont::GetCharacter(unsigned short, sOverlayProps&, float&)  (OG 0x004c3db0, 0x7a bytes; PS2 0x00230b90) —
// look up the glyph for `ch` (via the char->glyph table @+0x1c30), copy its UV rect into the overlay props
// (@props+0x2c..+0x3c), advance the pen (outWidth = (baseline@+0x2c + glyph advance@+0xc) * scaleX@+0x14), and
// place the glyph quad (props[2]/[3] from the glyph offset * scale + the current pen). Always returns 1.
int cFont::GetCharacter(unsigned short ch, sOverlayProps &props, float &outWidth)
{
    sFontGlyph &g = glyphs[charMap[ch]];
    props.texture.m_handle = g.texture;
    props.texture.m_uv[0].u = g.u;
    props.texture.m_uv[0].v = g.v;
    props.texture.m_uv[1].u = g.du + g.u;
    props.texture.m_uv[1].v = g.dv + g.v;
    outWidth = (baseline + g.width) * scaleX;
    props.corner[1].x = g.width * scaleX + props.corner[0].x;
    props.corner[1].y = g.height * scaleY + props.corner[0].y;
    return 1;
}

// cFont::GetCharacterWidth(unsigned short*, int&, float&)  (OG 0x004c3e30, 0x92; PS2
// GetCharacterWidth__5cFontFPUsRiRf @0x230c40) -- advance width of the character at `text`, in the same
// three cases the renderer distinguishes:
//   * a literal space -> the font's space width (+0x28) scaled by the font scale (+0x14);
//   * a special-char ICON (only asked if the manager singleton exists) -> the manager's own width query,
//     which also consumes the multi-character token via `len`;
//   * anything else -> the glyph's own width, looked up through the char->glyph byte table @+0x1c30 into the
//     glyph records @+0x30 (stride 0x1c, width at +0x0c => +0x3c), plus the inter-character gap (+0x2c),
//     all scaled by the font scale.
// Always returns 1.
int cFont::GetCharacterWidth(unsigned short *text, int &len, float &outWidth)
{
    if (*text == 0x20) {
        // The local's name is [inferred]. Retail finishes this product as a value before storing it (same scheduling as
        // the icon branch's call result); a direct store does not. cTextBox::SplitUpText keeps the same product in a local.
        float width = spaceWidth * scaleX;
        outWidth = width;
        return 1;
    }
    // The singleton is read ONCE into a local: the OG keeps it in ebx across both calls (`mov ecx,ebx`
    // twice) rather than re-loading the global.
    cSpecialCharManager *mgr = gOverlayManager.specialMgr;
    if (mgr != 0) {
        if (mgr->IsCharASpecialCharIcon(text, len) != 0) {
            outWidth = mgr->GetSpecialCharIconWidth(text, len, this);
            return 1;
        }
    }
    // Same glyph lookup the sibling GetCharacter uses: char->glyph byte table @+0x1c30, then the glyph
    // records @+0x30 as an array of 7 floats (stride 0x1c); the advance width is g[3] (== record +0x0c).
    outWidth = (glyphs[charMap[*text]].width + baseline) * scaleX;
    return 1;
}

// cFont::DuplicateFont(int, cFont &)  (OG 0x004c3ed0, 0x4c bytes; PS2 DuplicateFont__5cFontFiR5cFont)
// -- take a copy of `src` and claim a reference on every texture the copy now shares.
//
// `ret 8` = two stack arguments under __thiscall, matching the oracle's signature exactly. The epilogue
// sets no return value, so `void` is right (checked at the epilogue, not inferred from callers -- 35t).
//
// **TWO FIELDS ARE NEW HERE AND ARE OFFSETS ONLY, NOT NAMES: the texture-handle array at +0x1d30 and its
// count at +0x1d50.** The count is the object's LAST dword (+0x1d50 + 4 == 0x1d54 == sizeof), and the
// array has room for exactly 8 handles (0x1d50 - 0x1d30 = 0x20). Neither is named because nothing
// attests a name.
//
// **THE FIRST DWORD IS OVERWRITTEN AFTER THE COPY** -- `*(int *)this = mode` -- so whatever lives at +0
// is per-instance and must not be inherited from the source. The OG loads `mode` before its pushes and
// stores it after the block copy; that is scheduling, not source order.
//
// **THE COUNT IS RE-READ FROM MEMORY EVERY ITERATION** (`mov eax,[ebx+0x1d50]` inside the loop), so it is
// written as a memory expression in the condition rather than hoisted into a local -- read where the OG
// re-reads (34e and on). The `test`/`jle` ahead of the bottom-tested loop is what /O2 makes of a plain
// `for` (35h/35i/35n).
void cFont::DuplicateFont(int mode, cFont &src)
{
    *this = src;
    slot = mode;
    for (int i = 0; i < m_numTextures; i++)
        gpRenderer->LoadTexture(m_textures[i]);
}

// FindFirstPixelInCharacter(int, unsigned char *, int, int, int, int)  (OG 0x004c3460; PS2 0x0022fc10) -- index of the
// first line of a character cell that has a drawn pixel, -1 for an empty cell. A line can be a row or a column: the
// caller passes the step from line to line and from pixel to pixel.
int FindFirstPixelInCharacter(int bitsPerPixel, unsigned char *pixels, int lineStep, int numLines, int pixelStep,
                              int numPixels)
{
    int line = 0;
    switch (bitsPerPixel)
    {
    case 8:
        while (numLines-- > 0)
        {
            unsigned char *pixel = pixels;
            int count = numPixels;
            while (count-- > 0)
            {
                if (*pixel != 0xff)
                    return line;
                pixel += pixelStep;
            }
            pixels += lineStep;
            line++;
        }
        break;
    case 32:
        lineStep *= 4;
        while (numLines-- > 0)
        {
            unsigned char *pixel = pixels;
            int count = numPixels;
            while (count-- > 0)
            {
                if (pixel[3] != 0)
                    return line;
                pixel += pixelStep * 4;
            }
            pixels += lineStep;
            line++;
        }
        break;
    }
    return -1;
}
