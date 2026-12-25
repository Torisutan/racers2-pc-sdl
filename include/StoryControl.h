#ifndef LR2_STORYCONTROL_H
#define LR2_STORYCONTROL_H
#include "LayoutCheck.h"

// Story Control.cpp — the award bit-field value classes (cGoldenBrickAwards + cCarUpgradeAwards) and
// the cStoryManager progression object. PS2 oracle: Story Control.cpp (cGoldenBrickAwards 0x34bf40-,
// cCarUpgradeAwards 0x34c0f0-0x34c2c0, cStoryManager 0x34c2c0-).
//
// CONSOLIDATED 2026-07-11: the whole award .obj (cGoldenBrickAwards + cCarUpgradeAwards) was previously
// DUPLICATE-RECONSTRUCTED across src/gamedata/GameData.cpp AND src/story/StoryControl.cpp (verbatim
// bodies for the same OG addresses). PS2 attests all three classes live in Story Control.cpp, so the
// awards + cStoryManager now live ONLY here; GameData.cpp keeps only the (PS2-inlined) cGameData save
// record store. See status.json gamedata_storycontrol_dup_note.

// ---- cGoldenBrickAwards (Story Control.cpp) : race + hidden golden-brick bit grids ----
// m_race(+0) = race grid   (bit track*4 + slot-1);  m_hidden(+4) = hidden grid (bit track*3 + slot).
// (Race/Hidden names + fields CORRECTED 2026-07-10 vs PS2 HasGoldenBrickRace 0x34c0b0 [field+0, *4] /
//  HasGoldenBrickHidden 0x34c0d0 [field+4, *3].)
struct cGoldenBrickAwards {
    int m_race;     // +0x00  race grid
    int m_hidden;   // +0x04  hidden grid

    // Inline default ctor: PS2 cStoryManager ctor 0x34c2c0 calls Reset__18cGoldenBrickAwardsFv on each
    // embedded instance (+0x1df4 of both sStoryData); PC 0x00410fc0 calls 0x00410c30 there.
    cGoldenBrickAwards() { Reset(); }
    int  HasGoldenBrickRace(int track, int slot) const;    // FUN_00410d70  PS2 0x34c0b0
    int  HasGoldenBrickHidden(int track, int slot) const;  // FUN_00410dc0  PS2 0x34c0d0
    void AwardGoldenBrickRace(int track, int slot);        // FUN_00410d40  (set-twin of HasGoldenBrickRace)
    void AwardGoldenBrickHidden(int track, int slot);      // FUN_00410d90
    int  GetNumGoldenBricksRace() const;                   // FUN_00410cd0  PS2 0x34bf90
    int  GetNumGoldenBricksHidden() const;                 // FUN_00410d10  PS2 0x34c020
    int  GetNumGoldenBricks() const;                       // FUN_00410cb0  PS2 0x34bf50
    void Reset();                                          // FUN_00410c30  PS2 0x34bf40
    // FUN_00410c40 -- ORACLE-ATTESTED (t238): `AwardAllRace__18cGoldenBrickAwardsFv`, SINGULAR.
    // "inlined on PS2" explains the missing ADDRESS, not a missing NAME: the address-less symbol
    // list names it. Sibling AwardAllHidden is 0x00410c80; the oracle also has an unassigned AwardAll.
    void AwardAllRace();                                   // FUN_00410c40  (cheat helper)
    void AwardAllHidden();                                 // FUN_00410c80  (cheat helper, inlined on PS2)
    void AwardAll();   // LR2.MAP AwardAll__18cGoldenBrickAwardsFv; unused, return type [inferred]
};

// ---- cCarUpgradeAwards (Story Control.cpp) : per-upgrade 5-bit blocks in one packed int ----
// m_bits(+0): per car-upgrade type, a 4-bit bonus count (bits type*5..+3) + a 1-bit "has" flag
// (bit (type+1)*5-1).
// Types of the LR2.MAP signatures cStoryManager::PlayStoryContinuationScript(eStoryScript) (the seven entries of
// SandyStoryScriptNames) and cCarUpgradeAwards::HasCarUpgrade(eCarUpgradeType) (three upgrades, GetNumCarUpgrades 0x00410ee0).
// Enumerator spellings are [inferred].
enum eStoryScript {
    STORY_SCRIPT_0 = 0, STORY_SCRIPT_1, STORY_SCRIPT_2, STORY_SCRIPT_3,
    STORY_SCRIPT_4, STORY_SCRIPT_5, STORY_SCRIPT_6
};
enum eCarUpgradeType {
    CAR_UPGRADE_0 = 0, CAR_UPGRADE_1, CAR_UPGRADE_2
};

class cCarUpgradeAwards {
public:
    int m_bits;   // +0x00 packed award bits

    // Inline default ctor: PS2 cStoryManager ctor 0x34c2c0 zeroes +0x1dfc of both sStoryData (Reset inlined);
    // PC 0x00410fc0 calls Reset there (ICF-folded with cCarLockData::LockAll at 0x0040b340).
    cCarUpgradeAwards() { Reset(); }
    void Reset();                                  // PS2 0x34c150  stub; PC out-of-line, ICF-folded into 0x0040b340
    int  GetCarUpgradeFromWorld(int world) const;   // FUN_00410de0  PS2 0x34c0f0 (this unused; world->type map)
    int  HasCarUpgrade(int type) const;             // FUN_00410e70  PS2 0x34c160
    int  HasCarUpgradeForWorld(int world) const;    // FUN_00410eb0  PS2 0x34c190
    int  GetNumCarBonuses(int type) const;          // FUN_00410f50  PS2 0x34c220
    float GetUpgradeValue(int type) const;          // FUN_00410f70  PS2 0x34c240
    void AwardCarBonus(int type);                // FUN_00410f10  (bump the 4-bit count, capped at 10)
    void AwardCarUpgrade(int type);                 // FUN_00410e40  (sets has-bit @type*5+4)
    void AwardAll();                        // FUN_00410e10  (cheat helper, inlined on PS2)
    void AwardCarUpgradeForWorld(int world);        // FUN_00410e90  (world->type then award; PC out-of-line)
    int  GetNumCarUpgrades() const;                 // FUN_00410ee0  (count has-bits over 3 upgrades)
};

// Singletons AtJumpPointNotTeleporting drives (each a global pointer; calls emit masked relocs).
struct cFoyerManager;   // fwd -- the real class @0x0055447c (include/Foyer.h owns it; forward-
                       // declared to avoid an include cycle, per the iter-33 rule)
// 0x0055447c is gTheGameManager.m_foyerMgr (+0x84): the stand-alone g_foyerManager extern is gone
// (split-variable debt closed 2026-12-16; last user was ScriptedEventList.cpp).
#include "NPCText.h"   // cNPCTextManager -- the real class (StartNPCText 0x0045ffb0 /
                       // RemoveNPCText 0x00460050); the former cNPCTextManager view was a
                       // SECOND TYPE for the SAME NAME at 0x00554490, so it never linked.
// 0x00554470 is ONE object (cSecondaryManager); StoryControl.cpp calls its StartMenu / SetVideoToPlay directly (cMenuMgr view retired 10.12.2026).
#include "Secondaries.h"   // g_secondaryManager @0x00554470
// g_npcTextMgr @0x00554490 now comes from include/NPCText.h (included above) instead of a local extern.

// The story/jump-point session singleton (pointer @0x0053e3c0). Fields: +4 (active), +0xc (track data),
// +0x10 (current bonus/world index). Declared `char *` tree-wide (one shared spelling in ~15 headers);
// this TU reads it through the typed sRaceData view below (RaceData()), never by raw offset.
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
// 0x00554454 / 0x00554458 are the SECOND AND THIRD FIELDS of that same block -- this TU used to declare
// them as separate ints `g_menuField1` / `g_menuField2`, i.e. two more symbols overlapping g_quitState
// (link-closure alias collapse, 2026-07-30). The proof is in StoryControl.cpp's own teleport reset, which
// stores g_quitState.a, then 0x554454, then 0x554458 in three consecutive lines. Use .b / .c.
struct cRaceManager;   // fwd -- the real class @0x00554474 (RaceControl.h owns it;
                       // forward-declared here to avoid an include cycle)
// g_raceMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// Per-world teleport intro-video filename table (const char*[]) indexed by world.
extern const char *TeleportVideoNames[5];  // 0x0053eb08

// Per-world jump-point unlock thresholds (PS2 rodata "WorldAccess"): 3 ints per world
// (race-brick / total-brick / car-upgrade counts required).
extern const int WorldAccess[15];                 // 0x0052f9d0

// cTrackLockData (embedded at cStoryManager+0x1e04) + the per-car cCarLockData bitfield (at +0x1e24) both
// live in Game Data.cpp; unified to the owner header 2026-07-18 (was a thin cTrackLockData copy here).
#include "CarLockData.h"   // cTrackLockData + cCarLockData spine (Game Data.cpp)

// A racer object; cStoryManager::InformRaceResult only reads cLegoRacer::m_raceResult (+0x6c, LegoRacer.h).
struct cLegoRacer;
// Global "run-time" track-lock data (the merged/unlocked-worlds copy) lives at +0x220 off gpGameData
// (include/GameData.h). This header used to declare its own `char *g_lockDataOwner` for 0x0053e3bc -- a
// second symbol on the game-data pointer (collapsed 2026-07-30). StoryControl.cpp now reaches both run-time
// copies as named members: gpGameData->m_runtimeTrackLock (+0x220) / m_runtimeCarLock (+0x240).

// A bonus-vortex game object (activates a bonus game). cStoryManager reads m_bonusId (+0xb4) and
// m_slotFlag (+0xb8). Unified 2026-07-18 onto the owner header (Bonus Vortex.cpp); the cObject-derived
// full layout keeps both fields at the same offsets the thin consumer view used.
#include "BonusVortex.h"   // cBonusVortex spine (owner: Bonus Vortex.cpp)

// The race manager singleton (@ ptr 0x00554474). QuitRaceToBonus tears the race down into a bonus game.
// cRaceManager's canonical home is RaceControl.h (owner Race Control.cpp); StoryControl only needs the
// pointer, so forward-declare it here (StoryControl.cpp #includes RaceControl.h for the QuitRaceToBonus
// call). This breaks the StoryControl.h <-> RaceControl.h cycle in the one direction RaceControl.h ->
// StoryControl.h (which needs the full cStoryManager/cGoldenBrickAwards).
struct cRaceManager;                                                 // full def: RaceControl.h (0x0040e970 QuitRaceToBonus)
// g_raceMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// The persistent story/save data sub-object embedded at cStoryManager+0. (PS2 sStoryData.)
// Two of these live back-to-back in cStoryManager (m_current @+0, m_loaded @+0x1e34); each is
// 0x1e34 bytes, fully named (no offset casts remain in Story Control.cpp).
#include "PlayerName.h"  // sPlayerName spine value type (20 bytes; copied wholesale rep movsd 5)
// The 16-byte selected-character record IS sCharacterInfo: the oracle signature is
// SetCharacter__10sStoryDataFRC14sCharacterInfoii (LR2.MAP). The old local name is kept as an alias.
#include "CharacterInfo.h"
typedef sCharacterInfo sCharacter;
// 756 bytes per (world,character). PS2 copies it with sBrickCreationWrapper::operator= (SetLoadedStoryData
// 0x34d060), i.e. it is the brick-creation wrapper; Story Control.cpp touches only its lead word by name
// (SetDefaultValues zeroes it). The rest is opaque here.
// sCarCreationData: canonical in RaceData.h (included above; the race player record embeds one).

struct sStoryData {
    int              m_field0;           // +0x00
    int              m_numCharacters;    // +0x04  (copy-down loop bound)
    sPlayerName      m_playerNames[2];   // +0x08
    sCharacter       m_characters[2];    // +0x30
    int              m_characterIds[2];  // +0x50
    sCarCreationData m_carData[2][5];    // +0x58  [world][character]
    // +0x1de0..+0x1e34 tail (was one `_tail[0x54]` blob; fully named 27.11.2026, layout unchanged).
    // Offsets from the PC accessors and PS2 SetLoadedStoryData 0x34d060, whose field-by-field copy walks
    // every word +0x1de0..+0x1e30. Scalar names [inferred] from use.
    int                m_currentWorld;     // +0x1de0  world re-entered by StartLoadedAdventure
    int                m_scriptSel;        // +0x1de4  foyer story-script progress (1..7)
    int                m_scriptState;      // +0x1de8  NotifySecondariesHaveFinished state (-1 = idle)
    int                m_targetJumpPoint;  // +0x1dec  foyer jump-point target (9..0xc)
    int                m_foyerExitPoint;   // +0x1df0  foyer exit code (SetDefaultValues = 8; cFoyerManager
                                           //   GoToWorld world+8 / GoToRace race-1 / GoToBonus bonus+5)
    cGoldenBrickAwards m_goldenBricks;     // +0x1df4  (8 bytes)
    cCarUpgradeAwards  m_carUpgrades;      // +0x1dfc  (4 bytes)
    int                m_bossDefeated;     // +0x1e00  world-4 boss beaten (adventure-complete flag)
    cTrackLockData     m_trackLock;        // +0x1e04  (0x20 bytes)
    cCarLockData       m_carLock;          // +0x1e24  (4 bytes)
    float              m_difficultyBias;   // +0x1e28  added by SetStoryRaceDifficulty
    unsigned           m_magic;            // +0x1e2c  0xB00BFACE save-valid magic
    int                m_field1e30;        // +0x1e30  copied by PS2 SetLoadedStoryData; no PC reader (TODO name)

    void ConvertFileNumbers();    // between the saved game's byte order and this computer's, in place, both ways
    void SetDefaultValues();                                     // 0x00410a30
    void SetPlayerName(const sPlayerName& name, int idx);        // 0x00410b60  PS2 0x34beb0
    void SetCharacter(const sCharacter& data, int id, int idx);  // 0x00410b80  (PC out-of-line twin)
    void SetCarCreationData(const sCarCreationData& data, int world, int character); // 0x00410bc0 (twin)
    sCarCreationData* GetCarCreationData(int world, int character); // 0x00410bf0  PS2 0x34bef0
    sCharacter*       GetCharacter(int idx, int& outId);         // 0x00410c10  PS2 0x34bf20
};
LR2_CHECK(sizeof(sStoryData) == 0x1e34);

// sRaceData / sRacePlayerRecord / RaceData(): canonical in include/RaceData.h (PS2-attested layout, 03.12.2026).

// The top-level game-data singleton (sGameData) lives in Game Data.cpp per LR2.MAP; its canonical home is
// include/GameData.h. Re-exported here because Story Control.cpp uses gpGameData.
#include "GameData.h"

// A collectable golden-brick game object. cStoryManager tracks up to 3 registered bricks in an array
// at +0x3c68; each brick's name (+0x10) ends in a digit '1'-'3' giving its hidden-slot index.
// Unified 2026-07-18 onto the owner header (Golden Brick.cpp); m_name/GoldenBrickCollected live there.
extern String24 SandyStoryScriptNames[7];   // 0x0055e568
#include "GoldenBrick.h"   // cGoldenBrick spine (owner: Golden Brick.cpp)

// cStoryManager — big story-progression object. Embeds a cGoldenBrickAwards at +0x1df4, a
// cCarUpgradeAwards at +0x1dfc, and a cTrackLockData at +0x1e04. Scalar story fields at +0x1de8
// (state), +0x1dec (target jump point), +0x1e00 (boss/adventure flag).
class cStoryManager {
public:
    sStoryData m_current;   // +0x00 (0x1e34) -- the live story data (SetDefaultValues writes it in place)
    sStoryData m_loaded;    // +0x1e34 (0x1e34) -- the loaded/saved slot (SaveStoryData / SetLoadedStoryData)
    cGoldenBrick* m_registeredBricks[3];   // +0x3c68 hidden golden bricks registered by slot (Register/
                                           //   Unregister/GoldenBrickCollected, ActivateCheat)

    cStoryManager();                                  // 0x00410fc0  PS2 __ct__13cStoryManagerFv 0x34c2c0
    void Initialise();                                // 0x00479030 (PS2 Initialise__13cStoryManagerFv; empty, folded)
    void ShutDown();                                  // 0x00479030 (PS2 0x0034c4f0; empty, folded)
    ~cStoryManager();                                 // 0x00479030 (PS2 0x0034c490; empty, folded)

    // 0x00411eb0 (PS2 ActivateCheat__13cStoryManagerFi) -- declared-only. Returns non-zero when the
    // story layer has consumed the cheat, in which case cLegoCheatDetector does not apply it itself.
    int  ActivateCheat(int cheat);
    void StartAdventure();                            // 0x004110e0  PS2 0x34ce00
    // 0x00411670 -- StartAdventure() followed by clearing gpRaceData+0xc (the world slot). THE NAME IS A
    // REPO-LOCAL PLACEHOLDER, NOT ORACLE-ATTESTED: PS2 address order does NOT hold in this TU (39x --
    // StartAdventure sits far earlier on PC at 0x004110e0 and is this function's own callee), and
    // StoryControl has 53 PC rows against 47 PS2 symbols, so PC-only functions demonstrably exist here.
    // Address kept IN the name so it cannot be mistaken for an oracle name.
    void StartAdventureWrapper0411670();              // 0x00411670
    void SetStoryRaceDifficulty();                    // 0x00411110  PS2 0x34c500
    int  IsBonusVortexActive(const cBonusVortex* v);  // 0x004112b0  PS2 0x34c790
    void BonusVortexActivated(const cBonusVortex* v);  // 0x004113e0  PS2 0x34c950
    int  RegisterGoldenBrick(cGoldenBrick* brick);    // 0x004111b0  PS2 0x34c600
    void UnregisterGoldenBrick(cGoldenBrick* brick);  // 0x00411230  PS2 0x34c6c0
    void GoldenBrickCollected(cGoldenBrick* brick);   // 0x00411260  PS2 0x34c700
    void SetTargetJumpPoint(int jp);             // 0x00411e90
    int  HasBossBeenDefeated(int world);         // 0x00411c80
    void AtJumpPointNotTeleporting();            // 0x00411e50
    void GetFoyerTarget(int& outScript, int& outJumpPoint);  // 0x00411d40
    int  ShouldFireworksBeOn();                  // 0x00411760
    int  NotifyBonusGameWon();                   // 0x004114a0
    int  DoINeedToPlayTheCredits();              // 0x004117a0
    void AwardCarBonus(int type);                // 0x004114f0
    void InformRaceResult(cLegoRacer* racer);    // 0x00411b10  PS2 0x34d990
    void NotifySecondariesHaveFinished();        // 0x004117f0  PS2 0x34d530
    void TeleportToWorld(int world);             // 0x00411db0  PS2 0x34de50
    int  GetJumpPointScript(int world);          // 0x00411cb0  PS2 0x34dc60
    int  GetStartOfFoyerScript(int world);       // 0x00411a30  PS2 0x34d890
    int  PlayStoryContinuationScript(int script);// 0x004119b0  PS2 0x34d7f0
    void StartLoadedAdventure();                 // 0x00411690  PS2 0x34ce50
    void SaveStoryData();                        // 0x00411740  PS2 0x34d260
    int  SetLoadedStoryData(sStoryData* src);    // 0x00411700  PS2 0x34d060
    void SetNewUnlockedTracks();                 // 0x00411520  PS2 SetNewUnlockedTracks__13cStoryManagerFv
    void ResetStoryData();   // LR2.MAP ResetStoryData__13cStoryManagerFv; unused, return type [inferred]
    int NewStoryWorldAvailable(int world);   // LR2.MAP NewStoryWorldAvailable__13cStoryManagerFi; unused, return type [inferred]
};

// The story-manager singleton @0x00554484 -- the object the award setters above call into.
// Was additionally viewed here as `cGameMgr *gGameMgr` with an invented method
// `NotifyDataChanged` @FUN_00411520; that address is cStoryManager::SetNewUnlockedTracks()
// (status.json by address; LR2.MAP SetNewUnlockedTracks__13cStoryManagerFv). The award
// setters do not "notify that data changed" -- they RECOMPUTE THE UNLOCKED TRACKS.
// g_storyMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

#endif // LR2_STORYCONTROL_H
