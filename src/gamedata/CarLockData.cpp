// Game Data.cpp @0x40b000 — the REAL cTrackLockData (12 methods) + the REAL cCarLockData (5 methods),
// two adjacent Game Data.cpp classes. Confirmed 2026-07-10 by body-exact comparison against the PS2
// oracle: cTrackLockData track-bits use (world*5+4+track) TEST-BIT form (PS2 0x3253b0), the world-order
// list is at this+8, and the visited bitmask is at this+0x1c. (The prior "cCarLockData [inferred]"
// single-struct guess was wrong; the world*4 cTrackLockData-labelled cluster in GameData.cpp @0x410xxx
// is a DIFFERENT misattribution — it is cGoldenBrickAwards/cCarUpgradeAwards. See status.json.)
// Backend sp5. All 17 methods byte-match their PS2 twins.

// ---- cTrackLockData (PS2 Game Data.cpp) : world/track/bonus unlock bitfields + world-order list ----
// This TU owns the method bodies; the struct is the spine type (unified 2026-07-18 with the StoryControl.h
// consumer copy). Returns are `int` (not bool) so the callers in Story Control.cpp byte-match (they test
// eax / assign to int) AND the callee bodies below still match.
#include "CarLockData.h"   // cTrackLockData + cCarLockData spine (Game Data.cpp)
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"

// ---- sPlayerName (PS2 Game Data.cpp) : a 9-wide-char player-name buffer ----
#include "PlayerName.h"   // sPlayerName spine value type (20 bytes; ctors defined below)

// ---- cBestTimes (PS2 Game Data.cpp) : three 25-slot arrays of 24-byte sBestTime records; lap[world*5+track-1]
// @+0 (50 slots) then bonus[world*2+bonus] @+0x4b0. Spine type promoted to GameData.h 2026-08-04 (shared
// with cHUD::SetRecordText); the method bodies below still live here. ----
#include "GameData.h"   // sBestTime + cBestTimes spine (Game Data.cpp)

// ---- cCarLockData (PS2 Game Data.cpp) : single car-unlock bitfield @+0 ----
#include "CarLockData.h"   // cCarLockData spine (this TU owns the method bodies below)

// ===================== cTrackLockData =====================

// SetBonusCompleted  (OG FUN_0040b200, 27B)
void cTrackLockData::SetBonusCompleted(int a, int b)
{
    bits1 |= 1 << (b + 0xf + a * 2);
}

// IsBonusCompleted  (OG FUN_0040b220, 33B) -- test-bit form
int cTrackLockData::IsBonusCompleted(int a, int b)
{
    return (1 << (b + 0xf + a * 2) & bits1) != 0;
}

// GetBonusUnlockOrder  (OG FUN_0040b1e0)
int cTrackLockData::GetBonusUnlockOrder(int x)
{
    return ((int)bits1 >> (x * 3 + 2)) & 1;
}

// HasWorldBeenVisited  (OG FUN_0040b140, 25B) -- test-bit form
int cTrackLockData::HasWorldBeenVisited(int a)
{
    return (1 << a & m_visited) != 0;
}

// GetWorldUnlockOrder  (OG FUN_0040b070, 39B)
int cTrackLockData::GetWorldUnlockOrder(int x)
{
    int i = 0;
    int *p = m_worldOrder;
    do {
        if (*p == x) {
            if (i >= 5)
                i = -1;
            return i;
        }
        i++;
        p++;
    } while (i < 5);
    return -1;
}

// UnlockAll  (OG FUN_0040b020, 30B)
void cTrackLockData::UnlockAll()
{
    bits0 = 0xffffffff;
    bits1 = 0xffffffff;
    int i = 0;
    int *p = m_worldOrder;
    do {
        *p = i;
        i++;
        p++;
    } while (i < 5);
}

// SetWorldVisited  (OG FUN_0040b120, 19B)
void cTrackLockData::SetWorldVisited(int a)
{
    m_visited |= 1 << a;
}

// UnlockBonus  (OG FUN_0040b160, 66B) — set bonus bit (a*3+b) in bits1; if b==0 && c==1 also set bit (a*3+2).
// Two plain `|=` statements, as in the PS2 twin 0x00325420 (a cached `u` local was the old 33% "coloring floor").
void cTrackLockData::UnlockBonus(int a, int b, int c)
{
    bits1 |= 1 << (a * 3 + b);
    if (b == 0 && c == 1)
        bits1 |= 1 << (a * 3 + 2);
}

// Merge  (OG FUN_0040b250, PS2 0x325520) -- OR in the other's world/track + bonus bits, then append each of the
// other's world-order slots that isn't already present into our first free slot(s).
void cTrackLockData::Merge(const cTrackLockData &other)
{
    bits0 |= other.bits0;
    bits1 |= other.bits1;
    int i;
    for (i = 0; i < 5; i++)
        if (m_worldOrder[i] == -1)
            break;
    int *dst = &m_worldOrder[i];
    for (int j = 0; j < 5; j++) {
        int val = other.m_worldOrder[j];
        if (val == -1)
            break;
        int k;
        for (k = 0; k < 5; k++)
            if (m_worldOrder[k] == val)
                break;
        if (k >= 5) {
            *dst = val;
            dst++;
        }
    }
}

// UnlockAllBonuses  (OG FUN_0040b040, 48B; PS2 0x325240) -- unlock every not-yet-unlocked bonus across all
// 5 worlds x 2 bonuses (via the sibling predicate/setter).
void cTrackLockData::UnlockAllBonuses()
{
    for (int w = 0; w < 5; w++)
        for (int b = 0; b < 2; b++)
            if (!IsBonusUnlocked(w, b))
                UnlockBonus(w, b, 0);
}

// UnlockWorld  (OG FUN_0040b0a0, 80B; PS2 0x325310) -- set the world's unlock bit, then append it to the first
// free (-1) world-order slot @this+8.
void cTrackLockData::UnlockWorld(int world)
{
    bits0 |= 1 << world;
    int i;
    for (i = 0; i < 5; i++)
        if (m_worldOrder[i] == -1)
            break;
    m_worldOrder[i] = world;
}

// PS2 0x00325360; folded into 0x0042b200
int cTrackLockData::IsWorldUnlocked(int world)
{
    return (bits0 & (1 << world)) != 0;
}

// UnlockAllTracksForUnlockedWorlds  (OG FUN_0040b2c0, PS2 0x3255e0) -- for every unlocked world, unlock all its
// tracks (skipping the 5th unless `all` and world!=0) and, if `bonuses`, its bonuses too. PC calls the sibling
// predicates/setters out-of-line (PS2 inlined the bit-math).
void cTrackLockData::UnlockAllTracksForUnlockedWorlds(int all, int bonuses)
{
    for (int world = 0; world < 5; world++) {
        if (!IsWorldUnlocked(world))
            continue;
        for (int track = 1; track <= 5; track++) {
            if (track != 5 || (all != 0 && world != 0)) {
                if (!IsTrackUnlocked(world, track))
                    UnlockTrack(world, track);
            }
        }
        if (bonuses) {
            for (int bonus = 0; bonus < 2; bonus++) {
                if (!IsBonusUnlocked(world, bonus))
                    UnlockBonus(world, bonus, 0);
            }
        }
    }
}

// IsTrackUnlocked  (OG FUN_0040b0f0, 35B) -- int return (byte-identical to bool; callers test eax)
int cTrackLockData::IsTrackUnlocked(int a, int b)
{
    return (1 << (a * 5 + 4 + b) & bits0) != 0;
}

// IsBonusUnlocked  (OG FUN_0040b1b0, 34B) -- int return (byte-identical to bool; lets callers test eax)
int cTrackLockData::IsBonusUnlocked(int a, int b)
{
    return (1 << (b + a * 3) & bits1) != 0;
}

// UnlockTrack  (OG FUN_0040b0d0, 29B)
void cTrackLockData::UnlockTrack(int a, int b)
{
    bits0 |= 1 << (a * 5 + 4 + b);
}

// LockAll  (OG 0x0040b000, 29B; PS2 0x00325160) — bits0/bits1 = 0, the 5 track slots = -1, the bonus slot = 0.
// Statement shape from the PS2 twin: the slots are set in a counted loop (VC6 unrolls it). Writing the five
// stores out by hand swapped the eax/edx roles of the two constants (the old 9.1% 'register floor').
void cTrackLockData::LockAll()
{
    bits0 = 0;
    bits1 = 0;
    for (int i = 0; i < 5; i++)
        m_worldOrder[i] = -1;
    m_visited = 0;
}

// ===================== cCarLockData =====================

// LockAll  (OG FUN_0040b340, 7B)
void cCarLockData::LockAll()
{
    bits0 = 0;
}

// UnlockAll  (OG FUN_0040b350, 7B)
void cCarLockData::UnlockAll()
{
    bits0 = ~0u;
}

// The bit of a car that has to be unlocked, -1 for every other car. Name [inferred].
static inline int GetLockBit(int car)
{
    int bit = -1;
    switch (car) {
    case 0x25:
        bit = 0;
        break;
    case 0xf:
        bit = 1;
        break;
    }
    return bit;
}

// cCarLockData::UnlockCar(int)  (OG 0x0040b360, 0x2c bytes; PS2 0x00325710)
void cCarLockData::UnlockCar(int car)
{
    int bit = GetLockBit(car);
    if (bit >= 0)
        bits0 |= 1 << bit;
}

// cCarLockData::IsCarUnlocked(int) const  (OG 0x0040b390, 0x33 bytes) -- a car without a bit is never locked.
int cCarLockData::IsCarUnlocked(int car) const
{
    int bit = GetLockBit(car);
    if (bit >= 0)
        return (bits0 & (1 << bit)) != 0;
    return 1;
}

// Merge  (OG FUN_0040b3d0, 15B)
void cCarLockData::Merge(const cCarLockData &other)
{
    bits0 |= other.bits0;
}

// sPlayerName::operator==(const sPlayerName &) const -- unused in LR2.MAP; the same up to the end of the text.
int sPlayerName::operator==(const sPlayerName &other) const
{
    const int size = (int)(sizeof(name) / sizeof(name[0]));
    for (int i = 0; i < size; i++) {
        if (name[i] != other.name[i])
            return 0;
        if (name[i] == 0)
            break;
    }
    return 1;
}

// sPlayerName::sPlayerName()  (OG FUN_0040aef0; PS2 0x324fb0) -- default name "--------" (8 dashes) + null,
// four 0x2d002d dword stores + a null word. BYTE-IDENTICAL (tick 22i, 9v9, backend sp5). The OG makes a
// redundant copy of `this` into a 2nd base reg (`mov edx,eax`) for the dword stores while keeping EAX for the
// return + null-store. That copy is the induction base VC6 keeps when it UNROLLS a loop, so the loop -- not
// the unrolled stores -- is the shape that reproduces it. The old comment here claimed "not steerable (ours
// is more optimal)"; that was wrong, and so was its "8v8" instruction count (the OG has 9).
sPlayerName::sPlayerName()
{
    for (int i = 0; i < 8; i++)
        name[i] = '-';
    name[8] = 0;
}

// sPlayerName::sPlayerName(const char*)  (OG FUN_0040af10; PS2 0x324ff0) -- widening copy of a narrow
// string (incl. the terminator), sign-extending each char to a wide char.
sPlayerName::sPlayerName(const char *s)
{
    // Port: not more than fits. The original wrote behind the end.
    const int last = (int)(sizeof(name) / sizeof(name[0])) - 1;
    int i = 0;
    do {
        name[i] = (unsigned short)(i < last ? s[i] : 0);
    } while (name[i++]);
}

// sPlayerName::sPlayerName(const unsigned short*)  (OG FUN_0040af30; PS2 0x325020) -- wide->wide copy
// (incl. the terminator).
sPlayerName::sPlayerName(const unsigned short *s)
{
    const int last = (int)(sizeof(name) / sizeof(name[0])) - 1;        // port, as above
    int i = 0;
    do {
        name[i] = i < last ? s[i] : (unsigned short)0;
    } while (name[i++]);
}

// ===================== cBestTimes =====================

// SetBestLapTime  (OG FUN_0040af60; PS2 0x325050) -- store a 24-byte record into lap[world*5+track-1].
void cBestTimes::SetBestLapTime(int world, int track, const sBestTime &t)
{
    lap[world * 5 + track - 1] = t;
}

// SetBestBonusTime  (OG FUN_0040af90; PS2 0x3250b0) -- store into bonus[world*2+bonus].
void cBestTimes::SetBestBonusTime(int world, int game, const sBestTime &t)
{
    this->bonus[world * 2 + game] = t;
}

// GetBestLapTime  (OG FUN_0040afc0; PS2 0x325110) -- &lap[world*5+track-1].
sBestTime *cBestTimes::GetBestLapTime(int world, int track)
{
    return &lap[world * 5 + track - 1];
}

// GetBestBonusTime  (OG FUN_0040afe0; PS2 0x325140) -- &bonus[world*2+bonus].
sBestTime *cBestTimes::GetBestBonusTime(int world, int game)
{
    return &this->bonus[world * 2 + game];
}
