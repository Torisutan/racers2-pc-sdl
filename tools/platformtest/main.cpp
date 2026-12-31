// Tests the platform layer (include/Platform*.h) by itself, without the game. It makes a folder "platformtest.tmp" where it is
// started and leaves it there. Exit code 1: something failed.
//
// Windows: cmake --build --preset windows-x86 --target platformtest
// Linux:   g++ -Iinclude tools/platformtest/main.cpp src/platform/IniFile.cpp src/input/Input.cpp src/platform/sockets/Network.cpp src/platform/sdl/{File,Force,Input,Sound,Thread,Time}.cpp -lSDL3 -o platformtest
#include <atomic>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <SDL3/SDL.h>
#include "IniFile.h"
#include "InputDevice.h"
#include "InputManager.h"
#include "PlatformFile.h"
#include "PlatformInput.h"
#include "PlatformNetwork.h"
#include "PlatformSound.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "PortableMaths.h"

static int failed;
static const unsigned long long MATHS_SUM = 0x50096fd599385c2dull;
static const unsigned long long LOGARITHMS_SUM = 0xe7c4a33ee90b0996ull;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

// The folder for saved games, with a path that is much longer than the names of the game may be, and from a current folder that changes later.
static void TestDataFolder(const char *start)
{
    char path[1024], text[8] = "", number[16];
    CHECK(!PlatformHasDataFolder() && !PlatformDataFolder(path, sizeof(path)) && !PlatformPathExists(DATA_FOLDER));
    CHECK(!PlatformSetDataFolder("") && !PlatformHasDataFolder());
    strcpy(path, "platformtest.tmp/data \xc3\xa4");
    for (int i = 0; i < 5; i++) {
        snprintf(number, sizeof(number), "/%d", i);
        strcat(path, number);
        strcat(path, "2345678901234567");
    }
    CHECK(PlatformSetDataFolder(path) && PlatformHasDataFolder() && PlatformDataFolder(path, sizeof(path)) && strlen(path) > 110 && !PlatformDataFolder(path, 5));
    char now[1024];
    CHECK(PlatformCurrentFolder(now, sizeof(now)) && strcmp(now, start) == 0);
    CHECK(PlatformParentFolder() && PlatformPathExists(DATA_FOLDER) && PlatformCreateFolder(DATA_FOLDER "\\Saved Games"));
    cPlatformFile *file = PlatformOpenFile(DATA_FOLDER "\\Saved Games\\game.sav", FILE_MODE_WRITE);
    CHECK(PlatformWriteFile(file, "abc", 3) == 3 && PlatformCloseFile(file));
    CHECK(PlatformUseFolder(start) && PlatformDataFolder(path, sizeof(path)));
    strcat(path, "/saved games/GAME.SAV");
    file = PlatformOpenFile(path, FILE_MODE_READ);
    CHECK(PlatformReadFile(file, text, 3) == 3 && strcmp(text, "abc") == 0 && PlatformCloseFile(file));
    CHECK(!PlatformSetDataFolder("platformtest.tmp/Saved Games/Game.Sav") && PlatformHasDataFolder());      // that is a file
    CHECK((PlatformEnvironment("PATH") || PlatformEnvironment("Path")) && !PlatformEnvironment("LR2_THIS_IS_NOT_THERE"));
}

static void TestFiles(const char *program)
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
    CHECK(PlatformCurrentFolder(folder, sizeof(folder)) && PlatformPathExists(folder));
    CHECK(!PlatformCurrentFolder(folder, 1) && !PlatformCurrentFolder(folder, 0));

    TestDataFolder(folder);

    // The folder of the program has a file with the program's name, whatever that is. Windows also starts it without the ".exe".
    char own[1024], inFolder[1024], withEnding[1024];
    const char *ownName = program;
    for (const char *p = program; *p; p++)
        if (*p == '/' || *p == '\\')
            ownName = p + 1;
    CHECK(PlatformProgramFolder(own, sizeof(own)) && !PlatformProgramFolder(inFolder, 2) && !PlatformProgramFolder(inFolder, 0));
    snprintf(inFolder, sizeof(inFolder), "%s", ownName);
    snprintf(withEnding, sizeof(withEnding), "%s.exe", ownName);
    CHECK(PlatformUseFolder(own) && (PlatformPathExists(inFolder) || PlatformPathExists(withEnding)));
    CHECK(PlatformUseFolder(folder));

    // Another folder, by its name and by that of a file in it, with letters that are not in ASCII.
    char inside[1024], back[1024];
    const char name[] = "platformtest.tmp/Spi\xc3\xa4le \xe2\x82\xac";
    CHECK(PlatformCreateFolder("platformtest.tmp") && PlatformCreateFolder(name));
    CHECK(PlatformUseFolder(name) && PlatformCurrentFolder(inside, sizeof(inside)) && strstr(inside, "Spi\xc3\xa4le \xe2\x82\xac"));
    file = PlatformOpenFile("inside.txt", FILE_MODE_WRITE);
    CHECK(file && PlatformCloseFile(file));
    CHECK(PlatformUseFolder("inside.txt") && PlatformCurrentFolder(back, sizeof(back)) && strcmp(back, inside) == 0);
    CHECK(!PlatformUseFolder("missing") && !PlatformUseFolder("") && PlatformUseFolder(folder));
    snprintf(back, sizeof(back), "%s/inside.txt", name);
    CHECK(PlatformPathExists(back) && PlatformUseFolder(back) && PlatformCurrentFolder(back, sizeof(back)) && strcmp(back, inside) == 0);
    CHECK(PlatformUseFolder(folder));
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

    char word[20] = "before";
    SetText("[Network]\r\nServer =  some.example.org:99 \t\r\nEmpty =\r\n; Other = no\r\nLong = 12345678901234567890\r\nLast=a b");
    CHECK(!ReadIniText(path, "Network", "Empty", word, sizeof(word)) && !ReadIniText(path, "Network", "Other", word, sizeof(word)));
    CHECK(!ReadIniText(path, "Network", "Long", word, sizeof(word)) && !ReadIniText(path, "Game", "Server", word, sizeof(word)) && strcmp(word, "before") == 0);
    CHECK(ReadIniText(path, "network", "server", word, sizeof(word)) && strcmp(word, "some.example.org:99") == 0);
    CHECK(!ReadIniText(path, "Network", "Server", word, 19) && ReadIniText(path, "Network", "Last", word, 4) && strcmp(word, "a b") == 0);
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

// Between two sockets of this computer, so that no firewall asks. These packets do not get lost.
static void TestPackets(sPlatformAddress here)
{
    static char data[PLATFORM_PACKET_SIZE + 1], received[PLATFORM_PACKET_SIZE + 1];
    sPlatformAddress from = {}, firstAddress = here, secondAddress = here;
    cPlatformSocket *first = PlatformOpenSocket(0, REACH_THIS_COMPUTER);
    cPlatformSocket *second = PlatformOpenSocket(0, REACH_THIS_COMPUTER);
    CHECK(first != 0 && second != 0);
    if (first == 0 || second == 0)
        return;
    firstAddress.port = PlatformSocketPort(first);
    secondAddress.port = PlatformSocketPort(second);
    CHECK(firstAddress.port != 0 && secondAddress.port != 0 && !(firstAddress == secondAddress));
    CHECK(PlatformOpenSocket(firstAddress.port, REACH_THIS_COMPUTER) == 0);
    CHECK(PlatformReceivePacket(second, from, received, sizeof(received)) == -1);
    CHECK(PlatformWaitForPacket(second, 0) == 0);

    for (int i = 0; i < PLATFORM_PACKET_SIZE; i++)
        data[i] = (char)(i * 7);
    CHECK(PlatformSendPacket(first, secondAddress, data, PLATFORM_PACKET_SIZE));
    CHECK(!PlatformSendPacket(first, secondAddress, data, PLATFORM_PACKET_SIZE + 1));
    CHECK(PlatformSendPacket(first, secondAddress, data, 0));
    CHECK(PlatformWaitForPacket(second, 10000));
    CHECK(PlatformReceivePacket(second, from, received, sizeof(received)) == PLATFORM_PACKET_SIZE);
    CHECK(memcmp(data, received, PLATFORM_PACKET_SIZE) == 0 && from == firstAddress);
    CHECK(PlatformWaitForPacket(second, 10000));
    CHECK(PlatformReceivePacket(second, from, received, sizeof(received)) == 0);

    // One that does not fit is lost, the next one comes.
    CHECK(PlatformSendPacket(second, firstAddress, data, 9) && PlatformSendPacket(second, firstAddress, data, 8));
    CHECK(PlatformWaitForPacket(first, 10000));
    int size;
    for (int i = 0; (size = PlatformReceivePacket(first, from, received, 8)) == -1 && i < 10; i++)
        PlatformWaitForPacket(first, 1000);
    CHECK(size == 8 && from == secondAddress);

    // Nobody there: that must not stop the socket. Windows reports it with the next packet that is received.
    PlatformCloseSocket(second);
    for (int i = 0; i < 3; i++)
        PlatformSendPacket(first, secondAddress, data, 4);
    CHECK(PlatformSendPacket(first, firstAddress, data, 5));
    for (int i = 0; (size = PlatformReceivePacket(first, from, received, sizeof(received))) == -1 && i < 10; i++)
        PlatformWaitForPacket(first, 1000);
    CHECK(size == 5 && from == firstAddress);
    PlatformCloseSocket(first);
    PlatformCloseSocket(0);
}

// The only address of `name` is this one.
static bool IsAddress(const char *name, const sPlatformAddress &expected)
{
    sPlatformAddress found[2];
    return PlatformFindAddresses(name, 2300, found, 2) == 1 && found[0] == expected;
}

static bool IsNoAddress(const char *name)
{
    sPlatformAddress found[2];
    return PlatformFindAddresses(name, 2300, found, 2) == 0;
}

static void TestNetwork()
{
    const sPlatformAddress here = PlatformThisComputer(0), hereIPv6 = { { 0, 0, 0, 1 }, 0, 0 };
    CHECK(here == sPlatformAddress({ { 0, 0, 0xffff, 0x7f000001 }, 0, 0 }) && !(here == hereIPv6));
    TestPackets(here);
    cPlatformSocket *both = PlatformOpenSocket(0, REACH_THIS_COMPUTER);
    CHECK(both != 0);
    if (both == 0)
        return;
    const unsigned short port = PlatformSocketPort(both);
    sPlatformAddress ownIPv6 = hereIPv6;
    ownIPv6.port = port;
    const bool hasIPv6 = PlatformSendPacket(both, ownIPv6, "6", 1) != 0;
    printf("IPv6: %s\n", hasIPv6 ? "yes" : "not on this computer");
    if (hasIPv6) {
        TestPackets(hereIPv6);
        // One socket hears both, on the same port.
        CHECK(PlatformSendPacket(both, PlatformThisComputer(port), "4", 1));
        int heard = 0;
        for (int i = 0; heard != 3 && i < 20; i++) {
            char digit = 0;
            sPlatformAddress from = {};
            if (PlatformReceivePacket(both, from, &digit, 1) != 1)
                PlatformWaitForPacket(both, 1000);
            else if (digit == '4' && from == PlatformThisComputer(port))
                heard |= 1;
            else if (digit == '6' && from == ownIPv6 && from.own[0] == 0 && from.own[1] == 0 && from.own[2] == 0 && from.own[3] == 1)
                heard |= 2;
        }
        CHECK(heard == 3);
        // Sent from an address that this computer does not have (any more): it leaves from another one.
        sPlatformAddress to = ownIPv6, from = {};
        to.own[0] = 0x20010db8;
        to.own[3] = 5;
        char digit = 0;
        CHECK(PlatformSendPacket(both, to, "7", 1) && PlatformWaitForPacket(both, 10000));
        CHECK(PlatformReceivePacket(both, from, &digit, 1) == 1 && digit == '7' && from == ownIPv6);
    }
    // The same for IPv4: where a packet has come to, and one that cannot leave from where it should.
    {
        const sPlatformAddress ownIPv4 = PlatformThisComputer(port);
        sPlatformAddress to = ownIPv4, from = {};
        char digit = 0;
        CHECK(PlatformSendPacket(both, to, "8", 1) && PlatformWaitForPacket(both, 10000) && PlatformReceivePacket(both, from, &digit, 1) == 1);
        CHECK(digit == '8' && from == ownIPv4 && from.own[0] == 0 && from.own[1] == 0 && from.own[2] == 0xffff && from.own[3] == 0x7f000001);
        CHECK(PlatformSendPacket(both, from, "9", 1) && PlatformWaitForPacket(both, 10000) && PlatformReceivePacket(both, from, &digit, 1) == 1 && digit == '9');
        to.own[2] = 0xffff;
        to.own[3] = 0xc6336407;     // 198.51.100.7, for examples only
        CHECK(PlatformSendPacket(both, to, "5", 1) && PlatformWaitForPacket(both, 10000) && PlatformReceivePacket(both, from, &digit, 1) == 1);
        CHECK(digit == '5' && from == ownIPv4);
    }
    PlatformCloseSocket(both);

    CHECK(IsAddress("192.168.1.20", { { 0, 0, 0xffff, 0xc0a80114 }, 0, 2300 }));
    CHECK(IsAddress("10.0.0.255:65535", { { 0, 0, 0xffff, 0x0a0000ff }, 0, 65535 }));
    CHECK(IsNoAddress("") && IsNoAddress(":80") && IsNoAddress("10.0.0.1:") && IsNoAddress("10.0.0.1:0"));
    CHECK(IsNoAddress("10.0.0.1:65536") && IsNoAddress("10.0.0.1:8x"));
    const sPlatformAddress example = { { 0x20010db8, 0, 0x00010203, 0xfffe0405 }, 0, 2300 };
    sPlatformAddress withPort = example;
    withPort.port = 80;
    CHECK(IsAddress("2001:db8::1:203:fffe:405", example) && IsAddress("[2001:db8::1:203:fffe:405]", example));
    CHECK(IsAddress("[2001:db8::1:203:fffe:405]:80", withPort) && IsAddress("::ffff:192.168.1.20", { { 0, 0, 0xffff, 0xc0a80114 }, 0, 2300 }));
    CHECK(IsNoAddress("[::1") && IsNoAddress("[]") && IsNoAddress("[]:80") && IsNoAddress("[::1]80") && IsNoAddress("[::1]:") && IsNoAddress("[::1]:0"));
    CHECK(PlatformFindAddresses("127.0.0.1", 1, 0, 0) == 0);
    sPlatformAddress addresses[8];
    const int names = PlatformFindAddresses("localhost", 0, addresses, 8);
    CHECK(names > 0);
    for (int i = 0; i < names; i++)
        CHECK(addresses[i] == here || addresses[i] == hereIPv6);

    const int count = PlatformBroadcastAddresses(5, addresses, 8);
    CHECK(count >= 0 && count <= 8 && PlatformBroadcastAddresses(5, addresses, 0) == 0);
    for (int i = 0; i < count; i++) {
        const unsigned int (&host)[4] = addresses[i].host;
        CHECK(host[0] == 0 && host[1] == 0 && host[2] == 0xffff && (host[3] & 1) != 0 && host[3] >> 24 != 127 && addresses[i].port == 5);
    }
    printf("%d local networks\n", count);
}

static std::atomic<int> calls;
static void Count() { calls++; }

static void TestTime()
{
    unsigned long long ticks = PlatformTicks();
    PlatformSleepUntil(ticks);                  // is over already
    const unsigned long long later = ticks + PlatformTicksPerSecond() / 50;
    PlatformSleepUntil(later);
    CHECK(PlatformTicks() >= later);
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
static void TestMaths(bool compareWithLibrary)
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

    // The logarithm and its opposite: always the same, and as good as those of the C library, in the range that volumes have.
    double worst = 0.0;
    int    others = 0;
    sum = 14695981039346656037ull;
    for (int i = 1; i <= 100000; i++) {
        const double out[2] = { Log10(i / 997.0), Exp10(-i / 20000.0) };
        for (double value : out) {
            unsigned long long bits;
            memcpy(&bits, &value, 8);
            sum = (sum ^ bits) * 1099511628211ull;
        }
    }
    printf("logarithms: %016llx\n", sum);
    CHECK(sum == LOGARITHMS_SUM);
    CHECK(Log10(1.0) == 0.0 && Exp10(0.0) == 1.0);
    if (!compareWithLibrary)
        return;
    for (int i = 1; i <= 100000; i++) {
        const double x = i / 997.0;
        worst = fmax(worst, fabs(Log10(x) - log10(x)));
        worst = fmax(worst, fabs(Exp10(-i / 20000.0) / pow(10.0, -i / 20000.0) - 1.0));
    }
    for (int volume = -10000; volume <= 0; volume++)
        others += (int)(Exp10(volume / 2000.0) * 65536.0 + 0.5) != (int)(pow(10.0, volume / 2000.0) * 65536.0 + 0.5);
    CHECK(worst < 3e-15 && others == 0);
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

static void TestMouse()
{
    sPlatformMouse mouse;
    CHECK(PlatformStartInput());
    PlatformReadMouse(mouse);
    CHECK(!mouse.moved && mouse.buttons == 0);
    CHECK(PlatformSendMouse(0.25f, 0.75f) && PlatformSendMouseButton(1, 1));
    PlatformReadMouse(mouse);
    CHECK(mouse.moved && mouse.x == 0.25f && mouse.y == 0.75f && mouse.buttons == 2);
    PlatformReadMouse(mouse);
    CHECK(!mouse.moved && mouse.x == 0.25f && mouse.buttons == 2);      // held down
    CHECK(PlatformSendMouseButton(0, 1) && PlatformSendMouseButton(0, 0) && PlatformSendMouseButton(1, 0));
    PlatformReadMouse(mouse);
    CHECK(mouse.buttons == 1);                                          // a short click between two reads is seen, once
    PlatformReadMouse(mouse);
    CHECK(mouse.buttons == 0);
    CHECK(!PlatformSendMouseButton(3, 1) && !PlatformSendMouseButton(-1, 1));

    // Without the focus of the game's window neither movements nor clicks count.
    SDL_Event event = {};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = 5.0f;
    CHECK(SDL_PushEvent(&event));
    event = {};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.down = true;
    CHECK(SDL_PushEvent(&event));
    PlatformReadMouse(mouse);
    CHECK(!mouse.moved && mouse.x == 0.25f && mouse.buttons == 0);

    // Started again: nothing is left.
    PlatformSendMouse(0.5f, 0.5f);
    PlatformStopInput();
    CHECK(PlatformStartInput());
    PlatformReadMouse(mouse);
    CHECK(!mouse.moved && mouse.buttons == 0);
    PlatformStopInput();
}

static int wheelPedal = SDL_JOYSTICK_AXIS_MAX;       // a pedal that is not pressed
static SDL_JoystickID wheelId;
static void SDLCALL UpdateWheel(void * /*unused*/)
{
    SDL_SetJoystickVirtualAxis(SDL_GetJoystickFromID(wheelId), 2, (Sint16)wheelPedal);
}

static int motors[2];                      // what the last call sent to the gamepad
static bool SDLCALL SetMotors(void * /*unused*/, Uint16 strong, Uint16 light)
{
    motors[0] = strong;
    motors[1] = light;
    return true;
}

static SDL_JoystickID AttachController(SDL_JoystickType type)
{
    bool gamepad = type == SDL_JOYSTICK_TYPE_GAMEPAD;
    SDL_VirtualJoystickDesc description;
    SDL_INIT_INTERFACE(&description);
    description.type = (Uint16)type;
    description.naxes = gamepad ? (Uint16)SDL_GAMEPAD_AXIS_COUNT : (Uint16)4;
    description.nbuttons = gamepad ? (Uint16)SDL_GAMEPAD_BUTTON_COUNT : (Uint16)20;
    description.nhats = gamepad ? 0 : 1;
    description.name = gamepad ? "Test gamepad" : "Test wheel";
    description.Update = gamepad ? 0 : UpdateWheel;
    description.Rumble = gamepad ? SetMotors : 0;
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&description);
    CHECK(id != 0);
    return id;
}

static void PollControllers()
{
    SDL_UpdateJoysticks();
    g_inputManager->Poll();
}

static unsigned int HeldButtons(cInputDevice *device)
{
    unsigned int held = 0;
    for (int i = 0; i < 32; i++)
        if (device->IsButtonPressed(i))
            held |= 1u << i;
    return held;
}

static bool Near(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }

// The motors of the gamepad after a read: both between 0 and 15.
static bool Motors(int strong, int light)
{
    PollControllers();
    return motors[0] == strong * 0x1111 && motors[1] == light * 0x1111;
}

static void TestRumble(cInputDevice *pad)
{
    CHECK(pad->IsAForceFeedbackDevice());
    pad->ApplyJolt(1.0f);
    pad->ApplySinePeriodic(100.0f, 0.5f);
    CHECK(Motors(0, 0));                                // not switched on yet
    g_inputManager->Reset(1);
    CHECK(Motors(0, 0));                                // and nothing is made up for afterwards
    pad->ApplySinePeriodic(100.0f, 1.0f);
    CHECK(Motors(0, 15));
    pad->ApplyConstantForce(0, -0.4f);
    CHECK(Motors(6, 15));
    pad->RemoveSinePeriodic();
    CHECK(Motors(6, 0));
    pad->ApplySpring(1.0f);
    pad->ApplyFriction(1.0f);
    CHECK(Motors(6, 0));
    pad->RemoveConstantForce();
    CHECK(Motors(0, 0));

    // A jolt lasts a tenth of a second from the first read on, however late that comes.
    pad->ApplyJolt(-0.8f);
    PlatformSleep(150);
    unsigned int start = PlatformMilliseconds();
    CHECK(Motors(12, 0));
    while (!Motors(0, 0) && PlatformMilliseconds() - start < 10000)
        PlatformSleep(1);
    CHECK(Motors(0, 0) && PlatformMilliseconds() - start >= 99);

    // Shaking rises to its strength and falls again.
    pad->ApplyRumble(80.0f, 1.0f, 1.0f);
    CHECK(Motors(0, 0));
    start = PlatformMilliseconds();
    int most = 0;
    do {
        PlatformSleep(1);
        PollControllers();
        most = SDL_max(most, motors[0]);
    } while (motors[0] < 15 * 0x1111 && PlatformMilliseconds() - start < 700);
    CHECK(most > 0);                                    // how much depends on how busy the PC is
    pad->RemoveRumble();
    CHECK(Motors(0, 0));

    // Off ends everything.
    pad->ApplyRumble(80.0f, 1.0f, 5.0f);
    pad->ApplyConstantForce(0, 1.0f);
    pad->ApplySinePeriodic(100.0f, 1.0f);
    CHECK(Motors(15, 15));
    g_inputManager->Reset(0);
    CHECK(Motors(0, 0));
}

// Controllers that SDL makes up. Real ones would take their places, so their drivers are switched off as far as SDL allows.
static void TestControllers()
{
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_WGI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, "0");
    SDL_SetHint(SDL_HINT_XINPUT_ENABLED, "0");
    CHECK(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
    int count = -1;
    SDL_free(SDL_GetJoysticks(&count));
    if (count != 0)
        puts("Please unplug all controllers for this test.");
    CHECK(count == 0);

    CHECK(g_inputManager->Initialise());
    CHECK(g_inputManager->GetDevice(0, 3) == 0 && g_inputManager->GetDevice(1, 3) == 0);
    g_inputManager->ShutDown();

    // The gamepad is the first controller although the wheel was there before.
    wheelId = AttachController(SDL_JOYSTICK_TYPE_WHEEL);
    SDL_JoystickID padId = AttachController(SDL_JOYSTICK_TYPE_GAMEPAD);
    CHECK(g_inputManager->Initialise());
    cInputDevice *pad = g_inputManager->GetDevice(0, 3);
    cInputDevice *wheel = g_inputManager->GetDevice(1, 3);
    CHECK(pad != 0 && wheel != 0 && g_inputManager->GetDevice(2, 3) == 0 && g_inputManager->GetDevice(-1, 3) == 0);
    SDL_Joystick *padJoystick = SDL_GetJoystickFromID(padId);
    SDL_Joystick *wheelJoystick = SDL_GetJoystickFromID(wheelId);
    CHECK(padJoystick != 0 && wheelJoystick != 0);
    if (pad == 0 || wheel == 0 || padJoystick == 0 || wheelJoystick == 0)
        return;

    PollControllers();
    CHECK(pad->type == 3 && pad->GetAxesNum() == 4 && wheel->GetAxesNum() == 4);
    for (int i = -1; i < 8; i++)
        CHECK(pad->GetAxisValue(i) == 0.0f && wheel->GetAxisValue(i) == 0.0f);      // also the pedal, which rests at an end
    CHECK(HeldButtons(pad) == 0 && HeldButtons(wheel) == 0);

    CHECK(g_inputManager->GetDevice(0, GAMEPAD) == pad && g_inputManager->GetDevice(1, GAMEPAD) == 0);     // the layout of a wheel is not known
    static const struct { SDL_GamepadButton button; int number; } buttons[] = {
        { SDL_GAMEPAD_BUTTON_SOUTH, 0 }, { SDL_GAMEPAD_BUTTON_EAST, 1 }, { SDL_GAMEPAD_BUTTON_RIGHT_STICK, 2 }, { SDL_GAMEPAD_BUTTON_WEST, 3 },
        { SDL_GAMEPAD_BUTTON_NORTH, 4 }, { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 6 }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 7 },
        { SDL_GAMEPAD_BUTTON_START, 8 }, { SDL_GAMEPAD_BUTTON_BACK, 9 }, { SDL_GAMEPAD_BUTTON_LEFT_STICK, 11 }
    };
    for (const auto &button : buttons) {
        CHECK(SDL_SetJoystickVirtualButton(padJoystick, button.button, true));
        PollControllers();
        CHECK(HeldButtons(pad) == 1u << button.number && pad->GetButtonValue(button.number) == 1.0f);
        CHECK(SDL_SetJoystickVirtualButton(padJoystick, button.button, false));
        PollControllers();
        CHECK(HeldButtons(pad) == 0);
    }
    static const struct { SDL_GamepadAxis axis; int number; } triggers[] = {
        { SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, PLATFORM_RIGHT_TRIGGER }, { SDL_GAMEPAD_AXIS_LEFT_TRIGGER, PLATFORM_LEFT_TRIGGER }
    };
    for (const auto &trigger : triggers) {
        SDL_SetJoystickVirtualAxis(padJoystick, trigger.axis, SDL_JOYSTICK_AXIS_MAX);
        PollControllers();
        CHECK(HeldButtons(pad) == 1u << trigger.number);
        SDL_SetJoystickVirtualAxis(padJoystick, trigger.axis, SDL_JOYSTICK_AXIS_MIN);
    }

    static const struct { Sint16 raw; float value; } positions[] = {
        { SDL_JOYSTICK_AXIS_MIN, -1.0f }, { SDL_JOYSTICK_AXIS_MAX, 1.0f }, { 3000, 0.0f }, { -3000, 0.0f }, { 18022, 0.5f }, { 0, 0.0f }
    };
    for (const auto &position : positions) {
        SDL_SetJoystickVirtualAxis(padJoystick, SDL_GAMEPAD_AXIS_LEFTX, position.raw);
        PollControllers();
        CHECK(Near(pad->GetAxisValue(0), position.value) && pad->GetAxisValue(1) == 0.0f);
    }
    SDL_SetJoystickVirtualButton(padJoystick, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    SDL_SetJoystickVirtualButton(padJoystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
    PollControllers();
    CHECK(pad->GetAxisValue(0) == -1.0f && pad->GetAxisValue(1) == 1.0f && HeldButtons(pad) == 0);

    TestRumble(pad);
    CHECK(!wheel->IsAForceFeedbackDevice());

    // The wheel keeps the numbers of the device, and its first axis is not changed.
    wheelPedal = SDL_JOYSTICK_AXIS_MIN;
    SDL_SetJoystickVirtualAxis(wheelJoystick, 0, 3000);
    SDL_SetJoystickVirtualButton(wheelJoystick, 17, true);
    SDL_SetJoystickVirtualHat(wheelJoystick, 0, SDL_HAT_UP);
    PollControllers();
    CHECK(Near(wheel->GetAxisValue(0), 3000.0f / 32767.0f) && wheel->GetAxisValue(1) == -1.0f && wheel->GetAxisValue(2) == -1.0f);
    CHECK(HeldButtons(wheel) == 1u << 17);

    // Unplugged: gone, the other one keeps its place. The next one takes the free place.
    CHECK(SDL_DetachVirtualJoystick(padId));
    PlatformUpdateControllers();
    PollControllers();
    CHECK(g_inputManager->GetDevice(0, 3) == 0 && g_inputManager->GetDevice(1, 3) == wheel);
    CHECK(HeldButtons(pad) == 0 && pad->GetAxisValue(0) == 0.0f);
    padId = AttachController(SDL_JOYSTICK_TYPE_GAMEPAD);
    PlatformUpdateControllers();
    PollControllers();
    CHECK(g_inputManager->GetDevice(0, 3) == pad && HeldButtons(pad) == 0);

    g_inputManager->ShutDown();
    SDL_DetachVirtualJoystick(padId);
    SDL_DetachVirtualJoystick(wheelId);
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

// Counts upwards: every frame has its number on the left and the negative number on the right.
struct sSoundCounter {
    std::atomic<int>  frames;
    std::atomic<bool> stopped, calledAfterStop;
};
static void CountFrames(void *data, short *out, int frames)
{
    sSoundCounter &counter = *(sSoundCounter *)data;
    if (counter.stopped)
        counter.calledAfterStop = true;
    int number = counter.frames;
    for (int i = 0; i < frames; i++, number = number % 30000 + 1) {
        out[i * 2] = (short)number;
        out[i * 2 + 1] = (short)-number;
    }
    counter.frames = number;
}

// Nothing can be heard: the sound goes to a file, and once to a sound card that does not exist.
static void TestSound()
{
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "disk");
    SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, "platformtest.tmp/sound.raw");
    SDL_SetHint(SDL_HINT_AUDIO_FORMAT, "S16");
    SDL_SetHint(SDL_HINT_AUDIO_FREQUENCY, "44100");
    SDL_SetHint(SDL_HINT_AUDIO_CHANNELS, "2");
    PlatformStopSound();                                                // not started: does nothing
    for (int round = 0; round < 2; round++) {
        sSoundCounter counter;
        counter.frames = 1;
        counter.stopped = counter.calledAfterStop = false;
        CHECK(PlatformStartSound(CountFrames, &counter, 44100, 2));
        CHECK(!PlatformStartSound(CountFrames, &counter, 44100, 2));    // only once at a time
        unsigned int start = PlatformMilliseconds();
        while (counter.frames < 5000 && PlatformMilliseconds() - start < 10000)
            PlatformSleep(1);
        PlatformStopSound();
        counter.stopped = true;
        CHECK(counter.frames >= 5000);
        PlatformSleep(20);
        CHECK(!counter.calledAfterStop);

        // Everything has arrived in order, up to where it was stopped.
        size_t size = 0;
        void *bytes = SDL_LoadFile("platformtest.tmp/sound.raw", &size);
        CHECK(bytes != 0 && size >= 2000 * 4);
        std::vector<short> played(size / 2);
        if (bytes)
            memcpy(played.data(), bytes, played.size() * 2);
        SDL_free(bytes);
        size_t frame = 0;
        while (frame * 2 < played.size() && played[frame * 2] == 0)
            frame++;
        int wrong = 0, right = 0;
        for (short number = 1; frame * 2 + 1 < played.size() && number < 4000 && played[frame * 2] != 0; frame++, number++)
            played[frame * 2] == number && played[frame * 2 + 1] == -number ? right++ : wrong++;
        CHECK(right >= 2000 && wrong == 0);
    }
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "no such driver");
    sSoundCounter counter;
    counter.frames = 1;
    CHECK(!PlatformStartSound(CountFrames, &counter, 44100, 2) && counter.frames == 1);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
}

int main(int, char **argv)
{
    CHECK(CRand() == 41 && CRand() == 18467 && CRand() == 6334);        // known from Visual C++
    TestFiles(argv[0]);
    TestIni();
    TestThreads();
    TestTime();
    TestNetwork();
    TestMaths(true);
#if defined(_MSC_VER) && defined(_M_IX86)
    // Once more as the game calculates there: the FPU, which the C library still uses for some functions, rounds to 24 bits.
    unsigned int old, now;
    _controlfp_s(&old, 0, 0);
    _controlfp_s(&now, _PC_24, _MCW_PC);
    TestMaths(false);       // the library is less exact then
    _controlfp_s(&now, old, _MCW_PC);
#endif
    TestKeyboard();
    TestMouse();
    TestControllers();
    TestSound();
    puts(failed ? "platform layer: FAILED" : "platform layer: ok");
    return failed;
}
