// Wind.cpp — cEffectWind (ambient wind effect, a plain non-polymorphic sub-effect owned by cEffectsManager
// @+0x5c, new 0x3c). PS2 twin Wind.cpp / cEffectWind (ctor __ct__11cEffectWind @0x2cfce0). Ctor FUN_0047b230.
// See [[effects-manager-family]]. Offsets shared with PS2.

#ifndef WIND_H
#define WIND_H

#include "Maths.h"   // Vector

// cEffectWind — no vtable (created inline by InitialiseObject).
struct cEffectWind {
    // Names [inferred]; Update 0x0047b260 / PS2 0x002cfd20 copies the first vector over the second as three floats and
    // adds a tenth of the third to the first.
    Vector m_wind;      // +0x00  current wind
    Vector m_lastWind;  // +0x0c  the wind one update ago
    Vector m_change;    // +0x18  drawn at random each time m_time runs out
    Vector gust;     // +0x24  [inferred name]: GetGust output vector (PS2 GetGust returns &this->+0x24)
    float gustScale; // +0x30  (5.0f)
    float gustBias;  // +0x34  (0.5f)
    float m_time;    // +0x38  seconds until the next change
    // size 0x3c

    cEffectWind();   // 0x0047b230 (PS2 __ct__11cEffectWind)
    Vector &GetGust(float amount);   // 0x0047b400 (thiscall, ret 4; PS2 GetGust__11cEffectWindFf 0x2cff90)
    void Update();   // 0x0047b260 (thiscall)
    void SetWindSwirl(float swirl);   // LR2.MAP SetWindSwirl__11cEffectWindFf; unused, return type [inferred]
};

#endif // WIND_H
