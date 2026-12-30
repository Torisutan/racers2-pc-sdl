// Log.h -- port: what the program does and what goes wrong, in logs/game.log, for players who report a fault. It lies in the folder for saved games, or in that
// after --data; with "/multi", a test, in the current folder and without logs/. Each line is in the file at once, so a crash loses none.
#pragma once
#include "PrintfFormat.h"

void OpenLog();                                         // after the folder for the data is chosen. What the last run wrote becomes game.old.log
void Log(const char *format, ...) LR2_PRINTF(1, 2);     // one line, without its end. From any thread; does nothing before OpenLog. The folder of the user becomes ~
void LogError(const char *format, ...) LR2_PRINTF(1, 2);        // also to where a program writes its errors

int  LogFilePath(const char *name, char *path, int size);       // of a file next to the log, in the system's own spelling. 0 = there is none
void HideUser(char *text);                              // makes ~ of the folder of the user, whose name nobody has to send
