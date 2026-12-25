#ifndef LR2_FONT_H
#define LR2_FONT_H

// Font.cpp — cLegoFontManager: owns up to 4 loaded cFont* slots (@+0x00..+0x0c), keyed by font mode.
// PS2 twin Font.cpp / cLegoFontManager. Distinct from Fonts.cpp/cFont. The PC cluster (~0x0042ce60-
// 0x0042d0xx) was located via the cFont operator-new size 0x1d54 pushed inside LoadFonts (PC 0x0042cef0).

// The slots hold real cFont objects (0x1d54 bytes, Fonts.cpp; LoadFonts news 0x1d54 and calls cFont::Load /
// DuplicateFont). Was a local cLFMFont view of the same layout until 08.12.2026.
#include "Fonts.h"

#include "Renderer.h"   // cRenderer spine + gpRenderer (0x00549dfc); UnloadTexture(int,int)
void operator delete(void *p);        // 0x004a41b0

// sLegoFontInit — one row of the static font table LoadFonts walks (stride 0x1c). The table's PS2 symbol
// name is ORACLE-ATTESTED (`LegoFontInitData`, Font.cpp); the field names are [inferred] from use.
struct sLegoFontInit {
    char         *name;       // +0x00  font name passed to cFont::Load
    int           dupSource;  // +0x04  -1 = load from file; otherwise duplicate the font in slot N
    int           dataIndex;  // +0x08  index into FontCharOrder; also cached in m_fontDataIndex
    int           a;          // +0x0c  } passed through to cFont::Load
    int           b;          // +0x10  }
    float         mode;       // +0x14  stored to cFont+0x2c. TYPE-ATTESTED 2026-10-15: the table holds
                              //        1.0f/-1.0f here (0x3f800000 / 0xbf800000), so it is a float,
                              //        not the int the [inferred] layout guessed.
    float         size;       // +0x18  scaled by 1/640 and 1/480 into cFont+0x14 / +0x18
};

extern sLegoFontInit  LegoFontInitData[];   // 0x0053fa20  (PS2-attested name)
extern const char    *FontCharOrder[];      // 0x0053fa18  the characters of each font file, in the order of its pictures
                                            //   (LR2.MAP name; local to Font.cpp there)

// Types of the LR2.MAP signatures LoadFonts(eLegoFontMode) and IsCharInFont(eLegoFontHandle, unsigned short): three sets of fonts and
// the four slots of the manager. Enumerator spellings are [inferred].
enum eLegoFontMode {
    LEGO_FONT_MODE_0 = 0, LEGO_FONT_MODE_1, LEGO_FONT_MODE_2
};
enum eLegoFontHandle {
    LEGO_FONT_HANDLE_0 = 0, LEGO_FONT_HANDLE_1, LEGO_FONT_HANDLE_2, LEGO_FONT_HANDLE_3
};

struct cLegoFontManager {
    cFont    *m_fonts[4];   // +0x00..+0x0c  four cFont* slots (null until loaded)
    int m_fontDataIndex[4]; // +0x10..+0x1c  the dataIndex each loaded slot was built from
    cLegoFontManager();     // 0x0042ce60  null the 4 font slots
    ~cLegoFontManager();    // 0x00479030 (PS2 0x0035db80; empty, folded)
    void Initialise();      // 0x00479030 (PS2 Initialise__16cLegoFontManagerFv; empty, folded)
    void ShutDown();        // 0x0042ce80  free every loaded font (unload its textures, then delete)
    void DestroyFonts(int mode);  // 0x0042d020  free the fonts in the mode-selected slot range
    // ORACLE-ATTESTED: cLegoFontManager::LoadFonts(eLegoFontMode) PS2 0x0035dca0 (Font.cpp). Param kept
    // `int` because eLegoFontMode's enumerator names are not attested anywhere (same call as eMapType).
    void LoadFonts(int mode);     // 0x0042cef0  [param TODO: eLegoFontMode]
    int GetFontCharOrder(int /*eLegoFontHandle*/) const;                // LR2.MAP, unused; return type [inferred]
    int IsCharInFont(int /*eLegoFontHandle*/, unsigned short) const;    // LR2.MAP, unused; return type [inferred]
};

// The font-manager singleton @0x005544c4. IDENTIFIED 2026-07-30 by collapsing four per-TU views that
// all fit this class: one called DestroyFonts/LoadFonts (this class's attested methods), the others
// read m_fonts[0], m_fonts[1] and m_fonts[1..2]. TYPE is attested (cLegoFontManager, Font.cpp); the
// NAME is REPO-LOCAL -- LR2.MAP has no data symbol for it. TODO attest.
// g_legoFontMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

#endif // LR2_FONT_H
