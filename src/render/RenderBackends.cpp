// RenderBackends.cpp -- the list of renderers and the choice between them. Port only.
#include "RenderBackends.h"
#include "Application.h"
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "GameMain.h"
#include "PlatformWindow.h"
#include "Renderer.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

cRenderer   *gpRenderer = 0;     // 0x00549dfc
sScreenSize *g_screenSize = 0;   // 0x0065307c; made by the renderer

static const struct {
    const char *name;
    cRenderer *(*get)();
} sRenderers[] = {               // the first is the default
#ifdef LR2_DIRECTX
    { "directx8", GetDirectX8Renderer },
#endif
    { "opengl", GetOpenGLRenderer },
    { "none", GetNoRenderer },
};

int SelectRenderer()
{
    if (!CmdLine_HasArg("/renderer")) {
#ifdef LR2_DIRECTX
        gpRenderer = sRenderers[0].get();
        return 1;
#else
        SetStartError("This version of the game cannot draw yet.\nOnly the 32-bit version for Windows (racers2.exe) has a picture.");
        return 0;
#endif
    }
    char name[32] = "";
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

int OpenRendererWindow(int width, int height, int fullScreen, int openGL)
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
    window.openGL = openGL;
    if (!PlatformOpenWindow(window)) {
        SetStartError(openGL ? "No window with OpenGL 3.3 could be opened." : "The window could not be opened.");
        return 0;
    }
    if (fullScreen)
        PlatformShowCursor(0);
    return 1;
}

static char sStartError[300];

void SetStartError(const char *format, ...)
{
    if (sStartError[0])
        return;
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(sStartError, sizeof(sStartError), format, arguments);
    va_end(arguments);
}

const char *GetStartError()
{
    return sStartError[0] ? sStartError : "The game could not start.";
}
