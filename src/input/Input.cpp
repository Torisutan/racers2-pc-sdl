// Input.cpp -- the input devices on top of PlatformInput.h, for builds without DirectInput. Port only. Force
// feedback is missing, see step 6 in docs/ROADMAP.md. There is no mouse, as nothing in the game ever switches it on.
#include "InputManager.h"
#include <atomic>
#include "InputDevice.h"
#include "PlatformInput.h"

enum { KEYBOARD = 1, CONTROLLER = 3 };      // cInputDevice::type

// As the class of this name in DInputKeyboard.cpp. The input thread writes the keys, menus read them in the main thread.
struct cKeyboardDevice : cInputDevice {
    std::atomic<unsigned char> keys[PLATFORM_KEYS];

    cKeyboardDevice() : keys() { type = KEYBOARD; }
    int ReadState(int /*unused*/) override
    {
        unsigned char pressed[PLATFORM_KEYS];
        PlatformReadKeys(pressed);
        for (int i = 0; i < PLATFORM_KEYS; i++)
            keys[i] = pressed[i];
        return 1;
    }
    int IsButtonPressed(int key) override { return key >= 0 && key < PLATFORM_KEYS ? keys[key].load() : 0; }
    float GetButtonValue(int key) override { return IsButtonPressed(key) ? 1.0f : 0.0f; }
    float GetAxisValue(int /*axis*/) override { return 0.0f; }
};

static cKeyboardDevice sKeyboard;

// As cGameController of the original (DInputController.cpp).
struct cControllerDevice : cInputDevice {
    std::atomic<int>          connected;
    std::atomic<int>          axisCount;
    std::atomic<unsigned int> buttons;
    std::atomic<float>        axes[PLATFORM_CONTROLLER_AXES];

    cControllerDevice() : connected(0), axisCount(0), buttons(0), axes() { type = CONTROLLER; }
    int ReadState(int index) override
    {
        sPlatformController state;
        PlatformReadController(index, state);
        for (int i = 0; i < PLATFORM_CONTROLLER_AXES; i++)
            axes[i] = state.axes[i];
        axisCount = state.axisCount;
        buttons = state.buttons;
        connected = state.connected;
        return 1;
    }
    int IsButtonPressed(int button) override { return button >= 0 && button < 32 ? (int)(buttons.load() >> button & 1u) : 0; }
    float GetButtonValue(int button) override { return IsButtonPressed(button) ? 1.0f : 0.0f; }
    float GetAxisValue(int axis) override { return axis >= 0 && axis < axisCount ? axes[axis].load() : 0.0f; }
    int GetAxesNum() const override { return axisCount; }
    int IsDeviceConnected() const override { return connected; }
};

static cControllerDevice sControllers[PLATFORM_CONTROLLERS];

static void ReadControllers()
{
    for (int i = 0; i < PLATFORM_CONTROLLERS; i++)
        sControllers[i].ReadState(i);
}

cInputManager  g_theInputManager;
cInputManager *g_inputManager = &g_theInputManager;

int cInputManager::Reset(int /*mode*/) { return 1; }      // force feedback on or off

int cInputManager::Initialise()
{
    sKeyboard.enabled = PlatformStartInput();
    ReadControllers();
    return sKeyboard.enabled;
}

void cInputManager::ShutDown()
{
    sKeyboard.enabled = 0;
    PlatformStopInput();
}

void cInputManager::Poll()
{
    if (sKeyboard.enabled != 0)
        sKeyboard.ReadState(1);
    ReadControllers();
}

cInputDevice *cInputManager::GetDevice(int index, int kind)
{
    if (kind == KEYBOARD && index == 0)
        return &sKeyboard;
    if (kind == CONTROLLER && index >= 0 && index < PLATFORM_CONTROLLERS && sControllers[index].connected)
        return &sControllers[index];
    return 0;
}
