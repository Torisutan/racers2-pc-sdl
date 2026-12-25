// Tests the platform layer (include/Platform*.h) by itself, without the game. It makes a folder "platformtest.tmp" where it is
// started and leaves it there. Exit code 1: something failed.
//
// Windows: cmake --build --preset windows-x86 --target platformtest
// Linux:   g++ -Iinclude tools/platformtest/main.cpp src/platform/IniFile.cpp src/input/Input.cpp src/platform/sdl/{File,Input,Thread,Time}.cpp -lSDL3 -o platformtest
#include <atomic>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "IniFile.h"
#include "InputDevice.h"
#include "InputManager.h"
#include "PlatformFile.h"
#include "PlatformInput.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "PortableMaths.h"

static int failed;
static const unsigned long long MATHS_SUM = 0x50096fd599385c2dull;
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

static void SetText(const char *text)
{
    cPlatformFile *file = PlatformOpenFile("platformtest.tmp\\test.ini", FILE_MODE_WRITE);
    PlatformWriteFile(file, text, (int)strlen(text));
    PlatformCloseFile(file);
}

static int TextIs(const char *expected)
{
    char text[256] = "";
    cPlatformFile *file = PlatformOpenFile("platformtest.tmp\\test.ini", FILE_MODE_READ);
    PlatformReadFile(file, text, sizeof(text) - 1);
    PlatformCloseFile(file);
    if (strcmp(text, expected) != 0)
        printf("the file is:\n%s\n", text);
    return strcmp(text, expected) == 0;
}

static void TestIni()
{
    const char *path = "platformtest.tmp\\test.ini";
    int value = 7;
    SetText("");
    CHECK(!ReadIniNumber(path, "Game", "Language", &value) && value == 7);
    CHECK(WriteIniNumber(path, "Game", "Language", 5) && TextIs("[Game]\nLanguage = 5\n"));
    CHECK(WriteIniNumber(path, "Rendering", "VSync", 0) && TextIs("[Game]\nLanguage = 5\n\n[Rendering]\nVSync = 0\n"));
    CHECK(WriteIniNumber(path, "game", "Other", -1) && TextIs("[Game]\nLanguage = 5\nOther = -1\n\n[Rendering]\nVSync = 0\n"));
    CHECK(WriteIniNumber(path, "Game", "language", 3) && TextIs("[Game]\nlanguage = 3\nOther = -1\n\n[Rendering]\nVSync = 0\n"));
    CHECK(ReadIniNumber(path, "GAME", "OTHER", &value) && value == -1);
    CHECK(!ReadIniNumber(path, "Game", "VSync", &value));

    // As people write it: comments, spaces, Windows line ends, nonsense, no end of line at the end.
    SetText("; Language = 1\r\nVSync=1\r\n [ Rendering ] \r\n# VSync = 2\r\n  vsync=3 ; why\r\nEmpty =\r\nWord = x\r\nLast = 9");
    CHECK(ReadIniNumber(path, "Rendering", "VSync", &value) && value == 3);
    CHECK(ReadIniNumber(path, "Rendering", "Last", &value) && value == 9);
    CHECK(!ReadIniNumber(path, "Rendering", "Empty", &value) && !ReadIniNumber(path, "Rendering", "Word", &value));
    CHECK(!ReadIniNumber(path, "Rendering", "Las", &value) && !ReadIniNumber(path, "Rendering", "Lasts", &value) && value == 9);
    CHECK(WriteIniNumber(path, "Rendering", "New", 4) && ReadIniNumber(path, "Rendering", "Last", &value) && value == 9
          && ReadIniNumber(path, "Rendering", "New", &value) && value == 4);
    CHECK(!WriteIniNumber("platformtest.tmp\\nothing\\test.ini", "Game", "Language", 1));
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

// Every bit of the results has to be the same on every system. That they are the original's is for tools/mathtest.
static void TestMaths()
{
    unsigned int seed = 0x9e3779b9u;
    unsigned long long sum = 14695981039346656037ull;
    for (int i = 0; i < 200000; i++) {
        float in[2];
        for (int j = 0; j < 2; j++) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            unsigned int bits = (seed & 0x807fffffu) | ((127 - 20 + (seed >> 23) % 40) << 23);      // 2^-20 to 2^20
            memcpy(&in[j], &bits, 4);
        }
        float part = in[1];
        while (part > 1.0f || part < -1.0f)
            part *= 0.5f;
        double out[6] = { Sin(in[0]), Cos(in[0]), Tan(in[0]), Atan(in[0]), Atan2(in[0], in[1]), Acos(part) };
        for (int j = 0; j < 6; j++) {
            unsigned long long bits;
            memcpy(&bits, &out[j], 8);
            sum = (sum ^ bits) * 1099511628211ull;
        }
    }
    printf("maths: %016llx\n", sum);
    CHECK(sum == MATHS_SUM);
}

static void SendKey(SDL_Scancode key, bool down, bool repeat = false)
{
    SDL_Event event = {};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key;
    event.key.down = down;
    event.key.repeat = repeat;
    CHECK(SDL_PushEvent(&event));
}

static int CountKeys(cInputDevice *keyboard)
{
    int pressed = 0;
    for (int i = 0; i < PLATFORM_KEYS; i++)
        pressed += keyboard->IsButtonPressed(i);
    return pressed;
}

// The keyboard as the game sees it. The keys are sent to SDL by the test; nothing is pressed on the real keyboard, and without a
// window its keys do not arrive here.
static void TestKeyboard()
{
    CHECK(g_inputManager->Initialise());
    cInputDevice *keyboard = g_inputManager->GetDevice(0, 1);
    CHECK(keyboard != 0 && keyboard->type == 1 && g_inputManager->GetDevice(1, 1) == 0);
    if (keyboard == 0)
        return;
    g_inputManager->Poll();
    CHECK(CountKeys(keyboard) == 0);

    static const struct { SDL_Scancode key; int code; } keys[] = {      // some of the default controls
        { SDL_SCANCODE_LEFT, 0xcb }, { SDL_SCANCODE_UP, 0xc8 }, { SDL_SCANCODE_SPACE, 0x39 }, { SDL_SCANCODE_1, 2 },
        { SDL_SCANCODE_KP_8, 0x48 }, { SDL_SCANCODE_DELETE, 0xd3 }, { SDL_SCANCODE_NONUSHASH, 0x2b }
    };
    for (const auto &key : keys) {
        SendKey(key.key, true);
        g_inputManager->Poll();
        CHECK(CountKeys(keyboard) == 1 && keyboard->IsButtonPressed(key.code) && keyboard->GetButtonValue(key.code) == 1.0f);
        SendKey(key.key, true, true);
        g_inputManager->Poll();
        CHECK(CountKeys(keyboard) == 1);                // held down
        SendKey(key.key, false);
        g_inputManager->Poll();
        CHECK(CountKeys(keyboard) == 0 && keyboard->GetButtonValue(key.code) == 0.0f);
    }

    // Pressed and let go between two reads: is seen once.
    SendKey(SDL_SCANCODE_SPACE, true);
    SendKey(SDL_SCANCODE_SPACE, false);
    g_inputManager->Poll();
    CHECK(CountKeys(keyboard) == 1 && keyboard->IsButtonPressed(0x39));
    g_inputManager->Poll();
    CHECK(CountKeys(keyboard) == 0);

    // Two at once; a key the game has no number for; numbers that are not keys.
    SendKey(SDL_SCANCODE_LEFT, true);
    SendKey(SDL_SCANCODE_UP, true);
    SendKey(SDL_SCANCODE_F20, true);
    g_inputManager->Poll();
    CHECK(CountKeys(keyboard) == 2);
    CHECK(!keyboard->IsButtonPressed(-1) && !keyboard->IsButtonPressed(PLATFORM_KEYS));

    // Started again: nothing is left from before, and after the end no key arrives.
    g_inputManager->ShutDown();
    CHECK(g_inputManager->Initialise());
    g_inputManager->Poll();
    CHECK(CountKeys(keyboard) == 0);
    g_inputManager->ShutDown();
}

int main()
{
    TestFiles();
    TestIni();
    TestThreads();
    TestTime();
    TestMaths();
    TestKeyboard();
    puts(failed ? "platform layer: FAILED" : "platform layer: ok");
    return failed;
}
