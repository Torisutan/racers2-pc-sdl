#ifndef LR2_PLATFORMINPUT_H
#define LR2_PLATFORMINPUT_H

// The keyboard and the controllers as the game reads them. Port only; implemented in src/platform/sdl/Input.cpp. Starting and stopping is for the main
// thread, which also has to fetch the events (PlatformNextEvent): the state changes with them. Reading is allowed in every thread.

int  PlatformStartInput();      // 0 = failed
void PlatformStopInput();

// Keys have the numbers of the original, which are in saved games as well: the scan codes of a PC keyboard (set 1), with 0x80 added
// for those that send 0xe0 first. They name the place of a key, not what is printed on it.
enum { PLATFORM_KEYS = 256 };

// pressed[key] is 1 for each key that is held down or was pressed since the last call, however shortly, else 0. While the window
// does not have the focus no key is pressed.
void PlatformReadKeys(unsigned char (&pressed)[PLATFORM_KEYS]);

// For tests: lets SDL report that a key was pressed (down = 1) or let go, as if it came from the keyboard. For the main thread. 0 = failed.
int  PlatformSendKey(int key, int down);

// The mouse, since the last call. Unlike the rest only for the main thread. While the window does not have the focus, nothing arrives.
struct sPlatformMouse {
    int          moved;
    float        x, y;              // where it is in the window: 0 and 0 at the top left, 1 and 1 at the bottom right
    unsigned int buttons;           // bit 0 the left, 1 the right, 2 the middle one: held down or pressed since then, however shortly
};
void PlatformReadMouse(sPlatformMouse &mouse);

// For tests, as PlatformSendKey: moves it to a place in the window, presses a button (0 is the left one) or lets go of it.
int  PlatformSendMouse(float x, float y);
int  PlatformSendMouseButton(int button, int down);

// A controller. axes are -1..1 and 0 at rest: 0 and 1 the left stick or the directional buttons (right and down are positive), 2 and
// 3 the right stick. One without a known layout (a wheel for example) has its own first axes instead, up to six.
enum { PLATFORM_CONTROLLERS = 2, PLATFORM_CONTROLLER_AXES = 6 };
enum { PLATFORM_LEFT_TRIGGER = 5, PLATFORM_RIGHT_TRIGGER = 10 };     // the numbers of these buttons of a gamepad
struct sPlatformController {
    int          connected;
    int          canRumble;
    int          hasForces;         // PlatformSetForce does something
    int          isGamepad;         // its layout is known: buttons and axes are where they are on every gamepad
    int          axisCount;
    float        axes[PLATFORM_CONTROLLER_AXES];
    unsigned int buttons;           // bit n: button n is held down. The order is in Input.cpp
};

// All 0 if there is no such controller. One that is unplugged leaves its place free for the next one.
void PlatformReadController(int index, sPlatformController &controller);

// Lets the slow, strong motor and the fast, light one run at 0..1 of their strength until the next call, at most for a second.
void PlatformRumbleController(int index, float strong, float light);

// The forces of a wheel or joystick. Each kind runs by itself, beside the others.
enum ePlatformForce {
    FORCE_PUSH,         // x and y: -1..1, a wheel only has x
    FORCE_JOLT,         // the same for `seconds`
    FORCE_SPRING,       // x: 0..1, how strongly it is pulled to the middle
    FORCE_FRICTION,     // x: 0..1, how strongly it resists being turned
    FORCE_VIBRATION,    // x: 0..1, and `frequency`
    FORCE_SHAKE,        // the same for `seconds`, rising and falling
    PLATFORM_FORCES
};
struct sPlatformForce {
    int   on;           // 0: stops it
    float x, y, frequency, seconds;
};

// Starts, changes or stops one. May wait for the device, so better not in the thread of the game. Nothing happens if the device cannot do it.
void PlatformSetForce(int index, ePlatformForce kind, const sPlatformForce &force);

// PlatformNextEvent calls it when a controller was plugged in or out.
void PlatformUpdateControllers();

#endif // LR2_PLATFORMINPUT_H
