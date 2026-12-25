// Special Chars.cpp — cSpecialCharManager (PC reconstruction).
// PS2 oracle: Special Chars.cpp. See include/SpecialChars.h for the class layout.

#include "SpecialChars.h"
#include "Maths.h"
#include "Fonts.h"

// cSpecialCharManager::AddSpecialCharIcon(sSpecialCharIcon*)  (OG 0x004c4eb0, 0x14 bytes)
// Append an icon pointer to the icons array.
void cSpecialCharManager::AddSpecialCharIcon(sSpecialCharIcon* icon)
{
    m_icons[m_numIcons++] = icon;
}

// cSpecialCharManager::SetNewSpecialCharIconTexture(int, cTextureRect&)  (OG 0x004c4ed0, 0x1c bytes)
// Overwrite an icon's texture rect (5-dword struct copy).
void cSpecialCharManager::SetNewSpecialCharIconTexture(int index, cTextureRect& rect)
{
    m_icons[index]->rect = rect;
}

// cSpecialCharManager::GetSpecialCharIconTextureIndex(int)  (OG 0x004c4ef0, 0x0d bytes)
int cSpecialCharManager::GetSpecialCharIconTextureIndex(int index)
{
    return m_icons[index]->rect.m_handle;
}

// cSpecialCharManager::AddSpecialCharString(sSpecialCharString*)  (OG 0x004c4f00, 0x1d bytes)
void cSpecialCharManager::AddSpecialCharString(sSpecialCharString* str)
{
    m_strings[m_numStrings++] = str;
}

// cSpecialCharManager::SetNewSpecialCharString(int, sSpecialCharString*)  (OG 0x004c4f20, 0x0e bytes)
void cSpecialCharManager::SetNewSpecialCharString(int index, sSpecialCharString* str)
{
    m_strings[index] = str;
}

// cSpecialCharManager::GetSpecialCharIconCode(int)  (OG 0x004c5100, 0x0a bytes)
// Return the icon's code (its inline wide string == the icon pointer itself).
unsigned short* cSpecialCharManager::GetSpecialCharIconCode(int index)
{
    return m_icons[index]->code;
}

// cSpecialCharManager::CompareCodeWithString(unsigned short*, unsigned short*, int&)  (OG 0x004c4f30, 0x3b bytes)
// Match `code` as a prefix of `text`. On full-code match, write the matched length and return 1;
// on the first mismatched char return 0. Non-static member whose `this` is unused: the OG passes
// `this` in ecx and cleans 3 stack args (ret 0xc) — modelling it static/__stdcall broke the callers.
int cSpecialCharManager::CompareCodeWithString(unsigned short* code, unsigned short* text, int& len)
{
    int n = 0;
    while (1) {
        if (*code == 0) {
            len = n;
            return 1;
        }
        if (*code++ != *text++)
            return 0;
        n++;
    }
}

// cSpecialCharManager::IsCharASpecialCharIcon(unsigned short*, int&)  (OG 0x004c4f70, 0x50 bytes)
int cSpecialCharManager::IsCharASpecialCharIcon(unsigned short* text, int& len)
{
    for (int i = 0; i < m_numIcons; i++) {
        if (CompareCodeWithString(m_icons[i]->code, text, len))
            return 1;
    }
    return 0;
}

// cSpecialCharManager::GetSpecialCharIconIndex(unsigned short*, int&)  (OG 0x004c50b0, 0x47 bytes)
int cSpecialCharManager::GetSpecialCharIconIndex(unsigned short* text, int& len)
{
    for (int i = 0; i < m_numIcons; i++) {
        unsigned short *code = m_icons[i]->code;
        if (CompareCodeWithString(code, text, len))
            return i;
    }
    return -1;
}

// cSpecialCharManager::IsCharASpecialCharString(unsigned short*, int&, unsigned short*&)  (OG 0x004c5110, 0xb0 bytes)
// On a matched string token, copy its replacement wide string out through `out` (advancing it).
int cSpecialCharManager::IsCharASpecialCharString(unsigned short* text, int& len, unsigned short*& out)
{
    for (int i = 0; i < m_numStrings; i++) {
        if (CompareCodeWithString(m_strings[i]->code, text, len)) {
            unsigned short* rep = m_strings[i]->replacement;
            while (*rep != 0) {
                *out = *rep;
                out++;
                rep++;
            }
            return 1;
        }
    }
    return 0;
}

// cSpecialCharManager::GetSpecialCharIconWidth (OG 0x004c5090, PAL 0x002e5390).
float cSpecialCharManager::GetSpecialCharIconWidth(int index, cFont* font)
{
    sSpecialCharIcon* icon = m_icons[index];
    float lineHeight = font->charHeight * font->scaleY;
    float iconHeight = lineHeight * icon->heightScale;
    return iconHeight * icon->aspectRatio;
}

// cSpecialCharManager::GetSpecialCharIconWidth (OG 0x004c5030, PAL 0x002e52e0).
float cSpecialCharManager::GetSpecialCharIconWidth(unsigned short* text, int& len, cFont* font)
{
    for (int i = 0; i < m_numIcons; ++i) {
        sSpecialCharIcon* icon = m_icons[i];
        if (CompareCodeWithString(icon->code, text, len)) {
            float lineHeight = font->charHeight * font->scaleY;
            float iconHeight = lineHeight * icon->heightScale;
            return iconHeight * icon->aspectRatio;
        }
    }
    return 0.0f;
}

// cSpecialCharManager::SetSpecialCharOverlayInfo (OG 0x004c4fc0, PAL 0x002e5200).
void cSpecialCharManager::SetSpecialCharOverlayInfo(int index, cTextString* text, sOverlayProps& props, float& width)
{
    sSpecialCharIcon* icon = m_icons[index];
    float scale = text->GetScale();
    cFont* font = text->props.font;
    float lineHeight = font->charHeight * font->scaleY;
    float iconHeight = lineHeight * icon->heightScale;
    width = iconHeight * icon->aspectRatio;
    props.corner[0].y += scale * (lineHeight - iconHeight) * 0.5f;
    props.corner[1].x = props.corner[0].x + width;
    props.corner[1].y = props.corner[0].y + iconHeight;
    props.texture = icon->rect;
}

// The file-local PI is read at 0x005365ec. VC6 emits the initializer at 0x004c4ea0
// and its jump thunk at 0x004c4e90. The constant name is [inferred].
const float specialCharsTwoPi = PI + PI;  // 0x0067a690
