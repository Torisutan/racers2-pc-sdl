// LapTimer.cpp — race lap timing (PC reconstruction). PS2 oracle: LapTimer.cpp.
// See include/LapTimer.h for the shared layout.

#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include "LapTimer.h"
#include "MathsConstants.h"
#include <iterator>      // std::size

// cLapTimer::cLapTimer(sInitLapTimer*) (PC 0x004c17b0, inlined in PAL 0x00263c70)
cLapTimer::cLapTimer(sInitLapTimer *init)
    : cObject(9, init, 0), m_held(1), m_lastLap(0.0f), m_unk70(0),
      m_maxLaps(init->maxLaps), m_numLaps(0), m_lapTimes(0),
      m_maxBest(init->maxBest), m_numBest(0), m_bestTimes(0)
{
}

// 0x004c1650. Install the two separators and terminate the eight-character time.
cTimerText::cTimerText(float time, unsigned char separator)
{
    m_text[5] = (char)separator;
    m_text[2] = (char)separator;
    m_text[8] = 0;
    ConvertTimeToText(time);
}

// 0x004c1680. LR2.MAP names SetBlankTime__10cTimerTextFUc.
void cTimerText::SetBlankTime(unsigned char c)
{
    m_text[1] = (char)c;
    m_text[0] = (char)c;
    m_text[4] = (char)c;
    m_text[3] = (char)c;
    m_text[7] = (char)c;
    m_text[6] = (char)c;
}

// cLapTimer::~cLapTimer() (PC 0x004c1920). VC6 emits the slot-0 deleting destructor at 0x004c18c0.
cLapTimer::~cLapTimer()
{
}

// cLapTimerManager::cLapTimerManager(sInitCObject*) (PC 0x004c1a10, PAL 0x00263bc0)
cLapTimerManager::cLapTimerManager(sInitCObject *init)
    : cObject(9, init, 0), m_memStore(0), m_memUsed(0)
{
    for (int i = 0; i < MOST_RACERS; ++i)
        m_timers[i] = 0;
}

// cLapTimerManager::ShutDownObject()  (OG 0x004c1b80, 0x52 bytes; PS2 0x00263f60, vtable slot 7) — walk the
// 8 lap-timer slots (@+0x58..+0x74) BACKWARD twice: first shut each timer down (vtable slot 7, all 8 assumed
// live), then run the cObject base teardown, then delete each surviving timer (vtable slot 0 scalar-dtor,
// null-checked). Finally hand the LapTimesMemStore buffer (@+0x78) back to the memory system.
void cLapTimerManager::ShutDownObject()
{
    // Each timer through its cObject vtable: slot 7 (ShutDownObject), then `delete` = null test + slot 0.
    for (int i = MOST_RACERS - 1; i >= 0; i--)
        m_timers[i]->ShutDownObject();
    cObject::ShutDownObject();
    for (int i = MOST_RACERS - 1; i >= 0; i--)
        delete m_timers[i];
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(m_memStore);
}

// cLapTimer::UpdateObject(float) (OG 0x004c1830, 0x8c bytes; PAL 0x002641d0)
int cLapTimer::UpdateObject(float dt)
{
    if (m_held)
        return 0;
    m_raceTime.AddTime(dt);
    m_lapTime.AddTime(dt);
    return 1;
}

// cLapTimer::InitialiseObject() (PC 0x004c18e0, PAL 0x002639e0)
void cLapTimer::InitialiseObject()
{
    cObject::InitialiseObject();
    m_held = 1;
    m_lastLap = 0;
    m_unk70 = 0;
    m_numLaps = 0;
    m_numBest = 0;
    m_lapTimes = 0;
    m_bestTimes = 0;
    m_maxBest = static_cast<sInitLapTimer *>(m_objInit)->maxBest;
    m_maxLaps = static_cast<sInitLapTimer *>(m_objInit)->maxLaps;
}

// GetLapTimer (PC 0x004c1be0, PAL 0x00264010). Both scan from slot zero and
// accept either sleep bit. Only the update sleep bit is cleared on checkout.
cLapTimer *cLapTimerManager::GetLapTimer(int maxLaps, int maxBest)
{
    cLapTimer **slot = m_timers;
    for (int i = 0; i < MOST_RACERS; ++i, ++slot) {
        cLapTimer *timer = *slot;
        if (timer->m_State.editorSleepAll | timer->m_State.sleepUpdate) {
            RequestLapTimesMemStore(timer, maxLaps, maxBest);
            timer->ClearTimes();
            timer->m_State.SetSleepingUpdate(0);
            return timer;
        }
    }
    return 0;
}

// cLapTimerManager::RequestLapTimesMemStore(cLapTimer*, int, int)  (OG 0x004c1c50, 0x5f bytes)
// Carve two slices out of the shared LapTimesMemStore buffer (@+0x78, running index @+0x7c) for the
// timer's lap-time (@timer+0x7c, size a) and best-time (@timer+0x88, size b) arrays; record the sizes.
void cLapTimerManager::RequestLapTimesMemStore(cLapTimer *timer, int a, int b)
{
    if (a > 0) {
        timer->m_lapTimes = m_memStore + m_memUsed;
        m_memUsed += a;
    }
    if (b > 0) {
        timer->m_bestTimes = m_memStore + m_memUsed;
        m_memUsed += b;
        timer->m_maxLaps = a;
        timer->m_maxBest = b;
        return;
    }
    timer->m_maxLaps = a;
    timer->m_maxBest = b;
}

// cTimerText::ConvertTimeToText(float)  (OG 0x004c16a0, 0x106; PS2 ConvertTimeToText__10cTimerTextFf
// @0x2637e0) -- render `time` seconds into this object's eight text bytes as "MM:SS.CC".
//
// A negative time means "no time set": every DIGIT slot is filled with '-' (the separators at +2/+5 seeded
// by the ctor are left alone), which is why the fill helper is reached with 0x2d.
//
// The minutes/seconds come from the time biased by -0.49 (so a value a hair under a whole second still
// reads as that second) and the centiseconds from time*100, both taken modulo to two digits each.
void cTimerText::ConvertTimeToText(float time)
{
    if (time < 0.0f) {
        SetBlankTime('-');
        return;
    }
    // PS2 0x2637e0 inlines FloatToInt twice (its +-0.49999 rounding); PC's inlined body is fld/fistp.
    int whole = FloatToInt(time - 0.49f);
    int mins  = whole / 60;
    int secs  = whole - mins * 60;   // PC reuses the quotient (lea/shl, no 2nd idiv); `% 60` = 95.7
    int cs    = FloatToInt(time * 100.0f) % 100;
    m_text[0] = (char)((mins / 10) % 10) + '0';
    m_text[1] = (char)(mins % 10) + '0';
    m_text[3] = (char)((secs / 10) % 10) + '0';
    m_text[4] = (char)(secs % 10) + '0';
    m_text[6] = (char)((cs / 10) % 10) + '0';
    m_text[7] = (char)(cs % 10) + '0';
}

#include <stdio.h>

// The runtime-filled .data name buffer at 0x00553888 — NOT a string literal. Shared with
// cCheckPointSupervisor::InitialiseObject 0x004bc050 and the two Race*.cpp InitialiseObjects; note it lands
// in the descriptor's `name` slot here and in its `owner` slot there, so it is a generic scratch name, not
// an "owner" per se.

// cLapTimerManager::InitialiseObject() (PC 0x004c1a60, PAL 0x00263c70)
void cLapTimerManager::InitialiseObject()
{
    sInitLapTimer arg(sInitCObject(0xe, String24(""), m_objName));   // the timers read it again in their InitialiseObject
    if (!m_State.flag23) {
        m_memStore = (float *)
            cMemorySystem::GetMemorySys()->GetMemoryHigh(MOST_RACERS * 15 * sizeof(float), "LapTimesMemStore");
        char buf[16];
        for (int i = 0; i < MOST_RACERS; i++) {
            snprintf(buf, std::size(buf), "Lap Timer %d", i);
            arg.name = String24(buf);
            cLapTimer *t = new cLapTimer(&arg);
            m_timers[i] = t;
            t->m_State.SetFlag22(1);
        }
    }
    cObject::InitialiseObject();
    for (int k = 0; k < MOST_RACERS; k++)
        m_timers[k]->InitialiseObject();
}

// cLapTimer::NewLap() (OG 0x004c1930, 0xdb bytes; PAL 0x00263aa0)
int cLapTimer::NewLap()
{
    int best = 0;
    float lapTime = m_lapTime.fraction + m_lapTime.whole;
    if (m_numBest == 0 || lapTime < m_bestTimes[0])
        best = 1;

    if (m_numLaps < m_maxLaps)
        m_lapTimes[m_numLaps++] = lapTime;

    if (m_numBest < m_maxBest ||
        (m_numBest > 0 && lapTime < m_bestTimes[m_numBest - 1])) {
        float *dest = m_bestTimes + m_numBest;
        if (m_numBest == m_maxBest)
            --dest;
        float *prev = dest - 1;
        while (prev >= m_bestTimes) {
            if (*prev <= lapTime)
                break;
            *dest-- = *prev--;
        }
        *dest = lapTime;
        if (m_numBest < m_maxBest)
            ++m_numBest;
    }

    m_lastLap = lapTime;
    sElapsedTime zeroTime;
    m_lapTime = zeroTime;
    return best;
}
