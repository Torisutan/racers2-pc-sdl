// RenderBackends.cpp -- the list of renderers and the choice between them. Port only.
#include "RenderBackends.h"
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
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
    { "none", GetNoRenderer },
};

int SelectRenderer()
{
    if (!CmdLine_HasArg("/renderer")) {
        if (sRenderers[0].get == GetNoRenderer) {       // it would run without a window until somebody finds it in the task manager
            SetStartError("This version of the game cannot draw yet.\nOnly the 32-bit version for Windows (racers2.exe) has a picture.");
            return 0;
        }
        gpRenderer = sRenderers[0].get();
        return 1;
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
