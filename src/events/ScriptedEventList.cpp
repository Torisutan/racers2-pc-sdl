// Scripted Event List.cpp — cEventList runtime (PC reconstruction). PS2 oracle: Scripted Event List.cpp
// (the runtime side of class cEventList; the parser side is Script Parsing.cpp, already done). Runtime
// cluster PC ~0x0047f080-0x004803ff (the cScriptedEvent event hierarchy at 0x480400+ is a DIFFERENT .obj,
// src/events2/ScriptedEvents.cpp). cEventList vtable 0x005332e8. State field @+0x58 (0=idle, 1..4=active
// phases). Actor array base @+0x6c, element stride 0x94, [0]=skeleton ptr; trigger-object index @+0x68.
//
// FIELD LAYOUT (from PS2 oracle + PC bytes):
//   +0x58  int   m_state          (0 idle / 1..4 active phases)
//   +0x68  u32   m_triggerIndex   (actor index of the trigger object; 0xd == "none/invalid")
//   +0x6c  char* m_actors         (actor array base; stride 0x94; actor[0] = skeleton pointer)

void operator delete(void *p);  // 0x004a41b0

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 -- the canonical getter
#include <string.h>
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#pragma intrinsic(strcmp)   // GetEventList's name compare is MSVC's inline (2-bytes-at-a-time) strcmp

#include "SoundEffect.h"   // cSoundEffect -- the per-actor emitters (StartSound slot 13, SetPitch slot 7)

// cScriptActor sub-object (0x94-byte records in the actor array @cEventList+0x6c). Start/End walk the array
// firing these thiscall hooks. Canonical home = include/ScriptActor.h (Script Actor.cpp TU).
#include "ScriptActor.h"

// cCinematicDirector singleton -- Start hands it the level's viewport/camera-set id.
#include "CinematicDirector.h"   // cCinematicDirector spine (Instance/SetViewportState)
// 0x0053e3c0 is gpRaceData (attested; see include/GameData.h). Was `int *g_cameraStateTable` here -- a
// second symbol on the address. The int-array reading survives as a cast: base[levelIdx*0xd1 + 0x17].
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

// Front-end / feedback manager singletons touched by the state-entry helpers. All declared-only (masked calls).
#include "Secondaries.h"   // cSecondaryManager spine (m_state@+0x58, StartMenu, IsYesNo..., GetLastYesNo...)
#include "ScriptTriggerManager.h"   // canonical cTriggerManager (Instance / SetFFEffectEnabled + ShutDownObject)
#include "NPCText.h"   // cNPCTextManager spine (SetTimerSpeed = FUN_0045fad0)
// The screen-fade host @0x005544a0. This TU used to model it as its own pair of types --
//   struct cEffectScreenFades { void ScreenFade(int, float); };   // FUN_00478dd0
//   struct sScreenFadeHost { char _pad0[0x58]; cEffectScreenFades *screenFades; };
//   extern sScreenFadeHost *g_screenFadeHost;                     // 0x005544a0
// -- which is the SAME SHAPE include/Foyer.h already owned as cFadeHost/cFader: identical +0x58 member
// offset AND the identical method address 0x478dd0. Not two views of one object, then, but one type under
// two names, costing THREE symbols (the global plus a duplicate mangled name for the same method:
// cEffectScreenFades::ScreenFade and cFader::DoFade are one function). Unified 2026-07-30 (alias collapse).
#include "Foyer.h"   // cFadeHost / cFader + g_fadeHost @0x005544a0 (fader @+0x58, DoFade 0x00478dd0)
#include "GameControl.h"
#include "SecondaryEffectsManager.h"
#include "ScreenFades.h"
// 0x00554490 (the NPC-text manager) is gTheGameManager.m_npcTextMgr (+0x98).

#include "EventList.h"   // cEventList god-object spine (this TU owns the runtime methods)
#include "ScriptedEvents.h" // cScriptedEvent -- the collected events
#include "SplineLinker.h"  // cSplineLinker (cObject base: m_State.m_flags flag word)
#include "LegoRacer.h"     // cLegoRacer m_playerSlot / m_camera / m_camOneShot / m_mobile
#include "GenMobile.h"     // cGeneralMobile (cObject base) -- the racer's m_mobile
#include "StoryControl.h"  // sRaceData / RaceData() -- per-player m_viewport
#include <stddef.h>          // offsetof (layout asserts in LegoNormalRacer.h)
#include "Skeleton.h"        // cSkeleton (cObject chain: m_State.m_flags; m_animMaster @+0x1e4)
#include "Minifigs.h"        // cLegoMiniFig::skeleton
#include "LegoNormalRacer.h" // cLegoNormalRacer::m_miniFig @+0x1f4
#include "MenuCtor.h"
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys (cEventList::Destroy)

int cEventList::m_bAnyScriptActive;   // 0x00572f94

// The PAL link map places the loaded-list registry and parser state in Scripted Event List.cpp.
cEventList *cEventList::m_pListsLoaded[64];
int   cEventList::m_numLoaded;
char *cEventList::m_pBuffer;
char *cEventList::m_pCurrent;
char *cEventList::m_pEnd;
float cEventList::m_TimeStamp;
char  cEventList::m_Keyword[0x40];

// Event objects in the collected-event array @+0x5b8: ShutDownObject fires vtable slot 2 (byte 8) then deletes each.
struct cEvEventObj { virtual void e0(); virtual void e1(); virtual void Teardown(); };  // slot 2 (byte 8)

// cEventList::InitialiseObject()  (OG 0x0047f0b0, 0x263 bytes; PS2 0x002d6890, vtable slot 4) -- once: the twelve
// script actors and the two spline linkers, then the script itself (outside a story session only in
// game mode 6). The text-box events are initialised after all the others, then the actors.
void cEventList::InitialiseObject()
{
    if (!m_State.flag23) {
        m_actors = new cScriptActor[12];

        static sInitSplineLinker linkerInit(sInitCObject(10), String24(""), String24(""));
        int i;
        for (i = 0; i < 2; i++) {
            m_linkers[i] = new cSplineLinker(&linkerInit);
            m_linkers[i]->InitialiseObject();
            m_linkers[i]->m_State.SetSleepingUpdate(1);
        }

        if (gpRaceData->m_storyActive != 0 || gTheGameManager.m_gameMode == 6)
            Build();

        for (i = 0; i < eventCount; i++) {
            cScriptedEvent *ev = (cScriptedEvent *)events[i];
            if (ev->m_type != 2)
                ev->Initialise();
        }
        for (i = 0; i < eventCount; i++) {
            cScriptedEvent *ev = (cScriptedEvent *)events[i];
            if (ev->m_type == 2)
                ev->Initialise();
        }
        cScriptActor *actor = m_actors;
        for (i = 0; i < 12; i++, actor++)
            actor->Initialise();
    }
    cObject::InitialiseObject();
}

// cEventList::ShutDownObject()  (OG 0x0047f330, 0xe4 bytes; PS2 0x2d6d10) -- tear the event list down: base teardown;
// Shutdown each of the 12 cScriptActor records in the actor array (@+0x6c, stride 0x94, BACKWARD from 0x65c); for each
// collected event (@+0x5b8, count @+0x9b8, backward) fire its teardown vcall (slot 2) then operator delete it; grab the
// sound system and stop each of the +0x5b4 emitters (@+0x118, stride 0xa8, backward); reset + delete the 2 spline
// linkers (@+0xa20/+0xa1c); finally array-delete the actor array. Body-confirmed == PS2 ShutDownObject.
void cEventList::ShutDownObject()
{
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)

    int i;
    for (i = 11; i >= 0; i--)
        m_actors[i].Shutdown();

    for (i = eventCount - 1; i >= 0; i--)
        ((cEvEventObj *)events[i])->Teardown();

    for (i = eventCount - 1; i >= 0; i--)
        operator delete(events[i]);

    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    for (i = m_numSounds - 1; i >= 0; i--)
        ss->SfxRemoveSound(m_sounds[i].emitter);

    for (i = 1; i >= 0; i--) {
        m_linkers[i]->ShutDownObject();
        delete m_linkers[i];
    }

    delete[] m_actors;
}

// cEventList::GetActorSkeleton(int) const  (OG 0x004801a0, 0x13 bytes; PS2 0x2d8310) -- return the skeleton
// pointer of actor `actor` (the first field of its 0x94-byte record in the actor array @+0x6c).
void *cEventList::GetActorSkeleton(int actor) const
{
    return m_actors[actor].m_skeleton;
}

// cEventList::GetTriggerObject() const  (OG 0x004801e0, 0x15 bytes; PS2 0x2d8390) -- return the trigger
// object's skeleton. The trigger index @+0x68 is a slot into the actor array; when it names a real actor
// (<= 0xc) resolve it to that actor's skeleton (actor[idx][0]), otherwise return the raw index unchanged.
unsigned int cEventList::GetTriggerObject() const
{
    unsigned int idx = m_triggerIndex;
    if (idx <= 0xc)   // OG emits `cmp 0xc; ja` (idx>0xc skips), not `cmp 0xd; jae`
        idx = (unsigned int)m_actors[idx].m_skeleton;
    return idx;
}

// cEventList::IsRunning() const  (OG 0x004801c0, 0x20 bytes) — true while the event list is in any of
// its active states (1..4), tested as an explicit compare chain.
int cEventList::IsRunning() const
{
    int state = m_state;
    if (state == 1 || state == 2 || state == 3 || state == 4)
        return 1;
    return 0;
}

// cEventList::HasValidTriggerObject() const  (OG 0x00480200, 0x0b bytes; PS2 0x2d83e0) -- true when a trigger
// object index (@+0x68) has been set.
int cEventList::HasValidTriggerObject() const
{
    return m_triggerIndex != 0;
}

// cEventList::StartSound(int) const  (OG 0x0047fe40, 0x1c bytes; PS2 0x2d7ed0) -- play the sound of actor
// `actor`: fetch its sound emitter (the emitter-pointer array @+0x118 has a 0xa8-byte stride) and fire its
// play virtual (emitter vtable slot 13, byte 0x34).
void cEventList::StartSound(int actor) const
{
    m_sounds[actor].emitter->StartSound();
}

// cEventList::Start()  (OG 0x0047fd10, 0x82 bytes; PS2 0x2d7ca0) -- begin playback: run every actor's
// StartScript() hook (actor array @+0x6c, stride 0x94, count @+0x70), hand the level's viewport/camera-set id
// to the cinematic director, reset the fast-forward counters (@+0xa24/+0xa28), then for the two sub-objects
// @+0xa1c/+0xa20 clear the "active" flag bit2 of their +8 flag word.
// Three counted loops (PS2 twin); the shared zero register at +0xa24/+0xa28 comes from the middle one.
void cEventList::Start()
{
    cScriptActor *actor = m_actors;
    for (int i = 0; i < m_numActors; i++, actor++)
        actor->StartScript();

    int viewport = gpRaceData->m_players[m_racer->m_playerSlot].m_viewport;
    cCinematicDirector::Instance()->SetViewportState(viewport, 2);

    for (int j = 0; j < 2; j++)
        m_linkerSpeed[j] = 0;
    for (int k = 0; k < 2; k++)
        m_linkers[k]->m_State.SetSleepingUpdate(0);
}

// cEventList::End()  (OG 0x0047fda0, 0x5e bytes; PS2 0x2d7d90) -- end playback: run every actor's EndScript()
// hook walking the actor array BACKWARD (from the last actor down), then for the two sub-objects @+0xa1c/+0xa20
// set the "active" flag bit2 of their +8 flag word (if not already set).
void cEventList::End()
{
    cScriptActor *actor = &m_actors[m_numActors - 1];
    int i;
    for (i = 0; i < m_numActors; i++, actor--)
        actor->EndScript();
    for (i = 0; i < 2; i++)
        m_linkers[i]->m_State.SetSleepingUpdate(1);
}

// cEventList::UpdateActors(float)  (OG 0x0047fe00, 0x30 bytes; PS2 0x2d7e60) -- tick every actor: walk the
// actor array (@+0x6c, stride 0x94, count @+0x70) calling each cScriptActor::Update(dt).
void cEventList::UpdateActors(float dt)
{
    cScriptActor *actor = m_actors;
    int i = 0;
    if (m_numActors > 0) {
        do {
            actor->Update(dt);
            i++;
            actor++;
        } while (i < m_numActors);
    }
}

// cEventList::ProcessStateSparkyMenu(float)  (OG 0x0047f6a0, 0x34 bytes; PS2 0x2d71d0) -- per-frame update while
// the Sparky pop-up menu is open: tick the actors, and once the secondary manager leaves its menu states
// (its +0x58 is no longer 2/3/4) drop this list back to the playing state (2). Always returns 1 (still active).
// The PS2 twin keeps the menu test in a bool local (same shape as cLegoPauseController::UpdatePauseMode's
// secondaries + bool); the named manager pointer is what gives the OG its single-register load chain.
int cEventList::ProcessStateSparkyMenu(float dt)
{
    UpdateActors(dt);
    cSecondaryManager *secondaries = gTheGameManager.m_secondaryMgr;
    bool inMenu = secondaries->m_state == 2 || secondaries->m_state == 3 || secondaries->m_state == 4;
    if (!inMenu)
        m_state = 2;
    return 1;
}

// cEventList::UpdateObject(float)  (OG 0x0047f420, jump-table switch; PS2 0x2d6ea0) -- per-frame virtual: drive
// the list's state machine (state @+0x58). State 1 (just activated) runs Start(), advances to the playing
// state (2) and kicks the screen fade; states 2/3/4 delegate to the matching Process* handler and return its
// result; any other state does nothing (returns 0).
int cEventList::UpdateObject(float dt)
{
    switch (m_state) {
    case 1:
        Start();
        m_state = 2;
        gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(2, 0.0f);
        return 1;
    case 2:
        return ProcessStateActive(dt);
    case 3:
        return ProcessStateYesNo(dt);
    case 4:
        return ProcessStateSparkyMenu(dt);
    default:
        return 0;
    }
}

// cEventList::ProcessStateYesNo(float)  (OG 0x0047f630, 0x65 bytes; PS2 0x2d7140) -- per-frame update while a
// yes/no prompt is open: tick the actors; once the secondary manager's yes/no sub-menu closes
// (IsYesNoSubMenuActive()==0), read the choice -- a non-zero result means "yes": resume playing (state=2,
// +0xa3c=2); a zero result means "no": mark +0xa3c=3 and DeActivate the list; either way restore the NPC-text
// timer speed to 1.0. Always returns 1 (still active).
int cEventList::ProcessStateYesNo(float dt)
{
    UpdateActors(dt);
    cSecondaryManager *mgr = gTheGameManager.m_secondaryMgr;   // OG caches the singleton in a callee-saved reg across both calls
    if (mgr->IsYesNoSubMenuActive() == 0) {
        if (mgr->GetLastYesNoSubMenuResult() != 0) {
            m_state = 2;
            m_finish = 2;
        } else {
            m_finish = 3;
            DeActivate();
        }
        gTheGameManager.m_npcTextMgr->SetTimerSpeed(1.0f);
    }
    return 1;
}

// cEventList::EnterYesNoState()  (OG 0x00480060, 0x82 bytes; PS2 0x2d8190) -- switch the list into the yes/no
// prompt state: pop the yes/no sub-menu at screen point (0.5, 0.65) with no auto-timeout (all four trailing
// params = -1), set the state to 3, clear the four result/scratch slots (@+0xa2c..+0xa38), disable force-feedback
// effects, clear the fast-forward gate (@+0xa10), reset playback speed to 1.0, and stop the NPC-text timer. Superset
// of EnterSparkyMenuState (shared tail). PS2 confirmed.
void cEventList::EnterYesNoState()
{
    sPoint position(0.5f, 0.65f);
    gTheGameManager.m_secondaryMgr->StartYesNoSubMenu(position, 0, -1, -1, -1, -1);
    m_state = 3;
    m_yesNo.Clear();
    cTriggerManager::Instance()->SetFFEffectEnabled(0);
    m_ffState = 0;
    SetSpeed(1.0f);
    gTheGameManager.m_npcTextMgr->SetTimerSpeed(0);
}

// cEventList::EnterSparkyMenuState()  (OG 0x004800f0, 0x49 bytes; PS2 0x2d8240) -- switch the list into the
// "Sparky" pop-up-menu state: launch menu 0x2d on the secondary manager, set the state to 4, disable force-
// feedback effects, clear the fast-forward gate (@+0xa10), reset playback speed to 1.0, and stop the NPC-text
// timer.
void cEventList::EnterSparkyMenuState()
{
    gTheGameManager.m_secondaryMgr->StartMenu(0x2d);
    m_state = 4;
    cTriggerManager::Instance()->SetFFEffectEnabled(0);
    m_ffState = 0;
    SetSpeed(1.0f);
    gTheGameManager.m_npcTextMgr->SetTimerSpeed(0);
}

// cEventList::GetEventList(const char*)  (OG 0x0047f990, 0x6e bytes; PS2 0x2d76c0) -- static: scan the global
// registry of loaded event lists for the first matching name.
cEventList *cEventList::GetEventList(const char *name)
{
    for (int i = 0; i < m_numLoaded; ++i) {
        if (strcmp(m_pListsLoaded[i]->m_name.d, name) == 0)
            return m_pListsLoaded[i];
    }
    return 0;
}

// [inferred] name and placement: Destroy below has the code of this compare expanded in place (PS2 0x002d7580 has the
// same flag). Case-insensitive; 128 equal characters count as equal.
static inline int SameFileName(const sFileName &a, const sFileName &b)
{
    for (int i = 0; i < 128; i++) {
        char ca = a.name[i];
        char cb = b.name[i];
        if (ca >= 'a' && ca <= 'z') ca &= 0xdf;
        if (cb >= 'a' && cb <= 'z') cb &= 0xdf;
        if (ca != cb)
            return 0;
        if (a.name[i] == 0)
            return 1;
    }
    return 1;
}

// cEventList::Create(sFileName&)  (OG 0x0047f820, 0xec) -- static FIND-OR-CREATE factory. Scans the
// loaded-list stack for a list already carrying this name (case-insensitively, capped at 0x80) and
// returns it; otherwise allocates, constructs, initialises and pushes a new one.
// Byte-identical with the inlined SameFileName compare; PS2 0x002d73a0 keeps its result flag.
cEventList *cEventList::Create(sFileName &name)
{
    if (name.name[0] == 0)
        return 0;

    for (int i = 0; i < m_numLoaded; i++) {
        if (SameFileName(name, m_pListsLoaded[i]->scriptName))
            return m_pListsLoaded[i];
    }

    cEventList *e = new cEventList(name);
    e->m_State.SetFlag22(1);
    e->InitialiseObject();
    e->m_State.SetSleepingUpdate(1);
    m_pListsLoaded[m_numLoaded] = e;
    m_numLoaded++;
    return e;
}

// cEventList::Destroy(sFileName&)  (OG 0x0047f910, 0x79) -- static: if the TOP of the loaded-list stack
// carries this name, or the memory system's +0xc field is set, shut it down, delete it and pop.
void cEventList::Destroy(sFileName &name)
{
    if (name.name[0] != 0) {
        cEventList *top = m_pListsLoaded[m_numLoaded - 1];
        if (SameFileName(name, top->scriptName) || cMemorySystem::GetMemorySys()->field0c != 0) {
            top->ShutDownObject();
            delete top;
            m_numLoaded--;
        }
    }
}

// The list's cObject init block: PS2 LR2.MAP names it `init` (.bss, Scripted Event List.cpp); PC 0x00572de0,
// built at load time by the dynamic initializer 0x0047ef40: control 10, name "NoName", owner "".
static sInitCObject init(10, String24("NoName"), String24(""));

// cEventList::cEventList(sFileName&)  (OG 0x0047efa0, 0xd7; PS2 0x2d66a0) -- cObject base with eObjType(7)
// and the file-static init block; idle state, no actors/sounds/events, skip + fade-on-end enabled, the yes/no
// scratch cleared, the script's file name copied in, the list named "noname".
cEventList::cEventList(sFileName &name)
    : cObject(7, &init, 0), m_state(0), m_triggerIndex(0), m_numActors(0), m_numSounds(0),
      eventCount(0), m_endTime(0), m_skipEnabled(1), m_fadeOnEnd(1), m_cutScene(0), m_restoreRacer(0),
      m_restoreCamera(0), scriptName(name), m_name("noname"), m_continuationScript(0), m_jumpPoint(0)
{
}

// 0x0047f0a0 (PAL 0x002d6830). MSVC emits the scalar deleting destructor at 0x0047f080.
cEventList::~cEventList()
{
}

// A pending scripted event as ExecutePendingEvents sees it: a polymorphic object (vtable @+0) whose action is
// vtable slot 0, with its run-state at +4 (5 = "ready to fire this frame").
struct cPendingEvent {
    virtual void Fire();
    int   m_runState;   // +4  5 = ready to fire this frame
    float m_time;       // +8  timestamp on the script clock
};

// cEventList::ExecutePendingEvents()  (OG 0x0047f6e0, 0x45 bytes; PS2 0x2d7250) — walk the collected event array
// (@+0x5b8) from the current index (@+0x9bc) to eventCount (@+0x9b8); for every event whose state (@+4) is 5,
// fire it via vtable slot 0, advancing the index as we go. Index + count are re-read each iteration.
// Body-confirmed == PS2 cEventList::ExecutePendingEvents.
void cEventList::ExecutePendingEvents()
{
    if (m_eventCursor < eventCount) {
        do {
            cPendingEvent *ev = (cPendingEvent *)events[m_eventCursor];
            if (ev->m_runState == 5)
                ev->Fire();
            ++m_eventCursor;
        } while (m_eventCursor < eventCount);
    }
}

#include "SecondaryControls.h"      // cSecondaryControls::ReadButtons (0x0042b330), reached via the

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt5_5332d8 = 0.5f;   // 0x005332d8
static const float g_pt25_5332dc = 0.25f;   // 0x005332dc
static const float g_1pt25_5332e0 = 1.25f;   // 0x005332e0
static const float g_3_5332e4 = 3.0f;   // 0x005332e4
static const float g_negpt03333334_533338 = -0.033333335f;   // 0x00533338
                                    // cSecondaryManager singleton's controls object @+0x78

// cEventList::FlushPositionEvents()  (OG 0x0047f730, 0xf0 bytes) — PS2-INLINED, so it has no address in
// LR2.MAP; it is attested only as the address-less symbol `FlushPositionEvents__10cEventListFv`, owner
// "Scripted Event List.cpp" (`Fv` = no arguments, matching the decoded __fastcall f(this) exactly).
// Drain the collected-event array (@+0x5b8) from the cursor (@+0x9bc) up to the count (@+0x9b8) in one of
// TWO modes, chosen by comparing the script clock (@+0x9c4) against the position limit (@+0x9c0):
//   clock <= limit — a TIME-DRIVEN pump: fire events while the next one's timestamp (@+8) is already due,
//                    then poll the skip button and, on a fresh press, DeActivate the list.
//   clock >  limit — the list has over-run: fire EVERY remaining event at once, then DeActivate.
// The skip poll is an edge detector: @+0x9d0 latches 1 while the button is released, so a press only
// counts once; @+0xa3c records that the skip has been consumed.
// Both arms of the skip poll test the buttons themselves; VC6 drops the second test but keeps the spill (0x0047f7b1).
void cEventList::FlushPositionEvents()
{
    if (m_clock <= m_endTime) {
        while (m_eventCursor < eventCount) {
            cPendingEvent *ev = (cPendingEvent *)events[m_eventCursor];
            if (ev->m_time > m_clock)
                break;
            ev->Fire();
            ++m_eventCursor;
        }
        if (m_skipEnabled != 0) {
            unsigned int buttons =
                gTheGameManager.m_secondaryMgr->m_controls->ReadButtons() & 0x202;
            if (buttons == 0 && m_skipArmed == 0)
                m_skipArmed = 1;
            else if (buttons != 0 && m_skipArmed != 0) {
                if (m_finish == 0)
                    m_finish = 1;
                DeActivate();
            }
        }
    } else {
        while (m_eventCursor < eventCount) {
            cPendingEvent *ev = (cPendingEvent *)events[m_eventCursor];
            ++m_eventCursor;
            ev->Fire();
        }
        DeActivate();
    }
}

// The fast-forward curve's three thresholds. Read from the image: 0.25f is the hold time before FF
// engages, 1.25f the ramp length, 3.0f the top speed multiplier. They are REAL GLOBALS, not compiler
// pool entries -- the OG computes `3.0f - 1.0f` at RUNTIME (`fld [0x5332e4]; fsub [0x52f2d0]`) instead
// of folding it to 2.0f, which it could only fail to do if both operands are separate named objects.

// cEventList::ProcessFastForward(float&)  (OG 0x0047fe60, 0x122 bytes; PS2 0x002d7f00) — the press-and-hold
// fast-forward state machine, driven off bit 0 of the secondary controls. Three states at +0xa10 with a
// timer at +0xa18:
//   0 idle     -- a press starts the hold: state 1, timer 0.
//   1 holding  -- a release cancels back to 0; otherwise the timer accrues and, once past 0.25s, FF
//                 engages: state 2, timer 0, and the force-feedback effect is switched on.
//   2 fast-fwd -- a release restores state 0, switches the effect off and puts playback back to 1.0f;
//                 otherwise the timer accrues and drives a speed ramp from 1.0 up to 3.0 over 1.25s,
//                 which is applied BOTH to the caller's delta (by reference) and to the list's own speed.
void cEventList::ProcessFastForward(float &dt)
{
    cSecondaryControls *controls = gTheGameManager.GetSecondaryManager()->m_controls;   // [inferred, known only from the bytes (owner OK 24.12.2026)]
    int held = controls->ReadButtons() & 1;

    switch (m_ffState) {
    case 0:
        if (held != 0) {
            m_ffState = 1;
            m_ffTimer = 0.0f;
        }
        break;

    case 1:
        if (held == 0) {
            m_ffState = 0;
        } else {
            m_ffTimer += dt;
            if (m_ffTimer > g_pt25_5332dc) {
                m_ffState = 2;
                m_ffTimer = 0.0f;
                cTriggerManager::Instance()->SetFFEffectEnabled(1);
            }
        }
        break;

    case 2:
        if (held == 0) {
            m_ffState = 0;
            cTriggerManager::Instance()->SetFFEffectEnabled(0);
            SetSpeed(1.0f);
        } else {
            m_ffTimer += dt;
            float scale;
            if (m_ffTimer < g_1pt25_5332e0) {
                float u = m_ffTimer / g_1pt25_5332e0;
                scale = u * (g_3_5332e4 - 1.0f) + 1.0f;
            }
            else
                scale = g_3_5332e4;
            dt = scale * dt;
            SetSpeed(scale);
        }
        break;
    }
}

#include "Hud.h"         // cHUDManager::SetHUDArrowEnabled (0x004330c0) (reached as gTheGameManager.m_hudMgr, +0x88)
#include "LegoRacer.h"   // cLegoRacer::SetIgnoreControllerInputs (0x0044a550) + BeginCutScene (0x0044a4c0)

// The two constants the cut-scene branch selects between, read from the image. THEY ARE SPELLED
// ASYMMETRICALLY IN THE OG AND THAT IS SOURCE, NOT NOISE: 0x00533338 is ALREADY NEGATIVE in memory and is
// loaded straight (`fld`), while 0x005332d8 holds +0.5f and is NEGATED AT RUNTIME (`fld` + `FCHS`) -- so
// that arm's source writes `-k`.

// "A scripted event list is active" is cEventList::m_bAnyScriptActive (class static, EventList.h; LR2.MAP name).

// The menu manager singleton control returns to. [inferred] and .cpp-LOCAL: there is NO Menu.h in the
// tree -- src/menu/Menu.cpp carries FinishMenu as its own local view -- so a positional view here claims
// no layout the oracle has not given us.


// cEventList::Activate(cLegoRacer*, int)  (OG 0x0047fa00, 0x16f bytes; PS2 0x002d7750) — bind a loaded
// script to a racer and hand the game over to it. Two early-outs first: a pending jump-point world at
// +0xadc diverts to the foyer instead, and the racer must be in control mode 1 or nothing happens.
// Otherwise: state 2, remember the racer and its mode, reset the four playback counters, run at 1.0
// speed, give the script actor the racer's skeleton and mark that skeleton visible, and cache the
// cinematic viewport state for this racer's slot. Then either enter a cut-scene (HUD arrow off, controller
// input ignored, cut-scene camera, BeginCutScene) with the playback offset taking one of the two
// constants, or -- when +0x9e8 is zero -- zero the offset and Start() immediately. Finally the trigger
// manager is told a script is running, the menu is dismissed, any NPC text is removed, m_bAnyScriptActive goes
// to 1, and bit 2 of this->+8 is cleared.
void cEventList::Activate(cLegoRacer *racer, int a)
{
    int jumpPoint = m_jumpPoint;
    if (jumpPoint != 0) {
        gTheGameManager.m_foyerMgr->ActivateJumpPointScript(jumpPoint);
        return;
    }
    if (racer->m_i64 != 1)
        return;

    m_state = 2;
    m_racer = racer;
    m_racerMode = racer->m_cameraMode;
    m_eventCursor = 0;
    m_ffState = 0;
    m_finish = 0;
    m_skipArmed = 0;
    SetSpeed(1.0f);

    cSkeleton *skel = ((cLegoNormalRacer *)racer)->m_miniFig->skeleton;
    m_actors->SetSkeleton(skel);
    skel->m_State.SetFlag1(1);

    cCinematicDirector *dir = cCinematicDirector::Instance();
    int viewport = RaceData()->m_players[m_racer->m_playerSlot].m_viewport;   // [inferred, known only from the bytes (owner OK 24.12.2026)]
    m_viewportState = dir->GetViewportState(viewport);

    if (m_cutScene != 0) {
        gTheGameManager.m_hudMgr->SetHUDArrowEnabled(racer, 0);
        float offset;
        if (a != 0)
            offset = g_negpt03333334_533338;
        else
            offset = -g_pt5_5332d8;
        m_clock = offset;
        racer->SetIgnoreControllerInputs(1);
        racer->StopPlayerMoving(1);
        racer->BeginCutScene();
    } else {
        m_clock = 0;
        Start();
    }

    cTriggerManager::Instance()->m_State.SetSleepingRender(1);

    gTheGameManager.m_menuMgr->FinishMenu(1);
    gTheGameManager.m_npcTextMgr->RemoveNPCText();
    m_bAnyScriptActive = 1;

    m_State.SetSleepingUpdate(0);
}

#include "LegoNormalRacer.h"   // cLegoNormalRacer::SetModeDriving (0x00447990)

// The two spline linkers this class owns at +0xa1c/+0xa20. This used to be a TU-local view declared here
// (moved up so DeActivate could see it, with StartSplineLinker near the end also using it). It is now the
// CANONICAL header type because src/splinelinker/SplineLinker.cpp defines SetVelocity -- two definitions
// of one type is what tools/spine_audit.py counts as a dup. Names/signatures unchanged; the only added
// members are the data fields, and this TU only ever uses cSplineLinker through a POINTER, so no call
// site changes. MOVED UP from further down this file so DeActivate (below) can see it.
#include "SplineLinker.h"

// File-scope helper of this TU (__cdecl, one argument). NAME ATTESTED: PS2 DeActivate 0x2d79a0 calls
// OnFootHack__FP10cLegoRacer at exactly this point (the racerMode==2 arm), so FUN_00480340 = OnFootHack.
void OnFootHack(cLegoRacer *racer);   // 0x00480340

// cEventList::DeActivate()  (OG 0x0047fb70, 0x19f bytes; PS2 0x002d79a0) — the exact mirror of Activate:
// hand control back to the game. Flush anything still pending, restore the cinematic viewport state that
// Activate cached at +0x5c, drop the NPC text, End() the list, stop both spline linkers, and put playback
// back to 1.0. If a cut-scene was entered (+0x9e8), reverse it: give the controller back, leave the
// cut-scene camera, unfreeze and EndCutScene; fade if the finish state warrants it; and unless the list
// asked otherwise (+0x9ec) put the racer back into driving mode and restore its two camera targets.
// Finally the HUD arrow returns, force-feedback is switched off, state goes to 0, the trigger manager is
// told no script is running, m_bAnyScriptActive goes to 0, and bit 2 of this->+8 is SET -- Activate clears it.
void cEventList::DeActivate()
{
    ExecutePendingEvents();

    int viewport = RaceData()->m_players[m_racer->m_playerSlot].m_viewport;
    cCinematicDirector::Instance()->SetViewportState(viewport, m_viewportState);
    gTheGameManager.m_npcTextMgr->RemoveNPCText();
    End();

    for (int i = 0; i < 2; i++)
        m_linkers[i]->StopMotion();

    if (m_racer->m_camera != 0)
        m_racer->m_camOneShot = 1;

    SetSpeed(1.0f);

    if (m_cutScene != 0) {
        (m_racer)->SetIgnoreControllerInputs(0);
        m_racer->StopPlayerMoving(0);
        (m_racer)->FreezePlayer(0);
        (m_racer)->EndCutScene();

        int finish = m_finish;
        if (finish == 1 || finish == 3 || m_fadeOnEnd != 0)
            gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(2, 0);

        if (m_restoreRacer != 0) {
            m_racer->m_mobile->m_State.SetFlag1(0);
            if (m_racerMode != 2)
                ((cLegoNormalRacer *)m_racer)->SetModeDriving();
            else
                OnFootHack(m_racer);
            if (m_restoreCamera != 0) {
                m_racer->SetPosition(m_restorePos, 1);
                m_racer->SetOrientation(m_restoreQuat, 1);
            }
        }
    }

    gTheGameManager.m_hudMgr->SetHUDArrowEnabled(m_racer, 1);
    cTriggerManager::Instance()->SetFFEffectEnabled(0);
    m_state = 0;

    cTriggerManager::Instance()->m_State.SetSleepingRender(0);

    m_bAnyScriptActive = 0;

    m_State.SetSleepingUpdate(1);
}

#include "AnimMaster.h"   // cAnimMaster::InitAnimIntoSlot (0x004c55f0)

// OnFootHack(cLegoRacer*)  (OG 0x00480340, 0x20 bytes; PS2 OnFootHack__FP10cLegoRacer) — the on-foot counterpart of the SetModeDriving arm above:
// reach the racer's skeleton (racer->+0x1f4 -> +0x64), take its anim master (+0x1e4) and put "RUN_LOOP"
// back into slot 1. __cdecl with one argument, and its address falls inside this TU's own attested range,
// so it is a file-scope helper of Scripted Event List.cpp. Name from the PS2 call site in DeActivate.
void OnFootHack(cLegoRacer *racer)
{
    ((cLegoNormalRacer *)racer)->m_miniFig->skeleton->m_animMaster->InitAnimIntoSlot("RUN_LOOP", 1);
}

// THE FOUR INITIALISERS AT 0x00480370..0x004803e0 ARE NOT IN THIS TU -- MOVED TO
// src/events2/ScriptedEvents.cpp AT t1274.  They were placed here on the argument that the .data block
// at 0x00572f94.. is "this TU's constant block" because m_bAnyScriptActive is attested to Scripted Event
// List.cpp.  That argument is refuted: m_bAnyScriptActive has TEN .text consumers across SIX compilands
// (Pause Mode, Minifigs, Bonusgame AI, Car AI, Script Trigger, Scripted Event List), so it is an
// EXTERN, not a file-scope member, and adjacency in .data crosses a TU boundary exactly as freely as
// adjacency in .text does.  THIS TU'S OWN INITIALISER CLUSTER IS 0x0047ee40..0x0047ef40 and is
// complete: its pi+pi marker (0x0047ee40), its NoName placeholder (0x0047ee60) and its
// MF_IntoRunBlend (0x0047ee80).  A TU emits exactly ONE of each, and 0x00480370/0x00480390/0x004803b0
// are a SECOND of all three -- so they open the NEXT compiland, whose functions begin at 0x00480400
// (cSoundEvent::cSoundEvent, Scripted Events.cpp).
//
// m_bAnyScriptActive STAYS: it is written by Activate/DeActivate above, and the .data boundary between
// 0x00572f94 and 0x00572f98 mirrors the .text boundary between 0x00480340 and 0x00480370.


#include "CinematicDirector.h"      // cCinematicDirector::Instance + SetViewportReplaySpeed
#include "ScriptTriggerManager.h"   // cTriggerManager::Instance + SetFFSoundPitch (0x0047e7c0)
#include "NPCText.h"                // cNPCTextManager::SetTimerSpeed (receiver gTheGameManager.m_npcTextMgr)
#include "GameData.h"               // gpRaceData @0x0053e3c0
#include "Foyer.h"                  // g_fadeHost @0x005544a0
#include "ScreenFades.h"            // cEffectScreenFades (the fader's real class; m_speed @+0x14)
#include "ScriptedEvents.h"         // cScriptedEvent (m_time, Stretch): the objects in events[]

// [inferred] declared-only view of cSplineLinker: this TU drives its velocity, and StartSplineLinker
// starts/stops one of the two linkers (@+0xa1c/+0xa20).
struct cSpline;          // opaque spline (passed straight through)
struct cGeneralMobile;   // opaque mobile (passed straight through)
// (cSplineLinker's view moved above cEventList::DeActivate earlier in this file.)


// cEventList::SetSpeed(float)  (OG 0x0047ff90, 0xc3; PS2 SetSpeed__10cEventListFf 0x2d8080) --
// body-confirmed. Publish a new replay speed everywhere: store it (+0xa14), retime this list's
// viewport in the cinematic director, publish the global scalar, retime every sub-event
// (+0x118, stride 0xa8, count +0x5b4), then the trigger manager's force-feedback pitch, the NPC
// text crawl, both spline linkers (+0xa1c/+0xa20 with per-linker base velocities at +0xa24/+0xa28)
// and the fade host's timer.
void cEventList::SetSpeed(float speed)
{
    m_speed = speed;
    int viewport = RaceData()->m_players[m_racer->m_playerSlot].m_viewport;
    cCinematicDirector::Instance()->SetViewportReplaySpeed(viewport, speed);
    cScriptActor::m_Speed = speed;
    for (int i = 0; i < m_numSounds; i++)
        m_sounds[i].emitter->SetPitch(speed);
    cTriggerManager::Instance()->SetFFSoundPitch(speed);
    gTheGameManager.m_npcTextMgr->SetTimerSpeed(speed);
    int i2 = 0;
    do {
        m_linkers[i2]->SetVelocity(m_linkerSpeed[i2] * m_speed);
        i2++;
    } while (i2 < 2);
    gTheGameManager.m_secondaryFxMgr->m_effect->m_speed = speed;
}

// cEventList::StartSplineLinker(int, cGeneralMobile*, cSpline*, int, float)  (OG 0x00480140, 95B; PS2
// 0x002d82b0) -- drive spline linker `idx` (one of the two @+0xa1c/+0xa20). A non-zero velocity `v` records
// it as the linker's base velocity (@+0xa24/+0xa28) and starts the linker moving `mobile` along `spline` at
// v scaled by this list's current replay speed (+0xa14); a zero velocity stops the linker.
void cEventList::StartSplineLinker(int idx, cGeneralMobile *mobile, cSpline *spline, int a, float v)
{
    if (v != 0.0f) {
        m_linkerSpeed[idx] = v;
        m_linkers[idx]->StartMotion(
            spline, mobile, a, v * m_speed);
        return;
    }
    m_linkers[idx]->StopMotion();
}

// cEventList::PushEvents(float, float)  (OG 0x00480210, 0x51 bytes; PS2 0x002d83f0) -- delay every event from time
// `from` on by `by`, and the end of the list with them.
void cEventList::PushEvents(float from, float by)
{
    int first = FindEventWithTime(from);
    if (first != -1) {
        for (int i = first; i < eventCount; i++) {
            cScriptedEvent *event = (cScriptedEvent *)events[i];
            event->SetTime(event->GetTime() + by);
        }
    }
    m_endTime += by;
}

// cEventList::FindEventWithTime(float)  (OG 0x00480300, 0x38 bytes; PS2 0x002d8570) -- index of the first event at or
// after `time`, -1 if there is none.
int cEventList::FindEventWithTime(float time)
{
    for (int i = 0; i < eventCount; i++) {
        if (((cScriptedEvent *)events[i])->m_time >= time)
            return i;
    }
    return -1;
}

// cEventList::StretchEvents(float,float,float)  (OG 0x00480270, 0x89 bytes; PS2 0x002d8470) -- from the event
// at `start` up to (not including) the first one at or after `oldEnd`, rescale each event's time from
// [start, oldEnd) into [start, newEnd) and let the event stretch its own durations by the same factor.
void cEventList::StretchEvents(float start, float oldEnd, float newEnd)
{
    int i = FindEventWithTime(start);
    if (i == -1)
        return;
    float scale = (newEnd - start) / (oldEnd - start);
    cScriptedEvent *event = (cScriptedEvent *)events[i];
    float time = event->GetTime();
    while (time < oldEnd) {
        event->SetTime((time - start) * scale + start);
        event->Stretch(scale);
        if (++i >= eventCount)
            break;
        event = (cScriptedEvent *)events[i];
        time = event->GetTime();
    }
}

// cEventList::ProcessStateActive(float)  (OG 0x0047f4b0, 0x178 bytes; PS2 0x002d6f50) -- the script clock starts
// negative (a pre-roll). While it is, count it up; the frame it reaches zero, remember where the racer was (if
// the camera is to be restored), put the racer -- and, for a racer restore, its vehicle -- on the start
// markers, freeze the player and fade in. Afterwards: fast-forward handling, advance the clock, tick the
// actors and flush the position events.
int cEventList::ProcessStateActive(float dt)
{
    if (m_clock < 0.0f) {
        m_clock += dt;
        if (m_clock < 0.0f)
            return 1;
        if (m_restoreCamera) {
            m_restorePos = *m_racer->GetPosition();
            m_restoreQuat = *m_racer->GetOrientation();
        }
        m_racer->SetPosition(m_racerStart->m_position, 0);
        m_racer->SetOrientation(m_racerStart->m_orientation, 0);
        m_racer->FreezePlayer(1);
        if (m_restoreRacer) {
            if (m_racerMode != 2)
                ((cLegoNormalRacer *)m_racer)->SetModeStanding();
            cGeneralMobile *mobile = m_racer->m_mobile;
            mobile->SetPosition(m_mobileStart->m_position);
            mobile->SetOrientation(m_mobileStart->m_orientation);
            mobile->m_State.SetFlag1(1);
        }
        gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(1, 0);
        m_state = 1;
        return 1;
    }
    ProcessFastForward(dt);
    m_clock += dt;
    UpdateActors(dt);
    FlushPositionEvents();
    return 1;
}
