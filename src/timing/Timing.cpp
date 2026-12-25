// Timing.cpp — cMDTimer high-resolution timing service (PC reconstruction).
// PS2 oracle: Timing.cpp (LR2.MAP): gpTimer(), cMDTimer::cMDTimer(), GetTimeInMicroSeconds(uint*,
//   uint*), StartTiming(), StopTiming(), GetVFrame(). PC uses rdtsc + QueryPerformanceCounter/
//   timeGetTime (located via the QPC import IAT 0x52f14c). Byte-match target.
// PC cluster (Ghidra): gpTimer FUN_004b2960, ctor FUN_004b29b0, StartTiming FUN_004b2b90,
//   StopTiming FUN_004b2bc0, ReadTSC FUN_004b2c00 (rdtsc helper), GetTimeInMicroSeconds ...

#include <stdint.h>
#include "Timing.h"   // cMDTimer (this TU is its owner)
#include "MathsConstants.h"
#include "PlatformTime.h"


// THE cMDTimer VTABLE IS 0x00535c74, PROVEN FROM THE CTOR, NOT INFERRED: cMDTimer::cMDTimer opens
// `c7 06 74 5c 53 00` = `mov dword ptr [esi],0x00535c74`, i.e. it stores that address as the vptr at
// this+0. The table runs 0x535c74..0x535c94 -- EIGHT slots -- and is bounded on both sides by float
// constants in .rdata (0x535c70 and 0x535c94 both hold 0x40490fdb = 3.14159f), which is what fixes its
// length. Slot order:
//
//   slot 0  0x535c74 -> 0x004b2b90  StartTiming()
//   slot 1  0x535c78 -> 0x004b2bc0  StopTiming()
//   slot 2  0x535c7c -> 0x004b2c30  GetTimeInMilliSeconds()   <-- NOT a function: see below
//   slot 3  0x535c80 -> 0x004b2c40  GetTimeInMicroSeconds(unsigned int*,unsigned int*)
//   slot 4  0x535c84 -> 0x004b2cc0  GetRelativeTimeInMicroSeconds()
//   slot 5  0x535c88 -> 0x004b2b70  ResetTimers()
//   slot 6  0x535c8c -> 0x004b2b50  GetVFrame()
//   slot 7  0x535c90 -> 0x004b2b60  GetCPURating()
//
// SLOT 2 HAS NO PC FUNCTION BODY AT ALL. 0x004b2c30 is `ff 25 74 f2 52 00` = `jmp dword ptr
// [0x0052f274]`, the IAT thunk for WINMM's **timeGetTime** -- so the PC build satisfies
// GetTimeInMilliSeconds by pointing the vtable slot straight at the import. timeGetTime returns
// milliseconds, which is what names the slot; there is nothing here to reconstruct.

// cMDTimer::cMDTimer  (OG 0x004b29b0, 0x192 bytes; the PS2 one, 0x002076a0, only clears its members)
// The original counted the CPU's own cycles (rdtsc). It measured for a quarter of a second how many there are in a second,
// timed a small float loop for the CPU rating and left the process at normal priority. The port uses the system's clock,
// whose frequency is known.
cMDTimer::cMDTimer()
{
    m_depth = 0;
    m_frequency = (int64_t)PlatformTicksPerSecond();
    // 10000000 / the cycles of the loop. Only the detail a new game starts with comes from it (cGameManager::InitialiseGameData),
    // and that is highest from 46 on. A slow system needs a lower one.
    cpuRating = 46;
    ResetTimers();
}

// cMDTimer::GetVFrame  (OG FUN_004b2b50, 0x004b2b50, 5 bytes) -- vtable slot 6.
// `xor eax,eax / xor edx,edx / ret`: a 64-bit zero. VFrame is the PS2 video-frame counter (the oracle
// lists GetVFrame at 8 bytes in Timing.cpp); the PC build stubs it out rather than dropping the slot.
int64_t cMDTimer::GetVFrame()
{
    return 0;
}

// cMDTimer::GetTimeInMilliSeconds  (OG 0x004b2c30, 6 bytes) -- vtable slot 2.
// The OG slot is the WINMM timeGetTime import thunk itself (`jmp [0x0052f274]`).
unsigned int cMDTimer::GetTimeInMilliSeconds()
{
    return PlatformMilliseconds();
}

// cMDTimer::GetCPURating  (OG FUN_004b2b60, 0x004b2b60, 4 bytes) -- vtable slot 7.
// `mov eax,[ecx+0x70] / ret`. The ctor computes a CPU-speed figure near its tail (a divide against
// 0x00989680 = 10,000,000, or a 0x2710 = 10000 fallback) and stores it with `mov [esi+0x70],eax`;
// this returns it. That store is what attests the field AND the name -- the value is computed once at
// construction and only read back, which is what a "CPU rating" is.
int cMDTimer::GetCPURating()
{
    return cpuRating;
}

// ReadTSC  (OG FUN_004b2c00, 0x004b2c00, 0x23 bytes)  [name inferred: PC-only rdtsc reader]
uint64_t ReadTSC()
{
    return PlatformTicks();
}

// cMDTimer::StartTiming  (OG FUN_004b2b90, 0x004b2b90, 0x27 bytes)
// Push the current time onto the nesting-timer stack (depth at this+0x04, 8-byte entries at this+0x08).
void cMDTimer::StartTiming()
{
    m_stack[m_depth++] = ReadTSC();
}

// cMDTimer::ResetTimers  (OG FUN_004b2b70, 0x004b2b70, 0x1b bytes)  [name inferred]
// Latch the current TSC into the baseline fields at this+0x60 and this+0x68.
void cMDTimer::ResetTimers()
{
    uint64_t t = ReadTSC();
    m_lastTsc = t;
    m_resetTsc = m_lastTsc;
}

// cMDTimer::GetTimeInMicroSeconds  (OG FUN_004b2c40, 0x004b2c40, 0x71 bytes) -- vtable slot 3.
// Elapsed ticks since the ResetTimers baseline split into whole seconds (ticks / frequency) and the
// remainder converted to microseconds (remainder * 1000000 / frequency). Two out-pointers receive them.
int cMDTimer::GetTimeInMicroSeconds(unsigned int *pSec, unsigned int *pUsec)
{
    int64_t ticks = (int64_t)(ReadTSC() - m_resetTsc);
    int64_t secs = ticks / m_frequency;
    int64_t rem = ticks - secs * m_frequency;
    int64_t usec = (rem * 1000000) / m_frequency;
    *pSec = (unsigned int)secs;
    *pUsec = (unsigned int)usec;
    return (int)usec;
}

// cMDTimer::GetRelativeTimeInMicroSeconds  (OG FUN_004b2cc0, 0x004b2cc0, 0x41 bytes)  [name inferred]
// Microseconds since the last call: (rdtsc - baseline@+0x68) * 1e6 / frequency@+0x58, then re-baseline.
// PC-specific (rdtsc); NOT the PS2 cMDTimer::GetTimeInMicroSeconds (EE-timer/frame-rate, different).
int64_t cMDTimer::GetRelativeTimeInMicroSeconds()
{
    int64_t now = (int64_t)ReadTSC();
    int64_t us = ((now - (int64_t)m_lastTsc) * 1000000) / m_frequency;
    m_lastTsc = (uint64_t)now;
    return us;
}

// cMDTimer::StopTiming  (OG FUN_004b2bc0, 0x004b2bc0, 0x35 bytes)
// Pop the nesting-timer stack and return the elapsed ticks, 64-bit.
uint64_t cMDTimer::StopTiming()
{
    return ReadTSC() - m_stack[--m_depth];
}

// gpTimer  (OG FUN_004b2960, 0x004b2960, 0x33 bytes)
// Lazy function-local singleton: guarded construction on first call, atexit-registered dtor.
cMDTimer *gpTimer()
{
    static cMDTimer TheTimer;
    return &TheTimer;
}
