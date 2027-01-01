// NetworkReceiver.cpp -- what cNetworkControl does with the messages of the other players. Retail has no code for it (docs/BUGS.md); the
// division and the names of the functions are from LR2.MAP, the rest follows from the messages that the game sends.
#include "GameControl.h"
#include "Bodyparts.h"
#include "DebugHandling.h"
#include "LegoRacer.h"
#include "BattleManager.h"
#include "MenuCtor.h"
#include "NetMessages.h"
#include "NetworkControl.h"
#include "NetworkTexts.h"
#include "RaceControl.h"
#include "UniqueBlocks.h"
#include "WheelData.h"
#include <string.h>

template <typename tPacket> static tPacket GetPacket(const void *message)
{
    tPacket packet;
    memcpy(&packet, message, sizeof(packet));
    return packet;
}

void MessageHandlerPassthrough(void *message, int size, int sender)
{
    if (gTheGameManager.m_networkControl != 0)
        gTheGameManager.m_networkControl->MessageHandler(message, size, sender);
}

// Only whole messages of players in the game arrive here (cNetworkManager). What does not fit the state is left out.
void cNetworkControl::MessageHandler(void *message, int, int sender)
{
    const bool isFromHost = sender == gpNetworkManager->GetHostPlayerGameID();
    switch (GetPacket<int>(message)) {      // these also come from ourselves
    case NET_MESSAGE_PREPARE_RACE:
        if (isFromHost)
            PrepareRace();
        return;
    case NET_MESSAGE_PING_RESPONSE: {
        const int idx = FindPlayer(sender);
        if (m_netMode == 1 && idx != -1)
            m_players[idx].m_timerArmed = 0;
        return;
    }
    case NET_MESSAGE_LOADED: {              // first the data of the players, later the level
        const int idx = FindPlayer(sender);
        if (m_netMode == 1 && m_serverState >= 3 && m_serverState <= 6 && idx != -1)
            m_players[idx].m_finished = 1;
        return;
    }
    case NET_MESSAGE_START_RACE:
        if (isFromHost && ((m_netMode == 1 && m_serverState == 4) || (m_netMode == 2 && m_clientState == 6))) {
            sPacket_RaceStarting packet = GetPacket<sPacket_RaceStarting>(message);
            if (ReceiveStart(&packet))
                StartTheRace();
            else
                LeaveLobby();
        }
        return;
    case NET_MESSAGE_SYNC_PULSE:
        if (isFromHost && m_netMode == 2 && m_clientState == 8)
            BeginRace();
        return;
    case NET_MESSAGE_ALL_FINISHED: {        // CanEndRace waits for all others
        const int idx = FindPlayer(sender);
        if (m_netMode == 1 && m_serverState >= 7 && m_serverState <= 9 && idx != -1)
            m_players[idx].m_finished = 1;
        return;
    }
    case NET_MESSAGE_SAME_RACE:
        if (isFromHost && IsRaceOver())
            SameRace(GetPacket<int>((const char *)message + sizeof(int)));
        return;
    case NET_MESSAGE_NEXT_RACE:
        if (isFromHost && IsRaceOver())
            NextRace(GetPacket<int>((const char *)message + sizeof(int)));
        return;
    case NET_MESSAGE_GAME_OVER:
        if (isFromHost && IsRaceOver())
            BackToLobby();
        return;
    }

    const bool inLobby = (m_netMode == 1 && m_serverState >= 1 && m_serverState <= 4) || (m_netMode == 2 && m_clientState >= 2 && m_clientState <= 6);
    if (!inLobby || sender == gpNetworkManager->GetLocalPlayerGameID() || AddPlayer(sender) == -1)
        return;

    switch (GetPacket<int>(message)) {
    case NET_MESSAGE_CHAT: {
        sPacket_ChatMessage packet = GetPacket<sPacket_ChatMessage>(message);
        m_chat.AddNewLine(&packet, sender);
        break;
    }
    case NET_MESSAGE_NAME: {
        sPacket_NameData packet = GetPacket<sPacket_NameData>(message);
        ReceiveName(sender, &packet);
        break;
    }
    case NET_MESSAGE_CAR: {
        sPacket_CarData packet = GetPacket<sPacket_CarData>(message);
        ReceiveCarData(sender, &packet);
        break;
    }
    case NET_MESSAGE_MINIFIG: {
        sPacket_MinifigData packet = GetPacket<sPacket_MinifigData>(message);
        ReceiveMinifigData(sender, &packet);
        break;
    }
    case NET_MESSAGE_SEND_AGAIN:
        SendAgain(GetPacket<int>((const char *)message + sizeof(int)), sender);
        break;
    case NET_MESSAGE_RACE_INFO:
        if (m_netMode == 2 && isFromHost) {
            sPacket_RaceStarting packet = GetPacket<sPacket_RaceStarting>(message);
            if (ReceiveRaceInformation(&packet))
                MyPrintf("Network: the race is now in world %d, track %d\n", m_raceSetting27f4, m_raceSetting27f8);
        }
        break;
    }
}

bool cNetworkControl::HasMyData()
{
    const int idx = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
    return idx != -1 && m_players[idx].m_dataFlags == (NET_PART_NAME | NET_PART_CAR | NET_PART_MINIFIG);
}

// Somebody new sends the three parts to everyone, and all who are there answer with theirs. Who has none yet will send them to everyone.
void cNetworkControl::SendAgain(int part, int player)
{
    if (!HasMyData())
        return;
    if (part == NET_PART_NAME)
        BroadcastMyName(player);
    else if (part == NET_PART_CAR)
        BroadcastMyCar(player);
    else if (part == NET_PART_MINIFIG)
        BroadcastMyMinifig(player);
}

void cNetworkControl::ReceiveName(int player, sPacket_NameData *packet)
{
    if (packet->direct == 0) {
        SendAgain(NET_PART_NAME, player);
        SendRaceInfo(player);
    }
    CleanNetText(packet->name.name, 10);
    sNetPlayer &record = m_players[FindPlayer(player)];
    record.m_name = packet->name;
    record.m_dataFlags |= NET_PART_NAME;
}

void cNetworkControl::ReceiveCarData(int player, sPacket_CarData *packet)
{
    if (packet->direct == 0)
        SendAgain(NET_PART_CAR, player);
    if (!IsNetCarUsable(packet->car)) {
        MyPrintf("Network: the car of player %d is not allowed\n", player);
        return;
    }
    sNetPlayer &record = m_players[FindPlayer(player)];
    record.m_carData = packet->car;
    record.m_dataFlags |= NET_PART_CAR;
}

void cNetworkControl::ReceiveMinifigData(int player, sPacket_MinifigData *packet)
{
    if (packet->direct == 0)
        SendAgain(NET_PART_MINIFIG, player);
    const cBodypartManager &parts = *gTheGameManager.m_bodypartMgr;
    if (!IsNetMinifigUsable(packet->minifig, parts.m_numHeads, parts.m_numFaceRows, parts.m_numTorsos, parts.m_numLegs)) {
        MyPrintf("Network: the figure of player %d is not allowed\n", player);
        return;
    }
    sNetPlayer &record = m_players[FindPlayer(player)];
    record.m_character = packet->minifig;
    record.m_dataFlags |= NET_PART_MINIFIG;
}

// The host tells somebody new which race it has chosen, for the display in the lobby.
void cNetworkControl::SendRaceInfo(int player)
{
    if (m_netMode != 1 || m_serverState < 2)
        return;
    sPacket_RaceStarting msg = {};
    msg.m_type = NET_MESSAGE_RACE_INFO;
    msg.m_gameMode = m_gameMode;
    msg.m_raceSetting27f4 = m_raceSetting27f4;
    msg.m_raceSetting27f8 = m_raceSetting27f8;
    msg.m_laps = m_laps;
    msg.m_numComputers = m_numComputers;
    msg.m_strength = m_strength;
    msg.m_catchUp = m_catchUp;
    if (m_gameMode == 2) {
        msg.m_numEntries = m_numEntries;
        for (int i = 0; i < m_numEntries; i++) {
            msg.m_entryA[i] = m_entryA[i];
            msg.m_entryB[i] = m_entryB[i];
            msg.m_entryC[i] = m_entryC[i];
        }
    }
    gpNetworkManager->TransmitMessage((unsigned char *)&msg, sizeof(msg), 3, player, *m_tracker.GetTracker());
}

bool cNetworkControl::ReceiveRaceInformation(sPacket_RaceStarting *packet)
{
    if (!IsNetRaceUsable(*packet)) {
        MyPrintf("Network: the race of the host is not allowed\n");
        return false;
    }
    m_gameMode = packet->m_gameMode;
    m_raceSetting27f4 = packet->m_raceSetting27f4;
    m_raceSetting27f8 = packet->m_raceSetting27f8;
    m_laps = packet->m_laps;
    if (m_netMode == 2) {
        m_numComputers = packet->m_numComputers;
        m_catchUp = packet->m_catchUp;
    }
    m_strength = packet->m_strength;
    m_numEntries = packet->m_numEntries;
    for (int i = 0; i < 10; i++) {
        m_entryA[i] = packet->m_entryA[i];
        m_entryB[i] = packet->m_entryB[i];
        m_entryC[i] = packet->m_entryC[i];
    }
    return true;
}

// The host has the race prepared: all make sure that they have the data of the others.
void cNetworkControl::PrepareRace()
{
    gTheGameManager.m_menuMgr->CloseLobbyPages();
    if (m_netMode == 1) {
        const int idx = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
        if (idx != -1) {
            m_players[idx].m_timerArmed = 0;
            m_players[idx].m_timer = 0.0f;
        }
        if (m_serverState == 2) {
            m_serverState = 3;
            m_timer = 0.0f;
        }
    } else if (m_netMode == 2) {
        SendPingResponse();
        if (m_clientState == 2) {
            m_chat.ClearLines();
            m_chat.ClearEditLine();
        }
        if ((m_clientState == 2 || m_clientState == 3) && AddPlayer(gpNetworkManager->GetLocalPlayerGameID()) != -1)
            HandOverMyData();
        if (m_clientState == 4) {
            m_clientState = 5;
            m_timer = 0.0f;
        }
    }
}

// The host measures how long this takes to come.
void cNetworkControl::SendPingResponse()
{
    const int msg[2] = { NET_MESSAGE_PING_RESPONSE, 0 };
    gpNetworkManager->TransmitMessage((const unsigned char *)msg, sizeof(msg), 0x13, 0, *m_tracker.GetTracker());
}

// Every computer takes the players in the order of the message, because the race is calculated in this order.
bool cNetworkControl::ReceiveStart(sPacket_RaceStarting *packet)
{
    bool isAllowed = IsNetStartUsable(*packet), amIThere = false;
    for (int i = 0; isAllowed && i < packet->m_numPlayers; i++) {
        const int idx = packet->m_ids[i] < 0 ? -1 : FindPlayer(packet->m_ids[i]);
        isAllowed = idx != -1 && m_players[idx].m_dataFlags == (NET_PART_NAME | NET_PART_CAR | NET_PART_MINIFIG);
        amIThere = amIThere || packet->m_ids[i] == gpNetworkManager->GetLocalPlayerGameID();
    }
    if (!isAllowed || !amIThere) {
        MyPrintf("Network: the start of the host is not allowed\n");
        return false;
    }
    if (!ReceiveRaceInformation(packet))
        return false;
    gpRaceData->m_numRacers = packet->m_numPlayers + packet->m_numComputers;
    for (int i = 0; i < gpRaceData->m_numRacers; i++)
        gpRaceData->m_players[i].m_unk04 = i < packet->m_numPlayers ? packet->m_ids[i] : -1;
    gpRaceData->m_catchUp = packet->m_catchUp;
    m_frameCounter = (int)packet->m_time;       // LoadingComplete begins the random numbers with it
    return true;
}

// The players stand before the computer drivers. All computers have them in the same order, in the next races of the same players as well.
void cNetworkControl::BeginInputs() const
{
    int ids[NET_MOST_PLAYERS], count = 0;
    for (int i = 0; i < gpRaceData->m_numRacers && count < NET_MOST_PLAYERS; i++) {
        if (gpRaceData->m_players[i].m_unk04 != -1)
            ids[count++] = gpRaceData->m_players[i].m_unk04;
    }
    gpNetworkManager->BeginControlData((unsigned int)m_frameCounter, ids, count);
}

// Fills in what cSecondaryManager::SetRaceData leaves alone in a network race, and closes the lobby.
void cNetworkControl::StartTheRace()
{
    m_forceEndRace = 0;
    BeginInputs();      // before the first ones can come
    gpRaceData->m_mode = 2;
    gpRaceData->m_storyActive = 0;
    gpRaceData->m_gameMode = m_gameMode;
    gpRaceData->m_world = m_raceSetting27f4;
    gpRaceData->m_track = m_raceSetting27f8;
    gpRaceData->m_numLaps = m_laps;
    if (m_gameMode == 2) {
        gpRaceData->m_leagueRace = 0;
        gpRaceData->m_hostWins = 0;
        gpRaceData->m_numLeagueRaces = m_numEntries;
        for (int i = 0; i < m_numEntries; i++) {
            gpRaceData->m_leagueKind[i] = m_entryA[i];
            gpRaceData->m_leagueTrack[i] = m_entryB[i];
            gpRaceData->m_leagueLaps[i] = m_entryC[i];
        }
        gpRaceData->m_world = m_entryA[0];
        gpRaceData->m_track = m_entryB[0];
        gpRaceData->m_numLaps = m_entryC[0];
    }
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        sRacePlayerRecord &racer = gpRaceData->m_players[i];
        racer.m_racerKind = 1;
        racer.m_unk18 = 0;
        if (racer.m_unk04 == -1) {
            racer.m_control = 2;        // cSecondaryManager::ChooseCars gives it car and figure, by the world and the place
            continue;
        }
        const sNetPlayer &player = m_players[FindPlayer(racer.m_unk04)];
        racer.m_control = racer.m_unk04 == gpNetworkManager->GetLocalPlayerGameID() ? 1 : 3;
        racer.m_carData = player.m_carData;
        racer.m_character = player.m_character;
    }
    if (m_netMode == 1)
        m_serverState = 5;
    else
        m_clientState = 7;
    gTheGameManager.m_menuMgr->FinishMenu(0);       // the lobby stays on the stack: cSecondaryManager opens it again after the race
    gTheGameManager.m_menuMgr->m_pendingAction = 1;
}

// The data of a player who changes them reach all others before the start: the host waits until every player has answered its first message, after
// which nobody can change anything, and the server keeps the order.
bool cNetworkControl::CanChangeChoices() const
{
    return m_netMode == 1 ? m_serverState == 2 : m_netMode == 2 && (m_clientState == 3 || m_clientState == 4);
}

void cNetworkControl::ShareMyself()
{
    const int idx = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
    if (!CanChangeChoices() || idx == -1 || !HasMyData())       // without: HandOverMyData sends them
        return;
    m_players[idx].m_carData = gpRaceData->m_players[0].m_carData;
    m_players[idx].m_character = gpRaceData->m_players[0].m_character;
    MyPrintf("Network: the others get the new car and figure of this player\n");
    BroadcastMyCar(-1);
    BroadcastMyMinifig(-1);
}

void cNetworkControl::ShareRace()
{
    if (m_netMode != 1 || !CanChangeChoices())
        return;
    GetMyDataFromGameManager();
    MyPrintf("Network: the race is now in world %d, track %d\n", m_raceSetting27f4, m_raceSetting27f8);
    for (const sNetPlayer &player : m_players) {
        if (player.m_id != -1 && player.m_id != gpNetworkManager->GetLocalPlayerGameID())
            SendRaceInfo(player.m_id);
    }
}

void cNetworkControl::ShowChosenRace() const
{
    gpRaceData->m_gameMode = m_gameMode;
    gpRaceData->m_world = m_raceSetting27f4;
    gpRaceData->m_track = m_raceSetting27f8;
    if (m_gameMode != 2)
        return;
    gpRaceData->m_leagueRace = 0;
    gpRaceData->m_numLeagueRaces = m_numEntries;
    for (int i = 0; i < m_numEntries; i++) {
        gpRaceData->m_leagueKind[i] = m_entryA[i];
        gpRaceData->m_leagueTrack[i] = m_entryB[i];
        gpRaceData->m_leagueLaps[i] = m_entryC[i];
    }
}

// As when the host has gone.
void cNetworkControl::LeaveLobby()
{
    gTheGameManager.m_menuMgr->CloseLobbyPages();
    MyPrintf("Network: the host or the server has gone, so the lobby is closed\n");
    if (m_netMode == 1)
        StopServer();
    else
        StopClient();
    gTheGameManager.m_menuMgr->PopMenu(1, 1);
    gTheGameManager.m_secondaryMgr->m_messageBox->Begin(0x10c, sPoint(0.5f, 0.5f), 0.8f);
    m_connectTimeout = 5.0f;
}

// All computers have the same cars and the same list, so all replace the same ones.
void cNetworkControl::ReplaceUnknownCars(const cLegoUniqueBlocks &blocks)
{
    if (!(m_netMode == 1 && m_serverState == 5) && !(m_netMode == 2 && m_clientState == 7))
        return;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        sRacePlayerRecord &racer = gpRaceData->m_players[i];
        if (HasNetCarKnownBlocks(racer.m_carData, blocks.m_blocks, blocks.m_numBlocks))
            continue;
        MyPrintf("Network: the car of player %d has blocks that do not exist\n", racer.m_unk04);
        racer.m_carData = *gTheGameManager.m_secondaryMgr->m_carCreationData[0];
        racer.m_wheelData = &WheelData[racer.m_carData.m_f04 < 3 ? 0 : racer.m_carData.m_f08];
    }
}

// The managers of the level wait until all have loaded it.
void cNetworkControl::BeginRace()
{
    if (m_netMode == 1)
        m_serverState = 7;
    else
        m_clientState = 9;
    for (sNetPlayer &player : m_players)
        player.m_finished = 0;
    if (gTheGameManager.m_gameMode == 4)
        gTheGameManager.m_raceMgr->m_state = 0;
    else if (gTheGameManager.m_gameMode == 5)
        gTheGameManager.m_battleMgr->m_state = 0;
}

int cNetworkControl::CountReady()
{
    int ids[NET_MOST_PLAYERS], ready = 0;
    gpNetworkManager->GetActiveGameIDs(ids, m_numPlayers);
    for (int i = 0; i < m_numPlayers; i++) {
        const int idx = FindPlayer(ids[i]);
        if (idx != -1 && m_players[idx].m_finished != 0)
            ready++;
    }
    return ready;
}

bool cNetworkControl::IsHostHere() const
{
    int ids[NET_MOST_PLAYERS], count;
    gpNetworkManager->GetActiveGameIDs(ids, count);
    for (int i = 0; i < count; i++) {
        if (ids[i] == gpNetworkManager->GetHostPlayerGameID())
            return true;
    }
    return false;
}

// From the step after the first one without the player on. In the first one it has empty inputs. Whichever of the objects comes first, all computers know it
// in the same step.
bool cNetworkControl::HasLeftTheRace(const sNetPlayer &player) const
{
    const unsigned int frame = g_controlInterface->GetStepFrame();
    return player.m_deathTime != 0 && frame > 0 && gpNetworkManager->HasLeft(player.m_id, frame - 1);
}

bool cNetworkControl::IsRaceOver() const
{
    return (m_netMode == 1 && m_serverState >= 7 && m_serverState <= 9) || (m_netMode == 2 && m_clientState >= 9 && m_clientState <= 11);
}

int cNetworkControl::FindPresentRacers() const
{
    int ids[NET_MOST_PLAYERS], count, present = 0;
    gpNetworkManager->GetActiveGameIDs(ids, count);
    for (int racer = 0; racer < gpRaceData->m_numRacers; racer++) {
        for (int i = 0; i < count; i++) {
            if (gpRaceData->m_players[racer].m_unk04 == ids[i])
                present |= 1 << racer;
        }
    }
    return present;
}

// After the last race has been ended here, and before anybody can begin the next one. Who has left is known to all from the host's message.
void cNetworkControl::PrepareAgain(int present)
{
    for (int racer = 0; racer < gpRaceData->m_numRacers; racer++) {
        sRacePlayerRecord &record = gpRaceData->m_players[racer];
        if (record.m_unk04 != gpNetworkManager->GetLocalPlayerGameID())
            record.m_control = (present & 1 << racer) != 0 ? 3 : 2;
    }
    for (sNetPlayer &player : m_players) {
        player.m_finished = 0;
        player.m_deathTime = 0xffffffffu;
    }
    m_frameCounter = (int)((unsigned int)m_frameCounter + 1);       // other random numbers, and the number of the race for the inputs
    BeginInputs();
}

// Nothing has to be loaded, but nobody may begin before all others have ended the last race.
void cNetworkControl::SameRace(int present)
{
    gTheGameManager.m_secondaryMgr->CloseRaceMenu();
    if (gpRaceData->m_gameMode == 3) {
        gTheGameManager.m_battleMgr->RestartBattle();
        gTheGameManager.m_battleMgr->m_state = 8;       // until the sync pulse, as after loading
    } else {
        gTheGameManager.m_raceMgr->RestartRace(0);
        gTheGameManager.m_raceMgr->m_state = 10;
    }
    PrepareAgain(present);
    LoadingComplete();
}

void cNetworkControl::NextRace(int present)
{
    gTheGameManager.m_secondaryMgr->CloseRaceMenu();
    const int race = gpRaceData->m_leagueRace;          // cSecondaryManager::InformRaceHasFinished has counted it
    if (gpRaceData->m_gameMode != 2 || race < 0 || race >= gpRaceData->m_numLeagueRaces) {
        BackToLobby();
        return;
    }
    const int world = gpRaceData->m_leagueKind[race], track = gpRaceData->m_leagueTrack[race];
    gTheGameManager.m_raceMgr->NextRace(world, track, gpRaceData->m_leagueLaps[race]);
    PrepareAgain(present);
    if (gTheGameManager.m_raceMgr != 0) {           // the same track, which stays
        gTheGameManager.m_raceMgr->m_state = 10;
        LoadingComplete();
    } else if (m_netMode == 1)
        m_serverState = 5;          // LoadTrack calls LoadingComplete
    else
        m_clientState = 7;
}

void cNetworkControl::TakeOwnPlace()
{
    const int own = FindPlayer(gpNetworkManager->GetLocalPlayerGameID());
    if (own == -1)
        return;
    gpRaceData->m_players[0].m_carData = m_players[own].m_carData;
    gpRaceData->m_players[0].m_character = m_players[own].m_character;
}

void cNetworkControl::QuitToMenus()
{
    gTheGameManager.m_secondaryMgr->CloseRaceMenu();
    if (gpRaceData->m_gameMode == 3)
        gTheGameManager.m_battleMgr->QuitBattle();
    else
        gTheGameManager.m_raceMgr->QuitRace(1);
    TakeOwnPlace();
}

// The others are still in the game, and the host opens it for new ones.
void cNetworkControl::BackToLobby()
{
    QuitToMenus();
    for (sNetPlayer &player : m_players) {
        player.m_finished = 0;
        player.m_deathTime = 0xffffffffu;
    }
    if (m_netMode == 1)
        m_serverState = 1;
    else
        m_clientState = 4;
}

void cNetworkControl::EndLostRace()
{
    QuitToMenus();
    if (m_netMode == 1)
        StopServer();
    else
        StopClient();
    gTheGameManager.m_menuMgr->PopMenu(1, 1);
}

void cNetworkControl::LeaveRace()
{
    QuitToMenus();
    if (m_netMode == 1)
        StopServer();
    else
        StopClient();
    gTheGameManager.m_menuMgr->PopMenu(1, 1);
}

void cNetworkControl::HostHasChanged()
{
    if (m_netMode == 2 && gpNetworkManager->GetHostPlayerGameID() == gpNetworkManager->GetLocalPlayerGameID())
        TakeOver();
    TellNewHost();
}

// The states of host and guest follow each other in the same way, the host's have the lower numbers. The race stays the one that the old host has chosen.
void cNetworkControl::TakeOver()
{
    const int GUEST_TO_HOST = 2;
    if (m_clientState < 2 || m_clientState > 11)
        return;
    if (m_clientState <= 3) {               // the others do not have our data yet
        if (AddPlayer(gpNetworkManager->GetLocalPlayerGameID()) == -1)
            return;
        m_netMode = 1;                      // nobody has told us a race: the one chosen here last, or any
        if (gpRaceData->m_gameMode != 0 || gpRaceData->m_world < 0 || gpRaceData->m_track < 1) {
            gpRaceData->m_gameMode = gpRaceData->m_world = 0;
            gpRaceData->m_track = 1;
        }
        HandOverMyData();
    }
    MyPrintf("Network: this computer is the host now\n");
    m_netMode = 1;
    m_serverState = m_clientState - GUEST_TO_HOST;
    m_clientState = 0xd;
    m_timer = 5.0f;
    for (sNetPlayer &player : m_players)    // who is ready or has finished is said again
        player.m_finished = 0;
    if (m_serverState == 2) {
        gpNetworkManager->ServerIsReady(1);
        if (gTheGameManager.m_menuMgr->m_currentMenu == 0x17)       // the lobby has more lines for the host
            gTheGameManager.m_menuMgr->RestartMenu(0, -1);
        gTheGameManager.m_menuMgr->m_hasNewBounds = 1;
    }
    // The own race is over: as the host does, wait until all have said so, and then choose.
    if (m_serverState >= 8) {
        if (gTheGameManager.m_gameMode == 4 && (gTheGameManager.m_raceMgr->m_state == 4 || gTheGameManager.m_raceMgr->m_state == 8))
            gTheGameManager.m_raceMgr->m_state = 5;
        else if (gTheGameManager.m_gameMode == 5 && (gTheGameManager.m_battleMgr->m_state == 4 || gTheGameManager.m_battleMgr->m_state == 7))
            gTheGameManager.m_battleMgr->m_state = 5;
    }
}

void cNetworkControl::TellNewHost()
{
    const bool isReady = m_netMode == 1 ? m_serverState == 4 || m_serverState == 6 : m_clientState == 6 || m_clientState == 8;
    if (!isReady && !(m_netMode == 2 && m_clientState == 11))
        return;
    const int msg[2] = { isReady ? NET_MESSAGE_LOADED : NET_MESSAGE_ALL_FINISHED, 0 };
    gpNetworkManager->TransmitMessage((const unsigned char *)msg, sizeof(msg), 0x13, 0, *m_tracker.GetTracker());
}

bool cNetworkControl::IsHeld()
{
    const unsigned int LONG = 1000;         // milliseconds
    static bool isTold = false;
    const unsigned int waited = gpRaceData->m_mode == 2 && cLegoRacer::IsAnybodyDriving() ? gpNetworkManager->WaitForNextStep() : 0;
    if (waited >= LONG && !isTold)
        gTheGameManager.m_secondaryMgr->m_messageBox->BeginText(GetNetworkNotice(NETWORK_NOTICE_HELD), sPoint(0.5f, 0.5f), 0.8f);
    else if (waited == 0 && isTold)
        gTheGameManager.m_secondaryMgr->m_messageBox->End();
    isTold = waited >= LONG;
    return waited != 0;
}
