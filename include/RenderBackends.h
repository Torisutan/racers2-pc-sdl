#ifndef LR2_RENDERBACKENDS_H
#define LR2_RENDERBACKENDS_H

// The renderers of this build. The game only knows cRenderer (Renderer.h). Another one needs a class of its own, usually on top of
// cBasicRenderer (BasicRenderer.h), and a line in RenderBackends.cpp.
#include "PlatformWindow.h"

struct cRenderer;

cRenderer *GetNoRenderer();         // draws nothing and opens no window (NoRenderer.cpp)
cRenderer *GetOpenGLRenderer();     // OpenGL 3.3 (OpenGLRenderer.cpp)
cRenderer *GetVulkanRenderer();     // Vulkan 1.1 (VulkanRenderer.cpp)
cRenderer *GetMetalRenderer();      // Metal, only on macOS (MetalRenderer.mm)
cRenderer *GetModernMetalRenderer();        // the same with the look of the modern one. Being built
cRenderer *GetPathRenderer();       // the same, but the picture comes from followed rays. Being built
cRenderer *GetModernRenderer();     // Vulkan 1.3, does not look like the original (ModernRenderer.cpp)

// Sets gpRenderer to the one the command line names ("/renderer none"), else to the first of the list. 0 = there is none with that name.
int SelectRenderer();
// gpRenderer could not start: ends it and takes the one that stands in for it, if the player did not ask for this one. The modern one has one all the same. 0 = there is none.
int SelectNextRenderer();

// For the renderers: opens the game's window as the command line wants it ("/windowx", "/windowy", "/background"). 0 = failed.
// The size of the full screen picture chosen in the menu, in settings.ini. 0 = none, so that of the screen, which KeepPictureSize writes as 0.
int ReadPictureSize(int &width, int &height);
void KeepPictureSize(int width, int height, int screenWidth, int screenHeight);
int OpenRendererWindow(int width, int height, int fullScreen, ePlatformDrawing drawing);

// Why the game cannot start, for a message to the player: the first reason given stays. Takes what printf takes.
#ifdef __GNUC__
[[gnu::format(printf, 1, 2)]]        // the compiler checks the arguments
#endif
void        SetStartError(const char *format, ...);
const char *GetStartError();
void        ClearStartError();

#endif // LR2_RENDERBACKENDS_H
