// Lego Cheats.cpp — cLegoCheatDetector (button-sequence cheat-code detector). PS2 oracle: Lego Cheats.cpp /
// cLegoCheatDetector (LR2.MAP): Initialise, Clear, Update(cSecondaryControls*), StoreButtonPress(int,int),
// GetCurrentTimeInSeconds, CheckForCheatsActivated, ActivateCheat(eLegoCheats). Non-polymorphic (the button
// ring buffer occupies the object head @+0x00, so there is no vtable pointer).

#ifndef LR2_LEGOCHEATS_H
#define LR2_LEGOCHEATS_H

// One recorded button press: the button id, the player/pad, and the time it was pressed (0xc bytes).
struct sCheatButtonRec {
    int   button;   // +0x00
    int   player;   // +0x04
    float time;     // +0x08
};

// One record of a cheat-code sequence (0xc, the same stride as a press): `count` presses of `button` by
// `player`. CheckForCheatsActivated 0x00417790 reads +0x04 as the repeat count and compares +0x08 with a
// press's player; Initialise walks to the terminator (button < 0). Names [inferred].
struct sCheatCodeRec {
    int button;     // +0x00  < 0 terminates the sequence
    int count;      // +0x04
    int player;     // +0x08
};

struct cSecondaryControls;   // SecondaryControls.h — the multi-controller aggregator Update() polls

// The cheats, in the order of cLegoCheatDetector::m_pLegoCheatInits. The type is LR2.MAP's (11eLegoCheats); the value names are
// [inferred] from the names of the button sequences (LegoCheatAwardEverything ...).
enum eLegoCheats {
    eCheatAwardEverything,
    eCheatUnlockAllTracks,
    eCheatUnlockBonusGames,
    eCheatAwardCarUpgrades,
    eCheatFindAllHiddenGoldenBricks,
    eCheatUnlockArctic,
    eCheatUnlockDino,
    eCheatUnlockMars,
    eCheatUnlockXalax,
    eCheatBeMartian,
    eCheatTopDown,
    eCheatMirrorMode,
    eCheatWideAngleCam,
    eCheatSuperSpeed,
    eCheatEnableStreamReplay,
    eCheatEnableStreamStore
};

struct cLegoCheatDetector {
    static const float m_TotalTimeLimit;       // 0x005301b8  seconds; these three: LR2.MAP, unused
    static const float m_PressTimeLimit;       // 0x005301bc
    static const float m_QuickPressTimeLimit;  // 0x005301c0
    sCheatButtonRec ring[0x14];   // +0x00..+0xef  (20-entry circular button-press history)
    int             head;         // +0xf0  oldest-valid index (-1 = empty)
    int             tail;         // +0xf4  write cursor
    // One [first record, terminator) range per cheat-code sequence (Initialise; PS2 0x372210 fills +0xf8/+0xfc
    // per 8-byte step). Names [inferred].
    struct sCheatRange { const sCheatCodeRec *start; const sCheatCodeRec *end; };
    sCheatRange     m_ranges[16];   // +0xf8
    unsigned int    activeCheats; // +0x178  one bit per cheat (toggled by the 9..13 group)

    cLegoCheatDetector() { Clear(); }   // in place in cSecondaryManager::InitialiseObject 0x00427447

    // 0x004175d0 (PS2 Initialise__18cLegoCheatDetectorFv @0x00372210, 0x64). Seeds the 16 cheat-code
    // range slots that occupy padf8 and clears activeCheats. Additive non-virtual.
    void  Initialise();
    void  Clear();                                    // 0x00417630 (PS2 Clear__18cLegoCheatDetectorFv @0x00372280)
    // 0x00417640 (PS2 Update__18cLegoCheatDetectorFP18cSecondaryControls). The oracle's method list gives
    // the arg type, and the body proves it: the receiver of cSecondaryControls::IsControllerActive and
    // ::GetEdgeControlData is this pointer, unmodified.
    void  Update(cSecondaryControls *ctrls);
    void  StoreButtonPress(int button, int player);   // 0x00417700 (PS2 StoreButtonPress__18cLegoCheatDetectorFii)
    float GetCurrentTimeInSeconds();                  // 0x00434150 (PS2 GetCurrentTimeInSeconds__18cLegoCheatDetector; thiscall, st0)
    void  CheckForCheatsActivated();                  // 0x00417790 (PS2 0x00372500)
    // 0x004178a0 (PS2 ActivateCheat__18cLegoCheatDetectorF11eLegoCheats).
    void  ActivateCheat(eLegoCheats cheat);
    // 1 while a cheat is on. Name [inferred]; expanded everywhere: the PS2 twins make a 0 or 1 of the bit before they test it.
    int   IsCheatActive(eLegoCheats cheat) const { return (activeCheats & (1 << cheat)) ? 1 : 0; }

    // The 16 cheat-code sequences. NAME ATTESTED: LR2.MAP cLegoCheatDetector::m_pLegoCheatInits, .data 64 B
    // (= 16 pointers; PC 0x0053ec88..0x0053ecc8). Declared, defined with the LegoCheatX tables (not yet).
    static const sCheatCodeRec *m_pLegoCheatInits[16];   // 0x0053ec88
    void ShutDown();                                                    // LR2.MAP, unused; return type [inferred]
};

#endif // LR2_LEGOCHEATS_H
