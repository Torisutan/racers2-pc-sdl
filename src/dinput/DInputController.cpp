// DInputController.cpp [inferred] — PC DirectInput 8 game-controller (joystick) device wrapper.
// No PS2 twin (PS2 reads the pad), so ALL names are [inferred]. Byte-match target.
// Backend sp5/8966 /O2. Uses the DX8 SDK dinput.h (IDirectInputDevice8 / IDirectInput8).
//
// The joystick analog of the keyboard/mouse device blocks in cInputManager::Initialise
// (DInput.cpp, DONE). Built + destroyed by DeviceEnumCallback (0x4edb50, DONE): it does
// `new cGameController` (ctor 0x4ed8c0) + `Init(lpddi)` (0x4ed9a0), and on Init==1 registers
// the object with the controller manager g_theInputManager (@0x653080), else runs the inlined 32x array-dtor.
//
// Reuses CheckHR + the same string/GUID/DIDATAFORMAT objects as the DI init. Those were raw ADDRESSES
// until 2026-07-30; they are now symbols (DInputGuids.cpp, DInputFormats.cpp).

#include "DirectInput.h"
#include "CmdLine.h"
#include "PlatformWindow.h"

#include "FMemset.h"   // fmemset -- the engine's fast fill
#include "FloatToInt.h"
#include "ForceEffect.h"
#include "InputManager.h"

// One axis of the stick: where DirectInput writes it and how to scale it. Names [inferred].
struct cJoystickAxis {
    IDirectInputDevice8 *m_device;     // +0x00
    DWORD                m_offset;     // +0x04  of the axis inside DIJOYSTATE
    int                  m_present;    // +0x08  the device took the range
    LONG                *m_value;      // +0x0c  inside cGameController::joyState
    float                m_range;      // +0x10  m_max - m_min
    float                m_min;        // +0x14
    float                m_max;        // +0x18

    cJoystickAxis();                                                       // 0x004edbf0
    void  Initialise(DIJOYSTATE *state, DWORD offset, IDirectInputDevice8 *device);   // 0x004edc10
    int   SetRange(float min, float max);                                  // 0x004edc50
    float GetValue();                                                      // 0x004edcf0
    void  FitRange();                                                      // 0x004edfc0
};

// ---- cGameController (0x2124-byte joystick wrapper) ----
// A thin derived class over a polymorphic base (vtable 0x536ed4 base, 0x536e70 derived): the ctor stores
// BOTH vptrs, which is plain MSVC order for real classes -- base mem-init (enabled = 0) + base vptr, then the
// derived members (the two element arrays, the five zeroed fields in declaration order), then the derived
// vptr, then the body (type = 3). The element-ctor calls keep the base vptr store alive.
// The base is cInputDevice (InputDevice.h): its vtable 0x536ed4 has _purecall in slots 0..3 and the default
// stubs after, and Init's slot-8 vcall (+0x20) is cInputDevice::Shutdown.
struct cGameController : cDirectInputDevice {
    cForceEffect         m_effects[32];  // +0x00bc..0x1d3b  the first seven are used
    cJoystickAxis        m_axes[32];     // +0x1d3c..0x20bb
    int                  m_numAxes;      // +0x20bc
    unsigned int         m_numActuators; // +0x20c0
    DIJOYSTATE           joyState;       // +0x20c4..0x2113 (0x50, the c_dfDIJoystick layout Init() selects)
    int                  m_acquired;     // +0x2114
    int                  m_initialised;  // +0x2118
    int                  m_axesFitted;   // +0x211c  FitAxes ran
    int                  m_feedbackOn;   // +0x2120
                                         //          -> sizeof 0x2124

    cGameController();                              // 0x004ed8c0
    int  Init(const DIDEVICEINSTANCEA *lpddi);      // 0x004ed9a0
    int  CountFFActuators(const DIDEVICEOBJECTINSTANCEA *lpddoi);  // 0x004edd20
    int  Acquire();                                 // 0x004ee0c0
    int  Unacquire();                               // 0x004ee110
    void InitialiseAxes();                          // 0x004ed950
    void FitAxes();                                 // 0x004edf20
    void CreateEffects(cGameController *unused);    // 0x004ee190
    void ReleaseEffects();                          // 0x004ee600
    void ResetForceFeedback();                      // 0x004ee160
    void SetAutoCentre(int on);                     // 0x004ee660

    // The vtable (0x00536e70); names not in InputDevice.h's PS2 list are [inferred].
    virtual int   ReadState(int unused);                           // 0x004edd50
    virtual int   IsButtonPressed(int button);                     // 0x004ee020
    virtual float GetButtonValue(int button);                      // 0x004ee050
    virtual float GetAxisValue(int axis);                          // 0x004ee080
    virtual int   GetAxesNum() const;                              // 0x004edf10
    virtual void  SwitchForceFeedBack(int on);                     // 0x004edee0
    virtual void  Shutdown();                                      // 0x004ed850
    virtual int   IsAForceFeedbackDevice() const;                  // 0x004ed940
    virtual void  ApplyConstantForce(unsigned int dir, float mag); // 0x004ee3d0
    virtual void  ApplySpring(float k);                            // 0x004ee430
    virtual void  ApplyFriction(float k);                          // 0x004ee450
    virtual void  ApplyJolt(float mag);                            // 0x004ee4a0
    virtual void  ApplySinePeriodic(float a, float b);             // 0x004ee470
    virtual void  ApplySquarePeriodic(float a, float b, float c);  // 0x004ee4c0
    virtual void  ApplyRumble(float a, float b, float c);          // 0x004ee4f0
    virtual void  RemoveAllForces();                               // 0x004edec0
    virtual void  RemoveConstantForce();                           // 0x004ee520
    virtual void  RemoveSpring();                                  // 0x004ee560
    virtual void  RemoveFriction();                                // 0x004ee580
    virtual void  RemoveSinePeriodic();                            // 0x004ee5a0
    virtual void  RemoveSquarePeriodic();                          // 0x004ee5c0
    virtual void  RemoveJolt();                                    // 0x004ee5e0
    virtual void  RemoveRumble();                                  // 0x004ee540
};
LR2_CHECK(sizeof(cGameController) == 0x2124);

// The EnumObjects thunk Init() passes below; defined further down, next to the member it forwards to.
int __stdcall ControllerObjectEnumCallback(const void *lpddoi, cGameController *pvRef);  // FUN_004edbd0

static cGameController *gActiveController;   // 0x006e47d0  (last-initialised controller)

// Init(lpddi)  (OG FUN_004ed9a0, 0x004ed9a0, 428B; [inferred])
// Set up the DirectInput 8 device for an enumerated joystick: CreateDevice / SetDataFormat /
// SetCooperativeLevel / GetCapabilities / EnumObjects, each error-checked via CheckHR.
int cGameController::Init(const DIDEVICEINSTANCEA *lpddi)
{
    IDirectInputDevice8 *localDev;

    if (!CmdLine_HasArg("/background"))
        SetForegroundWindow((HWND)PlatformNativeWindow());
    if (m_initialised != 0)
        Shutdown();
    type = 3;
    m_initialised = 1;
    m_axesFitted = 0;
    m_feedbackOn = 0;

    DIDEVCAPS *dst = &caps;
    g_lastHR = g_theInputManager.di->CreateDevice(lpddi->guidInstance, &localDev, 0);
    CheckHR(localDev, g_lastHR, "CreateDevice");
    diDevice = localDev;
    g_lastHR = diDevice->SetDataFormat(&c_dfDIJoystick);
    CheckHR(diDevice, g_lastHR, "IDirectInputDevice8_SetDataFormat");
    g_lastHR = diDevice->SetCooperativeLevel((HWND)PlatformNativeWindow(), 5);
    CheckHR(diDevice, g_lastHR, "IDirectInputDevice8_SetCooperativeLevel");

    fmemset(dst, 0, sizeof(*dst));
    dst->dwSize = 0x2c;
    g_lastHR = diDevice->GetCapabilities(dst);
    CheckHR(diDevice, g_lastHR, "IDirectInputDevice8_GetCapabilities");

    m_numAxes = 0;
    m_numActuators = 0;
    Acquire();
    g_lastHR = diDevice->EnumObjects((LPDIENUMDEVICEOBJECTSCALLBACKA)ControllerObjectEnumCallback, this, 3);
    CheckHR(diDevice, g_lastHR, "IDirectInputDevice8_EnumObjects");

    gActiveController = this;
    InitialiseAxes();
    if (dst->dwFlags & 0x100)
        CreateEffects(this);
    return 1;
}

// cGameController::CountFFActuators(lpddoi)  (OG FUN_004edd20, 0x004edd20, 37B; [inferred])
// The body of the EnumObjects pass Init() runs: stop the enumeration once 0x20 objects have been taken
// (return DIENUM_STOP), otherwise tally the object if it is a force-feedback actuator and continue.
// The `& 1` is DIDOI_FFACTUATOR (dinput.h:1013), and +0x1c is DIDEVICEOBJECTINSTANCEA::dwFlags -- both
// read out of the SDK header, not assumed. `this` is ecx; the single arg is stack (__thiscall, ret 4).
int cGameController::CountFFActuators(const DIDEVICEOBJECTINSTANCEA *lpddoi)
{
    if (m_numAxes >= 0x20)
        return 0;
    if (lpddoi->dwFlags & DIDOI_FFACTUATOR)
        m_numActuators++;
    return 1;
}

// The EnumDevices callback: a joystick that initialises joins the input manager's list. (OG 0x004edb50)
int __stdcall DeviceEnumCallback(const DIDEVICEINSTANCEA *instance, void * /*unused*/)
{
    cGameController *controller = new cGameController;
    if (controller->Init(instance) == 1)
        g_theInputManager.AddDevice(controller);
    else
        delete controller;
    return 1;
}

// ControllerObjectEnumCallback(lpddoi, pvRef)  (OG FUN_004edbd0, 0x004edbd0, 14B; [inferred])
// The DIEnumDeviceObjects thunk Init() hands to EnumObjects: forward to the __thiscall counter above.
// Identical shape to DInput.cpp's MouseAxisEnumCallback -- __stdcall(2 args) loading `this` from the
// second stack slot into ecx and tail-calling the member.
int __stdcall ControllerObjectEnumCallback(const void *lpddoi, cGameController *pvRef)
{
    return pvRef->CountFFActuators((const DIDEVICEOBJECTINSTANCEA *)lpddoi);
}

// cGameController::ReadState(int)  (0x004edd50; [inferred], slot 0 of vtable 0x00536e70; the keyboard and mouse
// devices' slot 0 are the other two ReadState bodies, DInput.cpp). Read the joystick state: poll first when both
// the device and its data format need polling, re-acquire a lost device once, and clear the state when the stick
// is unplugged.
int cGameController::ReadState(int)
{
    DIDEVCAPS *dst = &caps;

    if (diDevice != 0) {
        fmemset(dst, 0, sizeof(*dst));
        dst->dwSize = sizeof(*dst);
        g_lastHR = diDevice->GetCapabilities(dst);
        if (g_lastHR == 0 && (dst->dwFlags & DIDC_ATTACHED)) {
            if ((dst->dwFlags & DIDC_POLLEDDEVICE) && (dst->dwFlags & DIDC_POLLEDDATAFORMAT)) {
                g_lastHR = diDevice->Poll();
                if (g_lastHR != 0) {
                    g_lastHR = diDevice->Acquire();
                    if (g_lastHR == 0)
                        g_lastHR = diDevice->Poll();
                }
            }
            if (g_lastHR == 0) {
                g_lastHR = diDevice->GetDeviceState(sizeof(joyState), &joyState);
                if (g_lastHR != 0) {
                    g_lastHR = diDevice->Acquire();
                    if (g_lastHR == 0)
                        g_lastHR = diDevice->GetDeviceState(sizeof(joyState), &joyState);
                }
            }
        } else {
            fmemset(&joyState, 0, sizeof(joyState));
        }
    }
    FitAxes();
    return 1;
}

// cGameController::cGameController()  (OG FUN_004ed8c0, 0x004ed8c0, 118B; [inferred])
// enabled=0, set the base vtable (0x536ed4), construct the two member arrays (m_effects[32]@0xbc +
// m_axes[32]@0x1d3c), zero the tail state fields, set the final vtable (0x536e70), type=3.
// Both vtable stores are the compiler's own for cGameController : cInputDevice (de-rawed 2026-12-05).
cGameController::cGameController()
    : m_numAxes(0), m_numActuators(0), m_acquired(0), m_initialised(0), m_feedbackOn(0)
{
    type = 3;
}

// OG 0x004ed850
void cGameController::Shutdown()
{
    if (!CmdLine_HasArg("/background"))
        SetForegroundWindow((HWND)PlatformNativeWindow());
    Acquire();
    ReleaseEffects();
    SetAutoCentre(1);
    Unacquire();
    if (diDevice != 0) {
        diDevice->Release();
        diDevice = 0;
    }
    m_initialised = 0;
    m_numAxes = 0;
    m_numActuators = 0;
    m_axesFitted = 0;
    m_feedbackOn = 0;
}

// OG 0x004ed940
int cGameController::IsAForceFeedbackDevice() const
{
    return m_numActuators > 0;
}

// The six axes at the start of DIJOYSTATE: X, Y, Z and their rotations. (OG 0x004ed950)
void cGameController::InitialiseAxes()
{
    m_numAxes = 6;
    for (int i = 0; i < m_numAxes; i++)
        m_axes[i].Initialise(&joyState, (size_t)i * sizeof(LONG), diDevice);
}

// OG 0x004edbf0
cJoystickAxis::cJoystickAxis()
{
    m_offset = 0;
    m_present = 0;
    m_value = 0;
    m_device = 0;
    m_range = 1.0f;
    m_min = 0.0f;
    m_max = 0.0f;
}

// OG 0x004edc10
void cJoystickAxis::Initialise(DIJOYSTATE *state, DWORD offset, IDirectInputDevice8 *device)
{
    m_device = device;
    m_offset = offset;
    m_value = (LONG *)((BYTE *)state + offset);
    m_present = SetRange(-255.0f, 255.0f);
}

// Asks the device for the range; one that refuses keeps the asked one. (OG 0x004edc50)
int cJoystickAxis::SetRange(float min, float max)
{
    DIPROPRANGE range;
    range.diph.dwSize = sizeof(range);
    range.diph.dwHeaderSize = sizeof(range.diph);
    range.diph.dwObj = m_offset;
    range.diph.dwHow = DIPH_BYOFFSET;
    range.lMin = FloatToInt(min);
    range.lMax = FloatToInt(max);
    g_lastHR = m_device->SetProperty(DIPROP_RANGE, &range.diph);
    if (g_lastHR != 0) {
        m_min = min;
        m_max = max;
        m_present = 0;
    } else {
        m_min = (float)range.lMin;
        m_max = (float)range.lMax;
        m_present = 1;
    }
    m_range = m_max - m_min;
    return m_present;
}

// The axis scaled to -1..1. (OG 0x004edcf0)
float cJoystickAxis::GetValue()
{
    if (m_present == 0)
        return 0.0f;
    return 2.0f * (((float)(*m_value) - m_min) / m_range) - 1.0f;
}

// OG 0x004edec0
void cGameController::RemoveAllForces()
{
    for (int i = 0; i < NUM_EFFECTS; i++)
        m_effects[i].Stop();
}

// OG 0x004edee0
void cGameController::SwitchForceFeedBack(int on)
{
    if (on == 0) {
        m_feedbackOn = 0;
        RemoveAllForces();
    } else {
        m_feedbackOn = 1;
    }
}

// OG 0x004edf10
int cGameController::GetAxesNum() const
{
    return m_numAxes;
}

// Runs once, at the first state that is not all zero. (OG 0x004edf20)
void cGameController::FitAxes()
{
    DIDEVCAPS *dst = &caps;

    if (m_axesFitted == 0 && diDevice != 0) {
        if (joyState.lX | joyState.lY | joyState.lZ | joyState.lRx | joyState.lRy | joyState.lRz | joyState.rglSlider[0]
            | joyState.rglSlider[1]) {
            m_axesFitted = 1;
            if (dst->dwAxes > 2) {
                for (int i = 1; i < m_numAxes; i++)
                    m_axes[i].FitRange();
            }
        }
    }
}

// An axis that rests at one end gets its range doubled, so that the rest position is the middle. (OG 0x004edfc0)
void cJoystickAxis::FitRange()
{
    if (m_present != 0) {
        float value = 2.0f * (((float)(*m_value) - m_min) / m_range) - 1.0f;
        if (value > 0.5f) {
            m_max += m_range;
            m_range = m_max - m_min;
        } else if (value < -0.5f) {
            m_min -= m_range;
            m_range = m_max - m_min;
        }
    }
}

// OG 0x004ee020
int cGameController::IsButtonPressed(int button)
{
    if ((DWORD)button >= caps.dwButtons)
        return 0;
    return joyState.rgbButtons[button] != 0;
}

// OG 0x004ee050
float cGameController::GetButtonValue(int button)
{
    if (IsButtonPressed(button) == 1)
        return 1.0f;
    return 0.0f;
}

// OG 0x004ee080
float cGameController::GetAxisValue(int axis)
{
    if (axis < m_numAxes && axis >= 0)
        return m_axes[axis].GetValue();
    return 0.0f;
}

// OG 0x004ee0c0
int cGameController::Acquire()
{
    g_lastHR = diDevice->Acquire();
    m_acquired = 1;
    CheckHR(diDevice, g_lastHR, "IDirectInputDevice8_Acquire");
    return g_lastHR == 0;
}

// OG 0x004ee110
int cGameController::Unacquire()
{
    m_acquired = 0;
    g_lastHR = diDevice->Unacquire();
    CheckHR(diDevice, g_lastHR, "IDirectInputDevice8_Unacquire");
    return g_lastHR == 0;
}

// OG 0x004ee160
void cGameController::ResetForceFeedback()
{
    g_lastHR = diDevice->SendForceFeedbackCommand(DISFFC_RESET);
    CheckHR(diDevice, g_lastHR, "IDirectInputDevice8_SendForceFeedbackCommand");
}

// Makes the seven effects of the stick; the argument is never read. (OG 0x004ee190)
void cGameController::CreateEffects(cGameController * /*unused*/)
{
    ResetForceFeedback();
    m_effects[EFFECT_CONSTANT] = cForceEffect(GetDevice(), EFFECT_CONSTANT, m_numActuators);
    CheckHR(GetDevice(), g_lastHR, "IDirectInputDevice8_CreateEffect");
    m_effects[EFFECT_SINE] = cForceEffect(GetDevice(), EFFECT_SINE, m_numActuators);
    CheckHR(GetDevice(), g_lastHR, "IDirectInputDevice8_CreateEffect");
    m_effects[EFFECT_FRICTION] = cForceEffect(GetDevice(), EFFECT_FRICTION, m_numActuators);
    CheckHR(GetDevice(), g_lastHR, "IDirectInputDevice8_CreateEffect");
    m_effects[EFFECT_SPRING] = cForceEffect(GetDevice(), EFFECT_SPRING, m_numActuators);
    CheckHR(GetDevice(), g_lastHR, "IDirectInputDevice8_CreateEffect");
    m_effects[EFFECT_SQUARE] = cForceEffect(GetDevice(), EFFECT_SQUARE, m_numActuators);
    CheckHR(GetDevice(), g_lastHR, "IDirectInputDevice8_CreateEffect");
    m_effects[EFFECT_JOLT] = cForceEffect(GetDevice(), EFFECT_JOLT, m_numActuators);
    CheckHR(GetDevice(), g_lastHR, "IDirectInputDevice8_CreateEffect");
    m_effects[EFFECT_RUMBLE] = cForceEffect(GetDevice(), EFFECT_RUMBLE, m_numActuators);
    CheckHR(GetDevice(), g_lastHR, "IDirectInputDevice8_CreateEffect");
    Unacquire();
    SetAutoCentre(0);
}

// OG 0x004ee3d0
void cGameController::ApplyConstantForce(unsigned int dir, float mag)
{
    if (m_feedbackOn != 0) {
        switch (dir) {
        case 0:
            if (m_numAxes > 0)
                m_effects[EFFECT_CONSTANT].ApplyA(mag, 0.0f);
            break;
        case 1:
            if (m_numAxes > 1)
                m_effects[EFFECT_CONSTANT].ApplyA(0.0f, mag);
            break;
        }
    }
}

// OG 0x004ee430
void cGameController::ApplySpring(float k)
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_SPRING].ApplyB(k);
}

// OG 0x004ee450
void cGameController::ApplyFriction(float k)
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_FRICTION].ApplyC(k);
}

// OG 0x004ee470
void cGameController::ApplySinePeriodic(float a, float b)
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_SINE].ApplyE(a, b);
}

// OG 0x004ee4a0
void cGameController::ApplyJolt(float mag)
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_JOLT].ApplyD(mag, mag);
}

// OG 0x004ee4c0
void cGameController::ApplySquarePeriodic(float a, float b, float c)
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_SQUARE].ApplyG(a, b, c);
}

// OG 0x004ee4f0
void cGameController::ApplyRumble(float a, float b, float c)
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_RUMBLE].ApplyF(a, b, c);
}

// OG 0x004ee520
void cGameController::RemoveConstantForce()
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_CONSTANT].Stop();
}

// OG 0x004ee540
void cGameController::RemoveRumble()
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_RUMBLE].Stop();
}

// OG 0x004ee560
void cGameController::RemoveSpring()
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_SPRING].Stop();
}

// OG 0x004ee580
void cGameController::RemoveFriction()
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_FRICTION].Stop();
}

// OG 0x004ee5a0
void cGameController::RemoveSinePeriodic()
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_SINE].Stop();
}

// OG 0x004ee5c0
void cGameController::RemoveSquarePeriodic()
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_SQUARE].Stop();
}

// OG 0x004ee5e0
void cGameController::RemoveJolt()
{
    if (m_feedbackOn != 0)
        m_effects[EFFECT_JOLT].Stop();
}

// OG 0x004ee600
void cGameController::ReleaseEffects()
{
    g_lastHR = diDevice->SendForceFeedbackCommand(DISFFC_STOPALL);
    CheckHR(diDevice, g_lastHR, "IDirectInputDevice8_SendForceFeedbackCommand");
    for (int i = 0; i < NUM_EFFECTS; i++)
        m_effects[i].Release();
    ResetForceFeedback();
}

// OG 0x004ee660
void cGameController::SetAutoCentre(int on)
{
    DIPROPDWORD prop;
    prop.diph.dwSize = sizeof(prop);
    prop.diph.dwHeaderSize = sizeof(prop.diph);
    prop.diph.dwObj = 0;
    prop.diph.dwHow = DIPH_DEVICE;
    prop.dwData = on != 0;
    g_lastHR = diDevice->SetProperty(DIPROP_AUTOCENTER, &prop.diph);
}
