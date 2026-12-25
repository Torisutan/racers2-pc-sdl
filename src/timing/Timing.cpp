// Timing.cpp — cMDTimer high-resolution timing service (PC reconstruction).
// PS2 oracle: Timing.cpp (LR2.MAP): gpTimer(), cMDTimer::cMDTimer(), GetTimeInMicroSeconds(uint*,
//   uint*), StartTiming(), StopTiming(), GetVFrame(). PC uses rdtsc + QueryPerformanceCounter/
//   timeGetTime (located via the QPC import IAT 0x52f14c). Byte-match target.
// PC cluster (Ghidra): gpTimer FUN_004b2960, ctor FUN_004b29b0, StartTiming FUN_004b2b90,
//   StopTiming FUN_004b2bc0, ReadTSC FUN_004b2c00 (rdtsc helper), GetTimeInMicroSeconds ...

#include "Timing.h"   // cMDTimer (this TU is its owner)
#include "MathsConstants.h"
#include <windows.h>
#include <mmsystem.h>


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
// Measure the clock: count TSC ticks over a quarter of a second, by the performance counter or, without one, by
// timeGetTime, then time a small float loop for the CPU rating.
cMDTimer::cMDTimer()
{
    m_depth = 0;
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    LARGE_INTEGER frequency;
    if (!QueryPerformanceFrequency(&frequency)) {
        unsigned int start = GetTimeInMilliSeconds();
        unsigned int now;
        do {
            now = GetTimeInMilliSeconds();
        } while (now == start);
        StartTiming();
        now += 250;
        while (start < now)
            start = GetTimeInMilliSeconds();
    } else {
        LARGE_INTEGER start;
        LARGE_INTEGER now;
        QueryPerformanceCounter(&start);
        now = start;
        do {
            QueryPerformanceCounter(&now);
        } while (now.QuadPart == start.QuadPart);
        StartTiming();
        __int64 end = now.QuadPart + frequency.QuadPart / 4;
        while (start.QuadPart < end)
            QueryPerformanceCounter(&start);
    }
    m_frequency = StopTiming() * 4;
    float a = 1.0f;
    float b = 2.0f;
    float c = 3.0f;
    float d = 4.0f;
    float result;
    StartTiming();
    // 100000 times result = a * b + c - d. Inline asm by owner ruling timer-ctor-asm-loop.
    __asm {
        mov  ecx, 100000
    again:
        fld  a
        fmul b
        fadd c
        fsub d
        fstp result
        dec  ecx
        jnz  again
    }
    __int64 cycles = StopTiming();
    cpuRating = cycles > 1000 ? (int)(10000000 / cycles) : 10000;
    SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
    ResetTimers();
}

// cMDTimer::GetVFrame  (OG FUN_004b2b50, 0x004b2b50, 5 bytes) -- vtable slot 6.
// `xor eax,eax / xor edx,edx / ret`: a 64-bit zero. VFrame is the PS2 video-frame counter (the oracle
// lists GetVFrame at 8 bytes in Timing.cpp); the PC build stubs it out rather than dropping the slot.
__int64 cMDTimer::GetVFrame()
{
    return 0;
}

// cMDTimer::GetTimeInMilliSeconds  (OG 0x004b2c30, 6 bytes) -- vtable slot 2.
// The OG slot is the WINMM timeGetTime import thunk itself (`jmp [0x0052f274]`), so the body is the call.
unsigned int cMDTimer::GetTimeInMilliSeconds()
{
    return timeGetTime();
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
unsigned __int64 ReadTSC()
{
    unsigned __int64 t;
    __asm {
        push eax
        push edx
        push ecx
        mov  ecx, 0x10
        rdtsc
        pop  ecx
        mov  dword ptr t, eax
        mov  dword ptr t+4, edx
        pop  edx
        pop  eax
    }
    return t;
}

// cMDTimer::StartTiming  (OG FUN_004b2b90, 0x004b2b90, 0x27 bytes)
// Push the current CPU timestamp (rdtsc) onto the nesting-timer stack (depth at this+0x04,
// 8-byte entries at this+0x08). Entirely inline asm (which is why MSVC keeps the frame pointer).
void cMDTimer::StartTiming()
{
    __asm {
        mov  ecx, 0x10
        rdtsc
        mov  ebx, this
        mov  ecx, [ebx+4]
        inc  dword ptr [ebx+4]
        lea  ebx, [ebx+8]
        mov  [ebx+ecx*8], eax
        mov  [ebx+ecx*8+4], edx
    }
}

// cMDTimer::ResetTimers  (OG FUN_004b2b70, 0x004b2b70, 0x1b bytes)  [name inferred]
// Latch the current TSC into the baseline fields at this+0x60 and this+0x68.
void cMDTimer::ResetTimers()
{
    unsigned __int64 t = ReadTSC();
    m_lastTsc = t;
    m_resetTsc = m_lastTsc;
}

// cMDTimer::GetTimeInMicroSeconds  (OG FUN_004b2c40, 0x004b2c40, 0x71 bytes) -- vtable slot 3.
// Elapsed ticks since the ResetTimers baseline split into whole seconds (ticks / frequency) and the
// remainder converted to microseconds (remainder * 1000000 / frequency). Two out-pointers receive them.
int cMDTimer::GetTimeInMicroSeconds(unsigned int *pSec, unsigned int *pUsec)
{
    __int64 ticks = ReadTSC() - m_resetTsc;
    __int64 secs = ticks / m_frequency;
    __int64 rem = ticks - secs * m_frequency;
    __int64 usec = (rem * 1000000) / m_frequency;
    *pSec = (unsigned int)secs;
    *pUsec = (unsigned int)usec;
    return (int)usec;
}

// cMDTimer::GetRelativeTimeInMicroSeconds  (OG FUN_004b2cc0, 0x004b2cc0, 0x41 bytes)  [name inferred]
// Microseconds since the last call: (rdtsc - baseline@+0x68) * 1e6 / frequency@+0x58, then re-baseline.
// PC-specific (rdtsc); NOT the PS2 cMDTimer::GetTimeInMicroSeconds (EE-timer/frame-rate, different).
__int64 cMDTimer::GetRelativeTimeInMicroSeconds()
{
    __int64 now = ReadTSC();
    __int64 us = ((now - (__int64)m_lastTsc) * 1000000) / m_frequency;
    m_lastTsc = now;
    return us;
}

// cMDTimer::StopTiming  (OG FUN_004b2bc0, 0x004b2bc0, 0x35 bytes)
// Pop the nesting-timer stack and return elapsed CPU cycles (rdtsc - pushed start), 64-bit.
unsigned __int64 cMDTimer::StopTiming()
{
    unsigned __int64 t;
    __asm {
        mov  ecx, 0x10
        rdtsc
        mov  ebx, this
        dec  dword ptr [ebx+4]
        mov  ecx, [ebx+4]
        lea  ebx, [ebx+8]
        sub  eax, [ebx+ecx*8]
        sbb  edx, [ebx+ecx*8+4]
        mov  dword ptr t, eax
        mov  dword ptr t+4, edx
    }
    return t;
}

// gpTimer  (OG FUN_004b2960, 0x004b2960, 0x33 bytes)
// Lazy function-local singleton: guarded construction on first call, atexit-registered dtor.
cMDTimer *gpTimer()
{
    static cMDTimer TheTimer;
    return &TheTimer;
}
