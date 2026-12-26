// Demo Mode.cpp - cDemoManager (PC reconstruction). See include/DemoMode.h. Backend base.

#include "DemoMode.h"
#include "MenuCtor.h"
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "InitCObject.h"
#include "CmdLine.h"
#include "Timing.h"   // gpTimer (the first demo is picked by the clock)
#include "NetworkControl.h"
#include "NetworkManager.h"

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float gDemoTimerReset = 45.0f;   // 0x0052f4bc

// The object record of the demo manager.
static sInitCObject init(10, String24("NoName"), String24(""));   // 0x00554280

// The attract-mode demo playlist. ORACLE-NAMED: LR2.MAP `Demos (object,global) found in Demo Mode.cpp`,
// `.data` 0x28 = 40 bytes = 5 records of 2 dwords -- which is what StartDemoRace's rolling counter @+0x5c
// walks mod 5. The VALUE is read out of the PC image at 0x0053e390 and the table has no WRITE xref, so
// these are real initialisers: {0,1} {1,1} {2,1} {3,1} {4,1}. StartDemoRace copies the pair into the
// session at +0xc/+0x10, so the playlist steps the first dword 0..4 and holds the second at 1.
sDemoEntry Demos[5] = { { 0, 1 }, { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 } };   // 0x0053e390

// cDemoManager::cDemoManager()  (OG 0x00406ab0, 0x4a bytes; PS2 0x00350e10) -- asleep, no caption, and the
// playlist starts at a clock-picked demo.
cDemoManager::cDemoManager()
    : cObject(9, &init, 0), m_state(0), m_caption(0)
{
    m_demoIndex = (int)gpTimer()->GetTimeInMilliSeconds() % 5;
}

// cDemoManager::StateMenu(float)  (OG 0x00406cd0, 8 bytes; PS2 0x00351190) -- the menu-phase state handler
// is a stub that always returns 1 ("stay in this state / keep the demo alive").
int cDemoManager::StateMenu(float /*dt*/)
{
    return 1;
}

// cDemoManager::StateActive(float)  (OG 0x00406bb0, 0x117 bytes; PS2 StateActive__12cDemoManagerFf
// 0x00351010) -- the demo-playback state handler. Outside game mode 4 it bails with 0 ("leave this
// state"). Otherwise it keeps the on-screen demo caption @+0x64 in sync with the race state (+0x58 == 3):
// create the caption the first time the race reaches that state, and hide it again if the race leaves
// that state while a caption exists. Returns 1 to stay in the state. Body-confirmed 1:1 vs PS2 0x351010,
// field for field on the 13-dword props block.
int cDemoManager::StateActive(float /*dt*/)
{
    if (gTheGameManager.m_gameMode != 4)
        return 0;

    int racing = (gTheGameManager.m_raceMgr->m_state == 3);
    cTextString *caption = m_caption;

    if (caption == 0 && racing) {
        sTextStringProps props;
        props.layer = 9;
        props.position = sPoint(0.5f, 0.8f);
        props.scale = 0.5f;
        props.font = gTheGameManager.m_fontMgr->m_fonts[1];

        caption = gOverlayManager.GetTextString(props, -1);
        caption->SetScreenHold(SCREEN_HOLD_MIDDLE);
        m_caption = caption;
        caption->SetText(0x2b, 9, 0.0f);
        (m_caption)->SetVisibility(1);
    } else if (m_caption != 0 && !racing) {
        m_caption->SetVisibility(0);
    }
    return 1;
}

// cDemoManager::ResetTimer()  (OG 0x00406dc0, 9 bytes; PS2 0x003512f0) -- reload the idle-countdown timer
// @+0x60 from the 45.0f global. A plain float copy -> MSVC emits an integer mov of the bit pattern.
void cDemoManager::ResetTimer()
{
    m_timer = gDemoTimerReset;
}

// cDemoManager::StartTimer()  (OG 0x00406d90; PS2 0x003512a0) -- arm the idle countdown: timer @+0x60 =
// 45.0f, state @+0x58 = 1, and if a countdown text @+0x64 is live, Free it and clear the slot.
void cDemoManager::StartTimer()
{
    m_timer = gDemoTimerReset;
    m_state = 1;
    cTextString *t = m_caption;
    if (t != 0) {
        t->Free();
        m_caption = 0;
    }
}

// cDemoManager::Sleep()  (OG 0x00406d60; PS2 0x00351250) -- twin of StartTimer: reset the timer to 45.0f,
// drop any live countdown text @+0x64, then park the state @+0x58 = 0 (stored LAST).
void cDemoManager::Sleep()
{
    m_timer = gDemoTimerReset;
    cTextString *t = m_caption;
    if (t != 0) {
        t->Free();
        m_caption = 0;
    }
    m_state = 0;
}

// cDemoManager::StartDemoRace()  (OG 0x00406ce0, 0x7a bytes; PS2 0x003511a0) -- launch the next attract-mode
// race: write the current playlist entry's track data into the story session (+0xc/+0x10), tag the session
// (+8=8, +0=0), tell the secondary manager to start the race and the menu manager to finish, then bump the
// rolling demo counter @+0x5c (mod 5), enter the active state @+0x58=2 and zero the timer @+0x60.
void cDemoManager::StartDemoRace()
{
    int idx = m_demoIndex;
    sDemoEntry *e = &Demos[idx];
    gpRaceData->m_world = e->a;
    gpRaceData->m_track = e->b;
    gpRaceData->m_gameMode = 8;
    gpRaceData->m_mode = 0;
    if (CmdLine_HasArg("/drive")) {     // port, for tests: a game with a human driver
        gpRaceData->m_gameMode = CmdLine_GetArgInt("/drive");       // 0 single race, 3 battle, 4 bonus game, 5 time trial
        if (CmdLine_HasArg("/story"))
            gpRaceData->m_storyActive = 1;
        if (CmdLine_HasArg("/split")) {                             // two players: 1 one above the other, 2 side by side
            gpRaceData->m_mode = 1;
            gpGameData->m_option94 = CmdLine_GetArgInt("/split");
        }
    }
    gTheGameManager.m_secondaryMgr->StartTheRace(1);
    ((cMenuManager *)gTheGameManager.m_menuMgr)->FinishMenu(1);
    m_demoIndex = (m_demoIndex + 1) % 5;
    m_state = 2;
    m_timer = 0.0f;
}

// Port, for tests: a network game without the menu. "/host N /demo M" opens one and starts race M once N players are there, "/join" takes part in
// the first game that it finds. "/car N" is the car, "/drive 3" a battle.
static bool PlayNetworkGame()
{
    static const bool isHost = CmdLine_HasArg("/host") != 0, isClient = CmdLine_HasArg("/join") != 0;
    if (!isHost && !isClient)
        return false;
    cNetworkControl &network = *gTheGameManager.m_networkControl;
    static bool hasBegun = false;
    if (!hasBegun) {
        const sDemoEntry &race = Demos[CmdLine_HasArg("/demo") ? (unsigned)CmdLine_GetArgInt("/demo") % 5 : 0];
        gpRaceData->m_mode = 2;
        gpRaceData->m_gameMode = CmdLine_HasArg("/drive") ? CmdLine_GetArgInt("/drive") : 0;
        gpRaceData->m_world = race.a;
        gpRaceData->m_track = race.b;
        const int car = CmdLine_HasArg("/car") ? CmdLine_GetArgInt("/car") : 0;
        gpRaceData->m_players[0].m_carData = *gTheGameManager.m_secondaryMgr->m_carCreationData[(unsigned)car % 45];
        network.m_netMode = isHost ? 1 : 2;
        if (isClient)
            network.StartClient();
        hasBegun = isClient || network.StartServer();       // 0: the ports are taken, so again in the next step
    } else if (isHost) {
        int withData = 0;
        for (const sNetPlayer &player : network.m_players)
            withData += player.m_id != -1 && player.m_dataFlags == 7;
        if (network.m_serverState == 2 && withData >= CmdLine_GetArgInt("/host"))
            network.ServerStartingPreRace();
    } else if (network.m_clientState == 1 && network.m_numServers > 0) {
        network.ConnectToServer(0);
    }
    return true;
}

// cDemoManager::StateCountdown(float)  (OG 0x00406b80, 0x24 bytes; PS2 0x00350fd0) -- the pre-race countdown
// phase: tick the timer @+0x60 down by dt and, once it drops below zero, launch the demo race. Always
// returns 1 (stay alive).
int cDemoManager::StateCountdown(float dt)
{
    if (PlayNetworkGame())
        return 1;
    float t = m_timer - dt;
    m_timer = t;
    static int commandLineDemo = CmdLine_HasArg("/demo");   // port: "/demo N" starts race N of the list without the wait
    if (commandLineDemo) {
        commandLineDemo = 0;
        m_demoIndex = (int)((unsigned)CmdLine_GetArgInt("/demo") % 5);
        t = -1.0f;
    }
    if (t < 0.0f)
        StartDemoRace();
    return 1;
}

// cDemoManager::UpdateObject(float)  (OG 0x00406b30, 0x50 bytes; PS2 0x00350f50) -- per-frame state dispatch:
// route by the current state @+0x58 to the matching phase handler, forwarding dt. State 0 (and any out-of-
// range value) is a no-op returning 0. MSVC lowers the dense 1..3 switch to a jump table.
int cDemoManager::UpdateObject(float dt)
{
    switch (m_state) {
    case 0: return 0;
    case 1: return StateCountdown(dt);
    case 3: return StateMenu(dt);
    case 2: return StateActive(dt);
    default: return 0;
    }
}

// cDemoManager::~cDemoManager()  (OG 0x00406b20, 0xb bytes; PS2 0x00350ed0) -- restore the vtable and
// tail-chain the cObject base dtor (single inheritance, one vtable). The body is EMPTY: all 0xb bytes are
// compiler-generated from the class shape, and MSVC derives ??_G (0x00406b00) from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cDemoManager::~cDemoManager()
{
}

// PS2 0x00350f30
void cDemoManager::InitialiseObject()
{
    cObject::InitialiseObject();
}

// PS2 0x00350f40
void cDemoManager::ShutDownObject()
{
    cObject::ShutDownObject();
}
