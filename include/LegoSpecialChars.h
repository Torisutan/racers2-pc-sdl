#ifndef LR2_LEGOSPECIALCHARS_H
#define LR2_LEGOSPECIALCHARS_H
#include "LayoutCheck.h"

#include "SpecialChars.h"   // cSpecialCharManager -- the REAL owner of GetSpecialCharIconTextureIndex
                            // 0x004c4ef0 / SetNewSpecialCharIconTexture 0x004c4ed0 /
                            // SetNewSpecialCharString 0x004c4f20 (these were mis-attributed here).

// Lego Special Chars.cpp — cLegoSpecialCharManager: builds/owns the special-character (custom minifig
// head/name) data. PS2 twin Lego Special Chars.cpp / cLegoSpecialCharManager. PC cluster 0x004334a0-
// 0x0043378c (Initialise 0x4334c0, ShutDown 0x433640, LoadTextures 0x433680, UnloadTextures 0x433700).
// Distinct from cSpecialCharManager (Special Chars.cpp). Two heap allocations @+0x9c/+0xa0.

#include "MemorySystem.h"   // cMemorySystem::GetMemorySys (0x4a3ed0) + FreeMemory (0x4a4150)
#include "PlayerName.h"     // sPlayerName (20-byte wide-char name buffer)

#include "Renderer.h"

struct cLegoSpecialCharManager : cSpecialCharManager {
    cLegoSpecialCharManager() : m_iconData(0), m_stringData(0) {}
    sSpecialCharIcon*   m_iconData;    // +0x9c
    sSpecialCharString* m_stringData;  // +0xa0

    void Initialise();  // 0x004334c0 (PS2 Initialise__23cLegoSpecialCharManagerFv @0x33e770)
    void ShutDown();    // 0x00433640 (PS2 0x0033e960)  clear state, free the +0xa0/+0x9c heap buffers
    void SetPlayerName(const sPlayerName& name, int idx);  // 0x00433750 (PS2 0x0033eb30)  copy name into slot + register
    void LoadTextures();    // 0x00433680 (PS2 0x0033e9b0)  load every special-char icon texture into its slot
    void UnloadTextures();  // 0x00433700 (PS2 0x0033ea80)  release every special-char icon texture
};

LR2_CHECK(sizeof(cLegoSpecialCharManager) == 0xa4 && offsetof(cLegoSpecialCharManager, m_iconData) == 0x9c);

// The registered instance lives in gOverlayManager.specialMgr (+0x2494c = 0x00679b74, typed
// cSpecialCharManager* by RegisterSpecialCharManager); the stand-alone g_legoSpecialCharMgr extern was
// split-variable debt and is gone (16.12.2026).

#endif // LR2_LEGOSPECIALCHARS_H
