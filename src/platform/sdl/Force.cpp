// Force.cpp -- see Force.h. Port only. The numbers are those the original gives DirectInput (0x004ec820..0x004ed520).
#include "Force.h"
#include <math.h>

static const float STRONGEST = 32767.0f;
static const Sint16 LOWEST_LEVEL = 327;         // 1 %: where shaking begins and ends

static bool EndsByItself(ePlatformForce kind)
{
    return kind == FORCE_JOLT || kind == FORCE_SHAKE;
}

static Sint16 ToLevel(float strength)
{
    return (Sint16)(SDL_clamp(strength, -1.0f, 1.0f) * STRONGEST);
}

static void BuildPush(SDL_HapticConstant &effect, int axes, const sPlatformForce &force)
{
    const float most = 0.99f;
    const float x = force.x < -most ? -most : force.y > most ? most : force.x;      // sic: the original looks at y for the upper end of both
    const float y = SDL_clamp(force.y, -most, most);
    effect.type = SDL_HAPTIC_CONSTANT;
    effect.length = force.seconds > 0.0f ? (Uint32)(force.seconds * 1000.0f) : SDL_HAPTIC_INFINITY;
    if (axes == 1) {
        effect.direction.type = SDL_HAPTIC_STEERING_AXIS;
        effect.level = ToLevel(x);
    } else {
        effect.direction.type = SDL_HAPTIC_CARTESIAN;
        effect.direction.dir[0] = (Sint32)(x * 10000.0f);
        effect.direction.dir[1] = (Sint32)(y * 10000.0f);
        effect.level = ToLevel(sqrtf(x * x + y * y));
    }
}

static void BuildVibration(SDL_HapticPeriodic &effect, int axes, const sPlatformForce &force)
{
    effect.type = SDL_HAPTIC_SINE;
    effect.direction.type = axes == 1 ? SDL_HAPTIC_STEERING_AXIS : SDL_HAPTIC_CARTESIAN;
    if (axes != 1)
        effect.direction.dir[0] = effect.direction.dir[1] = 1;
    // Ten times as long as the frequency says: the original counts the microseconds of a period wrongly.
    effect.period = (Uint16)(10000.0f / SDL_clamp(force.frequency, 1.0f, 300.0f));
    effect.magnitude = ToLevel(force.x);
    effect.length = SDL_HAPTIC_INFINITY;
    if (force.seconds > 0.0f) {
        const float milliseconds = SDL_min(force.seconds, 60.0f) * 1000.0f;
        effect.length = (Uint32)milliseconds;
        effect.attack_length = (Uint16)(milliseconds / 5.0f);
        effect.fade_length = (Uint16)(milliseconds / 3.0f);
        effect.attack_level = effect.fade_level = (Uint16)LOWEST_LEVEL;
    }
}

static void BuildResistance(SDL_HapticCondition &effect, Uint16 type, int axes, const sPlatformForce &force)
{
    effect.type = type;
    effect.length = SDL_HAPTIC_INFINITY;
    effect.direction.type = axes == 1 ? SDL_HAPTIC_STEERING_AXIS : SDL_HAPTIC_CARTESIAN;
    if (axes != 1)
        effect.direction.dir[0] = 1;
    for (int i = 0; i < SDL_min(axes, 2); i++) {
        effect.right_coeff[i] = effect.left_coeff[i] = ToLevel(force.x);
        effect.right_sat[i] = effect.left_sat[i] = 0xffff;
    }
}

void BuildForce(ePlatformForce kind, int axes, const sPlatformForce &force, SDL_HapticEffect &effect)
{
    SDL_zero(effect);
    switch (kind) {
    case FORCE_PUSH:
    case FORCE_JOLT:
        BuildPush(effect.constant, axes, force);
        break;
    case FORCE_VIBRATION:
    case FORCE_SHAKE:
        BuildVibration(effect.periodic, axes, force);
        break;
    case FORCE_SPRING:
        BuildResistance(effect.condition, SDL_HAPTIC_SPRING, axes, force);
        break;
    case FORCE_FRICTION:
        BuildResistance(effect.condition, SDL_HAPTIC_FRICTION, axes, force);
        break;
    case PLATFORM_FORCES:
        break;
    }
}

void cForceDevice::Open(SDL_Joystick *joystick)
{
    if (m_haptic || !SDL_WasInit(SDL_INIT_HAPTIC) || !SDL_IsJoystickHaptic(joystick))
        return;
    m_haptic = SDL_OpenHapticFromJoystick(joystick);
    if (!m_haptic)
        return;
    // Some systems always report two axes. A wheel has one.
    m_axes = SDL_GetJoystickType(joystick) == SDL_JOYSTICK_TYPE_WHEEL ? 1 : SDL_clamp(SDL_GetNumHapticAxes(m_haptic), 1, 2);
    for (int i = 0; i < PLATFORM_FORCES; i++) {
        const ePlatformForce kind = (ePlatformForce)i;
        const sPlatformForce none = { 1, 0.0f, 0.0f, 1.0f, EndsByItself(kind) ? 1.0f : 0.0f };
        SDL_HapticEffect effect;
        BuildForce(kind, m_axes, none, effect);
        m_effects[i].running = false;
        m_effects[i].force = none;
        m_effects[i].id = SDL_HapticEffectSupported(m_haptic, &effect) ? SDL_CreateHapticEffect(m_haptic, &effect) : -1;
    }
    // Gamepads whose driver only plays vibrations are better off with their motors.
    if (m_effects[FORCE_PUSH].id < 0 && m_effects[FORCE_SPRING].id < 0) {
        SDL_CloseHaptic(m_haptic);
        m_haptic = nullptr;
        return;
    }
    SDL_SetHapticAutocenter(m_haptic, 0);       // the game has its own spring
}

void cForceDevice::Close()
{
    if (!m_haptic)
        return;
    SDL_StopHapticEffects(m_haptic);
    SDL_SetHapticAutocenter(m_haptic, 100);
    SDL_CloseHaptic(m_haptic);
    m_haptic = nullptr;
}

void cForceDevice::Set(ePlatformForce kind, const sPlatformForce &force)
{
    if (!m_haptic || kind < 0 || kind >= PLATFORM_FORCES || m_effects[kind].id < 0)
        return;
    sEffect &current = m_effects[kind];
    if (!force.on) {
        if (current.running)
            SDL_StopHapticEffect(m_haptic, current.id);
        current.running = false;
        return;
    }
    if (EndsByItself(kind) ? force.seconds <= 0.0f : current.running && force.x == current.force.x && force.y == current.force.y && force.frequency == current.force.frequency)
        return;             // the game sets spring and friction again and again
    SDL_HapticEffect effect;
    BuildForce(kind, m_axes, force, effect);
    if (!SDL_UpdateHapticEffect(m_haptic, current.id, &effect))
        return;
    if (!current.running || EndsByItself(kind))
        current.running = SDL_RunHapticEffect(m_haptic, current.id, 1);
    current.force = force;
}
