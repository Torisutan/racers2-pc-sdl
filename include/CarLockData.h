#ifndef LR2_CARLOCKDATA_H
#define LR2_CARLOCKDATA_H
#include "LayoutCheck.h"

// cCarLockData — the per-car unlock bitfield. PS2 oracle: Game Data.cpp. SPINE HEADER: was defined 2x
// (StoryControl.h thin view, CarLockData.cpp owner). Unified to the owner's model (bits0 @+0x00; the
// StoryControl copy called the field m_bits and Merge(const cCarLockData&) — same address 0x40b3d0,
// both declared-only so the byte-match is unaffected).
struct cCarLockData {
    unsigned bits0;                  // +0x00
    // Inline default ctor: PS2 cStoryManager ctor 0x34c2c0 runs LockAll on each embedded cCarLockData (+0x1e24
    // of both sStoryData); PC 0x00410fc0 / cGameManager ctor 0x00406fa0 call 0x0040b340 there.
    cCarLockData() { LockAll(); }
    void LockAll();                  // 0x0040b340
    void UnlockAll();                // 0x0040b350
    void UnlockCar(int car);         // 0x0040b360
    int  IsCarUnlocked(int car) const;  // 0x0040b390
    void Merge(const cCarLockData &other);   // 0x0040b3d0 (bits0 |= other.bits0; ABI = a pointer-to-bits)
};

// cTrackLockData — the world/track/bonus unlock bitfields + world-order list (PS2 Game Data.cpp, 0x20 bytes,
// same .obj as cCarLockData). Was defined 2x (owner src/gamedata/CarLockData.cpp + a StoryControl.h consumer
// copy). Unified here to the owner's byte-matched signatures (bool/int returns as the callee emits them).
struct cTrackLockData {
    unsigned bits0;      // +0x00  world/track unlock bits (bit world*5+4+track)
    unsigned bits1;      // +0x04  bonus bits
    int      m_worldOrder[5]; // +0x08  world unlock-order list (-1 = free); UnlockWorld/Merge append
    unsigned m_visited;       // +0x1c  world-visited bitmask (SetWorldVisited / HasWorldBeenVisited)

    // Inline default ctor: PS2 cStoryManager ctor 0x34c2c0 calls LockAll__14cTrackLockDataFv on each
    // embedded cTrackLockData (+0x1e04 of both sStoryData); PC 0x00410fc0 / 0x00406fa0 call 0x0040b000.
    cTrackLockData() { LockAll(); }

    void UnlockAllBonuses();                  // FUN_0040b040  PS2 0x325240
    void UnlockAllTracksForUnlockedWorlds(int all, int bonuses); // FUN_0040b2c0  PS2 0x3255e0
    void Merge(const cTrackLockData &other);  // FUN_0040b250  PS2 0x325520
    void UnlockWorld(int world);              // FUN_0040b0a0  PS2 0x325310
    int  IsWorldUnlocked(int world);          // ICF-folds to 0x0042b200 (shared bit-test); int-return
    int  IsTrackUnlocked(int a, int b);       // FUN_0040b0f0  PS2 0x3253b0 (int-return: callers test eax)
    int  IsBonusUnlocked(int a, int b);       // FUN_0040b1b0  PS2 0x325470 (int-return: callers test eax)
    void UnlockTrack(int a, int b);           // FUN_0040b0d0  PS2 0x325380
    void LockAll();                           // FUN_0040b000  PS2 0x325160
    void SetWorldVisited(int a);              // FUN_0040b120  PS2 0x3253e0 (bit a of field@0x1c)
    void UnlockBonus(int a, int b, int c);    // FUN_0040b160  PS2 0x325420
    int  HasWorldBeenVisited(int a);          // FUN_0040b140  PS2 0x325400 (int-return: caller tests eax)
    int  GetWorldUnlockOrder(int x);          // FUN_0040b070  PS2 0x3252d0 (scan slots@this+8)
    void UnlockAll();                         // FUN_0040b020  PS2 0x3251d0
    void SetBonusCompleted(int a, int b);     // FUN_0040b200  PS2 0x3254c0
    int  IsBonusCompleted(int a, int b);      // FUN_0040b220  PS2 0x3254f0 (int-return: caller tests eax)
    int  GetBonusUnlockOrder(int x);          // FUN_0040b1e0  PS2 0x3254a0 (int-return: caller assigns to int)
};
LR2_CHECK((unsigned)&((cTrackLockData *)0)->m_visited == 0x1c);
LR2_CHECK(sizeof(cTrackLockData) == 0x20);

#endif // LR2_CARLOCKDATA_H
