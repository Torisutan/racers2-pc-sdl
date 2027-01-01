// RenderBackends.cpp -- the list of renderers and the choice between them. Port only.
#include "RenderBackends.h"
#include "Application.h"
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "GameControl.h"
#include "GameMain.h"
#include "Log.h"
#include "PlatformWindow.h"
#include "PortOptions.h"
#include "Renderer.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

cRenderer   *gpRenderer = 0;     // 0x00549dfc
sScreenSize *g_screenSize = 0;   // 0x0065307c; made by the renderer

static const struct {
    const char *name;
    cRenderer *(*get)();
    const char *next;            // is tried if it does not start. 0 = none
    int always;                  // even if the player asked for this one: many cards cannot do it
} sRenderers[] = {               // the first is the default
#ifdef __APPLE__
    { "metal", GetMetalRenderer, "opengl", 0 },
    { "metalmodern", GetModernMetalRenderer, "metal", 1 },
#endif
    { "vulkan", GetVulkanRenderer, "opengl", 0 },
    { "opengl", GetOpenGLRenderer, 0, 0 },
    { "none", GetNoRenderer, 0, 0 },
    { "pathtracing", GetPathRenderer, "modern", 1 },
    { "modern", GetModernRenderer, "vulkan", 1 },
};

// What was chosen in the menu, or the default
static cRenderer *GetChosenRenderer()
{
#ifdef __APPLE__
    static const char *const modern = "metalmodern";
#else
    static const char *const modern = "modern";
#endif
    static const char *const names[] = { sRenderers[0].name, modern, "vulkan", "opengl", "metal" };         // as in ePortRenderer
    for (const auto &renderer : sRenderers)
        if (strcmp(renderer.name, names[PortOption_Get(OPTION_RENDERER)]) == 0)
            return renderer.get();
    return sRenderers[0].get();
}

int SelectRenderer()
{
    char name[32] = "opengl";       // these two only mean something there
    if (!CmdLine_HasArg("/renderer") && !CmdLine_HasArg("/opengles") && !CmdLine_HasArg("/checkopengl")) {
        gpRenderer = GetChosenRenderer();
        return 1;
    }
    if (CmdLine_HasArg("/renderer"))
        CmdLine_GetArgValue("/renderer", name, sizeof(name));
    for (const auto &renderer : sRenderers) {
        if (strcmp(name, renderer.name) == 0) {
            gpRenderer = renderer.get();
            return 1;
        }
    }
    SetStartError("This version has no renderer with the name \"%s\".", name);
    return 0;
}

int SelectNextRenderer()
{
    static int standsIn = 0;            // the player's choice has failed already
    for (const auto &failed : sRenderers) {
        if (gpRenderer != failed.get())
            continue;
        // One from the menu must not keep the player out of the game: then it is the default.
        const char *const nextName = failed.next == 0 && !CmdLine_HasArg("/renderer") && !standsIn && &failed != &sRenderers[0] ? sRenderers[0].name : failed.next;
        if (nextName == 0 || (CmdLine_HasArg("/renderer") && !failed.always && !standsIn))
            return 0;
        if (failed.always && CmdLine_HasArg("/checkvulkan"))       // a check must not go well because something else was checked
            return 0;
        for (const auto &next : sRenderers) {
            if (strcmp(next.name, nextName) != 0)
                continue;
            fprintf(stderr, "%s\n", GetStartError());
            LogError("The game tries the renderer \"%s\" instead of \"%s\".", next.name, failed.name);
            ClearStartError();          // it says nothing about the next one
            gpRenderer->ShutdownGeneric();
            PlatformCloseWindow();
            gpRenderer = next.get();
            standsIn = 1;
            return 1;
        }
    }
    return 0;
}

int ReadPictureSize(int &width, int &height)
{
    int chosenWidth, chosenHeight;
    if (!cGameManager::ReadSetting("Rendering", "Width", &chosenWidth) || !cGameManager::ReadSetting("Rendering", "Height", &chosenHeight) ||
        chosenWidth < 640 || chosenHeight < 480 || chosenWidth > 16384 || chosenHeight > 16384)
        return 0;
    width = chosenWidth;
    height = chosenHeight;
    return 1;
}

void KeepPictureSize(int width, int height, int screenWidth, int screenHeight)
{
    const bool isWhole = width == screenWidth && height == screenHeight;
    cGameManager::WriteSetting("Rendering", "Width", isWhole ? 0 : width);
    cGameManager::WriteSetting("Rendering", "Height", isWhole ? 0 : height);
}

int OpenRendererWindow(int width, int height, int fullScreen, ePlatformDrawing drawing)
{
    sPlatformWindow window = {};
    window.id = APPLICATION_ID;
    window.title = cApplication::GetApp()->GetAppName();
    if (CmdLine_HasArg("/windowx"))
        window.x = CmdLine_GetArgInt("/windowx");
    if (CmdLine_HasArg("/windowy"))
        window.y = CmdLine_GetArgInt("/windowy");
    window.width = width;
    window.height = height;
    window.fullScreen = fullScreen;
    window.background = CmdLine_HasArg("/background");      // port: for tests while somebody works at the computer
    window.drawing = drawing;
    window.onlyOpenGLES = drawing == DRAWING_OPENGL && CmdLine_HasArg("/opengles");
    static const char *const NAMES[] = { "OpenGL", "Vulkan", "Metal" };
    Log("Opening a window for %s: %d x %d%s (0 = as large as fits)%s", NAMES[drawing], width, height, fullScreen ? ", full screen" : "", window.background ? ", in the background" : "");
    if (!PlatformOpenWindow(window)) {
        Log("The window could not be opened: %s", PlatformLastError());
        SetStartError(drawing == DRAWING_OPENGL ? "No window with OpenGL 3.3 or OpenGL ES 3 could be opened."
                     : drawing == DRAWING_VULKAN ? "No window with Vulkan could be opened."
                                                 : "No window with Metal could be opened.");
        return 0;
    }
    int screenWidth, screenHeight, roomWidth, roomHeight, isWidth, isHeight;
    PlatformScreenSize(screenWidth, screenHeight, roomWidth, roomHeight);
    PlatformWindowSize(isWidth, isHeight);
    Log("The window has %d x %d pixels, the screen %d x %d", isWidth, isHeight, screenWidth, screenHeight);
    if (fullScreen)
        PlatformShowCursor(0);
    return 1;
}

static char sStartError[1000];

void SetStartError(const char *format, ...)
{
    if (sStartError[0])
        return;
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(sStartError, sizeof(sStartError), format, arguments);
    va_end(arguments);
    Log("Does not work: %s", sStartError);
}

void ClearStartError()
{
    sStartError[0] = 0;
}

const char *GetStartError()
{
    return sStartError[0] ? sStartError : "The game could not start.";
}
