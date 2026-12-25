#ifndef LR2_LAPTIMER_H
#define LR2_LAPTIMER_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// LapTimer.cpp — race lap timing (cLapTimer / cLapTimerManager / cTimerText). PS2 oracle: LapTimer.cpp.
// PC cluster ~0x004c14f0-0x004c1c80. cLapTimer obj vtable 0x005363d8 (size 0x8c), cLapTimerManager obj
// vtable 0x0053642c (size 0x80). The manager owns a cLapTimer*[8] array @this+0x58, a "LapTimesMemStore"
// buffer ptr @+0x78, and a running alloc index @+0x7c.

struct cLapTimer;

#include "MemorySystem.h"   // cMemorySystem::GetMemorySys / FreeMemory (ShutDownObject frees the LapTimesMemStore)

void operator delete(void *p);                   // 0x004a41b0

// (cLapTimerSub, the placeholder-virtual view of the pooled timers, retired 03.12.2026: the manager now
// reaches them as real cLapTimer* through the cObject vtable -- InitialiseObject/ShutDownObject and delete.)

// LR2.MAP names the constructor descriptor sInitLapTimer. Both builds copy its
// sInitCObject base (0x34 bytes) and initialize the two capacity fields separately.
struct sInitLapTimer : sInitCObject {
    int maxLaps;   // +0x34  capacity of the lap history [inferred]
    int maxBest;   // +0x38  capacity of the fastest-lap list [inferred]
    sInitLapTimer(const sInitCObject &base) : sInitCObject(base), maxLaps(0), maxBest(0) {}
};
// [inferred] UpdateObject carries whole seconds out of the fractional part.
// NewLap copies a zero time into the current lap, preserving the race time.
struct sElapsedTime {
    float whole;
    float fraction;

    sElapsedTime() : whole(0.0f), fraction(0.0f) {}
    float GetSeconds() const { return fraction + whole; }   // [inferred]
    void Clear() { whole = fraction = 0.0f; }               // [inferred]

    void AddTime(float dt)
    {
        fraction = dt + fraction;
        while (fraction > 1.0f) {
            fraction -= 1.0f;
            whole += 1.0f;
        }
    }
};

struct cLapTimer : cObject {
    int          m_held;                         // +0x58  nonzero = timer paused/finished
    sElapsedTime m_raceTime;                     // +0x5c  elapsed since the race started
    sElapsedTime m_lapTime;                      // +0x64  elapsed on the current lap
    // +0x6c..+0x88 (03.12.2026) read off NewLap 0x004c1930 + RequestLapTimesMemStore 0x004c1c50 +
    // InitialiseObject 0x004c18e0: the closed lap time, then two (capacity, count, array) lists carved
    // out of the manager's LapTimesMemStore -- every lap in order, and the sorted best times.
    float  m_lastLap;                            // +0x6c  lap just closed (NewLap)
    int    m_unk70;                              // +0x70  cleared by InitialiseObject
    int    m_maxLaps;                            // +0x74  capacity of m_lapTimes
    int    m_numLaps;                            // +0x78
    float *m_lapTimes;                           // +0x7c
    int    m_maxBest;                            // +0x80  capacity of m_bestTimes
    int    m_numBest;                            // +0x84
    float *m_bestTimes;                          // +0x88  sorted ascending
    // LR2.MAP __ct__9cLapTimerFP13sInitLapTimer, inlined by the PAL manager.
    cLapTimer(sInitLapTimer *init);              // 0x004c17b0
    virtual int GetObjectSize() { return sizeof(*this); }  // slot 20, 0x004c1820
    int  NewLap();                               // 0x004c1930 (PS2 NewLap__9cLapTimerFv) -- nonzero if the best table is empty or this lap beats its fastest entry
    virtual void InitialiseObject();                     // InitialiseObject, 0x004c18e0
    virtual int ReInitialisable() { return 0; }         // ReInitialisable, PAL 0x002641b0
    // 0x004c1830 (vtable slot 6; PS2 UpdateObject__9cLapTimerFf 0x2641d0) -- advance the two running
    // fractional accumulators (+0x60 race, +0x68 lap) by dt and carry whole seconds into the
    // other float of each pair (+0x5c, +0x64). Returns 0 while the timer is held (+0x58 non-zero), 1 otherwise.
    virtual int UpdateObject(float dt);              // UpdateObject(float)
    // [inferred] names and inline form. The same six stores stand in ResetTimers 0x004bc71d, ResetInfo 0x004bcb81 and
    // GetLapTimer 0x004c1c23; ResetTimers reads m_held between them, IncrementLap makes the same "hold it" test.
    void ClearTimes()
    {
        m_raceTime.Clear();
        m_lapTime.Clear();
        m_numBest = 0;
        m_numLaps = 0;
    }
    void Hold()
    {
        if (m_held == 0)
            m_held = 1;
    }
    virtual ~cLapTimer();                        // 0x004c1920, deleting destructor 0x004c18c0 (slot 0)
};

struct cLapTimerManager : cObject {   // size 0x80 (GetObjectSize)
    cLapTimer *m_timers[8];                      // +0x58  the pooled timers
    float     *m_memStore;                       // +0x78  "LapTimesMemStore" (0x1e0 bytes = 120 floats)
    int        m_memUsed;                        // +0x7c  floats handed out so far
    // 0x004c1a10. **NAME ORACLE-ATTESTED 2026-08-13**: the PS2 twin of
    // cCheckPointSupervisor::InitialiseObject calls it as __ct__16cLapTimerManagerFP12sInitCObject,
    // which also fixes the parameter type.
    cLapTimerManager(sInitCObject *init);        // 0x004c1a10
    virtual int GetObjectSize() { return sizeof(*this); }  // slot 20, 0x004c1a50
    // 0x004c1a60 (vtable slot 4) -- grab the LapTimesMemStore, build all eight pooled cLapTimers from an
    // sInitLapTimer named "Lap Timer %d", then base-init and run each timer's own InitialiseObject.
    virtual void InitialiseObject();                     // InitialiseObject
    virtual int ReInitialisable() { return 0; }         // ReInitialisable, PAL 0x002641a0
    void RequestLapTimesMemStore(cLapTimer *timer, int a, int b);  // 0x004c1c50
    cLapTimer *GetLapTimer(int a, int b);        // 0x004c1be0  find a free timer, configure + return it
    virtual void ShutDownObject();                     // ShutDownObject, 0x004c1b80
};

// cTimerText — a small value class holding the rendered race time as TEXT: eight characters "MM:SS.CC"
// plus a NUL at +8. Not cObject-derived.
//
// CORRECTED 2026-07-31. This was modelled as "9 colour bytes ... two channels of each colour triple",
// which fit the stores but not their meaning. cTimerText::ConvertTimeToText 0x004c16a0 settles it: it
// writes ASCII DIGITS ('0' + n) to exactly +0,+1,+3,+4,+6,+7 -- skipping +2 and +5, which is precisely
// where "MM:SS.CC" puts its separators -- and on the negative-time path it fills those same six slots with
// **0x2d, the character '-'**. A colour is not 0x2d and does not skip two bytes in the middle. So the ctor's
// second parameter is the SEPARATOR character (written to +2 and +5), and +8 is a string terminator.
struct cTimerText {
    char m_text[9];   // +0..+7 = "MM:SS.CC", +8 = NUL

    cTimerText(float time, unsigned char separator);  // 0x004c1650
    void ConvertTimeToText(float time);               // 0x004c16a0
    // 0x004c1680. Fill all six digit slots, preserving both separators.
    void SetBlankTime(unsigned char c);
};

LR2_CHECK(sizeof(cLapTimer) == 0x8c);
LR2_CHECK(sizeof(cLapTimerManager) == 0x80);

#endif // LR2_LAPTIMER_H

