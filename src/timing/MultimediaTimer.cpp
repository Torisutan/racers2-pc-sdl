// MultimediaTimer.cpp [inferred file name] -- the PC build's periodic timer and named mutexes, used by the control
// interface's polling (0x004b94c0..0x004b95a8). Its own .obj: 0x004f4a00 (the start-up 2*PI) to 0x004f4c25, between
// the last start-up code of the previous .obj and the 2*PI 0x004f4c40 of scInterface Implementation.cpp. PC-only.
#include "MathsConstants.h"      // TWOPI: this compiland's copy is 0x006e4e68
#include "MultimediaTimer.h"

cMultimediaTimer  gMultimediaTimer;            // start-up code 0x004f4a30
cMultimediaTimer *gpMultimediaTimer = 0;

const UINT TIMER_RESOLUTION = 5;               // [inferred] the finest period asked for, in milliseconds

// OG 0x004f4a40
int InitialiseMultimediaTimer()
{
    if (gpMultimediaTimer == 0) {
        gpMultimediaTimer = &gMultimediaTimer;
        return gpMultimediaTimer->Initialise();
    }
    return 1;
}

// OG 0x004f4a60
int cMultimediaTimer::Initialise()
{
    TIMECAPS caps;
    if (timeGetDevCaps(&caps, sizeof(caps)) != TIMERR_NOERROR)
        return 0;
    m_period = min(max(caps.wPeriodMin, TIMER_RESOLUTION), caps.wPeriodMax);
    if (timeBeginPeriod(m_period) != TIMERR_NOERROR) {
        m_period = 0;
        return 0;
    }
    return 1;
}

// OG 0x004f4ad0
void ShutdownMultimediaTimer()
{
    if (gpMultimediaTimer) {
        gpMultimediaTimer->Shutdown();
        gpMultimediaTimer = 0;
    }
}

// OG 0x004f4af0
void cMultimediaTimer::Shutdown()
{
    if (m_period) {
        timeEndPeriod(m_period);
        m_period = 0;
    }
}

// OG 0x004f4b10
int cMultimediaTimer::StartEvent(MMRESULT *event, LPTIMECALLBACK callback, UINT delay)
{
    *event = timeSetEvent(delay, m_period, callback, 0, TIME_PERIODIC);
    return *event != 0;
}

// OG 0x004f4b40
void cMultimediaTimer::StopEvent(MMRESULT *event)
{
    if (*event) {
        timeKillEvent(*event);
        *event = 0;
    }
}

// OG 0x004f4b60
int cMultimediaTimer::CreateNamedMutex(const char *name, HANDLE *mutex)
{
    *mutex = CreateMutex(0, FALSE, name);
    return *mutex != 0;
}

// OG 0x004f4b90
void cMultimediaTimer::CloseNamedMutex(HANDLE *mutex)
{
    if (*mutex)
        CloseHandle(*mutex);
    *mutex = 0;
}

// Returns 0 if the mutex does not exist or, without `wait`, if another thread holds it. (OG 0x004f4bb0)
HANDLE cMultimediaTimer::LockNamedMutex(const char *name, int wait)
{
    DWORD timeout = 0;
    HANDLE mutex = OpenMutex(MUTEX_ALL_ACCESS, FALSE, name);
    if (mutex) {
        if (wait)
            timeout = INFINITE;
        if (WaitForSingleObject(mutex, timeout) != WAIT_OBJECT_0) {
            ReleaseMutex(mutex);
            CloseHandle(mutex);
            return 0;
        }
    }
    return mutex;
}

// OG 0x004f4c00
void cMultimediaTimer::UnlockNamedMutex(HANDLE *mutex)
{
    if (*mutex) {
        ReleaseMutex(*mutex);
        CloseHandle(*mutex);
        *mutex = 0;
    }
}
