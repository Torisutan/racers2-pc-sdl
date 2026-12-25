// main.cpp -- the Windows entry point, its window procedure and the program's Windows data (PS2 twin: main.cpp).
// Its .obj is 0x004c2fc0..0x004c343f: opened by its start-up code, closed by that of Fonts.cpp, and it holds main
// (0x004c3040, LR2.MAP main.cpp).
#define _WIN32_DCOM             // CoInitializeEx
#include <float.h>
#include "WindowsInfo.h"
#include <mmsystem.h>
#include "MathsConstants.h"
#include "Application.h"
#include "Camera.h"             // g_screenSize
#include "InitEngine.h"
#include "SoundInterface.h"
#include "MemorySystem.h"
#include "CmdLine.h"
#include "CrashLog.h"
#include "WindowUtil.h"
#include "Screenshot.h"
#include "ObjectControl.h"

sWindowsInfo gWindowsInfo;   // 0x0067a4a0

// OG 0x004c3020 [inferred]
int ShutdownGame()
{
    gWindowsInfo.running = 0;
    ShutDownEngine();
    return 0;
}

LONG WINAPI ExceptionFilter(EXCEPTION_POINTERS *info);
LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

// The program's entry point; PS2 main.cpp's main. A second copy only brings the window of the first one to the
// front. F10 saves a photo of the screen. (OG 0x004c3040)
// The physics must round every step to float, as the original did and as 64-bit builds do. A 32-bit compiler still uses the FPU
// for some functions that return a float, whatever its options, and does not round there. So the FPU has to, as in the original
// (there Direct3D 8 set it). Set again in the main loop, because drivers change it.
static void RoundToFloat()
{
#ifdef _M_IX86
    unsigned now;
    __control87_2(_PC_24, _MCW_PC, &now, 0);
#endif
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance, LPSTR commandLine, int show)
{
    if (CreateMutex(0, 0, MAIN_WINDOW_CLASS) != 0 && (GetLastError() != ERROR_ALREADY_EXISTS || strstr(commandLine, "/multi") != 0)) {
        SetUnhandledExceptionFilter(ExceptionFilter);
        CoInitializeEx(0, 0);
        RoundToFloat();
        cMemorySystem::GetMemorySys();
        if (cMemorySystem::MemorySystemOK == 0)
            return 0;
        cApplication::GetApp()->PerformPreEngineInit();
        if (InitialiseWindows(instance, WindowProcedure, commandLine) == 0)
            return 0;
        if (CmdLine_HasArg("/backlevel"))
            SetCurrentDirectory("..\\");
        if (InitialiseEngine() == 0)
            return 0;
        cApplication::GetApp()->PerformPostEngineInit();
        cSoundInterface::GetSoundSystem(1);
        if (CmdLine_HasArg("/highqualitysound") == 0 || CmdLine_HasArg("/lowqualitysound") == 0) {
            if (CmdLine_HasArg("/highqualitysound"))
                cSoundInterface::GetSoundSystem(1)->SetQuality((cSoundInterface::SoundQuality)2);
            else if (CmdLine_HasArg("/lowqualitysound"))
                cSoundInterface::GetSoundSystem(1)->SetQuality((cSoundInterface::SoundQuality)0);
        }

        MSG message;
        GetAsyncKeyState(VK_F10);
        PeekMessage(&message, 0, 0, 0, PM_NOREMOVE);
        gWindowsInfo.running = 1;
        while (message.message != WM_QUIT) {
            RoundToFloat();
            int received;
            if (cApplication::GetApp()->DoNotWaitForWindowsMessages())
                received = PeekMessage(&message, 0, 0, 0, PM_REMOVE);
            else
                received = GetMessage(&message, 0, 0, 0);
            if (received) {
                if (cApplication::GetApp()->MessageIsNotASpecialCase(&message)) {
                    TranslateMessage(&message);
                    DispatchMessage(&message);
                }
            }
            if (!received || cApplication::GetApp()->ForceMainLoop()) {
                if (gWindowsInfo.running) {
                    if (GetAsyncKeyState(VK_F10) & 1)
                        SaveScreenshot();
                    AppMainLoop();
                }
            }
            if (gWindowsInfo.exitRequested == 1) {
                ShutdownGame();
                DestroyWindow(gWindowsInfo.hwnd);
                gWindowsInfo.exitRequested = 0;
            }
        }
        CoUninitialize();
        return message.wParam;
    }

    HWND window = FindWindow(MAIN_WINDOW_CLASS, cApplication::GetApp()->GetAppName());
    if (window) {
        if (IsIconic(window))
            ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
    }
    return 0;
}

// Ends the program without the system's error box. (OG 0x004c32b0) [inferred]
LONG WINAPI ExceptionFilter(EXCEPTION_POINTERS *info)
{
    WriteCrashLog(info);
    return EXCEPTION_EXECUTE_HANDLER;
}

// The window keeps the size of the screen mode. (OG 0x004c33b0) [inferred]
int OnGetMinMaxInfo(HWND hwnd, MINMAXINFO *info)
{
    info->ptMinTrackSize.x = g_screenSize->w;
    info->ptMinTrackSize.y = g_screenSize->h;
    info->ptMaxTrackSize.x = g_screenSize->w;
    info->ptMaxTrackSize.y = g_screenSize->h;
    return 0;
}

// The CD player reports the end of a track. (OG 0x004c33f0) [inferred]
void OnMciNotify(WPARAM result, LPARAM device)
{
    switch (result) {
    case MCI_NOTIFY_SUCCESSFUL:
        cSoundInterface::GetSoundSystem(1)->CdPlayTrack(-1);
        break;
    case MCI_NOTIFY_SUPERSEDED:
    case MCI_NOTIFY_ABORTED:
    case MCI_NOTIFY_FAILURE:
        return;
    }
}

// OG 0x004c32c0 [inferred]
LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    int result = cApplication::GetApp()->WindowProcessor((unsigned int)hwnd, message, wParam, lParam);
    if (result == 0)
        return result;
    switch (message) {
    case WM_GETMINMAXINFO:
        OnGetMinMaxInfo(hwnd, (MINMAXINFO *)lParam);
        return 0;
    case WM_CLOSE:
        ShutdownGame();
        DestroyWindow(gWindowsInfo.hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_SYSCOMMAND:
        if (wParam == SC_SCREENSAVE || wParam == SC_MONITORPOWER)
            return 0;
        break;
    case MM_MCINOTIFY:
        OnMciNotify(wParam, lParam);
        return 0;
    case WM_POWERBROADCAST:
        return BROADCAST_QUERY_DENY;
    }
    return DefWindowProc(hwnd, message, wParam, lParam);
}
