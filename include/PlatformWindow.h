#ifndef LR2_PLATFORMWINDOW_H
#define LR2_PLATFORMWINDOW_H

// The program's one window, the main loop's events and what else the system shows. Port only; implemented in
// src/platform/sdl/Window.cpp. Texts are UTF-8. Only for the main thread.

int  PlatformInitialise();      // before everything else here; 0 = failed
void PlatformShutdown();

// `id` names the program among those that run on the computer. Where a system cannot tell, it is always the only copy.
int  PlatformIsOnlyCopy(const char *id);
int  PlatformShowOtherCopy(const char *id, const char *title);      // brings its window to the front; 0 = it has none

enum ePlatformDrawing {
    DRAWING_DIRECTX,      // DirectX 8, which also changes the mode of the screen itself
    DRAWING_OPENGL,       // OpenGL 3.3 on this thread, or OpenGL ES 3 where there is no 3.3; the functions below are for this
    DRAWING_VULKAN        // see PlatformVulkan.h
};

struct sPlatformWindow {
    const char *id;
    const char *title;
    int x, y;             // 0 = wherever the system likes
    int width, height;    // of the picture, in pixels; 0 = not with DirectX: the size of the screen, or for a window a good part of it
    int fullScreen;       // covers the screen
    int background;       // opens behind the other windows and does not take the focus
    ePlatformDrawing drawing;       // what draws in it
    int onlyOpenGLES;     // not OpenGL 3.3, for tests
};
int   PlatformOpenWindow(const sPlatformWindow &window);
void  PlatformCloseWindow();
void *PlatformNativeWindow();                             // the HWND, for DirectX; 0 without a window or on other systems
void  PlatformWindowSize(int &width, int &height);        // of the picture, in pixels
// 1 = the screen shows more than white now (HDR). `white`: how bright white is for the system, in candela per square metre; `peak`: the most, as a multiple of it
int   PlatformWindowHdr(float &white, float &peak);
void  PlatformSetWindowSize(int width, int height);       // not in full screen, not with DirectX. In the middle of the screen
float PlatformScreenRate();     // pictures in a second where the window is, 0 = not known
void  PlatformScreenSize(int &width, int &height, int &roomWidth, int &roomHeight);      // where the window is, and the most a window can have
int   PlatformWindowInFront();                            // has the focus and is not minimised
void  PlatformShowCursor(int show);
void  PlatformHideCursorHere(int hide);                 // over the window of the game, as it draws a pointer of its own
// The part of the window that the picture fills, in pixels from the top left. Until it is called: all of it.
void  PlatformSetPictureArea(int x, int y, int width, int height);
void  PlatformWindowToPicture(float &x, float &y);      // a place in the window as in sPlatformMouse becomes one in the picture; outside: below 0, above 1

void (*PlatformOpenGLFunction(const char *name))();       // 0 = there is none
void  PlatformSetVSync(int on);                           // PlatformShowPicture waits for the screen
void  PlatformShowPicture();                              // what OpenGL has drawn in the window

enum ePlatformEvent {
    EVENT_NONE,           // no more for now
    EVENT_QUIT,           // the window or the program is to be closed
    EVENT_CHARACTER,      // typed text, also 8 (backspace), 9 (tab), 13 (enter) and 27 (escape)
    EVENT_PHOTO           // F10
};
ePlatformEvent PlatformNextEvent(unsigned int &character);

const char *PlatformLastError();                     // why something here has failed, in the words of the system, for the log
void PlatformDescribeSystem(char *text, int size);   // its name and version, the processor and the memory
void PlatformShowError(const char *title, const char *text);      // waits until it is closed

// The language the keyboard is made for, "de" and "DE"; the country may be empty. 0 if it is not known.
int  PlatformKeyboardLanguage(char language[3], char country[3]);

#endif // LR2_PLATFORMWINDOW_H
