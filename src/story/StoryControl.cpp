// Story Control.cpp — award bit-field value classes (cGoldenBrickAwards + cCarUpgradeAwards) plus the
// cStoryManager progression object. PS2 oracle: Story Control.cpp. See include/StoryControl.h.
// Backend: sp5 (whole-.obj; sp5==base codegen-equivalent for this cluster).
//
// CONSOLIDATED 2026-07-11: this file now owns the ENTIRE award .obj. The award methods used to be
// duplicate-reconstructed here AND in src/gamedata/GameData.cpp (verbatim bodies for the same OG
// addresses). PS2 attests cGoldenBrickAwards + cCarUpgradeAwards + cStoryManager all live in Story
// Control.cpp, so they were moved here and removed from GameData.cpp (which keeps only the
// PS2-inlined cGameData save record store). See status.json gamedata_storycontrol_dup_note.

#include "Secondaries.h"   // cSecondaryManager::StartMenu / SetVideoToPlay
#include "StoryControl.h"
#include "FileData.h"
#include "RaceControl.h"   // full cRaceManager for g_raceMgr->QuitRaceToBonus (StoryControl.h forward-decls it)
#include "Foyer.h"   // cFoyerManager @0x0055447c (full type for the calls below)
#include "Hud.h"     // cHUDManager + g_hudManager @0x00554480 (ActivateCheat re-scans upgrade icons)
#include "GoldenBrick.h"  // cGoldenBrick : cGeneralStatic : cObject -- RegisterGoldenBrick reads cObject::m_objName
#include "LegoRacer.h"   // cLegoRacer::m_raceResult (+0x6c; InformRaceResult / DoINeedToPlayTheCredits)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"

// The object and event-list names of the Sandy Bay story scripts and challenges.
String24 SandyStoryScriptNames[7] = {   // 0x0055e568
    String24("intro"), String24("intro2"), String24("intro3"), String24("workmanchallenge"),
    String24("postmanchallenge"), String24("firemanchallenge"), String24("policemanchallenge")
};

#include <string.h>

const int WorldAccess[15] = {   // 0x0052f9d0
    0, 0, 0, 4, 9,
    0, 4, 4, 0, 4,
    8, 0, 4, 16, 3,
};
const char *TeleportVideoNames[5] = {   // 0x0053eb08
    "Game Data\\Movies\\test2.mpg",
    "Game Data\\Movies\\ARCTIC.mpg",
    "Game Data\\Movies\\DINO.mpg",
    "Game Data\\Movies\\MARS.mpg",
    "Game Data\\Movies\\XALAX.mpg"
};

// ===================== cGoldenBrickAwards =====================

// cGoldenBrickAwards::Reset()  (OG FUN_00410c30, 8B)  PS2 0x34bf40
void cGoldenBrickAwards::Reset()
{
    memset(this, 0, sizeof(cGoldenBrickAwards));
}

// cGoldenBrickAwards::HasGoldenBrickRace(int,int) const  (OG FUN_00410d70, 27B)  PS2 0x34c0b0
// The test of one bit with return 1 / return 0 is what gives retail's `movsx eax,al` before the mask.
int cGoldenBrickAwards::HasGoldenBrickRace(int track, int slot) const
{
    if ((m_race >> (slot - 1 + track * 4)) & 1)
        return 1;
    return 0;
}

// cGoldenBrickAwards::HasGoldenBrickHidden(int,int) const  (OG FUN_00410dc0, 29B)  PS2 0x34c0d0
int cGoldenBrickAwards::HasGoldenBrickHidden(int track, int slot) const
{
    if ((m_hidden >> (slot + track * 3)) & 1)
        return 1;
    return 0;
}

// cGoldenBrickAwards::AwardGoldenBrickRace(int,int)  (OG FUN_00410d40, 41B)
void cGoldenBrickAwards::AwardGoldenBrickRace(int track, int slot)
{
    m_race |= 1 << (slot - 1 + track * 4);
    gTheGameManager.m_storyMgr->SetNewUnlockedTracks();
}

// cGoldenBrickAwards::AwardGoldenBrickHidden(int,int)  (OG FUN_00410d90, 44B)
void cGoldenBrickAwards::AwardGoldenBrickHidden(int track, int slot)
{
    m_hidden |= 1 << (slot + track * 3);
    gTheGameManager.m_storyMgr->SetNewUnlockedTracks();
}

// cGoldenBrickAwards::GetNumGoldenBricksRace()  (OG FUN_00410cd0, 49B)  PS2 0x34bf90
int cGoldenBrickAwards::GetNumGoldenBricksRace() const
{
    int c = 0;
    int track = 0;
    do {
        int i = 0;
        do {
            if (HasGoldenBrickRace(track, i + 1))
                c++;
            i = i + 1;
        } while (i < 4);
        track++;
    } while (track < 5);
    return c;
}

// cGoldenBrickAwards::GetNumGoldenBricksHidden()  (OG FUN_00410d10, 45B)  PS2 0x34c020
int cGoldenBrickAwards::GetNumGoldenBricksHidden() const
{
    int c = 0;
    int track = 0;
    do {
        int slot = 0;
        do {
            if (HasGoldenBrickHidden(track, slot))
                c++;
            slot++;
        } while (slot < 3);
        track++;
    } while (track < 5);
    return c;
}

// cGoldenBrickAwards::GetNumGoldenBricks()  (OG FUN_00410cb0, 23B)  PS2 0x34bf50
// Sum keeps the OG call order (0x410d10 Hidden then 0x410cd0 Race).
int cGoldenBrickAwards::GetNumGoldenBricks() const
{
    return GetNumGoldenBricksHidden() + GetNumGoldenBricksRace();
}

// cGoldenBrickAwards::AwardAllRace()  (OG FUN_00410c40, 53B)  (cheat helper; oracle
// `AwardAllRace__18cGoldenBrickAwardsFv` -- SINGULAR, from the ADDRESS-LESS symbol list)
void cGoldenBrickAwards::AwardAllRace()
{
    int track = 0;
    do {
        int slot = 1;
        do {
            if (!HasGoldenBrickRace(track, slot))
                AwardGoldenBrickRace(track, slot);
            slot++;
        } while (slot - 1 < 4);   // OG increments first, then derives old slot via lea eax,[esi-1] for the compare
        track++;
    } while (track < 5);
}

// cGoldenBrickAwards::AwardAllHidden()  (OG FUN_00410c80, 47B)  (cheat helper)
void cGoldenBrickAwards::AwardAllHidden()
{
    int track = 0;
    do {
        int slot = 0;
        do {
            if (!HasGoldenBrickHidden(track, slot))
                AwardGoldenBrickHidden(track, slot);
            slot++;
        } while (slot < 3);
        track++;
    } while (track < 5);
}

// ===================== cCarUpgradeAwards =====================

// cCarUpgradeAwards::GetCarUpgradeFromWorld(int) const  (OG FUN_00410de0, 37B; __stdcall ret 4)  PS2 0x34c0f0
// LEVER: this unused -> __thiscall-unused-this == __stdcall bytes; call sites pass no ecx.
int cCarUpgradeAwards::GetCarUpgradeFromWorld(int world) const
{
    int r = -1;
    switch (world) {
    case 1: r = 0; break;
    case 2: r = 2; break;
    case 3: r = 1; break;
    }
    return r;
}

// PS2 0x0034c150
void cCarUpgradeAwards::Reset()
{
    m_bits = 0;
}

// cCarUpgradeAwards::HasCarUpgrade(int) const  (OG FUN_00410e70, 23B)  PS2 0x34c160
int cCarUpgradeAwards::HasCarUpgrade(int type) const
{
    if ((m_bits >> (type * 5 + 4)) & 1)
        return 1;
    return 0;
}

// cCarUpgradeAwards::HasCarUpgradeForWorld(int) const  (OG FUN_00410eb0, 35B)  PS2 0x34c190
int cCarUpgradeAwards::HasCarUpgradeForWorld(int world) const
{
    int type = GetCarUpgradeFromWorld(world);
    if (type == -1)
        return 0;
    return HasCarUpgrade(type);
}

// cCarUpgradeAwards::GetNumCarBonuses(int) const  (OG FUN_00410f50, 19B)  PS2 0x34c220
// 4-bit count field at bit type*5 of m_bits. The &0xf dodges the movsx floor.
int cCarUpgradeAwards::GetNumCarBonuses(int type) const
{
    return (m_bits >> (type * 5)) & 0xf;
}

static const float UpgradeBonusStep = 0.08f;   // 0x0052fa0c  [inferred]

// cCarUpgradeAwards::GetUpgradeValue(int) const  (OG FUN_00410f70, 0x7c)  PS2 0x34c240
float cCarUpgradeAwards::GetUpgradeValue(int type) const
{
    float v = 0.0f;
    if (HasCarUpgrade(type))
        v = 0.2f;
    return v + (float)GetNumCarBonuses(type) * UpgradeBonusStep;
}

// cCarUpgradeAwards::AwardCarBonus(int)  (OG FUN_00410f10, 50B)
// If the type's 4-bit count field is < 10, bump it by 1 (clear then set the 4-bit field @type*5).
// PC out-of-line body of what PS2 inlines into cStoryManager::AwardCarBonus (0x34cad0).
void cCarUpgradeAwards::AwardCarBonus(int type)
{
    int order = GetNumCarBonuses(type);
    if (order < 10) {
        int sh = type * 5;
        m_bits = (~(0xf << sh) & m_bits) | (((order + 1) & 0xf) << sh);
    }
}

// cCarUpgradeAwards::AwardCarUpgrade(int)  (OG FUN_00410e40, 37B)
void cCarUpgradeAwards::AwardCarUpgrade(int type)
{
    m_bits |= 1 << (type * 5 + 4);
    gTheGameManager.m_storyMgr->SetNewUnlockedTracks();
}

// cCarUpgradeAwards::AwardAll()  (OG FUN_00410e10, 41B)  (cheat helper)
void cCarUpgradeAwards::AwardAll()
{
    int u = 0;
    do {
        AwardCarUpgrade(u);
        int n = 10;
        do {
            AwardCarBonus(u);
            n--;
        } while (n != 0);
        u++;
    } while (u < 3);
}

// cCarUpgradeAwards::AwardCarUpgradeForWorld(int)  (OG FUN_00410e90, 30B) -- map the world to its upgrade
// slot, then award that upgrade.
void cCarUpgradeAwards::AwardCarUpgradeForWorld(int world)
{
    AwardCarUpgrade(GetCarUpgradeFromWorld(world));
}

// cCarUpgradeAwards::GetNumCarUpgrades() const  (OG FUN_00410ee0, 34B) -- count awarded upgrades (3 slots).
int cCarUpgradeAwards::GetNumCarUpgrades() const
{
    int c = 0;
    int u = 0;
    do {
        if (HasCarUpgrade(u))
            c++;
        u++;
    } while (u < 3);
    return c;
}

// ===================== sStoryData accessors =====================
// Leaf accessors on the embedded save-data sub-object. The two setter twins (SetCharacter,
// SetCarCreationData) are out-of-line on PC but inlined into their callers on PS2, so they have no
// standalone PS2 oracle; identity is fixed by their exact field offsets (twins of the Get* getters).

// Everything but the players' names is a number of 4 bytes.
void sStoryData::ConvertFileNumbers()
{
    static_assert(sizeof(sStoryData) == 0x1e34 && offsetof(sStoryData, m_carData) == 0x58, "the saved game holds the structure as it is");
    ConvertFileInts(&m_field0, 2);
    ConvertFileShorts(m_playerNames, sizeof(m_playerNames) / 2);
    ConvertFileInts(m_characters, (sizeof(sStoryData) - offsetof(sStoryData, m_characters)) / 4);
}

// sStoryData::SetDefaultValues()  (OG 0x00410a30, 0x127 bytes)  PS2 0x34bd40
// Initialise a fresh save: valid flag + 0xB00BFACE magic, player count from the session (2 for the
// 2-player start marker, else 1), copy the live player names in, clear the character records, default
// the character ids to 1, zero the lead word of each car-creation slot, then set the story scalars and
// reset the award/lock sub-objects.
void sStoryData::SetDefaultValues()
{
    m_field0 = 1;
    m_magic = 0xb00bface;
    m_numCharacters = (RaceData()->m_mode == 1) ? 2 : 1;
    int i;
    for (i = 0; i < m_numCharacters; i++)
        SetPlayerName(gpGameData->m_names[i], i);
    for (i = 0; i < m_numCharacters; i++) {
        sCharacter character;
        character.head = 0;
        character.face = 0;
        character.torso = 0;
        character.legs = 0;
        m_characters[i] = character;
    }
    for (i = 0; i < m_numCharacters; i++)
        m_characterIds[i] = 1;
    // m_carData walked flat (numCharacters*5 contiguous slots), lead word only.
    for (i = 0; i < m_numCharacters * 5; i++)
        m_carData[0][i].m_lead = 0;
    m_currentWorld = 0;
    m_scriptSel = -1;
    m_scriptState = 1;
    m_targetJumpPoint = 10;
    m_foyerExitPoint = 8;
    m_goldenBricks.Reset();
    m_carUpgrades.Reset();
    m_bossDefeated = 0;
    m_trackLock.LockAll();
    m_carLock.LockAll();
    m_difficultyBias = 0.0f;
}

// sStoryData::SetPlayerName(const sPlayerName&, int)  (OG 0x00410b60, 0x1d bytes)  PS2 0x34beb0
void sStoryData::SetPlayerName(const sPlayerName& name, int idx)
{
    m_playerNames[idx] = name;
}

// sStoryData::SetCharacter(const sCharacter&, int, int)  (OG 0x00410b80, 0x35 bytes)  (PS2-inlined twin)
void sStoryData::SetCharacter(const sCharacter& data, int id, int idx)
{
    m_characters[idx] = data;
    m_characterIds[idx] = id;
}

// sStoryData::SetCarCreationData(const sCarCreationData&, int, int)  (OG 0x00410bc0, 0x2d bytes)  (twin)
void sStoryData::SetCarCreationData(const sCarCreationData& data, int world, int character)
{
    m_carData[world][character] = data;
}

// sStoryData::GetCarCreationData(int,int)  (OG 0x00410bf0, 0x1e bytes)  PS2 0x34bef0
sCarCreationData* sStoryData::GetCarCreationData(int world, int character)
{
    return &m_carData[world][character];
}

// sStoryData::GetCharacter(int,int&)  (OG 0x00410c10, 0x1b bytes)  PS2 0x34bf20
sCharacter* sStoryData::GetCharacter(int idx, int& outId)
{
    outId = m_characterIds[idx];
    return &m_characters[idx];
}

// ===================== cStoryManager =====================

// cStoryManager::SetTargetJumpPoint(int)  (OG 0x00411e90, 0x16 bytes)
void cStoryManager::SetTargetJumpPoint(int jp)
{
    if (jp >= 9 && jp <= 0xc)
        m_current.m_targetJumpPoint = jp;
}

// cStoryManager::HasBossBeenDefeated(int)  (OG 0x00411c80, 0x27 bytes)
int cStoryManager::HasBossBeenDefeated(int world)
{
    if (world == 0)
        return 0;
    if (world == 4)
        return m_current.m_bossDefeated;
    return m_current.m_carUpgrades.HasCarUpgradeForWorld(world);
}

// cStoryManager::AtJumpPointNotTeleporting()  (OG 0x00411e50, 0x3e bytes)
void cStoryManager::AtJumpPointNotTeleporting()
{
    gTheGameManager.m_foyerMgr->FreezePlayers(1);
    m_current.m_scriptState = 3;
    gTheGameManager.m_secondaryMgr->StartMenu(0x2e);
    gTheGameManager.m_npcTextMgr->StartNPCText(0, 0x35, -1.0f, 0);
}

// cStoryManager::GetFoyerTarget(eStoryScript&, int&)  (OG 0x00411d40, 0x60 bytes)
// PS2 twin shape: range test sets outScript, then one outJumpPoint store after it.
void cStoryManager::GetFoyerTarget(int& outScript, int& outJumpPoint)
{
    if (RaceData()->m_world == 0) {
        if (m_current.m_scriptSel >= 1 && m_current.m_scriptSel <= 6)
            outScript = m_current.m_scriptSel;
        else
            outScript = -1;
        outJumpPoint = m_current.m_targetJumpPoint;
    } else {
        outScript = -1;
        outJumpPoint = -1;
    }
}

// cStoryManager::ShouldFireworksBeOn() const  (OG 0x00411760, 0x3b bytes)
int cStoryManager::ShouldFireworksBeOn()
{
    if (RaceData()->m_storyActive == 0)
        return 0;
    if (RaceData()->m_world != 0)
        return 0;
    if (m_current.m_bossDefeated == 0)
        return 0;
    return m_current.m_goldenBricks.GetNumGoldenBricks() >= 0x23;
}

// cStoryManager::NotifyBonusGameWon()  (OG 0x004114a0, 0x4b bytes)
int cStoryManager::NotifyBonusGameWon()
{
    if (RaceData()->m_storyActive == 0)
        return 0;
    int bonus = RaceData()->m_track - 1;
    cTrackLockData* tld = &m_current.m_trackLock;
    if (tld->IsBonusCompleted(RaceData()->m_world, bonus) != 0)
        return 0;
    tld->SetBonusCompleted(RaceData()->m_world, bonus);
    return 1;
}

// cStoryManager::DoINeedToPlayTheCredits()  (OG 0x004117a0, 0x4c bytes)
int cStoryManager::DoINeedToPlayTheCredits()
{
    if (RaceData()->m_storyActive == 0)
        return 0;
    if (RaceData()->m_world != 4)
        return 0;
    if (RaceData()->m_track != 5)
        return 0;
    if (gTheGameManager.m_gameMode != 4)
        return 0;
    if (gTheGameManager.m_raceMgr->m_racer == 0)
        return 0;
    return gTheGameManager.m_raceMgr->m_racer->m_raceResult == 1;
}

// cStoryManager::AwardCarBonus(int)  (OG 0x004114f0, 0x25 bytes) — bump the bonus count (capped at 10).
void cStoryManager::AwardCarBonus(int type)
{
    cCarUpgradeAwards* awards = &m_current.m_carUpgrades;
    if (awards->GetNumCarBonuses(type) < 10)
        awards->AwardCarBonus(type);
}

// cStoryManager::InformRaceResult(cLegoRacer*)  (OG 0x00411b10, 0x163 bytes)  PS2 0x34d990
// Apply a finished race's result to the save. Bonus race (session+0x10==5): world 4 sets the boss flag;
// otherwise award the world's car upgrade (once) + point the jump target at the lowest-threshold
// undefeated world, then unlock the reward car (world 2 -> 0xf, world 4 -> 0x25) and merge into the
// run-time car lock. Normal race: award the race golden brick if new. Finally, on the hub, advance the
// foyer script sel when the finished bonus matches, arming the credits jump on bonus 4.
void cStoryManager::InformRaceResult(cLegoRacer* racer)
{
    if (racer->m_raceResult != 1)
        return;
    if (RaceData()->m_track == 5) {
        if (RaceData()->m_world == 4) {
            m_current.m_bossDefeated = 1;
        } else {
            cCarUpgradeAwards* ca = &m_current.m_carUpgrades;
            if (ca->HasCarUpgradeForWorld(RaceData()->m_world) == 0) {
                ca->AwardCarUpgradeForWorld(RaceData()->m_world);
                int minVal = 999999;
                int minWorld = -1;
                for (int w = 1; w < 5; w++) {
                    if (HasBossBeenDefeated(w) == 0 && WorldAccess[w * 3 + 1] < minVal) {
                        minVal = WorldAccess[w * 3 + 1];
                        minWorld = w;
                    }
                }
                if (minWorld != -1)
                    m_current.m_targetJumpPoint = minWorld + 8;
            }
        }
        // Port: also for world 4. Retail has this inside the "else", so nobody ever got the car of the Rocket Racer.
        int car = -1;
        if (RaceData()->m_world == 2)
            car = 0xf;
        else if (RaceData()->m_world == 4)
            car = 0x25;
        if (car >= 0) {
            m_current.m_carLock.UnlockCar(car);
            gpGameData->m_runtimeCarLock.Merge(m_current.m_carLock);
        }
    } else {
        cGoldenBrickAwards* ga = &m_current.m_goldenBricks;
        if (ga->HasGoldenBrickRace(RaceData()->m_world, RaceData()->m_track) == 0)
            ga->AwardGoldenBrickRace(RaceData()->m_world, RaceData()->m_track);
    }
    if (RaceData()->m_world == 0) {
        int s = m_current.m_scriptSel;
        if (s >= 3 && s <= 6 && RaceData()->m_track == s - 2) {
            m_current.m_scriptSel = s + 1;
            if (RaceData()->m_track == 4)
                m_current.m_targetJumpPoint = 10;
        }
    }
}

// cStoryManager::NotifySecondariesHaveFinished()  (OG 0x004117f0, 0x19d bytes)  PS2 0x34d530
// State machine on m_scriptState(+0x1de8), dispatched by a jump table. States 0/2 just re-arm the
// session (mode 7, credits mode 1). State 1 first commits the live race selections into the current
// save slot (per-character name/character/car-creation), then re-arms. State 3 either advances to the
// end-of-foyer menu (script sel past 6, on the hub) or tears the foyer text down; state 4 fires the
// arrival text; both end by freezing players and clearing the script state.
void cStoryManager::NotifySecondariesHaveFinished()
{
    int i;
    switch (m_current.m_scriptState) {
    case 0:
        m_current.m_scriptState = -1;
        RaceData()->m_gameMode = 7;
        gTheGameManager.m_gameMode = 1;
        gTheGameManager.m_stateStarted = 0;
        break;
    case 1:
        for (i = 0; i < m_current.m_numCharacters; i++) {
            if (RaceData()->m_world == 0) {
                m_current.SetPlayerName(gpGameData->m_names[i], i);
                m_current.SetCharacter(RaceData()->m_players[i].m_character,
                                       RaceData()->m_players[i].m_characterId, i);
            }
            m_current.SetCarCreationData(RaceData()->m_players[i].m_carData, i, RaceData()->m_world);
        }
        m_current.m_scriptState = -1;
        RaceData()->m_gameMode = 7;
        gTheGameManager.m_gameMode = 1;
        gTheGameManager.m_stateStarted = 0;
        break;
    case 2:
        m_current.m_scriptState = -1;
        RaceData()->m_gameMode = 7;
        gTheGameManager.m_gameMode = 1;
        gTheGameManager.m_stateStarted = 0;
        break;
    case 3:
        if (m_current.m_scriptSel > 6 && RaceData()->m_world == 0) {
            m_current.m_scriptState = 4;
            gTheGameManager.m_secondaryMgr->StartMenu(0x2f);
            gTheGameManager.m_npcTextMgr->StartNPCText(0, 0x14f, -1.0f, 0);
            return;
        }
        gTheGameManager.m_npcTextMgr->RemoveNPCText(0);
        gTheGameManager.m_foyerMgr->FreezePlayers(0);
        m_current.m_scriptState = -1;
        break;
    case 4:
        gTheGameManager.m_npcTextMgr->StartNPCText(0, 0x150, 8.0f, 0);
        gTheGameManager.m_foyerMgr->FreezePlayers(0);
        m_current.m_scriptState = -1;
        break;
    }
}

// cStoryManager::SetLoadedStoryData(sStoryData*)  (OG 0x00411700, 0x3f bytes)  PS2 0x34d060
// Accept a freshly-loaded save into the loaded slot: an all-zero header means "no save" (success, 1);
// otherwise the 0xB00BFACE magic (at +0x1e2c) must validate, then flat-copy src into m_loaded.
int cStoryManager::SetLoadedStoryData(sStoryData* src)
{
    if (src->m_field0 == 0)
        return 1;
    if (src->m_magic != 0xb00bface)
        return 0;
    m_loaded = *src;
    if (m_loaded.m_bossDefeated != 0) {         // port: the car for it, which retail forgot
        m_loaded.m_carLock.UnlockCar(0x25);
        gpGameData->m_runtimeCarLock.UnlockCar(0x25);
    }
    return 1;
}

// cStoryManager::SaveStoryData()  (OG 0x00411740, 0x14 bytes)  PS2 0x34d260
// Back up the live slot into the loaded/save slot (flat rep-movsd of the whole 0x1e34-byte sStoryData;
// PS2 does a structured field-by-field copy that the PC toolchain collapses to a POD copy).
void cStoryManager::SaveStoryData()
{
    m_loaded = m_current;
}

// cStoryManager::StartLoadedAdventure()  (OG 0x00411690, 0x62 bytes)  PS2 0x34ce50
// Restore the loaded save into the live slot (flat rep-movsd of the whole 0x1e34-byte sStoryData),
// push each stored player name back into the game-data singleton, then re-enter the world at the
// saved current-world jump point (session mode 7, script state cleared).
void cStoryManager::StartLoadedAdventure()
{
    m_current = m_loaded;
    for (int i = 0; i < m_current.m_numCharacters; i++)
        gpGameData->SetPlayerName(m_current.m_playerNames[i], i);
    RaceData()->m_world = m_current.m_currentWorld;
    RaceData()->m_gameMode = 7;
    m_current.m_scriptState = 0;
}

// cStoryManager::PlayStoryContinuationScript(int)  (OG 0x004119b0, 0x59 bytes)  PS2 0x34d7f0
// Fire a foyer continuation script if the story has progressed far enough. Scripts 1-2 must be exactly
// the next expected step (and advance it); scripts 3-6 only need the step reached. Returns whether it
// ran. (PS2 spells this as a jump-table switch; the analyzer mis-recovered it as an indirect call.)
int cStoryManager::PlayStoryContinuationScript(int script)
{
    if (RaceData()->m_storyActive == 0)
        return 0;
    int result = 0;
    switch (script) {
    case 1:
    case 2:
        if (script == m_current.m_scriptSel) {
            m_current.m_scriptSel = script + 1;
            result = 1;
            gTheGameManager.m_foyerMgr->NotifyScriptHasStarted(script);
        }
        break;
    case 3:
    case 4:
    case 5:
    case 6:
        if (script <= m_current.m_scriptSel) {
            result = 1;
            gTheGameManager.m_foyerMgr->NotifyScriptHasStarted(script);
        }
        break;
    }
    return result;
}

// cStoryManager::GetStartOfFoyerScript(int)  (OG 0x00411a30, 0xe0 bytes)  PS2 0x34d890
// Choose the foyer entry script for a world. Inactive session or busy foyer (+0xe4) -> -1. If the
// world's boss is beaten: 0xd while the reward (world 4: <35 golden bricks / others: +0x1e00 flag
// clear) is still pending, else -1. If not beaten and unvisited: world 0 -> 0 (and arm +0x1de4), other
// worlds -> 0xc. Every non-early path marks the world visited before returning.
int cStoryManager::GetStartOfFoyerScript(int world)
{
    if (RaceData()->m_storyActive == 0)
        return -1;
    if (gTheGameManager.m_foyerMgr->m_committed != 0)
        return -1;
    int result = -1;
    if (HasBossBeenDefeated(world) != 0) {
        if (world != 4) {
            if (m_current.m_bossDefeated == 0)
                result = 0xd;
        } else if (m_current.m_goldenBricks.GetNumGoldenBricks() < 0x23) {
            result = 0xd;
        }
    } else if (m_current.m_trackLock.HasWorldBeenVisited(world) == 0) {
        if (world == 0) {
            result = 0;
            m_current.m_scriptSel = 1;
        } else {
            result = 0xc;
        }
    }
    m_current.m_trackLock.SetWorldVisited(world);
    return result;
}

// cStoryManager::GetJumpPointScript(int)  (OG 0x00411cb0, 0x86 bytes)  PS2 0x34dc60
// Gate the jump-point script by progression: not enough race bricks -> 9, not enough total bricks ->
// 10, not enough car upgrades -> 11; otherwise 7 if the world was already visited else 8. Thresholds
// come from the per-world WorldAccess table (3 ints/world). PS2 inlines the brick/upgrade counts; PC
// calls the out-of-line award getters.
int cStoryManager::GetJumpPointScript(int world)
{
    cGoldenBrickAwards* g = &m_current.m_goldenBricks;
    if (g->GetNumGoldenBricksRace() < WorldAccess[world * 3 + 0])
        return 9;
    if (g->GetNumGoldenBricks() < WorldAccess[world * 3 + 1])
        return 10;
    if (m_current.m_carUpgrades.GetNumCarUpgrades() < WorldAccess[world * 3 + 2])
        return 11;
    return m_current.m_trackLock.HasWorldBeenVisited(world) ? 7 : 8;
}

// cStoryManager::TeleportToWorld(int)  (OG 0x00411db0, 0x9c bytes)  PS2 0x34de50
// Set the session's target world (+0xc) and m_currentWorld(+0x1de0). World 0 = go to hub: script
// state -1, session mode 7. Otherwise queue the per-world intro video, then pick script state 2 if the
// world was already visited, else 1. g_quitState.a/g_quitState.b(/2) are reset each time.
void cStoryManager::TeleportToWorld(int world)
{
    RaceData()->m_world = world;
    m_current.m_currentWorld = world;
    if (world != 0) {
        gTheGameManager.m_gameMode = 2;
        gTheGameManager.m_stateStarted = 0;
        gTheGameManager.m_secondaryMgr->SetVideoToPlay(TeleportVideoNames[world]);
        if (m_current.m_trackLock.HasWorldBeenVisited(world) != 0)
            m_current.m_scriptState = 2;
        else
            m_current.m_scriptState = 1;
        return;
    }
    m_current.m_scriptState = -1;
    RaceData()->m_gameMode = 7;
    gTheGameManager.m_gameMode = 2;
    gTheGameManager.m_stateStarted = 0;
    gTheGameManager.m_pendingWorld = 0;
}

// cStoryManager::cStoryManager()  (OG 0x00410fc0, 0x120)  PS2 __ct__13cStoryManagerFv 0x34c2c0.
// The members (two sStoryData: sPlayerName[2], sCharacterInfo[2], the 2x5 brick wrappers, the award and
// lock members) are built by their own ctors; the body is the PS2's: clear the 3 brick slots, then the
// lead word of both story-data copies.
cStoryManager::cStoryManager()
{
    for (int i = 0; i < 3; i++)
        m_registeredBricks[i] = 0;
    m_current.m_field0 = 0;
    m_loaded.m_field0 = 0;
}

// Empty (LR2.MAP); the linker folded them into 0x00479030.
cStoryManager::~cStoryManager()
{
}
void cStoryManager::Initialise()
{
}
void cStoryManager::ShutDown()
{
}

// cStoryManager::StartAdventure()  (OG 0x004110e0, 0x24 bytes)  PS2 0x34ce00
void cStoryManager::StartAdventure()
{
    m_current.SetDefaultValues();
    cTrackLockData* lock = &m_current.m_trackLock;
    lock->UnlockWorld(0);
    lock->UnlockTrack(0, 1);
}

// cStoryManager::StartAdventureWrapper0411670()  (OG 0x00411670, 0x12 bytes) -- run StartAdventure(),
// then clear the world slot at gpRaceData+0xc. THE NAME IS A REPO-LOCAL PLACEHOLDER (see the decl in
// StoryControl.h); ps2_name is left EMPTY on the row rather than invented.
//
// SHAPES PINNED FROM THE LISTING (18 bytes, no branch, no frame):
//  (1) `e8 6b fa ff ff` -> 0x004110e0 with **ecx NEVER RELOADED**, so it is a same-`this` __thiscall
//      forward -- an unqualified `StartAdventure();`, not a call on some other object.
//  (2) `a1 c0 e3 53 00` + `c7 40 0c 00 00 00 00` is the `char *` global read once and stored through:
//      exactly what the typed RaceData()->m_world store emits (one global load, one store).
void cStoryManager::StartAdventureWrapper0411670()
{
    StartAdventure();
    RaceData()->m_world = 0;
}

// cStoryManager::SetStoryRaceDifficulty()  (OG 0x00411110, 0x94 bytes)  PS2 0x34c500
// Difficulty = unlockOrder*0.14 + 0.3 (0.15 on the very first bonus), plus a per-story bias field
// (+0x1e28), minus 0.2 on world 2 bonus 5; clamped to [0.03, 1.0] and stored to gpRaceData+0x20.
void cStoryManager::SetStoryRaceDifficulty()
{
    cTrackLockData* lock = &m_current.m_trackLock;
    int order = lock->GetWorldUnlockOrder(RaceData()->m_world);
    float f = (float)order * 0.14f + 0.3f;
    if (order == 0 && RaceData()->m_track == 1)
        f = 0.15f;
    f += m_current.m_difficultyBias;
    if (RaceData()->m_world == 2 && RaceData()->m_track == 5)
        f -= 0.2f;
    if (f > 1.0f)
        RaceData()->m_difficulty = 1.0f;
    else if (f < 0.03f)
        RaceData()->m_difficulty = 0.03f;
    else
        RaceData()->m_difficulty = f;
}

// cStoryManager::IsBonusVortexActive(const cBonusVortex*) const  (OG 0x004112b0, 0x120 bytes)  PS2 0x34c790
// Returns -2 (inactive), -1 (unlocked but no order), the bonus id, or 0/1 (order vs bonus id). Works on a
// stack copy of the embedded lock data; mode 7 additionally consults the foyer manager state.
int cStoryManager::IsBonusVortexActive(const cBonusVortex* v)
{
    if (RaceData()->m_storyActive == 0)
        return -2;
    int bonusId = v->m_bonusId;
    cTrackLockData stackLock = m_current.m_trackLock;
    int order = -1;
    int u0 = stackLock.IsBonusUnlocked(RaceData()->m_world, 0);
    int u1 = stackLock.IsBonusUnlocked(RaceData()->m_world, 1);
    if (u0 != 0 || u1 != 0)
        order = stackLock.GetBonusUnlockOrder(RaceData()->m_world);
    int active = 0;
    int viaBonus = 0;
    int mode = RaceData()->m_gameMode;
    if (mode == 6) {
        active = 1;
    } else if (mode == 7) {
        int track = RaceData()->m_world;
        if (track == 0)
            active = 1;
        int fld = (gTheGameManager.m_foyerMgr->m_state == 9)
                    ? gTheGameManager.m_foyerMgr->m_pending
                    : gTheGameManager.m_foyerMgr->m_committed;
        if (fld != 0) {
            active = 1;
        } else if (!active && m_current.m_trackLock.IsBonusUnlocked(track, bonusId)) {
            active = 1;
            viaBonus = 1;
        }
    }
    int result = -2;
    if (active) {
        if (order == -1)
            result = -1;
        else if (viaBonus)
            result = bonusId;
        else
            result = order != bonusId;
    }
    return result;
}

// cStoryManager::BonusVortexActivated(const cBonusVortex*)  (OG 0x004113e0, 0xb4 bytes)  PS2 0x34c950
// Unlock the vortex's bonus (once), merge into the run-time lock data, then hand off to the foyer or
// race manager depending on the current session mode.
void cStoryManager::BonusVortexActivated(const cBonusVortex* v)
{
    int bonus = (v->m_slotFlag == 1);
    cTrackLockData* lock = &m_current.m_trackLock;
    if (lock->IsBonusUnlocked(RaceData()->m_world, bonus) == 0) {
        lock->UnlockBonus(RaceData()->m_world, bonus, v->m_bonusId);
        gpGameData->m_runtimeTrackLock.Merge(*lock);
        gpGameData->m_runtimeTrackLock.UnlockAllTracksForUnlockedWorlds(1, 0);
    }
    if (RaceData()->m_gameMode == 7) {
        if (gTheGameManager.m_foyerMgr->m_state == 1)
            gTheGameManager.m_foyerMgr->GoToBonus(bonus, v->m_bonusId);
    } else if (RaceData()->m_gameMode == 6) {
        gTheGameManager.m_raceMgr->QuitRaceToBonus(bonus);
    }
}

// cStoryManager::RegisterGoldenBrick(cGoldenBrick*)  (OG 0x004111b0, 0x72 bytes)  PS2 0x34c600
// Register a brick into the +0x3c68[3] slot named by its trailing name digit ('1'-'3'), unless the
// matching hidden golden-brick is already awarded. Returns whether it was newly registered.
int cStoryManager::RegisterGoldenBrick(cGoldenBrick* brick)
{
    if (RaceData()->m_storyActive == 0)
        return 0;
    char* p = brick->m_objName.d;   // the brick name lives in the cObject base (cObject::m_objName @+0x10)
    while (*p)
        p++;
    char c = p[-1];
    int slot = -1;   // PS2 twin: -1 unless the last character is a brick digit
    if (c >= '1' && c < '4')
        slot = c - '1';
    if (slot < 0)
        return 0;
    int has = m_current.m_goldenBricks.HasGoldenBrickHidden(RaceData()->m_world, slot);
    if (has == 0)
        m_registeredBricks[slot] = brick;
    return has == 0;
}

// cStoryManager::UnregisterGoldenBrick(cGoldenBrick*)  (OG 0x00411230, 0x2a bytes)  PS2 0x34c6c0
void cStoryManager::UnregisterGoldenBrick(cGoldenBrick* brick)
{
    int i = 0;
    do {
        if (m_registeredBricks[i] == brick) {
            m_registeredBricks[i] = 0;
            return;
        }
        i++;
    } while (i < 3);
}

// cStoryManager::GoldenBrickCollected(cGoldenBrick*)  (OG 0x00411260, 0x43 bytes)  PS2 0x34c700
// Find the registered brick, award its hidden golden-brick, then notify the brick object.
void cStoryManager::GoldenBrickCollected(cGoldenBrick* brick)
{
    int i = 0;
    do {
        if (m_registeredBricks[i] == brick)
            break;
        i++;
    } while (i < 3);
    if (i < 3) {
        m_current.m_goldenBricks.AwardGoldenBrickHidden(RaceData()->m_world, i);
        brick->GoldenBrickCollected();
    }
}

// cStoryManager::ActivateCheat(int)  (OG 0x00411eb0, 0x1e7; PS2 ActivateCheat__13cStoryManagerFi
// 0x34dfc0) -- body-confirmed. Apply one story-layer cheat; returns non-zero when the story layer has
// consumed it (cLegoCheatDetector then does not apply it itself), zero for an unrecognised code.
//
// The cheat codes select a SET of independent award actions, so the switch only raises flags and the
// actions run afterwards in a fixed order. Cheat 0 is "everything". An unknown code clears `result` and raises
// no flag, as in the PS2 twin.
//
// One flag drives TWO blocks: `worlds` guards both the per-world unlock loop and AwardAllRace, exactly as
// the twin does (its iVar12 is tested twice). Cheats 5-8 instead select a world index and award race bricks
// up to that world's threshold in WorldAccess[idx*3 + 1].
int cStoryManager::ActivateCheat(int cheat)
{
    int result = 1;
    int bonuses = 0;
    int cars = 0;
    int worlds = 0;
    int hidden = 0;
    int upgrades = 0;
    int adventure = 0;
    int tracks = 0;
    int worldIdx = -1;

    switch (cheat) {
    case 0:
        bonuses = 1;
        cars = 1;
        worlds = 1;
        hidden = 1;
        upgrades = 1;
        adventure = 1;
        tracks = 1;
        break;
    case 1:
        worlds = 1;
        upgrades = 1;
        tracks = 1;
        break;
    case 2:
        bonuses = 1;
        break;
    case 3:
        upgrades = 1;
        break;
    case 4:
        hidden = 1;
        break;
    case 5:
    case 6:
    case 7:
    case 8:
        worldIdx = cheat - 4;
        if (worldIdx == 4)
            upgrades = 1;
        tracks = 1;
        break;
    default:
        result = 0;
        break;
    }

    if (worlds) {
        for (int w = 0; w < 5; w++) {
            if (!m_current.m_trackLock.IsWorldUnlocked(w))
                m_current.m_trackLock.UnlockWorld(w);
        }
    }
    if (bonuses) {
        m_current.m_trackLock.UnlockAllBonuses();
        gpGameData->m_runtimeTrackLock.Merge(m_current.m_trackLock);
    }
    if (cars) {
        m_current.m_carLock.UnlockAll();
        gpGameData->m_runtimeCarLock.Merge(m_current.m_carLock);        // port: as the tracks, else "Choose Car" does not know
    }
    if (worlds)
        m_current.m_goldenBricks.AwardAllRace();
    if (hidden) {
        m_current.m_goldenBricks.AwardAllHidden();
        for (int g = 0; g < 3; g++) {
            cGoldenBrick *brick = m_registeredBricks[g];
            if (brick != 0 && brick->m_state != 0)
                brick->GoldenBrickCollected();
        }
    }
    if (upgrades) {
        m_current.m_carUpgrades.AwardAll();
        if (gTheGameManager.m_hudMgr != 0)
            gTheGameManager.m_hudMgr->NotifyBonusHasBeenAwarded();
    }
    if (adventure)
        m_current.m_bossDefeated = 1;
    if (tracks) {
        for (int s = 1; s < 5; s++)
            m_current.m_goldenBricks.AwardGoldenBrickRace(0, s);
        m_current.m_scriptSel = 7;
    }
    if (worldIdx != -1) {
        for (int t = 1; t < 4; t++) {
            for (int s = 1; s < 5; s++) {
                if (m_current.m_goldenBricks.GetNumGoldenBricks() < WorldAccess[worldIdx * 3 + 1])
                    m_current.m_goldenBricks.AwardGoldenBrickRace(t, s);
            }
        }
    }
    return result;
}

// cStoryManager::SetNewUnlockedTracks()  (OG 0x00411520, 0x14c; PS2 SetNewUnlockedTracks__13cStoryManagerFv
// 0x0034cb30) -- recompute story progress (story games only). A world opens once the race-brick, total-brick
// and car-upgrade counts reach its WorldAccess row. Inside an open world, track 1 is free; in world 0 each
// later track needs the previous track's race golden brick (world 0 has no fifth track); in the other worlds
// tracks 2-4 are free and track 5 needs the race golden brick of all four. The result is merged into the
// game data's runtime track lock, which then opens the tracks of every unlocked world.
void cStoryManager::SetNewUnlockedTracks()
{
    if (RaceData()->m_storyActive == 0)
        return;
    int raceBricks = m_current.m_goldenBricks.GetNumGoldenBricksRace();
    int bricks = m_current.m_goldenBricks.GetNumGoldenBricks();
    int upgrades = m_current.m_carUpgrades.GetNumCarUpgrades();
    for (int world = 0; world < 5; world++) {
        if (!m_current.m_trackLock.IsWorldUnlocked(world) && raceBricks >= WorldAccess[world * 3]
            && bricks >= WorldAccess[world * 3 + 1] && upgrades >= WorldAccess[world * 3 + 2])
            m_current.m_trackLock.UnlockWorld(world);
        for (int track = 1; track <= 5; track++) {
            if (world == 0 && track == 5)
                continue;
            if (m_current.m_trackLock.IsTrackUnlocked(world, track) || !m_current.m_trackLock.IsWorldUnlocked(world))
                continue;
            if (world == 0) {
                if (track != 1 && !m_current.m_goldenBricks.HasGoldenBrickRace(world, track - 1))
                    continue;
            } else if (track >= 5) {
                int all = 1;
                for (int race = 1; race < 5; race++)
                    if (!m_current.m_goldenBricks.HasGoldenBrickRace(world, race))
                        all = 0;
                if (!all)
                    continue;
            }
            m_current.m_trackLock.UnlockTrack(world, track);
        }
    }
    gpGameData->m_runtimeTrackLock.Merge(m_current.m_trackLock);
    gpGameData->m_runtimeTrackLock.UnlockAllTracksForUnlockedWorlds(1, 0);
}
