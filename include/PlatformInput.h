#ifndef LR2_PLATFORMINPUT_H
#define LR2_PLATFORMINPUT_H

// The keyboard as the game reads it. Port only; implemented in src/platform/sdl/Input.cpp. Starting and stopping is for the main
// thread, which also has to fetch the events (PlatformNextEvent): the state changes with them. Reading is allowed in every thread.

int  PlatformStartInput();      // 0 = failed
void PlatformStopInput();

// Keys have the numbers of the original, which are in saved games as well: the scan codes of a PC keyboard (set 1), with 0x80 added
// for those that send 0xe0 first. They name the place of a key, not what is printed on it.
enum { PLATFORM_KEYS = 256 };

// pressed[key] is 1 for each key that is held down or was pressed since the last call, however shortly, else 0. While the window
// does not have the focus no key is pressed.
void PlatformReadKeys(unsigned char (&pressed)[PLATFORM_KEYS]);

#endif // LR2_PLATFORMINPUT_H
