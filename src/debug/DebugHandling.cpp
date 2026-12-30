// Debug Handling.cpp — engine logging / fatal-error service (PC reconstruction).
// PS2 oracle: Debug Handling.cpp (LR2.MAP): Fatal(const char*,...), MyPrintf(const char*,...),
//   WriteErrorMessage(const char*,int), cApplication::DisplayStringToWindow(char*).
// Sits on top of the File subsystem (writes the "DBUG" log via cFile). Byte-match target.
// PC cluster (Ghidra): FUN_004ab310 (WriteErrorMessage), FUN_004ab370 (LogInit helper),
//   FUN_004ab2a0 (Fatal), FUN_004ab3b0 (MyPrintf).

#include "File.h"
#include <stdarg.h>
#include "MathsConstants.h"

// strlen used as an MSVC intrinsic (inline repne scasb), as the OG emits it.
#include <string.h>

#include <stdio.h>
#include <stdlib.h>
#include "Log.h"
#include "PlatformWindow.h"

int gLogInited;   // 0x0058b138
extern "C" void __break(void);                                     // FUN_004e7b80 (int 3 abort)

// GetSystemMemory  (OG 0x004e7b90, 0x1f bytes, 14 instructions; PS2 GetSystemMemory(unsigned int,
// unsigned int) at 0x00202610 size 0x40 -- LR2.MAP:13549, compiland "Debug Helper.cpp", and the
// (func,global) entry at LR2.MAP:7933). Aligned allocator: allocate size+align, then round the
// RETURNED POINTER up to a VARIABLE alignment -- that is what distinguishes it from
// cMemorySystem::GetMemory and ::GetMemoryHigh, which round the SIZE by a fixed 16.
// PS2 uses malloc; PC used GlobalAlloc(0x40 = GMEM_ZEROINIT). That substitution is the ONLY platform
// difference in the body. __cdecl: the body ends in a bare `ret` and the oracle name carries no class
// qualifier, so the two arguments read off [esp+4] and [esp+0xc] are the arity evidence (a bare ret is
// correct for every __cdecl arity, so it neither proves nor contradicts arity 2).
// SINGLE CALLER, AND THE SAME CALLER ON BOTH PLATFORMS: cMemorySystem::cMemorySystem (0x004a3f80)
// inside its retry loop, passing align = 0x10.
// Physically sits in the 0x4e7bxx runtime-helper cluster immediately above ShowFatalMessageBox, which
// is why it is co-located in this TU rather than next to the memory system.
void *GetSystemMemory(unsigned size, unsigned align)
{
    void *p = calloc(1, size + align);
    return p ? (void *)(((size_t)p + align - 1) & ~(size_t)(align - 1)) : 0;
}
// ShowFatalMessageBox  (OG FUN_004e7b50, 0x004e7b50, 0x23 bytes)  [name inferred: PC-only, no PS2
// twin]. Physically lives in the 0x4e7bxx runtime-helpers object, not Debug Handling.cpp; co-located
// here as it is Fatal's dialog. Pop an "Error" box.
void ShowFatalMessageBox(const char *msg)
{
    PlatformShowError("Error", msg);
}

#include "Application.h"   // cApplication::GetApp() -> DisplayStringToWindow(char*) (slot 34)
#include "DebugHandling.h"

// DEFINED HERE: LR2.MAP attests `gDebugFilename (object,global) found in Debug Handling.cpp` as
// `.data` 0x374570, 256 BYTES -- a buffer, not a pointer. That settles the type question the link
// bookkeeping left open (an MSVC data symbol mangles the same for `char x[N]` and `char *x`, so the
// mangled name alone could never decide it): the oracle size says buffer, and the image at the PC
// address 0x00549cb4 agrees -- the bytes are "DBUG" followed by zeros. The object has no WRITE xref
// either, so "DBUG" is a load-time initialiser; LogInit/WriteErrorMessage hand it to cFile as the
// log path.
char gDebugFilename[256] = "DBUG";   // 0x00549cb4  (LR2.MAP .data 0x374570, 256 bytes)


// LogInit  (OG FUN_004ab370, 0x004ab370, 0x35 bytes)  [name inferred: no separate PS2 symbol --
// inlined into WriteErrorMessage on PS2]. Truncate/create the log file exactly once.
// BYTE-IDENTICAL (100% strict, sp5). NOTE: the file is closed by ~cFile at scope exit -- the OG's
// single trailing call is 0x004a22d0 (~cFile), NOT 0x004a22b0 (CloseFile). Adding an explicit
// f.CloseFile() emits BOTH calls and is what previously made this read as a bogus "scheduling floor".
void LogInit()
{
    if (gLogInited == 0) {
        cFile f(gDebugFilename, kFileWrite, 0);
        gLogInited = 1;
    }   // ~cFile (0x004a22d0) closes it on scope exit -- the OG emits NO explicit CloseFile call
}

// WriteErrorMessage  (OG FUN_004ab310, 0x004ab310, 0x5e bytes; PS2 0x002022C0)
// Append `msg` + CRLF to the debug log (unless suppressed by the file-service state). The `int`
// second argument is unused on PC.
// BYTE-IDENTICAL (100% strict, sp5). Same ~cFile-at-scope-exit rule as LogInit (no explicit
// CloseFile). LogInit is a REAL call here on PC (`call 0x004ab370`), not inlined as on PS2.
void WriteErrorMessage(const char *msg, int)
{
    Log("Message of the game: %s", msg);       // port
    if (cFile::UserFunc_GetFileSysMode() == 3)
        return;
    LogInit();
    cFile f(gDebugFilename, kFileAppend, 0);
    f.Write(msg, (int)strlen(msg));
    f.Write("\r\n", 2);
}   // ~cFile (0x004a22d0) on scope exit; no explicit CloseFile in the OG

// Fatal  (OG FUN_004ab2a0, 0x004ab2a0, 0x67 bytes; PS2 0x00202390)
// Format the message, log it, show a MessageBox, and break into the debugger (does not return).
void Fatal(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int length = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (length >= (int)sizeof(buf))
        strcpy(buf, "TempString too small in Fatal()");
    WriteErrorMessage(buf, 1);
    ShowFatalMessageBox(buf);
    __break();
}

// MyPrintf  (OG FUN_004ab3b0, 0x004ab3b0, 0x6f bytes; PS2 0x00202430)
// Format the message, log it, and print it to the on-screen debug window.
void MyPrintf(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int length = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (length >= (int)sizeof(buf))
        Fatal("TempString too small in MyPrintf()");
    WriteErrorMessage(buf, 0);
    cApplication::GetApp()->DisplayStringToWindow(buf);
}

// Stops in the debugger. Belongs to the object of ShowFatalMessageBox (0x004e7b50) and GetSystemMemory (0x004e7b90); it stands
// last so that Fatal calls it as in retail. (OG 0x004e7b80)
extern "C" void __break(void)
{
#ifdef _MSC_VER
    __debugbreak();
#else
    __builtin_trap();
#endif
}
