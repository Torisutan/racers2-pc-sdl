// main.cpp -- the start of the program and its main loop (PS2 twin: main.cpp). Its .obj is 0x004c2fc0..0x004c343f: opened by its
// start-up code, closed by that of Fonts.cpp, and it holds main (0x004c3040, LR2.MAP main.cpp).
// In the port the window, its messages and the entry point are behind PlatformWindow.h.
#include <stdio.h>
#include <string.h>
#include "MathsConstants.h"
#include "GameControl.h"
#include "GameFiles.h"
#include "GameMain.h"
#include "Application.h"
#include "InitEngine.h"
#include "SoundInterface.h"
#include "MemorySystem.h"
#include "CmdLine.h"
#include "CrashLog.h"
#include "RenderBackends.h"
#include "Screenshot.h"
#include "PS2Network.h"
#include "ObjectControl.h"
#include "PlatformFile.h"
#include "PlatformWindow.h"

int gExitRequested;

// Hands typed text to the application and tells whether the game goes on.
static int HandleEvents()
{
    unsigned int character;
    for (;;) {
        switch (PlatformNextEvent(character)) {
        case EVENT_NONE:
            return gExitRequested == 0;
        case EVENT_QUIT:
            gExitRequested = 1;         // it may come while the network holds the game in the middle of a step
            return 0;
        case EVENT_CHARACTER:
            cApplication::GetApp()->CharacterTyped(character);
            break;
        case EVENT_PHOTO:
            SaveScreenshot();
            break;
        }
    }
}

// Port: the original ended without a word.
static int ShowStartError()
{
    fprintf(stderr, "%s\n", GetStartError());
    if (!CmdLine_HasArg("/background"))         // a test, nobody would close the message
        PlatformShowError("LEGO Racers 2", GetStartError());
    return 1;
}

// Everything the program writes for the user goes into the folder after "--data", or into that of RecompLauncher if it starts the program. Without
// them it goes to the documents, as in the original.
static int UseDataFolder()
{
    const char *folder = CmdLine_GetDataFolder();
    if (folder == 0) {
        folder = PlatformEnvironment("RECOMPLAUNCHER_DATA");
        if (folder == 0 || *folder == 0)
            return 1;
    }
    if (PlatformSetDataFolder(folder))
        return 1;
    SetStartError(*folder ? "The folder %s for saved games and settings cannot be used." : "A folder has to follow --data.%s", folder);
    return 0;
}

// PS2 main.cpp's main. A second copy only brings the window of the first one to the front. F10 saves a photo of the
// screen. (OG 0x004c3040)
int GameMain(int argc, char **argv)
{
    CmdLine_Set(argc, argv);
    // Port: a copy with "/multi" does not count as the first one either, else a test in the background keeps the player out.
    if (!CmdLine_HasArg("/multi") && !PlatformIsOnlyCopy(APPLICATION_ID)) {
        if (PlatformShowOtherCopy(APPLICATION_ID, cApplication::GetApp()->GetAppName()))
            return 0;
        SetStartError("The game is already running, but it has no window yet.\nIf none appears, end it in the task manager and start it again.");
        return ShowStartError();
    }
    if (!UseDataFolder())
        return ShowStartError();
    InstallCrashLog();
    if (!SelectRenderer())
        return ShowStartError();
    if (!PlatformInitialise())
        return 0;
    cMemorySystem::GetMemorySys();
    if (cMemorySystem::MemorySystemOK == 0)
        return 0;
    cApplication::GetApp()->PerformPreEngineInit();
    if (const char *folder = CmdLine_GetGameFolder()) {
        if (!PlatformUseFolder(folder)) {
            SetStartError(*folder ? "There is no folder %s" : "A folder has to follow --game.%s", folder);
            return ShowStartError();
        }
    } else if (!CmdLine_HasArg("/backlevel")) {
        LookForGameFiles();
    }
    if (CmdLine_HasArg("/backlevel"))
        PlatformParentFolder();
    if (!CheckGameFiles())
        return ShowStartError();
    cApplication::GetApp()->LoadConfigFile();       // port: not before main, since it also loads the list of the game's files
    if (InitialiseEngine() == 0) {
        PlatformCloseWindow();          // it may cover the screen
        return ShowStartError();
    }
    cApplication::GetApp()->PerformPostEngineInit();
    cSoundInterface::GetSoundSystem(1);
    int high = CmdLine_HasArg("/highqualitysound");
    int low = CmdLine_HasArg("/lowqualitysound");
    if (high && !low)
        cSoundInterface::GetSoundSystem(1)->SetQuality(cSoundInterface::SOUND_QUALITY_3D);
    else if (low && !high)
        cSoundInterface::GetSoundSystem(1)->SetQuality(cSoundInterface::SOUND_QUALITY_BASIC);

    gpNetworkManager->SetHeldCallback(HandleEvents);
    while (HandleEvents())
        AppMainLoop();
    gTheGameManager.LeaveWorld();
    ShutDownEngine();
    PlatformShutdown();
    return 0;
}
