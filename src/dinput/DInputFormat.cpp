// DInputFormat.cpp [inferred] — PC DirectInput 8 per-kind force-feedback parameter-block builders.
// CORRECTED 10.12.2026: the buffers are DIEFFECT blocks, not DIDATAFORMATs -- +0 dwSize 0x38, +4 dwFlags 0x12
// (DIEFF_CARTESIAN|DIEFF_OBJECTOFFSETS), +8 INFINITE, +0x10 DI_FFNOMINALMAX, +0x14 DIEB_NOTRIGGER, +0x2c 0x18 =
// sizeof(DICONDITION), and ForceEffect.cpp hands the result to IDirectInputEffect::SetParameters as LPCDIEFFECT.
// No PS2 twin. Byte-match target. Backend sp5/8966 /O2.
//
// Each builder owns a static descriptor buffer (pointer @PTR, once-init guard bitmask + init flag)
// and, on the first call, fills the DIDATAFORMAT header + object-format array; every call then
// writes the FP-scaled/rounded axis range into the object array and returns the buffer pointer.
//
// The rounding is the dev inline FloatToInt (include/FloatToInt.h): round-to-nearest fld/fistp.
#include "FloatToInt.h"
#include "FMemset.h"   // fmemset -- the engine's fast fill
#include "FMemclear.h" // fmemclear -- the zero-fill twin
#include <dinput.h>   // DIEFFECT (the buffers are force-feedback effect parameter blocks)
#include "MathsConstants.h"

// ---- Curve builder (OG FUN_00473140, 0x00473140, 3B; [inferred]) ----
// Stub: ignores its args and returns 0 (null descriptor). `xor eax,eax; ret`.
char *BuildCurveFormat()
{
    return 0;
}

// The axes every effect uses. Name [inferred].
static DWORD EffectAxes[2] = { DIJOFS_X, DIJOFS_Y };   // 0x0054b0fc

// ---- Button builder (OG FUN_004ecbe0, 0x004ecbe0, 400B; [inferred]) ----
// The effect, its condition and the direction lie one behind the other in one static block. `coefficient` is the strength
// on both sides of the centre, 0 to 1.
DIEFFECT *BuildButtonFormat(unsigned int axes, float coefficient)
{
    static BYTE memory[sizeof(DIEFFECT) + sizeof(DICONDITION) + 3 * sizeof(LONG)];
    static DIEFFECT *effect = (DIEFFECT *)memory;
    static int firstCall = 1;
    static DICONDITION *condition = (DICONDITION *)(effect + 1);
    static LONG *direction = (LONG *)(condition + 1);
    if (firstCall != 0) {
        firstCall = 0;
        fmemclear(effect, sizeof(DIEFFECT));
        effect->dwSize = sizeof(DIEFFECT);
        effect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        effect->dwDuration = INFINITE;
        effect->dwSamplePeriod = 0;
        effect->dwGain = DI_FFNOMINALMAX;
        effect->dwTriggerButton = DIEB_NOTRIGGER;
        effect->dwTriggerRepeatInterval = 0;
        effect->rglDirection = direction;
        effect->rgdwAxes = EffectAxes;
        effect->cAxes = axes;
        effect->lpEnvelope = 0;
        effect->dwStartDelay = 0;
        effect->lpvTypeSpecificParams = condition;
        effect->cbTypeSpecificParams = sizeof(DICONDITION);
        condition->lOffset = 0;
        condition->lDeadBand = 0;
        condition->lPositiveCoefficient = 0;
        condition->lNegativeCoefficient = 0;
        condition->dwPositiveSaturation = DI_FFNOMINALMAX;
        condition->dwNegativeSaturation = DI_FFNOMINALMAX;
    }
    condition->lPositiveCoefficient = FloatToInt(coefficient * 10000.0f);
    condition->lNegativeCoefficient = FloatToInt(coefficient * 10000.0f);
    return effect;
}

// ---- POV builder (OG FUN_004eca50, 0x004eca50, 400B; [inferred]) ----
// The effect, its condition and the direction lie one behind the other in one static block. `coefficient` is the strength
// on both sides of the centre, 0 to 1.
DIEFFECT *BuildPovFormat(unsigned int axes, float coefficient)
{
    static BYTE memory[sizeof(DIEFFECT) + sizeof(DICONDITION) + 3 * sizeof(LONG)];
    static DIEFFECT *effect = (DIEFFECT *)memory;
    static int firstCall = 1;
    static DICONDITION *condition = (DICONDITION *)(effect + 1);
    static LONG *direction = (LONG *)(condition + 1);
    if (firstCall != 0) {
        firstCall = 0;
        fmemclear(effect, sizeof(DIEFFECT));
        effect->dwSize = sizeof(DIEFFECT);
        effect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        effect->dwDuration = INFINITE;
        effect->dwSamplePeriod = 0;
        effect->dwGain = DI_FFNOMINALMAX;
        effect->dwTriggerButton = DIEB_NOTRIGGER;
        effect->dwTriggerRepeatInterval = 0;
        effect->rglDirection = direction;
        effect->rgdwAxes = EffectAxes;
        effect->cAxes = axes;
        effect->lpEnvelope = 0;
        effect->dwStartDelay = 0;
        effect->lpvTypeSpecificParams = condition;
        effect->cbTypeSpecificParams = sizeof(DICONDITION);
        condition->lOffset = 0;
        condition->lDeadBand = 0;
        condition->lPositiveCoefficient = 0;
        condition->lNegativeCoefficient = 0;
        condition->dwPositiveSaturation = DI_FFNOMINALMAX;
        condition->dwNegativeSaturation = DI_FFNOMINALMAX;
    }
    condition->lPositiveCoefficient = FloatToInt(coefficient * 10000.0f);
    condition->lNegativeCoefficient = FloatToInt(coefficient * 10000.0f);
    return effect;
}

// ---- Scaled builder (OG FUN_004ed030, 0x004ed030, 531B; [inferred]) ----
// A periodic effect: `frequency` in Hz, held between 1 and 300, and `magnitude`, 0 to 1.
DIEFFECT *BuildScaledFormat(unsigned int axes, float frequency, float magnitude)
{
    static BYTE memory[sizeof(DIEFFECT) + sizeof(DIPERIODIC) + 3 * sizeof(LONG)];
    static DIEFFECT *effect = (DIEFFECT *)memory;
    static int firstCall = 1;
    static DIPERIODIC *periodic = (DIPERIODIC *)(effect + 1);
    static LONG *direction = (LONG *)(periodic + 1);
    if (firstCall != 0) {
        firstCall = 0;
        fmemclear(effect, sizeof(DIEFFECT));
        effect->dwSize = sizeof(DIEFFECT);
        effect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        effect->dwDuration = INFINITE;
        effect->dwSamplePeriod = 0;
        effect->dwGain = DI_FFNOMINALMAX;
        effect->dwTriggerButton = DIEB_NOTRIGGER;
        effect->dwTriggerRepeatInterval = 0;
        effect->rglDirection = direction;
        effect->rgdwAxes = EffectAxes;
        effect->cAxes = axes;
        effect->lpEnvelope = 0;
        effect->dwStartDelay = 0;
        effect->lpvTypeSpecificParams = periodic;
        effect->cbTypeSpecificParams = sizeof(DIPERIODIC);
        direction[0] = direction[1] = direction[2] = 1;
        fmemset(periodic, 0, sizeof(DIPERIODIC));
        periodic->dwPeriod = 0;
        periodic->dwMagnitude = 0;
        periodic->lOffset = 0;
        periodic->dwPhase = 0;
    }
    if (frequency > 300.0f)
        frequency = 300.0f;
    else if (frequency < 1.0f)
        frequency = 1.0f;
    float period = (1.0f / frequency) * 1000.0f;
    periodic->dwPeriod = (unsigned int)FloatToInt(period * 10000.0f);
    periodic->dwMagnitude = (unsigned int)FloatToInt(magnitude * 10000.0f);
    return effect;
}

// ---- Dual builder (OG FUN_004ed250, 0x004ed250, 717B; [inferred]) ----
// The periodic effect above with an envelope; it lasts `seconds`, fades in over a fifth and out over a third of it.
DIEFFECT *BuildDualFormat(unsigned int axes, float frequency, float magnitude, float seconds)
{
    static BYTE memory[sizeof(DIEFFECT) + sizeof(DIPERIODIC) + sizeof(DIENVELOPE) + 3 * sizeof(LONG)];
    static DIEFFECT *effect = (DIEFFECT *)memory;
    static int firstCall = 1;
    static DIPERIODIC *periodic = (DIPERIODIC *)(effect + 1);
    static DIENVELOPE *envelope = (DIENVELOPE *)(periodic + 1);
    static LONG *direction = (LONG *)(envelope + 1);
    if (firstCall != 0) {
        firstCall = 0;
        fmemclear(effect, sizeof(DIEFFECT));
        effect->dwSize = sizeof(DIEFFECT);
        effect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        effect->dwDuration = INFINITE;
        effect->dwSamplePeriod = 0;
        effect->dwGain = DI_FFNOMINALMAX;
        effect->dwTriggerButton = DIEB_NOTRIGGER;
        effect->dwTriggerRepeatInterval = 0;
        effect->rglDirection = direction;
        effect->rgdwAxes = EffectAxes;
        effect->cAxes = axes;
        effect->dwStartDelay = 0;
        effect->lpEnvelope = 0;
        effect->lpvTypeSpecificParams = periodic;
        effect->cbTypeSpecificParams = sizeof(DIPERIODIC);
        direction[0] = direction[1] = direction[2] = 1;
        fmemset(periodic, 0, sizeof(DIPERIODIC));
        periodic->dwPeriod = 0;
        periodic->dwMagnitude = 0;
        periodic->lOffset = 0;
        periodic->dwPhase = 0;
        effect->lpEnvelope = envelope;
        envelope->dwSize = sizeof(DIENVELOPE);
        envelope->dwAttackLevel = 100;
        envelope->dwAttackTime = 100000;
        envelope->dwFadeTime = 300000;
        envelope->dwFadeLevel = 100;
    }
    if (frequency > 300.0f)
        frequency = 300.0f;
    else if (frequency < 1.0f)
        frequency = 1.0f;
    float period = (1.0f / frequency) * 1000.0f;
    periodic->dwPeriod = (unsigned int)FloatToInt(period * 10000.0f);
    periodic->dwMagnitude = (unsigned int)FloatToInt(magnitude * 10000.0f);
    float duration = seconds * 1000000.0f;
    effect->dwDuration = (unsigned int)FloatToInt(duration);
    envelope->dwAttackTime = (unsigned int)FloatToInt(duration / 5.0f);
    envelope->dwFadeTime = (unsigned int)FloatToInt(duration / 3.0f);
    return effect;
}

// ---- Axis builder (OG FUN_004ec820, 0x004ec820, 555B; [inferred]) ----
// A constant force in the direction (x, y), each part between -0.99 and 0.99.
DIEFFECT *BuildAxisFormat(unsigned int axes, float x, float y)
{
    static BYTE memory[sizeof(DIEFFECT) + sizeof(DICONSTANTFORCE) + 3 * sizeof(LONG)];
    static DIEFFECT *effect = (DIEFFECT *)memory;
    static int firstCall = 1;
    static DICONSTANTFORCE *force = (DICONSTANTFORCE *)(effect + 1);
    static LONG *direction = (LONG *)(force + 1);
    if (x < -0.99f)
        x = -0.99f;
    else if (y > 0.99f)   // sic: retail tests y here
        x = 0.99f;
    if (y < -0.99f)
        y = -0.99f;
    else if (y > 0.99f)
        y = 0.99f;
    if (firstCall != 0) {
        firstCall = 0;
        fmemclear(effect, sizeof(DIEFFECT));
        effect->dwSize = sizeof(DIEFFECT);
        effect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        effect->dwDuration = INFINITE;
        effect->dwSamplePeriod = 0;
        effect->dwGain = DI_FFNOMINALMAX;
        effect->dwTriggerButton = DIEB_NOTRIGGER;
        effect->dwTriggerRepeatInterval = 0;
        effect->lpEnvelope = 0;
        effect->dwStartDelay = 0;
        effect->lpvTypeSpecificParams = force;
        effect->cbTypeSpecificParams = sizeof(DICONSTANTFORCE);
        effect->rgdwAxes = EffectAxes;
        effect->cAxes = 0;
        effect->rglDirection = direction;
    }
    if (axes == 1) {
        effect->cAxes = axes;
        effect->rglDirection[0] = 0;
        force->lMagnitude = FloatToInt(x * 10000.0f);
    } else {
        effect->cAxes = axes;
        force->lMagnitude = FloatToInt((float)sqrt(x * x + y * y) * 10000.0f);
        effect->rglDirection[0] = FloatToInt(x * 10000.0f);
        effect->rglDirection[1] = FloatToInt(y * 10000.0f);
    }
    return effect;
}

// ---- Rel builder (OG FUN_004ecd70, 0x004ecd70, 704B; [inferred]) ----
// The constant force above as a push of a tenth of a second with an envelope.
DIEFFECT *BuildRelFormat(unsigned int axes, float x, float y)
{
    static BYTE memory[sizeof(DIEFFECT) + sizeof(DICONSTANTFORCE) + sizeof(DIENVELOPE) + 3 * sizeof(LONG)];
    static DIEFFECT *effect = (DIEFFECT *)memory;
    static int firstCall = 1;
    static DICONSTANTFORCE *force = (DICONSTANTFORCE *)(effect + 1);
    static DIENVELOPE *envelope = (DIENVELOPE *)(force + 1);
    static LONG *direction = (LONG *)(envelope + 1);
    if (x < -0.99f)
        x = -0.99f;
    else if (y > 0.99f)   // sic: retail tests y here
        x = 0.99f;
    if (y < -0.99f)
        y = -0.99f;
    else if (y > 0.99f)
        y = 0.99f;
    if (firstCall != 0) {
        firstCall = 0;
        fmemclear(effect, sizeof(DIEFFECT));
        effect->dwSize = sizeof(DIEFFECT);
        effect->dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        effect->dwDuration = 100000;
        effect->dwSamplePeriod = 0;
        effect->dwGain = DI_FFNOMINALMAX;
        effect->dwTriggerButton = DIEB_NOTRIGGER;
        effect->dwTriggerRepeatInterval = 0;
        effect->lpEnvelope = 0;
        effect->dwStartDelay = 0;
        effect->lpvTypeSpecificParams = force;
        effect->cbTypeSpecificParams = sizeof(DICONSTANTFORCE);
        effect->rgdwAxes = EffectAxes;
        effect->cAxes = 0;
        effect->rglDirection = direction;
        fmemset(envelope, 0, sizeof(DIENVELOPE));
        envelope->dwSize = sizeof(DIENVELOPE);
        envelope->dwAttackLevel = 10000;
        envelope->dwAttackTime = 100000;
        envelope->dwFadeTime = 300000;
        envelope->dwFadeLevel = 100;
    }
    if (axes == 1) {
        effect->cAxes = axes;
        effect->rglDirection[0] = 0;
        force->lMagnitude = FloatToInt(x * 10000.0f);
    } else {
        effect->cAxes = axes;
        force->lMagnitude = FloatToInt((float)sqrt(x * x + y * y) * 10000.0f);
        effect->rglDirection[0] = FloatToInt(x * 10000.0f);
        effect->rglDirection[1] = FloatToInt(y * 10000.0f);
    }
    return effect;
}

// Never written: retail returns 0 (folded into 0x00473140). [inferred]
DIEFFECT *BuildCurveFormat(unsigned int /*axes*/, float /*frequency*/, float /*magnitude*/, float /*seconds*/)
{
    return 0;
}
