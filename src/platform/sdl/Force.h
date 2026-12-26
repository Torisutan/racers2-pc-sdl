// Force.h -- the forces of a wheel or joystick with SDL's haptic part. Only for Input.cpp, whose lock guards it.
#ifndef LR2_SDL_FORCE_H
#define LR2_SDL_FORCE_H
#include <SDL3/SDL.h>
#include "PlatformInput.h"

// The effect as SDL wants it. axes: 1 for a wheel, 2 for a joystick.
void BuildForce(ePlatformForce kind, int axes, const sPlatformForce &force, SDL_HapticEffect &effect);

class cForceDevice {
public:
    cForceDevice() : m_haptic(nullptr), m_axes(0), m_effects() {}
    void Open(SDL_Joystick *joystick);          // does nothing if the device cannot push
    void Close();
    bool IsOpen() const { return m_haptic != nullptr; }
    void Set(ePlatformForce kind, const sPlatformForce &force);

private:
    struct sEffect {
        int                id;                  // -1: the device does not have this one
        bool               running;
        sPlatformForce     force;               // what it was started with
    };
    SDL_Haptic *m_haptic;
    int         m_axes;
    sEffect     m_effects[PLATFORM_FORCES];
};

#endif // LR2_SDL_FORCE_H
