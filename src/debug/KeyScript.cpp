// KeyScript.cpp -- see KeyScript.h. Not in the original.
//
// A line of the file is "STEP down KEY" or "STEP up KEY", in the order of the steps; KEY is a number of PlatformInput.h in hexadecimal.
// "STEP mouse X Y" moves the mouse to a place in the window (0 to 1), "STEP press B" and "STEP release B" are its buttons (0 is the left one).
// The steps count from the start of the race, those of "/menukeys" from the first step of the menu, without the races between, and those of
// "/pausekeys" are the pictures in the pause menu, where there are no steps, and in the menu after a race. '#' starts a comment.
#include "KeyScript.h"
#include "Application.h"
#include "CmdLine.h"
#include "GameControl.h"
#include "NetworkPlay.h"
#include "PlatformInput.h"
#include "Pause.h"
#include "RaceControl.h"
#include "Secondaries.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

struct sKeyPress {
    unsigned int step;
    int          key, down;
    enum { KEY, BUTTON, MOVE } kind;
    float        x, y;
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
        float x, y;
        int used = 0;
        if (sscanf(line, "%u mouse %f %f %n", &step, &x, &y, &used) == 3 && line[used] == 0 && (presses.empty() || step >= presses.back().step)) {
            presses.push_back({ step, 0, 0, sKeyPress::MOVE, x, y });
            continue;
        }
        char action[8];
        if (sscanf(line, "%u %7s %u %n", &step, action, &key, &used) == 3 && line[used] == 0 && key < 3 && (presses.empty() || step >= presses.back().step) &&
            (strcmp(action, "press") == 0 || strcmp(action, "release") == 0)) {
            presses.push_back({ step, (int)key, strcmp(action, "press") == 0, sKeyPress::BUTTON, 0.0f, 0.0f });
            continue;
        }
        if (sscanf(line, "%u %4s %x", &step, direction, &key) != 3 || (strcmp(direction, "down") != 0 && strcmp(direction, "up") != 0) ||
            key >= PLATFORM_KEYS || (!presses.empty() && step < presses.back().step))
            Stop(option, "wrong line", line);
        presses.push_back({ step, (int)key, strcmp(direction, "down") == 0, sKeyPress::KEY, 0.0f, 0.0f });
    }
    fclose(file);
    if (presses.empty())
        Stop(option, "no keys in", name);
}

void sKeyScript::Send(unsigned int step)
{
    for (; next < presses.size() && presses[next].step <= step; next++) {
        const sKeyPress &press = presses[next];
        if (press.kind != sKeyPress::KEY) {
            if (!(press.kind == sKeyPress::MOVE ? PlatformSendMouse(press.x, press.y) : PlatformSendMouseButton(press.key, press.down)))
                Stop(option, "SDL did not take the mouse", "");
            continue;
        }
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

static sKeyScript &PauseScript()
{
    static sKeyScript script("/pausekeys");
    return script;
}

int KeyScript_Active()
{
    return !RaceScript().presses.empty() || !MenuScript().presses.empty() || !PauseScript().presses.empty() || NetworkPlay_Active();
}

void KeyScript_Step(unsigned int step)
{
    if (gTheGameManager.m_gameMode == 0) {
        static unsigned int menuStep = 0;
        MenuScript().Send(menuStep++);
        return;
    }
    const cRaceManager *race = gTheGameManager.m_raceMgr;
    if (gTheGameManager.m_gameMode == 4 && race != 0 && race->m_state != 0 && race->m_state != 10)     // the steps start again, 10: after the others have loaded the level
        RaceScript().Send(step);
    if (gTheGameManager.m_gameMode == 5 || gTheGameManager.m_gameMode == 6) {       // a battle or a bonus game, from its first step on
        static unsigned int gameStep = 0;
        RaceScript().Send(gameStep++);
    }
}

void KeyScript_Picture()
{
    const cSecondaryManager *menus = gTheGameManager.m_secondaryMgr;
    if (!g_pauseMode.m_active && (menus == 0 || menus->m_state != 2 || menus->m_frontEndLoaded))
        return;
    static unsigned int picture = 0;
    PauseScript().Send(picture++);
}
