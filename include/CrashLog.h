// CrashLog.h -- port: writes crash.txt with the call stack when the game crashes.
#pragma once

void WriteCrashLog(struct _EXCEPTION_POINTERS *info);
