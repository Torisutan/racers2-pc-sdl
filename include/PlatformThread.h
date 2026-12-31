#ifndef LR2_PLATFORMTHREAD_H
#define LR2_PLATFORMTHREAD_H

// Threads and locks, for the game code. Port only; implemented in src/platform/sdl/Thread.cpp. Single variables that
// threads share are std::atomic.

struct cPlatformThread;
enum ePlatformPriority { PRIORITY_NORMAL, PRIORITY_HIGH };
// 0 if it cannot be started.
cPlatformThread *PlatformStartThread(void (*function)(void *), void *data, const char *name, ePlatformPriority priority);
// Waits until the function has returned. 0 is allowed.
void PlatformJoinThread(cPlatformThread *thread);

// The thread that holds a lock may take it again; it has to release it as often.
struct cPlatformLock;
cPlatformLock *PlatformCreateLock();
void PlatformDestroyLock(cPlatformLock *lock);     // 0 is allowed
void PlatformLock(cPlatformLock *lock);            // waits until no other thread holds it
int  PlatformTryLock(cPlatformLock *lock);         // 0 = another thread holds it
void PlatformUnlock(cPlatformLock *lock);

// Wakes a thread that waits. A signal that comes while nobody waits is kept for the next PlatformWait.
struct cPlatformSignal;
cPlatformSignal *PlatformCreateSignal();
void PlatformDestroySignal(cPlatformSignal *signal);    // 0 is allowed
void PlatformSignal(cPlatformSignal *signal);           // does not wait itself
void PlatformWait(cPlatformSignal *signal);
int  PlatformWaitFor(cPlatformSignal *signal, unsigned int milliseconds);     // not longer than that. 0 = no signal

#endif // LR2_PLATFORMTHREAD_H
