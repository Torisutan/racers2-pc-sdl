// NoRenderer.cpp -- the renderer that draws nothing (NoRenderer.h). Port only.
#include "NoRenderer.h"
#include "RenderBackends.h"

cRenderer *GetNoRenderer()
{
    static cNoRenderer renderer;
    return &renderer;
}
