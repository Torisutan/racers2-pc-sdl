#ifndef LR2_RENDERBACKENDS_H
#define LR2_RENDERBACKENDS_H

// The renderers of this build. The game only knows cRenderer (Renderer.h). Another one needs a class of its own, usually on top of
// cBasicRenderer (BasicRenderer.h), and a line in RenderBackends.cpp.
struct cRenderer;

cRenderer *GetNoRenderer();         // draws nothing and opens no window (NoRenderer.cpp)
#ifdef LR2_DIRECTX
cRenderer *GetDirectX8Renderer();   // PCRendererSetup.cpp
#endif

// Sets gpRenderer to the one the command line names ("/renderer none"), else to the first of the list. 0 = there is none of that name.
int SelectRenderer();

#endif // LR2_RENDERBACKENDS_H
