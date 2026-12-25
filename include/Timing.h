// Timing.h -- cMDTimer, the high-resolution timing service (compiland Timing.cpp; PS2 LR2.MAP Timing.cpp).
#ifndef TIMING_H
#define TIMING_H
#include "LayoutCheck.h"

// cTimer -- the PS2-attested abstract timer interface (cTimer::__vt 0x0039a9e0, 8 slots; only GetVFrame has
// a body there, 0x002079c0). Modelled as cMDTimer's base FOR A LAYOUT REASON TOO: a class that owns its
// vptr AND has __int64 members gets an 8-aligned first member under MSVC (vfptr padded to 8), which would
// put m_depth at +0x08, but the OG reads it at +0x04 (StartTiming/StopTiming). A vptr-only base of size 4
// is what puts it there. VC6 drops the cTimer vptr store in the ctor,
// as the OG does (0x004b29b0).
struct cTimer {
    virtual void StartTiming() = 0;                                    // slot 0
    virtual unsigned __int64 StopTiming() = 0;                         // slot 1
    virtual unsigned int GetTimeInMilliSeconds() = 0;                  // slot 2 [return inferred]
    virtual int GetTimeInMicroSeconds(unsigned int *, unsigned int *) = 0; // slot 3 [return inferred]
    virtual __int64 GetRelativeTimeInMicroSeconds() = 0;               // slot 4
    virtual void ResetTimers() = 0;                                    // slot 5
    virtual __int64 GetVFrame() { return 0; }                          // slot 6 (PS2 cTimer::GetVFrame)
    virtual int GetCPURating() = 0;                                    // slot 7
};

// The timer singleton object (@0x654ba0), handed out by gpTimer(). Overrides all eight cTimer slots in
// PS2 order (cMDTimer::__vt 0x0039a9b8); PC vtable 0x00535c74 (see Timing.cpp).
struct cMDTimer : cTimer {
    cMDTimer();                        // FUN_004b29b0
    void StartTiming();                               // slot 0  0x004b2b90
    unsigned __int64 StopTiming();                    // slot 1  0x004b2bc0
    unsigned int GetTimeInMilliSeconds();             // slot 2  -> the timeGetTime import (see cpp)
    int GetTimeInMicroSeconds(unsigned int *, unsigned int *); // slot 3  0x004b2c40
    __int64 GetRelativeTimeInMicroSeconds();          // slot 4  0x004b2cc0 (PS2 stubs it, PC uses rdtsc)
    void ResetTimers();                               // slot 5  0x004b2b70
    __int64 GetVFrame();                              // slot 6  0x004b2b50
    int     GetCPURating();                           // slot 7  0x004b2b60
    // 04.12.2026: layout from StartTiming/StopTiming (+0x04 depth, +0x08 8-byte stack), ResetTimers and
    // GetRelativeTimeInMicroSeconds (+0x58 / +0x60 / +0x68). Names [inferred]. vptr at +0x00.
    int              m_depth;        // +0x04  nesting-timer stack depth
    unsigned __int64 m_stack[10];    // +0x08  pushed rdtsc start values
    __int64          m_frequency;    // +0x58  TSC ticks per second (GetRelativeTimeInMicroSeconds divisor)
    unsigned __int64 m_resetTsc;     // +0x60  baseline latched by ResetTimers
    unsigned __int64 m_lastTsc;      // +0x68  re-baselined by GetRelativeTimeInMicroSeconds
    int  cpuRating;      // +0x70  written by the ctor (`mov [esi+0x70],eax`), read by GetCPURating
};
LR2_CHECK((unsigned)&((cMDTimer *)0)->cpuRating == 0x70);

cMDTimer *gpTimer();   // 0x004b2960 (PS2 0x002074b0) -- lazy function-local singleton

#endif