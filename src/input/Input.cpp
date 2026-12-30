// Input.cpp -- the input devices on top of PlatformInput.h. Port only; the original has DirectInput
// here (0x004aece0..0x004af290, 0x004ec3d0..0x004ee1f0).
// The mouse is not one of them: cMouseControl reads it.
#include "InputManager.h"
#include <atomic>
#include "InputDevice.h"
#include "PlatformInput.h"
#include "PlatformTime.h"

enum { KEYBOARD = 1, CONTROLLER = 3 };      // cInputDevice::type

// The input thread writes the keys, menus read them in the main thread.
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

// An effect that ends by itself. The game starts it from the main thread, the input thread plays it from its next read on.
struct cTimedEffect {
    cTimedEffect() : request(NO_REQUEST), requestSeconds(0.0f), strength(0.0f), milliseconds(0.0f), start(0) {}
    void Start(float newStrength, float seconds)
    {
        requestSeconds = seconds;
        request = newStrength < 0.0f ? -newStrength : newStrength;      // the sign is the direction, which a motor does not have
    }
    void Stop() { request = 0.0f; }
    // The strength now; with `fade` it rises over the first fifth and falls over the last third, as in BuildDualFormat.
    float Play(unsigned int now, bool fade)
    {
        float newStrength = request.exchange(NO_REQUEST);
        if (newStrength != NO_REQUEST) {
            strength = newStrength;
            milliseconds = requestSeconds * 1000.0f;
            start = now;
        }
        float time = (float)(now - start);
        if (strength == 0.0f || time >= milliseconds) {
            strength = 0.0f;
            return 0.0f;
        }
        float level = 1.0f;
        if (fade && time < milliseconds / 5.0f)
            level = time / (milliseconds / 5.0f);
        else if (fade && milliseconds - time < milliseconds / 3.0f)
            level = (milliseconds - time) / (milliseconds / 3.0f);
        return strength * level;
    }

private:
    static constexpr float NO_REQUEST = -1.0f;
    std::atomic<float> request, requestSeconds;
    float        strength, milliseconds;        // only for the input thread
    unsigned int start;
};

// One force of a wheel. The game asks for it from the main thread, the input thread hands it to the device, which may take a while.
struct cForceRequest {
    cForceRequest() : request(NOTHING), x(0.0f), y(0.0f), frequency(0.0f), seconds(0.0f) {}
    void Start(float newX, float newY, float newFrequency, float newSeconds)
    {
        x = newX;
        y = newY;
        frequency = newFrequency;
        seconds = newSeconds;
        request = START;                // last: the input thread takes the numbers after it
    }
    void Stop() { request = STOP; }
    void Send(int index, ePlatformForce kind)
    {
        const int wanted = request.exchange(NOTHING);
        if (wanted == NOTHING)
            return;
        const sPlatformForce force = { wanted == START, x, y, frequency, seconds };
        PlatformSetForce(index, kind, force);
    }

private:
    enum { NOTHING, START, STOP };
    std::atomic<int>   request;
    std::atomic<float> x, y, frequency, seconds;
};

// As cGameController of the original. In a gamepad its force feedback becomes the two motors: pushes, jolts and
// the shaking of the camera go to the strong one, the vibration of the special attack to the light one. Spring and friction
// only make sense in a wheel.
struct cControllerDevice : cInputDevice {
    std::atomic<int>          connected, isGamepad;
    std::atomic<int>          axisCount;
    std::atomic<unsigned int> buttons;
    std::atomic<float>        axes[PLATFORM_CONTROLLER_AXES];
    std::atomic<int>          canRumble, hasForces, feedbackOn;
    cForceRequest             forces[PLATFORM_FORCES];
    std::atomic<float>        push, vibration;
    cTimedEffect              jolt, shake;
    bool                      rumbling;     // only for the input thread

    cControllerDevice()
        : connected(0), isGamepad(0), axisCount(0), buttons(0), axes(), canRumble(0), hasForces(0), feedbackOn(0), push(0.0f), vibration(0.0f), rumbling(false)
    {
        type = CONTROLLER;
    }
    int ReadState(int index) override
    {
        sPlatformController state;
        PlatformReadController(index, state);
        for (int i = 0; i < PLATFORM_CONTROLLER_AXES; i++)
            axes[i] = state.axes[i];
        axisCount = state.axisCount;
        buttons = state.buttons;
        canRumble = state.canRumble;
        hasForces = state.hasForces;
        isGamepad = state.isGamepad;
        connected = state.connected;
        if (!connected)
            RemoveAllForces();
        for (int i = 0; i < PLATFORM_FORCES; i++)
            forces[i].Send(index, (ePlatformForce)i);
        if (!hasForces)
            Rumble(index);
        return 1;
    }
    void Rumble(int index)
    {
        unsigned int now = PlatformMilliseconds();
        float strong = push + jolt.Play(now, false) + shake.Play(now, true);
        float light = vibration;
        bool rumble = strong > 0.0f || light > 0.0f;
        if (rumble || rumbling)
            PlatformRumbleController(index, strong, light);
        rumbling = rumble;
    }
    int IsButtonPressed(int button) override { return button >= 0 && button < 32 ? (int)(buttons.load() >> button & 1u) : 0; }
    float GetButtonValue(int button) override { return IsButtonPressed(button) ? 1.0f : 0.0f; }
    float GetAxisValue(int axis) override { return axis >= 0 && axis < axisCount ? axes[axis].load() : 0.0f; }
    int GetAxesNum() const override { return axisCount; }
    int IsDeviceConnected() const override { return connected; }

    int IsAForceFeedbackDevice() const override { return canRumble || hasForces; }
    void SwitchForceFeedBack(int on) override
    {
        feedbackOn = on != 0;
        if (on == 0)
            RemoveAllForces();
    }
    void ApplyConstantForce(unsigned int dir, float strength) override
    {
        if (!feedbackOn || dir > 1)
            return;
        push = strength < 0.0f ? -strength : strength;
        forces[FORCE_PUSH].Start(dir == 0 ? strength : 0.0f, dir == 0 ? 0.0f : strength, 0.0f, 0.0f);
    }
    void ApplySpring(float strength) override
    {
        if (feedbackOn)
            forces[FORCE_SPRING].Start(strength, 0.0f, 0.0f, 0.0f);
    }
    void ApplyFriction(float strength) override
    {
        if (feedbackOn)
            forces[FORCE_FRICTION].Start(strength, 0.0f, 0.0f, 0.0f);
    }
    void ApplyJolt(float strength) override
    {
        if (!feedbackOn)
            return;
        jolt.Start(strength, 0.1f);
        forces[FORCE_JOLT].Start(strength, strength, 0.0f, 0.1f);
    }
    void ApplySinePeriodic(float frequency, float strength) override
    {
        if (!feedbackOn)
            return;
        vibration = strength;
        forces[FORCE_VIBRATION].Start(strength, 0.0f, frequency, 0.0f);
    }
    void ApplyRumble(float frequency, float strength, float seconds) override
    {
        if (!feedbackOn)
            return;
        shake.Start(strength, seconds);
        forces[FORCE_SHAKE].Start(strength, 0.0f, frequency, seconds);
    }
    void RemoveConstantForce() override
    {
        push = 0.0f;
        forces[FORCE_PUSH].Stop();
    }
    void RemoveSpring() override { forces[FORCE_SPRING].Stop(); }
    void RemoveFriction() override { forces[FORCE_FRICTION].Stop(); }
    void RemoveSinePeriodic() override
    {
        vibration = 0.0f;
        forces[FORCE_VIBRATION].Stop();
    }
    void RemoveJolt() override
    {
        jolt.Stop();
        forces[FORCE_JOLT].Stop();
    }
    void RemoveRumble() override
    {
        shake.Stop();
        forces[FORCE_SHAKE].Stop();
    }
    void RemoveAllForces() override
    {
        push = 0.0f;
        vibration = 0.0f;
        jolt.Stop();
        shake.Stop();
        for (cForceRequest &force : forces)
            force.Stop();
    }
};

static cControllerDevice sControllers[PLATFORM_CONTROLLERS];

static void ReadControllers()
{
    for (int i = 0; i < PLATFORM_CONTROLLERS; i++)
        sControllers[i].ReadState(i);
}

cInputManager  g_theInputManager;
cInputManager *g_inputManager = &g_theInputManager;

// Force feedback on or off.
int cInputManager::Reset(int mode)
{
    for (cControllerDevice &controller : sControllers)
        if (controller.IsAForceFeedbackDevice())
            controller.SwitchForceFeedBack(mode);
    return 1;
}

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
    if (kind == GAMEPAD && index >= 0 && index < PLATFORM_CONTROLLERS && sControllers[index].connected && sControllers[index].isGamepad)
        return &sControllers[index];
    return 0;
}
