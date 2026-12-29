// CrashLog.cpp -- port: writes the call stack into a file when the game crashes (CrashLog.h).
#include "CrashLog.h"
#include "Log.h"
#include "PrintfFormat.h"
#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#include <psapi.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#pragma comment(lib, "dbghelp.lib")

static wchar_t sPath[1100] = L"crash.log";       // found out before anything has gone wrong

static void Write(FILE *file, const char *format, ...)
{
    char text[900];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    HideUser(text);
    if (file)
        fprintf(file, "%s\n", text);
    Log("%s", text);
}

// The name without its folders, and how far into it the address is. That finds the line in the files with "symbols" in their name.
static void DescribePlace(DWORD64 address, char *text, size_t size)
{
    HMODULE module = 0;
    char path[MAX_PATH] = "";
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(ULONG_PTR)address, &module) ||
        GetModuleFileNameA(module, path, sizeof(path) - 1) == 0) {
        snprintf(text, size, "%llx", (unsigned long long)address);
        return;
    }
    const char *const name = strrchr(path, '\\');
    snprintf(text, size, "%s+0x%llx", name ? name + 1 : path, (unsigned long long)(address - (DWORD64)(ULONG_PTR)module));
}

// Drivers and overlays of other programs are among them, and many a crash comes from there.
static void WriteModules(FILE *file)
{
    static HMODULE modules[500];
    DWORD size = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &size))
        return;
    Write(file, "Loaded:");
    for (size_t i = 0; i < size / sizeof(HMODULE) && i < sizeof(modules) / sizeof(modules[0]); i++) {
        char path[MAX_PATH] = "";
        if (GetModuleFileNameA(modules[i], path, sizeof(path) - 1))
            Write(file, "  %p %s", (void *)modules[i], path);
    }
}

static void WriteCrashLog(EXCEPTION_POINTERS *info)
{
    FILE *file = _wfopen(sPath, L"w");

    const EXCEPTION_RECORD *record = info->ExceptionRecord;
    char place[400];
    DescribePlace((DWORD64)(ULONG_PTR)record->ExceptionAddress, place, sizeof(place));
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        Write(file, "CRASH: exception 0x%08lx at %s, %s address %p", record->ExceptionCode, place, record->ExceptionInformation[0] ? "writing" : "reading",
              (void *)record->ExceptionInformation[1]);
    else
        Write(file, "CRASH: exception 0x%08lx at %s", record->ExceptionCode, place);
    Write(file, "Command line: %s", GetCommandLineA());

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
        char name[300] = "", source[300] = "";
        if (SymFromAddr(process, address, &offset, symbol))
            snprintf(name, sizeof(name), "  %s+0x%llx", symbol->Name, (unsigned long long)offset);
        if (SymGetLineFromAddr64(process, address, &column, &line))
            snprintf(source, sizeof(source), "  %s:%lu", line.FileName, line.LineNumber);
        DescribePlace(frame.AddrPC.Offset, place, sizeof(place));
        Write(file, "  %s%s%s", place, name, source);
    }
    WriteModules(file);
    if (file)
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
    char path[1024];
    wchar_t wide[1024];
    if (LogFilePath("crash.log", path, sizeof(path)) && MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, 1024) > 0)
        wcscpy(sPath, wide);
    ULONG kept = 65536;                 // so that a stack that is full has room for the filter
    SetThreadStackGuarantee(&kept);
    SetUnhandledExceptionFilter(ExceptionFilter);
    signal(SIGABRT, OnAbort);
    _set_purecall_handler(OnPureCall);
    _set_invalid_parameter_handler(OnInvalidParameter);
}
#else
#include <fcntl.h>
#include <initializer_list>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#if defined(__has_include)
#if __has_include(<execinfo.h>)         // not every C library has it
#include <dlfcn.h>
#include <execinfo.h>
#define HAS_CALL_STACK
#endif
#endif

// The checkers of the compilers (tools/sanitize.sh) say more about a crash than this.
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define IS_CHECKED
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(memory_sanitizer)
#define IS_CHECKED
#endif
#endif

#ifdef IS_CHECKED
void InstallCrashLog() {}
#else
static char sCrashPath[1024], sLogPath[1024];

static void WriteTo(int file, const char *text)
{
    if (write(file, text, strlen(text)) < 0)
        return;                         // nobody is left to be told
}

#ifdef HAS_CALL_STACK
// The program or library without its folders, which would name the user, and how far into it the address is.
static void WritePlace(int file, void *address)
{
    char number[2 * sizeof(size_t) + 4];
    char *digit = number + sizeof(number) - 1;
    Dl_info info = {};
    const char *name = "?";
    size_t offset = reinterpret_cast<size_t>(address);
    if (dladdr(address, &info) && info.dli_fname) {
        offset -= reinterpret_cast<size_t>(info.dli_fbase);
        const char *const slash = strrchr(info.dli_fname, '/');
        name = slash ? slash + 1 : info.dli_fname;
    }
    *digit = 0;
    *--digit = '\n';
    do {
        *--digit = "0123456789abcdef"[offset & 15];
        offset >>= 4;
    } while (offset != 0);
    WriteTo(file, "  ");
    WriteTo(file, name);
    WriteTo(file, "+0x");
    WriteTo(file, digit);
}
#endif

// Only what may be called while anything at all is broken: no memory is taken, no lock is waited for.
static void OnCrash(int number)
{
    char text[] = "CRASH: signal 00\n";
    text[sizeof(text) - 4] = (char)('0' + number / 10 % 10);
    text[sizeof(text) - 3] = (char)('0' + number % 10);
#ifdef HAS_CALL_STACK
    static void *calls[60];
    const int count = backtrace(calls, 60);
#endif
    for (int i = 0; i < 2; i++) {
        const int file = i ? open(sLogPath, O_WRONLY | O_APPEND) : open(sCrashPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (file < 0)
            continue;
        WriteTo(file, text);
#ifdef HAS_CALL_STACK
        for (int j = 0; j < count; j++)
            WritePlace(file, calls[j]);
#endif
        close(file);
    }
    raise(number);                      // SA_RESETHAND: now it ends the program as ever, and the system may keep its memory
}

void InstallCrashLog()
{
    if (!LogFilePath("crash.log", sCrashPath, sizeof(sCrashPath)) || !LogFilePath("game.log", sLogPath, sizeof(sLogPath)))
        return;
#ifdef HAS_CALL_STACK
    void *first[1];
    backtrace(first, 1);                // the first call loads a library, which must not happen in the middle of a crash
#endif
    static char stack[65536];           // its own, in case that of the program is full
    stack_t own = {};
    own.ss_sp = stack;
    own.ss_size = sizeof(stack);
    sigaltstack(&own, 0);
    struct sigaction action = {};
    action.sa_handler = OnCrash;
    action.sa_flags = (int)(SA_RESETHAND | SA_ONSTACK | SA_NODEFER);
    for (const int number : { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGTRAP })
        sigaction(number, &action, 0);
}
#endif
#endif
