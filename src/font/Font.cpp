// Font.cpp — cLegoFontManager (Lego font-slot manager). PS2 twin Font.cpp / cLegoFontManager.
// Backend base.

#include "Font.h"
#include "Fonts.h"   // cFont::Load / cFont::DuplicateFont (declared-only; owner is Fonts.cpp)
#include "MathsConstants.h"

extern void *operator new(unsigned int size);   // engine op-new wrapper (OG 0x004a4190)

// The characters of each font file in the order of its pictures: small_font.tga, then normal_font.tga. LR2.MAP: FontCharOrder,
// (object,local), 8 bytes in .sdata.
const char *FontCharOrder[2] = {   // 0x0053fa18
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890!\"?,.+=()[]#*\\'`;-/:\xc0\xc1\xc2\xc4\xc5\xc6\xdf\xc7\xc8\xc9\xca\xcb\xcc\xcd\xce\xcf\xd1\xd2\xd3\xd4\xd6\xd8\x8c\xd9\xda\xdb\xdc\xa1\xbf\xba\xbd\xb4\xa8^<$&\xb2_@\xa7",
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890!\"?,.+=()[]#*\\'`;-/:\xc0\xc1\xc2\xc4\xc5\xc6\xdf\xc7\xc8\xc9\xca\xcb\xcc\xcd\xce\xcf\xd1\xd2\xd3\xd4\xd6\xd8\x8c\xd9\xda\xdb\xdc\xa1\xbf\xba"
};

// THE FONT TABLE. ORACLE-NAMED: LR2.MAP `LegoFontInitData (object,global) found in Font.cpp`,
// `.data` 112 bytes = 4 rows of stride 0x1c -- the same 4 slots cLegoFontManager owns. The VALUES
// are read out of the image at 0x0053fa20 and the table has no WRITE xref, so they are genuine
// initialisers:
//   0  0x0053fab0 "game data\\fonts\\small_font.tga"   -1   0  30  1   1.0   0.7
//   1  0x0053fa90 "game data\\fonts\\normal_font.tga"  -1   1  60  1   1.0   0.7
//   2  0x00553888 (empty buffer)                        0  -1  30  1   1.0   1.0
//   3  0x00553888 (empty buffer)                        1  -1  60  1  -1.0   0.3
// Rows 0/1 load from file (dupSource -1); rows 2/3 duplicate rows 0/1 and LoadFonts never reads
// `name` on that branch, which is why the OG points both of them at ONE .data object at 0x00553888
// that is all zeros at load -- an empty string. "" reproduces that (empty, and both rows share one
// address), and the two loaded names are the exact bytes found in .rdata.
sLegoFontInit LegoFontInitData[4] = {
    { "game data\\fonts\\small_font.tga",  -1,  0, 30, 1,  1.0f, 0.7f },
    { "game data\\fonts\\normal_font.tga", -1,  1, 60, 1,  1.0f, 0.7f },
    { "",                                   0, -1, 30, 1,  1.0f, 1.0f },
    { "",                                   1, -1, 60, 1, -1.0f, 0.3f },
};   // 0x0053fa20  (LR2.MAP .data 0x386930, 112 bytes)


// cLegoFontManager::cLegoFontManager()  (OG 0x0042ce60, 0x12 bytes; PS2 0x0035db50) — a plain (no-vtable)
// manager whose ctor simply nulls its 4 cFont* slots (@+0x00..+0x0c). MSVC unrolls the PS2 zero-loop.
cLegoFontManager::cLegoFontManager()
{
    for (int i = 0; i < 4; i++)
        m_fonts[i] = 0;
}

// Empty (LR2.MAP); the linker folded them into 0x00479030.
cLegoFontManager::~cLegoFontManager()
{
}
void cLegoFontManager::Initialise()
{
}

// cLegoFontManager::ShutDown()  (OG 0x0042ce80, 0x64 bytes; PS2 0x0035dbe0) — free every loaded font: for each
// of the 4 slots (walked backward from +0xc), if a cFont is present, unload each of its live textures via the
// renderer (backward), then operator-delete the font and null the slot.
void cLegoFontManager::ShutDown()
{
    for (int j = 3; j >= 0; j--) {
        cFont *font = m_fonts[j];
        if (font != 0) {
            int i = font->m_numTextures - 1;
            for (; i >= 0; i--)
                gpRenderer->UnloadTexture(font->m_textures[i], 1);
            operator delete(font);
            m_fonts[j] = 0;
        }
    }
}

// cLegoFontManager::DestroyFonts(eLegoFontMode mode)  (OG 0x0042d020, 0x8e bytes; PS2 0x0035de70) — free the fonts
// in the slot range picked by mode (mode 0 -> [0..3], mode 2 -> [1..1], else -> [0..2]); same per-font texture
// unload + delete + null as ShutDown, walked from the top slot downward.
void cLegoFontManager::DestroyFonts(int mode)
{
    int lo, hi;
    switch (mode) {
    case 0:  lo = 0; hi = 3; break;
    case 2:  lo = 1; hi = 1; break;
    default: lo = 0; hi = 2; break;
    }
    for (int j = hi; j >= lo; j--) {
        cFont *font = m_fonts[j];
        if (font) {
            for (int i = font->m_numTextures - 1; i >= 0; i--)
                gpRenderer->UnloadTexture(font->m_textures[i], 1);
            operator delete(font);
            m_fonts[j] = 0;
        }
    }
}

// cLegoFontManager::LoadFonts(eLegoFontMode)  (OG 0x0042cef0, 0x12a; PS2
// LoadFonts__16cLegoFontManagerF13eLegoFontMode @0x35dca0) -- load the font slots the given mode needs.
// The mode picks an inclusive slot RANGE: mode 0 -> [0,3] (everything), mode 2 -> [1,1] (just the one),
// anything else -> [0,2]. Slots already populated are skipped, so this is re-entrant.
//
// Each row of LegoFontInitData is either a real load (dupSource == -1: allocate a cFont and cFont::Load it
// from the named data blob) or a clone of an already-loaded slot (cFont::DuplicateFont). Either way the
// slot then caches the source dataIndex and the font gets its two scale metrics and its mode.
//
// The two metrics divide the row's size by 640 and 480, as on PS2; VC6 turns both into reciprocal multiplies.
void cLegoFontManager::LoadFonts(int mode)
{
    // A real switch, not an if/else chain: the OG dispatches with a chained `sub eax,N` / `jz`, which is
    // MSVC's switch-on-small-values form. And `mode` itself becomes the upper bound -- the OG writes the
    // range end back into the incoming parameter slot rather than allocating a second local.
    int start;
    switch (mode) {
    case 0:
        start = 0;
        mode = 3;
        break;
    case 2:
        start = 1;
        mode = 1;
        break;
    default:
        start = 0;
        mode = 2;
        break;
    }

    for (int i = start; i <= mode; i++) {
        if (m_fonts[i] == 0) {
            sLegoFontInit &row = LegoFontInitData[i];
            if (row.dupSource == -1) {
                m_fonts[i] = new cFont(i, row.name, (unsigned char *)FontCharOrder[row.dataIndex], row.a, row.b);
                m_fontDataIndex[i] = row.dataIndex;
            } else {
                m_fonts[i] = new cFont(2, *m_fonts[row.dupSource]);
                m_fontDataIndex[i] = LegoFontInitData[row.dupSource].dataIndex;
            }
            m_fonts[i]->SetSize(row.size, row.size);
            m_fonts[i]->SetBaseline(row.mode);
        }
    }
}
