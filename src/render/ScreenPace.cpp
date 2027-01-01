// ScreenPace.cpp -- see ScreenPace.h. Port only.
#include "ScreenPace.h"
#include <algorithm>

static const float FIRST_SPARE = 4.0f, LEAST_SPARE = 2.5f;      // milliseconds
static const int   GOOD_TIME = 300;             // so many pictures without a late one are a good sign
static const int   FIRST_PATIENCE = 300, MOST_PATIENCE = 7200;
static const float LONG_WORK = 0.8f;             // of the period: no pause is to blame, and it will happen again
static const int   LATE = 30, VERY_LATE = 120, GOOD = 2, MOST_LATE = 300;    // each late one counts so much, each good one takes GOOD off: with more, one has to wait. Loading is not enough for it

static const int   HELD = 3;                     // so many in a row are no accident
static const int   FIRST_TRY = 600, MOST_TRY = 9600;            // pictures. Each try costs one that is late

cScreenPace::cScreenPace() : m_period(0.0f), m_work(0.0f), m_spare(FIRST_SPARE), m_numGood(0), m_lateness(0), m_numQueued(0), m_patience(FIRST_PATIENCE),
                             m_isHeld(0), m_numHeld(0), m_untilTry(0), m_tryPatience(FIRST_TRY)
{
}

void cScreenPace::Start(float period)
{
    *this = cScreenPace();
    m_period = period;
}

float cScreenPace::GetPause() const
{
    const float pause = m_period - m_work - m_spare;
    return m_period <= 0.0f || m_numQueued > 0 || m_work <= 0.0f || pause < 1.0f ? 0.0f : pause;
}

bool cScreenPace::CountHeld(float time)
{
    if (m_period <= 0.0f || m_isHeld || m_numQueued > 0)
        return false;
    if (time <= m_period * 1.02f) {             // a screen that takes pictures itself has the next one sooner
        m_numHeld = 0;
        m_tryPatience = FIRST_TRY;
        return false;
    }
    if (++m_numHeld >= HELD) {
        m_isHeld = 1;
        m_untilTry = m_tryPatience;
        m_tryPatience = std::min(m_tryPatience * 2, MOST_TRY);
    }
    return true;
}

void cScreenPace::Count(float interval, float work)
{
    if (m_period <= 0.0f)
        return;
    if (m_isHeld && --m_untilTry <= 0) {
        m_isHeld = 0;
        m_numHeld = HELD - 1;                   // one is enough now
    }
    if (m_numQueued > 0) {
        if (--m_numQueued == 0) {               // another try
            m_work = 0.0f;
            m_numGood = 0;
            m_lateness = MOST_LATE - 2 * LATE;  // three late ones are enough now
        }
        return;
    }
    const float pause = GetPause();
    const bool isLate = interval > m_period * 1.5f;
    if (isLate) {
        m_numGood = 0;
        // Something that took long by itself, like loading, says nothing about the pause.
        const bool isLong = work > m_period * LONG_WORK;
        if (pause > 0.0f && !isLong)
            m_spare = std::min(m_spare + 2.0f, m_period);
        else if ((m_lateness += isLong ? VERY_LATE : LATE) >= MOST_LATE) {
            m_numQueued = m_patience;
            m_patience = std::min(m_patience * 2, MOST_PATIENCE);
        }
    } else {
        m_lateness = std::max(m_lateness - GOOD, 0);
        m_numGood++;
    }
    if (m_numGood >= GOOD_TIME) {
        m_numGood = 0;
        m_patience = std::max(m_patience / 2, FIRST_PATIENCE);
        m_spare = std::max(m_spare - 0.5f, LEAST_SPARE);
    }
    m_work = work > m_work ? work : m_work + (work - m_work) * 0.02f;
}
