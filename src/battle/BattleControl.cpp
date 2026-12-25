// BattleControl.cpp — cBattleManager query/state methods (PC reconstruction).
// PS2 oracle: Battle Control.cpp. See include/BattleManager.h. Backend: base.
//
// RENAMED FROM BattleManager.cpp AT t1269, on both t1265 assertions, now enforced by
// `audit_obj_split.py --unnamed`: nothing DISPLACED (no other src file resolves to
// Battle Control.cpp) and nothing LEFT BEHIND (all 10 rows attesting it are here). This file has
// the cleanest composition of the queue -- 10 of 10 rows oracle-named, NONE silent -- so the
// rename claims nothing the oracle has not already said. The first line above already read
// "Battle Control.cpp": the TENTH time in this run the right name was in the file beside the
// field contradicting it. include/BattleManager.h keeps its name (a header need not match a
// compiland); the CLASS is cBattleManager, which the oracle attests -- only the FILE was wrong.

#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 -- the canonical getter
#include "BattleManager.h"
#include "LegoRacer.h"   // cLegoRacer::FreezePlayer 0x004496a0 (the real class behind the cBattleRacer view)
#include "PS2Network.h"   // gpNetworkManager @0x00549fbc (SetBroadcastingControlData, slot 33)
#include "MessageBox.h"   // cMessageBox::End (the secondary manager's +0x8c box)
#include "LegoCar.h"   // cLegoCar::chassisHp / f_2b0 (UpdateBattleInfo's score ratio)
#include "InputManager.h"   // g_inputManager
#include "NetworkControl.h"   // cNetworkControl
#include "Point.h"
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"


void operator delete(void* p);                  // 0x004a41b0

// cBattleManager::cBattleManager(sInitBattleManager *)  (OG 0x00406040, 0x2e bytes; PS2 0x002da850) -- an object
// of type 9, parked in the idle battle state.
cBattleManager::cBattleManager(sInitBattleManager *init)
    : cObject(9, (sInitCObject *)init, 0), m_state(8)
{
}

// cBattleManager::~cBattleManager()  (OG 0x004060a0, 0x0b bytes) -- the body is EMPTY: the vtable restore
// (0x0052f444) and the tail-jump to cObject::~cObject 0x004a2ed0 are compiler-generated from the class shape,
// and MSVC derives the ??_G scalar deleting dtor (0x00406080) from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cBattleManager::~cBattleManager()
{
}

// PS2 0x002da930
void cBattleManager::InitialiseObject()
{
    cObject::InitialiseObject();
}

const float BattleEndTime = 5.0f;         // 0x0052f430  [inferred]
const float BattleIntroTime = 5.0f;       // 0x0052f438  [inferred]
const float BattleGoMessageTime = 1.0f;   // 0x0052f43c  [inferred]

// cBattleManager::UpdateObject(float)  (OG 0x004060b0, 0x63a bytes + jump table; PS2 0x002da940, vtable slot 6) -- the
// phases of a battle: 0 set up, 1 countdown, 2 "go", 3 fight until all but one racer are out, 4 result, 5 the network
// host waits for the others, 6 wait for a button, then the menu.
int cBattleManager::UpdateObject(float dt)
{
    float time = m_stateTime + dt;
    m_stateTime = time;

    int i;
    switch (m_state) {
    case 0:
        cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
        gTheGameManager.ReinitialiseObjectsAndManagers();
        if (gpRaceData->m_mode == 2)
            gpNetworkManager->SetBroadcastingControlData(1);
        for (i = 0; i < gpRaceData->m_numRacers; i++) {
            gTheGameManager.SetHumanInputRecorded(gpRaceData->m_racers[i], 1);
            gpRaceData->m_racers[i]->FreezePlayer(1);
            m_records[i].m_score = 100.0f;
            m_records[i].m_frozen = 0;
            m_records[i].m_place = 1;
        }
        m_loserScore = -1000.0f;
        for (i = 0; i < gpRaceData->m_numRacers; i++) {
            if (gpRaceData->m_racers[i]->m_racerControl == 1)
                gTheGameManager.m_hudMgr->StartHUDOfMode7(gpRaceData->m_racers[i]);
        }
        cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
        gTheGameManager.SetCamerasActive();
        m_state = 1;
        m_stateTime = 0.0f;
        gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x153, sPoint(0.5f, 0.5f), 0.8f);
        gTheGameManager.PlayMusic(1, 1);
        cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
        break;

    case 1:
        UpdateBattleInfo();
        if (m_stateTime >= BattleIntroTime) {
            m_stateTime = 0.0f;
            m_state = 2;
            for (i = 0; i < gpRaceData->m_numRacers; i++) {
                gpRaceData->m_racers[i]->FreezePlayer(0);
                gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x154, sPoint(0.5f, 0.5f), 0.8f);
            }
            gTheGameManager.PlayMusic(1, 2);
            g_inputManager->Reset(1);
        }
        break;

    case 2:
        if (time >= BattleGoMessageTime) {
            m_stateTime = 0.0f;
            m_state = 3;
            gTheGameManager.m_secondaryMgr->m_messageBox->End();
        }
        // the fight is on already

    case 3: {
        int numOut = 0;
        for (i = 0; i < gpRaceData->m_numRacers; i++) {
            if (gpRaceData->m_racers[i]->m_cameraMode != 1) {
                if (m_records[i].m_frozen == 0) {
                    m_records[i].m_frozen = 1;
                    m_records[i].m_score = m_loserScore;
                    m_loserScore += 100.0f;
                    gpRaceData->m_racers[i]->SetRacerControl(2);
                    gTheGameManager.SetHumanInputRecorded(gpRaceData->m_racers[i], 0);
                    cNetworkControl *network = gTheGameManager.m_networkControl;
                    if ((network->m_serverState >= 7 && network->m_serverState < 10) ||
                        (network->m_clientState >= 9 && network->m_clientState < 12))
                        network->NetworkRacerFinished(gpRaceData->m_racers[i]->m_networkPlayerId);
                }
                numOut++;
            }
        }
        UpdateBattleInfo();
        if (numOut >= gpRaceData->m_numRacers - 1) {
            m_state = 4;
            m_stateTime = 0.0f;
            g_inputManager->Reset(0);
            for (i = 0; i < gpRaceData->m_numRacers; i++) {
                if (m_records[i].m_frozen == 0) {
                    gpRaceData->m_racers[i]->SetRacerControl(2);
                    gTheGameManager.SetHumanInputRecorded(gpRaceData->m_racers[i], 0);
                }
            }
            if (gpRaceData->m_mode != 2) {
                float y = 0.25f;
                if (m_records[0].m_frozen)
                    y = 0.75f;
                gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x210, sPoint(0.5f, y), 0.8f);
            } else {
                int me;
                for (i = 0; i < gpRaceData->m_numRacers; i++) {
                    if (gpRaceData->m_racers[i]->m_raceResult == 1)
                        me = i;
                }
                gTheGameManager.m_networkControl->NetworkRacerFinished(gpRaceData->m_racers[me]->m_networkPlayerId);
                if (m_records[me].m_frozen)
                    gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x211, sPoint(0.5f, 0.5f), 0.8f);
                else
                    gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x210, sPoint(0.5f, 0.5f), 0.8f);
                if (gTheGameManager.m_networkControl->m_netMode == 1)
                    m_state = 5;
            }
        }
        break;
    }

    case 5:
        if (gTheGameManager.m_networkControl->CanEndRace()) {
            m_stateTime = 0.0f;
            m_state = 4;
            g_inputManager->Reset(0);
        }
        break;

    case 4:
        if (time >= BattleEndTime) {
            if (gpRaceData->m_mode == 2) {
                if (gTheGameManager.m_networkControl->m_netMode == 2) {
                    m_state = 7;
                    m_stateTime = 0.0f;
                } else {
                    m_state = 6;
                    m_stateTime = 0.0f;
                }
            } else {
                m_state = 6;
                m_stateTime = 0.0f;
            }
        }
        break;

    case 6:
        if (CheckHumanRacersForButtonPress(-1)) {
            gTheGameManager.m_secondaryMgr->m_messageBox->End();
            gTheGameManager.m_hudMgr->ClearAllHUDs();
            gTheGameManager.m_secondaryMgr->StartMenu(0x29);
            m_state = 7;
            for (i = 0; i < gpRaceData->m_numRacers; i++)
                gpRaceData->m_racers[i]->FreezePlayer(1);
        }
        break;
    }
    return 1;
}

// cBattleManager::GetOpponent(cLegoRacer*)  (OG 0x004067e0, 0x2c bytes)
// Return the other racer in the session (the one that isn't `racer`).
// PS2 0x2db1f0 shape (indexed for over gpRaceData->m_racers): byte-identical.
cLegoRacer *cBattleManager::GetOpponent(cLegoRacer *racer)
{
    cLegoRacer *opp = 0;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_racers[i] != racer)
            opp = gpRaceData->m_racers[i];
    }
    return opp;
}

// cBattleManager::RestartBattle()  (OG 0x00406930, 0x25 bytes)
void cBattleManager::RestartBattle()
{
    EndBattle(0);
    m_state = 0;
    cSoundInterface::GetSoundSystem(1)->FlushCache(2);   // slot 20
}

// cBattleManager::QuitBattle()  (OG 0x00406960, 0x1b bytes)
void cBattleManager::QuitBattle()
{
    EndBattle(1);
    gTheGameManager.m_gameMode = 2;
    gTheGameManager.m_stateStarted = 0;
}

// cBattleManager::GetFightPosition(cLegoRacer*)  (OG 0x00406980, 0x36 bytes)
// Find racer in the session list and return its awarded place. PS2 0x2db490 shape: byte-identical.
int cBattleManager::GetFightPosition(cLegoRacer *racer)
{
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_racers[i] == racer)
            return m_records[i].m_place;
    }
    return 0;
}

// cBattleManager::CheckHumanRacersForButtonPress(int)  (OG 0x00406810, 0x6f bytes; PS2 0x002db240) -- return 1
// if any ACTIVE human racer (player-record active flag @+0x58, stride 0x344) is holding a control bit in the
// `button` mask; else fall through to the secondary manager's all-controllers poll. The per-racer control mask
// is a BIG-ENDIAN u16 read from GetControlData(1) (ctrl[0]<<8 | ctrl[1]). The session base + count are RELOADED
// from gpRaceData on every iteration (aliased across GetControlData). Dead `this`.
// Counted loop as in the PS2 twin (a hand-lowered do-while was the old session-scan "register floor").
int cBattleManager::CheckHumanRacersForButtonPress(int button)
{
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_players[i].m_control == 1) {
            unsigned char *ctrl = (unsigned char *)gpRaceData->m_racers[i]->GetControlData(1);
            if (button & ((ctrl[0] << 8) | ctrl[1]))
                return 1;
        }
    }
    return gTheGameManager.m_secondaryMgr->GetButtonPressed(1);
}

// cBattleManager::EndBattle(int)  (OG 0x00406880, 0xa7 bytes; PS2 EndBattle__14cBattleManagerFi
// 0x002db300) -- tear the battle down: close the message box, clear the HUDs, drop the split-screen view
// when the session is in mode 2, then notify and freeze every racer, park the manager state at 8,
// deactivate all weapons, optionally destroy the track, and stop the music.
// The racer loop's induction is the OFFSET (esi starts at 0x28 and steps +4) indexing the session base,
// and the session pointer is RELOADED from 0x0053e3c0 on every use -- both as the OG has them.
void cBattleManager::EndBattle(int destroyTrack)
{
    gTheGameManager.m_secondaryMgr->m_messageBox->End();
    gTheGameManager.m_hudMgr->ClearAllHUDs();
    if (gpRaceData->m_mode == 2)
        gpNetworkManager->SetBroadcastingControlData(0);

    int i = 0;
    if (gpRaceData->m_numRacers > 0) {
        do {
            // SOLE RESIDUAL (1 insn): the OG encodes the SIB with the OFFSET as the base and the
            // session pointer as the index (`mov ecx,[esi+eax]`); ours emits `[eax+esi]`.
            // Writing the addition offset-first was TRIED and changes nothing -- MSVC
            // canonicalises it, so the SIB operand order is not source-steerable here.
            ((cBattleRacer *)gpRaceData->m_racers[i])->EndBattleNotify();
            gpRaceData->m_racers[i]->FreezePlayer(1);   // 0x004496a0 attested
            i++;
        } while (i < gpRaceData->m_numRacers);
    }

    m_state = 8;
    gTheGameManager.m_weaponsMgr->DeActivateAllWeapons();
    if (destroyTrack != 0)
        gTheGameManager.DestroyTrack();
    gTheGameManager.StopMusic();
}

// The ranking pass starts from -1100.0f, lower than any real score.

// cBattleManager::UpdateBattleInfo()  (OG 0x00406710, 0xc1; PS2 UpdateBattleInfo__14cBattleManagerFv
// 0x2db0e0) -- body-confirmed. Rebuild the battle scoreboard. The per-racer records live at +0x60,
// stride 0xc: score (+0x00), a "score is frozen" flag (+0x04), and the awarded place (+0x08).
// PASS 1 clears every place to -1 and, for racers whose score is not frozen, recomputes it as the
// ratio of two fields on the racer's +0x1e8 sub-object (+0x2bc / +0x2b0).
// PASS 2 is a repeated selection: find the highest-scoring racer that has no place yet, award it the
// next place (1, 2, 3, ...), and repeat until none is left unplaced.
// Shape from PS2 0x2db0e0: two counted for-loops over m_records[i] (no walking pointer), an unrotated
// while(true) around the selection pass, locals declared hi/best/found, set in that order.
void cBattleManager::UpdateBattleInfo()
{
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        m_records[i].m_place = -1;
        if (m_records[i].m_frozen == 0) {
            cLegoCar *car = (cLegoCar *)gpRaceData->m_racers[i]->m_mobile;
            m_records[i].m_score = car->chassisHp / car->f_2b0;
        }
    }
    int place = 1;
    while (1) {
        float hi = -1100.0f;
        int best  = 0;
        int found = 0;
        for (int k = 0; k < gpRaceData->m_numRacers; k++) {
            if (m_records[k].m_place < 0 && hi < m_records[k].m_score) {
                hi    = m_records[k].m_score;
                best  = k;
                found = 1;
            }
        }
        if (found == 0)
            break;
        m_records[best].m_place = place;
        place++;
    }
}
