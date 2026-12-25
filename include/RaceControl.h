// Race Control.cpp — cRaceManager. PS2 twin Race Control.cpp / cRaceManager. Anchored by GetObjectSize = `mov eax,0x7c; ret` (unique @0x0040ba00,
// single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef RACECONTROL_H
#define RACECONTROL_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)

// cObject-derived game object (name "Race Manager" @0x53e84c, ctor 0x0040b9c0 = cRaceManager(sInitRaceManager*),
// vtable 0x0052f740, size 0x7c). ??_G scalar-deleting-dtor 0x0040ba10; real ~cRaceManager 0x0040ba30.
// (2026-12-02: the cRaceSubObject placeholder view of the +0x6c child is retired -- it is the real
// cStartOfRace (RaceStart.h), a cObject subclass; slot 0/4/7 are reached via delete / InitialiseObject / ShutDownObject.)
#include "RaceStart.h"    // cStartOfRace (+0x6c) -> cStartLightsManager (+0x60)
#include "CheckPoint.h"   // cCheckPointSupervisor (+0x64)

// cCinematicDirector (cross-class externs; declared-only, addresses masked as relocs).
#include "CinematicDirector.h"   // cCinematicDirector spine (Instance/SetViewportState)
// A named view of the head of the race-data block. The block itself is `gpRaceData` @0x0053e3c0
// (ORACLE-ATTESTED: LR2.MAP .sdata 003A16E8, Game Control.cpp -- full derivation in include/GameData.h).
// This header used to declare its own `cRaceContext *g_raceContext` for that address, a second symbol on it;
// the view TYPE is kept -- it is the only place these fields are named -- and reached by cast
// (alias collapse 2026-07-30). `mode` at +0 is the same word CinematicGameInterface reads as
// "[0] == 1 -> split-screen" and ReverbArea used to test via a raw `*(int *)(*(char **)0x0053e3c0) != 1`
// (those raw-VA dereferences were converted to gpRaceData in iter 17).
// numRacers (+0x18) added 27.11.2026 (additive): the racer count cRaceManager::StopRacersAndWeapons and
// cFoyerManager::FreezePlayers loop over (WeaponShockwave.h: "count @+0x18, car array @+0x28").
// (cRaceContext retired 03.12.2026: gpRaceData is the typed sRaceData -- include/RaceData.h.)
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
// g_quitState: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// Sound + story cross-class externs (declared-only; addresses masked as relocs).
#include "SoundInterface.h"   // cSoundInterface (GetSoundSystem; FlushCache slot 20)
// cStoryManager + cGoldenBrickAwards live in Story Control.cpp; use the owner header (was thin dup copies
// here). StoryControl.h forward-declares cRaceManager, so this include does not re-enter RaceControl.h.
#include "StoryControl.h"    // cStoryManager (DoINeedToPlayTheCredits/HasBossBeenDefeated) + cGoldenBrickAwards
// 0x0047f990 was ALSO declared here as a free __cdecl `GetEventList` -- a SECOND mangled symbol
// (?GetEventList@@YAPAXPBD@Z) for a function this tree already DEFINES as the attested static
// cEventList::GetEventList (src/events/ScriptedEventList.cpp). It sat unresolved for nothing.
// Collapsed 2026-07-31.
#include "EventList.h"   // cEventList::GetEventList (0x0047f990) -- the canonical spelling

// Real cObject subclass since 2026-12-02 (was a flat view). Field names [inferred] from use.
struct sInitRaceManager : sInitCObject {
    sInitRaceManager(const sInitCObject &base) : sInitCObject(base) {}
};

struct cRaceManager : cObject {
    int             m_state;           // +0x58  race phase (EndRace 10; RestartRace 0/0xc credits; QuitRace
                                       //   tests 8; DemoMode tests 3 = racing; LegoRacer tests < 2)
    float           m_elapsedTime;      // +0x5c [inferred] race-manager phase timer (UpdateObject PC/PAL)
    int             m_restartArg;      // +0x60  RestartRace(arg); cStartOfRace::RestartTimersAndObjects
                                       //   resets the frame timer to it
    cCheckPointSupervisor *m_checkPoints;  // +0x64 (EndRace resets it; AI/HUD read its racer records)
    cObject        *m_aiSupervisor;    // +0x68 [inferred], selected in cGameManager::LoadTrack
    cStartOfRace   *m_startOfRace;     // +0x6c  built by InitialiseObject
    cLegoRacer     *m_racer;           // +0x70  the race's (human) racer whose result decides the credits
                                       //   (DoINeedToPlayTheCredits reads m_racer->m_raceResult) [inferred]
    cEventList     *m_eventList;        // +0x74 [inferred] event-list pointer (UpdateObject PC/PAL)
    int             m_bossRace;        // +0x78  non-zero: boss race (GetEndOfRaceScript picks boss_win/lose)

    cRaceManager(sInitRaceManager *init);    // 0x0040b9c0 (PAL 0x002ab310)
    virtual ~cRaceManager();                // 0x0040ba30 (??_G 0x0040ba10 is compiler-emitted)
    virtual int GetObjectSize() { return 0x7c; }   // 0x0040ba00 (PS2 cRaceManager::GetObjectSize) -- return 0x7c
    virtual void InitialiseObject();                // 0x0040ba40 (vtable slot 4) — build the cStartOfRace into +0x6c
    virtual int ReInitialisable() { return 0; }   // ReInitialisable, PAL 0x002b3220
    virtual int UpdateObject(float dt);         // 0x0040bb20 UpdateObject(float), race phase dispatch
    virtual void ShutDownObject();                  // 0x0040baf0 (PS2 0x2ab590)
    int CheckHumanRacersForButtonPress(int button); // PC ICF with cBattleManager, PAL 0x002b2ed0
    void StopRacersAndWeapons();            // 0x0040ea80 (PS2 0x2b30f0)
    void SetCinematicsEnabled(int en);      // 0x0040eb00 (PS2 0x2b31a0)
    void AdjustDynamicDifficulty();         // 0x0040e490 (PS2 0x2b2760) -- dead-this; see the .cpp
    void LoadSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr();  // 0x0040eb40 (PS2 0x2b3200)
    void RemoveSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr();  // 0x0040eb50 (PS2 0x2b3210)
    void RestartRace(int arg);              // 0x0040e830 (PS2 0x2b2c40)
    void AdjustDynamicCatchup();            // 0x0040e640 -- note: ignores `this`, works off gpRaceData
    void EndRace(int arg);                  // 0x0040e730 (declared-only)
    void QuitRace(int arg);                 // 0x0040e8e0 (PS2 0x2b2d90)
    void QuitRaceToBonus(int arg);          // 0x0040e970 (PS2 0x2b2e60)
    void NextRace(int p1, int p2, int p3);  // 0x0040e870 (PS2 0x2b2ca0)
    cEventList *GetEndOfRaceScript(int won);      // 0x0040e9c0 (PS2 0x2b2f90)
    int PriorToUpdatingCarUpgradeStatusDecideWhetherOrNotToPlayEndOfRaceScripts();  // 0x0040ea20 (PS2 0x2b3050)
};
LR2_CHECK(sizeof(cRaceManager) == 0x7c);

#endif // RACECONTROL_H
