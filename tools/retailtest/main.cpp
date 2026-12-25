// main.cpp -- runs the tests: retailtest "LEGO Racers 2.exe" [-n CALLS] [name part ...]
//
// The original exe has to be at 0x00400000 and has no relocations. A new process of this program is started suspended, the
// addresses are reserved in it, and only then it runs. The original's code is mapped, its memory functions lead to the
// port's, and nothing of it runs but the functions under test.
#include <windows.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "retail.h"
#include "Application.h"
#include "MemorySystem.h"

namespace retail {
bool original;
int kind;
static unsigned seed;
static Test *first;
static std::vector<unsigned> results[2];
static int hits;

Test::Test(const char *n, void (*b)()) : name(n), body(b), next(0)
{
    Test **end = &first;
    while (*end)
        end = &(*end)->next;
    *end = this;
}

void LowPrecision(bool on)
{
    unsigned now;
    __control87_2(on ? _PC_24 : _PC_53, _MCW_PC, &now, 0);
}

void Write(const void *data, int size)
{
    if (original)
        LowPrecision(false);
    std::vector<unsigned> &out = results[original];
    size_t at = out.size();
    out.resize(at + (size + 3) / 4);
    memcpy(&out[at], data, size);
}

void Hit(int result) { hits += !original && result != 0; }

unsigned Next()
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
int Below(int n) { return (Next() >> 4) % n; }
float Fraction()
{
    if (kind == 1)
        return Below(8) / 8.0f;
    return (Next() >> 8) / 16777216.0f;
}
float Size(float range)
{
    if (kind == 1)
        return (Below(9) - 4) * range * 0.25f;
    float f = (Fraction() * 2.0f - 1.0f) * range;
    if (kind == 2 && Below(3) == 0)
        f *= Below(2) ? 1.0f / 4096.0f : 64.0f;
    return f;
}
}

using namespace retail;

static const unsigned IMAGE_START = 0x00400000, IMAGE_LENGTH = 0x00306000;

static void Jump(unsigned address, void *to)
{
    *(unsigned char *)address = 0xe9;
    *(int *)(address + 1) = (int)to - (int)(address + 5);
}
template <class F> static void Redirect(unsigned address, F to)
{
    static_assert(sizeof(F) == 4, "not a plain address");
    void *p;
    memcpy(&p, &to, 4);
    Jump(address, p);
}

static bool MapOriginal(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    fseek(file, 0, SEEK_END);
    std::vector<unsigned char> data(ftell(file));
    fseek(file, 0, SEEK_SET);
    fread(&data[0], 1, data.size(), file);
    fclose(file);

    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)&data[((IMAGE_DOS_HEADER *)&data[0])->e_lfanew];
    if (nt->OptionalHeader.ImageBase != IMAGE_START || nt->OptionalHeader.SizeOfImage > IMAGE_LENGTH)
        return false;
    IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++) {
        DWORD size = min(section->SizeOfRawData, section->Misc.VirtualSize);
        memcpy((void *)(IMAGE_START + section->VirtualAddress), &data[section->PointerToRawData], size);
    }
    IMAGE_IMPORT_DESCRIPTOR *import = (IMAGE_IMPORT_DESCRIPTOR *)(IMAGE_START + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; import->Name; import++) {
        HMODULE module = LoadLibraryA((const char *)(IMAGE_START + import->Name));
        IMAGE_THUNK_DATA32 *thunk = (IMAGE_THUNK_DATA32 *)(IMAGE_START + import->FirstThunk);
        for (; module && thunk->u1.AddressOfData; thunk++) {
            DWORD entry = thunk->u1.AddressOfData;
            const char *name = entry & 0x80000000 ? (const char *)(entry & 0xffff) : (const char *)(IMAGE_START + entry + 2);
            thunk->u1.Function = (DWORD)GetProcAddress(module, name);
        }
    }

    Redirect(0x004a3ed0, &cMemorySystem::GetMemorySys);
    Redirect(0x004a4050, &cMemorySystem::GetMemoryHigh);
    Redirect(0x004a40d0, &cMemorySystem::GetMemory);
    Redirect(0x004a4150, &cMemorySystem::FreeMemory);
    Redirect(0x004a4190, static_cast<void *(__cdecl *)(unsigned)>(&operator new));
    Redirect(0x004a41b0, static_cast<void (__cdecl *)(void *)>(&operator delete));
    Redirect(0x0049a760, &cApplication::GetApp);
    return true;
}

void SetUpOriginal();   // tests.cpp

static bool Same(unsigned a, unsigned b)
{
    return a == b || ((a & 0x7fffffff) > 0x7f800000 && (b & 0x7fffffff) > 0x7f800000) || ((a | b) & 0x7fffffff) == 0;
}

static bool RunBody(Test *test, unsigned start, bool useOriginal)
{
    seed = start;
    original = useOriginal;
    results[original].clear();
    bool ok = true;
    __try {
        test->body();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    LowPrecision(false);
    return ok;
}

static int Child(int argc, char **argv)
{
    int calls = 20000, firstName = 3;
    if (argc > 4 && strcmp(argv[3], "-n") == 0) {
        calls = atoi(argv[4]);
        firstName = 5;
    }
    cMemorySystem::GetMemorySys();
    if (!MapOriginal(argv[2])) {
        printf("cannot map %s\n", argv[2]);
        return 2;
    }
    SetUpOriginal();

    int failed = 0, count = 0;
    for (Test *test = first; test; test = test->next) {
        bool wanted = firstName >= argc;
        for (int i = firstName; i < argc; i++)
            wanted |= strstr(test->name, argv[i]) != 0;
        if (!wanted)
            continue;
        count++;
        int bad[3] = {}, reached = 0;
        char detail[200] = "";
        for (kind = 0; kind < 3; kind++) {
            for (int i = 0; i < calls; i++) {
                unsigned start = 0x9e3779b9u * (i + 1) + kind * 0x1234567u;
                start += !start;
                hits = 0;
                bool a = RunBody(test, start, false);
                reached += hits != 0;
                bool b = RunBody(test, start, true);
                size_t at = 0;
                const std::vector<unsigned> &x = results[0], &y = results[1];
                while (at < x.size() && at < y.size() && Same(x[at], y[at]))
                    at++;
                if (a && b && at == x.size() && at == y.size())
                    continue;
                bad[kind]++;
                if (!detail[0]) {
                    if (!a || !b)
                        sprintf(detail, "kind %d, case %d: crash in the %s", kind, i, a ? "original" : b ? "port" : "port and original");
                    else if (at == x.size() || at == y.size())
                        sprintf(detail, "kind %d, case %d: %d and %d words", kind, i, (int)x.size(), (int)y.size());
                    else {
                        float f, g;
                        memcpy(&f, &x[at], 4);
                        memcpy(&g, &y[at], 4);
                        sprintf(detail, "kind %d, case %d, word %d: port %08x (%.9g), original %08x (%.9g)", kind, i, (int)at,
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
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), failed ? 1 : 0);   // without the game's own shutdown
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 2 && strcmp(argv[1], "--child") == 0)
        return Child(argc, argv);
    if (argc < 2) {
        printf("usage: retailtest \"LEGO Racers 2.exe\" [-n CALLS] [name part ...]\n");
        return 2;
    }
    char self[MAX_PATH];
    GetModuleFileNameA(0, self, MAX_PATH);
    static char line[8192];
    sprintf(line, "\"%s\" --child", self);
    for (int i = 1; i < argc; i++) {
        strcat(line, " \"");
        strcat(line, argv[i]);
        strcat(line, "\"");
    }
    STARTUPINFOA startup = { sizeof(startup) };
    PROCESS_INFORMATION process;
    if (!CreateProcessA(self, line, 0, 0, TRUE, CREATE_SUSPENDED, 0, 0, &startup, &process))
        return 2;
    if (!VirtualAllocEx(process.hProcess, (void *)IMAGE_START, IMAGE_LENGTH, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) {
        printf("the original's addresses are taken\n");
        TerminateProcess(process.hProcess, 2);
        return 2;
    }
    ResumeThread(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code;
    GetExitCodeProcess(process.hProcess, &code);
    return code;
}
