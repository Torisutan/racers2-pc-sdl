// Thread.cpp -- PlatformThread.h with SDL3. Port only.
// The layer takes its memory from SDL: the game's own heap (operator new) is only for the main thread.
#include "PlatformThread.h"
#include <SDL3/SDL.h>

struct cPlatformThread {
    void            (*function)(void *);
    void             *data;
    ePlatformPriority priority;
    SDL_Thread       *thread;
};

static int SDLCALL RunThread(void *data)
{
    cPlatformThread *thread = (cPlatformThread *)data;
    if (thread->priority == PRIORITY_HIGH)
        SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    thread->function(thread->data);
    return 0;
}

cPlatformThread *PlatformStartThread(void (*function)(void *), void *data, const char *name, ePlatformPriority priority)
{
    cPlatformThread *thread = (cPlatformThread *)SDL_malloc(sizeof(cPlatformThread));
    thread->function = function;
    thread->data = data;
    thread->priority = priority;
    thread->thread = SDL_CreateThread(RunThread, name, thread);
    if (thread->thread == 0) {
        SDL_free(thread);
        return 0;
    }
    return thread;
}

void PlatformJoinThread(cPlatformThread *thread)
{
    if (thread == 0)
        return;
    SDL_WaitThread(thread->thread, 0);
    SDL_free(thread);
}

// A cPlatformLock is an SDL_Mutex.
cPlatformLock *PlatformCreateLock()
{
    return (cPlatformLock *)SDL_CreateMutex();
}

void PlatformDestroyLock(cPlatformLock *lock)
{
    SDL_DestroyMutex((SDL_Mutex *)lock);
}

void PlatformLock(cPlatformLock *lock)
{
    SDL_LockMutex((SDL_Mutex *)lock);
}

int PlatformTryLock(cPlatformLock *lock)
{
    return SDL_TryLockMutex((SDL_Mutex *)lock);
}

void PlatformUnlock(cPlatformLock *lock)
{
    SDL_UnlockMutex((SDL_Mutex *)lock);
}

// A cPlatformSignal is an SDL_Semaphore.
cPlatformSignal *PlatformCreateSignal()
{
    return (cPlatformSignal *)SDL_CreateSemaphore(0);
}

void PlatformDestroySignal(cPlatformSignal *signal)
{
    SDL_DestroySemaphore((SDL_Semaphore *)signal);
}

void PlatformSignal(cPlatformSignal *signal)
{
    SDL_SignalSemaphore((SDL_Semaphore *)signal);
}

void PlatformWait(cPlatformSignal *signal)
{
    SDL_WaitSemaphore((SDL_Semaphore *)signal);
}

int PlatformWaitFor(cPlatformSignal *signal, unsigned int milliseconds)
{
    return SDL_WaitSemaphoreTimeout((SDL_Semaphore *)signal, milliseconds < 0x7fffffffu ? (Sint32)milliseconds : 0x7fffffff);
}
