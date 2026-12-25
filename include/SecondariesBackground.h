#ifndef LR2_SECONDARIESBACKGROUND_H
#define LR2_SECONDARIESBACKGROUND_H
#include "LayoutCheck.h"

// Secondaries Background.cpp — cSecondaryBackGroundManager (the front-end background-scene manager). PS2
// oracle: Secondaries Background.cpp / cSecondaryBackGroundManager (LR2.MAP). PC Initialise @0x004267e0.
// Found via tools/worklist.py, body-confirmed vs PS2 0x3114e0. Layout modelled 03.12.2026.

// A background overlay slot (cOverlay). The manager holds 8 of these @+0x00..+0x1c.
// This header used to carry TWO invented views of cOverlay methods, both collapsed 2026-07-30:
//   cSBGOverlayNA::Free()      -> cOverlay::Free()          0x004b2e00
//   cSBGOverlay::Free(int)     -> cOverlay::SetVisibility(int) 0x004b2e20
// The second is a CORRECTION: iter 4 kept that view because "cOverlay does not declare Free(int)" -- but
// 0x004b2e20 is not a Free at all, it is SetVisibility(int) (status.json; Overlay.h:61). The view had the
// right ADDRESS under the WRONG NAME, so the reasoning that it was load-bearing was itself wrong.
// ClearBackGround therefore HIDES the 8 slots (SetVisibility(0)); it does not free them.
#include "Overlay.h"   // cOverlay -- spine owner (Free 0x004b2e00, SetVisibility 0x004b2e20)
// The shared overlay-texture manager (g_overlayTexMgr @0x554488); owns the loaded background textures.
#include "OverlayTextures.h"   // cOverlayTextureManager + g_overlayTexMgr @0x00554488

struct cSecondaryBackGroundManager {
    // --- data (0x3c: cSecondaryManager news 0x3c). Names [inferred] from Initialise/SetMode/ClearBackGround/End. ---
    cOverlay *m_overlays[8];    // +0x00  background overlay slots
    int       m_current;        // +0x20  current background handle (-1 = none; ClearBackGround resets)
    int       m_handle24;       // +0x24  (-1 = free)
    int       m_handle28;       // +0x28  (-1 = free)
    int       m_mode;           // +0x2c  SetMode
    int       m_state30;        // +0x30  cleared by Initialise / SetMode(0)
    float     m_fadeTime;       // +0x34  seconds left of the change from m_handle28 to m_current (Update)
    int       m_texturesLoaded; // +0x38  background textures loaded (End/ShutDown unload + clear)
    cSecondaryBackGroundManager();   // 0x004267c0  zero the 8 overlay-slot pointers (@+0x00..+0x1c)
    ~cSecondaryBackGroundManager() {}   // inline and empty [inferred]: cSecondaryManager::ShutDownObject tests the pointer before each delete
    void Initialise();   // 0x004267e0  reset the manager's handle/state fields
    void ShutDown();     // 0x00426800 (PS2 0x311500)  if textures loaded (+0x38), unload them + clear the flag
    void SetMode(int mode);  // 0x00426bb0  store the mode @+0x2c; mode 0 also clears the background (+0x30=0).
                             //             Body-confirmed vs PS2 SetMode__27cSecondaryBackGroundManagerFi @0x311b10.
    void ClearBackGround();  // 0x00426bd0 (PS2 0x311b50)  free the 8 background overlay slots, reset handles.
    int  GetNextMenuBackGround();  // 0x00426c00 (PS2 0x311bc0)  background index for the next menu (-1 = none)
    void Update(float dt);   // 0x00426820 (PS2 0x00311540)  follow the next menu's background, fade between two
    void Begin();            // 0x00426a30 (PS2 0x3118e0)  load the textures, create the 8 hidden overlays.
    void End();              // 0x00426b60 (PS2 0x311a90)  if active: reverse-free 8 overlays, clear flag, unload textures.
    void DisplayBackground(int);                                        // LR2.MAP, unused; return type [inferred]
};

// Seconds a change of background takes. Name [inferred].
extern const float BackGroundFadeTime;   // 0x005304bc

LR2_CHECK(sizeof(cSecondaryBackGroundManager) == 0x3c);

#endif // LR2_SECONDARIESBACKGROUND_H
