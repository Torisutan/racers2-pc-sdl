// Time.cpp -- PlatformTime.h with SDL3. Port only.
#include "PlatformTime.h"
#include <SDL3/SDL.h>

unsigned long long PlatformTicks()
{
    return SDL_GetPerformanceCounter();
}

unsigned long long PlatformTicksPerSecond()
{
    return SDL_GetPerformanceFrequency();
}

unsigned int PlatformMilliseconds()
{
    unsigned long long ticks = PlatformTicks();
    unsigned long long frequency = PlatformTicksPerSecond();
    return (unsigned int)(ticks / frequency * 1000 + ticks % frequency * 1000 / frequency);
}

void PlatformSleep(unsigned int milliseconds)
{
    SDL_Delay(milliseconds);
}

// Not SDL_AddTimer: that one does not wait for a running call when it is removed, and all its timers share a thread.
void PlatformSleepUntil(unsigned long long ticks)
{
    const unsigned long long frequency = PlatformTicksPerSecond();
    for (unsigned long long now = PlatformTicks(); now < ticks; now = PlatformTicks()) {
        const unsigned long long rest = ticks - now;
        SDL_DelayPrecise(rest / frequency * SDL_NS_PER_SECOND + rest % frequency * SDL_NS_PER_SECOND / frequency + 1);
    }
}

struct cPlatformTimer {
    void         (*callback)();
    unsigned int   milliseconds;
    SDL_Semaphore *stop;
    SDL_Thread    *thread;
};

static int SDLCALL TimerThread(void *data)
{
    cPlatformTimer *timer = (cPlatformTimer *)data;
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_TIME_CRITICAL);    // short calls that must not be late
    Uint64 next = SDL_GetTicks() + timer->milliseconds;
    for (;;) {
        Uint64 now = SDL_GetTicks();
        if (SDL_WaitSemaphoreTimeout(timer->stop, next > now ? (Sint32)(next - now) : 0))
            return 0;
        timer->callback();
        next += timer->milliseconds;
        now = SDL_GetTicks();
        if (next < now)
            next = now + timer->milliseconds;
    }
}

cPlatformTimer *PlatformStartTimer(void (*callback)(), unsigned int milliseconds)
{
    cPlatformTimer *timer = (cPlatformTimer *)SDL_malloc(sizeof(cPlatformTimer));    // not the game's heap, see Thread.cpp
    timer->callback = callback;
    timer->milliseconds = milliseconds > 0 ? milliseconds : 1;
    timer->stop = SDL_CreateSemaphore(0);
    timer->thread = timer->stop ? SDL_CreateThread(TimerThread, "Timer", timer) : 0;
    if (timer->thread == 0) {
        SDL_DestroySemaphore(timer->stop);
        SDL_free(timer);
        return 0;
    }
    return timer;
}

void PlatformStopTimer(cPlatformTimer *timer)
{
    if (timer == 0)
        return;
    SDL_SignalSemaphore(timer->stop);
    SDL_WaitThread(timer->thread, 0);
    SDL_DestroySemaphore(timer->stop);
    SDL_free(timer);
}
