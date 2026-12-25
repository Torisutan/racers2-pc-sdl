// CmdLine.cpp -- PC-only command-line argument parsing (LR2, PC).
#include "WindowsInfo.h"
#include "CmdLine.h"
// Cluster 0x004b49e0-0x004b4b30, adjacent to the WindowUtil helpers (likely the same "PC/Windows
// Specific.cpp" platform .obj; grouped by concern here). No PS2 oracle -> descriptive LOCAL names +
// TODO owner. The process command line is cached at gWindowsInfo.commandLine. Backend base.

#include <string.h>
extern "C" char *strlwr(char *s);                     // 0x0052e00a (CRT)


// FUN_004b49e0 -- case-insensitive substring search: find `needle` in `haystack`, returning a pointer
// into the ORIGINAL haystack (the search itself runs on lower-cased 256-byte copies).
char *CmdLine_FindArg(char *haystack, char *needle)
{
    char a[256];
    char b[256];
    strncpy(a, haystack, 256);
    strncpy(b, needle, 256);
    strlwr(a);
    strlwr(b);
    char *hit = strstr(a, b);
    if (hit == 0)
        return 0;
    return haystack + (hit - a);
}

// FUN_004b4a60 -- is `arg` present on the process command line?
int CmdLine_HasArg(char *arg)
{
    return CmdLine_FindArg(gWindowsInfo.commandLine, arg) != 0;
}

extern "C" long atol(const char *s);                  // 0x0051a19b (CRT)

// FUN_004b4a80 -- read the value that follows `arg` on the command line into `out` (max outsize-1
// chars + NUL). Skips one leading space, honours a single pair of double-quotes (so a quoted value may
// contain spaces), and stops at the first unquoted space/quote or the end of the command line.
int CmdLine_GetArgValue(char *arg, char *out, int outsize)
{
    char *end = gWindowsInfo.commandLine + strlen(gWindowsInfo.commandLine);
    int i = 0;
    int quoted = 0;
    char *p = CmdLine_FindArg(gWindowsInfo.commandLine, arg);
    if (p == 0)
        return 0;
    p += strlen(arg);
    if (p < end) {
        if (*p == ' ')
            p++;
        if (*p == '"') {
            p++;
            quoted = 1;
        }
        while (p < end) {
            if (i >= outsize - 1)
                break;
            char c = *p;
            if (c == '"')
                quoted = !quoted;
            if (!quoted && (c == ' ' || c == '"'))
                break;
            out[i] = c;
            i++;
            p++;
        }
    }
    out[i] = 0;
    return 1;
}

// FUN_004b4b30 -- read `arg`'s value and parse the first run of digits in it as an integer.
int CmdLine_GetArgInt(char *arg)
{
    char buf[16];
    unsigned char *p = (unsigned char *)buf;
    if (CmdLine_GetArgValue(arg, buf, 0x10) != 0) {
        do {
            if (*p >= '0' && *p <= '9')
                break;
            p++;
        } while (p < (unsigned char *)&buf[15]);
        return atol((char *)p);
    }
    return 0;
}
