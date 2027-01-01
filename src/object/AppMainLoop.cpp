// AppMainLoop.cpp -- AppMainLoop(), the per-frame game tick driven by WinMain's message loop.
// PS2 twin: Object Control.cpp -> AppMainLoop() @ PS2 0x00217490 (LR2.MAP).
// PC OG: FUN_004a3aa0 (0x1f3 bytes). Confirmed against the PS2 body (timed "Total/Move All/Update
// All/Update Sound Time" profiling sections + cApplication vtable calls: DoNotProcessAppMainLoop
// slot7, IsEditor slot5, EndAppMainLoop slot10). Kept in the Object Control TU alongside cObject.
//
// NOTE: the PC decomposition factors several inlined-on-PS2 blocks into helpers (FUN_004a2dd0 begins
// the frame + returns the master object list; FUN_004a3580 refreshes it; FUN_004a34a0 runs physics).
// Names below are behavioral with the OG address noted; treat non-anchored ones as TODO. FP timestep
// values are modelled as opaque dwords (they are bit-copied via integer regs by the OG, never touched
// by an FPU op here). Backend base.

// --- profiling / timebar ---------------------------------------------------------------------------
#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "String24.h"   // 24-byte fixed name buffer (spine value type; char* ctor FUN_004a2130)
#include "TimerBars.h"   // TimeBar_Start 0x004e71c0 / TimeBar_Stop 0x004e77f0 (PS2-attested signatures)
#include "FPUControl.h"
#include "KeyScript.h"
#include "NetworkControl.h"
#include "NetworkPlay.h"
#include "Particles.h"
#include "SubFrame.h"
#include "Overlay.h"
#include "CmdLine.h"
#include "PictureAhead.h"
#include "PortOptions.h"
#include "GameControl.h"
#include "PlatformTime.h"
#include "Times.h"

float gSubFrame, gWorldSubFrame;    // port
unsigned gStepNumber;       // port
#include "StateHash.h"

// --- master object list ----------------------------------------------------------------------------
// The frame driver's calls use the owner's method names: RunPhysics=ValidatePhysicalAndCollidables
// (0x4a34a0), UpdateAll=UpdateAllObjects (0x4a36c0), EditorRefresh=InitialiseAllObjects (0x4a3580).
#include "ObjectList.h"   // cObjectList spine (Object Control.cpp)

// --- fixed-timestep loop controller (WinMain frame pacing) ----------------------------------------

#include "Application.h"   // cApplication spine vtable view (IsEditor@5/DoNotProcess@7/EndAppMainLoop@10) + GetApp()

// --- sound system ----------------------------------------------------------------------------------
#include "SoundInterface.h"   // cSoundInterface spine (UpdateSound @ slot 7; getter cSoundInterface::GetSoundSystem)

// --- pause -----------------------------------------------------------------------------------------
#include "Pause.h"   // cPauseMode spine (UpdatePauseMode; g_pauseMode @0x679f88)

// --- globals ---------------------------------------------------------------------------------------
// 0x005790d0 is cAtomPhysics::PhysicsDeltaTime (PS2-attested static member, a FLOAT). This file used
// to declare it as `extern unsigned int *(unsigned int *)&cAtomPhysics::PhysicsDeltaTime` -- an invented name AND the wrong type,
// and since the type is part of the mangling that was a SECOND symbol for the same object. The dword
// read here is a bit-copy: the tick length is passed around opaquely as a dword. Unified 2026-07-31.
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaTime @0x005790d0
#include "ObjectControl.h"

static int g_frameStarted = 1;   // 0x005499c0

// port: at most as many pictures per second as "FrameRate" in settings.ini or "/framerate" says; 0 = no limit. It waits before the
// controls are read for the picture, not after.
static int GoesByTheClock()
{
    static const int does = !CmdLine_HasArg("/fast") && !CmdLine_HasArg("/between");
    return does;
}

// Tests get the pictures of the steps themselves, except with "/pictureahead".
static bool RunsAhead()
{
    static const bool isWanted = CmdLine_HasArg("/pictureahead") != 0;
    return isWanted || (GoesByTheClock() && !cApplication::GetApp()->IsEditor() && PortOption_Get(OPTION_LESS_LAG));
}

static void WaitForNextPicture()
{
    const int frameRate = GoesByTheClock() ? PortOption_Get(OPTION_FRAME_RATE) : 0;
    if (frameRate <= 0)
        return;
    static unsigned long long next;
    PlatformSleepUntil(next);
    next += PlatformTicksPerSecond() / (unsigned int)frameRate;
    const unsigned long long now = PlatformTicks();
    if (next < now)                 // too slow, or the first one: the lost time is not made up for
        next = now;
}

void WaitBeforePicture()
{
    if (cApplication::GetApp()->DoNotProcessAppMainLoop())
        return;
    Times_Picture();
    WaitForNextPicture();
    if (GoesByTheClock()) {
        cTimed timed("Waiting before the keys");
        gpRenderer->WaitForTurn();
    }
}

// AppMainLoop()  (OG FUN_004a3aa0) -- profile the whole frame, run the fixed-timestep move/update
// loop, then sound + pause + render, and clear the frame-start flag.
void AppMainLoop()
{
    sTimeBarHandle *hTotal = TimeBar_Start(String24("Total Time"));
    if (cApplication::GetApp()->DoNotProcessAppMainLoop())
        return;
    cTimed picture("Picture");  // port

    cObjectList *list = cObjectList::GetpObjList();
    float delta = cAtomPhysics::PhysicsDeltaTime;
    if (g_frameStarted != 0 || cApplication::GetApp()->IsEditor()) {
        list->InitialiseAllObjects();
        list = cObjectList::GetpObjList();
    }

    cGameLoopTimeController &s_loopTimer = cGameLoopTimeController::GetLoopTimeController();
    FPUSetLowPrecisionMode();

    const bool runsAhead = RunsAhead();     // port
    float frameDelta;
    while (s_loopTimer.UpdateNewFrame(frameDelta)) {
        if (gTheGameManager.m_networkControl != 0 && gTheGameManager.m_networkControl->IsHeld()) {      // port: the step cannot begin yet, but the pictures go on
            frameDelta = 0.0f;
            break;
        }
        sTimeBarHandle *hMove = TimeBar_Start(String24("Move All Time"));
        KeyScript_Step(s_loopTimer.m_f4);
        NetworkPlay_Step();
        list->DoNetworkStoreRecall(s_loopTimer.m_f4);
        if (cObjectList::PhysicalAndCollidablesValid != 1)
            list->ValidatePhysicalAndCollidables();
        list->StoreOldPQ();
        gParticleManager.StoreOldPlaces();      // port
        gOverlayManager.StoreOldPlaces();       // port
        {
            cTimed timed("Step: movement");
            list->MoveAllObjects(delta);
        }
        TimeBar_Stop(hMove);

        sTimeBarHandle *hUpdate = TimeBar_Start(String24("Update All Time"));
        {
            cTimed timed("Step: objects");
            list->UpdateAllObjects(delta);
        }
        if (cApplication::GetApp()->IsEditor())
            list->InitialiseAllObjects();
        if (runsAhead)
            PictureAhead_Step(s_loopTimer.m_f4);
        StateHash_Step(s_loopTimer.m_f4);
        gStepNumber = s_loopTimer.m_f4;     // port
        Times_Step(s_loopTimer.m_f4);
        s_loopTimer.m_f4++;
        TimeBar_Stop(hUpdate);
    }

    sTimeBarHandle *hSound = TimeBar_Start(String24("Update Sound Time"));
    {
        cTimed timed("Sound");
        cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem((int)s_loopTimer.m_f4);
    }
    TimeBar_Stop(hSound);

    KeyScript_Picture();        // port
    g_pauseMode.UpdatePauseMode();
    if (cObjectList::PhysicalAndCollidablesValid != 1)
        list->ValidatePhysicalAndCollidables();
    PictureAhead_Use(runsAhead);            // port
    gSubFrame = frameDelta;
    gWorldSubFrame = runsAhead ? frameDelta - 1.0f : frameDelta;
    {
        cTimed timed("Drawing");
        list->RenderAllObjects(frameDelta);
    }
    gSubFrame = gWorldSubFrame = 0.0f;      // port: a step places objects as they are
    PictureAhead_Use(false);
    cApplication::GetApp()->EndAppMainLoop();
    g_frameStarted = 0;
    TimeBar_Stop(hTotal);
}

// ShutDownAllObjects() [inferred]  (OG 0x004a3ca0, 0x0c bytes; PC-only)
void ShutDownAllObjects()
{
    cObjectList::GetpObjList()->ShutDownAllObjects();
}
