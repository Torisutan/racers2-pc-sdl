// The DirectInput 8 device classes (PC only) and the globals of their compilands: DInput.cpp (the input manager),
// DInputMouse.cpp, DInputKeyboard.cpp and DInputController.cpp. All names [inferred].
// (Not DInput.h: on Windows that name shadows the DX8 SDK's <dinput.h>.)

#ifndef LR2_DIRECTINPUT_H
#define LR2_DIRECTINPUT_H
#include "LayoutCheck.h"

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <windows.h>
#include <dinput.h>
#include "InputDevice.h"

// What all three DirectInput devices share: cInputManager::AddDevice (0x004af090) and AcquireAll (0x004af130) use
// these members on every device in the list.
struct cDirectInputDevice : cInputDevice {
    char                 name[0x80];    // +0x0c  the product name
    IDirectInputDevice8 *diDevice;      // +0x8c
    DIDEVCAPS            caps;          // +0x90

    void GetDeviceInfo();               // 0x004af1e0
    IDirectInputDevice8 *GetDevice() const { return diDevice; }   // [inferred], a read inline in cGameController::CreateEffects
};

// vtable 0x0053598c
struct cKeyboardDevice : cDirectInputDevice {
    BYTE keys[0x100];                   // +0xbc

    cKeyboardDevice() { type = 1; }
    virtual int   ReadState(int unused);                  // 0x004ec590
    virtual int   IsButtonPressed(int key);               // 0x004ec630
    virtual float GetButtonValue(int key);                // folded with cGameController's, 0x004ee050
    virtual float GetAxisValue(int /*axis*/) { return 0.0f; } // 0x004aeff0, in the .obj that builds the device
};
LR2_CHECK(sizeof(cKeyboardDevice) == 0x1bc);

// vtable 0x00535928
struct cMouseDevice : cDirectInputDevice {
    DIMOUSESTATE state;                 // +0xbc

    cMouseDevice() { type = 2; }
    int SetAxisRange(const DIDEVICEOBJECTINSTANCEA *object);    // 0x004ec3f0
    virtual int   ReadState(int unused);                  // 0x004ec470
    virtual int   IsButtonPressed(int button);            // 0x004ec4d0
    virtual float GetButtonValue(int button);             // folded with cGameController's, 0x004ee050
    virtual float GetAxisValue(int axis);                 // 0x004ec500
};
LR2_CHECK(sizeof(cMouseDevice) == 0xcc);

// The callbacks cInputManager::Initialise passes to EnumObjects and EnumDevices.
int __stdcall MouseAxisEnumCallback(const DIDEVICEOBJECTINSTANCEA *object, cMouseDevice *mouse);   // 0x004ec450
int __stdcall DeviceEnumCallback(const DIDEVICEINSTANCEA *instance, void *unused);                // 0x004edb50

extern HRESULT gMouseStateHR;       // 0x006e4554  the last result of a mouse call
extern HRESULT gKeyboardStateHR;    // 0x006e455c  the last result of a keyboard call

// Reports a failed call; 1 when hr is DI_OK. (0x004aed00)
extern "C" int CheckHR(IDirectInputDevice8 *dev, HRESULT hr, const char *what);

#endif // LR2_DIRECTINPUT_H
