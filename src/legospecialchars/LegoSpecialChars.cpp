// Lego Special Chars.cpp — cLegoSpecialCharManager (special-character builder). PS2 twin Lego Special Chars.cpp.

#include "LegoSpecialChars.h"
#include "Maths.h"
#include "Localisation.h"
#include "GameControl.h"
#include "GameData.h"      // sGameData *gpGameData @0x0053e3bc -- m_names[i] feeds SetPlayerName
#include "BuilderCommon.h" // cOverlayManager gOverlayManager @0x00655228 (RegisterSpecialCharManager)

// The two table layouts live here: LR2.MAP keeps the element counts private to this file (object,local), and no
// other file names the types or the tables.
// Initialise widens the inline token. LoadTextures reads the texture filename pointer at +0x10.
// Member names are inferred from those two callers on PC and PAL.
struct sSCIconDef {
    char        code[16];
    const char* textureName;
    float       aspectRatio;
    float       heightScale;
};

// The special-char STRING definition table (0x14 stride): an inline code token plus the localisation id
// whose wide text becomes the replacement.
struct sSCStringDef {
    char code[0x10];    // +0x00
    int  stringId;      // +0x10
};                      // 0x14
LR2_CHECK(sizeof(sSCIconDef) == 0x1c && offsetof(sSCIconDef, textureName) == 0x10 &&
                            sizeof(sSCStringDef) == 0x14 && offsetof(sSCStringDef, stringId) == 0x10);

sSCIconDef InitSpecialCharIcons[] = {   // 0x0053fcf0
    {"~~X", "Game Data\\Frontend\\Ch Builder Bits\\enter.tga", 1.0f, 1.4f},
    {"~~T", "Game Data\\Frontend\\Ch Builder Bits\\escape.tga", 1.0f, 1.2f},
    {"~~FRENCHT", "Game Data\\Frontend\\Ch Builder Bits\\echap.tga", 1.0f, 1.2f},
    {"~~BACK", "Game Data\\Frontend\\Ch Builder Bits\\backspace.tga", 1.0f, 1.4f},
    {"~~UPDOWN", "Game Data\\Frontend\\Ch Builder Bits\\up_down.tga", 1.0f, 1.4f},
    {"~~LEFTRIGHT", "Game Data\\Frontend\\Ch Builder Bits\\left_right.tga", 1.0f, 1.4f},
    {"~~UDLR", "Game Data\\Frontend\\Ch Builder Bits\\up_down_left_right.tga", 1.0f, 1.4f},
    {"~~REG", "Game Data\\Frontend\\Frontend bits\\Misc\\registered.tga", 1.0f, 0.7f},
    {"~~UPDIR", "Game Data\\Frontend\\Ch Builder Bits\\d pad up.tga", 1.0f, 1.0f},
    {"~~DOWNDIR", "Game Data\\Frontend\\Ch Builder Bits\\d pad down.tga", 1.0f, 1.0f},
};
static int NumInitSpecialCharIcons = sizeof(InitSpecialCharIcons) / sizeof(InitSpecialCharIcons[0]); // 0x0053fe08

sSCStringDef InitSpecialCharStrings[] = {   // 0x0053fe10
    {"~~1UP", 0},
    {"~~2UP", 0},
    {"~~O", 0},
    {"~~SQ", 0},
    {"~~L1", 520},
    {"~~R1", 521},
    {"~~L2", 522},
    {"~~R2", 523},
    {"~~START", 0},
    {"~~SELECT", 0},
};
static int NumInitSpecialCharStrings = sizeof(InitSpecialCharStrings) / sizeof(InitSpecialCharStrings[0]); // 0x0053fed8

// cLegoSpecialCharManager::ShutDown()  (OG 0x00433640, 0x36 bytes; PS2 0x0033e960) — clear the two active-count
// fields (@+0x54/+0x98) then return both owned heap buffers (@+0xa0, @+0x9c) to the engine memory system.
void cLegoSpecialCharManager::ShutDown()
{
    m_numStrings = 0;
    m_numIcons = 0;
    cMemorySystem *ms1 = cMemorySystem::GetMemorySys();
    ms1->FreeMemory(m_stringData);
    cMemorySystem *ms2 = cMemorySystem::GetMemorySys();
    ms2->FreeMemory(m_iconData);
}

// cLegoSpecialCharManager::UnloadTextures()  (OG 0x00433700, 0x47 bytes; PS2 0x0033ea80) — for every live special-
// char icon (high index first), release its texture through the renderer and reset its slot to the empty (-1) rect.
void cLegoSpecialCharManager::UnloadTextures()
{
    cTextureRect rect;
    rect.m_handle = -1;
    for (int i = NumInitSpecialCharIcons - 1; i >= 0; i--) {
        gpRenderer->UnloadTexture(GetSpecialCharIconTextureIndex(i), 1);
        SetNewSpecialCharIconTexture(i, rect);
    }
}

// cLegoSpecialCharManager::LoadTextures()  (OG 0x00433680, 0x7b bytes; PS2 0x0033e9b0) — for every special-char
// icon, load its source texture through the renderer and store the resulting handle (plus the fixed full-UV rect
// {0,1,1,0}) into the icon's slot via SetNewSpecialCharIconTexture.
void cLegoSpecialCharManager::LoadTextures()
{
    cTextureRect rect;
    rect.m_handle = 0;
    rect.m_uv[0].u = 0.0f;
    rect.m_uv[0].v = 1.0f;
    rect.m_uv[1].u = 1.0f;
    rect.m_uv[1].v = 0.0f;
    for (int i = 0; i < NumInitSpecialCharIcons; ++i) {
        rect.m_handle = gpRenderer->LoadTexture(InitSpecialCharIcons[i].textureName, 0, -1, 1, 1);
        SetNewSpecialCharIconTexture(i, rect);
    }
}

// cLegoSpecialCharManager::SetPlayerName(const sPlayerName& name, int idx)  (OG 0x00433750, 0x3c bytes; PS2
// 0x0033eb30) — copy the wide-char name into this player's record (@ this->0xa0 + idx*0x40, name field @+0x20)
// then register it as the special-char string for that slot.
void cLegoSpecialCharManager::SetPlayerName(const sPlayerName &name, int idx)
{
    sSpecialCharString *rec = &m_stringData[idx];
    const unsigned short *s = name.name;
    unsigned short *d = rec->replacement;
    do {
        *d = *s;
        d++;
    } while (*s++ != 0);
    SetNewSpecialCharString(idx, rec);
}

// cLegoSpecialCharManager::Initialise()  (OG 0x004334c0, 0x179; PS2
// Initialise__23cLegoSpecialCharManagerFv @0x33e770) -- build both special-char tables and publish them.
//
// The icon and string definitions carry inline code tokens. Icon filenames are a separate
// member read by LoadTextures. The replacement text comes from the game manager's
// localisation manager. The two player names take the first two string slots.
void cLegoSpecialCharManager::Initialise()
{
    int i;
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    m_iconData = static_cast<sSpecialCharIcon *>(memory->GetMemoryHigh(
        NumInitSpecialCharIcons * sizeof(*m_iconData), "Special Char Icons"));
    memory = cMemorySystem::GetMemorySys();
    m_stringData = static_cast<sSpecialCharString *>(memory->GetMemoryHigh(
        NumInitSpecialCharStrings * sizeof(*m_stringData), "Special Char Strings"));

    sSpecialCharIcon *icon = m_iconData;
    sSCIconDef *idef = InitSpecialCharIcons;
    for (i = 0; i < NumInitSpecialCharIcons; i++, idef++, ++icon) {
        const char *src = idef->code;
        unsigned short *d = icon->code;
        do {
            *d++ = (unsigned char)*src;
        } while (*src++ != 0);
        icon->rect.m_handle = -1;
        icon->aspectRatio = idef->aspectRatio * 0.75f;
        icon->heightScale = idef->heightScale;
        AddSpecialCharIcon(icon);
    }

    sSpecialCharString *str = m_stringData;
    sSCStringDef *sdef = InitSpecialCharStrings;
    for (i = 0; i < NumInitSpecialCharStrings; i++, sdef++, ++str) {
        const char *src = sdef->code;
        unsigned short *d = str->code;
        do {
            *d++ = (unsigned char)*src;
        } while (*src++ != 0);
        cLocalisationStringsManager *strings = gTheGameManager.m_localisationMgr;
        unsigned short *r = str->replacement;
        unsigned short *text;
        if (strings->GetString(sdef->stringId, text) != 0) {
            do {
                *r++ = *text;
            } while (*text++ != 0);
            AddSpecialCharString(str);
        }
    }

    for (i = 0; i < 2; ++i)
        SetPlayerName(gpGameData->m_names[i], i);

    gOverlayManager.RegisterSpecialCharManager(this);
}

// The file-local PI is read at 0x00530994. VC6 emits the initializer at 0x004334b0
// and its jump thunk at 0x004334a0. The constant name is [inferred].
const float legoSpecialCharsTwoPi = PI + PI;  // 0x0056be50
