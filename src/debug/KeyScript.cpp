// KeyScript.cpp -- see KeyScript.h. Not in the original.
//
// A line of the file is "STEP down KEY" or "STEP up KEY", in the order of the steps; KEY is a number of PlatformInput.h in hexadecimal.
// The steps count from the start of the race. '#' starts a comment.
#include "KeyScript.h"
#include "CmdLine.h"
#include "GameControl.h"
#include "PlatformInput.h"
#include "RaceControl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

struct sKeyPress {
    unsigned int step;
    int          key, down;
};

// A test that goes on without its keys would prove nothing.
static void Stop(const char *what, const char *where)
{
    fprintf(stderr, "/keys: %s: %s\n", what, where);
    _Exit(4);
}

static std::vector<sKeyPress> ReadScript()
{
    std::vector<sKeyPress> script;
    char name[260];
    if (!CmdLine_HasArg("/keys"))
        return script;
    if (!CmdLine_GetArgValue("/keys", name, sizeof(name)))
        Stop("no file given", "");
    FILE *file = fopen(name, "r");
    if (file == 0)
        Stop("cannot be opened", name);
    char line[200];
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "#\r\n")] = 0;
        if (line[strspn(line, " \t")] == 0)
            continue;
        char direction[5];
        unsigned int step, key;
        if (sscanf(line, "%u %4s %x", &step, direction, &key) != 3 || (strcmp(direction, "down") != 0 && strcmp(direction, "up") != 0) ||
            key >= PLATFORM_KEYS || (!script.empty() && step < script.back().step))
            Stop("wrong line", line);
        sKeyPress press = { step, (int)key, strcmp(direction, "down") == 0 };
        script.push_back(press);
    }
    fclose(file);
    if (script.empty())
        Stop("no keys in", name);
    return script;
}

static const std::vector<sKeyPress> &Script()
{
    static const std::vector<sKeyPress> script = ReadScript();
    return script;
}

int KeyScript_Active()
{
    return !Script().empty();
}

void KeyScript_Step(unsigned int step)
{
    static size_t next = 0;
    const std::vector<sKeyPress> &script = Script();
    const cRaceManager *race = gTheGameManager.m_raceMgr;
    if (next == script.size() || gTheGameManager.m_gameMode != 4 || race == 0 || race->m_state == 0)     // 0: the steps start again
        return;
    for (; next < script.size() && script[next].step <= step; next++)
        if (!PlatformSendKey(script[next].key, script[next].down))
            Stop("SDL did not take a key", "");
}
