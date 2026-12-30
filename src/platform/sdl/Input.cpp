// Input.cpp -- PlatformInput.h with SDL3. Port only.
#include "PlatformInput.h"
#include <atomic>
#include <SDL3/SDL.h>
#include "Force.h"

struct sKey {
    SDL_Scancode  scancode;
    unsigned char code;
};
static const sKey sKeys[] = {
    { SDL_SCANCODE_ESCAPE, 0x01 }, { SDL_SCANCODE_1, 0x02 }, { SDL_SCANCODE_2, 0x03 }, { SDL_SCANCODE_3, 0x04 },
    { SDL_SCANCODE_4, 0x05 }, { SDL_SCANCODE_5, 0x06 }, { SDL_SCANCODE_6, 0x07 }, { SDL_SCANCODE_7, 0x08 },
    { SDL_SCANCODE_8, 0x09 }, { SDL_SCANCODE_9, 0x0a }, { SDL_SCANCODE_0, 0x0b }, { SDL_SCANCODE_MINUS, 0x0c },
    { SDL_SCANCODE_EQUALS, 0x0d }, { SDL_SCANCODE_BACKSPACE, 0x0e }, { SDL_SCANCODE_TAB, 0x0f }, { SDL_SCANCODE_Q, 0x10 },
    { SDL_SCANCODE_W, 0x11 }, { SDL_SCANCODE_E, 0x12 }, { SDL_SCANCODE_R, 0x13 }, { SDL_SCANCODE_T, 0x14 },
    { SDL_SCANCODE_Y, 0x15 }, { SDL_SCANCODE_U, 0x16 }, { SDL_SCANCODE_I, 0x17 }, { SDL_SCANCODE_O, 0x18 },
    { SDL_SCANCODE_P, 0x19 }, { SDL_SCANCODE_LEFTBRACKET, 0x1a }, { SDL_SCANCODE_RIGHTBRACKET, 0x1b },
    { SDL_SCANCODE_RETURN, 0x1c }, { SDL_SCANCODE_LCTRL, 0x1d }, { SDL_SCANCODE_A, 0x1e }, { SDL_SCANCODE_S, 0x1f },
    { SDL_SCANCODE_D, 0x20 }, { SDL_SCANCODE_F, 0x21 }, { SDL_SCANCODE_G, 0x22 }, { SDL_SCANCODE_H, 0x23 },
    { SDL_SCANCODE_J, 0x24 }, { SDL_SCANCODE_K, 0x25 }, { SDL_SCANCODE_L, 0x26 }, { SDL_SCANCODE_SEMICOLON, 0x27 },
    { SDL_SCANCODE_APOSTROPHE, 0x28 }, { SDL_SCANCODE_GRAVE, 0x29 }, { SDL_SCANCODE_LSHIFT, 0x2a },
    { SDL_SCANCODE_BACKSLASH, 0x2b }, { SDL_SCANCODE_NONUSHASH, 0x2b },     // the same key, its name depends on the keyboard
    { SDL_SCANCODE_Z, 0x2c }, { SDL_SCANCODE_X, 0x2d }, { SDL_SCANCODE_C, 0x2e }, { SDL_SCANCODE_V, 0x2f },
    { SDL_SCANCODE_B, 0x30 }, { SDL_SCANCODE_N, 0x31 }, { SDL_SCANCODE_M, 0x32 }, { SDL_SCANCODE_COMMA, 0x33 },
    { SDL_SCANCODE_PERIOD, 0x34 }, { SDL_SCANCODE_SLASH, 0x35 }, { SDL_SCANCODE_RSHIFT, 0x36 },
    { SDL_SCANCODE_KP_MULTIPLY, 0x37 }, { SDL_SCANCODE_LALT, 0x38 }, { SDL_SCANCODE_SPACE, 0x39 },
    { SDL_SCANCODE_CAPSLOCK, 0x3a }, { SDL_SCANCODE_F1, 0x3b }, { SDL_SCANCODE_F2, 0x3c }, { SDL_SCANCODE_F3, 0x3d },
    { SDL_SCANCODE_F4, 0x3e }, { SDL_SCANCODE_F5, 0x3f }, { SDL_SCANCODE_F6, 0x40 }, { SDL_SCANCODE_F7, 0x41 },
    { SDL_SCANCODE_F8, 0x42 }, { SDL_SCANCODE_F9, 0x43 }, { SDL_SCANCODE_F10, 0x44 }, { SDL_SCANCODE_NUMLOCKCLEAR, 0x45 },
    { SDL_SCANCODE_SCROLLLOCK, 0x46 }, { SDL_SCANCODE_KP_7, 0x47 }, { SDL_SCANCODE_KP_8, 0x48 }, { SDL_SCANCODE_KP_9, 0x49 },
    { SDL_SCANCODE_KP_MINUS, 0x4a }, { SDL_SCANCODE_KP_4, 0x4b }, { SDL_SCANCODE_KP_5, 0x4c }, { SDL_SCANCODE_KP_6, 0x4d },
    { SDL_SCANCODE_KP_PLUS, 0x4e }, { SDL_SCANCODE_KP_1, 0x4f }, { SDL_SCANCODE_KP_2, 0x50 }, { SDL_SCANCODE_KP_3, 0x51 },
    { SDL_SCANCODE_KP_0, 0x52 }, { SDL_SCANCODE_KP_PERIOD, 0x53 }, { SDL_SCANCODE_NONUSBACKSLASH, 0x56 },
    { SDL_SCANCODE_F11, 0x57 }, { SDL_SCANCODE_F12, 0x58 }, { SDL_SCANCODE_F13, 0x64 }, { SDL_SCANCODE_F14, 0x65 },
    { SDL_SCANCODE_F15, 0x66 }, { SDL_SCANCODE_INTERNATIONAL2, 0x70 }, { SDL_SCANCODE_INTERNATIONAL1, 0x73 },
    { SDL_SCANCODE_INTERNATIONAL4, 0x79 }, { SDL_SCANCODE_INTERNATIONAL5, 0x7b }, { SDL_SCANCODE_INTERNATIONAL3, 0x7d },
    { SDL_SCANCODE_KP_COMMA, 0x7e }, { SDL_SCANCODE_KP_EQUALS, 0x8d }, { SDL_SCANCODE_KP_ENTER, 0x9c },
    { SDL_SCANCODE_RCTRL, 0x9d }, { SDL_SCANCODE_KP_DIVIDE, 0xb5 }, { SDL_SCANCODE_PRINTSCREEN, 0xb7 },
    { SDL_SCANCODE_RALT, 0xb8 }, { SDL_SCANCODE_PAUSE, 0xc5 }, { SDL_SCANCODE_HOME, 0xc7 }, { SDL_SCANCODE_UP, 0xc8 },
    { SDL_SCANCODE_PAGEUP, 0xc9 }, { SDL_SCANCODE_LEFT, 0xcb }, { SDL_SCANCODE_RIGHT, 0xcd }, { SDL_SCANCODE_END, 0xcf },
    { SDL_SCANCODE_DOWN, 0xd0 }, { SDL_SCANCODE_PAGEDOWN, 0xd1 }, { SDL_SCANCODE_INSERT, 0xd2 }, { SDL_SCANCODE_DELETE, 0xd3 },
    { SDL_SCANCODE_LGUI, 0xdb }, { SDL_SCANCODE_RGUI, 0xdc }, { SDL_SCANCODE_APPLICATION, 0xdd }
};

enum { KEY_DOWN = 1, KEY_NEW = 2 };     // KEY_NEW: pressed since the last PlatformReadKeys
static std::atomic<unsigned char> sState[PLATFORM_KEYS];
static bool sStarted;

static struct {
    float  x, y;
    bool   moved;
    Uint32 held, pressed;           // pressed: since the last PlatformReadMouse
} sMouse;
static const SDL_MouseID TEST_MOUSE = 0x4c523200;       // its places are already parts of the window
static const Uint8 sMouseButtons[] = { SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE };

// Whether the event is for the game. A window behind others also hears of a mouse that passes over it.
static bool IsForGame(SDL_WindowID id, SDL_MouseID mouse)
{
    SDL_Window *window = SDL_GetWindowFromID(id);
    return mouse == TEST_MOUSE || (window && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS));
}

static void WatchMouse(const SDL_Event &event)
{
    if (event.type == SDL_EVENT_MOUSE_MOTION && IsForGame(event.motion.windowID, event.motion.which)) {
        int width = 1, height = 1;
        if (event.motion.which != TEST_MOUSE && (!SDL_GetWindowSize(SDL_GetWindowFromID(event.motion.windowID), &width, &height) || width <= 0 || height <= 0))
            return;
        sMouse.x = event.motion.x / (float)width;
        sMouse.y = event.motion.y / (float)height;
        sMouse.moved = true;
    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        for (int i = 0; i < (int)SDL_arraysize(sMouseButtons); i++) {
            if (sMouseButtons[i] != event.button.button)
                continue;
            if (!event.button.down)
                sMouse.held &= ~(1u << i);
            else if (IsForGame(event.button.windowID, event.button.which)) {
                sMouse.held |= 1u << i;
                sMouse.pressed |= 1u << i;
            }
        }
    }
}

void PlatformReadMouse(sPlatformMouse &mouse)
{
    mouse.moved = sMouse.moved;
    mouse.x = sMouse.x;
    mouse.y = sMouse.y;
    mouse.buttons = sMouse.held | sMouse.pressed;
    sMouse.moved = false;
    sMouse.pressed = 0;
}

int PlatformSendMouse(float x, float y)
{
    SDL_Event event = {};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.which = TEST_MOUSE;
    event.motion.x = x;
    event.motion.y = y;
    return SDL_PushEvent(&event);
}

int PlatformSendMouseButton(int button, int down)
{
    if (button < 0 || button >= (int)SDL_arraysize(sMouseButtons))
        return 0;
    SDL_Event event = {};
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.which = TEST_MOUSE;
    event.button.button = sMouseButtons[button];
    event.button.down = down != 0;
    return SDL_PushEvent(&event);
}

// SDL calls it for each event before the main loop gets it. When the window loses the focus, SDL lets go of all keys itself.
static bool SDLCALL WatchKeys(void * /*unused*/, SDL_Event *event)
{
    WatchMouse(*event);
    if ((event->type != SDL_EVENT_KEY_DOWN && event->type != SDL_EVENT_KEY_UP) || event->key.repeat)
        return true;
    for (const sKey &key : sKeys) {
        if (key.scancode == event->key.scancode) {
            if (event->key.down)
                sState[key.code] = KEY_DOWN | KEY_NEW;
            else
                sState[key.code].fetch_and(KEY_NEW);
        }
    }
    return true;
}

int PlatformSendKey(int code, int down)
{
    for (const sKey &key : sKeys) {
        if (key.code == code) {
            SDL_Event event = {};
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.scancode = key.scancode;
            if (key.scancode == SDL_SCANCODE_F10)       // the only one whose meaning counts here (Window.cpp): letters come another way
                event.key.key = SDLK_F10;
            event.key.down = down != 0;
            return SDL_PushEvent(&event);
        }
    }
    return 0;
}

// Which button of a controller has which number. The numbers fit the ones for menus (0 yes, 1 back, 8 pause) and the default controls of the original:
// 0 accelerate, 3 brake, 4 reverse, 6 weapon, 7 special attack, 1 action, 2 look back. So the buttons are where the PlayStation 2 has them, but for look
// back: that was the left trigger, which sLegoControllerMappings::MapGamepad needs.
struct sButton {
    SDL_GamepadButton button;
    int               number;
};
static const sButton sButtons[] = {
    { SDL_GAMEPAD_BUTTON_SOUTH, 0 }, { SDL_GAMEPAD_BUTTON_EAST, 1 }, { SDL_GAMEPAD_BUTTON_WEST, 3 }, { SDL_GAMEPAD_BUTTON_NORTH, 4 },
    { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 6 }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 7 }, { SDL_GAMEPAD_BUTTON_START, 8 },
    { SDL_GAMEPAD_BUTTON_BACK, 9 }, { SDL_GAMEPAD_BUTTON_LEFT_STICK, 11 }, { SDL_GAMEPAD_BUTTON_RIGHT_STICK, 2 }
};

// The open controllers; joystick belongs to gamepad if there is one. SDL_LockJoysticks guards them, as the input thread reads.
struct sSlot {
    SDL_Joystick *joystick;
    SDL_Gamepad  *gamepad;          // 0: SDL does not know the layout
    cForceDevice  forces;
};
static sSlot sSlots[PLATFORM_CONTROLLERS];

static void CloseSlot(sSlot &slot)
{
    slot.forces.Close();
    if (slot.gamepad)
        SDL_CloseGamepad(slot.gamepad);
    else if (slot.joystick)
        SDL_CloseJoystick(slot.joystick);
    slot.gamepad = 0;
    slot.joystick = 0;
}

static bool IsOpen(SDL_JoystickID id)
{
    for (const sSlot &slot : sSlots)
        if (slot.joystick && SDL_GetJoystickID(slot.joystick) == id)
            return true;
    return false;
}

static void OpenControllers(const SDL_JoystickID *ids, int count, bool gamepads)
{
    for (int i = 0; i < count; i++) {
        if (SDL_IsGamepad(ids[i]) != gamepads || IsOpen(ids[i]))
            continue;
        for (sSlot &slot : sSlots) {
            if (slot.joystick)
                continue;
            slot.gamepad = gamepads ? SDL_OpenGamepad(ids[i]) : 0;
            slot.joystick = gamepads ? SDL_GetGamepadJoystick(slot.gamepad) : SDL_OpenJoystick(ids[i]);
            if (slot.joystick)
                slot.forces.Open(slot.joystick);
            break;
        }
    }
}

void PlatformUpdateControllers()
{
    if (!SDL_WasInit(SDL_INIT_GAMEPAD))
        return;
    SDL_LockJoysticks();
    for (sSlot &slot : sSlots)
        if (slot.joystick && !SDL_JoystickConnected(slot.joystick))
            CloseSlot(slot);
    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    if (ids) {
        OpenControllers(ids, count, true);          // the rest may be a wheel, but also something that only looks like a controller
        OpenControllers(ids, count, false);
        SDL_free(ids);
    }
    SDL_UnlockJoysticks();
}

static float ToUnit(Sint16 value)
{
    return value <= -SDL_JOYSTICK_AXIS_MAX ? -1.0f : (float)value / (float)SDL_JOYSTICK_AXIS_MAX;
}

// A stick rarely rests exactly in the middle: the first tenth is taken as the middle.
static float StickAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis)
{
    const float rest = 0.1f;
    float value = ToUnit(SDL_GetGamepadAxis(gamepad, axis));
    if (value > rest)
        return (value - rest) / (1.0f - rest);
    if (value < -rest)
        return (value + rest) / (1.0f - rest);
    return 0.0f;
}

static void ReadGamepad(SDL_Gamepad *gamepad, sPlatformController &controller)
{
    controller.isGamepad = 1;
    controller.axisCount = 4;
    for (int i = 0; i < 4; i++)
        controller.axes[i] = StickAxis(gamepad, (SDL_GamepadAxis)(SDL_GAMEPAD_AXIS_LEFTX + i));
    if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT))
        controller.axes[0] = -1.0f;
    if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT))
        controller.axes[0] = 1.0f;
    if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP))
        controller.axes[1] = -1.0f;
    if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN))
        controller.axes[1] = 1.0f;
    for (const sButton &button : sButtons)
        if (SDL_GetGamepadButton(gamepad, button.button))
            controller.buttons |= 1u << button.number;
    if (SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > SDL_JOYSTICK_AXIS_MAX / 2)
        controller.buttons |= 1u << PLATFORM_RIGHT_TRIGGER;
    if (SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > SDL_JOYSTICK_AXIS_MAX / 2)
        controller.buttons |= 1u << PLATFORM_LEFT_TRIGGER;
}

// As the original: the numbers of the device itself, and axes after the first that rest at an end (pedals) run from 0 to one side.
static void ReadJoystick(SDL_Joystick *joystick, sPlatformController &controller)
{
    int count = SDL_GetNumJoystickAxes(joystick);
    controller.axisCount = SDL_clamp(count, 0, (int)PLATFORM_CONTROLLER_AXES);
    for (int i = 0; i < controller.axisCount; i++) {
        float value = ToUnit(SDL_GetJoystickAxis(joystick, i));
        Sint16 start;
        if (i > 0 && count > 2 && SDL_GetJoystickAxisInitialState(joystick, i, &start)) {
            if (ToUnit(start) > 0.5f)
                value = (value - 1.0f) * 0.5f;
            else if (ToUnit(start) < -0.5f)
                value = (value + 1.0f) * 0.5f;
        }
        controller.axes[i] = value;
    }
    for (int i = 0; i < 32; i++)
        if (SDL_GetJoystickButton(joystick, i))
            controller.buttons |= 1u << i;
    Uint8 hat = SDL_GetNumJoystickHats(joystick) > 0 ? SDL_GetJoystickHat(joystick, 0) : (Uint8)SDL_HAT_CENTERED;
    if (hat & (SDL_HAT_LEFT | SDL_HAT_RIGHT))
        controller.axes[0] = hat & SDL_HAT_LEFT ? -1.0f : 1.0f;
    if (hat & (SDL_HAT_UP | SDL_HAT_DOWN))
        controller.axes[1] = hat & SDL_HAT_UP ? -1.0f : 1.0f;
}

void PlatformReadController(int index, sPlatformController &controller)
{
    controller = sPlatformController();
    if (index < 0 || index >= PLATFORM_CONTROLLERS)
        return;
    SDL_LockJoysticks();
    const sSlot &slot = sSlots[index];
    if (slot.joystick && SDL_JoystickConnected(slot.joystick)) {
        controller.connected = 1;
        controller.canRumble = SDL_GetBooleanProperty(SDL_GetJoystickProperties(slot.joystick), SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
        controller.hasForces = slot.forces.IsOpen();
        if (slot.gamepad)
            ReadGamepad(slot.gamepad, controller);
        else
            ReadJoystick(slot.joystick, controller);
    }
    SDL_UnlockJoysticks();
}

// In sixteen steps, so that a slow change does not send something to the controller at every call.
static Uint16 MotorSpeed(float strength)
{
    int step = (int)(SDL_clamp(strength, 0.0f, 1.0f) * 15.0f + 0.5f);
    return (Uint16)(step * 0x1111);
}

void PlatformRumbleController(int index, float strong, float light)
{
    if (index < 0 || index >= PLATFORM_CONTROLLERS)
        return;
    SDL_LockJoysticks();
    if (sSlots[index].joystick)
        SDL_RumbleJoystick(sSlots[index].joystick, MotorSpeed(strong), MotorSpeed(light), 1000);
    SDL_UnlockJoysticks();
}

void PlatformSetForce(int index, ePlatformForce kind, const sPlatformForce &force)
{
    if (index < 0 || index >= PLATFORM_CONTROLLERS)
        return;
    SDL_LockJoysticks();
    if (sSlots[index].joystick && SDL_JoystickConnected(sSlots[index].joystick))
        sSlots[index].forces.Set(kind, force);
    SDL_UnlockJoysticks();
}

int PlatformStartInput()
{
    if (sStarted)
        return 1;
    for (std::atomic<unsigned char> &state : sState)
        state = 0;
    sMouse = {};
    if (!SDL_InitSubSystem(SDL_INIT_EVENTS))
        return 0;
    sStarted = SDL_AddEventWatch(WatchKeys, 0);
    if (!sStarted)
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
    else if (SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {     // the game can be played without
        SDL_InitSubSystem(SDL_INIT_HAPTIC);             // and without forces
        PlatformUpdateControllers();
    }
    return sStarted;
}

void PlatformStopInput()
{
    if (!sStarted)
        return;
    if (SDL_WasInit(SDL_INIT_GAMEPAD)) {
        SDL_LockJoysticks();
        for (sSlot &slot : sSlots)
            CloseSlot(slot);
        SDL_UnlockJoysticks();
        if (SDL_WasInit(SDL_INIT_HAPTIC))
            SDL_QuitSubSystem(SDL_INIT_HAPTIC);
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    }
    SDL_RemoveEventWatch(WatchKeys, 0);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    sStarted = false;
}

void PlatformReadKeys(unsigned char (&pressed)[PLATFORM_KEYS])
{
    for (int i = 0; i < PLATFORM_KEYS; i++)
        pressed[i] = sState[i].fetch_and(KEY_DOWN) != 0;
}
