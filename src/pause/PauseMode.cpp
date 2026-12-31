// Pause Mode.cpp -- LEGO Racers 2's side of the pause mode: when to pause and what the pause menu does.

#include "PauseMode.h"
#include "GameControl.h"
#include "RaceControl.h"
#include "BattleManager.h"
#include "BonusGames.h"
#include "Foyer.h"
#include "EventList.h"
#include "LegoRacer.h"
#include "NetworkControl.h"
#include "Overlay.h"
#include "ReverbArea.h"
#include "ScreenFades.h"
#include "Secondaries.h"
#include "SecondaryControls.h"
#include "SecondaryEffectsManager.h"
#include "LegoCheats.h"
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"

// cLegoPauseDetector::UpdateObject(float) (PC 0x0040b4e0, PS2 0x002db500): pause when a player or the
// keyboard asks for it, as long as the current game state allows it.
int cLegoPauseDetector::UpdateObject(float /*dt*/)
{
    if (gpRaceData->m_mode == 2)
        return UpdateNetworkRace();     // port: retail 0
    if (g_pauseMode.m_active)
        return 0;
    if (g_pauseMode.IsPauseTimeBlockOn())
        return 0;

    int ret = 0;
    int canPause = 0;
    switch (gTheGameManager.m_gameMode) {
    case 4:
        if (gTheGameManager.m_raceMgr->m_restartArg == 0 && gTheGameManager.m_raceMgr->m_state >= 1
            && gTheGameManager.m_raceMgr->m_state <= 2 && gpRaceData->m_gameMode != 8)
            canPause = 1;
        break;
    case 5:
        if (gTheGameManager.m_battleMgr->m_state == 3)
            canPause = 1;
        break;
    case 6:
        if (gTheGameManager.m_bonusGameMgr->statePhase == 2)
            canPause = 1;
        break;
    case 3:
        if (gTheGameManager.m_foyerMgr->m_state == 1 && gTheGameManager.m_secondaryMgr->m_state != 2)
            canPause = 1;
        break;
    }
    if (cEventList::m_bAnyScriptActive)
        canPause = 0;
    if (gTheGameManager.m_secondaryFxMgr->m_effect->m_state != 0)
        canPause = 0;

    if (gTheGameManager.m_secondaryMgr->m_state == 9 && canPause) {
        int pressed = 0;
        cObject *presser = 0;
        for (int i = 0; i < gpRaceData->m_numRacers; i++) {
            cLegoRacer *racer = gpRaceData->m_racers[i];
            if (racer && racer->m_raceResult == 1
                && (racer->GetEdgeControlData(0)->buttonEdge & 0x200)) {
                pressed = 1;
                presser = racer;
                break;
            }
        }
        cSecondaryManager *secondaries = gTheGameManager.m_secondaryMgr;
        if (secondaries->m_controls->KeyboardPauseButtonPressed()) {
            pressed = 1;
            presser = secondaries;
        }
        if (pressed) {
            g_pauseMode.PauseGame(presser);
            ret = 1;
        }
    }
    return ret;
}

// Port: nobody can stop the race of the others, so in retail there is no menu and no way out. Here it opens while the race goes on, also for somebody who has
// finished and waits. It has to be away before the menu after the race comes.
static bool CanOpenRaceMenu()
{
    const bool isGuest = gTheGameManager.m_networkControl->m_netMode == 2;
    if (gTheGameManager.m_gameMode == 4) {
        const int state = gTheGameManager.m_raceMgr->m_state;
        return state == 1 || state == 2 || state == 5 || (state == 8 && isGuest);
    }
    if (gTheGameManager.m_gameMode == 5) {
        const int state = gTheGameManager.m_battleMgr->m_state;
        return state == 3 || state == 5 || (state == 7 && isGuest);
    }
    return false;
}

int cLegoPauseDetector::UpdateNetworkRace()
{
    cSecondaryManager &secondaries = *gTheGameManager.m_secondaryMgr;
    if (!CanOpenRaceMenu()) {
        secondaries.CloseRaceMenu();
        return 0;
    }
    if (secondaries.m_state != 9 || cEventList::m_bAnyScriptActive || gTheGameManager.m_secondaryFxMgr->m_effect->m_state != 0
        || g_pauseMode.IsPauseTimeBlockOn() || !secondaries.GetButtonPressed(0x40))
        return 0;
    secondaries.OpenRaceMenu();
    return 1;
}

// cLegoPauseController::Initialise() (PC 0x0040b670, PS2 0x002db770)
void cLegoPauseController::Initialise()
{
    cPauseModeController::Initialise();
}

// cLegoPauseController::ShutDown() (PC 0x0040b680, PS2 0x002db780)
void cLegoPauseController::ShutDown()
{
    if (m_overlay) {
        m_overlay->Free();
        m_overlay = 0;
    }
    cPauseModeController::ShutDown();
}

// cLegoPauseController::UpdatePauseMode(float) (PC 0x0040b6a0, PS2 0x002db7d0): the base controller ticks
// first; a network game hands the frame to its network control, a local game drives the secondary menus.
// PS2 shape: the load/save test is a bool local (bVar1), which is what puts UpdateLoadSave in the fall-through.
void cLegoPauseController::UpdatePauseMode(float dt)
{
    cPauseModeController::UpdatePauseMode(dt);
    if (gTheGameManager.m_networkControl->m_netMode != 3) {
        gTheGameManager.m_networkControl->UpdateObject(dt);
    } else {
        cSecondaryManager *secondaries = gTheGameManager.m_secondaryMgr;
        bool loadSave = secondaries->m_state == 3 || secondaries->m_state == 4;
        if (loadSave)
            secondaries->UpdateLoadSave(dt);
        else
            secondaries->UpdateMenu(0, dt);
    }
}

// cLegoPauseController::BeginPauseMode(cObject*) (PC 0x0040b6f0, PS2 0x002db870): clear the controls, open
// the pause menu and put the dark overlay layer over the game.
void cLegoPauseController::BeginPauseMode(cObject *obj)
{
    cPauseModeController::BeginPauseMode(obj);
    m_controls.buttons = m_controls.buttonEdge = m_controls.analog = m_controls.analogEdge = 0;
    gTheGameManager.m_secondaryMgr->StartMenu(gTheGameManager.m_gameMode == 3 ? 0x24 : 0x23);
    if (!m_overlay) {
        sOverlayProps props;
        props.clip[0] = sPoint(0.0f, 0.0f);
        props.clip[1] = sPoint(1.0f, 1.0f);
        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = sPoint(1.0f, 1.0f);
        props.colour = cBGRA(0xff, 0xff, 0xff, 0x80);
        props.texture.m_handle = -1;
        props.texture.m_uv[0].u = 0.0f;
        props.texture.m_uv[0].v = 1.0f;
        props.texture.m_uv[1].u = 1.0f;
        props.texture.m_uv[1].v = 0.0f;
        props.i44 = 5;
        m_overlay = gOverlayManager.GetOverlay(props);
        m_overlay->SetLayer(0);
    }
    gTheGameManager.m_reverbAreaMgr->EnterPauseMode();
    g_controlInterface->field68 = 0;
}

// cLegoPauseController::EndPauseMode() (PC 0x0040b850, PS2 0x002dba30): the mirror cheat may have been
// toggled in the pause menu, so pass it on to the renderer and the controls.
void cLegoPauseController::EndPauseMode()
{
    gTheGameManager.m_reverbAreaMgr->ExitPauseMode();
    if (m_overlay) {
        m_overlay->Free();
        m_overlay = 0;
    }
    g_pauseMode.SetTimeBlock(0.3f);
    int mirrored = gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatMirrorMode);
    gpRenderer->SetMirrored(mirrored);
    g_controlInterface->field68 = mirrored;
    cPauseModeController::EndPauseMode();
}
