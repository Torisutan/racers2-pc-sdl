// RenderBackends.cpp -- the list of renderers and the choice between them. Port only.
#include "RenderBackends.h"
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "Renderer.h"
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
    return 0;
}
