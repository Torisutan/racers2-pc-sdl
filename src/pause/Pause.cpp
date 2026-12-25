// Pause.cpp -- cPauseMode, the global pause-mode game object (LR2, PC).
// Cluster 0x4bb670-0x4bb9b0 (fresh vein; picked from pick_next_tu 0x4bb670/0x4bb8f0 runs).
// Anchored by the "Global Pause Mode" name string (0x54a3c8) fed to the ctor + vtable @0x5360d0.
// PS2 oracle: Pause.cpp / class cPauseMode (SetTimeBlock(float), IsPauseTimeBlockOn() named there).
// A single global instance lives at 0x679f88; the __fastcall free wrappers forward to it. Backend base.
//
// Layout (fields observed here; base cGameMode occupies +0x00..+0x57, vtable ptr @+0x00):
//   +0x58 active flag         +0x5c pauseCb valid   +0x60 unpauseCb valid   +0x64 pauseCb obj
//   +0x68 unpauseCb obj       +0x6c snapshot time   +0x70 time-block expiry  +0x74 interface ptr

#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "Timing.h"
#include "InputManager.h"   // g_inputManager @0x00549e80 (Reset = slot 0)
#include "Pause.h"   // cPauseMode spine (this TU owns the pause-mode methods; bodies below)
#include "MathsConstants.h"


// The shared 0.0f pool constant @0x0052f2f0. Kept as an EXTERNAL scalar (not a literal 0.0f) so the
// compare emits FCOMP [mem] exactly as the OG does, not an FLDZ/FTST fold.
// This TU used to spell it `g_pauseTimeEpsilon` and, worse, declared it `const` -- MSVC mangles
// `const float` as `@@3MB` vs `@@3MA`, so that was a THIRD symbol on the address even though two other
// TUs already had their own names for it (link-closure alias collapse, 2026-07-30). Non-const now, so
// all three consumers name one symbol; extern-with-no-initialiser still cannot be constant-folded.

// cPauseMode::cPauseMode(sInitCObject*)  (OG 0x004bb6f0, 0x46; PS2 ctor inlined into its static init) --
// the global pause-mode object: a cObject of type 9 with no physics body, every own field cleared and the
// time block disarmed (-1.0f). The OG builds the by-value eObjType straight in the outgoing slot
// (`push ecx / mov ecx,esp / push 9 / call eObjType::eObjType`).
cPauseMode::cPauseMode(sInitCObject init)
    : cObject(9, &init, 0),
      m_active(0), m_pauseRequest(0), m_unpauseRequest(0), m_pausingObj(0), m_restoreSounds(0), m_lastTime(0), m_timeBlock(-1.0f), m_controller(0)
{
}

// The global pause-mode object (LR2.MAP: gPauseMode, Pause.cpp). Its compiler-generated dynamic initializer is
// 0x004bb660 (construct 0x004bb670 + atexit registration 0x004bb6d0 of the teardown 0x004bb6e0). The descriptor:
// ctl 10, name `Global Pause Mode` (0x0054a3c8), no owner ("" @0x00553888) -- the owner temporary is built first.
#include "InitCObject.h"
cPauseMode g_pauseMode(sInitCObject(10, String24("Global Pause Mode"), String24("")));   // 0x00679f88

// cPauseMode::RegisterPMController(cPauseModeController*) (PC 0x004bb740).
void cPauseMode::RegisterPMController(cPauseModeController *c)
{
    m_controller = c;
}

// cPauseMode::UnregisterPMController(cPauseModeController*) (PC 0x004bb750): the argument is not checked.
void cPauseMode::UnregisterPMController(cPauseModeController *)
{
    m_controller = 0;
}

// FUN_004bb760 -- register the pause callback object; raise its valid flag @+0x5c.
void cPauseMode::PauseGame(cObject *obj)
{
    m_pauseRequest = 1;
    m_pausingObj = obj;
}

// FUN_004bb780 -- register the unpause callback object; raise its valid flag @+0x60.
void cPauseMode::UnpauseGame(int restoreSounds)
{
    m_unpauseRequest = 1;
    m_restoreSounds = restoreSounds;
}

// FUN_004bb970 -- drop the pause callback (clear its valid flag).
void cPauseMode::CleanupPossiblePauseLock()
{
    m_pauseRequest = 0;
}

// FUN_004bb8f0 -- arm a time block: expiry = now + dt.
// ---------------------------------------------------------------------------------------------
// UpdatePauseMode scaffolding. Every piece below was ALREADY modelled elsewhere in the tree; nothing
// here is invented.
#include "SoundInterface.h"          // cSoundInterface::GetSoundSystem(int) @0x004af2f0
#include "ControlInterface.h"
#include "GameControl.h"
#include "ObjectControl.h"
#include "BuilderCommon.h"           // gOverlayManager (cOverlayManager @0x00655228) -- UpdatePauseMode


// 0x004bb7a0 / 0x004bb7f0 -- the two one-shot callback dispatchers. Both are NULLARY THISCALLS on
// cPauseMode (the OG leaves the entry `this` in ecx and calls straight through), and both are reached
// ONLY from UpdatePauseMode. ADDRESS-NAMED on purpose: neither is attested. Declared on cPauseMode in
// include/Pause.h since 2026-12-04 (was a .cpp-local cPauseModeDispatch view); the +0x74 object is the
// header's cPauseInterface (merged the old cPauseTickListener / cPauseBeginListener views).

// cPauseMode::UpdatePauseMode()  (OG 0x004bb850, 0x9d bytes, BARE `ret` at 0x004bb8ec -- nullary
// thiscall -- then THREE `90`, with SetTimeBlock at 0x004bb8f0) -- the per-frame pause tick. Fire the
// two pending one-shot callbacks, and if pause mode is active, advance the clock snapshot, hand the
// delta to the interface object, and pump the sound system.
//
// **THIS WAS THE LAST HOLE IN src/pause (10 rows, all DONE). Decoded in 35c and banked IDENTIFIED
// before it was written; the decode is in the row's `match` field verbatim.**
//
// **THE FUNCTION-LOCAL STATIC IS THE WHOLE REASON THIS WAITED.** VC6 emits it as: test bit 0 of the
// guard byte at 0x006ff500, and on the 0->1 edge set the bit, run the ctor on the object at 0x006ff520,
// and register the dtor thunk 0x004038d0 with atexit 0x00519f5e. **A function-local static emits that
// guard AT THE POINT OF DECLARATION (33m), so the declaration has to sit exactly where the guard test
// appears -- after the listener call, before the sound pump.** src/bonusgame/BonusGamesCommon.cpp
// already carries the identical construct on the SAME guard byte and the SAME object, which is what
// identified the class: the ctor 0x004a3810 is an ICF fold of cGameLoopTimeController::ResetTimer, so
// both spellings target one address. **The matcher masks call reloc operands, so a green score does NOT
// prove the reloc resolves where the OG's does -- the CONSTRUCT is what is being matched.**
//
// **THE LITERAL 1 IS WRITTEN AT ALL THREE SITES, NOT SHARED.** The OG keeps it in ebx and reuses it as
// the `== 1` comparand twice, the guard bit, and the pushed argument to GetSoundSystem; per 34b/34c/34r
// that CSE is the compiler's to make, not the source's.
void cPauseMode::UpdatePauseMode()
{
    if (m_pauseRequest == 1) {
        m_pauseRequest = 0;
        Fn4bb7a0();
    }
    if (m_unpauseRequest == 1) {
        m_unpauseRequest = 0;
        Fn4bb7f0();
    }
    if (m_active == 0)
        return;

    // `fld st0` duplicates the clock read so ONE call feeds both the delta and the new snapshot.
    float now = GetCurrentTimeInSeconds();
    float delta = now - m_lastTime;
    m_lastTime = now;

    if (m_controller != 0)
        m_controller->UpdatePauseMode(delta);

    cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem((int)cGameLoopTimeController::GetLoopTimeController().m_f4);
}

void cPauseMode::SetTimeBlock(float dt)
{
    m_timeBlock = GetCurrentTimeInSeconds() + dt;
}

// FUN_004bb910 -- is the time block still active? Expires (and disarms) once now passes the window.
int cPauseMode::IsPauseTimeBlockOn()
{
    if (m_timeBlock < 0.0f)
        return 0;
    float now = GetCurrentTimeInSeconds();
    if (now < m_lastTime) {
        m_timeBlock = -1.0f;
        return 0;
    }
    if (m_timeBlock < now) {
        m_timeBlock = -1.0f;
        return 0;
    }
    return 1;
}

// cPauseModeController::Initialise() (PC 0x004bb980, PS2 0x2da7a0)
void cPauseModeController::Initialise()
{
    g_pauseMode.RegisterPMController(this);
}

// cPauseModeController::ShutDown() (PC 0x004bb990, PS2 0x2da7b0)
void cPauseModeController::ShutDown()
{
    g_pauseMode.UnregisterPMController(this);
}

// cPauseModeController::BeginPauseMode(cObject*) (PC 0x004bb9a0, PS2 0x2da7c0)
void cPauseModeController::BeginPauseMode(cObject *obj)
{
    m_pausedObj = obj;
}

// cPauseModeController::EndPauseMode() -- folded by the linker onto the identical 0x005075d0.
void cPauseModeController::EndPauseMode()
{
    m_pausedObj = 0;
}

// cPauseModeController::UpdatePauseMode(float)  (OG 0x004bb9b0, 0x12 bytes; PS2 0x2da7e0) -- while paused only the
// overlay manager keeps running: the twin is a single tail call cOverlayManager::UpdateObject(&gOverlayManager, dt).
void cPauseModeController::UpdatePauseMode(float dt)
{
    gOverlayManager.UpdateObject(dt);
}
// cPauseMode::Fn4bb7a0()  (OG 0x004bb7a0, 0x50 bytes) -- THE PAUSE-APPLY DISPATCHER, the first of
// the two one-shot callbacks UpdatePauseMode fires. **THE NAME AND THE DECLARATION WERE ALREADY IN THIS
// FILE** (a cPauseModeDispatch view in 34x/34z; on cPauseMode since 2026-12-04): address-named on purpose, because nothing
// attests it -- the PS2 inlines this body into UpdatePauseMode, exactly like RegisterPMController.
//
// FIFTEEN bytes of 0x90 leading filler (UnpauseGame ends 0x004bb791); ends `c3` at +0x4f, so the CODE
// EXTENT is 0x50. **THE 0xa3 HOLE HOLDS TWO FUNCTIONS** -- the release dispatcher Fn4bb7f0 is the second.
//
// What it does: snapshot the clock into +0x6c, tell the pause interface at +0x74 that the object at +0x64
// is entering pause (its vtable slot 2), disable the control interface, mute the sound system, silence the
// input manager, and finally raise the active flag +0x58. **EVERY FIELD IT TOUCHES IS ALREADY MODELLED IN
// include/Pause.h**, so nothing new was added to the spine; the receiver is a cPauseMode reached through
// the view, so the fields come off a base cast.
//
// The three undeclared vtable slots use TU-LOCAL placeholder-virtual views rather than widening a shared
// header: SoundInterface.h's cSoundSystem view already has a `vp11()` at this exact slot but declares it
// nullary, and giving it the argument here would re-gate that header's whole closure for one call.
// The control interface is the real g_controlInterface (GameControl.h) and its PS2-attested
// cControlInterface::SetPaused (0x004b8f40). 0x00549e80 stays the address-anchored input-manager view.

void cPauseMode::Fn4bb7a0()
{
    m_lastTime = GetCurrentTimeInSeconds();

    if (m_controller != 0)
        m_controller->BeginPauseMode(m_pausingObj);

    g_controlInterface->SetPaused(1);
    cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(1);
    g_inputManager->Reset(0);   // cInputManager slot 0

    m_active = 1;
}

// cPauseMode::Fn4bb7f0()  (OG 0x004bb7f0, 0x53 bytes) -- THE PAUSE-RELEASE DISPATCHER, second
// occupant of the same 0xa3 hole and the mirror of Fn4bb7a0 above. Entry is at 0x004bb7f0 with NO leading
// filler (Fn4bb7a0 ends exactly there); ends `c3` at +0x52, so the CODE EXTENT is 0x53, followed by 13
// bytes of 0x90 before UpdatePauseMode at 0x004bb850.
//
// **IT IS NOT A MIRROR IMAGE -- THREE THINGS DIFFER, AND ALL THREE ARE IN THE BYTES:**
//   * the interface notification is vtable **slot 3** (+0x0c) and takes **NO argument**, where the apply
//     half calls slot 2 with the +0x64 object;
//   * the control-interface / sound / input calls pass the INVERTED flag (0, 0, 1 vs 1, 1, 0);
//   * **the sound and input restores sit behind a SECOND guard on +0x68** (the unpause-callback object)
//     that the apply half does not have -- so a release with no registered unpause object still clears
//     the active flag and re-enables control, but leaves sound and input alone.
// The clock snapshot into +0x6c and the trailing `[esi+0x58] = 0` are the only parts that mirror exactly.
void cPauseMode::Fn4bb7f0()
{
    m_lastTime = GetCurrentTimeInSeconds();

    if (m_controller != 0)
        m_controller->EndPauseMode();

    g_controlInterface->SetPaused(0);

    if (m_restoreSounds != 0) {
        cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
        g_inputManager->Reset(1);
    }

    m_active = 0;
}


// PS2 0x002da580. The same code as cLegoCheatDetector::GetCurrentTimeInSeconds, both are at 0x00434150.
float cPauseMode::GetCurrentTimeInSeconds()
{
    unsigned int sec, usec;
    gpTimer()->GetTimeInMicroSeconds(&sec, &usec);
    return (float)((int)(sec * 1000000 + usec)) / 1000000.0f;
}
