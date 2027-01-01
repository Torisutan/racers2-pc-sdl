// NetStepRace.cpp -- include/NetStepRace.h. Port only.
#include "NetStepRace.h"
#include <algorithm>
#include <string.h>

static const int INPUTS_HEADER = 14;        // kind, race, wanted step, newest step, number of inputs
static const int STEPS_HEADER = 17;         // kind, race, first step, number of steps, margin: is there one, its step, its milliseconds
static const unsigned int MOST_WINDOWS = 4; // of steps for somebody far behind, one after the other
static const int MOST_MARGIN = 30000;

static_assert(sizeof(cControlData) == 4);
static_assert(STEP_GONE == 3, "two bits for each player");

static void Write4(unsigned char *&at, unsigned int value)
{
    for (int shift = 24; shift >= 0; shift -= 8)
        *at++ = (unsigned char)(value >> shift);
}

static unsigned int Read4(const unsigned char *&at)
{
    unsigned int value = 0;
    for (int i = 0; i < 4; i++)
        value = value << 8 | *at++;
    return value;
}

static void WriteInputs(unsigned char *&at, const cControlData &inputs)
{
    *at++ = inputs.m_buttons[0];
    *at++ = inputs.m_buttons[1];
    *at++ = (unsigned char)inputs.m_axis[0];
    *at++ = (unsigned char)inputs.m_axis[1];
}

static cControlData ReadInputs(const unsigned char *&at)
{
    cControlData inputs;
    inputs.m_buttons[0] = *at++;
    inputs.m_buttons[1] = *at++;
    inputs.m_axis[0] = (signed char)*at++;
    inputs.m_axis[1] = (signed char)*at++;
    return inputs;
}

static bool HasInputs(eStepSource source) { return source == STEP_CAME || source == STEP_REPEATED; }

static int FindStepSize(const sClosedStep &step)
{
    int size = 2;
    for (const eStepSource source : step.sources)
        size += HasInputs(source) ? (int)sizeof(cControlData) : 0;
    return size;
}

static bool IsDue(const sStepCopy &copy, unsigned int now) { return copy.size != 0 && (int)(now - copy.at) >= 0; }
static unsigned int GetCopyWait(const sStepCopy &copy, unsigned int now) { return copy.size != 0 ? (unsigned int)std::max((int)(copy.at - now), 0) : 1000u; }

static void SendTwice(cStepPacketUser &user, int place, sStepCopy &copy, const unsigned char *packet, int size, unsigned int now)
{
    if (copy.size != 0)         // after a pause of this computer
        user.SendStepPacket(place, copy.packet, copy.size);
    memcpy(copy.packet, packet, (size_t)size);
    copy.size = size;
    copy.at = now + NET_COPY_AFTER;
    user.SendStepPacket(place, packet, size);
}

static void SendCopy(cStepPacketUser &user, int place, sStepCopy &copy, unsigned int now)
{
    if (!IsDue(copy, now))
        return;
    const int size = copy.size;
    copy.size = 0;
    user.SendStepPacket(place, copy.packet, size);
}

void cStepServer::Start(unsigned int race, unsigned int now)
{
    m_race = race;
    m_closer.Start(now);
    for (sPlayer &player : m_players)
        player = sPlayer();
}

void cStepServer::Join(int place)
{
    if (place < 0 || place >= NET_MOST_PLAYERS)
        return;
    m_players[place] = sPlayer();
    m_players[place].isHere = true;
    m_closer.Join(place);
}

void cStepServer::Leave(int place)
{
    if (place < 0 || place >= NET_MOST_PLAYERS)
        return;
    m_players[place] = sPlayer();
    m_closer.Leave(place);
}

bool cStepServer::IsLost(int place) const
{
    return place >= 0 && place < NET_MOST_PLAYERS && m_players[place].isHere && m_closer.GetNextStep() > m_players[place].wanted + KEPT;
}

bool cStepServer::Take(int place, const unsigned char *packet, int size, unsigned int cameAt)
{
    if (place < 0 || place >= NET_MOST_PLAYERS || !m_players[place].isHere || size < INPUTS_HEADER || packet[0] != NET_STEP_INPUTS)
        return false;
    const unsigned char *at = packet + 1;
    const unsigned int race = Read4(at), wanted = Read4(at), newest = Read4(at), count = *at++;
    if (race != m_race || count == 0 || count - 1 > newest || size != INPUTS_HEADER + (int)(count * sizeof(cControlData)))
        return false;
    sPlayer &player = m_players[place];
    if (wanted > player.wanted && wanted <= m_closer.GetNextStep())
        player.wanted = wanted;
    for (unsigned int i = count; i-- > 0;) {        // the oldest is the last one, and comes first here
        const unsigned char *one = at + i * sizeof(cControlData);
        m_closer.Take(place, newest - i, ReadInputs(one), cameAt);
    }
    return true;
}

void cStepServer::Update(unsigned int now)
{
    for (int place = 0; place < NET_MOST_PLAYERS; place++)
        SendCopy(m_user, place, m_players[place].copy, now);
    sClosedStep closed;
    while (m_closer.Close(now, closed)) {
        m_steps[(m_closer.GetNextStep() - 1) % KEPT] = closed;
        for (int place = 0; place < NET_MOST_PLAYERS; place++) {
            if (m_players[place].isHere)
                SendSteps(place, now);
        }
    }
}

// All steps that the player has not confirmed, as far as they fit. Who is far behind gets the first ones and in the next packets those behind them.
void cStepServer::SendSteps(int place, unsigned int now)
{
    sPlayer &player = m_players[place];
    const unsigned int next = m_closer.GetNextStep();
    const unsigned int fit = (unsigned int)(NET_STEP_PACKET_SIZE - STEPS_HEADER) / (2 + NET_MOST_PLAYERS * (unsigned int)sizeof(cControlData));
    if (IsLost(place) || player.wanted >= next)
        return;
    const unsigned int windows = std::min((next - player.wanted + fit - 1) / fit, MOST_WINDOWS);
    const unsigned int first = player.wanted + next % windows * fit;
    unsigned char packet[NET_STEP_PACKET_SIZE];
    unsigned char *at = packet;
    *at++ = NET_STEP_CLOSED;
    Write4(at, m_race);
    Write4(at, first);
    unsigned char *const count = at++;
    sStepMargin margin = {};
    *at++ = m_closer.TakeMargin(place, margin) ? 1 : 0;
    Write4(at, margin.step);
    const unsigned int milliseconds = (unsigned int)(std::min(std::max(margin.milliseconds, -MOST_MARGIN), MOST_MARGIN) + 0x8000);
    *at++ = (unsigned char)(milliseconds >> 8);
    *at++ = (unsigned char)milliseconds;
    *count = 0;
    for (unsigned int step = first; step < next && *count < 255; step++) {
        const sClosedStep &closed = m_steps[step % KEPT];
        if (at - packet + FindStepSize(closed) > NET_STEP_PACKET_SIZE)
            break;
        unsigned int sources = 0;
        for (int i = 0; i < NET_MOST_PLAYERS; i++)
            sources |= (unsigned int)closed.sources[i] << (2 * i);
        *at++ = (unsigned char)(sources >> 8);
        *at++ = (unsigned char)sources;
        for (int i = 0; i < NET_MOST_PLAYERS; i++) {
            if (HasInputs(closed.sources[i]))
                WriteInputs(at, closed.inputs[i]);
        }
        ++*count;
    }
    SendTwice(m_user, place, player.copy, packet, (int)(at - packet), now);
}

unsigned int cStepServer::GetWait(unsigned int now) const
{
    unsigned int wait = m_closer.GetWait(now);
    for (const sPlayer &player : m_players)
        wait = std::min(wait, GetCopyWait(player.copy, now));
    return wait;
}

void cStepClient::Start(int place, unsigned int race, unsigned int roundTrip)
{
    m_place = place;
    m_race = race;
    m_roundTrip = roundTrip;
    m_hasBegun = false;
    m_wanted = m_played = m_nextSend = m_firstSent = 0;
    memset(m_known, 0, sizeof(m_known));
    m_copy.size = 0;
}

// All of it is looked at before anything is taken.
bool cStepClient::Take(const unsigned char *packet, int size, unsigned int cameAt)
{
    if (size < STEPS_HEADER || packet[0] != NET_STEP_CLOSED)
        return false;
    const unsigned char *at = packet + 1, *const end = packet + size;
    const unsigned int race = Read4(at), first = Read4(at), count = *at++;
    const unsigned char hasMargin = *at++;
    sStepMargin margin = {};
    margin.step = Read4(at);
    margin.milliseconds = (int)(at[0] << 8 | at[1]) - 0x8000;
    at += 2;
    if (race != m_race || count == 0 || hasMargin > 1 || first > m_wanted + KEPT / 2 || (!m_hasBegun && first != 0))
        return false;
    const unsigned char *const steps = at;
    for (unsigned int i = 0; i < count; i++) {
        if (end - at < 2)
            return false;
        const unsigned int sources = (unsigned int)(at[0] << 8 | at[1]);
        at += 2;
        int needed = 0;
        for (int place = 0; place < NET_MOST_PLAYERS; place++)
            needed += HasInputs((eStepSource)(sources >> (2 * place) & 3)) ? (int)sizeof(cControlData) : 0;
        if (end - at < needed)
            return false;
        at += needed;
    }
    if (at != end)
        return false;
    if (!m_hasBegun) {
        m_hasBegun = true;
        m_clock.Reset(cameAt - NetStepTime(count - 1), m_roundTrip);
        m_nextSend = m_firstSent = count;
    }
    if (hasMargin != 0)
        m_clock.Answered(margin, cameAt);
    at = steps;
    for (unsigned int step = first; step < first + count; step++) {
        sClosedStep closed;
        const unsigned int sources = (unsigned int)(at[0] << 8 | at[1]);
        at += 2;
        for (int place = 0; place < NET_MOST_PLAYERS; place++) {
            closed.sources[place] = (eStepSource)(sources >> (2 * place) & 3);
            if (HasInputs(closed.sources[place]))
                closed.inputs[place] = ReadInputs(at);
        }
        if (step < m_wanted || step >= m_played + KEPT || m_known[step % KEPT] == step + 1)
            continue;
        m_known[step % KEPT] = step + 1;
        m_steps[step % KEPT] = closed;
        m_clock.Closed(step, cameAt);
        m_clock.Update();
    }
    while (m_known[m_wanted % KEPT] == m_wanted + 1)
        m_wanted++;
    return true;
}

bool cStepClient::MustSend(unsigned int now, unsigned int &step)
{
    if (!m_hasBegun)
        return false;
    if ((int)(now - m_clock.SendAt(m_nextSend + MOST_LATE)) >= 0) {
        while ((int)(now - m_clock.SendAt(m_nextSend + 1)) >= 0)
            m_nextSend++;
        m_firstSent = m_nextSend;       // those left out are not in the packet
    }
    step = m_nextSend;
    return (int)(now - m_clock.SendAt(m_nextSend)) >= 0;
}

void cStepClient::Send(const cControlData &inputs, unsigned int now)
{
    const unsigned int step = m_nextSend++;
    m_sent[step % (BEFORE + 1)] = inputs;
    m_clock.Sent(step, now);
    const unsigned int count = std::min(step - m_firstSent, BEFORE) + 1;
    unsigned char packet[INPUTS_HEADER + (BEFORE + 1) * sizeof(cControlData)];
    unsigned char *at = packet;
    *at++ = NET_STEP_INPUTS;
    Write4(at, m_race);
    Write4(at, m_wanted);
    Write4(at, step);
    *at++ = (unsigned char)count;
    for (unsigned int i = 0; i < count; i++)
        WriteInputs(at, m_sent[(step - i) % (BEFORE + 1)]);
    SendTwice(m_user, m_place, m_copy, packet, (int)(at - packet), now);
}

void cStepClient::Update(unsigned int now)
{
    SendCopy(m_user, m_place, m_copy, now);
}

unsigned int cStepClient::GetWait(unsigned int now) const
{
    const unsigned int send = m_hasBegun ? (unsigned int)std::max((int)(m_clock.SendAt(m_nextSend) - now), 0) : 1000u;
    return std::min(send, GetCopyWait(m_copy, now));
}

void cStepClient::GoOnAlone(const cControlData &inputs)
{
    sClosedStep &step = m_steps[m_wanted % KEPT];
    for (int place = 0; place < NET_MOST_PLAYERS; place++) {
        step.sources[place] = place == m_place ? STEP_CAME : STEP_GONE;
        step.inputs[place] = place == m_place ? inputs : cControlData();
    }
    m_known[m_wanted % KEPT] = m_wanted + 1;
    m_wanted++;
}
