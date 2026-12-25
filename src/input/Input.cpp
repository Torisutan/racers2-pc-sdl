// Input.cpp -- the input devices on top of PlatformInput.h, for builds without DirectInput. Port only. Only the keyboard so far; the
// rest of step 6 in docs/ROADMAP.md is missing.
#include "InputManager.h"
#include <atomic>
#include "InputDevice.h"
#include "PlatformInput.h"

enum { KEYBOARD = 1 };      // cInputDevice::type

// As cKeyboardDevice of the original (DInputKeyboard.cpp). The input thread writes the keys, menus read them in the main thread.
struct cKeyboard : cInputDevice {
    std::atomic<unsigned char> keys[PLATFORM_KEYS];

    cKeyboard() : keys() { type = KEYBOARD; }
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

static cKeyboard sKeyboard;

cInputManager  g_theInputManager;
cInputManager *g_inputManager = &g_theInputManager;

int cInputManager::Reset(int /*mode*/) { return 1; }      // force feedback on or off

int cInputManager::Initialise()
{
    sKeyboard.enabled = PlatformStartInput();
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
}

cInputDevice *cInputManager::GetDevice(int index, int kind)
{
    return index == 0 && kind == KEYBOARD ? &sKeyboard : 0;
}
