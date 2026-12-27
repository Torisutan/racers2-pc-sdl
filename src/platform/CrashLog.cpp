// CrashLog.cpp -- port: writes the call stack into a file when the game crashes.
#include "CrashLog.h"
#include "PlatformFile.h"
#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#pragma comment(lib, "dbghelp.lib")

static wchar_t sPath[1100] = L"crash.txt";       // found out before anything has gone wrong

static void WriteCrashLog(EXCEPTION_POINTERS *info)
{
    FILE *file = _wfopen(sPath, L"w");
    if (file == 0)
        return;

    const EXCEPTION_RECORD *record = info->ExceptionRecord;
    fprintf(file, "exception 0x%08lx at %p", record->ExceptionCode, record->ExceptionAddress);
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        fprintf(file, ", %s address %p", record->ExceptionInformation[0] ? "writing" : "reading",
                (void *)record->ExceptionInformation[1]);
    fprintf(file, "\ncommand line: %s\n\n", GetCommandLineA());

    HANDLE process = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    SymInitialize(process, 0, TRUE);

    CONTEXT context = *info->ContextRecord;
    STACKFRAME64 frame = {};
    frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
#ifdef _M_IX86
    DWORD machine = IMAGE_FILE_MACHINE_I386;
    frame.AddrPC.Offset = context.Eip;
    frame.AddrFrame.Offset = context.Ebp;
    frame.AddrStack.Offset = context.Esp;
#else
    DWORD machine = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset = context.Rip;
    frame.AddrFrame.Offset = context.Rbp;
    frame.AddrStack.Offset = context.Rsp;
#endif
    for (int i = 0; i < 40; i++) {
        if (!StackWalk64(machine, process, GetCurrentThread(), &frame, &context, 0, SymFunctionTableAccess64,
                         SymGetModuleBase64, 0) || frame.AddrPC.Offset == 0)
            break;
        char buffer[sizeof(SYMBOL_INFO) + 256] = {};
        SYMBOL_INFO *symbol = (SYMBOL_INFO *)buffer;
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;
        DWORD64 offset = 0;
        IMAGEHLP_LINE64 line = { sizeof(line) };
        DWORD column = 0;
        DWORD64 address = frame.AddrPC.Offset - (i != 0);   // a return address belongs to the call before it
        fprintf(file, "%08llx ", (unsigned long long)frame.AddrPC.Offset);
        if (SymFromAddr(process, address, &offset, symbol))
            fprintf(file, "%s+0x%llx", symbol->Name, (unsigned long long)offset);
        if (SymGetLineFromAddr64(process, address, &column, &line))
            fprintf(file, "  %s:%lu", line.FileName, line.LineNumber);
        fprintf(file, "\n");
    }
    fclose(file);
}

// Ends the program without the system's error box. (OG 0x004c32b0) [inferred]
static LONG WINAPI ExceptionFilter(EXCEPTION_POINTERS *info)
{
    WriteCrashLog(info);
    return EXCEPTION_EXECUTE_HANDLER;
}

// The C library ends the program itself for these, past the filter above. As an exception they get into the log too.
static void OnAbort(int) { RaiseException(0xe0000001, EXCEPTION_NONCONTINUABLE, 0, 0); }
static void OnPureCall() { RaiseException(0xe0000002, EXCEPTION_NONCONTINUABLE, 0, 0); }
static void OnInvalidParameter(const wchar_t *, const wchar_t *, const wchar_t *, unsigned int, uintptr_t)
{
    RaiseException(0xe0000003, EXCEPTION_NONCONTINUABLE, 0, 0);
}

void InstallCrashLog()
{
    char folder[1024];
    wchar_t wide[1024];
    if (PlatformDataFolder(folder, sizeof(folder)) && MultiByteToWideChar(CP_UTF8, 0, folder, -1, wide, 1024) > 0 && PlatformCreateFolder(DATA_FOLDER "/logs"))
        swprintf(sPath, sizeof(sPath) / sizeof(sPath[0]), L"%ls\\logs\\crash.log", wide);
    SetUnhandledExceptionFilter(ExceptionFilter);
    signal(SIGABRT, OnAbort);
    _set_purecall_handler(OnPureCall);
    _set_invalid_parameter_handler(OnInvalidParameter);
}
#else
void InstallCrashLog() {}
#endif
