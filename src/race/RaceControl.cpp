// Race Control.cpp — cRaceManager. PS2 twin Race Control.cpp / cRaceManager. Backend base.

#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "RaceControl.h"
#include "Overlay.h"     // cTextString::Free (0x004b3920)
#include "LegoRacer.h"   // cLegoRacer::FreezePlayer and the primary racer virtuals
#include "GameControl.h"
#include "ControlData.h"
#include "DemoMode.h"
#include "FileName.h"
#include "GenMobile.h"
#include "Hud.h"
#include "EffectsManager.h"   // cEffectsManager (EndRace re-initialises it)
#include "Random.h"           // cRandomWrapper::GetRandomWrapper 0x004b99b0
#include "InputManager.h"
#include "LapTimer.h"
#include "NetworkControl.h"
#include "ScreenFades.h"
#include "Secondaries.h"
#include "SecondaryEffectsManager.h"
#include <string.h>
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"

int CmdLine_HasArg(char *arg);                  // 0x004b4a60

void operator delete(void* p);                  // 0x004a41b0

// cCredits::Stop()  (OG 0x004086a0, 0x3f; PS2 Stop__8cCreditsFv 0x2b26f0) — if the credits are running, free
// each of the `count` line text-strings, then clear the active flag and the count.
void cCredits::Stop()
{
    if (activeFlag != 0) {
        sCreditsString *p = lines;
        for (int i = 0; i < count; i++) {
            p->m_text->Free();
            p++;
        }
        activeFlag = 0;
        count = 0;
    }
}

// cRaceManager::~cRaceManager()  (OG 0x0040ba30, 0x0b bytes) — vtable 0x0052f740 store + jmp ~cObject
// (0x004a2ed0), compiler-emitted from the empty body on the real cObject subclass. ??_G 0x0040ba10 is
// compiler-generated from the virtual dtor.
cRaceManager::~cRaceManager()
{
}

// cRaceManager::ShutDownObject()  (OG 0x0040baf0, 0x2c bytes; PS2 0x2ab590) -- tear down the
// sub-object @+0x6c (Cleanup() then the deleting-dtor with flag 1), null it, then chain to the
// cObject base ShutDownObject.
void cRaceManager::ShutDownObject()
{
    if (m_startOfRace != 0) {
        m_startOfRace->ShutDownObject();                          // virtual ShutDownObject (vtbl +0x1c)
        delete m_startOfRace;                               // null test + vtbl slot 0, flag 1
        m_startOfRace = 0;
    }
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

static float kRaceFinishDelay = 5.0f; // 0x0052f72c
static float kRaceFadeInTime = 1.0f;   // 0x0052f73c
static float kDemoFadeOutTime = 3.0f;  // 0x0052f738

// Name and inline form [inferred]: UpdateObject reads the word into the racer's own register at 0x0040c2d5, as it does after
// an inline getter; LegoRacer.h has the same kind for its neighbours (GetNetworkPlayerId, GetPlayerSlot).
static inline int GetRaceResult(const cLegoRacer *racer) { return racer->m_raceResult; }

// 0x0040bb20, PAL 0x002ab600. PC additionally loads and saves ControlData.dat.
int cRaceManager::UpdateObject(float dt)
{
    m_elapsedTime += dt;

    switch (m_state) {
    case 0: {
        float fadeTime = kRaceFadeInTime;
        gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(2, fadeTime);
        m_checkPoints->SetLaps(gpRaceData->m_numLaps, gpRaceData->m_gameMode == 5);
        m_racer = 0;
        int mode;
        if (m_restartArg)
            mode = 2;
        else
            mode = 1;
        gTheReplayChecker.SetMobileReplayCheckerMode(mode);
        if (CmdLine_HasArg("/loadcontroldata")) {
            g_controlInterface->LoadController(0, sFileName("ControlData.dat"));
            m_restartArg = 1;
        }
        if (m_restartArg == 0 && gpRaceData->m_gameMode == 6)
            gTheGameManager.m_storyMgr->SetStoryRaceDifficulty();

        {
            int restart = m_restartArg;
            cGameLoopTimeController::GetLoopTimeController().ResetTimer(restart);
        }
        gTheGameManager.ReinitialiseObjectsAndManagers();
        SetCinematicsEnabled(m_restartArg != 0 || gpRaceData->m_gameMode == 8);
        if (gpRaceData->m_mode == 2)
            gpNetworkManager->SetBroadcastingControlData(1);

        int i;
        for (i = 0; i < gpRaceData->m_numRacers; i++) {
            gTheGameManager.SetHumanInputRecorded(gpRaceData->m_racers[i], m_restartArg == 0);
            gpRaceData->m_racers[i]->SetIgnoreControllerInputs(0);
        }
        for (i = 0; i < gpRaceData->m_numRacers; i++) {
            if (gpRaceData->m_racers[i]->m_racerControl == 1)
                gTheGameManager.m_hudMgr->StartHUDOfMode7(gpRaceData->m_racers[i]);
        }

        cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
        gTheGameManager.PlayMusic(1, gpRaceData->m_track == 5 ? 3 : 1);
        cStartOfRace *start = m_startOfRace;
        start->m_state = 0;
        start->m_elapsedTime = 0.0f;
        m_state = 1;
        m_elapsedTime = 0.0f;
        m_checkPoints->ResetTimers();
        {
            int restart = m_restartArg;
            cGameLoopTimeController::GetLoopTimeController().ResetTimer(restart);
        }
        return 1;
    }

    case 1:
        if (m_startOfRace->m_state == 5) {
            if (m_restartArg == 0 && gpRaceData->m_gameMode != 8)
                g_inputManager->Reset(1);
            m_checkPoints->ResetTimers();
            m_checkPoints->StartTimers();
            m_state = gpRaceData->m_gameMode == 8 ? 3 : 2;
            m_elapsedTime = 0.0f;
            gTheGameManager.PlayMusic(1, gpRaceData->m_track == 5 ? 4 : 2);
            return 1;
        }
        break;

    case 2: {
        AdjustDynamicCatchup();
        if (gpRaceData->m_gameMode == 5) {
            cCheckPointObjectInfo *checkPoint = gpRaceData->m_racers[0]->m_checkPointInfo;
            if (checkPoint->HasCrossedLine()) {
                float lastLap = (checkPoint->m_timer->m_lastLap);   // the brackets: copied through the FPU, 0x0040be42
                float previous = gpGameData->m_bestTimes.GetBestLapTime(gpRaceData->m_world, gpRaceData->m_track)->time;
                if (previous < 0.0f || lastLap < previous) {
                    sBestTime record(gpGameData->m_names[0], lastLap);
                    gpGameData->m_bestTimes.SetBestLapTime(gpRaceData->m_world, gpRaceData->m_track, record);
                }
            }
        }

        int pending = 0;
        for (int i = 0; i < gpRaceData->m_numRacers; i++) {
            cLegoRacer *racer = gpRaceData->m_racers[i];
            if (racer->m_racerControl == 1 || racer->m_racerControl == 3) {
                if (racer->m_checkPointInfo->HasFinished()) {
                    cNetworkControl *network = gTheGameManager.m_networkControl;
                    if ((network->m_serverState >= 7 && network->m_serverState < 10) ||
                        (network->m_clientState >= 9 && network->m_clientState < 12)) {
                        network->NetworkRacerFinished(racer->m_networkPlayerId);
                    } else {
                        gTheGameManager.SetHumanInputRecorded(racer, 0);
                        racer->SetRacerControl(2);
                    }
                } else {
                    pending++;
                }
            } else if (racer->m_cameraMode == 5) {
                pending++;
            }
        }

        if (pending != 0) {
            if (m_restartArg == 0 || !gTheGameManager.m_secondaryMgr->GetButtonPressed(-1))
                break;
            cCredits *credits = gTheGameManager.m_credits;
            if (credits != 0 && credits->activeFlag != 0)
                break;
        }

        m_state = 4;
        SetCinematicsEnabled(1);
        g_inputManager->Reset(0);
        for (i = 0; i < gpRaceData->m_numRacers; i++)
            gTheGameManager.SetHumanInputRecorded(gpRaceData->m_racers[i], 0);
        if (CmdLine_HasArg("/savecontroldata"))
            g_controlInterface->SaveController(0, sFileName("ControlData.dat"));

        if (m_restartArg != 0) {
            gTheGameManager.m_secondaryMgr->StartMenu(0x29);
            m_state = 8;
            m_elapsedTime = kRaceFinishDelay;
        } else {
            m_elapsedTime = 0.0f;
            m_bossRace = PriorToUpdatingCarUpgradeStatusDecideWhetherOrNotToPlayEndOfRaceScripts();
            m_racer = gTheGameManager.m_secondaryMgr->InformRaceHasFinished();
        }

        if (gpRaceData->m_mode == 2) {
            for (i = 0; i < gpRaceData->m_numRacers; i++) {
                gpRaceData->m_racers[i]->SetRacerControl(2);
                if (gTheGameManager.m_networkControl->m_netMode == 1)
                    m_state = 5;
            }
            return 1;
        }
        break;
    }

    case 12: {
        cCredits *credits = gTheGameManager.m_credits;
        if (credits != 0 && credits->activeFlag == 0) {
            credits->InitText();
            credits->activeFlag = 1;
            float dy = credits->firstLineY + 1.0f - credits->lines[0].m_text->props.position.y;
            sCreditsString *line = credits->lines;
            for (int i = 0; i < credits->count; i++) {
                sPoint movement;
                movement.x = 0.0f;
                movement.y = dy;
                line->m_text->MovePosition(movement);
                line->m_text->SetVisibility(0);
                ++line;
            }
        }
        m_state = 0;
        return 1;
    }

    case 3: {
        AdjustDynamicCatchup();
        int buttonPressed = gTheGameManager.m_secondaryMgr->GetButtonPressed(-1);
        cCheckPointObjectInfo *checkPoint = gpRaceData->m_racers[0]->m_checkPointInfo;
        int finished = checkPoint->HasFinished();
        if (m_elapsedTime > 60.0f)
            finished = 1;
        if (buttonPressed || finished) {
            m_elapsedTime = 0.0f;
            m_state = 9;
            float fadeTime = kDemoFadeOutTime;
            gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(3, fadeTime);
            gTheGameManager.m_demoMgr->Sleep();
            return 1;
        }
        break;
    }

    case 5:
        AdjustDynamicCatchup();
        if (gTheGameManager.m_networkControl->CanEndRace()) {
            m_elapsedTime = 0.0f;
            m_state = 4;
            return 1;
        }
        break;

    case 4:
        AdjustDynamicCatchup();
        if (m_elapsedTime >= kRaceFinishDelay) {
            if (gpRaceData->m_mode == 2) {
                if (gTheGameManager.m_networkControl->m_netMode == 2) {
                    m_state = 8;
                    m_restartArg = 0;
                    m_elapsedTime = 0.0f;
                    return 1;
                }
                m_state = 6;
                m_restartArg = 0;
                m_elapsedTime = 0.0f;
                return 1;
            }
            m_state = 6;
            m_restartArg = 0;
            m_elapsedTime = 0.0f;
            return 1;
        }
        break;

    case 6:
        AdjustDynamicCatchup();
        if (CheckHumanRacersForButtonPress(-1)) {
            if (m_restartArg == 0)
                AdjustDynamicDifficulty();
            m_eventList = 0;
            if (m_racer != 0)
                m_eventList = GetEndOfRaceScript(GetRaceResult(m_racer) == 1);

            gTheGameManager.m_hudMgr->ClearAllHUDs();
            if (m_eventList != 0) {
                StopRacersAndWeapons();
                m_eventList->Activate(gpRaceData->m_racers[0], 1);
                m_state = 7;
                return 1;
            }
            gTheGameManager.m_secondaryMgr->StartMenu(0x29);
            SetCinematicsEnabled(0);
            m_state = 8;
            return 1;
        }
        break;

    case 7:
        if (!m_eventList->IsRunning()) {
            gTheGameManager.m_hudMgr->ClearAllHUDs();
            for (int i = 0; i < gpRaceData->m_numRacers; i++) {
                cLegoRacer *racer = gpRaceData->m_racers[i];
                racer->FreezePlayer(1);
                racer->SetIgnoreControllerInputs(1);
            }
            if (gTheGameManager.m_storyMgr->DoINeedToPlayTheCredits()) {
                RestartRace(1);
                return 1;
            } else {
                gTheGameManager.m_secondaryMgr->StartMenu(0x29);
                SetCinematicsEnabled(0);
                m_state = 8;
                return 1;
            }
        }
        break;

    case 8:
        AdjustDynamicCatchup();
        return 1;

    case 9:
        if (m_elapsedTime > kDemoFadeOutTime)
            QuitRace(1);
        break;
    }
    return 1;
}

// PAL 0x002b2ed0. PC folds this with the identical cBattleManager helper.
int cRaceManager::CheckHumanRacersForButtonPress(int button)
{
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_players[i].m_control == 1) {
            const cControlData *ctrl = gpRaceData->m_racers[i]->GetControlData(1);
            if (button & ((ctrl->m_buttons[0] << 8) | ctrl->m_buttons[1]))
                return 1;
        }
    }
    return gTheGameManager.m_secondaryMgr->GetButtonPressed(1);
}

// cRaceManager::SetCinematicsEnabled(int)  (OG 0x0040eb00, 0x39 bytes; PS2 0x2b31a0) -- toggle the
// cinematic director's viewport(s). `this` unused (dead this). Viewport 1 only when race mode == 1.
void cRaceManager::SetCinematicsEnabled(int en)
{
    int state = (en != 0);
    cCinematicDirector* d = cCinematicDirector::Instance();
    d->SetViewportState(0, state);
    if (gpRaceData->m_mode == 1)
        d->SetViewportState(1, state);
}

// cRaceManager::RestartRace(int)  (OG 0x0040e830, 0x3d bytes; PS2 0x2b2c40) -- store the flag,
// end the current race, fade the sound out, then set the next state to the credits(0xc)/normal(0)
// entry depending on whether the credits are due.
void cRaceManager::RestartRace(int arg)
{
    m_restartArg = arg;
    EndRace(0);
    cSoundInterface* ss = cSoundInterface::GetSoundSystem(1);
    ss->FlushCache(2);   // slot 20
    int credits = gTheGameManager.m_storyMgr->DoINeedToPlayTheCredits();
    m_state = credits ? 0xc : 0;
}

// cRaceManager::QuitRace(int)  (OG 0x0040e8e0, 0x81 bytes; PS2 0x2b2d90) -- end the race and, when
// still mid-race (phase 6) and not a forced quit-from-results, advance to the credits phase (7).
void cRaceManager::QuitRace(int arg)
{
    int is8 = (m_state == 8);
    EndRace(1);
    if (gpRaceData->m_gameMode == 6) {
        if (!is8 || arg == 0) {
            gpRaceData->m_gameMode = 7;
            int cval = gpRaceData->m_world;
            gTheGameManager.m_gameMode = 2;
            gTheGameManager.m_stateStarted = 0;
            gTheGameManager.m_pendingWorld = cval;
            return;
        }
        gTheGameManager.m_gameMode = 2;
        gTheGameManager.m_stateStarted = 0;
        return;
    }
    gTheGameManager.m_gameMode = 2;
    gTheGameManager.m_stateStarted = 0;
}

// cRaceManager::QuitRaceToBonus(int)  (OG 0x0040e970, 0x46 bytes; PS2 0x2b2e60) -- end the race and
// jump to the bonus screen (phase 4). `this` unused (dead this).
void cRaceManager::QuitRaceToBonus(int arg)
{
    EndRace(1);
    gpRaceData->m_track = arg + 1;
    gpRaceData->m_gameMode = 4;
    int cval = gpRaceData->m_world;
    gTheGameManager.m_gameMode = 2;
    gTheGameManager.m_stateStarted = 0;
    gTheGameManager.m_pendingWorld = cval;
}

// cRaceManager::NextRace(int,int,int)  (OG 0x0040e870, 0x70 bytes; PS2 0x2b2ca0) -- advance to the
// given track (p1=world, p2=race, p3=optional index). If it's the same track, just restart it;
// otherwise end the race and stage the new track. (PC factors the same-track path into RestartRace.)
void cRaceManager::NextRace(int p1, int p2, int p3)
{
    if (p3 != -1)
        gpRaceData->m_numLaps = p3;
    if (p1 == gpRaceData->m_world && p2 == gpRaceData->m_track) {
        RestartRace(0);
        return;
    }
    EndRace(1);
    gpRaceData->m_world = p1;
    gpRaceData->m_track = p2;
    gTheGameManager.m_pendingWorld = p1;
    gTheGameManager.m_gameMode = 2;
    gTheGameManager.m_stateStarted = 0;
}

// cRaceManager::GetEndOfRaceScript(int won)  (OG 0x0040e9c0, 0x5a bytes; PS2 0x2b2f90) -- pick the
// end-of-race cinematic script (boss win/lose or standard win) for the current race phase.
cEventList *cRaceManager::GetEndOfRaceScript(int won)
{
    if (gpRaceData->m_gameMode == 6) {
        if (gpRaceData->m_world == 0 || gpRaceData->m_track == 5) {
            if (m_bossRace != 0)
                return cEventList::GetEventList(won ? "boss_win" : "boss_lose");
        } else if (won != 0) {
            return cEventList::GetEventList("standard_win");
        }
    }
    return 0;
}

// cRaceManager::PriorToUpdating...DecideWhetherOrNotToPlayEndOfRaceScripts()  (OG 0x0040ea20, 0x58
// bytes; PS2 0x2b3050) -- `this` unused. Decide whether the end-of-race scripts should play.
int cRaceManager::PriorToUpdatingCarUpgradeStatusDecideWhetherOrNotToPlayEndOfRaceScripts()
{
    sRaceData* rc = gpRaceData;
    cStoryManager* sm = gTheGameManager.m_storyMgr;
    if (rc->m_storyActive == 0)
        return 1;
    if (rc->m_world == 0) {
        cGoldenBrickAwards* gb = &sm->m_current.m_goldenBricks;
        return gb->HasGoldenBrickRace(rc->m_world, rc->m_track) == 0;
    }
    if (rc->m_track == 5
        && sm->HasBossBeenDefeated(rc->m_world) != 0
        && gpRaceData->m_world != 4)
        return 0;
    return 1;
}

// The per-race sound loader is cStartLightsManager::LoadStartSounds (0x0040f7e0, PS2 0x2b4290), reached via
// m_startOfRace->m_lightsMgr; on PC the actual (huge) sound-loading body lives there, so this is a forwarder.

// cRaceManager::LoadSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr()  (OG 0x0040eb40, 0xb bytes;
// PS2 0x2b3200) — tail-forward to the race sound-loader (@(+0x6c)->(+0x60)). On PS2 this method inlines the
// whole String24/sound-effect setup; the PC build outlines it into 0x0040f7e0 and just forwards. == PS2 (head).
void cRaceManager::LoadSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr()
{
    m_startOfRace->m_lightsMgr->LoadStartSounds();
}


// cRaceManager::RemoveSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr()  (OG 0x0040eb50, 0xb bytes;
// PS2 0x2b3210) — tail-forward to the race sound-remover (@(+0x6c)->(+0x60), 0x0040fb70). Sibling of the Load
// forwarder; the PC outlines the real body and just forwards. == PS2 head.
void cRaceManager::RemoveSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr()
{
    m_startOfRace->m_lightsMgr->RemoveStartSounds();
}

#include "WeaponsManager.h"   // cWeaponsManager + g_weaponsManager @0x005544a4

// 0x0040ea80 / PAL 0x002b30f0: primary slots 25 (RepairRacer) and 23
// (SetPosition) are now declared by the real cLegoRacer class.
void cRaceManager::StopRacersAndWeapons()
{
    gTheGameManager.m_weaponsMgr->DeActivateAllWeapons();
    for (int i = 0; i < RaceData()->m_numRacers; i++) {
        cLegoRacer *racer = RaceData()->m_racers[i];
        racer->RepairRacer();
        racer->FreezePlayer(1);
        racer->SetPosition(Vector(0.0f, 0.0f, 0.0f), 1);
    }
}

#include "StoryControl.h"   // g_storyMgr @0x00554484 -- the dynamic-difficulty scalar lives at +0x1e28
#include "DebugHandling.h"  // Fatal

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt03_52f734 = 0.03f;   // 0x0052f734


// cRaceManager::AdjustDynamicDifficulty()  (OG 0x0040e490, 0x1ac; PS2 0x2b2760) -- body-confirmed.
// Rubber-banding. Walk every racer (count gpRaceData+0x18, object array +0x28, per-racer record array
// +0x58 stride 0x344) and reach its lap-time block through racer->+0x120 ->+0x40. The HUMAN racer
// (record flag == 1) contributes only its best combined time (+0x5c + +0x60), tracked as the minimum
// with its index; every AI racer instead contributes the MIN and MAX of its recorded lap times
// (count +0x78, array +0x7c) to two running sums, and is counted. Afterwards, if any AI raced, the
// human's own MEAN lap time is compared against those two AI means: faster than the AI minimum-mean
// nudges the difficulty UP by 0.03, slower than the AI maximum-mean nudges it DOWN by 0.03, and in
// between leaves it alone. The scalar is g_storyMgr+0x1e28.
// Neither build reads `this` or calls a helper. The PC initializes the AI extrema
// before testing the lap count. The human's laps are summed by the same guarded
// loop as the AI's.
// PC 0x40e490 stores the two AI means before summing the human lap history.
// PAL 0x2b2760 confirms the three loops and the +/-0.03 difficulty adjustment.
void cRaceManager::AdjustDynamicDifficulty()
{
    float bestHum = 1e11f;
    float sumMin = 0.0f;
    float sumMax = 0.0f;
    int aiCount = 0;
    int humIdx = -1;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        cLapTimer *timer = gpRaceData->m_racers[i]->m_checkPointInfo->m_timer;
        if (gpRaceData->m_players[i].m_control == 1) {
            if (timer->m_raceTime.GetSeconds() < bestHum) {
                humIdx = i;
                bestHum = timer->m_raceTime.GetSeconds();
            }
        } else {
            float mx = 0.0f;
            float mn = 100000000000.0f;
            if (timer->m_numLaps > 0) {
                aiCount++;
                for (int j = 0; j < timer->m_numLaps; j++) {
                    if (timer->m_lapTimes[j] > mx) mx = timer->m_lapTimes[j];
                    if (timer->m_lapTimes[j] < mn) mn = timer->m_lapTimes[j];
                }
                sumMin += mn;
                sumMax += mx;
            }
        }
    }
    if (aiCount != 0) {
        cLapTimer *timer = gpRaceData->m_racers[humIdx]->m_checkPointInfo->m_timer;
        if (timer->m_numLaps != 0) {
            sumMin /= (float)aiCount;
            sumMax /= (float)aiCount;
            float sum = 0.0f;
            if (timer->m_numLaps > 0) {
                for (int j = 0; j < timer->m_numLaps; j++)
                    sum += timer->m_lapTimes[j];
            }
            sum /= (float)timer->m_numLaps;
            float step = 0.0f;
            if (sum < sumMin)
                step = g_pt03_52f734;
            else if (sum > sumMax)
                step = -g_pt03_52f734;
            gTheGameManager.m_storyMgr->m_current.m_difficultyBias += step;
        }
    }
}


extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new

// The runtime-filled .data owner-name buffer at 0x00553888 -- NOT a string literal. The same buffer is passed
// by cCheckPointSupervisor::InitialiseObject 0x004bc050 and cStartOfRace::InitialiseObject 0x004103c0.

// cRaceManager::InitialiseObject()  (OG 0x0040ba40, 0xa2 bytes; PS2 0x2ab400, vtable slot 4) -- run the cObject
// base init, then build the cStartOfRace into +0x6c from an sInitStartOfRace descriptor, run its own
// InitialiseObject (vtable slot 4) and mark it with flag 0x400000.
//
// SIZE 0xa2 RE-DERIVED AND CONFIRMED CORRECT: `ret` at 0x0040bae1, fourteen `90` bytes, next function
// cRaceManager::ShutDownObject at the 16-byte-aligned 0x0040baf0.
//
// PAL passes a separate copy of the object descriptor to __ct__12cStartOfRaceFP16sInitStartOfRace.
// PC copies the same thirteen dwords.
//
// THE TWO PLACES THIS DIFFERS FROM ITS SIBLING, both read straight off the listing:
//   * the base init runs FIRST and UNCONDITIONALLY -- there is no `& 0x800000` first-time guard here;
//   * the slot-4 vcall goes through the value the ctor just returned (`mov edx,[eax]`, with the store to
//     +0x6c already done), NOT a reload -- so the child is a NAMED LOCAL used directly, while the closing
//     flag set re-reads +0x6c, exactly as the OG does.
void cRaceManager::InitialiseObject()
{
    cObject::InitialiseObject();                    // cObject::InitialiseObject 0x004a2f10
    sInitCObject init(2, String24("Start of Race Manager"), String24(""));
    sInitStartOfRace arg(init);
    m_startOfRace = new cStartOfRace(&arg);
    m_startOfRace->InitialiseObject();                                // cStartOfRace vtable slot 4 (0x004103c0)
    m_startOfRace->m_State.SetFlag22(1);
}

// ---------------------------------------------------------------------------------------------------
// cRaceManager::AdjustDynamicCatchup()  (OG 0x0040e640, 0xe5 bytes) -- rubber-banding. Find the min and
// max race progress across the field, take the midpoint, and give every racer a speed multiplier at
// +0x128 of `clamp(mid - progress, -0.25, +0.25) * 0.8 + 1.1`, i.e. 0.9 when furthest ahead and 1.3 when
// furthest behind. `ret` at 0x0040e724 with eleven `90`s before 0x0040e730, so 0xe5 is exact.
//
// `this` IS DEAD. `mov ecx,[0x0053e3c0]` overwrites ecx before it is ever read, so the method ignores its
// receiver entirely and works off the gpRaceData block (28a, 29b, 29m). gpRaceData's NAME IS ATTESTED and
// already declared in RaceControl.h:38.
//
// PC constants used by the two scans:
//     0x0052f408  g_half52f408      0.5f     [PoolConstants.h:36]
//     0x0052f49c  g_quarter52f49c   0.25f    [PoolConstants.h:56]
//     0x0052f3f8  g_pt8_52f3f8      0.8f     [PoolConstants.h:63]
//     0x0052f7a0  1.1f    (the compiler pools this literal)
//     0x0052f7a4  -0.25f
//     0x0052f7a8  99999.9f, the initial minimum
// -1.0f is NOT pooled: the OG writes it as `mov dword ptr [esp+8],0xbf800000`, an integer immediate into
// a float slot (28g), so the source seeds `hi` with a literal.
//
// LOOP 1 keeps `lo` on the x87 stack across the whole loop and `hi` in a stack slot -- that asymmetry is
// the allocator's, and it falls out of the two comparisons being written in this order.
// LOOP 2 RE-READS gpRaceData EVERY ITERATION (`mov ecx,[0x0053e3c0]` at the bottom, then `cmp esi,
// [ecx+0x18]`), so the global is written out at each use rather than cached -- the same re-read lever
// that carried 30f.
// PAL 0x2b2970 confirms both progress scans and the clamped driving scale.
// CheckPointObjectInfo supplies the lap and fractional progress; LegoRacer owns the scale.
void cRaceManager::AdjustDynamicCatchup()
{
    if (gpRaceData->m_catchUp == 0)
        return;
    float hi = -1.0f;
    float lo = 99999.9f;
    int i;
    for (i = 0; i < gpRaceData->m_numRacers; ++i) {
        cCheckPointObjectInfo *info = gpRaceData->m_racers[i]->m_checkPointInfo;
        float cur = (float)info->m_lap + info->m_lapPosition;
        if (cur > hi) hi = cur;
        if (cur < lo) lo = cur;
    }
    float mid = (lo + hi) * 0.5f;
    for (i = 0; i < gpRaceData->m_numRacers; i++) {
        cLegoRacer *r = gpRaceData->m_racers[i];
        cCheckPointObjectInfo *info = r->m_checkPointInfo;
        float d = mid - ((float)info->m_lap + info->m_lapPosition);
        if (d < -0.25f)
            d = -0.25f;
        else if (d > 0.25f)
            d = 0.25f;
        r->m_driveAndBrakeScale = d * 0.8f + 1.1f;
    }
}

// ---------------------------------------------------------------------------------------------------
// cRaceManager::EndRace(int destroyTrack)  (OG 0x0040e730, 0xff bytes) -- tear the race down: free the
// pooled text strings, clear the HUDs and the random wrapper, reset checkpoints, end the start-of-race
// sequence, drop the battle overlay in mode 2, stop and freeze every racer, deactivate all weapons, shut
// the effects manager, then optionally destroy the track and always stop the music.
//
// SIZE IS TWO-SIDED EXACT: `ret 4` at 0x0040e82c ending 0x0040e82e, ONE `90`, then
// cRaceManager::RestartRace at 0x0040e830. 0xff.
//
// PICKED BY CALLEE-DENSITY, WHICH IS THE POINT: FIFTEEN of the sixteen absolute addresses in this body
// were ALREADY NAMED in the tree before I wrote a line -- gpRaceData, g_weaponsManager, gTheGameManager
// (an OBJECT at 0x005543f8, not a pointer: the OG does `mov ecx,0x5543f8`), the cHUDManager singleton and
// ClearAllHUDs, cTextString::Free, cRandomWrapper::GetRandomWrapper, ResetCheckPointSystem,
// cStartOfRace::End, cLegoRacer::FreezePlayer, cWeaponsManager::DeActivateAllWeapons,
// cGameManager::DestroyTrack and StopMusic, the effects-manager singleton, and the cBattleView pointer
// whose slot 33 (+0x84) this calls. Only 0x005544d0 was unknown.
//
// gpRaceData IS RE-READ AFTER EVERY CALL -- four times in the racer loop alone -- so it is written out at
// each use rather than cached, the same lever that carried 30f and appears in 30g.
//
// THE EPILOGUE IS SHRINK-WRAPPED PAST THE LAST BRANCH: `mov eax,[esp+0x10]` reads the argument, then all
// three registers are popped, and only THEN is the argument tested. So the `if (destroyTrack)` guard sits
// after the restores, which is why the argument is read into a local before the final two calls.
// 0x005544d0 holds a cCredits* (above): EndRace's guarded free-loop over count(+0)/lines(+4)/activeFlag(+0x2ec)
// is cCredits::Stop's exact layout, inlined with an extra null test. [type inferred from that layout]
// gRaceTextPool554d0: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// gHudMgr554480: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
// gEffectsMgr55449c: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

void cRaceManager::EndRace(int destroyTrack)
{
    // CACHED, unlike gpRaceData below: the OG loads this ONCE into a callee-saved register
    // (`mov esi,[0x005544d0]`) and reaches +0x2ec / +0 / +4 through it. Per-global choice, read off the
    // listing rather than generalised from the re-read lever.
    cCredits *pool = gTheGameManager.m_credits;
    if (pool != 0 && pool->activeFlag != 0) {
        int i = 0;
        sCreditsString *p = pool->lines;
        while (i < pool->count) {
            p->m_text->Free();
            p++;
            i++;
        }
        pool->activeFlag = 0;
        pool->count = 0;
    }
    cRandomWrapper::GetRandomWrapper()->m_randomEnabled = 0;
    gTheGameManager.m_hudMgr->ClearAllHUDs();
    m_checkPoints->ResetCheckPointSystem();
    m_startOfRace->End();
    if (RaceData()->m_mode == 2)
        gpNetworkManager->SetBroadcastingControlData(0);   // cNetworkManager slot 33 (+0x84)
    int n = 0;
    while (n < RaceData()->m_numRacers) {
        RaceData()->m_racers[n]->SetDefaultMode();   // slot 28 (+0x70)
        RaceData()->m_racers[n]->FreezePlayer(1);
        n++;
    }
    m_state = 10;
    gTheGameManager.m_weaponsMgr->DeActivateAllWeapons();
    gTheGameManager.m_effectsMgr->InitialiseObject();   // cObject slot 4 (+0x10): re-arm the effects
    if (destroyTrack)
        gTheGameManager.DestroyTrack();
    gTheGameManager.StopMusic();
}


// sCreditsString::GetBottom()  (OG 0x0040e430, 0x20 bytes) -- the bottom edge of a line, 0 without a text.
inline float sCreditsString::GetBottom()
{
    if (m_text == 0)
        return 0.0f;
    return m_text->GetStringHeight() + m_text->props.position.y;
}

// sCreditsString::FitToScreenWidth()  (OG 0x0040e450, 0x3e bytes; PS2 0x002b2660) -- shrink a line that is too wide.
inline void sCreditsString::FitToScreenWidth()
{
    if (m_text != 0) {
        float width = m_text->GetStringWidth();
        if (width > 0.9f)
            m_text->SetScale(m_text->GetScale() / width * 0.9f);
    }
}

// sCreditsString::Init(int, const sTextStringProps &, float, int)  (OG 0x0040e360, 0xc6 bytes) -- make one line of the
// credits, hidden for now, below the line before it.
inline void sCreditsString::Init(int slot, const sTextStringProps &props, float yGap, int useGivenY)
{
    sPoint position = props.position;
    position.y = useGivenY == 0 ? this[-1].GetBottom() + yGap : position.y + yGap;
    m_text = gOverlayManager.GetTextString(props, slot);
    FitToScreenWidth();
    m_text->SetText(slot, 9, 0.0f);
    if (m_text != 0) {
        m_text->SetVisibility(0);
        m_text->SetPosition(position, -1);
    }
}

// cCredits::InitText()  (OG 0x0040c460, 0x1efe bytes; PS2 0x002ac060) -- make all lines of the credits, one below the
// other, and choose the speed that rolls them past.
void cCredits::InitText()
{
    cFont *font = gTheGameManager.m_fontMgr->m_fonts[3];
    windowTop = sPoint(0.0f, 0.0f);
    windowBottom = sPoint(1.0f, 1.0f);
    firstLineY = 0.55f;

    sTextStringProps title;
    title.font = font;
    title.position = sPoint(0.5f, 0.0f);
    title.colour = cBGRA(90, 90, 255, 255);
    title.styleFlags = 9;
    title.scale = 1.3f;
    title.charPeriod = 1.0f;
    title.layer = 0;
    title.scalingEnabled = 0;

    sTextStringProps text;
    text.font = font;
    text.position = sPoint(0.5f, 0.0f);
    text.colour = cBGRA(255, 195, 195, 255);
    text.styleFlags = 9;
    text.scale = 1.0f;
    text.charPeriod = 1.0f;
    text.layer = 0;
    text.scalingEnabled = 0;

    sTextStringProps heading;
    heading.font = font;
    heading.position = sPoint(0.5f, 0.0f);
    heading.colour = cBGRA(0, 160, 255, 255);
    heading.styleFlags = 9;
    heading.scale = 1.2f;
    heading.layer = 0;
    heading.scalingEnabled = 0;

    sCreditsString *line = lines;
    line->Init(0x248, title, firstLineY, 1);
    line++;
    line->Init(0x249, heading, 0.1f, 0);
    line++;
    line->Init(0x21d, text, 0.0f, 0);
    line++;
    line->Init(0x24a, heading, 0.1f, 0);
    line++;
    line->Init(0x21c, text, 0.0f, 0);
    line++;
    line->Init(0x295, heading, 0.1f, 0);
    line++;
    line->Init(0x224, text, 0.0f, 0);
    line++;
    line->Init(0x24b, heading, 0.1f, 0);
    line++;
    line->Init(0x220, text, 0.0f, 0);
    line++;
    line->Init(0x22c, text, 0.0f, 0);
    line++;
    line->Init(0x223, text, 0.0f, 0);
    line++;
    line->Init(0x21e, text, 0.0f, 0);
    line++;
    line->Init(0x21f, text, 0.0f, 0);
    line++;
    line->Init(0x225, text, 0.0f, 0);
    line++;
    line->Init(0x24e, heading, 0.1f, 0);
    line++;
    line->Init(0x22d, text, 0.0f, 0);
    line++;
    line->Init(0x24f, heading, 0.1f, 0);
    line++;
    line->Init(0x221, text, 0.0f, 0);
    line++;
    line->Init(0x222, text, 0.0f, 0);
    line++;
    line->Init(0x250, heading, 0.1f, 0);
    line++;
    line->Init(0x22a, text, 0.0f, 0);
    line++;
    line->Init(0x251, heading, 0.1f, 0);
    line++;
    line->Init(0x229, text, 0.0f, 0);
    line++;
    line->Init(0x22b, text, 0.0f, 0);
    line++;
    line->Init(0x228, text, 0.0f, 0);
    line++;
    line->Init(0x226, text, 0.0f, 0);
    line++;
    line->Init(0x330, text, 0.0f, 0);
    line++;
    line->Init(0x3a9, text, 0.0f, 0);
    line++;
    line->Init(0x252, heading, 0.1f, 0);
    line++;
    line->Init(0x227, text, 0.0f, 0);
    line++;
    line->Init(0x253, heading, 0.1f, 0);
    line++;
    line->Init(0x26e, text, 0.0f, 0);
    line++;
    line->Init(0x293, text, 0.0f, 0);
    line++;
    line->Init(0x254, heading, 0.1f, 0);
    line++;
    line->Init(0x331, text, 0.0f, 0);
    line++;
    line->Init(0x255, heading, 0.1f, 0);
    line++;
    line->Init(0x26f, text, 0.0f, 0);
    line++;
    line->Init(0x256, heading, 0.1f, 0);
    line++;
    line->Init(0x332, text, 0.0f, 0);
    line++;
    line->Init(0x25a, heading, 0.1f, 0);
    line++;
    line->Init(0x22e, text, 0.0f, 0);
    line++;
    line->Init(0x25b, heading, 0.1f, 0);
    line++;
    line->Init(0x22f, text, 0.0f, 0);
    line++;
    line->Init(0x25c, heading, 0.1f, 0);
    line++;
    line->Init(0x274, text, 0.0f, 0);
    line++;
    line->Init(0x374, title, 0.1f, 0);
    line++;
    line->Init(0x25d, heading, 0.1f, 0);
    line++;
    line->Init(0x275, text, 0.0f, 0);
    line++;
    line->Init(0x25e, heading, 0.1f, 0);
    line++;
    line->Init(0x276, text, 0.0f, 0);
    line++;
    line->Init(0x373, title, 0.1f, 0);
    line++;
    line->Init(0x257, heading, 0.1f, 0);
    line++;
    line->Init(0x271, text, 0.0f, 0);
    line++;
    line->Init(0x258, heading, 0.1f, 0);
    line++;
    line->Init(0x272, text, 0.0f, 0);
    line++;
    line->Init(0x259, heading, 0.1f, 0);
    line++;
    line->Init(0x273, text, 0.0f, 0);
    line++;
    line->Init(0x25f, title, 0.1f, 0);
    line++;
    line->Init(0x267, heading, 0.1f, 0);
    line++;
    line->Init(0x27f, text, 0.0f, 0);
    line++;
    line->Init(0x3b7, heading, 0.1f, 0);
    line++;
    line->Init(0x3b8, text, 0.0f, 0);
    line++;
    line->Init(0x32e, heading, 0.1f, 0);
    line++;
    line->Init(0x277, text, 0.0f, 0);
    line++;
    line->Init(0x32f, heading, 0.1f, 0);
    line++;
    line->Init(0x27b, text, 0.0f, 0);
    line++;
    line->Init(0x278, text, 0.0f, 0);
    line++;
    line->Init(0x262, title, 0.1f, 0);
    line++;
    line->Init(0x263, heading, 0.1f, 0);
    line++;
    line->Init(0x279, text, 0.0f, 0);
    line++;
    line->Init(0x264, heading, 0.1f, 0);
    line++;
    line->Init(0x27a, text, 0.0f, 0);
    line++;
    line->Init(0x3ad, text, 0.0f, 0);
    line++;
    line->Init(0x3ba, heading, 0.1f, 0);
    line++;
    line->Init(0x380, text, 0.0f, 0);
    line++;
    line->Init(0x265, heading, 0.1f, 0);
    line++;
    line->Init(0x27d, text, 0.0f, 0);
    line++;
    line->Init(0x381, text, 0.0f, 0);
    line++;
    line->Init(0x382, text, 0.0f, 0);
    line++;
    line->Init(0x3ae, text, 0.0f, 0);
    line++;
    line->Init(0x3af, text, 0.0f, 0);
    line++;
    line->Init(0x266, heading, 0.1f, 0);
    line++;
    line->Init(0x3b9, text, 0.0f, 0);
    line++;
    line->Init(0x27c, text, 0.0f, 0);
    line++;
    line->Init(0x27e, text, 0.0f, 0);
    line++;
    line->Init(0x383, text, 0.0f, 0);
    line++;
    line->Init(0x384, text, 0.0f, 0);
    line++;
    line->Init(0x385, text, 0.0f, 0);
    line++;
    line->Init(0x386, text, 0.0f, 0);
    line++;
    line->Init(0x387, text, 0.0f, 0);
    line++;
    line->Init(0x3b0, text, 0.0f, 0);
    line++;
    line->Init(0x3b1, text, 0.0f, 0);
    line++;
    line->Init(0x3b2, text, 0.0f, 0);
    line++;
    line->Init(0x3b3, text, 0.0f, 0);
    line++;
    line->Init(0x3b4, text, 0.0f, 0);
    line++;
    line->Init(0x388, heading, 0.1f, 0);
    line++;
    line->Init(0x389, text, 0.0f, 0);
    line++;
    line->Init(0x3ab, text, 0.0f, 0);
    line++;
    line->Init(0x3ac, text, 0.0f, 0);
    line++;
    line->Init(0x38a, heading, 0.1f, 0);
    line++;
    line->Init(0x38b, text, 0.0f, 0);
    line++;
    line->Init(0x38c, text, 0.0f, 0);
    line++;
    line->Init(0x38d, text, 0.0f, 0);
    line++;
    line->Init(0x38e, text, 0.0f, 0);
    line++;
    line->Init(0x268, title, 0.1f, 0);
    line++;
    line->Init(0x37e, heading, 0.1f, 0);
    line++;
    line->Init(0x280, text, 0.0f, 0);
    line++;
    line->Init(0x37f, heading, 0.1f, 0);
    line++;
    line->Init(0x341, text, 0.0f, 0);
    line++;
    line->Init(0x376, heading, 0.1f, 0);
    line++;
    line->Init(0x281, text, 0.0f, 0);
    line++;
    line->Init(0x3b5, text, 0.0f, 0);
    line++;
    line->Init(0x342, heading, 0.1f, 0);
    line++;
    line->Init(0x343, text, 0.0f, 0);
    line++;
    line->Init(0x344, text, 0.0f, 0);
    line++;
    line->Init(0x345, text, 0.0f, 0);
    line++;
    line->Init(0x346, text, 0.0f, 0);
    line++;
    line->Init(0x3a6, text, 0.0f, 0);
    line++;
    line->Init(0x269, title, 0.1f, 0);
    line++;
    line->Init(0x377, heading, 0.1f, 0);
    line++;
    line->Init(0x282, text, 0.0f, 0);
    line++;
    line->Init(0x378, heading, 0.1f, 0);
    line++;
    line->Init(0x283, text, 0.0f, 0);
    line++;
    line->Init(0x26a, title, 0.1f, 0);
    line++;
    line->Init(0x379, heading, 0.1f, 0);
    line++;
    line->Init(0x284, text, 0.0f, 0);
    line++;
    line->Init(0x37a, heading, 0.1f, 0);
    line++;
    line->Init(0x285, text, 0.0f, 0);
    line++;
    line->Init(0x37b, heading, 0.1f, 0);
    line++;
    line->Init(0x286, text, 0.0f, 0);
    line++;
    line->Init(0x37c, heading, 0.1f, 0);
    line++;
    line->Init(0x287, text, 0.0f, 0);
    line++;
    line->Init(0x3a0, heading, 0.1f, 0);
    line++;
    line->Init(0x3a1, text, 0.0f, 0);
    line++;
    line->Init(0x26b, title, 0.1f, 0);
    line++;
    line->Init(0x37d, heading, 0.1f, 0);
    line++;
    line->Init(0x291, text, 0.0f, 0);
    line++;
    line->Init(0x3a4, heading, 0.1f, 0);
    line++;
    line->Init(0x3a5, text, 0.0f, 0);
    line++;
    line->Init(0x26c, title, 0.1f, 0);
    line++;
    line->Init(0x28f, text, 0.0f, 0);
    line++;
    line->Init(0x290, text, 0.0f, 0);
    line++;
    line->Init(0x339, text, 0.0f, 0);
    line++;
    line->Init(0x38f, text, 0.0f, 0);
    line++;
    line->Init(0x288, text, 0.0f, 0);
    line++;
    line->Init(0x289, text, 0.0f, 0);
    line++;
    line->Init(0x28a, text, 0.0f, 0);
    line++;
    line->Init(0x28b, text, 0.0f, 0);
    line++;
    line->Init(0x28c, text, 0.0f, 0);
    line++;
    line->Init(0x28d, text, 0.0f, 0);
    line++;
    line->Init(0x28e, text, 0.0f, 0);
    line++;
    line->Init(0x33a, text, 0.0f, 0);
    line++;
    line->Init(0x3a7, text, 0.0f, 0);
    line++;
    line->Init(0x3a8, text, 0.0f, 0);
    line++;
    line->Init(0x3c0, text, 0.0f, 0);
    line++;
    line->Init(0x3c1, text, 0.0f, 0);
    line++;
    line->Init(0x3bd, text, 0.0f, 0);
    line++;
    line->Init(0x3be, text, 0.0f, 0);
    line++;
    line->Init(0x3bf, text, 0.0f, 0);
    line++;

    count = line - lines;
    if (count > 180)
        Fatal("Too Many Strings in credits.");
    float framesPerSecond = (float)cAtomPhysics::PhysicsFPS;
    // the inner pair of brackets round the sum is known only from the bytes: retail rounds it once more than one pair gives
    scrollSpeed = -(((0.5f + lines[count - 1].GetBottom())) / (120.0f * framesPerSecond));
}
