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
#include "Log.h"
#include "PlatformTime.h"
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
    Log("The game ends without having started.");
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

static void LogCommandLine(int argc, char **argv)
{
    char text[900] = "";
    for (int i = 1; i < argc; i++) {
        const size_t used = strlen(text);
        snprintf(text + used, sizeof(text) - used, " %s", argv[i]);
    }
    Log("Options:%s", *text ? text : " none");
}

static void LogFolder()
{
    char folder[1024];
    if (PlatformCurrentFolder(folder, sizeof(folder)))
        Log("The files of the game are in %s", folder);
}

// One picture is done. The first ones say that it runs, and a line each minute until when.
static void CountPicture()
{
    static unsigned int number, last;
    number++;
    const unsigned int now = PlatformMilliseconds();
    if (number == 1 || number == 100 || now - last >= 60000) {
        Log("%u pictures so far", number);
        last = now;
    }
}

// "/crash": whether the log of a crash works can only be seen with one.
static void Crash()
{
    int *volatile nowhere = 0;
    *nowhere = 1;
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
    OpenLog();
    LogCommandLine(argc, argv);
    InstallCrashLog();
    if (!SelectRenderer())
        return ShowStartError();
    if (!PlatformInitialise()) {
        Log("The system could not be made ready.");
        return 0;
    }
    cMemorySystem::GetMemorySys();
    if (cMemorySystem::MemorySystemOK == 0) {
        Log("There is no memory for the game.");
        return 0;
    }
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
    LogFolder();
    cGameManager::CreateSettings();
    cApplication::GetApp()->LoadConfigFile();       // port: not before main, since it also loads the list of the game's files
    if (InitialiseEngine() == 0) {
        PlatformCloseWindow();          // it may cover the screen
        return ShowStartError();
    }
    Log("Graphics and controls are ready.");
    cApplication::GetApp()->PerformPostEngineInit();
    cSoundInterface::GetSoundSystem(1);
    int high = CmdLine_HasArg("/highqualitysound");
    int low = CmdLine_HasArg("/lowqualitysound");
    if (high && !low)
        cSoundInterface::GetSoundSystem(1)->SetQuality(cSoundInterface::SOUND_QUALITY_3D);
    else if (low && !high)
        cSoundInterface::GetSoundSystem(1)->SetQuality(cSoundInterface::SOUND_QUALITY_BASIC);

    gpNetworkManager->SetHeldCallback(HandleEvents);
    Log("The game begins.");
    for (;;) {
        WaitBeforePicture();
        if (!HandleEvents())
            break;
        AppMainLoop();
        CountPicture();
        if (CmdLine_HasArg("/crash"))
            Crash();
    }
    Log("The game ends.");
    gTheGameManager.LeaveWorld();
    ShutDownEngine();
    PlatformShutdown();
    Log("Everything is closed.");
    return 0;
}
