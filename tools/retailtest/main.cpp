// main.cpp -- runs the tests.
//
//   retailtest "LEGO Racers 2.exe" [-n CALLS] [name part ...]          port beside original, 32-bit Windows only
//   retailtest "LEGO Racers 2.exe" -write FILE                         writes the original's results into a reference file
//   retailtest -reference FILE [name part ...]                         compares the port with that file, on every system
//   retailtest -reference FILE -show NAME KIND CASE                    prints the port's results of one case
//
// The reference file holds only checksums, one for each BLOCK cases. If one differs, -show on two systems gives the values.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif
#include "retail.h"
#include "MemorySystem.h"
#include <iterator>      // std::size

void SetUp();                // tests.cpp
#ifdef WITH_ORIGINAL
void SetUpOriginal();        // tests.cpp
bool MapOriginal(const char *path);
bool RunGuarded(void (*body)());
int StartWithOriginal(int argc, char **argv);
#else
static bool RunGuarded(void (*body)()) { body(); return true; }
#endif

enum { BLOCK = 250, BLOCKS = 8 };

namespace retail {
bool original;
int kind;
static unsigned seed;
static Test *first;
static std::vector<unsigned> results[2];
static std::vector<unsigned> portable;      // of the last run: what does not depend on addresses
#ifdef WITH_ORIGINAL
static int hits;
#endif

Test::Test(const char *n, void (*b)()) : name(n), body(b), next(0)
{
    Test **end = &first;
    while (*end)
        end = &(*end)->next;
    *end = this;
}

void Whole(const void *data, int size)
{
    if (size == 0)
        return;
    std::vector<unsigned> &out = results[original];
    size_t at = out.size();
    out.resize(at + (size_t)((size + 3) / 4));
    memcpy(&out[at], data, (size_t)size);
}

void Write(const void *data, int size)
{
    Whole(data, size);
    const std::vector<unsigned> &out = results[original];
    portable.insert(portable.end(), out.end() - (size + 3) / 4, out.end());
}

#ifdef WITH_ORIGINAL
void Hit(int result) { hits += !original && result != 0; }
#else
void Hit(int) {}      // counted only beside the original
#endif

unsigned Next()
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
int Below(int n) { return (int)((Next() >> 4) % (unsigned int)n); }
float Fraction()
{
    if (kind == 1)
        return (float)Below(8) / 8.0f;
    return (float)(Next() >> 8) / 16777216.0f;
}
float Size(float range)
{
    if (kind == 1)
        return (float)(Below(9) - 4) * range * 0.25f;
    float f = (Fraction() * 2.0f - 1.0f) * range;
    if (kind == 2 && Below(3) == 0)
        f *= Below(2) ? 1.0f / 4096.0f : 64.0f;
    return f;
}
}

using namespace retail;

#ifdef WITH_ORIGINAL
static bool Same(unsigned a, unsigned b)
{
    return a == b || ((a & 0x7fffffff) > 0x7f800000 && (b & 0x7fffffff) > 0x7f800000) || ((a | b) & 0x7fffffff) == 0;
}
#endif

// The checksum treats as equal what Same does.
static void AddToSum(unsigned &sum)
{
    for (size_t i = 0; i < portable.size(); i++) {
        unsigned word = portable[i];
        if ((word & 0x7fffffff) > 0x7f800000)
            word = 0x7fc00000;
        else if (word == 0x80000000)
            word = 0;
        for (int shift = 0; shift < 32; shift += 8)
            sum = (sum ^ (word >> shift & 0xff)) * 16777619u;
    }
    sum = (sum ^ (unsigned)(portable.size() & 0xff)) * 16777619u;
}

static bool RunCase(Test *test, int number, bool useOriginal)
{
    seed = 0x9e3779b9u * ((unsigned int)(number + 1)) + (unsigned int)kind * 0x1234567u;
    seed += !seed;
    original = useOriginal;
    results[original].clear();
    portable.clear();
    LowPrecision(true);      // also for making the values: 32-bit code uses the FPU in some functions, depending on the options
    bool ok = RunGuarded(test->body);
    LowPrecision(false);
    return ok;
}

static bool Wanted(const Test *test, int names, char **name)
{
    bool wanted = names == 0;
    for (int i = 0; i < names; i++)
        wanted |= strstr(test->name, name[i]) != 0;
    return wanted;
}

#ifdef WITH_ORIGINAL
static int CompareWithOriginal(int calls, int names, char **name)
{
    int failed = 0, count = 0;
    for (Test *test = first; test; test = test->next) {
        if (!Wanted(test, names, name))
            continue;
        count++;
        int bad[3] = {}, reached = 0;
        char detail[200] = "";
        for (kind = 0; kind < 3; kind++) {
            for (int i = 0; i < calls; i++) {
                hits = 0;
                bool a = RunCase(test, i, false);
                reached += hits != 0;
                bool b = RunCase(test, i, true);
                size_t at = 0;
                const std::vector<unsigned> &x = results[0], &y = results[1];
                while (at < x.size() && at < y.size() && Same(x[at], y[at]))
                    at++;
                if (a && b && at == x.size() && at == y.size())
                    continue;
                bad[kind]++;
                if (!detail[0]) {
                    if (!a || !b)
                        snprintf(detail, std::size(detail), "kind %d, case %d: crash in the %s", kind, i, a ? "original" : b ? "port" : "port and original");
                    else if (at == x.size() || at == y.size())
                        snprintf(detail, std::size(detail), "kind %d, case %d: %d and %d words", kind, i, (int)x.size(), (int)y.size());
                    else {
                        float f, g;
                        memcpy(&f, &x[at], 4);
                        memcpy(&g, &y[at], 4);
                        snprintf(detail, std::size(detail), "kind %d, case %d, word %d: port %08x (%.9g), original %08x (%.9g)", kind, i, (int)at,
                                x[at], f, y[at], g);
                    }
                }
            }
        }
        bool ok = bad[0] + bad[1] + bad[2] == 0;
        failed += !ok;
        printf("%-4s %-40s reached %6d of %d", ok ? "ok" : "DIFF", test->name, reached, calls * 3);
        if (!ok)
            printf("   different %d / %d / %d  %s", bad[0], bad[1], bad[2], detail);
        printf("\n");
        fflush(stdout);
    }
    printf("%d of %d the same, %d calls each\n", count - failed, count, calls * 3);
    return failed ? 1 : 0;
}
#endif

static bool SumsOf(Test *test, bool useOriginal, unsigned (&sums)[BLOCKS])
{
    bool ok = true;
    for (int block = 0; block < BLOCKS; block++) {
        sums[block] = 2166136261u;
        for (int i = 0; i < BLOCK; i++) {
            ok &= RunCase(test, block * BLOCK + i, useOriginal);
            AddToSum(sums[block]);
        }
    }
    return ok;
}

#ifdef WITH_ORIGINAL
static int WriteReference(const char *path)
{
    FILE *file = fopen(path, "wb");
    if (!file)
        return 2;
    fprintf(file, "# Checksums of the results of the original game, made by retailtest -write (main.cpp): test, kind of values,\n"
                  "# one sum for each %d cases.\n", BLOCK);
    for (Test *test = first; test; test = test->next)
        for (kind = 0; kind < 3; kind++) {
            unsigned sums[BLOCKS];
            if (!SumsOf(test, true, sums)) {
                printf("%s crashed\n", test->name);
                return 2;
            }
            fprintf(file, "%s %d", test->name, kind);
            for (int i = 0; i < BLOCKS; i++)
                fprintf(file, " %08x", sums[i]);
            fputc('\n', file);
        }
    return fclose(file) ? 2 : 0;
}
#endif

static int CompareWithReference(const char *path, int names, char **name)
{
    std::string text;
    FILE *file = fopen(path, "rb");
    if (!file) {
        printf("cannot open %s\n", path);
        return 2;
    }
    char part[4096];
    for (size_t n; (n = fread(part, 1, sizeof(part), file)) > 0;)
        text.append(part, n);
    fclose(file);

    int failed = 0, count = 0;
    for (Test *test = first; test; test = test->next) {
        if (!Wanted(test, names, name))
            continue;
        count++;
        bool ok = true;
        for (kind = 0; kind < 3; kind++) {
            char key[100];
            snprintf(key, sizeof(key), "\n%s %d ", test->name, kind);
            size_t at = text.find(key);
            if (at == std::string::npos) {
                printf("DIFF %-40s kind %d is not in the reference file\n", test->name, kind);
                ok = false;
                continue;
            }
            char *next = &text[at + strlen(key)];
            unsigned sums[BLOCKS];
            bool ran = SumsOf(test, false, sums);
            for (int i = 0; i < BLOCKS; i++)
                if (strtoul(next, &next, 16) != sums[i] || !ran) {
                    printf("DIFF %-40s kind %d, cases %d to %d%s\n", test->name, kind, i * BLOCK, (i + 1) * BLOCK - 1, ran ? "" : ", crash");
                    ok = false;
                }
        }
        failed += !ok;
    }
    printf("%d of %d as in the reference file, %d calls each\n", count - failed, count, BLOCK * BLOCKS * 3);
    return failed || !count ? 1 : 0;
}

static int Show(const char *name, int number)
{
    for (Test *test = first; test; test = test->next)
        if (strcmp(test->name, name) == 0) {
            RunCase(test, number, false);
            for (size_t i = 0; i < portable.size(); i++) {
                float f;
                memcpy(&f, &portable[i], 4);
                printf("%4d %08x %.9g\n", (int)i, portable[i], (double)f);
            }
            return 0;
        }
    return 2;
}

static int Run(int argc, char **argv)
{
    cMemorySystem::GetMemorySys();
    SetUp();
    if (argc >= 3 && strcmp(argv[1], "-reference") == 0) {
        if (argc == 7 && strcmp(argv[3], "-show") == 0) {
            kind = atoi(argv[5]);
            return Show(argv[4], atoi(argv[6]));
        }
        return CompareWithReference(argv[2], argc - 3, argv + 3);
    }
#ifdef WITH_ORIGINAL
    if (argc >= 3 && strcmp(argv[1], "--child") == 0) {
        if (!MapOriginal(argv[2])) {
            printf("cannot map %s\n", argv[2]);
            return 2;
        }
        SetUpOriginal();
        if (argc == 5 && strcmp(argv[3], "-write") == 0)
            return WriteReference(argv[4]);
        bool number = argc > 4 && strcmp(argv[3], "-n") == 0;
        return CompareWithOriginal(number ? atoi(argv[4]) : 20000, argc - (number ? 5 : 3), argv + (number ? 5 : 3));
    }
#endif
    printf("usage: see tools/retailtest/main.cpp\n");
    return 2;
}

int main(int argc, char **argv)
{
#ifdef _MSC_VER      // messages of the runtime library go to the console, not into a window that waits for somebody
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    for (int type = 0; type < _CRT_ERRCNT; type++) {
        _CrtSetReportMode(type, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
    }
#endif
#ifdef WITH_ORIGINAL
    if (argc >= 2 && argv[1][0] != '-')
        return StartWithOriginal(argc, argv);
#endif
    int result = Run(argc, argv);
    fflush(stdout);
    _Exit(result);      // without the game's own shutdown
}
