#ifndef LR2_MULTIMEDIATIMER_H
#define LR2_MULTIMEDIATIMER_H

// The Windows multimedia timer and the named mutexes that go with it. PC-only; every name here, the file name
// included, is [inferred].
#include <windows.h>
#include <mmsystem.h>

struct cMultimediaTimer {
    cMultimediaTimer() { m_period = 0; }
    int  Initialise();                                                  // 0x004f4a60
    void Shutdown();                                                    // 0x004f4af0
    int  StartEvent(MMRESULT *event, LPTIMECALLBACK callback, UINT delay);   // 0x004f4b10
    void StopEvent(MMRESULT *event);                                    // 0x004f4b40
    int  CreateNamedMutex(const char *name, HANDLE *mutex);             // 0x004f4b60
    void CloseNamedMutex(HANDLE *mutex);                                // 0x004f4b90
    HANDLE LockNamedMutex(const char *name, int wait);                  // 0x004f4bb0
    void UnlockNamedMutex(HANDLE *mutex);                               // 0x004f4c00

    UINT m_period;             // +0x00  milliseconds, 0 = timeBeginPeriod is not in force
};

extern cMultimediaTimer  gMultimediaTimer;     // 0x006e4e64
extern cMultimediaTimer *gpMultimediaTimer;    // 0x006e4e6c

int  InitialiseMultimediaTimer();              // 0x004f4a40
void ShutdownMultimediaTimer();                // 0x004f4ad0

#endif // LR2_MULTIMEDIATIMER_H
