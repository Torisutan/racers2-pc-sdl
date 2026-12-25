#ifndef LR2_SECONDARYCONTROLS_H
#define LR2_SECONDARYCONTROLS_H
#include "LayoutCheck.h"

// Secondary Controls.cpp -- cSecondaryControls, the multi-controller (secondary/co-op) input aggregator.
// PS2 twin: Secondary Controls.cpp. Layout: an active-mask bitset @+0x00, then a per-controller
// sEdgeControlData array (each 0x10 bytes) starting at +0x04. Canonical home for the type (was defined
// locally in src/control/SecondaryControls.cpp; relocated here 2026-07-21 so cSecondaryManager can call it
// cross-TU). Method bodies live in SecondaryControls.cpp.
#include "ControlData.h"       // cControlData
#include "EdgeControlData.h"   // sEdgeControlData (0x10: buttons / buttonEdge / analog / analogEdge)

struct cSecondaryControls {
    unsigned int     m_activeMask;   // +0x00  (bit n set => controller n active)
    sEdgeControlData m_edge[4];      // +0x04  per-controller decoded frame (ReadSecondaryControllerData fills)
    cControlData     m_ctrl3Raw;     // +0x44  [inferred] controller 3's raw frame, cached as-is

    // In place in cSecondaryManager::InitialiseObject 0x00427080, with the edge frames and a call of
    // cControlData::ClearData 0x00427470 (PS2 inlines it too)
    cSecondaryControls() : m_activeMask(0) {}
    void  Initialise();                      // FUN_0042af70 (PS2 0x32b0d0) -- detect + seed default mappings
    void  AddNewControllers();               // port only
    void  MapController(int i);              // port only: part of Initialise
    ~cSecondaryControls() {}   // inline and empty [inferred]: cSecondaryManager::ShutDownObject tests the pointer before each delete
    void  ShutDown();                        // 0x00479030 [declared-only] empty, ICF-folded
    int   IsControllerActive(int n) const;   // FUN_0042b200 (PS2 0x32b4e0) -- int return: callers test eax
    void  SetControllerActive(int n);        // FUN_0042b1e0 (PS2 0x32b4c0)
    struct sEdgeControlData *GetEdgeControlData(int n);         // FUN_0042b2b0 (PS2 0x32b6d0)
    int   AnyControllerActivity();           // FUN_0042b2c0 (PS2 0x32b6e0)
    unsigned int GetPauseButton(int deviceType) const;  // FUN_0042b370 (PS2 0x32b890)
    void  ReadSecondaryControllerData(unsigned int mask);  // FUN_0042b220 (PS2 0x32b5b0)
    unsigned int ReadButtons();              // FUN_0042b330 (PS2 0x32b750)
    // 0x0042b300, 0x25 bytes. NAME ATTESTED: LR2.MAP line 12362 gives
    // KeyboardPauseButtonPressed__18cSecondaryControlsFv in Secondary Controls.cpp -- it appears
    // ONLY in the mangled section, which is why a scan of the demangled listing missed it. Zero
    // args matches the plain `c3` terminator, and the body matches the name: bail unless keyboard
    // device 2 is active, read it, then return the +0x28 bit 6.
    int   KeyboardPauseButtonPressed();      // 0x0042b300 (mangled-section attested)
    int   AreControllersPresent(int count);   // PS2 0x0032b500, PC 0x00406cd0 (folded)
};
LR2_CHECK((unsigned)&((cSecondaryControls *)0)->m_edge == 0x04);
LR2_CHECK((unsigned)&((cSecondaryControls *)0)->m_ctrl3Raw == 0x44);

// Pause-button code tables, indexed by device (joystick slot 6, keyboard slot 10). NAMES ATTESTED: LR2.MAP
// SecKeyboardMappings (44 B) / SecJoystickMappings (28 B, on PC 36), .rodata of Secondary Controls.cpp.
extern unsigned int SecJoystickMappings[9];    // 0x0053060c
extern unsigned int SecKeyboardMappings[11];   // 0x005305e0

#endif // LR2_SECONDARYCONTROLS_H
