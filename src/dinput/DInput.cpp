// DirectInput.cpp [inferred] — PC DirectInput 8 device manager/wrapper (no PS2 twin; PS2 uses the pad).
// Byte-match target. Backend sp5/8966 /O2. Uses the DX8 SDK dinput.h (IDirectInputDevice8).
//
// Located via DINPUT8.DLL/DirectInput8Create (init FUN_004aed30: di=DirectInput8Create(hInst,0x800,
// &IID_IDirectInput8A,&this->di,0); di->CreateDevice(GUID_SysKeyboard@0x5383c8,...)) + the debug-string
// table -- 0x549f2c holds "IDirectInputDevice8_GetCapabilities" (UNDERSCORES: the "::" spelling
// occurs 0 times in the whole image, so it was never the OG text) etc. Device-wrapper vtable @0x53598c.
//
// The devices are in their own .objs: DInputMouse.cpp, DInputKeyboard.cpp, DInputController.cpp.

#include "DirectInput.h"
#include "CmdLine.h"
#include "PlatformWindow.h"
#include "FMemset.h"   // fmemset -- the engine's fast fill
#include "InputManager.h"   // g_inputManager @0x00549e80 (the shared singleton)
#include "MathsConstants.h"

// THE OG'S INPUT-MANAGER SINGLETON, AND THE POINTER TO IT -- defined here because this TU owns the layout.
// The OG image STORES 0x00653080 at 0x00549e80 (read straight out of the exe), i.e. the pointer is
// statically initialised to the object, exactly as reproduced below; it is not filled in at runtime.
// Extent is pinned independently: sizeof(cInputManager) = 4+4+4+0x80+4+4 = 0x94, and 0x00653080 + 0x94 =
// 0x00653114, which is precisely where gInputLastHR sits (declared just below). No slack, no overlap.
// This also retires a RAW VA: AddDevice's caller used to write ((cInputManager *)0x00653080), an address
// that is UNMAPPED in the standalone build -- a latent bad access the unresolved-symbol count cannot see.
// `mov ecx, offset g_theInputManager` assembles identically to `mov ecx, 0x653080` (operand relocated),
// so the conversion is byte-free; src/dinput stayed 27 pass / 0 fail.
cInputManager  g_theInputManager;                     // 0x00653080
cInputManager *g_inputManager = &g_theInputManager;   // 0x00549e80

static HRESULT gInputLastHR;   // 0x00653114  result of the last DirectInput call
#include <string.h>
#pragma intrinsic(memset)
#pragma intrinsic(strcpy)

// Turns force feedback on or off on every device that has it. (OG 0x004af000)
int cInputManager::Reset(int mode)
{
    for (int i = 0; i < count; i++) {
        if (devices[i]->IsAForceFeedbackDevice())
            devices[i]->SwitchForceFeedBack(mode);
    }
    return 1;
}

// OG 0x004af050
void cInputManager::ShutDown()
{
    for (unsigned i = 0; i < (unsigned)count; i++) {
        devices[i]->Shutdown();
        delete devices[i];
    }
    di->Release();
}

// OG 0x004af170
void cInputManager::Poll()
{
    for (unsigned i = 0; i < (unsigned)count; i++) {
        if (devices[i]->enabled != 0)
            devices[i]->ReadState(1);
    }
}

// The index-th device of a kind (1 keyboard, 2 mouse, 3 joystick), or 0. (OG 0x004af1a0)
cInputDevice *cInputManager::GetDevice(int index, int kind)
{
    int found = 0;
    for (unsigned i = 0; i < (unsigned)count; i++) {
        if (devices[i]->type == kind) {
            if (found == index)
                return devices[i];
            found++;
        }
    }
    return 0;
}

// Acquires every enabled device again. (OG 0x004af130)
void cInputManager::AcquireAll()
{
    for (unsigned i = 0; i < (unsigned)count; i++) {
        if (devices[i]->enabled != 0)
            gInputLastHR = devices[i]->diDevice->Acquire();
    }
}

// GetDeviceInfo()  (OG FUN_004af1e0, 0x004af1e0, 161B; [inferred])
// Query the DirectInput device instance; store its product name in the wrapper (or empty on failure).
void cDirectInputDevice::GetDeviceInfo()
{
    DIDEVICEINSTANCEA di;
    fmemset(&di, 0, sizeof(di));
    di.dwSize = sizeof(di);
    if (diDevice->GetDeviceInfo(&di) == 0) {
        strcpy(name, di.tszProductName);
        return;
    }
    name[0] = 0;
}

// AddDevice(device)  (OG FUN_004af090, 0x004af090, 150B; [inferred])
// Fill in a new device wrapper's capabilities + name, then append it to the manager's device list.
void cInputManager::AddDevice(cDirectInputDevice *device)
{
    DIDEVCAPS *dst = &device->caps;
    fmemset(dst, 0, sizeof(*dst));
    dst->dwSize = sizeof(*dst);
    gInputLastHR = device->diDevice->GetCapabilities(dst);
    CheckHR(device->diDevice, gInputLastHR, "IDirectInputDevice8_GetCapabilities");
    device->GetDeviceInfo();
    devices[count] = device;
    ++count;
}

// Initialise()  (OG FUN_004aed30, 0x004aed30, ~0x2a6 bytes; [inferred])
// Create the DirectInput 8 object, build the keyboard + mouse device wrappers (CreateDevice /
// SetCooperativeLevel / SetDataFormat, each error-checked), register them, enumerate devices,
// enable everything the device-resolver reports, then AcquireAll.
int cInputManager::Initialise()
{
    IDirectInputDevice8 *localDev;

    // Was a call through the raw IAT slot 0x0052f22c. That slot is USER32's SetActiveWindow (resolved
    // by reading the IAT entry's RVA 0x0013bc50 -> name VA 0x0053bc50, hint 544), and calling it by name
    // emits the identical `ff 15 <reloc>` -- only the operand becomes a relocation. This is the only
    // shape that could NOT stay metric-neutral: __imp__SetActiveWindow@4 joins the 21 Win32 imports the
    // tree already carries unresolved (its sibling __imp__SetForegroundWindow@4 is one of them), which
    // is how imports are accounted here -- see docs/ai/imports.md.
    if (!CmdLine_HasArg((char *)"/background"))
        SetActiveWindow((HWND)PlatformNativeWindow());

    IDirectInput8 **ppdi = &di;
    gInputLastHR = DirectInput8Create(GetModuleHandle(0), 0x800,
                                      IID_IDirectInput8A, (void **)ppdi, 0);
    if (gInputLastHR != 0)
        return 0;

    // --- keyboard ---
    keyboard = new cKeyboardDevice;
    gInputLastHR = (*ppdi)->CreateDevice(GUID_SysKeyboard, &localDev, 0);
    keyboard->diDevice = localDev;
    CheckHR(localDev, gInputLastHR, "CreateDevice");
    gInputLastHR = keyboard->diDevice->SetCooperativeLevel((HWND)PlatformNativeWindow(), 6);
    CheckHR(localDev, gInputLastHR, "IDirectInputDevice8_SetCooperativeLevel");
    gInputLastHR = keyboard->diDevice->SetDataFormat(&c_dfDIKeyboard);
    CheckHR(localDev, gInputLastHR, "IDirectInputDevice8_SetDataFormat");
    AddDevice(keyboard);

    // --- mouse ---
    mouse = new cMouseDevice;
    gInputLastHR = (*ppdi)->CreateDevice(GUID_SysMouse, &localDev, 0);
    mouse->diDevice = localDev;
    CheckHR(localDev, gInputLastHR, "SetDeviceObject");
    gInputLastHR = mouse->diDevice->SetCooperativeLevel((HWND)PlatformNativeWindow(), 6);
    CheckHR(localDev, gInputLastHR, "IDirectInputDevice8_SetCooperativeLevel");
    gInputLastHR = mouse->diDevice->SetDataFormat(&c_dfDIMouse);
    CheckHR(localDev, gInputLastHR, "IDirectInputDevice8_SetDataFormat");
    AddDevice(mouse);
    gInputLastHR = mouse->diDevice->EnumObjects((LPDIENUMDEVICEOBJECTSCALLBACKA)MouseAxisEnumCallback, mouse, 0);
    CheckHR(localDev, gInputLastHR, "IDirectInputDevice8_EnumObjects");

    gInputLastHR = (*ppdi)->EnumDevices(4, (LPDIENUMDEVICESCALLBACKA)DeviceEnumCallback, 0, 1);
    CheckHR(localDev, gInputLastHR, "IDirectInput_EnumDevices");

    keyboard->enabled = 1;
    mouse->enabled = 1;

    int i = 0;
    cInputDevice *d = g_inputManager->GetDevice(i, 3);
    while (d != 0) {
        d->enabled = 1;
        d = g_inputManager->GetDevice(++i, 3);
    }
    AcquireAll();
    return 1;
}

// CheckHR(dev, hr, what)  (OG FUN_004aed00, 0x004aed00, 36B; [inferred])
// If hr is S_OK (0), return 1. Otherwise report the failure through the device's error slot
// (vtable+0x54, called with the HRESULT-by-address so the adjacent `what` string is picked up),
// then return 0. __cdecl, FPO (no frame); the `what` arg is passed but read only via &hr's slot.
int CheckHR(IDirectInputDevice8 *dev, HRESULT hr, const char *what)
{
    if (hr == 0)
        return 1;
    if (dev != 0) {
        void **vtbl = *(void ***)dev;
        ((void (__stdcall *)(IDirectInputDevice8 *, HRESULT *))vtbl[21])(dev, &hr);
    }
    return 0;
}
