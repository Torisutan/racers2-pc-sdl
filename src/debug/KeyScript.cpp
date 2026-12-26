// KeyScript.cpp -- see KeyScript.h. Not in the original.
//
// A line of the file is "STEP down KEY" or "STEP up KEY", in the order of the steps; KEY is a number of PlatformInput.h in hexadecimal.
// The steps count from the start of the race, those of "/menukeys" from the first step of the menu, without the races between. '#' starts a comment.
#include "KeyScript.h"
#include "Application.h"
#include "CmdLine.h"
#include "GameControl.h"
#include "NetworkPlay.h"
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
static void Stop(const char *option, const char *what, const char *where)
{
    fprintf(stderr, "%s: %s: %s\n", option, what, where);
    _Exit(4);
}

struct sKeyScript {
    const char            *option;
    std::vector<sKeyPress> presses;
    size_t                 next;

    explicit sKeyScript(const char *optionName);
    void Send(unsigned int step);       // the keys up to this step
};

sKeyScript::sKeyScript(const char *optionName) : option(optionName), next(0)
{
    char name[260];
    if (!CmdLine_HasArg(option))
        return;
    if (!CmdLine_GetArgValue(option, name, sizeof(name)))
        Stop(option, "no file given", "");
    FILE *file = fopen(name, "r");
    if (file == 0)
        Stop(option, "cannot be opened", name);
    char line[200];
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "#\r\n")] = 0;
        if (line[strspn(line, " \t")] == 0)
            continue;
        char direction[5];
        unsigned int step, key;
        if (sscanf(line, "%u %4s %x", &step, direction, &key) != 3 || (strcmp(direction, "down") != 0 && strcmp(direction, "up") != 0) ||
            key >= PLATFORM_KEYS || (!presses.empty() && step < presses.back().step))
            Stop(option, "wrong line", line);
        sKeyPress press = { step, (int)key, strcmp(direction, "down") == 0 };
        presses.push_back(press);
    }
    fclose(file);
    if (presses.empty())
        Stop(option, "no keys in", name);
}

void sKeyScript::Send(unsigned int step)
{
    for (; next < presses.size() && presses[next].step <= step; next++) {
        const sKeyPress &press = presses[next];
        const unsigned int character = press.key == 0x01 ? 27u : press.key == 0x0e ? 8u : press.key == 0x1c ? 13u : 0u;
        if (press.down && character != 0)
            cApplication::GetApp()->CharacterTyped(character);      // from a keyboard it comes before the key is read, too
        if (!PlatformSendKey(press.key, press.down))
            Stop(option, "SDL did not take a key", "");
    }
}

static sKeyScript &RaceScript()
{
    static sKeyScript script("/keys");
    return script;
}

static sKeyScript &MenuScript()
{
    static sKeyScript script("/menukeys");
    return script;
}

int KeyScript_Active()
{
    return !RaceScript().presses.empty() || !MenuScript().presses.empty() || NetworkPlay_Active();
}

void KeyScript_Step(unsigned int step)
{
    if (gTheGameManager.m_gameMode == 0) {
        static unsigned int menuStep = 0;
        MenuScript().Send(menuStep++);
        return;
    }
    const cRaceManager *race = gTheGameManager.m_raceMgr;
    if (gTheGameManager.m_gameMode == 4 && race != 0 && race->m_state != 0)     // 0: the steps start again
        RaceScript().Send(step);
}
