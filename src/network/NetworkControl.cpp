// Network Control.cpp — cNetworkControl clean (non-I/O) methods (PC reconstruction).
// PS2 oracle: Network Control.cpp. See include/NetworkControl.h. Backend: base.

#include "Timing.h"   // gpTimer
#include <stdio.h>
#include "Random.h"   // cRandomWrapper::GetRandomWrapper() @0x004b99b0 -- the canonical static getter
#include "NetworkControl.h"
#include "NetMessages.h"
#include "FMemset.h"   // fmemset -- the engine's fast fill
#include "PlayerName.h"   // sPlayerName — the 20-byte payload BroadcastMyName sends
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"

#include <string.h>
#include <iterator>
#include "CmdLine.h"
#include "Secondaries.h"
#include "GameData.h"   // gpGameData @0x0053e3bc + gpRaceData @0x0053e3c0 (both oracle-attested)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "LegoRacer.h"     // cLegoRacer::m_networkPlayerId / SetRacerControl
#include "MenuCtor.h"      // cMenuManager::PopMenu
#include "DebugHandling.h"
#include "PlatformTime.h"
#include "NetworkTexts.h"
#include "RaceDataSum.h"

static const unsigned int ASK_AGAIN = 1000;     // milliseconds
static const unsigned int LONGEST_WAIT = 10000; // for the data of a player, and then for the news that a player has those of the others
static const unsigned int LONGEST_STEP = 100;   // counts at most for one step, so that a pause of this computer is nobody's fault
static bool               HadCompany;           // when the host prepared the race

// The lap-count trace. Ours carried a
// TRAILING NEWLINE the image does not have: "Server thinks there are %d laps\n" occurs 0 times,
// "Server thinks there are %d laps" exactly once at 0x005491d0 (pushed at 0x00494c07).

// cNetworkControl::cNetworkControl(sInitNetworkControl*)  (OG 0x004935b0, 0xc2; PS2 0x303a40) -- cObject base
// with eObjType(9); idle defaults (neither server nor client: mode 3, server state 0xb, client state 0xd), the
// default server name, the chat handler, the 8 empty player records, race settings -1 -- and only then the
// "initialised" flag (stored 0 first by its mem-initializer, then 1 at the very end of the body).
cNetworkControl::cNetworkControl(sInitNetworkControl *init)
    : cObject(9, init, 0), m_initialised(0), m_netMode(3), m_serverState(0xb), m_clientState(0xd),
      m_serverName("TEST SERVER"), m_timer(0), m_gameMode(-1), m_raceSetting27f4(-1), m_raceSetting27f8(-1),
      m_unk2a84(0)
{
    m_connectTimeout = 0.0f;   // the port: unset in retail, like the next two
    m_numServers = 0;
    m_forceEndRace = 0;
    ClearNetPlayerData();      // port: retail leaves the records unset too, and then no player gets one
    m_initialised = 1;
}

// PS2 0x00303bd0
void cNetworkControl::ShutDownObject()
{
    gpNetworkManager->Shutdown();       // port: retail never starts it
    cObject::ShutDownObject();
}

// Port: from the command line or settings.ini, which somebody may have changed while the game runs. 0 = there is none.
int cNetworkControl::ReadServer()
{
    char name[256];
    if (!(CmdLine_HasArg("/server") ? CmdLine_GetArgValue("/server", name, sizeof(name)) : cGameManager::ReadSettingText("Network", "Server", name, sizeof(name))))
        name[0] = 0;
    gpNetworkManager->SetServer(name);
    return gpNetworkManager->HasServer();
}

// PS2 0x00303be0
void cNetworkControl::InitialiseObject()
{
    cObject::InitialiseObject();
    // Port: retail never does this, so its network game cannot be reached. No socket is opened before a game is looked for or opened.
    gpNetworkManager->Initialise(MessageHandlerPassthrough, REACH_NETWORK, GetRaceDataSum);
    char address[256];
    if (CmdLine_GetArgValue("/address", address, sizeof(address)))
        gpNetworkManager->SearchOnlyAt(address);
    ReadServer();
    ReadRaceOptions();
    if (CmdLine_GetArgValue("/code", address, sizeof(address)) && !gpNetworkManager->SearchForCode(address))
        MyPrintf("Network: %.100s is not a code\n", address);
    m_initialised = 7;
}

// cNetworkControl::GetMyDataFromGameManager()  (OG 0x00494b20, 0x1a4; PS2
// GetMyDataFromGameManager__15cNetworkControlFv 0x305980) -- body-confirmed.
// Find this station's own player record (the 0x334-stride table at +0xe50, matched on the local player
// id), then refill it from the race data: four scalars at +0xe80, the 0x2f4-byte appearance block at
// +0xe90, and five dwords lifted out of the game data at +0xe54. When this station is the SERVER
// (+0x5c == 1) it also republishes the race settings, and for game mode 2 copies three parallel
// per-entry arrays out of the race data. Finally the record is stamped ready (+0xe70 = 7).
void cNetworkControl::GetMyDataFromGameManager()
{
    // Our own record; -1 (the record before the table) when this station is not in it.
    int idx = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());

    m_players[idx].m_character = gpRaceData->m_players[0].m_character;
    memcpy(&m_players[idx].m_carData, &gpRaceData->m_players[0].m_carData, 0x2f4);
    m_players[idx].m_name = gpGameData->m_names[0];

    if (m_netMode == 1) {
        m_gameMode = gpRaceData->m_gameMode;
        m_raceSetting27f8 = gpRaceData->m_gameMode == 3 ? 1 : gpRaceData->m_track;     // port: a battle has no track, and retail takes the one of the last race
        m_raceSetting27f4 = gpRaceData->m_world;
        m_laps = gpGameData->m_laps[gpRaceData->m_world][m_raceSetting27f8 - 1];
        MyPrintf("Server thinks there are %d laps", m_laps);
        if (m_gameMode == 2) {
            m_numEntries = gpRaceData->m_numLeagueRaces;
            for (int i = 0; i < m_numEntries; i++) {
                m_entryC[i] = gpRaceData->m_leagueLaps[i];
                m_entryA[i] = gpRaceData->m_leagueKind[i];
                m_entryB[i] = gpRaceData->m_leagueTrack[i];
            }
            m_laps = gpRaceData->m_leagueLaps[0];
        }
        m_catchUp = gpGameData->m_iA4 != 0;
        ReadRaceOptions();
    }
    m_players[idx].m_dataFlags = 7;
}

// Port: retail has no options for a network race. The computer drivers and their strength are kept in settings.ini, the rest where it is kept
// without a network.
void cNetworkControl::ReadRaceOptions()
{
    int value;
    m_numComputers = cGameManager::ReadSetting("Network", "ComputerDrivers", &value) && value > 0 ? (value < MOST_RACERS ? value : MOST_RACERS - 1) : 0;
    m_strength = cGameManager::ReadSetting("Network", "Strength", &value) && value >= 0 && value < NET_STRENGTHS ? value : (int)NET_STRENGTH_MEDIUM;
}

bool cNetworkControl::HasRaceOption(eRaceOption option) const
{
    return option == RACE_OPTION_LAPS ? m_gameMode == 0 : m_gameMode != 3;      // each race of a league has its own laps, and a battle has none of all this
}

int cNetworkControl::GetRaceOption(eRaceOption option) const
{
    switch (option) {
    case RACE_OPTION_COMPUTERS: return m_numComputers;
    case RACE_OPTION_STRENGTH:  return m_strength;
    case RACE_OPTION_CATCH_UP:  return m_catchUp;
    case RACE_OPTION_LAPS:      return m_laps;
    case RACE_OPTIONS:          break;
    }
    return 0;
}

// By the host in the lobby. After the last value comes the first again.
void cNetworkControl::ChangeRaceOption(eRaceOption option, int step)
{
    const int MOST_LAPS = 5;            // as the page of the laps without a network
    if (m_netMode != 1 || !HasRaceOption(option))
        return;
    const auto Next = [step](int value, int first, int last) { return value + step > last ? first : value + step < first ? last : value + step; };
    switch (option) {
    case RACE_OPTION_COMPUTERS:
        m_numComputers = Next(m_numComputers, 0, MOST_RACERS - 1);
        cGameManager::WriteSetting("Network", "ComputerDrivers", m_numComputers);
        break;
    case RACE_OPTION_STRENGTH:
        m_strength = Next(m_strength, 0, NET_STRENGTHS - 1);
        cGameManager::WriteSetting("Network", "Strength", m_strength);
        break;
    case RACE_OPTION_CATCH_UP:
        m_catchUp = gpGameData->m_iA4 = Next(m_catchUp, 0, 1);
        break;
    case RACE_OPTION_LAPS:
        m_laps = gpGameData->m_laps[m_raceSetting27f4][m_raceSetting27f8 - 1] = Next(m_laps, 1, MOST_LAPS);
        break;
    case RACE_OPTIONS:
        return;
    }
    for (const sNetPlayer &player : m_players) {
        if (player.m_id != -1 && player.m_id != gpNetworkManager->GetLocalPlayerGameID())
            SendRaceInfo(player.m_id);
    }
}

float cNetworkControl::GetStrengthFactor() const
{
    static const float Factors[NET_STRENGTHS] = { 0.6f, 1.0f, 1.4f };
    return Factors[m_strength];
}

// cNetworkControl::GetPlayerName(int)  (OG 0x00494cd0, 0x34 bytes)
// Port: the name of the idx-th player who is there. Retail takes the idx-th record, and there are gaps when somebody has left.
sPlayerName *cNetworkControl::GetPlayerName(int idx)
{
    for (sNetPlayer &player : m_players) {
        if (player.m_id != -1 && (player.m_dataFlags & 1) && idx-- == 0)
            return &player.m_name;
    }
    return 0;
}

// cNetworkControl::NeitherServerNorClient()  (OG 0x00493970, 0x16 bytes)
void cNetworkControl::NeitherServerNorClient()
{
    m_netMode = 3;
    gTheGameManager.m_secondaryMgr->m_messageBox->ShutDown();
}

// This TU used to declare a uniquely-named view (`struct cTextStringFree { void Free(); };`) to reach
// cTextString::Free 0x004b3920 "without redefining cTextString". Including the spine header never was a
// redefinition, and the view was not free: it minted a SECOND mangled name for that one function
// (?Free@cTextStringFree@@... alongside ?Free@cTextString@@...). Collapsed 2026-07-30 -- one of 6 such
// duplicate method symbols found by tools/method_alias_sweep.py.
#include "Overlay.h"   // cTextString (spine owner) -- Free 0x004b3920

// 0x00423a00 MOVED OUT 2026-09-02 (tick 197). It was defined here as `cStringThing::FreeStrings` and was
// byte-DONE and gate-green -- but `cStringThing` appears NOWHERE IN LR2.MAP, so the class was invented,
// and this was never its TU. It is a cMessageBox teardown method (it Free()s the two cTextString slots
// that the byte-matched cMessageBox ctor nulls) and now lives in src/messagebox/MessageBox.cpp.
// NeitherServerNorClient above still calls it, through the cMessageBox view in NetworkControl.h.
//
// WORTH KEEPING AS A LESSON: a green golden validates CODEGEN, never NAMING, so no byte gate could have
// found this. What found it was a bank-script pre-flight assertion firing on prose in an unrelated tick.

// cNetworkControl::UpdateServerList()  (OG 0x00493990, 0x22 bytes)
void cNetworkControl::UpdateServerList()
{
    m_numServers = 5;
    gpNetworkManager->GetSessions(m_serverList, m_numServers);
}

// cNetworkControl::ClearNetPlayerData()  (OG 0x004936d0, 0x6e bytes) — reset all 8 player records.
void cNetworkControl::ClearNetPlayerData()
{
    for (int i = 0; i < NET_MOST_PLAYERS; i++) {
        fmemset(&m_players[i], 0, sizeof(sNetPlayer));
        m_players[i].m_id = -1;
        m_players[i].m_finished = 0;
        m_players[i].m_deathTime = 0xffffffffu;
    }
}

// cNetworkControl::StartClient()  (OG 0x004938f0, 0x3a bytes) — LAN session state machine: kick the net
// manager's client-connect slot, set state=1 + the retry timer (5.0f), refresh the server list, then pump
// the manager once. Transport-independent (the net-manager vcalls reach the dormant DirectPlay backend).
int cNetworkControl::StartClient()
{
    gpNetworkManager->EnumerateSessions();
    m_clientState = 1;
    m_timer = 5.0f;
    UpdateServerList();
    gpNetworkManager->SetDeadPlayerCallback(0);
    return 1;
}

// cNetworkControl::StopServer()  (OG 0x004938b0, 0x38 bytes) — close the server, pump once, wipe the player
// table, clear state, then shut down the service provider.
void cNetworkControl::StopServer()
{
    gpNetworkManager->CloseServer();
    gpNetworkManager->SetDeadPlayerCallback(0);
    ClearNetPlayerData();
    m_serverState = 0;
    gpNetworkManager->ServerIsReady(0);
    g_controlInterface->SetInputDelay(0);       // port, also in StopClient: a race alone has no delay
}

// cNetworkControl::StopClient()  (OG 0x00493930, 0x3c bytes) — if connected (state==1) disconnect, pump once,
// close the client, wipe the player table, clear state.
void cNetworkControl::StopClient()
{
    if (m_clientState == 1)
        gpNetworkManager->CancelSessionEnumeration();
    gpNetworkManager->SetDeadPlayerCallback(0);
    gpNetworkManager->CloseClient();
    ClearNetPlayerData();
    m_clientState = 0;
    g_controlInterface->SetInputDelay(0);
}

// cNetworkControl::ConnectToServer(int)  (OG 0x004939c0, 0x7a bytes) — join the selected LAN server if the
// index is in range: connect the session, set state=2, pop a centred "connecting" message box (scale 0.8),
// arm the connect timeout (10000.0f). Transport-independent apart from the two net-manager vcalls.
int cNetworkControl::ConnectToServer(int idx)
{
    if (idx >= m_numServers)
        return 0;
    gpNetworkManager->CancelSessionEnumeration();
    gpNetworkManager->ConnectToSession(idx);
    m_clientState = 2;
    sPoint pt;
    pt.x = 0.5f;
    pt.y = 0.5f;
    gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x10e, pt, 0.8f);
    m_connectTimeout = 10000.0f;
    return 1;
}

// cNetworkControl::NetworkRacerFinished(int)  (OG 0x00494d10, 0x69 bytes)
void cNetworkControl::NetworkRacerFinished(int id)
{
    int i = FindPlayer(id);
    if (m_netMode == 2 && i != -1)      // port: retail writes before the table
        m_players[i].m_finished = 1;
    if (id == gpNetworkManager->GetLocalPlayerGameID()) {
        if (m_netMode == 1) {
            m_serverState = 8;
            return;
        }
        m_clientState = 10;
    }
}

// cNetworkControl::CanEndRace()  (OG 0x00494d80, 0x52 bytes)
// True once all-but-one players have finished (or a force flag is set); then clears the finished flags.
int cNetworkControl::CanEndRace()
{
    int finished = 0;
    int i;
    for (i = 0; i < NET_MOST_PLAYERS; i++) {
        if (m_players[i].m_finished != 0)
            finished++;
    }
    if (finished != m_numPlayers - 1 && m_forceEndRace == 0)
        return 0;
    for (i = 0; i < NET_MOST_PLAYERS; i++)
        m_players[i].m_finished = 0;
    if (m_netMode == 1)
        m_serverState = 9;      // port: retail never sets it
    return 1;
}

// cNetworkControl::BroadcastSyncPulse()  (OG 0x00494ae0, 0x3f bytes)
void cNetworkControl::BroadcastSyncPulse()
{
    int msg[2];
    msg[0] = NET_MESSAGE_SYNC_PULSE;
    msg[1] = 0;
    gpNetworkManager->TransmitMessage((unsigned char *)msg, 8, 0x4b, 0, *m_tracker.GetTracker());
}

// cNetworkControl::ThatsItManGameOverManGameOver()  (OG 0x00494de0, 0x40 bytes)
void cNetworkControl::ThatsItManGameOverManGameOver()
{
    int msg[2];
    msg[0] = NET_MESSAGE_GAME_OVER;
    msg[1] = 0;
    gpNetworkManager->TransmitMessage((unsigned char *)msg, 8, 0xb, 0, *m_tracker.GetTracker());
}

// cNetworkControl::LetsGoNextRaceDriverTypePeople()  (OG 0x00494e20, 0x40 bytes)
void cNetworkControl::LetsGoNextRaceDriverTypePeople()
{
    int msg[2];
    msg[0] = NET_MESSAGE_NEXT_RACE;
    msg[1] = FindPresentRacers();       // port: retail 1
    gpNetworkManager->TransmitMessage((unsigned char *)msg, 8, 0xb, 0, *m_tracker.GetTracker());
}

// cNetworkControl::IQuiteEnjoyedThatSoLetsDoItAgain()  (OG 0x00494e60, 0x40 bytes)
void cNetworkControl::IQuiteEnjoyedThatSoLetsDoItAgain()
{
    int msg[2];
    msg[0] = NET_MESSAGE_SAME_RACE;
    msg[1] = FindPresentRacers();       // port: retail 1
    gpNetworkManager->TransmitMessage((unsigned char *)msg, 8, 0xb, 0, *m_tracker.GetTracker());
}

// cNetworkControl::LoadingComplete()  (OG 0x00494a50, 0x83 bytes; PS2 0x00305890) — announce loading-done to
// the network: seed the random-wrapper's two state words @+0x40/+0x44 with the current frame counter
// (@this+0x2b08), broadcast a 2-dword {0xc,0} "loading complete" message (type 0x13) to the local dest, then
// enter the post-load wait state (6 if we're the server @+0x5c==1, else 8) and set the timeout @+0xe4c (5.0f).
void cNetworkControl::LoadingComplete()
{
    int msg[2];
    msg[0] = NET_MESSAGE_LOADED;
    msg[1] = 0;
    cRandomWrapper *rw = cRandomWrapper::GetRandomWrapper();
    int frame = m_frameCounter;
    rw->m_netSeed[0] = (unsigned int)frame;
    rw->m_netSeed[1] = (unsigned int)frame;
    gpNetworkManager->TransmitMessage((unsigned char *)msg, 8, 0x13, 0, *m_tracker.GetTracker());
    if (m_netMode == 1)
        m_serverState = 6;
    else
        m_clientState = 8;
    m_timer = 5.0f;
}

// ProcessServer's pre-race-wait state calls m_chat.Update() (cChatHandler::Update 0x004952b0) on the
// embedded chat handler @+0xb74 (the former sB74View is retired: the real type is in NetworkHelper.h).

// cNetworkControl::ProcessServer(float)  (OG 0x00493c40, 0x169; PS2 0x00304430) -- the server's state machine: wait
// for the local player's record, chat in the lobby, wait for everyone's data, then count down (state 4 before the
// race, 6 for a sync pulse) once every player has reported in.
void cNetworkControl::ProcessServer(float dt)
{
    if (m_serverState >= 0)
        MaintainPlayerData(dt);

    int i;
    static unsigned int updatedAt = PlatformMilliseconds();
    const unsigned int now = PlatformMilliseconds(), passed = now - updatedAt;
    updatedAt = now;
    TimeAnswers(passed < LONGEST_STEP ? passed : LONGEST_STEP);
    DismissLatePlayers(passed < LONGEST_STEP ? passed : LONGEST_STEP);
    if ((m_serverState == 3 || m_serverState == 4) && HadCompany && m_numPlayers == 1) {       // port: all others have gone, so there is no race
        m_serverState = 2;
        gpNetworkManager->ServerIsReady(1);
        gTheGameManager.m_menuMgr->ShowGameLock(1);
    }

    switch (m_serverState) {
    case 1: {
        int idx = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
        if (idx != -1) {
            GetMyDataFromGameManager();
            gpNetworkManager->ServerIsReady(1);
            m_serverState = 2;
            m_chat.m_myPlayerId = gpNetworkManager->GetLocalPlayerGameID();
        }
        break;
    }
    case 2:
        m_chat.Update();
        break;
    case 3:
        if (CheckDataIsPresent(dt) != 0) {
            LoadingComplete();
            m_serverState = 4;
            m_timer = 0;
        }
        break;
    case 4:
    case 6: {
        if (CountReady() == m_numPlayers)       // port: retail also counts those who have left, and while the level loads it does not notice them
            m_timer -= dt;
        if (m_timer < 0.0f) {
            if (m_serverState == 6) {
                BroadcastSyncPulse();
                BeginRace();
            } else
                ServerStartingRace();
            for (i = 0; i < NET_MOST_PLAYERS; i++)
                m_players[i].m_finished = 0;
        }
        break;
    }
    }
}

// Retail counts the steps of the game, but the way to the others takes the time of the clock, also when the game runs faster or slower.
void cNetworkControl::TimeAnswers(unsigned int milliseconds)
{
    for (sNetPlayer &player : m_players) {
        if (player.m_timerArmed != 0)
            player.m_timer += (float)milliseconds / 1000.0f;
    }
}

// Retail waits for ever for somebody whose data do not come or are not allowed, and for somebody who is never ready.
void cNetworkControl::DismissLatePlayers(unsigned int milliseconds)
{
    static int          waitsIn = 0;        // m_serverState
    static unsigned int waited = 0;
    if (m_serverState != waitsIn) {
        waitsIn = m_serverState;
        waited = 0;
    }
    if (m_serverState != 3 && m_serverState != 4)
        return;
    waited += milliseconds;
    if (waited < LONGEST_WAIT)
        return;
    waited = 0;
    for (const sNetPlayer &player : m_players) {
        const bool isReady = m_serverState == 3 ? player.m_dataFlags == 7 : player.m_finished != 0;
        if (player.m_id == -1 || player.m_id == gpNetworkManager->GetLocalPlayerGameID() || isReady)
            continue;
        MyPrintf("Network: the race starts without player %d\n", player.m_id);
        gpNetworkManager->Dismiss(player.m_id);
    }
}

#include "BattleManager.h"   // cBattleManager::QuitBattle
#include "RaceControl.h"     // cRaceManager::QuitRace

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_2_5342b8 = 2.0f;   // 0x005342b8

// cNetworkControl::ProcessClient(float)  (OG 0x00493dd0, 0x2bf bytes; PS2 0x00304640) -- the client's side of the
// session: look for servers, connect, hand the player's data over, chat, load and race.
void cNetworkControl::ProcessClient(float dt)
{
    if (m_clientState > 2)
        MaintainPlayerData(dt);

    switch (m_clientState) {
    case 1:
        m_timer -= dt;
        if (m_timer < 0.0f) {
            gpNetworkManager->EnumerateSessions();
            m_timer = 5.0f;
        }
        UpdateServerList();
        break;
    case 2: {
        int status = gpNetworkManager->GetConnectionStatus();
        if (status == 2) {
            m_clientState = 3;
            m_timer = 0.0f;
            m_chat.ClearLines();
            m_chat.ClearEditLine();
        } else if (status == 0) {
            const char16_t *reason = GetNetworkText(gpNetworkManager->GetEnd());        // port: retail does not know why
            if (reason != nullptr)
                gTheGameManager.m_secondaryMgr->m_messageBox->BeginText(reason, sPoint(0.5f, 0.5f), 0.8f);
            else
                gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x10d, sPoint(0.5f, 0.5f), 0.8f);
            m_connectTimeout = 5.0f;
            StopClient();
            gTheGameManager.m_menuMgr->PopMenu(1, 1);
        }
        break;
    }
    case 3:
        m_timer += dt;
        if (m_timer > 3.0f) {
            int id = gpNetworkManager->GetLocalPlayerGameID();
            if (FindPlayer(id) != -1)
                HandOverMyData();
        }
        break;
    case 4:
        m_chat.Update();
        break;
    case 5:
        if (CheckDataIsPresent(dt) != 0) {
            LoadingComplete();
            m_clientState = 6;
        }
        break;
    case 8:
        if (!IsHostHere())      // port: it will not say when to begin
            BeginRace();
        break;
    case 10:
        if (m_forceEndRace != 0) {
            EndLostRace();
        } else {
            int finished = 0;
            int i;
            for (i = 0; i < NET_MOST_PLAYERS; i++) {
                if (m_players[i].m_finished != 0)
                    finished++;
            }
            if ((gpRaceData->m_gameMode == 3 && finished == m_numPlayers - 1) || finished == m_numPlayers) {
                int msg[2];
                msg[0] = NET_MESSAGE_ALL_FINISHED;
                msg[1] = 0;
                gpNetworkManager->TransmitMessage((unsigned char *)msg, 8, 0x13, 0, *m_tracker.GetTracker());
                m_clientState = 11;
                for (i = 0; i < NET_MOST_PLAYERS; i++)
                    m_players[i].m_finished = 0;
            }
        }
        break;
    case 11:
        if (m_forceEndRace != 0)        // port: retail waits for the host for ever
            EndLostRace();
        break;
    }
}

// Port: apart from ProcessClient, because the host can prepare the race before the three seconds are over.
void cNetworkControl::HandOverMyData()
{
    m_timer = 0.0f;
    GetMyDataFromGameManager();
    BroadcastMyName(-1);
    BroadcastMyCar(-1);
    BroadcastMyMinifig(-1);
    m_clientState = 4;
    m_connectTimeout = 0.0f;
    m_chat.m_myPlayerId = gpNetworkManager->GetLocalPlayerGameID();
}

// cNetworkControl::UpdateObject(float)  (OG 0x00493a40, 0x1f4 bytes; vtable slot 6) -- per-frame driver: pump the
// network manager and the packet trackers, run down the message-box timeout, hand racers whose player died over to
// the AI during a race (clearing the player record), then run the server or the client state machine.
int cNetworkControl::UpdateObject(float dt)
{
    if (m_initialised == 7 && (m_netMode == 1 || m_netMode == 2)) {
        gpNetworkManager->Update();
        m_tracker.UpdateTrackers();
    }

    if (m_connectTimeout >= 0.0f) {
        m_connectTimeout -= dt;
        if (m_connectTimeout <= 0.0f)
            gTheGameManager.m_secondaryMgr->m_messageBox->End();
    }

    if ((m_serverState >= 7 && m_serverState < 10) || (m_clientState >= 9 && m_clientState < 12)) {
        for (int i = 0; i < gpRaceData->m_numRacers; i++) {
            int idx = FindPlayer(gpRaceData->m_racers[i]->GetNetworkPlayerId());
            if (idx != -1 && HasLeftTheRace(m_players[idx])) {     // port: -1 since the player has gone; retail clears what is before the table
                gpRaceData->m_racers[i]->SetRacerControl(2);
                m_players[idx].m_finished = 0;              // port: the record keeps the name for the results; MaintainPlayerData clears it later
                m_players[idx].m_deathTime = 0xffffffffu;
            }
        }
    }

    if (m_netMode == 1)
        ProcessServer(dt);
    else if (m_netMode == 2)
        ProcessClient(dt);
    return 1;
}

// cNetworkControl::MaintainPlayerData(float)  (OG 0x00494670, 0x329 bytes; PS2 0x00305260) -- keep the player records
// in step with the network manager's active-ID list (not while loading or waiting for the race start). A player
// missing for 2 seconds is dropped; when a client loses its host it leaves the session in the lobby, or gives the
// networked racers to the AI and ends the race. An active ID without a record takes the first empty one.
void cNetworkControl::MaintainPlayerData(float dt)
{
    if (m_clientState == 7 || m_serverState == 5 || m_clientState == 8 || m_serverState == 6)
        return;

    int ids[NET_MOST_PLAYERS];
    int i, j;
    gpNetworkManager->GetActiveGameIDs(ids, m_numPlayers);

    if (m_clientState >= 4 || m_serverState >= 2) {
        for (i = 0; i < NET_MOST_PLAYERS; i++) {
            int id = m_players[i].m_id;
            int found = 0;
            if (id >= 0) {
                for (j = 0; j < m_numPlayers; j++) {
                    if (ids[j] == id)
                        found = 1;
                }
                if (!found) {
                    m_players[i].m_absentTime += dt;
                    if (m_players[i].m_absentTime > g_2_5342b8) {
                        if (id == gpNetworkManager->GetHostPlayerGameID() && m_netMode == 2) {
                            if (m_clientState <= 6) {      // port: retail 4 only, but there are no racers yet in 5 and 6
                                StopClient();
                                gTheGameManager.m_menuMgr->PopMenu(1, 1);
                                sPoint pt(0.5f, 0.5f);
                                gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x10c, pt, 0.8f);
                                m_connectTimeout = 5.0f;
                            } else if (m_forceEndRace == 0) {       // port: retail does it again in every step, so the box stays
                                for (j = 0; j < gpRaceData->m_numRacers; j++) {
                                    if (gpRaceData->m_racers[j]->m_racerControl == 3)
                                        gpRaceData->m_racers[j]->SetRacerControl(2);
                                }
                                m_forceEndRace = 1;
                                sPoint pt(0.5f, 0.5f);
                                gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x10c, pt, 0.8f);
                                m_connectTimeout = 5.0f;
                            }
                        } else if (!((m_serverState >= 7 && m_serverState < 10) ||
                                     (m_clientState >= 9 && m_clientState < 12))) {
                            fmemset(&m_players[i], 0, sizeof(sNetPlayer));
                            m_players[i].m_id = -1;
                            m_players[i].m_timerArmed = 0;
                            m_players[i].m_deathTime = 0xffffffffu;
                        }
                    }
                } else {
                    m_players[i].m_absentTime = 0;
                }
            }
        }
    }

    for (i = 0; i < m_numPlayers; i++)
        AddPlayer(ids[i]);
}

// Retail does this in MaintainPlayerData and marks the record with the player's place in the list as alive, not the new one (BUGS.md).
int cNetworkControl::AddPlayer(int id)
{
    const int known = FindPlayer(id);
    if (known != -1)
        return known;
    for (int j = 0; j < NET_MOST_PLAYERS; j++) {
        if (m_players[j].m_id == -1) {
            fmemset(&m_players[j], 0, sizeof(sNetPlayer));
            m_players[j].m_id = id;
            m_players[j].m_timerArmed = 0;
            m_players[j].m_deathTime = 0xffffffffu;
            return j;
        }
    }
    return -1;
}

// cNetworkControl::ServerStartingPreRace()  (OG 0x004943b0, 0x6b bytes; PS2 0x00304dc0) — only while in the
// pre-race wait state (@+0x60==2): broadcast a {0x15,0} "starting pre-race" message (type 0xb) to the local
// dest, then reset every one of the 8 player records (base @+0xe74, stride 0x334) -- ready-flag @+0xe78=1,
// finished-flag @+0xe74=0.
void cNetworkControl::ServerStartingPreRace()
{
    if (m_serverState == 2) {
        int msg[2];
        msg[0] = NET_MESSAGE_PREPARE_RACE;
        msg[1] = 0;
        gpNetworkManager->ServerIsReady(0);     // port: nobody can join any more
        HadCompany = m_numPlayers > 1;
        gpNetworkManager->TransmitMessage((unsigned char *)msg, 8, 0xb, 0, *m_tracker.GetTracker());
        for (int i = 0; i < NET_MOST_PLAYERS; i++) {
            m_players[i].m_timerArmed = 1;
            m_players[i].m_timer = 0;
            m_players[i].m_finished = 0;        // port: from here on it means "ready"
        }
    }
}

// Port: the code of the game for friends (cNetworkManager::GetCode) into the file of /codefile, as long as no menu shows it.
static void WriteCodeFile()
{
    char name[256], code[32];
    if (!CmdLine_GetArgValue("/codefile", name, sizeof(name)) || !gpNetworkManager->GetCode(code))
        return;
    FILE *file = fopen(name, "w");
    if (!file)
        return;
    fprintf(file, "%s\n", code);
    fclose(file);
}

// cNetworkControl::StartServer()  (OG 0x004937f0, 0xb5 bytes; PS2 0x00303d80) — shut down any existing
// provider, build the default server name (a String24 seed with a 3-byte prefix from the config global
// @0x53e3bc), then try to host a session. On success: enter server state (1), set the advertised name
// (retail: "TESTNAME", which nothing reads), reset the chat handler (@+0xb74), and register the server message handler. Returns the
// host-session result.
int cNetworkControl::StartServer()
{
    gpNetworkManager->ServerIsReady(0);
    m_serverName = String24("xxx's Game");
    m_serverName.d[0] = (char)gpGameData->m_names[0].name[0];
    m_serverName.d[1] = (char)gpGameData->m_names[0].name[1];
    m_serverName.d[2] = (char)gpGameData->m_names[0].name[2];
    int r = gpNetworkManager->CreateSession((const unsigned char *)m_serverName.d);
    if (r != 0) {
        m_serverState = 1;
        m_chat.ClearLines();
        m_chat.ClearEditLine();
        gpNetworkManager->SetDeadPlayerCallback(DeadPlayerCallbackPassthrough);
        WriteCodeFile();
    }
    return r;
}

// The cNetworkControl singleton pointer at 0x005544b0. THIS TU's own typed view: the passthrough below
// loads it straight into ecx as the receiver of cNetworkControl::DeadPlayerCallback, which is what pins
// the type. NOTE src/menu/Menu.cpp and src/loadworld/LoadWorld.cpp declare the SAME address as
// `char *g_menuStateObj` ("menu session/state object"); that name looks like a mis-inference, and the
// server flag both files read at +0x5c is the same field cNetworkControl::GetMyDataFromGameManager uses.
// Flagged, not silently reconciled -- renaming a global across three TUs is a spine change.
// g_networkControl: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// DeadPlayerCallbackPassthrough(int, unsigned int)  (OG 0x00493740, 0x1a bytes, ends 0x00493759 then six
// `90`; PS2 DeadPlayerCallbackPassthrough__FiUi 0x00303c90, 0x34) — the __cdecl C-callback shim the
// network manager is handed via cNetworkManager::SetDeadPlayerCallback(void (*)(int, unsigned int)):
// forward to the singleton's method, guarded on the singleton existing. A FREE function (no `::` in the
// PS2 mangling `__FiUi`), so it ends in a bare `ret` and needs no header declaration.
void DeadPlayerCallbackPassthrough(int player, unsigned int time)
{
    if (gTheGameManager.m_networkControl != 0)
        gTheGameManager.m_networkControl->DeadPlayerCallback(player, time);
}

// cNetworkControl::DeadPlayerCallback(int, unsigned int)  (OG 0x00493760, 0x8f bytes; PS2 0x00303cd0) —
// a player died: find their slot in the 8-entry player table (ids @+0xe50, stride 0x334; -1 when absent),
// stamp their death time @+0xe7c with `time` + the control interface's input delay (cControlInterface
// +0x1c, PS2 +0x18: the same member ReadController subtracts and the dead-player sweep above reads), then
// broadcast a 3-word {0x19, player, deathTime} packet. The sum is evaluated TWICE (once for the table
// store, once into the packet) — the OG does not cache it in a local. Body-confirmed vs PS2 0x303cd0
// (PS2 net-manager slot +0x50 == PC +0x48, the documented PS2 = PC + 8).
void cNetworkControl::DeadPlayerCallback(int player, unsigned int time)
{
    if (m_serverState < 5)      // port: in the lobby MaintainPlayerData does all
        return;
    int idx = FindPlayer(player);
    if (idx != -1)      // port: retail writes before the table if the player has left before UpdateObject made the record
        m_players[idx].m_deathTime = time;      // port: the first step without inputs; retail adds the delay here and again when it compares

    int msg[3];
    msg[0] = NET_MESSAGE_PLAYER_GONE;
    msg[2] = (int)time;
    msg[1] = player;
    gpNetworkManager->TransmitMessage((unsigned char *)msg, 0xc, 0x4b, 0, *m_tracker.GetTracker());
}

// cNetworkControl::BroadcastMyName(int)  (OG 0x004940c0, 0xa6 bytes; PS2 0x00304a70, 268B) -- send this
// station's player name to `dest` (-1 = broadcast to everyone). Find our own slot by scanning the 8 player
// records (id @+0xe50, stride 0x334) for the local player id, take that record's name (@+0xe54), and send.
// The message type is 3 when a specific destination was given and 0x4b when broadcasting -- the OG computes
// that BRANCHLESSLY as `(-(dest != -1) & 0xffffffb8) + 0x4b`, which is MSVC's own lowering of the ternary.
// A miss leaves the index at -1, so the copy reads the record BEFORE the table; that is what the OG does.
// Body-confirmed 1:1 against the twin, which names every callee (sPlayerName ctor, GetLocalPlayerId at
// vtable +0x60, cPacketTracker::GetTracker on this+0x2804, and Send at vtable +0x48).
void cNetworkControl::BroadcastMyName(int dest)
{
    sPacket_NameData msg;
    msg.type = NET_MESSAGE_NAME;
    int i = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
    msg.name = m_players[i].m_name;
    CleanNetText(msg.name.name, 10);        // port: the last letters of a name are not always set
    msg.direct = (dest != -1);
    gpNetworkManager->TransmitMessage((unsigned char *)&msg, 0x1c, dest != -1 ? 3 : 0x4b, dest, *m_tracker.GetTracker());
}

// cNetworkControl::BroadcastMyCar(int)  (OG 0x00494170, 0xae; PS2 0x00304b80) -- BroadcastMyName with the
// player's car record (+0xe90) as the payload and message tag 2.
void cNetworkControl::BroadcastMyCar(int dest)
{
    sPacket_CarData msg;
    msg.type = NET_MESSAGE_CAR;
    int i = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
    msg.direct = (dest != -1);
    msg.car = m_players[i].m_carData;
    for (int brick = msg.car.m_lead; brick >= 0 && brick < 36; brick++) {     // port: retail sends what happens to be in the unused ones
        msg.car.m_bricks[brick].pos = Vector(0.0f, 0.0f, 0.0f);
        msg.car.m_bricks[brick].uniqueId = msg.car.m_bricks[brick].rotation = 0;
    }
    gpNetworkManager->TransmitMessage((unsigned char *)&msg, 0x2fc, dest != -1 ? 3 : 0x4b, dest, *m_tracker.GetTracker());
}

// cNetworkControl::BroadcastMyMinifig(int)  (OG 0x00494220, 0xc2; PS2 0x00304c90) -- the same with the
// player's minifig (+0xe80) and tag 3.
void cNetworkControl::BroadcastMyMinifig(int dest)
{
    sPacket_MinifigData msg;
    msg.type = NET_MESSAGE_MINIFIG;
    int i = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
    msg.direct = (dest != -1);
    msg.minifig = m_players[i].m_character;
    gpNetworkManager->TransmitMessage((unsigned char *)&msg, 0x18, dest != -1 ? 3 : 0x4b, dest, *m_tracker.GetTracker());
}

// cNetworkControl::CheckDataIsPresent(float)  (OG 0x004949a0, 0xae; PS2 0x00305710) -- every 2 seconds,
// ask each remote player for whichever of name/car/minifig (m_dataFlags bits 0/1/2) has not arrived;
// returns 1 only when nothing had to be asked for. The PS2 inlines the three Request* senders.
// Port: also not more than once in a second of the clock. A game that runs faster than that would ask again long before the answer can be
// here, and the answers would fill the connection.
int cNetworkControl::CheckDataIsPresent(float dt)
{
    static unsigned int askedAt = PlatformMilliseconds() - ASK_AGAIN;
    int ret = 0;
    m_timer -= dt;
    if (m_timer < 0.0f) {
        const bool canAsk = PlatformMilliseconds() - askedAt >= ASK_AGAIN;
        ret = 1;
        m_timer = g_2_5342b8;   // PS2 literal 2.0f; the PC copies it from its pooled .rdata slot
        for (int i = 0; i < NET_MOST_PLAYERS; i++) {
            int id = m_players[i].m_id;
            if (id != -1 && id != gpNetworkManager->GetLocalPlayerGameID()) {
                const int missing = ~m_players[i].m_dataFlags & 7;
                if (missing == 0)
                    continue;
                ret = 0;
                if (!canAsk)
                    continue;
                askedAt = PlatformMilliseconds();
                if ((missing & 1) != 0)
                    RequestName((unsigned int)id);
                if ((missing & 2) != 0)
                    RequestCar((unsigned int)id);
                if ((missing & 4) != 0)
                    RequestMinifig((unsigned int)id);
            }
        }
    }
    return ret;
}

// cNetworkControl::~cNetworkControl() [scalar deleting destructor]  (OG 0x00493690, 0x31 bytes) -- MSVC
// ??_G. ANCHORED BY THE .rdata VTABLE: it is slot 0 of 0x005342bc, and that vtable is provably
// cNetworkControl's (slot 6 = cNetworkControl::UpdateObject 0x00493a40). That entry is the ONLY dword in
// the entire image pointing at 0x00493690. Containment agrees: cNetworkControl::GetObjectSize 0x00493680
// and cNetworkControl::ClearNetPlayerData 0x004936d0 bracket it, both rows of this file.
//
// **THE CLASS'S OWN ~cNetworkControl IS INLINED INTO THE ??_G** -- there is no call to a separate
// out-of-line dtor, so the teardown is written out here in OG order: restore the vptr, destroy the member
// @+0xdc0, then chain the cObject base dtor 0x004a2ed0. The OG hoists the member's `lea ecx` above the
// vptr store, which is scheduling, not source order.
// 27.11.2026: the member @+0xdc0 is m_chat.m_keyboard (cChatHandler @+0xb74 + 0x24c); its empty
// out-of-line ~cKeyboardBuffer (PS2 0x305e00) is what folds onto the bare-`c3` hub 0x00479030. The
// teardown is now the class's REAL inline virtual destructor, invoked non-virtually (qualified call), so
// the vptr store references the compiler's own cNetworkControl vtable instead of a pinned placeholder.
void *cNetworkControl::ScalarDeletingDtor(char flags)
{
    this->cNetworkControl::~cNetworkControl();
    if (flags & 1) operator delete(this);
    return this;
}

// Message 0x29 asks one player for part of its data again: 1 = name, 2 = car, 4 = minifig.
// cNetworkControl::RequestName(unsigned int)  (PC 0x004942f0)
void cNetworkControl::RequestName(unsigned int player)
{
    int msg[2];
    msg[0] = NET_MESSAGE_SEND_AGAIN;
    msg[1] = NET_PART_NAME;
    gpNetworkManager->TransmitMessage((unsigned char *)msg, sizeof(msg), 2, (int)player, player);
}

// cNetworkControl::RequestCar(unsigned int)  (PC 0x00494330)
void cNetworkControl::RequestCar(unsigned int player)
{
    int msg[2];
    msg[0] = NET_MESSAGE_SEND_AGAIN;
    msg[1] = NET_PART_CAR;
    gpNetworkManager->TransmitMessage((unsigned char *)msg, sizeof(msg), 2, (int)player, player);
}

// cNetworkControl::RequestMinifig(unsigned int)  (PC 0x00494370)
void cNetworkControl::RequestMinifig(unsigned int player)
{
    int msg[2];
    msg[0] = NET_MESSAGE_SEND_AGAIN;
    msg[1] = NET_PART_MINIFIG;
    gpNetworkManager->TransmitMessage((unsigned char *)msg, sizeof(msg), 2, (int)player, player);
}

// cNetworkControl::ServerStartingRace()  (OG 0x00494420, 0x242; PS2 0x00304e50) -- shuffle the players into a grid, work out
// the input delay from the slowest connection and send the race to everybody.
// Port: retail has no computer drivers in a network race. The host chooses them in the lobby, or with the number of
// all cars on the command line, as without a network.
int cNetworkControl::CountComputers(int numPlayers) const
{
    int numCars = 0;
    if (m_gameMode != 3 && CmdLine_HasArg("/racers"))
        numCars = CmdLine_GetArgInt("/racers");
    else if (m_gameMode != 3 && CmdLine_HasArg("/cars"))
        numCars = gTheGameManager.m_secondaryMgr->GetNumberOfRacersForANormalRace();
    else if (m_gameMode != 3)
        numCars = numPlayers + m_numComputers;
    if (numCars > MOST_RACERS)
        numCars = MOST_RACERS;
    return numCars > numPlayers ? numCars - numPlayers : 0;
}

void cNetworkControl::ServerStartingRace()
{
    int ids[NET_MOST_PLAYERS];
    int numPlayers;
    gpNetworkManager->GetActiveGameIDs(ids, numPlayers);

    int i;
    int shuffles = FloatToInt(cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(10.0f));
    if (shuffles > 0) {   // the PS2 tests it once in front of the outer loop, unlike the other loops here
        for (i = 0; i < shuffles; i++) {
            for (int j = 0; j < numPlayers - 1; j++) {
                if (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() > 0.5f) {
                    int id = ids[j + 1];
                    ids[j + 1] = ids[j];
                    ids[j] = id;
                }
            }
        }
    }

    unsigned int time = gpTimer()->GetTimeInMilliSeconds();
    sPacket_RaceStarting msg = {};     // the original sends what happens to be in the league tables without a league
    msg.m_type = NET_MESSAGE_START_RACE;
    // Port: retail always comes to 5 (docs/BUGS.md), and a single answer that is late by chance would slow down the whole race. This is only the
    // delay of the first steps, see NetDelay.h.
    msg.m_inputDelay = gpNetworkManager->FindStartDelay();
    msg.m_catchUp = m_gameMode == 3 ? 0 : m_catchUp;      // as SetRaceData decides without a network
    msg.m_strength = m_strength;
    msg.m_gameMode = m_gameMode;
    msg.m_raceSetting27f8 = m_raceSetting27f8;
    msg.m_raceSetting27f4 = m_raceSetting27f4;
    msg.m_laps = m_laps;
    msg.m_numPlayers = numPlayers;
    msg.m_numComputers = CountComputers(numPlayers);
    if (m_gameMode == 2) {
        msg.m_numEntries = m_numEntries;
        for (i = 0; i < m_numEntries; i++) {
            msg.m_entryA[i] = m_entryA[i];
            msg.m_entryB[i] = m_entryB[i];
            msg.m_entryC[i] = m_entryC[i];
        }
        msg.m_laps = m_entryC[0];
    }
    for (i = 0; i < numPlayers; i++)
        msg.m_ids[i] = ids[i];
    msg.m_time = time;
    gpNetworkManager->TransmitMessage((unsigned char *)&msg, sizeof(msg), 0xb, ids[0], *m_tracker.GetTracker());
}
