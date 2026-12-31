// NetDelay.cpp -- include/NetDelay.h. Port only.
#include "NetDelay.h"
#include <algorithm>

static const unsigned int STEPS_PER_SECOND = 30;
static const unsigned int SPARE = 8;            // milliseconds: a step begins with a picture, not when its time has come
static const unsigned int PASSING_ON = 16;      // the host passes on what came from the others with its next picture
static const int          RARE = 2;             // of the ways in the table that may take longer: then all wait for a moment
static const int          FEWEST = 8;           // ways before anything is concluded from them
static const int          MOST_PATIENCE = 60 * (int)STEPS_PER_SECOND;
static const unsigned int LONGEST_WAY = 2000;
static const unsigned int TOGETHER = 16;        // milliseconds. Answers are sent a step apart: those that come together were held up by the same thing

void cNetDelayMeter::Reset(int delay)
{
    *this = cNetDelayMeter();
    m_delay = std::max(delay, 1);
}

void cNetDelayMeter::Sent(unsigned int step, unsigned int now)
{
    m_steps[step % STEPS] = step;
    m_sentAt[step % STEPS] = now;
}

void cNetDelayMeter::Answered(int place, unsigned int step, unsigned int held, unsigned int now)
{
    if (place < 0 || place >= NET_MOST_PLAYERS || step == 0 || held >= NET_NOT_HELD || m_steps[step % STEPS] != step)
        return;
    const unsigned int passed = now - m_sentAt[step % STEPS];
    if (passed < held || passed - held > LONGEST_WAY)       // that cannot be
        return;
    sPlayer &player = m_players[place];
    const unsigned short way = (unsigned short)(passed - held);
    const bool isTogether = player.count > 0 && now - player.cameAt <= TOGETHER;
    player.cameAt = now;
    if (isTogether) {               // a wireless network that stands still for a moment is late once, not once for each step
        unsigned short &last = player.ways[(player.next + WAYS - 1) % WAYS];
        last = std::max(last, way);
        return;
    }
    player.ways[player.next] = way;
    player.next = (player.next + 1) % WAYS;
    player.count = std::min(player.count + 1, WAYS);
}

void cNetDelayMeter::Gone(int place)
{
    if (place >= 0 && place < NET_MOST_PLAYERS)
        m_players[place] = {};
}

// Not the average: whoever is late holds up everybody.
unsigned int cNetDelayMeter::FindUsualWay(const sPlayer &player)
{
    if (player.count < FEWEST)
        return 0;
    unsigned short sorted[WAYS];
    std::copy(player.ways, player.ways + player.count, sorted);
    const int wanted = player.count - 1 - (player.count == WAYS ? RARE : 0);
    std::nth_element(sorted, sorted + wanted, sorted + player.count);
    return sorted[wanted];
}

int cNetDelayMeter::For(unsigned int longest, unsigned int second)
{
    const unsigned int milliseconds = (longest + second + 1) / 2 + SPARE + (second != 0 ? PASSING_ON : 0);      // one way to the host, and one from there to the other player
    const unsigned int steps = (milliseconds * STEPS_PER_SECOND + 999) / 1000;
    return (int)std::min(std::max(steps, 1u), (unsigned int)NET_LONGEST_INPUT_DELAY);
}

// More without delay, because everybody waits until then, but only one step more each time: with two, everybody would go back to inputs that were sent
// with the old delay, and to that delay with them. Less only when that has been enough for a while.
int cNetDelayMeter::Update()
{
    unsigned int longest = 0, second = 0;
    for (const sPlayer &player : m_players) {
        const unsigned int way = FindUsualWay(player);
        second = std::max(second, std::min(way, longest));
        longest = std::max(longest, way);
    }
    if (longest == 0)
        return m_delay;
    const int wanted = For(longest, second);
    m_calm = wanted < m_delay ? m_calm + 1 : 0;
    if (wanted > m_delay) {
        m_delay++;
        if (!m_isGrowing)
            m_patience = std::min(m_patience * 2, MOST_PATIENCE);
    } else if (m_calm >= m_patience) {
        m_delay--;
        m_calm = 0;
    }
    m_isGrowing = wanted > m_delay;
    return m_delay;
}
