// Tests the platform layer (include/Platform*.h) by itself, without the game. It makes a folder "platformtest.tmp" where it is
// started and leaves it there. Exit code 1: something failed.
//
// Windows: cmake --build --preset windows-x86 --target platformtest
// Linux:   g++ -Iinclude tools/platformtest/main.cpp src/platform/sdl/{File,Thread,Time}.cpp -lSDL3 -o platformtest
#include <atomic>
#include <stdio.h>
#include <string.h>
#include "PlatformFile.h"
#include "PlatformThread.h"
#include "PlatformTime.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static void TestFiles()
{
    char data[16] = "";
    CHECK(PlatformCreateFolder("platformtest.tmp\\Saved Games"));
    CHECK(PlatformCreateFolder("platformtest.tmp\\Saved Games"));
    CHECK(PlatformPathExists("platformtest.tmp/saved games"));
    // A new file in a folder that is spelled differently, then the same file in a third spelling.
    cPlatformFile *file = PlatformOpenFile("PlatformTest.tmp\\SAVED GAMES\\Game.Sav", FILE_MODE_WRITE);
    CHECK(file != 0);
    CHECK(PlatformWriteFile(file, "0123456789", 10) == 10);
    CHECK(PlatformSeekFile(file, 2, SEEK_FROM_START) == 2);
    CHECK(PlatformReadFile(file, data, 3) == 3 && memcmp(data, "234", 3) == 0);
    CHECK(PlatformCloseFile(file));
    file = PlatformOpenFile("platformtest.tmp\\Saved Games\\GAME.SAV", FILE_MODE_UPDATE);
    CHECK(PlatformFileSize(file) == 10);
    CHECK(PlatformSeekFile(file, 0, SEEK_FROM_END) == 10);
    CHECK(PlatformWriteFile(file, "ab", 2) == 2);
    CHECK(PlatformCloseFile(file));
    file = PlatformOpenFile(".\\platformtest.tmp\\Saved Games\\..\\saved games\\game.sav", FILE_MODE_READ);
    CHECK(PlatformFileSize(file) == 12);
    CHECK(PlatformSeekFile(file, -3, SEEK_FROM_END) == 9);
    CHECK(PlatformSeekFile(file, 1, SEEK_FROM_HERE) == 10);
    CHECK(PlatformReadFile(file, data, 16) == 2 && memcmp(data, "ab", 2) == 0);
    CHECK(PlatformReadFile(file, data, 16) == 0);
    CHECK(PlatformCloseFile(file));
    file = PlatformOpenFile("platformtest.tmp\\Saved Games\\game.sav", FILE_MODE_WRITE);
    CHECK(PlatformFileSize(file) == 0);
    CHECK(PlatformCloseFile(file));

    CHECK(PlatformOpenFile("platformtest.tmp\\nothing\\game.sav", FILE_MODE_READ) == 0);
    CHECK(PlatformOpenFile("platformtest.tmp\\nothing\\game.sav", FILE_MODE_UPDATE) == 0);
    CHECK(!PlatformPathExists("platformtest.tmp\\Saved Games\\game.sa"));
    CHECK(!PlatformPathExists("platformtest.tmp\\Saved Games\\game.savx"));
    CHECK(PlatformReadFile(0, data, 1) == 0 && PlatformSeekFile(0, 0, SEEK_FROM_START) == -1 && !PlatformCloseFile(0));

    char folder[256];
    CHECK(PlatformDocumentsFolder(folder, sizeof(folder)));
    CHECK(PlatformPathExists(folder));
    for (char *p = folder; *p; p++)         // an absolute path in the wrong case
        if (*p >= 'a' && *p <= 'z')
            *p -= 32;
    CHECK(PlatformPathExists(folder));
    CHECK(!PlatformDocumentsFolder(folder, 3));
}

static cPlatformLock *lock;
static std::atomic<int> step;
static int second;

static void OtherThread(void *data)
{
    *(int *)data = PlatformTryLock(lock);
    step = 1;
    while (step != 2)
        PlatformSleep(1);
    second = PlatformTryLock(lock);
    PlatformUnlock(lock);
}

static void TestThreads()
{
    int first = -1;
    lock = PlatformCreateLock();
    CHECK(PlatformTryLock(lock) && PlatformTryLock(lock));
    cPlatformThread *thread = PlatformStartThread(OtherThread, &first, "Test", PRIORITY_HIGH);
    CHECK(thread != 0);
    while (step != 1)
        PlatformSleep(1);
    PlatformUnlock(lock);
    PlatformUnlock(lock);
    step = 2;
    PlatformJoinThread(thread);
    CHECK(first == 0 && second == 1);
    PlatformDestroyLock(lock);
}

static std::atomic<int> calls;
static void Count() { calls++; }

static void TestTime()
{
    unsigned long long ticks = PlatformTicks();
    unsigned int start = PlatformMilliseconds();
    cPlatformTimer *timer = PlatformStartTimer(Count, 10);
    CHECK(timer != 0);
    while (calls < 20 && PlatformMilliseconds() - start < 10000)
        PlatformSleep(1);
    PlatformStopTimer(timer);
    int stopped = calls;
    unsigned int time = PlatformMilliseconds() - start;
    CHECK(stopped >= 20 && time >= 190);         // no upper limit: the PC may be busy
    PlatformSleep(50);
    CHECK(calls == stopped);
    double seconds = (double)(PlatformTicks() - ticks) / PlatformTicksPerSecond();
    CHECK(seconds >= 0.24 && seconds < 60.0);
    printf("20 calls every 10 ms took %u ms\n", time);
}

int main()
{
    TestFiles();
    TestThreads();
    TestTime();
    puts(failed ? "platform layer: FAILED" : "platform layer: ok");
    return failed;
}
