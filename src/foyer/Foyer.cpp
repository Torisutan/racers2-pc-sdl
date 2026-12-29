// foyer.cpp — cFoyerManager clean-vein methods (PC reconstruction).
// PS2 oracle: foyer.cpp. See include/Foyer.h for layout/anchors. Backend: base.

#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "Foyer.h"
#include "SecondaryEffectsManager.h"
#include "ScreenFades.h"
#include "StoryControl.h"   // canonical cStoryManager (GetFoyerTarget @0x411d40) + g_storyMgr @0x554484
#include "LegoRacer.h"      // cLegoRacer::FreezePlayer 0x004496a0 (the foyer racer @+0x64)
#include "EventList.h"      // cEventList (IsRunning 0x004801c0 / Activate 0x0047fa00 / GetEventList 0x0047f990)
#include "String24.h"       // String24 value type + its const char* ctor (0x004a2130)
#include "LayerMask.h"      // cLayerMask -- cObject::GetcObject's third parameter, per ObjectControl.cpp
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

// The registration object (PS2 .bss RegisterFoyerStartPos 0x004282c0, sib #39906): its ctor is the dynamic
// initializer 0x0043a1e0 (jmp thunk 0x0043a1d0), the first code of foyer.obj. Discovery Foyer.md.
cRegisterFoyerStartPos RegisterFoyerStartPos;   // 0x0056cb90
#include "Foyer.h"
#include <iterator>      // std::size

const char *Positions[8] = {   // 0x00530c7c
    "intro3_workman2pos",
    "default_workman2pos",
    "intro3_postmanpos",
    "default_postmanpos",
    "intro3_firemanpos",
    "default_firemanpos",
    "intro3_policemanpos",
    "default_policemanpos"
};
const char *ScriptNames[5] = {   // 0x00541c0c
    "jump short",
    "jump full",
    "go away",
    "no jump",
    "defeat bosses"
};
const char *ScriptNamePrefixes[5] = {   // 0x00541c20
    "sandy",
    "arctic",
    "dino",
    "lom",
    "cc"
};
const char *ScriptNameDirs[5] = {   // 0x00541c34
    "sandy island",
    "arctic",
    "adventurers",
    "mars",
    "carcraze"
};
const char *Triggers[4] = {   // 0x00541c48
    "workmanchallenge",
    "postmanchallenge",
    "firemanchallenge",
    "policemanchallenge"
};
const char *Racers[4] = {   // 0x00541c58
    "workman2",
    "postman",
    "fireman",
    "policeman"
};

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float gFadeTime = 0.7f;   // 0x00530c78



// The story-script name table (24-byte names) -- ORACLE NAME (globals index #4377, confirmed: PS2
// 0x0048c500 SandyStoryScriptNames, Story Control.cpp). Indexed by the story-script id; the jump-point
// trigger objects and the event lists share these names.

// cFoyerManager::DoScreenFade(eFoyerStateType)  (OG 0x0043ab70, 0x2a bytes)
// Enter the fading state and kick the global screen fader.
void cFoyerManager::DoScreenFade(int state)
{
    m_state = 3;
    m_stateParam = state;
    float fadeTime = gFadeTime;
    gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(3, fadeTime);
}

// cFoyerManager::QuitFoyer()  (OG 0x0043aab0, 0x07 bytes) — tail-call a fade-to-quit.
void cFoyerManager::QuitFoyer()
{
    DoScreenFade(8);
}

// cFoyerManager::GoToWorld(int)  (OG 0x0043aac0, 0x2a bytes)
void cFoyerManager::GoToWorld(int world)
{
    m_state = 5;
    m_targetWorld = world;
    gTheGameManager.m_storyMgr->m_current.m_foyerExitPoint = gpRaceData->m_world + 8;
}

// cFoyerManager::GoToRace(int)  (OG 0x0043aaf0, 0x48 bytes)
void cFoyerManager::GoToRace(int race)
{
    gpRaceData->m_track = race;
    if (gpRaceData->m_world != 0) {
        DoScreenFade(4);
        gTheGameManager.m_storyMgr->m_current.m_foyerExitPoint = race - 1;
    } else {
        m_state = 4;
        gTheGameManager.m_storyMgr->m_current.m_foyerExitPoint = race - 1;
    }
}

// cFoyerManager::GoToBonus(int,int)  (OG 0x0043ab40, 0x2a bytes)
void cFoyerManager::GoToBonus(int world, int bonus)
{
    gpRaceData->m_track = world + 1;
    DoScreenFade(6);
    gTheGameManager.m_storyMgr->m_current.m_foyerExitPoint = bonus + 5;
}

// cFoyerManager::GetTargetPos(Vector&)  (OG 0x0043abf0, 0x30 bytes) — copy out the target if valid.
int cFoyerManager::GetTargetPos(Vector& out)
{
    if (m_hasTarget == 0)
        return 0;
    out = m_targetPos;
    return 1;
}

// cFoyerManager::NotifyScriptHasStarted(int)  (OG 0x0043afb0, 0x45 bytes)  TODO: PS2 name
// (candidate ActivateJumpPointScript). Resolve story script #idx to its event list, stash it @+0x150
// with the index @+0x154, enter state 2, and refresh the on-screen target.
void cFoyerManager::NotifyScriptHasStarted(int idx)
{
    if (idx != -1) {
        cEventList *script = cEventList::GetEventList(SandyStoryScriptNames[idx].d);
        m_activeScript = script;
        if (script != 0) {
            m_activeScriptId = idx;
            m_state = 2;
            SetTargetPos(0);
        }
    }
}

// cFoyerManager::ActivateJumpPointScript(int)  (OG 0x0043b000, 0x6c bytes; PS2 0x295b00) -- look up the
// jump-point script for `world` (story mgr @0x554484), index the script table (@+0xd0, stride 5 dwords), and
// if that script exists and isn't already running, activate it on the foyer racer (@+0x64), record it
// (+0x154 script id, +0x150 script, +0x58 state 2, +0x60 = world+8), and aim the target. Body-confirmed == PS2.
void cFoyerManager::ActivateJumpPointScript(int world)
{
    int jps = gTheGameManager.m_storyMgr->GetJumpPointScript(world);
    cEventList* script = m_jumpScripts[world * 5 + jps - 7];   // jump-point script ids start at 7
    if (script != 0 && script->IsRunning() == 0) {
        script->Activate(m_racer, 1);
        m_activeScriptId = jps;
        m_activeScript = script;
        m_state = 2;
        SetTargetPos(0);
        m_exitPoint = world + 8;
    }
}

// cFoyerManager::FreezePlayers(int)  (OG 0x0043aba0, 0x3e bytes; PS2 0x295600) -- freeze (or thaw) the foyer
// racer (@+0x64) once for each active race slot (count @ gpRaceData+0x18), then re-aim the foyer target at the
// default (SetTargetPos(freeze==0)). Body-confirmed == PS2 (loop reloads the global count each iteration).
void cFoyerManager::FreezePlayers(int freeze)
{
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        m_racer->FreezePlayer(freeze);
    }
    SetTargetPos(freeze == 0);
}

// cFoyerManager::SetTargetPos(int)  (OG 0x0043ac30, 0x7c bytes)
// Dispatcher: only while a jump-point session is active (gpRaceData+4) and no target committed yet
// (this+0xe4==0). For a nonzero script, mark a target pending (+0xdc=1), ask the story manager to
// resolve it into (trigger, hotspot), then aim at whichever resolves -- trigger first, else hotspot;
// clear +0xdc if the script is 0 or neither resolves.
void cFoyerManager::SetTargetPos(int script)
{
    if (gpRaceData->m_storyActive != 0 && m_committed == 0) {
        if (script != 0) {
            int hotspot;
            m_hasTarget = 1;
            gTheGameManager.m_storyMgr->GetFoyerTarget(script, hotspot);
            if (script != -1) {
                SetFoyerTargetTrigger(script);
                return;
            }
            if (hotspot != -1) {
                SetFoyerTargetHotSpot(hotspot);
                return;
            }
        }
        m_hasTarget = 0;
    }
}

// cFoyerManager::SetFoyerTargetTrigger(int)  (OG 0x0043acb0, 0x5c bytes)
// Resolve trigger #idx (0..6) to its object and copy that object's position into m_targetPos.
void cFoyerManager::SetFoyerTargetTrigger(int idx)
{
    if (idx >= 0 && idx <= 6) {
        cPositionalObj* obj = (cPositionalObj*)cObject::GetcObject(SandyStoryScriptNames[idx], 1, 0);
        if (obj != 0) {
            m_targetPos = obj->m_position;
            m_hasTarget = 1;
        } else {
            m_hasTarget = 0;
        }
    }
}

// cFoyerManager::SetFoyerTargetHotSpot(eFoyerHotSpotType)  (OG 0x0043ad10, 0x40 bytes)
// Point the target at the registered hotspot's position (or clear it).
// Modeling the position transfer as a whole-Vector struct-copy (not field-by-field F()) reproduces the
// OG's lea-dst + copy-temp shape exactly — the same lever that byte-matched SetFoyerTargetTrigger.
void cFoyerManager::SetFoyerTargetHotSpot(int type)
{
    const cFoyerHotSpot* hs = m_hotSpots[type];
    if (hs != 0) {
        m_targetPos = hs->m_position;
        m_hasTarget = 1;
    } else {
        m_hasTarget = 0;
    }
}

// cFoyerStartPos::InitialiseObject()  (OG FUN_0043a2b0, 0x0043a2b0, 0x1c bytes)
// Register this start-pos with the manager (if any), then chain the base Init.
void cFoyerStartPos::InitialiseObject()
{
    if (gTheGameManager.m_foyerMgr)
        gTheGameManager.m_foyerMgr->RegisterStartPos(this);
    cObject::InitialiseObject();
}

// cFoyerStartPos::ShutDownObject()  (OG FUN_0043a2d0, 0x0043a2d0, 0x1c bytes)
// Unregister from the manager (if any), then chain the base ShutDown.
void cFoyerStartPos::ShutDownObject()
{
    if (gTheGameManager.m_foyerMgr)
        gTheGameManager.m_foyerMgr->UnregisterStartPos(this);
    cObject::ShutDownObject();
}

// cFoyerManager::cFoyerManager(sInitFoyerManager*)  (OG FUN_0043a2f0, 0x0043a2f0, 0x9d bytes)
// Construct with object type tag 9, seed the state fields, then zero the three child-object arrays.
// The scalars are member initializers (they are stored before the vtable pointer), the target position is built by
// the Vector constructor, the three arrays are cleared by loops in the body.
cFoyerManager::cFoyerManager(sInitFoyerManager *init)
    : cObject(9, (sInitCObject *)init, 0)
    , m_state(9)
    , m_stateParam(9)
    , m_exitPoint(-1)
    , m_racer(0)
    , m_targetPos(0.0f, 0.0f, 0.0f)
    , m_hasTarget(0)
    , m_targetWorld(-1)
    , m_committed(0)
    , m_pending(0)
    , m_activeScript(0)
    , m_activeScriptId(-1)
{
    int i;
    for (i = 0; i < 13; i++)
        m_hotSpots[i] = 0;
    for (i = 0; i < 13; i++)
        m_startPos[i] = 0;
    for (i = 0; i < 25; i++)
        m_jumpScripts[i] = 0;
}

// cFoyerManager::~cFoyerManager()  (OG FUN_0043a3b0, 0x0043a3b0, 0x0b bytes)
// Trivial: reset the vtable and tail-call the base destructor.
cFoyerManager::~cFoyerManager()
{
}

// cFoyerManager::InitialiseObject()  (0x0043a3c0, PS2 0x00294c90): slot 4, only chains to the base
void cFoyerManager::InitialiseObject()
{
    cObject::InitialiseObject();
}

// ---- child-object registries: hotspots @+0x68[13], start positions @+0x9c[13] -------------------
// Each child carries its own slot index (hotSpot+0x68 / startPos+0x74); Register stores the pointer,
// Unregister zeroes the slot. Start-pos slots are bounds-checked to [0,13).

// cFoyerManager::RegisterHotSpot(const cFoyerHotSpot*)  (OG 0x0043a410, 0x0b bytes)
void cFoyerManager::RegisterHotSpot(const cFoyerHotSpot* hs)
{
    m_hotSpots[hs->m_type] = hs;
}

// cFoyerManager::UnregisterHotSpot(const cFoyerHotSpot*)  (OG 0x0043a420, 0x0f bytes)
void cFoyerManager::UnregisterHotSpot(const cFoyerHotSpot* hs)
{
    m_hotSpots[hs->m_type] = 0;
}

// cFoyerManager::RegisterStartPos(const cFoyerStartPos*)  (OG 0x0043a440, 0x1a bytes)
void cFoyerManager::RegisterStartPos(const cFoyerStartPos* sp)
{
    int i = sp->m_slot;
    if (i >= 0 && i < 13)
        m_startPos[i] = sp;
}

// cFoyerManager::UnregisterStartPos(const cFoyerStartPos*)  (OG 0x0043a460, 0x1e bytes)
void cFoyerManager::UnregisterStartPos(const cFoyerStartPos* sp)
{
    int i = sp->m_slot;
    if (i >= 0 && i < 13)
        m_startPos[i] = 0;
}

// cFoyerManager::Begin (OG 0x0043a3d0, 0x31 bytes)  TODO: PS2 name (EndFoyer/Begin?).
// Reset m_state to idle, roll m_pending(+0xe8) into m_committed(+0xe4), then screen-fade with mode 2.
// Called on a foyer-exit transition (from the state machine @0x4084a2, this = [gameObj+0x84]).
void cFoyerManager::Begin()
{
    m_state = 0;
    m_committed = m_pending;
    m_pending = 0;
    float fadeTime = gFadeTime;
    gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(2, fadeTime);
}

// EndFoyer callees: the cGameManager singleton (@0x5543f8; StopMusic + DestroyFoyer), the HUD manager singleton
// (@0x554480; ClearAllHUDs), and a global sub-object (@0x549e80) whose vtable slot 0 is pinged with 0.
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (object, not pointer)
#include "InputManager.h"   // g_inputManager @0x00549e80 (cInputManager: Reset/Initialise/GetDevice virtuals)
                            // this TU's former `cFoyerGlobalObj` view
#include "Hud.h"   // cHUDManager (ClearAllHUDs 0x00433090, PS2-attested) + g_hudManager @0x00554480

// cFoyerManager::EndFoyer()  (OG 0x0043aa60, 0x40 bytes; PS2 0x295470) -- finish the foyer session cleanly: stop
// the music, quiet the global sub-object, freeze the foyer racer(@+0x64), clear the HUDs, tear down the foyer
// world, and move to the exiting state(+0x58=9). Body-confirmed == PS2.
void cFoyerManager::EndFoyer()
{
    gTheGameManager.StopMusic();
    g_inputManager->Reset(0);
    m_racer->FreezePlayer(1);
    gTheGameManager.m_hudMgr->ClearAllHUDs();
    gTheGameManager.DestroyFoyer();
    m_state = 9;
}

// cFoyerManager::UpdateObject(float)  (OG 0x0043a480; PS2 0x00294d90, engine slot 6) -- the foyer's state machine.
#include "SecondaryControls.h"
#include "SoundInterface.h"
int cFoyerManager::UpdateObject(float dt)
{
    int world;

    switch (m_state) {
    case 0: {
        m_exitPoint = -1;
        int exitPoint;
        if (gpRaceData->m_storyActive != 0 && m_committed == 0)
            exitPoint = gTheGameManager.m_storyMgr->m_current.m_foyerExitPoint;
        else
            exitPoint = 8;
        const cFoyerStartPos *start = m_startPos[exitPoint];
        m_racer->SetPosition(start->m_position, 1);
        m_racer->SetOrientation(start->m_orientation, 1);
        gTheGameManager.m_hudMgr->StartHUDOfMode7(m_racer);
        SetTargetPos(1);
        m_activeScript = 0;
        cStoryManager *story = gTheGameManager.m_storyMgr;
        m_activeScriptId = story->GetStartOfFoyerScript(gpRaceData->m_world);
        if (m_activeScriptId != -1) {
            if (m_activeScriptId == 12)
                m_activeScript = cEventList::GetEventList("foyer_intro");
            else if (m_activeScriptId == 13)
                m_activeScript = cEventList::GetEventList("world_completed");
            else
                m_activeScript = cEventList::GetEventList(SandyStoryScriptNames[m_activeScriptId].d);
            if (m_activeScript != 0) {
                m_activeScript->Activate(m_racer, 1);
                m_state = 2;
                SetTargetPos(0);
            } else {
                m_activeScriptId = -1;
            }
        }
        if (m_activeScript == 0)
            m_state = 1;
        cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
        gTheGameManager.PlayMusic(2, 1);
        g_inputManager->Reset(1);
        SetBossGate();
        if (gpRaceData->m_world == 0)
            SetChallengePositions(gTheGameManager.m_storyMgr->m_current.m_scriptSel);
        cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
        break;
    }

    case 1: {
        int exitPoint = -1;
        for (int i = 0; i < 13; i++) {
            if (m_hotSpots[i] != 0 && m_hotSpots[i]->CheckObjectActivation(*m_racer->GetPosition())) {
                exitPoint = m_hotSpots[i]->m_type;
                break;
            }
        }
        if (m_exitPoint != exitPoint) {
            switch (exitPoint) {
            case 0:
            case 1:
            case 2:
            case 3:
            case 4: {
                cTrackLockData trackLock = gTheGameManager.m_storyMgr->m_current.m_trackLock;
                if (trackLock.IsTrackUnlocked(gpRaceData->m_world, exitPoint + 1) || gpRaceData->m_storyActive == 0)
                    GoToRace(exitPoint + 1);
                break;
            }
            case 5:
                break;
            case 6:
                break;
            case 7:
                break;
            case 8: {
                int script = gTheGameManager.m_storyMgr->GetJumpPointScript(0);
                cEventList *list = m_jumpScripts[script - 7];
                if (list != 0) {
                    list->Activate(m_racer, 1);
                    m_activeScriptId = script;
                    m_activeScript = list;
                    m_state = 2;
                    SetTargetPos(0);
                }
                break;
            }
            default:
                gTheGameManager.m_screenPrint->ClearString(0);
                break;
            }
        }
        m_exitPoint = exitPoint;
        break;
    }

    case 2:
        if (m_activeScript->IsRunning() == 0) {
            cEventList *script = m_activeScript;
            m_activeScript = 0;
            switch (m_activeScriptId) {
            case 3:
            case 4:
            case 5:
            case 6:
                GoToRace(m_activeScriptId - 2);
                break;
            case 7:
            case 8:
                if (script->m_finish == 2) {
                    GoToWorld(m_exitPoint - 8);
                } else if (script->m_finish == 3) {
                    gTheGameManager.m_storyMgr->AtJumpPointNotTeleporting();
                    m_state = 1;
                } else {
                    SetTargetPos(1);
                    m_state = 1;
                }
                break;
            case 9:
            case 10:
            case 11:
                gTheGameManager.m_storyMgr->AtJumpPointNotTeleporting();
                m_state = 1;
                break;
            default:
                m_state = 1;
                SetTargetPos(1);
                if (gpRaceData->m_world == 0)
                    SetChallengePositions(m_activeScriptId + 1);
                break;
            }
            if (m_activeScript == 0)
                m_activeScriptId = -1;
        }
        break;

    case 3:
        if (gTheGameManager.m_secondaryFxMgr->m_effect->m_state == 0) {
            m_state = m_stateParam;
            m_stateParam = 9;
        }
        break;

    case 4:
        EndFoyer();
        gpRaceData->m_gameMode = 6;
        gTheGameManager.m_secondaryMgr->SetRaceData();
        world = gpRaceData->m_world;
        gTheGameManager.m_gameMode = 2;
        gTheGameManager.m_pendingWorld = world;
        gTheGameManager.m_stateStarted = 0;
        break;

    case 5:
        EndFoyer();
        gTheGameManager.m_storyMgr->TeleportToWorld(m_targetWorld);
        m_targetWorld = -1;
        break;

    case 6:
        EndFoyer();
        gpRaceData->m_gameMode = 4;
        gTheGameManager.m_secondaryMgr->SetRaceData();
        world = gpRaceData->m_world;
        gTheGameManager.m_gameMode = 2;
        gTheGameManager.m_pendingWorld = world;
        gTheGameManager.m_stateStarted = 0;
        break;

    case 7: {
        int skip = (int)(gTheGameManager.m_secondaryMgr->m_controls->ReadButtons() & 0x202);
        m_textTime -= dt;
        if (m_textTime < 0.0f || skip) {
            gTheGameManager.m_npcTextMgr->RemoveNPCText();
            FreezePlayers(0);
            m_state = 1;
        }
        break;
    }

    case 8:
        EndFoyer();
        if (m_committed == 0 && m_pending == 0) {
            gTheGameManager.m_gameMode = 2;
            gTheGameManager.m_stateStarted = 0;
        } else {
            world = gpRaceData->m_world;
            gTheGameManager.m_gameMode = 2;
            gTheGameManager.m_stateStarted = 0;
            gTheGameManager.m_pendingWorld = world;
        }
        break;
    }
    return 1;
}

// cEventList::Destroy(sFileName&)  (OG 0x0047f910) — STATIC on PS2 (the twin passes no `this`), so it is
// declared here as a free function; that is what emits the OG's bare `call` with one pushed argument.

// cEventList::Create(sFileName&)  (OG 0x0047f820) — the exact counterpart of Destroy above, and STATIC on
// PS2 for the same reason (the twin passes no `this`); it returns the new script handle.

// cFoyerManager::LoadJumpPointScripts(int)  (OG 0x0043ad60, 0xbb bytes; PS2 0x00295830, 260B) -- the FORWARD
// counterpart of DestroyJumpPointScripts below: build every jump-point script EXCEPT those belonging to
// `world`, over the same 5x5 grid of handles at this+0xec. Body-confirmed 1:1 against the twin, which names
// all three callees (__ct__9sFileNameFv, GetJumpPointScriptFileName, Create__10cEventListFR9sFileName).
// Mirror image of the sibling: both loops run FORWARD from 0.
// The per-row column count is NOT constant -- row 4 has 5 scripts and the others 4, but when `world` is
// non-zero only the single row 0 runs and it has just 1.
void cFoyerManager::LoadJumpPointScripts(int world)
{
    int rows = world ? 1 : 5;
    sFileName name;
    for (int row = 0; row < rows; row++) {
        if (row != world) {
            int count = 1;
            if (world == 0) {
                count = 5;
                if (row != 4)
                    count = 4;
            }
            for (int col = 0; col < count; col++) {
                GetJumpPointScriptFileName(name, world, row, col);
                m_jumpScripts[row * 5 + col] = cEventList::Create(name);
            }
        }
    }
}

// cFoyerManager::DestroyJumpPointScripts(int)  (OG 0x0043ae20, 0x94 bytes; PS2 0x00295940) -- tear down
// every live jump-point script EXCEPT those belonging to `world`. The scripts are a 5x5 grid of handles
// at this+0xec (stride 0x14 per row); when `world` is non-zero only row 0 is swept, otherwise all five.
// Both loops run BACKWARD from the last element, and the row pointer walks by -5 dwords, exactly as the
// OG does -- the reverse-record-loop lever, not index arithmetic.
void cFoyerManager::DestroyJumpPointScripts(int world)
{
    sFileName name;                       // one ctor, hoisted above the loops in both builds
    int row = (world != 0) ? 1 : 5;
    row--;
    if (row >= 0) {
        cEventList **rowEnd = &m_jumpScripts[row * 5 + 4];
        do {
            if (row != world) {
                int col = 4;
                cEventList **slot = rowEnd;
                do {
                    if (*slot != 0) {
                        GetJumpPointScriptFileName(name, world, row, col);
                        cEventList::Destroy(name);
                        *slot = 0;
                    }
                    col--;
                    slot--;
                } while (col >= 0);
            }
            row--;
            rowEnd -= 5;
        } while (row >= 0);
    }
}

// ---------------------------------------------------------------------------------------------------
// cFoyerManager::GetJumpPointScriptFileName(sFileName&,int,int,int)  (OG 0x0043aec0, 0xe2, ends
// `c2 10 00` at 0x0043af9f then FOURTEEN `90`; PS2 0x295ff0, 76 bytes) -- build the path of a jump-point
// script. ORACLE-ATTESTED name AND signature, and the PC address is bracketed by two rowed cFoyerManager
// rows in THIS TU in exactly the roster's order: DestroyJumpPointScripts 0x0043ae20 (0x94, ending
// 0x0043aeb4) and NotifyScriptHasStarted 0x0043afb0. It was ALREADY DECLARED in include/Foyer.h, so no
// header edit and the gate is this one dir.
//
// Three parallel 4-entry string tables, all read out of .data this tick:
//   0x00541c34  "sandy island" | "arctic" | "adventurers" | "mars"     <- the scripts SUBDIRECTORY
//   0x00541c20  "sandy"        | "arctic" | "dino"        | "lom"      <- the short world name
//   0x00541c0c  "jump short"   | "jump full" | "go away"  | "no jump"  <- the jump TYPE
// so a normal result reads "Game Data\scripts\sandy island\Jump Point\sandy jump short.txt".
//
// **THE PARAMETER NAMES `row` AND `col` ARE THE TREE'S OWN EARLIER INFERENCE AND THE BODY CONTRADICTS
// THEM**: `row` indexes a second WORLD table and `col` indexes the jump type. LR2.MAP demangles
// parameter TYPES only, so it cannot settle the names either -- left alone rather than renamed on my own
// authority, and recorded on the row instead.
//
// A DEVELOPER OVERRIDE: if the command line carries /levelname and its value is exactly
// "geoff#\default world", the path goes to the "Default Jump Point" folder instead. The check reads the
// value into a 0x40 buffer -- which is the whole `sub esp,0x40` frame -- and compares with strcmp.
//
// **strcmp INLINES to the 2-bytes-at-a-time compare** (`mov dl,[eax]` / `mov bl,[esi]` / `cmp dl,bl` ...
// `sbb eax,eax` / `sbb eax,-1`), which is the CRT INTRINSIC, NOT String24::operator==. The precedent is
// src/animhandler/AnimHandler.cpp and src/car/LegoCar.cpp, both byte-matched.
//
// BRANCH-ARM ORDER IS FALL-THROUGH: the `jz`/`jnz` both jump to the "Jump Point" block, so the
// FALL-THROUGH arm is the "Default Jump Point" one. Both arms carry their OWN sprintf, so the format
// string is not hoisted into a variable.
#include <string.h>
#include <stdio.h>
// **RETURNS int, NOT bool, AND THE CALLER IS THE PROOF**: the OG tests the result with `test eax,eax`.
// A `bool` return would have produced `test al,al` -- measured, one instruction, 98.6% vs 100.0%.
// src/platform/CmdLine.cpp declares it `bool`; that TU's own golden cannot tell the two apart (its
// returns write the whole of eax), so the conflict is RECORDED here and on the row rather than silently
// changed in a byte-DONE TU that this tick did not measure.
int  CmdLine_HasArg(const char *arg);                            // 0x004b4a60 (src/platform/CmdLine.cpp)
int  CmdLine_GetArgValue(const char *arg, char *out, int size);  // 0x004b4a80

// TU-LOCAL, INVENTED NAMES: three parallel tables of `char *`, no oracle symbol for any of them.

void cFoyerManager::GetJumpPointScriptFileName(sFileName &out, int world, int row, int col)
{
    if (CmdLine_HasArg("/levelname")) {
        char buf[0x40];
        CmdLine_GetArgValue("/levelname", buf, 0x40);
        if (strcmp(buf, "geoff#\\default world") == 0) {
            snprintf(out.name, std::size(out.name), "Game Data\\scripts\\%s\\Default Jump Point\\%s %s.txt",
                    ScriptNameDirs[world], ScriptNamePrefixes[row], ScriptNames[col]);
            return;
        }
    }
    snprintf(out.name, std::size(out.name), "Game Data\\scripts\\%s\\Jump Point\\%s %s.txt",
            ScriptNameDirs[world], ScriptNamePrefixes[row], ScriptNames[col]);
}

// ---------------------------------------------------------------------------------------------------
// cFoyerManager::SetBossGate()  (OG 0x0043b070, 0x148 bytes, ends `c3` at 0x0043b1b7 then eight `90`;
// PS2 0x00295bc0, 0x280) -- show or hide the boss-gate barrier for the current world.
//
// IDENTIFIED BY THREE INDEPENDENT SIGNALS, NONE OF THEM BYTES:
//   1. ORACLE ORDER. LR2.MAP's foyer.cpp size table runs ActivateJumpPointScript 0x295b00 ->
//      SetBossGate 0x295bc0 -> SetChallengePositions 0x295e40, and the PC cluster runs
//      0x0043b000 -> 0x0043b070 -> 0x0043b1f0. Sixteen consecutive rowed cFoyerManager methods in this
//      TU already hold that same PS2->PC order, and include/Foyer.h records NO ordering caveat.
//   2. CALLING CONVENTION. SetBossGate() takes no arguments and this body ends in a BARE `ret`; its
//      neighbour SetChallengePositions(int) takes one and 0x0043b1f0 ends in `ret 4`.
//   3. THE STRINGS. The two objects it looks up are "boss_barrier" (0x00541e44) and "boss_barrier2"
//      (0x00541e34), read out of the image.
//
// Guarded twice: only inside a world (gpRaceData+0xc != 0) and only while no foyer target is committed
// (+0xe4 == 0). Then, if track 5 of the current world is unlocked, "boss_barrier" is HIDDEN and
// "boss_barrier2" is SHOWN; otherwise the pair swaps. Each half is null-guarded separately, exactly as
// the OG tests esi and edi.
//
// **THE FLAG BLOCK IS THE 32e REDUNDANT CONSTRUCT AGAIN, BUT ITS SET FORM IS NOT THE ONE THE NEAREST
// PRECEDENT USES -- READ THE OPERAND, DO NOT INHERIT IT.** src/bonusgame/BonusGamePickups.cpp spells the
// set as `*f = (*f & 0xfffffff7) | 8`, which emits `and`+`or`; here the OG emits a bare `or al,8`
// (0x0043b101 and 0x0043b167), so the source is `*f = *f | 8`. The CLEAR form and the dead inner
// `or 0x2000000` re-test ARE identical to that precedent, in both directions.
//
// FRAME SIZE IS THE CHECKSUM ON THE LOCALS: `sub esp,0x30` is exactly TWO String24 temporaries (0x18
// each, at frame +0x00 and +0x18) and nothing else -- both objects live in registers.
//
// g_storyMgr is CACHED (ebx, loaded at 0x0043b094 before the first lookup and used after both), so it is
// a named local; gpRaceData is RE-READ at 0x0043b0cf for the IsTrackUnlocked argument, so it stays a
// direct read at each use.
#include "CollisionSystem.h"   // cCollisionSystem::Disable/EnableCollisions @0x004b9830/0x004b9850
#include "MobilePhysics.h"     // cAtomPhysics::m_collObj -- the collision object a barrier's physics body (cObject::m_physics) owns
// (String24.h / LayerMask.h / cObject::GetcObject now sit at the top of the TU.)

void cFoyerManager::SetBossGate()
{
    if (gpRaceData->m_world == 0)
        return;
    if (m_committed != 0)
        return;

    cStoryManager *mgr = gTheGameManager.m_storyMgr;
    cObject *barrier = cObject::GetcObject(String24("boss_barrier"), 0, 0);
    cObject *barrier2 = cObject::GetcObject(String24("boss_barrier2"), 0, 0);

    if (mgr->m_current.m_trackLock.IsTrackUnlocked(gpRaceData->m_world, 5)) {
        if (barrier != 0) {
            barrier->m_State.SetSleepingRender(1);
            cCollisionSystem::DisableCollisions(
                barrier->m_physics->m_collObj);
        }
        if (barrier2 != 0) {
            barrier2->m_State.SetSleepingRender(0);
            cCollisionSystem::EnableCollisions(
                barrier2->m_physics->m_collObj);
        }
    } else {
        if (barrier2 != 0) {
            barrier2->m_State.SetSleepingRender(1);
            cCollisionSystem::DisableCollisions(
                barrier2->m_physics->m_collObj);
        }
        if (barrier != 0) {
            barrier->m_State.SetSleepingRender(0);
            cCollisionSystem::EnableCollisions(
                barrier->m_physics->m_collObj);
        }
    }
}

// ---------------------------------------------------------------------------------------------------
// cFoyerManager::SetChallengePositions(int)  (OG 0x0043b1f0, 0x173 bytes, ends `c2 04 00` at 0x0043b360
// then thirteen `90`; PS2 0x00295e40, 0x22c) -- place the four foyer challenge characters for `mode`,
// enable/disable their challenge trigger objects, and (mode 1 only) re-seat Sparky for the intro.
//
// Identity settled the same three non-byte ways as SetBossGate: LR2.MAP order (it follows SetBossGate
// 0x295bc0 and this follows 0x0043b070), the calling convention (`ret 4` = one argument), and the
// strings it resolves.
//
// **`this` IS NEVER TOUCHED.** ecx is only ever a scratch `lea` for the String24 temporaries; the body
// reads no member at all. A member that ignores its own `this` is still a member -- the `ret 4` and the
// LR2.MAP signature both say so -- so it stays declared on cFoyerManager.
//
// FRAME SIZE IS THE CHECKSUM: `sub esp,0x50` = THREE String24 temporaries (0x18 each = 0x48) plus the
// TWO spilled ints (`slot` at [esp+0x10] and the saved trigger object at [esp+0x14]) = 0x50 exactly.
// Those two spill because the four callee-saved registers are already taken across the calls by the
// table index, the selector pointer, the character and the trigger object.
//
// **THE NAME TABLE IS AT 0x00530c7c, NOT AT THE 0x00530c78 THE OG ADDRESSES.** The OG emits
// `mov eax,[edx*4 + 0x530c78]`, but 0x00530c78 is `gFadeTime` (0x3f333333 = 0.7f, and this header
// already declares it there); the eight `char *` markers start one dword later. VC6 folded the `- 1`
// of `Positions[slot + s - 1]` into the displacement, which is only safe because that read is
// reachable ONLY when the selector `s` is non-zero -- the `test eax,eax / jz` above it guarantees it.
// **A FOLDED-CONSTANT DISPLACEMENT CAN POINT AT A DIFFERENT VARIABLE; READ THE TARGET BEFORE NAMING IT.**
//
// The eight markers are two per character (`Positions[i*2]` and `[i*2+1]`, e.g.
// "default_policemanpos" at 0x00541c90), and the selector picks 1 or 2. Selector 0 means "no position":
// that arm passes the file-scope zero Vector at 0x0056cb80 -- the global a dynamic initializer three
// functions up zeroes -- and makes NO orientation call.
//
// *** THE CHARACTER AND THE MARKER ARE DIFFERENT LAYOUTS, AND THAT IS NOT A CONTRADICTION. *** The OG loads
// `[esi+0x58]` as a VPTR (`mov edx,[esi+0x58]` / `mov ecx,esi+0x58` / `call [edx+0x20]` is the textbook
// virtual call), so the CHARACTER carries a polymorphic node embedded at +0x58. The MARKER's +0x58 is a
// plain Vector -- which is exactly what SetFoyerTargetTrigger above copies out of the same kind of
// object -- and +0x64 is the field after it. Both readings are right; they are different classes.
//
// NAMED-LOCAL vs INLINE-CAST IS PER SITE, and the OG shows which is which: the selector arm calls TWO
// slots and gets `add esi,0x58` (one pointer, reused) -> a named local; the zero arm calls ONE slot and
// gets `lea ecx,[esi+0x58]` (esi preserved) -> an inline cast.
//
// The bit-2 block on the trigger object is the VARIABLE-target form, not the constant-target form the
// 32e precedent uses: `setz` / `shr 2` / `and 1` / `cmp` / `shl 2` / `or`. **It has NO 0x2000000
// follow-up**, matching what src/brick/LegoBricks.cpp already records -- the bit-3 block has one, the
// bit-2 block does not.

#include "Skeleton.h"   // cSkeleton, what GetActorSkeleton hands out; the challenge characters are placed the same way

// Where a challenge character waits while its challenge is not offered.
static const Vector Hidden(0.0f, 0.0f, 0.0f);   // 0x0056cb80

// Per story state and challenge character: which of the two markers the character stands at (0 = hidden) and whether
// its trigger is on.
static const int AllStates[8][8] = {   // 0x00530c9c
    { 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0 },
    { 1, 0, 1, 0, 1, 0, 1, 0 },
    { 2, 1, 0, 0, 0, 0, 0, 0 },
    { 2, 1, 2, 1, 0, 0, 0, 0 },
    { 2, 1, 2, 1, 2, 1, 0, 0 },
    { 2, 1, 2, 1, 2, 1, 2, 1 },
    { 2, 1, 2, 1, 2, 1, 2, 1 }
};

void cFoyerManager::SetChallengePositions(int mode)
{
    const int *sel = AllStates[mode];

    for (int i = 0; i < 4; i++) {
        cGeneralMobile *character = (cGeneralMobile *)cObject::GetcObject(String24(Racers[i]), 1, 0);
        cObject *trigger = cObject::GetcObject(String24(Triggers[i]), 1, 0);

        int s = sel[i * 2];
        if (s != 0) {
            String24 nm(Positions[i * 2 + s - 1]);
            cDirectionalObj *marker = (cDirectionalObj *)cObject::GetcObject(nm, 1, 0);
            character->SetPosition(marker->m_position);
            character->SetOrientation(marker->m_orientation);
        } else {
            character->SetPosition(Hidden);
        }

        trigger->m_State.SetSleepingUpdate(sel[i * 2 + 1] == 0);
    }

    if (mode == 1
        && gTheGameManager.GetStoryManager()->m_current.m_trackLock.HasWorldBeenVisited(0)) {
        cEventList *events = cEventList::GetEventList("intro");
        cSkeleton *sparky = events->GetActorSkeleton(1);
        cDirectionalObj *marker = (cDirectionalObj *)cObject::GetcObject(String24("intro2_sparkypos"), 1, 0);
        sparky->SetPosition(marker->m_position);
        sparky->SetOrientation(marker->m_orientation);
    }
}
