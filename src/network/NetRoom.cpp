// NetRoom.cpp -- include/NetRoom.h. Port only.
#include "NetRoom.h"

static const unsigned int LONGEST_REST = 10;        // milliseconds, for the connections

int WriteNetStepBegin(unsigned char *message, unsigned int race, const int *ids, const bool *arePresent, int count)
{
    message[0] = NET_STEP_BEGIN;
    WriteNet32(message + 1, race);
    message[5] = (unsigned char)count;
    for (int i = 0; i < count; i++) {
        WriteNet16(message + 6 + 3 * i, (unsigned int)ids[i]);
        message[8 + 3 * i] = arePresent[i];
    }
    return 6 + 3 * count;
}

int WriteNetStepEnd(unsigned char *message, unsigned int race)
{
    message[0] = NET_STEP_END;
    WriteNet32(message + 1, race);
    return 5;
}

void cNetRoom::TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now)
{
    m_now = now;
    m_session.TakePacket(from, packet, size, now);
}

void cNetRoom::Update(unsigned int now)
{
    m_now = now;
    if (m_isRacing) {
        m_steps.Update(now);
        for (int i = 0; i < m_count; i++) {
            if (m_steps.IsLost(i))
                m_session.Dismiss(m_ids[i]);
        }
    }
    m_session.Update(now);
    if (m_session.GetPlayerCount() == 0)
        m_isRacing = false;
}

unsigned int cNetRoom::GetWait(unsigned int now) const
{
    const unsigned int wait = m_isRacing ? m_steps.GetWait(now) : LONGEST_REST;
    return wait < LONGEST_REST ? wait : LONGEST_REST;
}

int cNetRoom::FindPlace(int player) const
{
    for (int i = 0; i < m_count; i++) {
        if (m_ids[i] == player)
            return i;
    }
    return -1;
}

void cNetRoom::PlayerGone(int player)
{
    if (m_isRacing)
        m_steps.Leave(FindPlace(player));
}

void cNetRoom::SendStepPacket(int place, const unsigned char *packet, int size)
{
    m_session.Send(m_ids[place], packet, size, NET_ONCE_AT_MOST);
}

// What is for all players comes here too, and is of no interest.
void cNetRoom::TakeMessage(int from, const unsigned char *message, int size)
{
    if (size < 5)
        return;
    if (message[0] == NET_STEP_INPUTS && m_isRacing)
        m_steps.Take(FindPlace(from), message, size, m_now);
    else if (m_session.GetPlayerCount() == 0 || m_session.GetPlayer(0).number != from)
        return;
    else if (message[0] == NET_STEP_BEGIN)
        Begin(message, size);
    else if (message[0] == NET_STEP_END && size == 5 && ReadNet32(message + 1) == m_race)
        m_isRacing = false;
}

void cNetRoom::Begin(const unsigned char *message, int size)
{
    if (size < 6 || message[5] < 1 || message[5] > NET_MOST_PLAYERS || size != 6 + 3 * message[5])
        return;
    const int count = message[5];
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < i; j++) {
            if (ReadNet16(message + 6 + 3 * i) == ReadNet16(message + 6 + 3 * j))
                return;
        }
    }
    m_race = ReadNet32(message + 1);
    m_count = count;
    m_steps.Start(m_race, m_now);
    for (int i = 0; i < count; i++) {
        m_ids[i] = ReadNet16(message + 6 + 3 * i);
        bool isHere = false;
        for (int j = 0; j < m_session.GetPlayerCount(); j++)
            isHere = isHere || m_session.GetPlayer(j).number == m_ids[i];
        m_steps.Join(i);
        if (!isHere || message[8 + 3 * i] == 0)
            m_steps.Leave(i);
    }
    m_isRacing = true;
}
