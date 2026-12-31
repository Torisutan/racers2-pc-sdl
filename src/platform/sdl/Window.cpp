// Window.cpp -- PlatformWindow.h with SDL3. Port only.
#include "PlatformInput.h"
#include "PlatformSound.h"
#include "PlatformVulkan.h"
#include "PlatformWindow.h"
#include "Icon.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#ifndef SDL_PLATFORM_WINDOWS
#include <sys/utsname.h>
#endif
#ifdef SDL_PLATFORM_WINDOWS
#include <windows.h>
#include <objbase.h>
#define SDL_MAIN_NOIMPL
#include <SDL3/SDL_main.h>      // SDL_RegisterApp
#endif

static SDL_Window   *sWindow;
static SDL_GLContext sOpenGL;

// In Windows the window has the icon of the program (src/platform/windows/racers2.rc), which SDL_RegisterApp takes.
static void SetIcon()
{
#ifndef SDL_PLATFORM_WINDOWS
    SDL_Surface *icon = SDL_CreateSurface(WINDOW_ICON_SIZE, WINDOW_ICON_SIZE, SDL_PIXELFORMAT_RGBA8888);
    if (icon == 0)
        return;
    for (int y = 0; y < WINDOW_ICON_SIZE; y++)
        SDL_memcpy((char *)icon->pixels + y * icon->pitch, WindowIcon + y * WINDOW_ICON_SIZE, (size_t)WINDOW_ICON_SIZE * sizeof(WindowIcon[0]));
    SDL_SetWindowIcon(sWindow, icon);       // where the system has none for windows, nothing happens
    SDL_DestroySurface(icon);
#endif
}

int PlatformInitialise()
{
#ifdef SDL_PLATFORM_WINDOWS
    CoInitializeEx(0, COINIT_MULTITHREADED);      // for DirectSound and DirectPlay, before SDL chooses another mode
#endif
    return 1;
}

void PlatformShutdown()
{
    PlatformStopSound();        // SDL_Quit would take the sound card from under it
    PlatformCloseWindow();
    SDL_Quit();
#ifdef SDL_PLATFORM_WINDOWS
    CoUninitialize();
#endif
}

// The mutex and the window class have the names of the original, so that the two also notice each other.
int PlatformIsOnlyCopy([[maybe_unused]] const char *id)
{
#ifdef SDL_PLATFORM_WINDOWS
    return CreateMutexA(0, FALSE, id) != 0 && GetLastError() != ERROR_ALREADY_EXISTS;
#else
    return 1;
#endif
}

int PlatformShowOtherCopy([[maybe_unused]] const char *id, [[maybe_unused]] const char *title)
{
#ifdef SDL_PLATFORM_WINDOWS
    HWND window = FindWindowA(id, title);
    if (window) {
        if (IsIconic(window))
            ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
        return 1;
    }
#endif
    return 0;
}

// Makes the window, still hidden, and what OpenGL needs; `es` = OpenGL ES 3. 0 = failed, and nothing is left of it.
static int MakeWindow(const sPlatformWindow &window, int x, int y, int width, int height, bool ownFullScreen, bool es)
{
    const bool openGL = window.drawing == DRAWING_OPENGL;
    if (openGL) {                       // the renderer has its own buffer for depth and stencil
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, es ? 0 : 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, es ? SDL_GL_CONTEXT_PROFILE_ES : SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, es ? 0 : SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);     // macOS has it only like this
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    }
    SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, window.title);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_X_NUMBER, x);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_Y_NUMBER, y);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
    SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_OPENGL_BOOLEAN, openGL);
    SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_VULKAN_BOOLEAN, window.drawing == DRAWING_VULKAN);
    SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_EXTERNAL_GRAPHICS_CONTEXT_BOOLEAN, window.drawing == DRAWING_DIRECTX);
    SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_BORDERLESS_BOOLEAN, ownFullScreen);
    SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_ALWAYS_ON_TOP_BOOLEAN, ownFullScreen);
    if (window.drawing != DRAWING_DIRECTX) {        // it fits the picture into any size. SDL gets full screen out of the way for other programs
        SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, window.fullScreen != 0);
        SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, window.fullScreen != 0);
        SDL_SetBooleanProperty(properties, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, window.fullScreen == 0);
    }
    sWindow = SDL_CreateWindowWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (sWindow == 0)
        return 0;
    if (openGL) {
        sOpenGL = SDL_GL_CreateContext(sWindow);
        if (sOpenGL == 0) {
            PlatformCloseWindow();
            return 0;
        }
    }
    return 1;
}

int PlatformOpenWindow(const sPlatformWindow &window)
{
#ifdef SDL_PLATFORM_WINDOWS
    SDL_RegisterApp(window.id, (Uint32)(CS_HREDRAW | CS_VREDRAW | (window.drawing == DRAWING_DIRECTX ? 0 : CS_OWNDC)), 0);
#endif
    SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
    if (window.background) {
        SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");
        SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    }
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 0;

    int x = window.x ? window.x : (int)SDL_WINDOWPOS_UNDEFINED;
    int y = window.y ? window.y : (int)SDL_WINDOWPOS_UNDEFINED;
    int width = window.width;
    int height = window.height;
    const bool ownFullScreen = window.fullScreen && window.drawing == DRAWING_DIRECTX;      // it changes the mode of the screen itself
    if (ownFullScreen) {
        SDL_Rect screen;
        if (!SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &screen))
            return 0;
        x = screen.x, y = screen.y, width = screen.w, height = screen.h;
    }
    if (width == 0 || height == 0) {
        int roomWidth, roomHeight;
        PlatformScreenSize(width, height, roomWidth, roomHeight);
        if (!window.fullScreen) {
            if (height > width)
                height = width * 3 / 4;
            width = width * 3 / 8 * 2;          // three quarters, in the shape of the screen
            height = height * 3 / 8 * 2;
        }
        if (width < 640 || height < 480)
            width = 640, height = 480;
    }
    // Some systems choose the kind of window by the kind of OpenGL, so a second try begins with the window.
    if ((window.onlyOpenGLES || !MakeWindow(window, x, y, width, height, ownFullScreen, false)) &&
        (window.drawing != DRAWING_OPENGL || !MakeWindow(window, x, y, width, height, ownFullScreen, true)))
        return 0;

#ifdef SDL_PLATFORM_WINDOWS
    HWND hwnd = (HWND)PlatformNativeWindow();
    if (window.background)      // before it is shown, so that it never covers anything, and once more after
        SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#endif
    SetIcon();
    SDL_ShowWindow(sWindow);
    if (window.drawing != DRAWING_DIRECTX && window.fullScreen)
        SDL_SyncWindow(sWindow);        // some systems take a while to give it the size of the screen
#ifdef SDL_PLATFORM_WINDOWS
    if (window.background)
        SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#endif
    if (!window.background)
        SDL_RaiseWindow(sWindow);
    SDL_StartTextInput(sWindow);
    return 1;
}

void PlatformCloseWindow()
{
    if (sOpenGL)
        SDL_GL_DestroyContext(sOpenGL);
    sOpenGL = 0;
    if (sWindow)
        SDL_DestroyWindow(sWindow);
    sWindow = 0;
}

void *PlatformNativeWindow()
{
    return sWindow ? SDL_GetPointerProperty(SDL_GetWindowProperties(sWindow), SDL_PROP_WINDOW_WIN32_HWND_POINTER, 0) : 0;
}

void PlatformWindowSize(int &width, int &height)
{
    if (sWindow == 0 || !SDL_GetWindowSizeInPixels(sWindow, &width, &height))
        width = height = 0;
}

int PlatformWindowHdr(float &white, float &peak)
{
    white = 203.0f;                     // what Wayland takes for white in a picture with HDR, whatever the screen makes of it (ITU-R BT.2408)
    peak = 1.0f;
    const SDL_PropertiesID properties = sWindow ? SDL_GetWindowProperties(sWindow) : 0;
    if (properties == 0 || !SDL_GetBooleanProperty(properties, SDL_PROP_WINDOW_HDR_ENABLED_BOOLEAN, false))
        return 0;
    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver == 0 || SDL_strcmp(driver, "wayland") != 0)
        white = 80.0f * SDL_GetFloatProperty(properties, SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT, white / 80.0f);
    peak = SDL_GetFloatProperty(properties, SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT, 1.0f);
    return 1;
}

void PlatformSetWindowSize(int width, int height)
{
    if (sWindow == 0)
        return;
    if (SDL_GetWindowFlags(sWindow) & SDL_WINDOW_MAXIMIZED)
        SDL_RestoreWindow(sWindow);     // it would keep its size
    SDL_SetWindowSize(sWindow, width, height);
    const int middle = (int)SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetDisplayForWindow(sWindow));
    SDL_SetWindowPosition(sWindow, middle, middle);
}

float PlatformScreenRate()
{
    const SDL_DisplayMode *const mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(sWindow));
    return mode ? mode->refresh_rate : 0.0f;
}

void PlatformScreenSize(int &width, int &height, int &roomWidth, int &roomHeight)
{
    SDL_Rect screen = {}, room = {};
    const SDL_DisplayID display = sWindow ? SDL_GetDisplayForWindow(sWindow) : SDL_GetPrimaryDisplay();
    if (!SDL_GetDisplayBounds(display, &screen))
        screen.w = 640, screen.h = 480;
    if (!SDL_GetDisplayUsableBounds(display, &room))
        room = screen;
    width = screen.w, height = screen.h;
    roomWidth = room.w, roomHeight = room.h;
}

int PlatformWindowInFront()
{
    SDL_WindowFlags flags = sWindow ? SDL_GetWindowFlags(sWindow) : 0;
    return (flags & SDL_WINDOW_INPUT_FOCUS) != 0 && (flags & SDL_WINDOW_MINIMIZED) == 0;
}

static bool sCursorOff, sCursorOffHere;

static void ApplyCursor()
{
    if (sCursorOff || sCursorOffHere)
        SDL_HideCursor();
    else
        SDL_ShowCursor();
}

void PlatformShowCursor(int show)
{
    sCursorOff = show == 0;
    ApplyCursor();
}

void PlatformHideCursorHere(int hide)
{
    sCursorOffHere = hide != 0;
    ApplyCursor();
}

static struct { float x, y, width, height; } sPicture = { 0.0f, 0.0f, 1.0f, 1.0f };

void PlatformSetPictureArea(int x, int y, int width, int height)
{
    int windowWidth, windowHeight;
    PlatformWindowSize(windowWidth, windowHeight);
    if (windowWidth <= 0 || windowHeight <= 0 || width <= 0 || height <= 0)
        return;
    sPicture.x = (float)x / (float)windowWidth;
    sPicture.y = (float)y / (float)windowHeight;
    sPicture.width = (float)width / (float)windowWidth;
    sPicture.height = (float)height / (float)windowHeight;
}

void PlatformWindowToPicture(float &x, float &y)
{
    x = (x - sPicture.x) / sPicture.width;
    y = (y - sPicture.y) / sPicture.height;
}

void (*PlatformOpenGLFunction(const char *name))()
{
    return SDL_GL_GetProcAddress(name);
}

void PlatformSetVSync(int on)
{
    SDL_GL_SetSwapInterval(on ? 1 : 0);
}

void PlatformShowPicture()
{
    SDL_GL_SwapWindow(sWindow);
}

PFN_vkGetInstanceProcAddr PlatformVulkanFunctions()
{
    return reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
}

const char *const *PlatformVulkanExtensions(unsigned int &count)
{
    count = 0;
    return SDL_Vulkan_GetInstanceExtensions(&count);
}

int PlatformVulkanSurface(VkInstance instance, VkSurfaceKHR &surface)
{
    return sWindow != 0 && SDL_Vulkan_CreateSurface(sWindow, instance, 0, &surface);
}

ePlatformEvent PlatformNextEvent(unsigned int &character)
{
    static char text[256];           // what is left of the last text event
    static const char *next = text;
    if (*next) {
        character = SDL_StepUTF8(&next, 0);
        return EVENT_CHARACTER;
    }

    SDL_Event event = {};
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            return EVENT_QUIT;
        case SDL_EVENT_TEXT_INPUT:
            SDL_strlcpy(text, event.text.text, sizeof(text));
            next = text;
            if (*next == 0)
                break;
            character = SDL_StepUTF8(&next, 0);
            return EVENT_CHARACTER;
        case SDL_EVENT_JOYSTICK_ADDED:
        case SDL_EVENT_JOYSTICK_REMOVED:
            PlatformUpdateControllers();
            break;
        case SDL_EVENT_KEY_DOWN:
            switch (event.key.key) {
            case SDLK_BACKSPACE: character = 8; return EVENT_CHARACTER;
            case SDLK_TAB: character = 9; return EVENT_CHARACTER;
            case SDLK_RETURN:
            case SDLK_KP_ENTER: character = 13; return EVENT_CHARACTER;
            case SDLK_ESCAPE: character = 27; return EVENT_CHARACTER;
            case SDLK_F10:
                if (!event.key.repeat)
                    return EVENT_PHOTO;
                break;
            }
            break;
        }
    }
    return EVENT_NONE;
}

const char *PlatformLastError()
{
    return SDL_GetError();
}

void PlatformDescribeSystem(char *text, int size)
{
    char version[200] = "";
#ifdef SDL_PLATFORM_WINDOWS
    OSVERSIONINFOW info = {};
    info.dwOSVersionInfoSize = sizeof(info);
    typedef LONG(WINAPI * tGetVersion)(OSVERSIONINFOW *);       // GetVersionEx says Windows 8 to programs without a manifest
    const HMODULE system = GetModuleHandleW(L"ntdll.dll");
    const tGetVersion get = system ? reinterpret_cast<tGetVersion>(reinterpret_cast<void *>(GetProcAddress(system, "RtlGetVersion"))) : 0;
    if (get && get(&info) == 0)
        SDL_snprintf(version, sizeof(version), "%lu.%lu.%lu", info.dwMajorVersion, info.dwMinorVersion, info.dwBuildNumber);
#else
    utsname name = {};
    if (uname(&name) == 0)
        SDL_snprintf(version, sizeof(version), "%s %s", name.release, name.machine);
#endif
    SDL_snprintf(text, (size_t)size, "%s %s, %d processors, %d MB of memory, SDL %d.%d.%d", SDL_GetPlatform(), version, SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM(),
                 SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), SDL_VERSIONNUM_MINOR(SDL_GetVersion()), SDL_VERSIONNUM_MICRO(SDL_GetVersion()));
}

void PlatformShowError(const char *title, const char *text)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text, sWindow);
}

int PlatformKeyboardLanguage(char language[3], char country[3])
{
    language[0] = country[0] = 0;
#ifdef SDL_PLATFORM_WINDOWS
    char name[KL_NAMELENGTH];                     // eight hexadecimal digits, the last four are the language
    if (!GetKeyboardLayoutNameA(name))
        return 0;
    LCID locale = MAKELCID(SDL_strtoul(name, 0, 16) & 0xffff, SORT_DEFAULT);
    char text[16];
    if (GetLocaleInfoA(locale, LOCALE_SISO639LANGNAME, text, sizeof(text)) == 3)      // with the 0 at the end
        SDL_strlcpy(language, text, 3);
    if (GetLocaleInfoA(locale, LOCALE_SISO3166CTRYNAME, text, sizeof(text)) == 3)
        SDL_strlcpy(country, text, 3);
#else
    SDL_Locale **locales = SDL_GetPreferredLocales(0);
    if (locales && locales[0]) {
        SDL_strlcpy(language, locales[0]->language, 3);
        if (locales[0]->country)
            SDL_strlcpy(country, locales[0]->country, 3);
    }
    SDL_free(locales);
#endif
    return language[0] != 0;
}
