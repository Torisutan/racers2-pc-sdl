// Log.cpp -- what the program does and what goes wrong, in a file (Log.h). Port only.
#include "Log.h"
#include "CmdLine.h"
#include "FileName.h"
#include "GameControl.h"
#include "PlatformFile.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "PlatformWindow.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <vector>

static const int MOST_LINES = 5000;     // a fault in each picture must not fill the disk
static const int MOST_OLD = 1 << 20;    // of the last log is kept, in bytes

static cPlatformFile *sFile;
static cPlatformLock *sLock;
static unsigned int   sStart;
static char           sFolder[600];     // in the spelling of the game, with a slash at the end; empty = the current one
static char           sLast[1000];
static int            sRepeated, sNumLines;

static char Simple(char c) { return c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

void HideUser(char *text)
{
    static char folder[600];
    static int  length = -1;
    if (length < 0) {
        length = PlatformUserFolder(folder, sizeof(folder)) ? (int)strlen(folder) : 0;
        if (length < 4)                 // "/" would be found everywhere
            length = 0;
    }
    if (length == 0)
        return;
    for (char *from = text; *from; from++) {
        int same = 0;
        while (same < length && Simple(from[same]) == Simple(folder[same]) && from[same])
            same++;
        if (same == length && (from[same] == 0 || strchr("/\\\"' ", from[same]))) {
            *from = '~';
            const char *const rest = from + length;
            memmove(from + 1, rest, strlen(rest) + 1);
        }
    }
}

int LogFilePath(const char *name, char *path, int size)
{
    char file[700];
    snprintf(file, sizeof(file), "%s%s", sFolder, name);
    return PlatformSystemPath(file, path, size);
}

// Keeps what the last run wrote: whoever has a crash often starts the game once more before looking for the log.
static void KeepOld(const char *path)
{
    cPlatformFile *const file = PlatformOpenFile(path, FILE_MODE_READ);
    const int size = PlatformFileSize(file);
    if (size > 0) {
        const int kept = size < MOST_OLD ? size : MOST_OLD;
        std::vector<char> text((size_t)kept);
        const int read = PlatformReadFile(file, text.data(), kept);
        char old[700];
        snprintf(old, sizeof(old), "%sgame.old.log", sFolder);
        cPlatformFile *const copy = PlatformOpenFile(old, FILE_MODE_WRITE);
        PlatformWriteFile(copy, text.data(), read);
        PlatformCloseFile(copy);
    }
    PlatformCloseFile(file);
}

static void WriteLine(const char *text)
{
    char line[1100];
    const unsigned int time = PlatformMilliseconds() - sStart;
    const int length = snprintf(line, sizeof(line), "%6u.%03u  %s\n", time / 1000, time % 1000, text);
    PlatformWriteFile(sFile, line, length < (int)sizeof(line) ? length : (int)sizeof(line) - 1);
}

static void LR2_PRINTF(1, 0) Write(const char *format, va_list arguments, int isError)
{
    char text[1000];
    vsnprintf(text, sizeof(text), format, arguments);
    if (isError)
        fprintf(stderr, "%s\n", text);
    if (sFile == 0)
        return;
    HideUser(text);
    PlatformLock(sLock);
    if (strcmp(text, sLast) == 0) {
        sRepeated++;
    } else if (sNumLines < MOST_LINES) {
        if (sRepeated) {
            char times[60];
            snprintf(times, sizeof(times), "(the same %d more times)", sRepeated);
            WriteLine(times);
        }
        sRepeated = 0;
        strcpy(sLast, text);
        WriteLine(++sNumLines == MOST_LINES ? "Too much to write, the log ends here." : text);
        PlatformFlushFile(sFile);
    }
    PlatformUnlock(sLock);
}

void Log(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    Write(format, arguments, 0);
    va_end(arguments);
}

void LogError(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    Write(format, arguments, 1);
    va_end(arguments);
}

void OpenLog()
{
    if (!CmdLine_HasArg("/multi")) {    // many tests run at the same time, and none of them has anything to do in the documents
        sDirectoryName folder;
        cGameManager::GetLR2DirectoryPath(folder, 1);
        snprintf(sFolder, sizeof(sFolder), "%s/logs", folder.path);
        if (PlatformCreateFolder(sFolder))
            strcat(sFolder, "/");
        else
            sFolder[0] = 0;
    }
    char path[700];
    snprintf(path, sizeof(path), "%sgame.log", sFolder);
    if (!CmdLine_HasArg("/multi"))
        KeepOld(path);
    sStart = PlatformMilliseconds();
    sLock = PlatformCreateLock();
    sFile = PlatformOpenFile(path, FILE_MODE_WRITE);
    char system[300];
    PlatformDescribeSystem(system, sizeof(system));
    Log("LEGO Racers 2, " LR2_BUILD_NAME ", %d bits", (int)sizeof(void *) * 8);
    Log("%s", system);
}
