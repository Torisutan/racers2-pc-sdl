#ifndef LR2_SPECIALCHARS_H
#define LR2_SPECIALCHARS_H
#include "LayoutCheck.h"

// Special Chars.cpp — cSpecialCharManager: the special-character icon/string lookup table used by
// the text/overlay renderer to substitute inline glyph icons (e.g. "~~X", "~~O") and named-string
// tokens inside wide-char strings. PS2 oracle: Special Chars.cpp (LR2.MAP, 0x2e50d0-0x2e5510).
// PC cluster 0x004c4eb0-0x004c5160. Anchored via cLegoSpecialCharManager::Initialise (FUN_004334c0),
// which reads the InitSpecialCharIcons/InitSpecialCharStrings tables (0x0053fcf0 / 0x0053fe10) and feeds
// Add*/SetNew* per entry. PC places the vptr before the arrays. PAL places it after the counters.
//
// cSpecialCharManager fields (PC):
//   +0x00 vptr
//   +0x04 sSpecialCharIcon*   m_icons[20]
//   +0x54 int                 m_numIcons
//   +0x58 sSpecialCharString* m_strings[16]
//   +0x98 int                 m_numStrings
// size 0x9c.

#include "Overlay.h"

struct sSpecialCharIcon {
    unsigned short code[16];   // +0x00  inline wide-char code (e.g. L"~~X")
    cTextureRect   rect;       // +0x20  m_handle is the texture index (0xffffffff until set)
    float          aspectRatio; // +0x34  icon width divided by icon height [inferred]
    float          heightScale; // +0x38  icon height relative to the line height [inferred]
};                             // 0x3c

struct sSpecialCharString {
    unsigned short code[16];        // +0x00  inline wide-char code token
    unsigned short replacement[16]; // +0x20  wide-char replacement string
};

struct cSpecialCharManager {
public:
    cSpecialCharManager() : m_numIcons(0), m_numStrings(0) {}
    virtual void Initialise() = 0;
    virtual void ShutDown() = 0;
    virtual ~cSpecialCharManager() {}
    sSpecialCharIcon*   m_icons[20]; // +0x04
    int                 m_numIcons;  // +0x54
    sSpecialCharString* m_strings[16]; // +0x58
    int                 m_numStrings;  // +0x98

    void AddSpecialCharIcon(sSpecialCharIcon* icon);               // 0x004c4eb0
    void SetNewSpecialCharIconTexture(int index, cTextureRect& rect); // 0x004c4ed0
    int  GetSpecialCharIconTextureIndex(int index);               // 0x004c4ef0
    void AddSpecialCharString(sSpecialCharString* str);           // 0x004c4f00
    void SetNewSpecialCharString(int index, sSpecialCharString* str); // 0x004c4f20
    unsigned short* GetSpecialCharIconCode(int index);            // 0x004c5100

    int CompareCodeWithString(const unsigned short* code, const unsigned short* text, int& len); // 0x004c4f30 (this unused)

    int IsCharASpecialCharIcon(unsigned short* text, int& len);   // 0x004c4f70
    int GetSpecialCharIconIndex(const unsigned short* text, int& len);  // 0x004c50b0
    int IsCharASpecialCharString(const unsigned short* text, int& len, unsigned short*& out); // 0x004c5110

    float GetSpecialCharIconWidth(int index, cFont* font);        // 0x004c5090
    float GetSpecialCharIconWidth(const unsigned short* text, int& len, cFont* font); // 0x004c5030
    void  SetSpecialCharOverlayInfo(int index, cTextString* ts, sOverlayProps& props, float& outW); // 0x004c4fc0
    int IsCharASpecialCharIcon(unsigned short *, int &, cTextString *, sOverlayProps &, float &);  // LR2.MAP, unused; return type [inferred]
};

LR2_CHECK(sizeof(sSpecialCharIcon) == 0x3c && offsetof(sSpecialCharIcon, rect) == 0x20 &&
                          offsetof(sSpecialCharIcon, heightScale) == 0x38);
LR2_CHECK(sizeof(sSpecialCharString) == 0x40 && offsetof(sSpecialCharString, replacement) == 0x20);
LR2_CHECK(sizeof(cSpecialCharManager) == 0x9c && offsetof(cSpecialCharManager, m_strings) == 0x58);

// NOTE (2026-07-31): the object at 0x00679b74 is the cLegoSpecialCharManager singleton -- declared in
// LegoSpecialChars.h, NOT here. include/GameData.h used to carry a second, misnamed view of it
// (`sGDNameSink` with a method "SetName"); both names were wrong and it has been retired. LR2.MAP settles it:
// SetPlayerName__23cLegoSpecialCharManagerFRC11sPlayerNamei calls SetNewSpecialCharString__19c... -- i.e.
// registering a player name IS registering a special-char replacement string, which is how names reach
// localised text. LegoSpecialChars.h had the method correctly named all along.

#endif // LR2_SPECIALCHARS_H
