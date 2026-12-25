// ForceEffect.cpp [inferred compiland name] -- one DirectInput force-feedback effect (PC-only, no PS2 twin).
// All names [inferred].
#ifndef LR2_FORCEEFFECT_H
#define LR2_FORCEEFFECT_H
#include "LayoutCheck.h"

struct IDirectInputDevice8A;
struct IDirectInputEffect;

// The effect kinds the constructor takes; also the order of cGameController::m_effects.
enum {
    EFFECT_CONSTANT,
    EFFECT_FRICTION,
    EFFECT_SPRING,
    EFFECT_SINE,
    EFFECT_SQUARE,
    EFFECT_JOLT,
    EFFECT_RUMBLE,
    NUM_EFFECTS
};

struct cForceEffect {
    IDirectInputDevice8A *m_device;    // +0x00
    IDirectInputEffect   *m_effect;    // +0x04  made by IDirectInputDevice8::CreateEffect
    int                   m_dirty;     // +0x08  set by the Apply functions, cleared by Stop
    int                   m_numAxes;   // +0x0c  at most 2
    char                  m_pad10[0xd0];
    int                   m_fieldE0;   // +0xe0

    cForceEffect();                                                       // 0x004ec670
    cForceEffect(IDirectInputDevice8A *device, int kind, unsigned type);  // 0x004ec680

    ~cForceEffect();       // empty, not inline: 0x004ee190 and 0x004edb50 call the shared empty body 0x00479030

    void ApplyA(float x, float y);           // 0x004ed520  constant force
    void ApplyB(float k);                    // 0x004ed580  spring
    void ApplyC(float k);                    // 0x004ed5e0  friction
    void ApplyD(float x, float y);           // 0x004ed640  jolt
    void ApplyE(float a, float b);           // 0x004ed6a0  sine
    void ApplyF(float a, float b, float c);  // 0x004ed700  rumble
    void ApplyG(float a, float b, float c);  // 0x004ed760  square
    int  Stop();                             // 0x004ed7c0
    int  Release();                          // 0x004ed810
};
LR2_CHECK(sizeof(cForceEffect) == 0xe4);

extern HRESULT g_lastHR;   // 0x006e4634  [inferred name] result of the last call on a controller or an effect

#endif // LR2_FORCEEFFECT_H
