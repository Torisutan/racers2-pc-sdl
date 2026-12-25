#ifndef LR2_DEBUGHANDLING_H
#define LR2_DEBUGHANDLING_H

#include "PrintfFormat.h"

// Debug Handling.cpp: the fatal-error printf.
void Fatal(const char *fmt, ...) LR2_PRINTF(1, 2);   // 0x004ab2a0
void MyPrintf(const char *fmt, ...) LR2_PRINTF(1, 2);   // 0x004ab3b0
void ShowFatalMessageBox(const char *msg);   // 0x004e7b50 [inferred name]

// LR2.MAP gDebugFilename (object,global, Debug Handling.cpp .data, 256 B) -- the log file name.
extern char gDebugFilename[256];   // 0x00549cb4
// One-time log-truncate guard (no oracle symbol).
extern int  gLogInited;            // 0x0058b138

#endif // LR2_DEBUGHANDLING_H
