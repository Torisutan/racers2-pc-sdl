// SecondaryControls.cpp -- cSecondaryControls, the multi-controller (secondary/co-op) input aggregator.
// PS2 twin: Secondary Controls.cpp. Anchored on PC via cCarBuilderManager::Update (0x468350), whose input
// loop calls IsControllerActive/GetEdgeControlData on its cSecondaryControls* arg. Layout: an active-mask
// bitset @+0x00, then a per-controller sEdgeControlData array (each 0x10 bytes) starting at +0x04.
// Backend base.

#include "SecondaryControls.h"   // cSecondaryControls — canonical home (this TU owns the method bodies)
#include "MathsConstants.h"

// Pause-button code tables, indexed by device (joystick slot 6, keyboard slot 10). Also walked by
// Initialise to seed the default per-device mappings (joystick 0x530604..0x53062f, keyboard 0x5305e0..).
// DEFINED HERE: LR2.MAP attests both tables as objects of THIS compiland --
//   0038C0E0 44 .rodata SecKeyboardMappings (Secondary Controls.cpp)   = 11 dwords
//   0038C110 28 .rodata SecJoystickMappings (Secondary Controls.cpp)   =  7 dwords
// The PC lays them out in the same order, back to back, in .rdata: keyboard at 0x005305e0 (44 B),
// joystick at 0x0053060c (28 B). Both are read out of the image at those addresses; .rdata, and
// neither has a WRITE xref, so these are link-time constants:
//   keyboard = {203, 205, 200, 208, 28, 1, 80, 72, 75, 77, 1}
//   joystick = {0, 4, 5, 2, 6, 7, 8}
// GetPauseButton reads keyboard slot 10 / joystick slot 6. The keyboard entries read as input
// codes [inferred]: 203/205/200/208 are the extended arrow keys, 28 Enter, 1 Escape, and
// 72/75/77/80 are the ASCII codes H/K/M/P.
// The joystick case of the mapping loop reads nine entries. The PS2 has seven; on PC the pair {1, 3} follows at 0x00530628 and
// belongs to the table here, so that the loop does not read past its end.
unsigned int SecJoystickMappings[9]  = { 0, 4, 5, 2, 6, 7, 8, 1, 3 };                      // 0x0053060c
unsigned int SecKeyboardMappings[11] = { 203, 205, 200, 208, 28, 1, 80, 72, 75, 77, 1 };   // 0x005305e0


// cControllerMapper -- one input mapping slot (24 bytes / 6 ints). Mirrors include/ControlGeneric.h.
#include "ControllerMapper.h"   // cControllerMapper spine (0x18-byte input-mapping record)

// Device resolver singleton @0x549e80 -- vtable slot 4 (+0x10) resolves a (hwId, kind) to a live
// controller id (nonzero => that device is present).
#include "InputManager.h"   // g_inputManager @0x00549e80 -- GetDevice (virtual slot 4)
#include "ControlGeneric.h"   // cController (GetController result; isNull @+0x174)

// sEdgeControlData::CalculateEdgeValues (reconstructed in ControlGeneric.cpp) folds a raw frame into edge data.
#include "EdgeControlData.h"   // sEdgeControlData spine (shared with ControlGeneric.h); oracle CalculateEdgeValues(cControlData&)
#include "GameControl.h"

// cSecondaryControls::SetControllerActive(int)  (OG FUN_0042b1e0) -- mark controller n active.
void cSecondaryControls::SetControllerActive(int n)
{
    m_activeMask |= (1 << n);
}

// cSecondaryControls::IsControllerActive(int) const  (OG FUN_0042b200) -- test controller n's active bit.
int cSecondaryControls::IsControllerActive(int n) const
{
    return (m_activeMask & (1 << n)) != 0;
}

// PS2 0x0032b500 asks the pads. On PC there is always a keyboard: SelectMenuItem calls 0x00406cd0, a folded `return 1`.
int cSecondaryControls::AreControllersPresent(int /*count*/)
{
    return 1;
}

// cSecondaryControls::GetEdgeControlData(int)  (OG FUN_0042b2b0) -- &m_edge[n] (array of 0x10 @ this+0x04).
sEdgeControlData *cSecondaryControls::GetEdgeControlData(int n)
{
    return &m_edge[n];
}

// cSecondaryControls::AnyControllerActivity()  (OG FUN_0042b2c0, PS2 0x32b6e0) -- 1 if any active controller
// has edge data pending (its +0x08 or +0x00 edge field is non-zero). Walks the per-controller edge blocks
// (0x10 stride @ this+0x08). IsControllerActive is out-of-line on PC (inlined on PS2).
int cSecondaryControls::AnyControllerActivity()
{
    for (int i = 0; i < 4; i++) {
        if (IsControllerActive(i) && (m_edge[i].analogEdge != 0 || m_edge[i].buttonEdge != 0))
            return 1;
    }
    return 0;
}

// cSecondaryControls::GetPauseButton(eDeviceType) const  (OG FUN_0042b370, PS2 0x32b890) -- the pause-
// button code for the device (keyboard=1 uses slot 10, otherwise joystick slot 6). Dead `this`.
unsigned int cSecondaryControls::GetPauseButton(int deviceType) const
{
    unsigned int *table = SecJoystickMappings;
    int idx = 6;
    if (deviceType == 1) {
        table = SecKeyboardMappings;
        idx = 10;
    }
    return table[idx];
}

// cSecondaryControls::ReadSecondaryControllerData(int mask)  (OG FUN_0042b220, PS2 0x32b5b0) -- for each
// controller selected by `mask` that is active, read its raw data from the control interface and fold it
// into that controller's edge data (this + i*0x10 + 4); controller 3's value is also cached at this+0x44.
void cSecondaryControls::ReadSecondaryControllerData(unsigned int mask)
{
    cSecondaryManager *dev = gTheGameManager.m_secondaryMgr;
    AddNewControllers();
    for (int i = 0; i < 4; i++) {
        if (mask & (1 << i)) {
            if (IsControllerActive(i)) {
                cControlData data;
                g_controlInterface->ReadController(dev, &data, i, i != 3);
                m_edge[i].CalculateEdgeValues(data);
                if (i == 3)
                    m_ctrl3Raw = data;
            }
        }
    }
}

// cSecondaryControls::ReadButtons()  (OG FUN_0042b330, PS2 0x32b750) -- refresh all controllers, then OR
// together the edge data (first dword @ this+4+i*0x10) of every active controller except controller 3.
// On PS2 the read loop is inlined; on PC it is factored into ReadSecondaryControllerData.
unsigned int cSecondaryControls::ReadButtons()
{
    unsigned int mask = 0;
    ReadSecondaryControllerData((unsigned int)-1);
    int i = 0;
    sEdgeControlData *p = m_edge;
    for (; i < 4; i++, p++) {
        if (IsControllerActive(i) && i != 3)
            mask |= p->buttons;
    }
    return mask;
}

// cSecondaryControls::Initialise()  (OG FUN_0042af70, PS2 Initialise__18cSecondaryControlsFv 0x32b0d0,
// 608B) -- detect the (up to) three present controllers, then for each active controller assign it to the
// shared cObject and seed its device-specific default mapping table via the control interface.
//   - 3x device-detect via g_inputManager->GetDevice (0,3)/(1,3)/(0,1) -> SetControllerActive(0/1/2).
//   - loop i=0..3 over active controllers. i!=3: AssignControls(cObj,i,0,0), GetController(cObj,i,0,1)
//     and mark it (+0x174 = 1). i==3: only AssignControls(cObj,3,1,0). Then a switch(i) seeds mappings:
//       case 0/1 (joystick): walk SecJoystickMappings[-2..8], build a 6-int cControllerMapper per slot.
//       case 2   (keyboard): walk SecKeyboardMappings[0..10] + one trailing pause-key mapping.
//       case 3            : 14 fixed mappings (n<2 vs n>=2 split).
// REIMPLEMENTED behavioural floor (large jump-table + 3 nested stack-struct builders => reg-alloc /
// scheduling divergence). cObj = *(cObject**)0x554470 (PS2 uVar2). Backend base.
void cSecondaryControls::Initialise()
{
    if (g_inputManager->GetDevice(0, 3))  SetControllerActive(0);
    if (g_inputManager->GetDevice(1, 3))  SetControllerActive(1);
    if (g_inputManager->GetDevice(0, 1))  SetControllerActive(2);

    for (int i = 0; i < 4; i++)
        if (IsControllerActive(i))
            MapController(i);
}

// Port only: the original looks for controllers only at its start. A new one waits while the input thread is reading, until the next
// call.
void cSecondaryControls::AddNewControllers()
{
    for (int i = 0; i < 2; i++) {
        if (IsControllerActive(i) || g_inputManager->GetDevice(i, 3) == 0)
            continue;
        unsigned int lock = g_controlInterface->LockControlInterface();
        if (lock == 0)
            return;
        if (g_controlInterface->count == sizeof(g_controlInterface->controllers) / sizeof(g_controlInterface->controllers[0])) {
            g_controlInterface->UnlockControlInterface(lock);
            return;
        }
        MapController(i);
        SetControllerActive(i);
        g_controlInterface->UnlockControlInterface(lock);
    }
}

// The second half of Initialise in the original.
void cSecondaryControls::MapController(int i)
{
    cSecondaryManager *cObj = gTheGameManager.m_secondaryMgr;
    if (i != 3) {
        g_controlInterface->AssignControls(cObj, i, 0, 0);
        cController *ctrl = g_controlInterface->GetController(cObj, i, 0, 1);
        ctrl->isNull = 1;
    } else {
        g_controlInterface->AssignControls(cObj, 3, 1, 0);
    }

    switch (i) {
    case 0:
    case 1: {
        cControllerMapper mapper;
        mapper.key = 3;
        mapper.b = i;
        for (int n = 0; n < 11; n++) {   // PC: 9 joystick entries (0x0053060c..0x00530630), PS2 has 7
            if (n < 2) {
                mapper.type = 0;
                mapper.a = n & 1;
                mapper.c = 0;
                mapper.d = n & 1;
            } else {
                mapper.type = 3;
                mapper.a = n - 2;
                mapper.c = 6;
                mapper.d = (int)SecJoystickMappings[n - 2];
            }
            g_controlInterface->AddNewMapping(cObj, i, mapper);
        }
        break;
    }
    case 2: {
        cControllerMapper mapper;
        mapper.key = 1;
        mapper.b = 0;
        mapper.c = 6;
        for (int n = 0; n < 11; n++) {
            if (n < 4) {
                mapper.type = (n & 1) ? 2 : 1;
                mapper.a = (n & 2) != 0;
                mapper.d = (int)SecKeyboardMappings[n];
            } else {
                mapper.type = 3;
                mapper.a = n - 4;
                mapper.d = (int)SecKeyboardMappings[n];
            }
            g_controlInterface->AddNewMapping(cObj, 2, mapper);
        }
        mapper.type = 3;
        mapper.a = 9;
        mapper.d = 1;
        g_controlInterface->AddNewMapping(cObj, 2, mapper);
        break;
    }
    case 3: {
        cControllerMapper mapper;
        mapper.key = 2;
        mapper.b = 0;
        for (int n = 0; n < 0xe; n++) {
            if (n < 2) {
                mapper.type = 0;
                mapper.a = n;
                mapper.c = 3;
                mapper.d = n;
            } else {
                mapper.type = 3;
                mapper.a = n - 2;
                mapper.c = 6;
                mapper.d = n - 2;
            }
            g_controlInterface->AddNewMapping(cObj, 3, mapper);
        }
        break;
    }
    }
}

// cSecondaryControls::KeyboardPauseButtonPressed()  (OG 0x0042b300, 0x25 bytes) -- has the keyboard's
// pause key been pressed this frame? Bail out returning 0 unless keyboard device 2 is active, otherwise
// refresh the keyboard's controller data (mask 4) and hand back bit 6 of the button byte at +0x28.
//
// NAME ATTESTED, and it took the mangled section to find it: LR2.MAP line 12362 lists
// KeyboardPauseButtonPressed__18cSecondaryControlsFv in Secondary Controls.cpp, but the symbol does NOT
// appear in the demangled listing that the class's other nine methods came from. Zero arguments matches
// the plain `c3` terminator (the only other unrowed 0-arg candidate was ShutDown, which this plainly is
// not), and both callees are already-rowed siblings: IsControllerActive 0x0042b200 and
// ReadSecondaryControllerData 0x0042b220.
//
// The early exit really does return 0: the OG falls out of `test eax,eax` straight into `pop esi; ret`
// with eax still zero, rather than loading a constant.
int cSecondaryControls::KeyboardPauseButtonPressed()
{
    if (IsControllerActive(2) == 0)
        return 0;
    ReadSecondaryControllerData(4);
    if (m_edge[2].buttonEdge & 0x40)
        return 1;
    return 0;
}

// Empty (LR2.MAP); the linker folded it into 0x00479030.
void cSecondaryControls::ShutDown()
{
}
