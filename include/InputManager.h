#ifndef LR2_INPUTMANAGER_H
#define LR2_INPUTMANAGER_H
#include "LayoutCheck.h"

// The shared engine singleton pointer @0x00549e80 -- PROVEN to be the cInputManager singleton.
//
// Evidence (read out of `LEGO Racers 2.exe`, not from comments):
//   * [0x00549e80] holds 0x00653080, and src/dinput/DInput.cpp already casts that very VA:
//     `((cInputManager *)0x00653080)->AddDevice(...)`.
//   * cInputManager::Initialise (0x004aed30) occurs ONCE in the image, at VA 0x00535918 =
//     slot 1 of the vtable @0x00535914:
//       slot0 0x004af000 | slot1 0x004aed30 | slot2 0x004af050 | slot3 0x004af170 | slot4 0x004af1a0
//   * That matches all three per-TU views exactly: slot 0 = `Reset(int)`, slot 1 = `Initialise()`,
//     slot 4 (+0x10) = `Resolve`/`GetDevice`. InitialiseEngine (FUN_004f6310) calls slot 1 here.
//
// SO `cRenderDevice` IS A MISNOMER -- this is the INPUT manager, not a D3D device; the engine
// bring-up order is renderer -> input manager -> control interface. The per-TU view types
// were retired 2026-12-11: every caller now uses g_inputManager-><virtual>. They had been cRenderDevice
// (RenderDevice.h), sDeviceResolver (DeviceResolver.h) and cDeviceResolver (DInput.cpp).
struct IDirectInput8A;

struct cInputDevice;         // full declaration: include/InputDevice.h
struct cDirectInputDevice;   // DirectInput.h

struct cInputManager {
    cInputManager() : di(0), count(0) {}         // [inferred] inlined in the start-up code 0x004aece0
    virtual int Reset(int mode);                 // slot 0, 0x004af000
    virtual int Initialise();                    // slot 1, 0x004aed30
    virtual void ShutDown();                     // slot 2, 0x004af050 [inferred]
    virtual void Poll();                         // slot 3, 0x004af170 [inferred]
    virtual cInputDevice *GetDevice(int index, int kind); // slot 4, 0x004af1a0
    virtual ~cInputManager() = default;

    IDirectInput8A *di;                          // +0x04
    int count;                                   // +0x08
    cDirectInputDevice *devices[32];             // +0x0c  (GetDeviceInfo and the DirectInput members are used on them)
    cDirectInputDevice *keyboard;                // +0x8c
    cDirectInputDevice *mouse;                   // +0x90

    void AcquireAll();                           // 0x004af130
    void AddDevice(cDirectInputDevice *device);        // 0x004af090
};
LR2_CHECK(sizeof(cInputManager) == 0x94);

extern cInputManager  g_theInputManager; // 0x00653080
extern cInputManager *g_inputManager;   // 0x00549e80  (holds 0x00653080 -- the singleton object)

#endif // LR2_INPUTMANAGER_H
