// original.cpp -- the part of the test that needs the original exe and with it 32-bit Windows.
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
#include <iterator>      // std::size

namespace retail {
bool mapped;

void LowPrecision(bool on)
{
    unsigned now;
    __control87_2(on ? _PC_24 : _PC_53, _MCW_PC, &now, 0);
}
}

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

bool MapOriginal(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    fseek(file, 0, SEEK_END);
    std::vector<unsigned char> data((size_t)ftell(file));
    fseek(file, 0, SEEK_SET);
    fread(&data[0], 1, data.size(), file);
    fclose(file);

    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)&data[(size_t)((IMAGE_DOS_HEADER *)&data[0])->e_lfanew];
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
    retail::mapped = true;
    return true;
}

bool RunGuarded(void (*body)())
{
    __try {
        body();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

int StartWithOriginal(int argc, char **argv)
{
    char self[MAX_PATH];
    GetModuleFileNameA(0, self, MAX_PATH);
    static char line[8192];
    snprintf(line, std::size(line), "\"%s\" --child", self);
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
    return (int)code;
}
