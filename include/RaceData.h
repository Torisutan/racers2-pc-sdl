#ifndef LR2_RACEDATA_H
#define LR2_RACEDATA_H
#include "LayoutCheck.h"
#include "MostRacers.h"

// sRaceData -- the race/session block `gpRaceData` points at. CANONICAL HOME (03.12.2026 foundation pass).
//
// WHAT THE ORACLE ATTESTS, AND WHAT IT DOES NOT
//   * The POINTER is attested: LR2.MAP .sdata 003A16E8 `gpRaceData` (Game Control.cpp).
//   * The POINTEE TYPE NAME is NOT: no LR2.MAP symbol or mangled signature names the block's type (searched
//     03.12.2026), so `sRaceData` / `sRacePlayerRecord` are repo-local names [inferred]. Field names likewise.
//   * The LAYOUT IS PS2-ATTESTED, offset for offset, by three PS2 bodies that write the whole block:
//       cGameManager::InitialiseRaceData      PS2 0x00324a90 (Game Data.cpp) -- the head + tail
//       cGameManager::InitialiseInitRaceData  PS2 0x00324b60 (Game Data.cpp) -- every player-record word
//       cSecondaryManager::SetRaceData        PS2 0x002a4240 (Secondaries.cpp) -- semantics of most words
//     InitialiseRaceData addresses the block as cGameManager +0x80d4 (PS2) where PC uses +0x80ec: the block
//     is EMBEDDED in cGameManager on both platforms, and its internal offsets are IDENTICAL (no ABI shift).
//   * Size 0x1af0 = PC cGameManager +0x80ec .. +0x9bdc (the m_screenPrint member that follows it).
// Every field below cites the PS2 write that pins it ("P:" = PS2 body evidence, "C:" = PC consumer).
//
// Kept DELIBERATELY LIGHT (value types only) because GameControl.h embeds it in cGameManager and is
// included almost everywhere. The member ctors (sBrickCreationBrick, sCharacterInfo) are inline and are
// expanded by cGameManager::cGameManager 0x00406fa0 (byte-identical 2026-12-20).

#include "Maths.h"           // Vector (m_seat)
#include "WheelData.h"       // sWheelData
#include "CharacterInfo.h"   // sCharacterInfo (16-byte minifig part selection, embedded by value)

struct cLegoRacer;
struct cObject;
struct cController;

// 756 bytes per (world, character). PS2 copies it with sBrickCreationWrapper::operator= (SetLoadedStoryData
// 0x34d060), i.e. it is the brick-creation wrapper (P: InitialiseInitRaceData hands record+0x20 to
// cBrickManager::LoadInCarCreationData(const sFileName&, sBrickCreationWrapper*)). Only its lead word is
// touched by name. Moved here from StoryControl.h (which re-exports it) because the race record embeds one.
// The PS2 type name is sBrickCreationWrapper (LR2.MAP SetCarCreationData__10sStoryDataFRC21sBrickCreationWrapperii);
// sCarCreationData stays as this tree's older spelling of the same record.
// One placed brick of a creation (0x14 bytes, 36 per wrapper). The element type's own name is NOT in LR2.MAP
// [name inferred]; its default ctor is attested: every PC site that builds a wrapper (cNetworkControl ctor
// 0x004935b0, cGameManager ctor 0x00406fa0, cStoryManager ctor 0x00410fc0, cCarBuilderManager::Initialise
// 0x00467ba0) runs the `eh vector constructor iterator` (size 0x14, count 0x24) with the empty-ctor fold 0x00409190,
// which is exactly an implicit wrapper ctor (PS2 __ct__21sBrickCreationWrapperFv 0x2b5d40) over this array.
struct sBrickCreationBrick {
    sBrickCreationBrick() {}
    // Read by cBrickManager::CalcCarBounds. Names [inferred].
    Vector pos;             // +0x00
    int    uniqueId;        // +0x0c  unique-block id
    int    rotation;        // +0x10  quarter turns, 0..3
};

struct sBrickCreationWrapper {
    int    m_lead;          // +0x00  number of bricks, the chassis last; 0 = empty slot (LoadPreBuiltCars / SaveCarToGarage)
    int    m_f04;           // +0x04
    int    m_f08;           // +0x08
    // +0x0c / +0x18  the car's bounding box, filled by cBrickManager::CalcCarBounds; cCarBuilderManager::
    // UpdateCameras reads min.x/max.x and min.z/max.z through cCarDisplay::m_car (PS2 0x270450). Names [inferred].
    Vector m_boundsMin;     // +0x0c
    Vector m_boundsMax;     // +0x18
    sBrickCreationBrick m_bricks[36];   // +0x24..+0x2f3
};
typedef sBrickCreationWrapper sCarCreationData;
LR2_CHECK(sizeof(sCarCreationData) == 0x2f4);

// One per-player record: 8 of them, stride 0x344, base +0x4c (P: InitialiseInitRaceData loop, 8 x 0x344).
// Defaults listed are InitialiseInitRaceData's.
struct sRacePlayerRecord {
    int              m_playerIndex;      // +0x000  P: = loop index i
    int              m_unk04;            // +0x004  P: = -1 (no PS2/PC reader found yet, TODO)
    int              m_racerKind;        // +0x008  P: default 1; SetRaceData: 1 normal, 3 bonus game, boss race
                                         //         by world 4/2/5/6 (worlds 1/3/2/4); kinds 5/6 get fixed upgrades
    int              m_control;          // +0x00c  P: default 2; SetRaceData: 1 = human (controller mapped,
                                         //         viewport spawned), 2 = AI, 4 = AI in mode-5 races
    int              m_viewport;         // +0x010  P: = -1; C: GameControl LoadTrack: human -> nSpawned++
    int              m_racerNumber;      // +0x014  P: = i+1 (6 for a kind-2 AI in SetRaceData's last loop)
    int              m_unk18;            // +0x018  P: 0; 9 for player 0 / mode-5 humans, 0x10 mode-5 AI (TODO)
    int              m_playerFlag;       // +0x01c  P: SetRaceData 0x00428969: humans <- sGameData::m_playerFlagA8[i], else 0
    sCarCreationData m_carData;          // +0x020  P: LoadInCarCreationData sink
    Vector           m_seat;             // +0x314  P: (0, 0.1f, -0.4f). PC InitialiseInitRaceData 0x0040ac30 copies
                                         //         it as one Vector from a stack Vector. C: Minifigs / SandyBonusGame
    sWheelData      *m_wheelData;        // +0x320  P: = &WheelData (+ wheel index * 0x28 in SetRaceData)
    sCharacterInfo   m_character;        // +0x324  P: zeroed; head/face/torso/legs
    int              m_characterId;      // +0x334  P: = 1
    float            m_upgrades[3];      // +0x338  P: SetRaceData <- cCarUpgradeAwards::GetUpgradeValue(type 0/1/2)
};
LR2_CHECK(sizeof(sRacePlayerRecord) == 0x344);

struct sRaceData {
    int               m_mode;            // +0x0000  P: Init 0; SetRaceData: 1 = two-player split screen
                                         //          (forces 2 racers, low detail), 2 = skips the setup passes
    int               m_storyActive;     // +0x0004  C: adventure (story) session active; P: gates upgrade lookup
    int               m_gameMode;        // +0x0008  P: Init 0; SetRaceData switch: 0/1 single race, 2 league,
                                         //          4 bonus game, 5 two-racer (999 laps), 6 adventure race,
                                         //          7 foyer (1 racer), 8 demo (8 racers, no human)
    int               m_world;           // +0x000c  P: Init 0
    int               m_track;           // +0x0010  P: Init 1; 5 = boss/bonus race within the world
    int               m_numLaps;         // +0x0014  P: Init 1; SetRaceData picks it per game mode
    int               m_numRacers;       // +0x0018  P: Init 1; SetRaceData, clamped to 6
    int               m_viewportLayout;  // +0x001c  P: Init 0; split screen <- gpGameData+0x94
    float             m_difficulty;      // +0x0020  P: Init 1.0f; C: SetStoryRaceDifficulty, AI
    int               m_catchUp;         // +0x0024  P: Init 0; SetRaceData <- gpGameData+0xa4 except modes 3/4/5/7;
                                         //          C: cRaceManager::AdjustDynamicCatchup returns early when 0
    cLegoRacer       *m_racers[MOST_RACERS]; // +0x0028  P: Init zeroes 8; C: the spawned racers (0 = foyer racer)
    cObject          *m_terrain;         // +0x0048  P: Init 0; C: cLegoTerrain Initialise/ShutDownObject set/clear
    sRacePlayerRecord m_players[MOST_RACERS]; // +0x004c
    int               m_numLeagueRaces;  // +0x1a6c  P: Init 0; C: LeagueTracks / NetworkControl table length
    int               m_leagueRace;      // +0x1a70  P: Init 0; SetRaceData mode 2 laps = m_leagueLaps[this];
                                         //          C: Secondaries InformRaceHasFinished advances it
    int               m_hostWins;        // +0x1a74  C: non-split-screen races won by racer 0
    int               m_leagueKind[10];  // +0x1a78  C: per-entry type (LeagueTracks switch)
    int               m_leagueTrack[10]; // +0x1aa0  C: per-entry track id, 1-based
    int               m_leagueLaps[10];  // +0x1ac8  P: SetRaceData mode 2 lap count
};
LR2_CHECK(sizeof(sRaceData) == 0x1af0 + MORE_RACERS * (4 + 0x344));
LR2_CHECK((unsigned)&((sRaceData *)0)->m_players == 0x4c + MORE_RACERS * 4);
LR2_CHECK((unsigned)&((sRaceData *)0)->m_numLeagueRaces == 0x1a6c + MORE_RACERS * (4 + 0x344));
LR2_CHECK((unsigned)&((sRacePlayerRecord *)0)->m_wheelData == 0x320);

// The attested pointer. ONE declaration tree-wide (per-TU `extern char *gpRaceData` redeclarations retired).
extern sRaceData *gpRaceData;   // 0x0053e3c0  [name attested: LR2.MAP .sdata 003A16E8, Game Control.cpp]

// Legacy accessor kept for the TUs that already spelled it this way; identical to gpRaceData now.
static inline sRaceData *RaceData() { return gpRaceData; }

#endif // LR2_RACEDATA_H
