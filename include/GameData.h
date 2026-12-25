#ifndef LR2_GAMEDATA_H
#define LR2_GAMEDATA_H
#include "LayoutCheck.h"

// Game Data.cpp — the top-level game-data singleton (PS2 sGameData). Holds the live player-name list
// mirrored on adventure start. Home per LR2.MAP owner: SetPlayerName__9sGameDataFRC11sPlayerNamei lives
// in Game Data.cpp (src/gamedata/GameData.cpp when reconstructed). Relocated here from StoryControl.h on
// 2026-07-21 (hygiene audit) so the canonical home matches the oracle owner .cpp; Story Control.cpp and
// Game Control.cpp include this header (StoryControl.h re-exports it for existing includers).

#include "CharacterInfo.h"
#include "RaceData.h"   // sCarCreationData (the saved-car bank records)
#include "PlayerName.h"   // sPlayerName -- m_names[] is a by-value member array now
#include "LegoControllerMappings.h"   // sLegoControllerMappings -- m_mappings[2] is by value

// A 20-byte player-name buffer as stored in the sGameData table (POD view; the real sPlayerName has ctors).
// The object @0x679b74 notified on each SetPlayerName. It was modelled here as a local `sGDNameSink` view
// with a method called "SetName"; BOTH names were wrong. It is the cLegoSpecialCharManager singleton and the
// method is cLegoSpecialCharManager::SetPlayerName -- registering a player name IS registering a special-char
// replacement string. Corrected 2026-07-31 against LR2.MAP; canonical declaration lives in SpecialChars.h.
#include "LegoSpecialChars.h"   // cLegoSpecialCharManager (registered as gOverlayManager.specialMgr)

#include "CarLockData.h"   // cTrackLockData + cCarLockData (Game Data.cpp; no includes of its own)

// cBestTimes (PS2 Game Data.cpp) — the best-lap/best-bonus record table, embedded at gpGameData+0x244
// (reached there by cHUD::SetRecordText). Three 25-slot arrays of 24-byte sBestTime records: lap[world*5+track-1]
// @+0, an unread block @+0x258, then bonus[world*2+bonus] @+0x4b0 (layout below). The method bodies live in src/gamedata/CarLockData.cpp
// (Game Data.cpp @0x40b000 cluster); this is the shared spine so cHUD::SetRecordText and CarLockData.cpp use
// one type (promoted here 2026-08-04, collapsing the two former TU-local copies).
//
// sBestTime layout: a best-time record holds WHO set it (widechar name) then the time. The name/time split
// is evidence from cHUD::SetRecordText -- it feeds &rec to the WIDECHAR SetText (the holder name) and
// rec.time (@+0x14) to cTimerText. cBestTimes uses sBestTime only opaquely (fixed 0x18 stride), so the
// field split is byte-neutral for its methods.
struct sBestTime {
    sPlayerName holderName;          // +0x00  who set the record (widechar, 20 bytes)
    float       time;                // +0x14  the recorded time; -1 = no record yet
    // Default ctor (2026-12-20): PC 0x004071a0 (PC-only out-of-line copy, Game Control.cpp) = sPlayerName()
    // on +0 then time = -1.0f (0xbf800000); PS2 cBestTimes::cBestTimes() 0x2b5d70 inlines exactly that per
    // element (jal sPlayerName::sPlayerName, lui 0xbf80 / sw +0x14).
    sBestTime() : time(-1.0f) {}
    // Record ctor [inferred form]: the two record writers (RaceControl / BonusGamesCommon) build a record
    // from a player name and a time WITHOUT running the default ctor (no sPlayerName() call on either
    // platform) -- a name copy (20-byte struct copy) then the time.
    sBestTime(const sPlayerName &name, float t) : holderName(name), time(t) {}
};                                   // 0x18 bytes

// cBestTimes: THREE 25-record arrays (0x708 bytes, +0x244..+0x94c in sGameData). PS2 cBestTimes::cBestTimes()
// 0x2b5d70 runs three element loops of 0x258 bytes each (+0, +0x258, +0x4b0 .. +0x708); PC cGameManager ctor
// 0x00406fa0 constructs the same three blocks of 25 (one inline loop, two vector-ctor-iterator calls over
// 0x004071a0). 25 = 5 worlds x 5 tracks (lap[world*5+track-1]). The ctor is implicit (no out-of-line PC copy).
struct cBestTimes {
    sBestTime lap[25];        // +0x000
    sBestTime times258[25];   // +0x258  no reader found yet [name inferred]
    sBestTime bonus[25];      // +0x4b0  bonus[world*2+bonus]

    void       SetBestLapTime(int world, int track, const sBestTime &t);   // 0x0040af60  PS2 0x325050
    void       SetBestBonusTime(int world, int bonus, const sBestTime &t); // 0x0040af90  PS2 0x3250b0
    sBestTime *GetBestLapTime(int world, int track);                       // 0x0040afc0  PS2 0x325110
    sBestTime *GetBestBonusTime(int world, int bonus);                     // 0x0040afe0  PS2 0x325140
    sBestTime *GetBestRaceTime(int, int);                               // LR2.MAP, unused; return type [inferred]
    void SetBestRaceTime(int, int, const sBestTime &);                  // LR2.MAP, unused; return type [inferred]
};

struct sGameData {
    float   m_version;     // +0x00  cApplication::GetVersionNumber() (cGameManager::InitialiseGameData)
    sPlayerName m_names[2];   // +0x04  player-name buffers (stride 0x14). TWO, not 8: every user loops
                           //        i < 2 (LegoSpecialChars) / m_numCharacters <= 2 (Story Control.cpp),
                           //        and the laps table below starts right after them.
    // +0x2c  per-track lap counts, [world][track-1] (track is 1-based, as in cBestTimes::lap). Reached by
    // cNetworkControl::GetMyDataFromGameManager (PC 0x494b20 `((world+2)*5 + track)*4` == 0x2c +
    // world*0x14 + (track-1)*4; PS2 0x305980 the same +0x28 + world*0x14 + track*4). World count 5 is
    // TODO: bounded by the sound settings at +0x98; PS2 DefaultNumberOfLapsPerTrack (0x37d690, 16 ints,
    // Secondaries.cpp) is the likely default source but its copy into here is not yet located.
    int     m_laps[5][5];  // +0x2c
    int     m_option90;            // +0x90  default 1 [meaning unidentified]
    int     m_option94;            // +0x94  default 1 [meaning unidentified]
    float   m_soundSetting98;      // +0x98  sound setting -> sound-system slot 26 (Secondaries.cpp); options dial 1
    float   m_soundSetting9c;      // +0x9c  sound setting -> sound-system slot 8; options dial 2
    int     m_soundQuality;        // +0xa0  (Secondaries.cpp)
    // ADDITIVE 27.11.2026 (Story Control.cpp raw cleanup): the run-time (merged / unlocked-worlds) lock
    // data. cStoryManager merges its save-slot copies into these (BonusVortexActivated / ActivateCheat
    // cTrackLockData::Merge on +0x220, InformRaceResult cCarLockData::Merge on +0x240). The gap below is
    // not touched by Story Control.cpp; cBestTimes follows at +0x244 (still reached by offset elsewhere).
    // +0xa4..+0xb0 option values the Menu.cpp option pages hand to their widgets. Names [inferred]/TODO.
    int            m_iA4;                  // +0xa4  on/off option (CreateMenu case 0x0c)
    int            m_playerFlagA8[2];      // +0xa8  per-player on/off option
    int            m_language;             // +0xb0  [inferred] picks cHUDPositions' file (0 Danish, 1 Dutch, 4 French,
                                           //        5 German, 6 Italian, 7 Spanish, 8 Swedish; 0x0042da00); the
                                           //        Menu.cpp option page matches it against its NTSC/PAL table
    // +0xb4  per-player controller bindings (stride 0xac). cGameManager's ctor constructs exactly two at
    //        this+0x1e4 (= +0x130 sGameData + 0xb4); cTextBox::CheckForButtonString / Menu read
    //        gpGameData + player*0xac + 0xb4. Name [inferred].
    sLegoControllerMappings m_mappings[2]; // +0xb4
    int            m_numRacersSetting;     // +0x20c options slider 1; <=2 -> 4 cars, <=4 -> 6, else 8 (GetNumberOfRacersForANormalRace)
    int            m_i210;                 // +0x210 options slider 2 [meaning TODO]
    int            m_i214;                 // +0x214 options slider 3 [meaning TODO]
    int            m_i218;                 // +0x218 cGameManager::LoadTrack/LoadFoyer store cRenderer vtable slot 97's result here [meaning TODO]
    int            _unk21c;                // +0x21c
    cTrackLockData m_runtimeTrackLock;     // +0x220 (0x20 bytes)
    cCarLockData   m_runtimeCarLock;       // +0x240 (4 bytes)
    cBestTimes     m_bestTimes;            // +0x244 (0x708 bytes; cHUD::SetRecordText)
    // +0x94c  the saved-car (garage) bank: 8 sCarCreationData records per world, 5 worlds (0x17a0 per world,
    //        0x2f4 per record; exactly fills +0x94c..+0x7f6c). PS2 LoadPreBuiltCars 0x26d890 walks it with
    //        the 0xbd-int record stride; PC LoadPreBuiltCars/SaveCarToGarage by world*0x17a0. Name [inferred].
    sCarCreationData m_savedCars[5][8];
    sCharacterInfo m_characters[2];       // +0x7f6c
    // +0x7f8c.. the front-end's remembered selections (Menu.cpp CreateMenu / SelectMenuItem). Names [inferred].
    int            m_curMiniFig[2];       // +0x7f8c per-player selected minifig (cMiniFigSelect::SetCurrMiniFig)
    int            m_curCar[2];           // +0x7f94 per-player selected car (cCarSelect::SetCurrCar)
    int            m_lastWorld;           // +0x7f9c world picked in the world menu (stored with gpRaceData->m_world)
    int            m_lastTrack[5];        // +0x7fa0 last track picked, indexed by world; all 1 at first
    unsigned int   m_marker;              // +0x7fb4 0xf00cf00c, the end of the block [inferred name]
    int            m_checkSum;            // +0x7fb8 of everything before it (CopyDataToSaveToBuffer 0x00428540) [inferred name]
    void ConvertFileNumbers();            // between the saved game's byte order and this computer's, in place, both ways
    void SetPlayerName(const sPlayerName& name, int i);   // 0x0040ad30  store name[i] + notify the sink
};
// NAME IS ORACLE-ATTESTED (resolved 2026-07-30, closing a documented dead end -- the kickoff had this
// address flagged "do not guess a canonical name here"). LR2.MAP .sdata carries
//     003A16E4  4 bytes  gpGameData  (Game Control.cpp)
//     003A16E8  4 bytes  gpRaceData  (Game Control.cpp)
// -- two adjacent 4-byte pointers from one owner TU. On PC, src/menu/Menu.cpp reaches 0x0053e3bc and calls
// sGameData::SetPlayerName (0x0040ad30) on the object it points at, which pins 0x0053e3bc = gpGameData;
// 0x0053e3c0 is then the adjacent slot, i.e. gpRaceData, exactly as on PS2. Corroborated by
// cSecondaryManager::SetRaceData() existing in both LR2.MAP and our Secondaries.cpp -- the same TU that
// reads 0x0053e3c0. Formerly `g_gameData`, plus per-TU aliases `g_lockDataOwner` (StoryControl.h) and
// `g_serverNamePrefix` (NetworkControl.h), both collapsed onto this one symbol.
LR2_CHECK(offsetof(sGameData, m_mappings) == 0xb4);
LR2_CHECK(sizeof(sGameData) == 0x7fbc);
LR2_CHECK(offsetof(sGameData, m_savedCars) == 0x94c);
LR2_CHECK(offsetof(sGameData, m_runtimeTrackLock) == 0x220);
extern sGameData* gpGameData;   // 0x0053e3bc  [name attested: LR2.MAP .sdata, Game Control.cpp]

// --- cGameManager::InitialiseInitRaceData (0x0040ac30) support ---------------------------------
// The per-player session/race table. Same global every other TU sees; per the established practice
// (documented in DemoMode.h) each TU declares its own `char*` view of it rather than one header
// owning it -- the LR2.MAP data listing for Game Data.cpp does NOT contain it, so there is no oracle
// evidence for a canonical home. 8 records of stride 0x344; the race-data sub-record is at +0x4c.
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

struct sFileName;               // FileName.h -- only passed by const-ref here, so incomplete suffices
struct sBrickCreationWrapper;   // opaque -- the LoadInCarCreationData sink embedded at record +0x20


// Per-player default car-creation file paths, indexed by player slot ("Game Data\\Car Builder\\...").
#include "WheelData.h"   // WheelData @0x00570e08 -- every player starts on the first record



#endif // LR2_GAMEDATA_H
