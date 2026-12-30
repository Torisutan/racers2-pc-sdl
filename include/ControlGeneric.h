// Control Generic.cpp — cController / cControlInterface (PC reconstruction). Byte-match target.
// PS2 oracle: Control Generic.cpp (LR2.MAP). Backend sp5/8966 /O2 (File/Debug/Timing/Localisation cohort).
//
// HOW THIS TU WAS LOCATED (PC): the input subsystem imports DINPUT8.dll/DirectInput8Create and carries
// the GetMemory tag "Controller Data"@0x54a320 (referenced by the cController ctor FUN_004b7b80) plus the
// thread name "ATDControlInterfacePollMutex"@0x54a334 and the assert "controller messed up"@0x539032.
// The PC cluster begins at cController::cController(int) = FUN_004b7b80, immediately after Localisation.
//
// cController struct (sizeof 0x17c, from the ctor 0x4b7b80):
//   +0x00 int   state (=1)            +0x04 void* p4            +0x08 void* p8
//   +0x0c void* dataBuffer ("Controller Data", 0x10000 bytes, alloc'd when deviceId!=0)
//   +0x10 cControlData sample
//   +0x14 int   mapCount
//   +0x18 cControllerMapper mappings[14]   (24B each; ctor seeds 14 with {3,0,1,0,6,0})
//   +0x168 int f168  +0x16c int mapMax(=-1)  +0x170 int deviceId  +0x174 int isNull  +0x178 int f178

#ifndef CONTROLGENERIC_H
#define CONTROLGENERIC_H

// cControllerMapper — one input mapping slot (24 bytes / 6 ints). Ctor default = {3,0,1,0,6,0}.
#include "ControlData.h"
#include "ControllerMapper.h"   // cControllerMapper spine (0x18-byte input-mapping record)

// cController — one input device's mapping table + captured data buffer.
struct cController {
    int             state;        // +0x00  volatile in retail, see cControlInterface::field4
    void           *p4;           // +0x04
    int             p8;           // +0x08
    cControlData   *dataBuffer;   // +0x0c  0x4000 samples (0x10000 B), indexed & 0x3fff (typed 16.12.2026, was void *)
    cControlData    sample;       // +0x10  the controller's own frame
    int             mapCount;     // +0x14
    cControllerMapper mappings[14]; // +0x18
    struct cInputDevice *f168;    // +0x168  used instead of the device of the first mapping; always 0 in retail
    int             mapMax;       // +0x16c
    int             deviceId;     // +0x170
    int             isNull;       // +0x174
    int             f178;         // +0x178
    // Port: a gamepad beside the device of the mappings (sLegoControllerMappings::MapGamepad). What is pressed there counts too.
    struct sGamepadButton { int action, button, axis; };    // axis as in sLegoControllerMappings::sMapping
    int             gamepad;                    // -1: none
    int             gamepadCount;
    int             steersToo, hasSteered;
    sGamepadButton  gamepadButtons[12];
    void AddGamepadButton(int action, int button, int axis);

    cController(int deviceId);                          // FUN_004b7b80
    ~cController();                                      // FUN_004b7c20
    void ResetBuffer();                                  // 0x00479030, empty (LR2.MAP lists it without an address)
    void ChangeMapping(int index, const cControllerMapper &mapping);   // LR2.MAP, unused on PC; return types [inferred]
    void WrapBuffer();
    cControllerMapper *GetMapping(unsigned int index);  // FUN_004b7e30
    void AddNewMapping(const cControllerMapper &m);     // FUN_004b7da0
    struct cInputDevice *GetRealDevice();                               // FUN_004b7dd0
    void AddNewData(cControlData &data, unsigned lo, unsigned hi); // 0x004b7f20 (LR2.MAP AddNewData__11cControllerFR12cControlDataUiUi; was the invented SetDataRange)
    char *GetData(unsigned index);                      // FUN_004b7e40 [inferred]
    char *GetLastUsedData();                                // FUN_004b7eb0 [inferred]
    void AssignObject(void *owner, int mode, int unused);   // 0x004b7d80 (LR2.MAP: cObject *, int, int; 3rd arg ignored)
};

// sEdgeControlData — one frame of decoded control state (4 masks). Spine type (oracle: Control Generic.cpp).
#include "EdgeControlData.h"   // sEdgeControlData spine (shared with SecondaryControls.cpp)

// cControlInterface — owns the controller array + polls the input devices.
// vtable@0, count@0x10, controllers[]@0x2c. Only the fields/virtuals needed so far are modeled.
#include "ControlInterface.h"   // cControlInterface spine (layout + vtable + methods; owner defs in .cpp)

#endif // CONTROLGENERIC_H
