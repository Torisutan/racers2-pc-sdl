
#include "Object.h"   // cObject::RealDtor 0x004a2ed0 (the real base destructor body)
// Demo Mode.cpp - cDemoManager (the attract-mode / demo-playback state machine). PS2 twin Demo Mode.cpp /
// cDemoManager. A cObject subclass; UpdateObject dispatches to StateMenu/StateCountdown/StateActive by the
// current state. PC cluster ~0x406bb0-0x407xxx (located via ps2_correlate: StateActive @0x00406bb0, which
// reads the game-mode global DAT_00554450 == 4). Backend base.

#ifndef DEMOMODE_H
#define DEMOMODE_H
#include "LayoutCheck.h"

// The demo-timeout reset value (45.0f) lives in a file-scope global; PC copies it into the timer field as
// a plain float assignment (integer mov of the bit pattern), where PS2 used the 0x42340000 immediate.

// Receiver view for the on-screen countdown text the demo owns @+0x64 (a cTextString); only its Free()
// teardown is reached from this TU, so a declared-only view emits a masked-reloc thiscall CALL.
#include "Overlay.h"   // cTextString::Free 0x004b3920 (the former cTextString)

// The story/jump-point session singleton (pointer @0x0053e3c0). StartDemoRace pokes its race-setup fields:
// +0 (=0), +8 (=8, a race-type tag), +0xc/+0x10 (the selected demo's track data). Cross-TU DAT view; other
// TUs declare their own `gpRaceData` view of the same global (StoryControl.h / BattleManager.h / Foyer.h).
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

// The demo playlist @0x0053e390: entries of 2 dwords (track data) indexed by the rolling demo counter @+0x5c
// (advanced mod 5 each race).
struct sDemoEntry { int a, b; };
extern sDemoEntry Demos[];   // 0x0053e390

// Front-end singletons StartDemoRace kicks: the secondary (overlay) manager @0x00554470 starts the race, the
// cMENU manager @0x005544a8 tears the menu down. Declared-only views -> masked-reloc thiscalls.
#include "Secondaries.h"   // cSecondaryManager spine + g_secondaryManager (0x00554470)
// g_menuManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// --- cDemoManager::StateActive globals (declared-only views; each TU declares its own) ---
#include "Overlay.h"   // cTextString + cOverlayManager + sTextStringProps (spine owner: Overlay.cpp)
// The overlay manager is an OBJECT AT 0x00655228, not a pointer to one: StateActive sets its receiver with
// `mov ecx,0x655228` (the immediate itself). Declaring it as a pointer would emit `mov ecx,[imm]` — one
// dereference too many. See the global-singleton lever.
#include "RaceControl.h"   // cRaceManager (m_state @+0x58: 3 = the phase the demo caption is shown in)
#include "Font.h"   // cLegoFontManager (the caption font is m_fonts[1])

// cDemoManager's own vtable @0x0052f4c0 is compiler-generated from the class (single inheritance: cDemoManager : cObject).

struct cDemoManager : cObject {
    // --- data (cObject base 0x58). Names [inferred] from the Demo Mode.cpp bodies. ---
    int          m_state;       // +0x58  0 asleep, 1 countdown, 2 active, 3 menu (UpdateObject dispatch)
    int          m_demoIndex;   // +0x5c  rolling playlist index into Demos[] (StartDemoRace, mod 5)
    float        m_timer;       // +0x60  idle countdown (reset to gDemoTimerReset = 45.0f)
    cTextString *m_caption;     // +0x64  on-screen demo caption (StateActive creates, Sleep/StartTimer free)
    int          m_unk68;       // +0x68  no Demo Mode.cpp body uses it; both platforms allocate 0x6c bytes [unknown]
    cDemoManager();             // 0x00406ab0 (PS2 0x00350e10)
    // State handler for the "menu" phase: a no-op that keeps the demo alive (returns 1 = continue).
    int  StateMenu(float dt);   // 0x00406cd0 (PS2 0x00351190) -- return 1
    // Reset the demo-idle countdown timer @+0x60 to gDemoTimerReset (45.0f).
    void ResetTimer();          // 0x00406dc0 (PS2 0x003512f0)
    // Arm the countdown (timer=45.0f, state@+0x58=1) and drop any live countdown text @+0x64.
    void StartTimer();          // 0x00406d90 (PS2 0x003512a0)
    // Twin of StartTimer, but parks the state @+0x58 = 0 (stored LAST, after the text teardown).
    void Sleep();               // 0x00406d60 (PS2 0x00351250)
    // Kick off the next demo race: copy the current playlist entry into the session, start the race and
    // finish the menu, then advance the demo counter (mod 5) and enter the active state.
    void StartDemoRace();       // 0x00406ce0 (PS2 0x003511a0)
    // State dispatch (vtable UpdateObject): route by state@+0x58 to the phase handler; state 0/other = no-op.
    int  UpdateObject(float dt);           // 0x00406b30 (PS2 0x00350f50)
    int  StateCountdown(float dt);         // 0x00406b80 (FP timer; declared-only here)
    int  StateActive(float dt);            // 0x00406bb0 (declared-only here)
    virtual ~cDemoManager();               // 0x00406b20 (+ compiler-generated ??_G 0x00406b00)
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    void InitialiseObject();                       // PS2 0x00350f30
    void ShutDownObject();                         // PS2 0x00350f40
};

LR2_CHECK((unsigned)&((cDemoManager *)0)->m_state == 0x58);
LR2_CHECK(sizeof(cDemoManager) == 0x6c);
LR2_CHECK((unsigned)&((cDemoManager *)0)->m_caption == 0x64);

void operator delete(void *p);   // 0x004a41b0

#endif // DEMOMODE_H
