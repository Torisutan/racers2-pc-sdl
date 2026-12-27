// CmdLine.cpp -- PC-only command-line argument parsing (LR2, PC).
#include "CmdLine.h"
// Cluster 0x004b49e0-0x004b4b30, adjacent to the WindowUtil helpers (likely the same "PC/Windows
// Specific.cpp" platform .obj; grouped by concern here). No PS2 oracle -> descriptive LOCAL names +
// TODO owner. The original kept the command line as Windows passes it, in lower case; the port puts it together again.

#include <ctype.h>
#include <string.h>
#include <stdlib.h>

static const char *gCommandLine = "";      // in lower case
static const char *sGameFolder;            // as it was written
static const char *sDataFolder;

// If `argv[i]` is the option `name`, `value` is what it is given. Returns how many arguments that takes.
static int TakePath(const char *name, int argc, char **argv, int i, const char *&value)
{
    const size_t length = strlen(name);
    if (strncmp(argv[i], name, length) != 0)
        return 0;
    if (argv[i][length] == '=') {
        value = argv[i] + length + 1;
        return 1;
    }
    if (argv[i][length] != 0)
        return 0;
    value = i + 1 < argc ? argv[i + 1] : "";
    return i + 1 < argc ? 2 : 1;
}

// Port. An argument with a space in it gets its quotes back. `argv` has to stay.
void CmdLine_Set(int argc, char **argv)
{
    size_t size = 1;
    int i;
    for (i = 1; i < argc; i++)
        size += strlen(argv[i]) + 3;
    char *out = (char *)malloc(size);
    if (out == 0)
        return;
    gCommandLine = out;
    sGameFolder = sDataFolder = 0;
    for (i = 1; i < argc; i++) {
        int taken = TakePath("--game", argc, argv, i, sGameFolder);
        if (!taken)
            taken = TakePath("--data", argc, argv, i, sDataFolder);
        if (taken) {
            i += taken - 1;
            continue;
        }
        bool quoted = argv[i][0] == 0 || strchr(argv[i], ' ') != 0;
        if (out != gCommandLine)
            *out++ = ' ';
        if (quoted)
            *out++ = '"';
        for (const char *p = argv[i]; *p; p++)
            *out++ = (char)(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p);
        if (quoted)
            *out++ = '"';
    }
    *out = 0;
}

const char *CmdLine_GetGameFolder()
{
    return sGameFolder;
}

const char *CmdLine_GetDataFolder()
{
    return sDataFolder;
}

// FUN_004b49e0 -- case-insensitive substring search: find `needle` in `haystack`, returning a pointer
// into the haystack. The original searched lower-cased copies of 256 bytes.
static const char *CmdLine_FindArg(const char *haystack, const char *needle)
{
    for (;; haystack++) {
        int i = 0;
        while (needle[i] && tolower((unsigned char)haystack[i]) == tolower((unsigned char)needle[i]))
            i++;
        if (needle[i] == 0)
            return haystack;
        if (*haystack == 0)
            return 0;
    }
}

// FUN_004b4a60 -- is `arg` present on the process command line?
int CmdLine_HasArg(const char *arg)
{
    return CmdLine_FindArg(gCommandLine, arg) != 0;
}

// FUN_004b4a80 -- read the value that follows `arg` on the command line into `out` (max outsize-1
// chars + NUL). Skips one leading space, honours a single pair of double-quotes (so a quoted value may
// contain spaces), and stops at the first unquoted space/quote or the end of the command line.
int CmdLine_GetArgValue(const char *arg, char *out, int outsize)
{
    const char *end = gCommandLine + strlen(gCommandLine);
    int i = 0;
    int quoted = 0;
    const char *p = CmdLine_FindArg(gCommandLine, arg);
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
int CmdLine_GetArgInt(const char *arg)
{
    char buf[16];
    unsigned char *p = (unsigned char *)buf;
    if (CmdLine_GetArgValue(arg, buf, 0x10) != 0) {
        // The original looked for a digit behind the end of the value too, in what was left there by chance.
        while (*p != 0 && (*p < '0' || *p > '9'))
            p++;
        return (int)atol((char *)p);
    }
    return 0;
}
