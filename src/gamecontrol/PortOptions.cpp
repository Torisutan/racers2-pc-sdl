// PortOptions.cpp -- see PortOptions.h. Not in the original.
#include "PortOptions.h"
#include "CmdLine.h"
#include "GameControl.h"
#include "Renderer.h"
#include <iterator>
#include <stdio.h>
#include <string.h>

enum eTakesEffect { AT_ONCE, WITH_RENDERER, NEXT_START };       // WITH_RENDERER: when the page is left, if the renderer can

struct sPortOption {
    const char  *section, *name;
    int          least, most, standard;
    eTakesEffect when;
    const char  *argument;              // of the command line: with a name or a number behind it, or alone
    const char  *values[4];             // the names there, from 1 on
    int          alone;                 // what it means alone
};

#ifdef __APPLE__
static const int LAST_RENDERER = PORT_RENDERER_METAL;
#else
static const int LAST_RENDERER = PORT_RENDERER_OPENGL;
#endif

static const sPortOption Options[] = {      // in the order of ePortOption
    { "Rendering", "Renderer", 0, LAST_RENDERER, 0, NEXT_START, 0, {}, 0 },         // "/renderer" knows more: RenderBackends.cpp
    { "Rendering", "Quality", 0, 4, 0, WITH_RENDERER, "/quality", { "low", "middle", "high", "highest" }, 0 },
    { "Rendering", "Upscaling", 0, 3, 0, WITH_RENDERER, "/upscale", { "quality", "balanced", "performance" }, 0 },
    { "Rendering", "FSR", 0, 1, 0, WITH_RENDERER, "/fsr", {}, 1 },
    { "Rendering", "HDR", 0, 1, 0, WITH_RENDERER, "/hdr", {}, 1 },
    { "Rendering", "MotionBlur", 0, 1, 0, WITH_RENDERER, "/motionblur", {}, 1 },
    { "Rendering", "DepthOfField", 0, 1, 0, WITH_RENDERER, "/depthoffield", {}, 1 },
    { "Rendering", "RayReflections", 0, 1, 0, WITH_RENDERER, "/rayreflections", {}, 1 },
    { "Rendering", "SurfaceDepth", 0, 2, 0, WITH_RENDERER, "/surfacedepth", { "on", "off" }, 0 },
    { "Rendering", "Traces", 0, 2, 0, WITH_RENDERER, "/traces", { "on", "off" }, 0 },
    { "Rendering", "FullScreen", 0, 1, 1, NEXT_START, "/windowed", {}, 0 },
    { "Rendering", "VSync", 0, 1, 1, WITH_RENDERER, 0, {}, 0 },
    { "Rendering", "FrameRate", 0, 1000, 0, AT_ONCE, "/framerate", {}, 0 },
    { "Rendering", "LessLag", 0, 1, 1, AT_ONCE, "/nopictureahead", {}, 0 },
    { "Game", "Restored", 0, 1, 0, NEXT_START, "/restored", {}, 1 },
    { "Game", "SmartBosses", 0, 1, 0, NEXT_START, "/smartbosses", {}, 1 },
    { "Game", "UnlockMultiplayer", 0, 1, 0, AT_ONCE, "/unlockmultiplayer", {}, 1 },
    { "Game", "CarBricks", 20, 36, 36, AT_ONCE, 0, {}, 0 },
    { "Game", "SkipIntro", 0, 1, 0, AT_ONCE, "/skipintro", {}, 1 },
};
static_assert(std::size(Options) == PORT_OPTIONS, "one line for each option");

static int s_chosen[PORT_OPTIONS], s_used[PORT_OPTIONS], s_isRead;

static int ReadArgument(const sPortOption &option, int &value)
{
    if (option.argument == 0 || !CmdLine_HasArg(option.argument))
        return 0;
    if (option.values[0] == 0) {
        value = option.most > 1 ? CmdLine_GetArgInt(option.argument) : option.alone;
        return 1;
    }
    char name[16];
    if (!CmdLine_GetArgValue(option.argument, name, (int)sizeof(name)))
        return 0;
    for (int i = 0; i < (int)std::size(option.values) && option.values[i] != 0; i++) {
        if (strcmp(name, option.values[i]) == 0) {
            value = i + 1;
            return 1;
        }
    }
    value = 0;
    if (strcmp(name, "native") != 0 && strcmp(name, "automatic") != 0)
        fprintf(stderr, "%s does not know \"%s\".\n", option.argument, name);
    return 1;
}

static void Read()
{
    if (s_isRead)
        return;
    s_isRead = 1;
    for (int i = 0; i < PORT_OPTIONS; i++) {
        const sPortOption &option = Options[i];
        int value = option.standard;
        if (!ReadArgument(option, value) && !cGameManager::ReadSetting(option.section, option.name, &value))
            value = option.standard;
        if (option.least == 0 && option.most == 1)
            value = value != 0;
        if (i == OPTION_RENDERER && value > option.most)        // 4 was DirectX 8 up to version 0.1.0-beta.8, and is Metal on macOS
            value = option.standard;
        s_chosen[i] = s_used[i] = value < option.least ? option.least : value > option.most ? option.most : value;
    }
}

int PortOption_Get(ePortOption option)
{
    Read();
    return s_used[option];
}

int PortOption_GetChosen(ePortOption option)
{
    Read();
    return s_chosen[option];
}

void PortOption_GetRange(ePortOption option, int &least, int &most)
{
    least = Options[option].least;
    most = Options[option].most;
}

bool PortOption_WaitsForStart(ePortOption option)
{
    return Options[option].when == NEXT_START || (option == OPTION_VSYNC && !gpRenderer->CanUseOption(option));
}

bool PortOption_IsOpen(ePortOption option)
{
    return Options[option].when != WITH_RENDERER || PortOption_WaitsForStart(option) || gpRenderer->CanUseOption(option);
}

// The screens of today. Another number from settings.ini or the command line goes to the next one of these.
static int NextFrameRate(int rate, int step)
{
    static const int rates[] = { 0, 30, 60, 75, 90, 120, 144, 165, 240 };
    const int count = (int)std::size(rates);
    if (step > 0) {
        for (const int next : rates)
            if (next > rate)
                return next;
        return rates[0];
    }
    for (int i = count - 1; i >= 0; i--)
        if (rates[i] < rate)
            return rates[i];
    return rates[count - 1];
}

// macOS has no Vulkan, and the modern renderer for Metal has the levels low and middle.
static bool IsThere(ePortOption option, int value)
{
    if (LAST_RENDERER != PORT_RENDERER_METAL)
        return true;
    return option == OPTION_RENDERER ? value != PORT_RENDERER_VULKAN : option != OPTION_QUALITY || value <= 2;
}

void PortOption_Change(ePortOption option, int step)
{
    if (!PortOption_IsOpen(option))
        return;
    const sPortOption &about = Options[option];
    int value = option == OPTION_FRAME_RATE ? NextFrameRate(PortOption_GetChosen(option), step) : PortOption_GetChosen(option) + step;
    for (;; value += step) {
        if (value > about.most)
            value = about.least;
        else if (value < about.least)
            value = about.most;
        if (IsThere(option, value))
            break;
    }
    s_chosen[option] = value;
    if (about.when == AT_ONCE)
        s_used[option] = value;
    cGameManager::WriteSetting(about.section, about.name, value);
}

void PortOptions_Use()
{
    Read();
    unsigned changed = 0;
    for (int i = 0; i < PORT_OPTIONS; i++) {
        if (Options[i].when != WITH_RENDERER || s_chosen[i] == s_used[i] || !gpRenderer->CanUseOption(i))
            continue;
        s_used[i] = s_chosen[i];
        changed |= 1u << i;
    }
    if (changed)
        gpRenderer->UseOptions(changed);
}
