#ifndef LR2_LOADINGSCREENS_H
#define LR2_LOADINGSCREENS_H
#include "LayoutCheck.h"

// Loading Screens.cpp — cLoadingScreensManager, the loading-screen overlay/brick animation manager.
// PS2 oracle: Loading Screens.cpp / cLoadingScreensManager (LR2.MAP). PC cluster anchored 2026-07-20 via
// the End callee RemoveLoadingScreenTextures (0x437770; its sole caller 0x4339d7 is inside End 0x4339a0).
// Cluster 0x433640-0x434150. A FLAT manager (NO vtable — the ctor sets +0 to 0, not a vptr).
//
// Layout (PS2-confirmed, PC offsets identical): a state/count @+0, a mode/handle @+4 (ctor = -1), @+8/@+0xc
// = 0; a 18-entry cOverlay* array @+0x50 (End walks it DOWN from the top @+0x94). Members modelled 03.12.2026.

struct cOverlay;   // Overlay.h -- held by pointer only
struct cLoadingScreensManager {
    // --- data (03.12.2026). Offsets from the Loading Screens.cpp bodies; names [inferred] from use. The size
    // past +0x98 is not established (no allocation site read yet), so no sizeof assert. ---
    int       m_active;          // +0x00  1 between Begin and End; Update returns early when 0
    int       m_screen;          // +0x04  loading-screen id (-1 = none; Begin from gpRaceData+0xc)
    float     m_progress;        // +0x08  0..1 loading fraction (SetLoadingProgress; bar fill width)
    float     m_elapsed;         // +0x0c  accumulated animation time (Update)
    float     m_lastTime;        // +0x10  timestamp of the last pumped frame (Update throttle)
    float     m_brickRand[5];    // +0x14  Begin seeds with the same random as m_brickPhase
    float     m_brickPhase[5];   // +0x28  per-brick phase (SetBrickPositionAndSize)
    float     m_brick3c[5];      // +0x3c  Begin zeroes
    cOverlay *m_overlays[18];    // +0x50  [4..6] bar left cap/fill/right cap; [2i+8]/[2i+9] glow/brick
    cLoadingScreensManager();   // 0x004338c0  zero fields + rep-stosd the 18-entry overlay array @+0x50
    void Initialise();          // 0x00479030 (PS2 Initialise__22cLoadingScreensManagerFv; empty, folded)
    void ShutDown();            // 0x00479030 (PS2 0x0036dc30; empty, folded)
    ~cLoadingScreensManager();  // 0x00479030 (PS2 0x0036dbd0; empty, folded)
    void End();                 // 0x004339a0  free each overlay (@+0x50 array) + RemoveLoadingScreenTextures
    // The loading-progress pair every loader drives: SetLoadingProgress posts the 0..1 fraction, then
    // Update pumps one frame of the screen. Named by the PS2 twin of cGameManager::LoadFoyer, which
    // interleaves the two at 0.25 / 0.9 / 0.95 / 0.97 / 0.99 / 1.0.
    void SetLoadingProgress(float fraction);   // 0x00502a10 (PS2 SetLoadingProgress__22cLoadingScreensManagerFf)
    void Update(int screen);                   // 0x004339e0 (PS2 Update__22cLoadingScreensManagerFi)
    // 0x004338f0 (PS2 cLoadingScreensManager::Begin(int)). The oracle roster for Loading Screens.cpp runs
    // ctor, dtor, Initialise(), ShutDown(), Begin(int), End(), Update(int), ... -- and Begin is the ONLY
    // entry between the ctor and End that takes an argument, which is what the `ret 4` terminator here
    // demands. Containment agrees: it sits between the ctor 0x004338c0 and End 0x004339a0.
    void Begin(int useSessionScreen);
    // 0x00433c50 (PS2 0x0036e120): the one member that makes the overlays; Begin calls it after the textures.
    void InitialiseOverlays();
    // 0x00433aa0 (PS2 cLoadingScreensManager::UpdateBricks(float)). Roster + arity: it is the only entry
    // between Update(int) and SetLoadingProgress(float), it directly follows Update in the PC cluster, and
    // Update pushes ONE float into it.
    void UpdateBricks(float dt);
    // 0x00434150 -- **ICF-FOLDED WITH cLegoCheatDetector::GetCurrentTimeInSeconds**, which is the name
    // status.json already carries for that address. Both classes list a GetCurrentTimeInSeconds in their
    // LR2.MAP roster and both bodies are the same raw-clock-to-seconds fold, so the linker merged them.
    // Declared here only so this TU can reach it; the existing row and golden are untouched.
    float GetCurrentTimeInSeconds();
    // 0x00433fc0 (PS2 cLoadingScreensManager::SetOverlayPositions()). **RESOLVED 2026-08-26 (tick 41d) BY
    // BODY ROLE, NOT POSITION**: arity could not separate the two remaining nullary roster candidates, but
    // this one only MOVES overlays that already exist (three SetPosition, one SetSize, no GetOverlay) while
    // 0x00433c50 CREATES them (18 overlays, 0x365 bytes; body in LoadingScreens.cpp).
    void SetOverlayPositions();
    // 0x00434060 (PS2 cLoadingScreensManager::SetBrickPositionAndSize(int,float)) -- the ONLY roster entry
    // taking two arguments, and SetOverlayPositions calls it five times with (index, brick[index]).
    void SetBrickPositionAndSize(int index, float phase);
};

LR2_CHECK((unsigned)&((cLoadingScreensManager *)0)->m_overlays == 0x50);

#endif // LR2_LOADINGSCREENS_H
