// NetSteps.cpp -- include/NetSteps.h. Port only.
#include "NetSteps.h"
#include <algorithm>

static bool IsPlace(int place) { return place >= 0 && place < NET_MOST_PLAYERS; }

void cStepCloser::Start(unsigned int now)
{
    *this = cStepCloser();
    m_start = now;
}

void cStepCloser::Join(int place)
{
    if (!IsPlace(place))
        return;
    m_players[place] = sPlayer();
    m_players[place].isHere = m_players[place].isAbsent = true;
}

void cStepCloser::Leave(int place)
{
    if (!IsPlace(place) || !m_players[place].isHere)
        return;
    m_players[place] = sPlayer();
    m_players[place].hasGone = true;
}

// The same inputs come several times, because each packet has those of the steps before again. Only the first time counts.
void cStepCloser::Take(int place, unsigned int step, const cControlData &inputs, unsigned int cameAt)
{
    if (!IsPlace(place) || !m_players[place].isHere || step >= m_next + MOST_AHEAD || step + MOST_AHEAD <= m_next)
        return;
    sPlayer &player = m_players[place];
    const unsigned int slot = step % MOST_AHEAD;
    if (player.came[slot] == step + 1)
        return;
    player.came[slot] = step + 1;
    const int margin = (int)(DueAt(step) - cameAt);
    if (!player.hasMargin || margin < player.margin.milliseconds)
        player.margin = { step, margin };
    player.hasMargin = true;
    if (step >= m_next) {
        player.waiting[slot] = inputs;
        return;
    }
    if (player.isAbsent)            // meanwhile the computer has driven, and what was pressed then is over
        return;
    for (int i = 0; i < 2; i++)     // too late, but a press is not lost: it counts in the next step
        player.pressed[i] = (unsigned char)(player.pressed[i] | (inputs.m_buttons[i] & ~player.last.m_buttons[i]));
}

bool cStepCloser::Close(unsigned int now, sClosedStep &closed)
{
    const int late = (int)(now - DueAt(m_next));
    if (late < 0)
        return false;
    if (late > (int)LONGEST_PAUSE)      // else many steps would be closed at once, all without inputs
        m_start += (unsigned int)late;
    closed = sClosedStep();
    for (int place = 0; place < NET_MOST_PLAYERS; place++) {
        sPlayer &player = m_players[place];
        if (!player.isHere) {
            closed.sources[place] = player.hasGone ? STEP_GONE : STEP_ABSENT;
            continue;
        }
        const unsigned int slot = m_next % MOST_AHEAD;
        if (player.came[slot] == m_next + 1) {
            player.last = player.waiting[slot];
            player.isAbsent = false;
            player.repeated = 0;
            closed.sources[place] = STEP_CAME;
        } else if (!player.isAbsent && ++player.repeated <= LONGEST_REPEAT) {
            closed.sources[place] = STEP_REPEATED;
        } else {
            player.isAbsent = true;
            player.last = cControlData();
            player.pressed[0] = player.pressed[1] = 0;
            continue;
        }
        closed.inputs[place] = player.last;
        for (int i = 0; i < 2; i++) {       // only in this step: `last` stays without it
            closed.inputs[place].m_buttons[i] = (unsigned char)(player.last.m_buttons[i] | player.pressed[i]);
            player.pressed[i] = 0;
        }
    }
    m_next++;
    return true;
}

unsigned int cStepCloser::GetWait(unsigned int now) const
{
    return (unsigned int)std::max((int)(DueAt(m_next) - now), 0);
}

bool cStepCloser::TakeMargin(int place, sStepMargin &margin)
{
    if (!IsPlace(place) || !m_players[place].hasMargin)
        return false;
    margin = m_players[place].margin;
    m_players[place].hasMargin = false;
    return true;
}

void cStepTiming::Reset(int guess)
{
    *this = cStepTiming(m_rare);
    m_offset = guess;
}

void cStepTiming::Take(int offset, unsigned int now)
{
    if (m_count > 0 && now - m_cameAt < TOGETHER) {
        m_offsets[m_newest] = std::max(m_offsets[m_newest], offset);
    } else {
        m_newest = (m_newest + 1) % WAYS;
        m_offsets[m_newest] = offset;
        m_count = std::min(m_count + 1, WAYS);
    }
    m_cameAt = now;
}

int cStepTiming::Update()
{
    if (!IsKnown())
        return m_offset;
    int sorted[WAYS];
    int count = 0;
    for (int i = 0; i < m_count; i++)       // the last ones, whatever place the first one had
        sorted[count++] = m_offsets[(m_newest + WAYS - i) % WAYS];
    const int wanted = count - 1 - m_rare * count / WAYS;
    std::nth_element(sorted, sorted + wanted, sorted + count);
    const int enough = sorted[wanted];
    if (m_isGuess) {
        m_offset = enough;
        m_isGuess = false;
    } else if (enough >= m_offset) {
        m_offset = std::min(enough, m_offset + FASTER);
        m_calm = 0;
    } else if (++m_calm > PATIENCE) {
        if (m_offset - enough > FAR_OFF)        // as after a beginning in which nothing got through: that must not last for minutes
            m_offset -= (m_offset - enough) / QUICKLY;
        else if (m_calm % SLOWLY == 0)
            m_offset--;
    }
    return m_offset;
}

void cStepClock::Reset(unsigned int now, unsigned int roundTrip)
{
    *this = cStepClock();
    m_start = now;
    m_send.Reset((int)roundTrip);
}

void cStepClock::Closed(unsigned int step, unsigned int cameAt)
{
    m_play.Take((int)(cameAt - (m_start + NetStepTime(step))), cameAt);
}

void cStepClock::Sent(unsigned int step, unsigned int now)
{
    m_sent[step % STEPS] = step + 1;
    m_sentAt[step % STEPS] = now;
}

// Sent `margin` milliseconds later they would have been there just in time. That does not depend on when they really left, so correcting it does not swing.
void cStepClock::Answered(const sStepMargin &margin, unsigned int cameAt)
{
    if (m_sent[margin.step % STEPS] != margin.step + 1)
        return;
    const int latest = (int)(m_sentAt[margin.step % STEPS] - (m_start + NetStepTime(margin.step))) + margin.milliseconds;
    m_send.Take(-latest, cameAt);
}

void cStepClock::Update()
{
    m_play.Update();
    m_send.Update();
}
