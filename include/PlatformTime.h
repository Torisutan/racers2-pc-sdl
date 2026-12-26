#ifndef LR2_PLATFORMTIME_H
#define LR2_PLATFORMTIME_H

// Time, for the game code. Port only; implemented in src/platform/sdl/Time.cpp.

// A clock that never goes back or stops. Its start is not defined, only differences mean something.
unsigned long long PlatformTicks();
unsigned long long PlatformTicksPerSecond();
unsigned int       PlatformMilliseconds();      // the same clock; starts again at 0 after 49 days
void               PlatformSleep(unsigned int milliseconds);
void               PlatformSleepUntil(unsigned long long ticks);     // to a fraction of a millisecond, never too short

// Calls `callback` every `milliseconds` on a thread of its own, the first time after one period. Calls that are missed
// are left out. 0 if it cannot be started.
struct cPlatformTimer;
cPlatformTimer *PlatformStartTimer(void (*callback)(), unsigned int milliseconds);
// Waits for a running call, so the callback must not wait for anything the caller holds. 0 is allowed.
void PlatformStopTimer(cPlatformTimer *timer);

#endif // LR2_PLATFORMTIME_H
