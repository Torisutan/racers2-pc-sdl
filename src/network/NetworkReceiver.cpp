// NetworkReceiver.cpp -- what cNetworkControl does with the messages of the other players. Retail has no code for it (docs/BUGS.md); the
// division and the names of the functions are from LR2.MAP, the rest follows from the messages that the game sends.
#include "GameControl.h"
#include "Bodyparts.h"
#include "DebugHandling.h"
#include "NetMessages.h"
#include "NetworkControl.h"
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
        if (m_netMode == 2 && sender == gpNetworkManager->GetHostPlayerGameID()) {
            sPacket_RaceStarting packet = GetPacket<sPacket_RaceStarting>(message);
            ReceiveRaceInformation(&packet);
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

void cNetworkControl::ReceiveRaceInformation(sPacket_RaceStarting *packet)
{
    if (!IsNetRaceUsable(*packet)) {
        MyPrintf("Network: the race of the host is not allowed\n");
        return;
    }
    m_gameMode = packet->m_gameMode;
    m_raceSetting27f4 = packet->m_raceSetting27f4;
    m_raceSetting27f8 = packet->m_raceSetting27f8;
    m_laps = packet->m_laps;
    m_numEntries = packet->m_numEntries;
    for (int i = 0; i < 10; i++) {
        m_entryA[i] = packet->m_entryA[i];
        m_entryB[i] = packet->m_entryB[i];
        m_entryC[i] = packet->m_entryC[i];
    }
}
