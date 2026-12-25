// WindowUtil.cpp -- PC-only Win32 window-geometry / style helpers (LR2, PC).
// Cluster 0x004b4b30-0x004b4c40, a thin platform module of GetWindowRect/GetWindowLong wrappers used by
// the windowed-mode resize logic. No PS2 oracle (PS2 has no HWND) -> descriptive LOCAL names + TODO on
// the exact class/owner. Backend base.

#include <windows.h>
#include "MathsConstants.h"
#include "WindowsInfo.h"
#include "WindowUtil.h"
#include "CmdLine.h"
#include "Application.h"
#include "Camera.h"             // g_screenSize
#include "DebugHandling.h"

HWND g_resizeTarget;   // 0x00679b80

int  Window_ScreenRectToClient(HWND hwnd, RECT *r);  // FUN_004b4e80 (defined below)
int  Window_SetWidth(HWND hwnd, int width);          // FUN_004b4c40 (defined below)
int  Window_SetHeight(HWND hwnd, int height);        // FUN_004b4cd0 (defined below)


// Called by main first. (OG 0x004b4690)
int InitialiseWindows(HINSTANCE instance, WNDPROC procedure, char *commandLine)
{
    gWindowsInfo.instance = instance;
    gWindowsInfo.windowProcedure = procedure;
    gWindowsInfo.commandLine = commandLine;
    _strlwr(gWindowsInfo.commandLine);
    return 1;
}

// Called by cPS2Renderer::Initialise once the screen size is known. (OG 0x004b46c0)
int CreateMainWindow(WNDPROC procedure)
{
    if (RegisterMainWindowClass(procedure, (UINT)GetStockObject(BLACK_BRUSH)) == 0)
        return 0;
    int x = 0;
    int y = 0;
    if (CmdLine_HasArg("/windowx"))
        x = CmdLine_GetArgInt("/windowx");
    if (CmdLine_HasArg("/windowy"))
        y = CmdLine_GetArgInt("/windowy");
    return OpenMainWindow(1, x, y, g_screenSize->w, g_screenSize->h, g_screenSize->fullScreen);
}

// The background is a brush or one of the system colours. (OG 0x004b4750)
ATOM RegisterMainWindowClass(WNDPROC procedure, UINT background)
{
    HINSTANCE instance = gWindowsInfo.instance;
    if (background <= COLOR_INFOBK)
        background++;
    WNDCLASSEX windowClass;
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = procedure;
    windowClass.cbClsExtra = 0;
    windowClass.cbWndExtra = 0;
    windowClass.hInstance = instance;
    windowClass.hIcon = LoadIcon(instance, MAKEINTRESOURCE(cApplication::GetApp()->GetMainIconHandle()));
    windowClass.hCursor = cApplication::GetApp()->IsEditor() ? 0 : LoadCursor(0, IDC_ARROW);
    windowClass.hbrBackground = (HBRUSH)background;
    windowClass.lpszMenuName = 0;
    windowClass.lpszClassName = MAIN_WINDOW_CLASS;
    windowClass.hIconSm = 0;
    return RegisterClassEx(&windowClass);
}

// Opens the main window, and in an editor the view inside it. (OG 0x004b4800)
int OpenMainWindow(int unused, int x, int y, int width, int height, int fullScreen)
{
    HWND hwnd;
    HWND view;
    if (x == 0)
        x = CW_USEDEFAULT;
    if (y == 0)
        y = CW_USEDEFAULT;
    if (width == 0)
        width = GetSystemMetrics(SM_CXSCREEN) / 4 * 3;
    if (height == 0)
        height = GetSystemMetrics(SM_CYSCREEN) / 4 * 3;
    if (fullScreen != 0) {
        hwnd = CreateWindowEx(WS_EX_TOPMOST, MAIN_WINDOW_CLASS, gWindowsInfo.title, WS_POPUP, 0, 0,
                              GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 0,
                              gWindowsInfo.instance, 0);
    } else {
        RECT rect = { 0, 0, width, height };
        AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, cApplication::GetApp()->IsEditor(), WS_EX_OVERLAPPEDWINDOW);
        hwnd = CreateWindowEx(WS_EX_OVERLAPPEDWINDOW, MAIN_WINDOW_CLASS, gWindowsInfo.title,
                              WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME, x, y, rect.right - rect.left,
                              rect.bottom - rect.top, 0, 0, gWindowsInfo.instance, 0);
    }
    if (hwnd == 0)
        return 0;
    if (cApplication::GetApp()->IsEditor()) {
        view = CreateWindowEx(0, "static", "I love this editor", WS_CHILD | WS_VISIBLE | SS_BLACKFRAME, 0, 0, width,
                              height, hwnd, (HMENU)1, gWindowsInfo.instance, 0);
        if (view == 0)
            Fatal("Could not make view window");
    } else {
        view = hwnd;
    }
    ShowWindow(hwnd, SW_HIDE);
    if (CmdLine_HasArg((char *)"/background")) {   // port: for tests while somebody works at the computer
        SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    } else {
        SetForegroundWindow(hwnd);
        SetFocus(hwnd);
        ShowWindow(hwnd, SW_SHOWNORMAL);
    }
    Window_ResizeClient(hwnd);
    gWindowsInfo.hwnd = hwnd;
    gWindowsInfo.viewHwnd = view;
    if (cApplication::GetApp()->IsEditor())
        gWindowsInfo.accelerators = LoadAccelerators(gWindowsInfo.instance,
                                                     MAKEINTRESOURCE(cApplication::GetApp()->GetMainKeyboardAccelerators()));
    return 1;
}

// FUN_004b4b80 -- window outer width.
int Window_GetWidth(HWND hwnd)
{
    RECT r;
    GetWindowRect(hwnd, &r);
    return r.right - r.left;
}

// FUN_004b4bb0 -- window outer height.
int Window_GetHeight(HWND hwnd)
{
    RECT r;
    GetWindowRect(hwnd, &r);
    return r.bottom - r.top;
}

// FUN_004b4be0 -- window left edge (screen coords).
LONG Window_GetLeft(HWND hwnd)
{
    RECT r;
    GetWindowRect(hwnd, &r);
    return r.left;
}

// FUN_004b4c00 -- window top edge (screen coords).
LONG Window_GetTop(HWND hwnd)
{
    RECT r;
    GetWindowRect(hwnd, &r);
    return r.top;
}

// FUN_004b4c20 -- fetch the window's parent handle (GWL_HWNDPARENT).
LONG Window_GetParent(HWND hwnd)
{
    return GetWindowLongA(hwnd, GWL_HWNDPARENT);
}

// FUN_004b4c30 -- fetch the window style bits (GWL_STYLE).
LONG Window_GetStyle(HWND hwnd)
{
    return GetWindowLongA(hwnd, GWL_STYLE);
}

// FUN_004b4d60 -- EnumChildWindows callback: union the client-space rects of hwnd's direct children
// into the accumulator RECT passed via lParam (min left/top, max right/bottom).
BOOL CALLBACK Window_EnumChildProc(HWND child, LPARAM lp)
{
    if (GetParent(child) == g_resizeTarget) {
        RECT r;
        GetWindowRect(child, &r);
        Window_ScreenRectToClient(GetParent(child), &r);
        RECT *acc = (RECT *)lp;
        if (r.bottom > acc->bottom)
            acc->bottom = r.bottom;
        if (r.right > acc->right)
            acc->right = r.right;
        if (r.left < acc->left)
            acc->left = r.left;
        if (r.top < acc->top)
            acc->top = r.top;
    }
    return TRUE;
}

// FUN_004b4de0 -- resize the window so its client area exactly bounds all direct child windows.
void Window_ResizeClient(HWND hwnd)
{
    RECT acc;
    acc.bottom = 0;
    acc.top = 0;
    acc.left = 0;
    acc.right = 0;
    g_resizeTarget = hwnd;
    if (EnumChildWindows(hwnd, Window_EnumChildProc, (LPARAM)&acc)) {
        DWORD style = GetWindowLongA(hwnd, GWL_STYLE);
        DWORD exStyle = GetWindowLongA(hwnd, GWL_EXSTYLE);
        BOOL hasMenu = GetMenu(hwnd) ? TRUE : FALSE;
        AdjustWindowRectEx(&acc, style, hasMenu, exStyle);
        int width = acc.right - acc.left;
        int height = acc.bottom - acc.top;
        Window_SetWidth(hwnd, width);
        Window_SetHeight(hwnd, height);
    }
}

// FUN_004b4c40 -- resize the window to a new outer width, keeping its position and height. For a child
// window the current screen rect is first mapped into the parent's client space. No-op if width matches.
int Window_SetWidth(HWND hwnd, int width)
{
    if (Window_GetWidth(hwnd) == width)
        return 0;
    RECT r;
    GetWindowRect(hwnd, &r);
    if (Window_GetStyle(hwnd) & WS_CHILD) {
        if (Window_GetParent(hwnd) != 0)
            Window_ScreenRectToClient((HWND)Window_GetParent(hwnd), &r);
    }
    MoveWindow(hwnd, r.left, r.top, width, r.bottom - r.top, TRUE);
    return 1;
}

// FUN_004b4cd0 -- resize the window to a new outer height, keeping its position and width.
int Window_SetHeight(HWND hwnd, int height)
{
    if (Window_GetHeight(hwnd) == height)
        return 0;
    RECT r;
    GetWindowRect(hwnd, &r);
    if (Window_GetStyle(hwnd) & WS_CHILD) {
        if (Window_GetParent(hwnd) != 0)
            Window_ScreenRectToClient((HWND)Window_GetParent(hwnd), &r);
    }
    MoveWindow(hwnd, r.left, r.top, r.right - r.left, height, TRUE);
    return 1;
}

// FUN_004b4e80 -- convert a screen-space RECT (both corners) into client space, in place. Returns 1.
int Window_ScreenRectToClient(HWND hwnd, RECT *r)
{
    POINT tl;
    POINT br;
    tl.x = r->left;
    tl.y = r->top;
    br.x = r->right;
    br.y = r->bottom;
    ScreenToClient(hwnd, &tl);
    ScreenToClient(hwnd, &br);
    r->bottom = br.y;
    r->right = br.x;
    r->top = tl.y;
    r->left = tl.x;
    return 1;
}
