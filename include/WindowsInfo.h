// main.cpp -- the Windows data of the program: one object, 0x0067a4a0, set up by the start-up code 0x004c2ff0.
// All names [inferred].
#ifndef LR2_WINDOWSINFO_H
#define LR2_WINDOWSINFO_H

#include <windows.h>

struct sWindowsInfo {
    HWND      hwnd;                // +0x00  the main window
    HWND      viewHwnd;            // +0x04  the window Direct3D draws in: the main one, except in an editor
    HINSTANCE instance;            // +0x08
    char      title[0x40];         // +0x0c  filled by cPS2Renderer::Initialise with the application's name
    WNDPROC   windowProcedure;     // +0x4c
    char     *commandLine;         // +0x50  in lower case
    HACCEL    accelerators;        // +0x54  loaded for an editor only
    int       f58;                 // +0x58  1 at the start; no reader found
    int       running;             // +0x5c  cleared by ShutdownGame
    int       exitRequested;       // +0x60  cSecondaryManager::RequestExitGame sets it, the message loop reads it

    sWindowsInfo() : hwnd(0), instance(0), f58(1), running(1), exitRequested(0) { title[0] = 0; }
};

extern sWindowsInfo gWindowsInfo;   // 0x0067a4a0

#endif // LR2_WINDOWSINFO_H
