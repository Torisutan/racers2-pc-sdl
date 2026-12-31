// NetworkPlay.cpp -- see NetworkPlay.h. Not in the original.
#include "NetworkPlay.h"
#include "AISystem.h"
#include "BattleManager.h"
#include "CmdLine.h"
#include "DemoMode.h"
#include "GameControl.h"
#include "GameData.h"
#include "GenMobile.h"
#include "LegoRacer.h"
#include "MenuCtor.h"
#include "NetworkControl.h"
#include "NetworkManager.h"
#include "PlatformInput.h"
#include "RaceControl.h"
#include "Secondaries.h"
#include <stdio.h>
#include <stdlib.h>

enum { KEY_WEAPON = 0x02, KEY_ENTER = 0x1c, KEY_UP = 0xc8, KEY_LEFT = 0xcb, KEY_RIGHT = 0xcd, KEY_DOWN = 0xd0 };

static void HoldKey(int key, bool down)
{
    static bool held[PLATFORM_KEYS];
    if (held[key] == down)
        return;
    held[key] = down;
    if (!PlatformSendKey(key, down)) {
        fprintf(stderr, "/autodrive: SDL did not take a key\n");
        _Exit(4);
    }
}

// Released for some steps, then pressed for some: the menus want both. The key is chosen anew each time.
static int s_pressed = 0, s_pressSteps = 0;

static bool IsPressing()
{
    if (s_pressSteps == 0)
        return false;
    s_pressSteps--;
    HoldKey(s_pressed, s_pressSteps >= 10);
    return true;
}

static void PressKey(int key)
{
    s_pressed = key;
    s_pressSteps = 20;
}

static bool IsHost() { static const bool is = CmdLine_HasArg("/host") != 0; return is; }
static bool IsClient() { static const bool is = CmdLine_HasArg("/join") != 0; return is; }
static bool IsDriving() { static const bool is = CmdLine_HasArg("/autodrive") != 0; return is; }

int NetworkPlay_Active() { return IsDriving(); }

static void ChooseRace()
{
    const sDemoEntry &race = Demos[CmdLine_HasArg("/demo") ? (unsigned)CmdLine_GetArgInt("/demo") % 5 : 0];
    gpRaceData->m_mode = 2;
    gpRaceData->m_gameMode = CmdLine_HasArg("/drive") ? CmdLine_GetArgInt("/drive") : 0;
    gpRaceData->m_world = race.a;
    gpRaceData->m_track = race.b;
    const int laps = CmdLine_HasArg("/laps") ? CmdLine_GetArgInt("/laps") : 0;
    if (laps > 0)
        gpGameData->m_laps[race.a][race.b - 1] = laps;
    if (gpRaceData->m_gameMode == 2) {          // a league: this race, the same one again, and the next world
        gpRaceData->m_numLeagueRaces = 3;
        for (int i = 0; i < 3; i++) {
            const sDemoEntry &entry = Demos[i == 2 ? (race.a + 1) % 5 : race.a];
            gpRaceData->m_leagueKind[i] = entry.a;
            gpRaceData->m_leagueTrack[i] = entry.b;
            gpRaceData->m_leagueLaps[i] = laps > 0 ? laps : 1;
        }
    }
    const int car = CmdLine_HasArg("/car") ? CmdLine_GetArgInt("/car") : 0;
    gpRaceData->m_players[0].m_carData = *gTheGameManager.m_secondaryMgr->m_carCreationData[(unsigned)car % 45];
}

static void PlayLobby()
{
    static bool hasBegun = false;
    cNetworkControl &network = *gTheGameManager.m_networkControl;
    cMenuManager &menus = *gTheGameManager.m_menuMgr;
    if (!hasBegun) {
        if (gTheGameManager.m_demoMgr->m_state != 1)        // the first menu is not there yet
            return;
        ChooseRace();
        network.m_netMode = IsHost() ? 1 : 2;
        if (CmdLine_HasArg("/public"))
            gpNetworkManager->SetGames(NET_GAMES_PUBLIC);
        if (IsClient())
            network.StartClient();
        hasBegun = IsClient() || network.StartServer();     // 0: the ports are taken, so again in the next step
        if (hasBegun && IsHost())
            menus.PushMenu(0x17, -1, 0);
    } else if (network.m_serverState == 2) {
        int withData = 0;
        for (const sNetPlayer &player : network.m_players)
            withData += player.m_id != -1 && player.m_dataFlags == 7;
        static bool isAgain = false;
        const int wanted = CmdLine_GetArgInt(isAgain && CmdLine_HasArg("/more") ? "/more" : "/host");       // others can come in the lobby
        if (menus.m_currentMenu == 0x17 && menus.m_fadePhase == 0 && withData >= wanted && network.m_numPlayers >= wanted) {
            if (isAgain && CmdLine_HasArg("/later"))        // other laps for the races after the first visit to the lobby
                gpGameData->m_laps[gpRaceData->m_world][gpRaceData->m_track - 1] = CmdLine_GetArgInt("/later");
            isAgain = true;
            network.ServerStartingPreRace();
        }
    } else if (network.m_clientState == 1 && network.m_numServers > 0) {
        if (network.ConnectToServer(0))
            menus.PushMenu(0x17, -1, 0);
    }
}

// Along the line of the computer drivers, but only from what everybody can see: nothing of the race may change by it.
static void Drive()
{
    const cLegoRacer *own = 0;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_players[i].m_control == 1)
            own = gpRaceData->m_racers[i];
    }
    if (own == 0 || own->m_mobile == 0 || own->m_aiSupervisor == 0 || own->m_aiSupervisor->m_i58 == 0)
        return;
    const Vector position = *own->m_mobile->GetPosition();
    Vector heading, side;
    own->m_mobile->GetRotationMat()->GetColumn(2, heading);
    own->m_mobile->GetRotationMat()->GetColumn(0, side);
    cAISection *section = own->m_aiSupervisor->m_sections[0];
    int node = 0;
    own->m_aiSupervisor->FindWhereIAm(&section, &node, position);
    static bool isForwards = true;
    if (gTheGameManager.m_raceMgr->m_state == 1) {      // on the grid all look the right way
        const Vector &line = section->m_nodes[node].dir;
        isForwards = line.x * heading.x + line.z * heading.z >= 0.0f;
    }
    const float width = section->m_nodes[node].leftWidth + section->m_nodes[node].rightWidth;
    Vector aim = section->m_nodes[node].pos;
    aim -= position;
    aim *= width > 1.0f ? 1.0f / width : 1.0f;
    Vector ahead;
    own->m_aiSupervisor->GetAverageCurve(&section, &node, position, isForwards, ahead, 0, heading);
    aim += ahead;
    const cCheckPointSupervisor &points = *gTheGameManager.m_raceMgr->m_checkPoints;
    const int next = own->m_checkPointInfo->m_nextCheckPoint;
    static int alongLine = 0;       // after standing against something
    if (alongLine > 0)
        alongLine--;
    else if (next > 0 && !own->m_checkPointInfo->HasFinished()) {      // the line leaves out a checkpoint in places
        Vector point = points.m_checkPoints[next - 1]->m_polygon.centre;
        point -= position;
        point.y = 0.0f;
        const float distance = point.GetLength();
        if (distance > 1.0f && distance < 100.0f && point.x * heading.x + point.z * heading.z > distance * 0.6f) {
            aim = point;
            aim *= 1.0f / distance;
        }
    }
    const float turn = aim.x * side.x + aim.z * side.z, forward = aim.x * heading.x + aim.z * heading.z;

    static Vector lastPlace(0.0f, 0.0f, 0.0f);
    static int slow = 0, back = 0, times = 0;
    Vector moved = position;
    moved -= lastPlace;
    if (gTheGameManager.m_raceMgr->m_state != 2 || moved.GetLengthSquared() > 9.0f) {
        lastPlace = position;
        slow = 0;
    }
    if (++slow > 70) {
        times++;
        back = 40 + times % 3 * 30;
        alongLine = 200;
        slow = 0;
    }
    const bool isBack = back > 0;
    back -= isBack;
    const bool isRight = turn > 0.12f || (forward < 0.0f && turn > 0.0f), isLeft = turn < -0.12f || (forward < 0.0f && turn <= 0.0f);
    HoldKey(KEY_UP, !isBack);
    HoldKey(KEY_DOWN, isBack);
    const bool isSwapped = isBack && times % 4 != 0;
    HoldKey(KEY_LEFT, isSwapped ? isRight : isLeft);
    HoldKey(KEY_RIGHT, isSwapped ? isLeft : isRight);
}

// In a battle: at the nearest of the others who is still in it, and firing whatever the car has picked up on the way.
static void Fight()
{
    const cLegoRacer *own = 0;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_players[i].m_control == 1)
            own = gpRaceData->m_racers[i];
    }
    if (own == 0 || own->m_mobile == 0)
        return;
    const Vector position = *own->m_mobile->GetPosition();
    Vector aim(0.0f, 0.0f, 0.0f), heading, side;
    own->m_mobile->GetRotationMat()->GetColumn(2, heading);
    own->m_mobile->GetRotationMat()->GetColumn(0, side);
    float nearest = 0.0f;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        const cLegoRacer *other = gpRaceData->m_racers[i];
        if (other == own || other->m_mobile == 0 || other->m_cameraMode != 1)
            continue;
        Vector way = *other->m_mobile->GetPosition();
        way -= position;
        const float distance = way.GetLengthSquared();
        if (nearest == 0.0f || distance < nearest) {
            nearest = distance;
            aim = way;
        }
    }
    const float turn = aim.x * side.x + aim.z * side.z, forward = aim.x * heading.x + aim.z * heading.z;
    static int steps = 0;
    steps = (steps + 1) % 200;
    const bool isBack = steps > 170;            // away from walls and from the other car
    HoldKey(KEY_UP, !isBack);
    HoldKey(KEY_DOWN, isBack);
    HoldKey(KEY_RIGHT, turn > forward * 0.1f && turn > 0.0f);
    HoldKey(KEY_LEFT, -turn > forward * 0.1f && turn < 0.0f);
    HoldKey(KEY_WEAPON, steps % 20 < 10);
}

static void ReleaseKeys()
{
    static const int keys[] = { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_WEAPON };
    for (const int key : keys)
        HoldKey(key, false);
}

// "/after 105": what the host chooses after the first race, the second and so on: 1 the same again, 0 the next one of the league, 5 the end. Then nothing.
static void ChooseAfterwards()
{
    static char choices[32];
    static int next = -1;
    if (next == -1) {
        next = 0;
        if (!CmdLine_HasArg("/after") || !CmdLine_GetArgValue("/after", choices, sizeof(choices)))
            choices[0] = 0;
    }
    if (choices[next] == 0)
        return;
    const cMenuManager &menus = *gTheGameManager.m_menuMgr;
    if (menus.m_nextMenu != 0x29) {             // "press a key"
        PressKey(KEY_ENTER);
        return;
    }
    if (menus.m_currentMenu != 0x29 || menus.m_fadePhase != 0)
        return;
    const bool isChosen = menus.m_stack[menus.m_depth - 1].item == choices[next] - '0';
    PressKey(isChosen ? KEY_ENTER : KEY_DOWN);
    next += isChosen;
}

void NetworkPlay_Step()
{
    if (!IsHost() && !IsClient() && !IsDriving())
        return;
    if (IsPressing())
        return;
    if (gTheGameManager.m_gameMode == 0) {
        if (IsHost() || IsClient())
            PlayLobby();
        return;
    }
    if (!IsDriving())
        return;
    const bool isRace = gTheGameManager.m_gameMode == 4 && gTheGameManager.m_raceMgr != 0;
    const bool isBattle = gTheGameManager.m_gameMode == 5 && gTheGameManager.m_battleMgr != 0;
    if (isRace && (gTheGameManager.m_raceMgr->m_state == 1 || gTheGameManager.m_raceMgr->m_state == 2)) {
        Drive();
        return;
    }
    if (isBattle && (gTheGameManager.m_battleMgr->m_state == 2 || gTheGameManager.m_battleMgr->m_state == 3)) {
        Fight();
        return;
    }
    ReleaseKeys();
    if ((IsHost() || gTheGameManager.m_networkControl->m_netMode == 1) && ((isRace && (gTheGameManager.m_raceMgr->m_state == 6 || gTheGameManager.m_raceMgr->m_state == 8)) ||
                     (isBattle && (gTheGameManager.m_battleMgr->m_state == 6 || gTheGameManager.m_battleMgr->m_state == 7))))
        ChooseAfterwards();
}
