#ifndef LR2_RANDOM_H
#define LR2_RANDOM_H
#include "LayoutCheck.h"

// Random.cpp — the game's per-stream linear-congruential RNG pool (PS2 oracle: Random.cpp).
// PROMOTED to a header 2026-07-29: cScriptActor::SetNextExpression 0x0047c870 INLINES a draw from the second
// full stream, so a second consumer needs the complete types. Layout is the owner's (src/random/Random.cpp).
//
// Each FULL stream is {multiplier @+0, increment @+4, 1.0f bias @+8, mantissa mask @+0xc, current value @+0x10}
// = 0x14 bytes; the SHORT streams omit the bias/mask pair and are 0xc bytes. Callers do not call a Next()
// method -- they INLINE the LCG: `state = state*mult + inc`, then `(state & mask) | bias` REINTERPRETED as a
// float lands in [1,2), which the caller then rescales.

// THE STREAM TYPES ARE PS2-NAMED (unified 08.12.2026). PS2 Random.cpp lists __ct__11cRandqfloatFv and
// __ct__12cRandqUINT32Fv, and PS2 GetRandomWrapper (0x219d90) builds exactly two 0x14-byte float streams then two
// 0xc-byte integer streams. This tree used to carry THREE names for the float stream (sRandomStream in
// Random.cpp, sRStreamFull here, and cRandqfloat) and an invented sRStreamShort for cRandqUINT32. Member
// names are [inferred] from the LCG role. NOTE: cRandomWrapper::GetRandomWrapper's golden is ALLOWLISTED in
// docs/evidence/_audit/strict_exempt.json (reloc-addend rendering artifact, not a defect).
//
// cRandqfloat -- LR2.MAP `rand__11cRandqfloatFv` / `GetScaledRand__11cRandqfloatFf` (multidef: emitted in
// Snow.cpp, Car AI.cpp, ... ; the PC linker homed rand() in Golden Brick.cpp). rand() returns [1, 2) -- the
// bit-stuffed LCG -- which is why every caller subtracts 1.0 before scaling.
struct cRandqfloat {
    unsigned int m_mult;             // +0x00  1664525
    unsigned int m_inc;              // +0x04  0x3c6ef35f
    union {
        float        m_bias;         // +0x08  1.0f (exponent OR'd onto the mantissa)
        unsigned int m_biasBits;     // same word read as an integer by the LCG
    };
    unsigned int m_mask;             // +0x0c  0x7fffff
    unsigned int m_state;            // +0x10
    cRandqfloat();                   // 0x004b9940 (Random.cpp)
    float rand();                    // 0x0043bcb0
    // LR2.MAP GetScaledRand__11cRandqfloatFf (multidef => inline): PS2 0x26cb60 steps the LCG in place and
    // returns k * ([1,2) - 1).
    float GetScaledRand(float k)
    {
        m_state = m_mult * m_state + m_inc;
        union { unsigned int bits; float value; } r;
        r.bits = (m_mask & m_state) | m_biasBits;
        return k * (r.value - 1.0f);
    }
};
LR2_CHECK(sizeof(cRandqfloat) == 0x14);

// cRandqUINT32 -- the integer stream (PS2 __ct__12cRandqUINT32Fv, Random.cpp): no bias/mask pair.
struct cRandqUINT32 {
    unsigned int m_mult;             // +0x00
    unsigned int m_inc;              // +0x04
    unsigned int m_state;            // +0x08
    cRandqUINT32();                  // 0x004b9980 (Random.cpp)
    // [inferred] name; inlined in cWaterSheet::Drop 0x004f7690.
    unsigned int Rand()
    {
        m_state = m_mult * m_state + m_inc;
        return m_state;
    }
};

struct cRandomWrapper {
    cRandqfloat   a0, a1;   // +0x00, +0x14
    cRandqUINT32  b0, b1;   // +0x28, +0x34
    // +0x40/+0x44: two words past the four streams (the singleton spans 0x00679e48..0x00679e94, cache ptr
    // at +0x4c). Not constructed by GetRandomWrapper; cNetworkControl::LoadingComplete 0x00494a50 (PS2
    // 0x305890) seeds BOTH with the network frame counter. Added 27.11.2026 (trailing, additive).
    unsigned int m_netSeed[2];   // +0x40, +0x44  [inferred name]
    int m_randomEnabled;         // +0x48 [inferred]: UseNemesis tests this before drawing from a0
    // [inferred] A setter: LoadTrack 0x00409964 stores the first seed before it reads the second stream.
    void SetNetSeed(int stream, unsigned int seed) { m_netSeed[stream] = seed; }
    static cRandomWrapper *GetRandomWrapper();   // 0x004b99b0
    // LR2.MAP `GetNonCriticalRandFloat__14cRandomWrapperFv (func,multidef)` (Rain.cpp copy PS2 0x2f3130): a
    // header inline. Steps the SECOND full stream (a1) and returns its bit-stuffed float minus 1.0, i.e. [0,1).
    float GetNonCriticalRandFloat()
    {
        cRandqfloat &r = a1;
        r.m_state = r.m_mult * r.m_state + r.m_inc;
        union { unsigned int u; float f; } b;
        b.u = (r.m_mask & r.m_state) | r.m_biasBits;
        return b.f - 1.0f;
    }
    // [inferred] The draw behind the race's decisions: the FIRST full stream (a0), always 0 while m_randomEnabled is
    // clear. Inlined at both draws of cCarAIObject::ExaminePerception 0x004577b0.
    float GetCriticalRandFloat()
    {
        if (m_randomEnabled == 0)
            return 0.0f;
        cRandqfloat &r = a0;
        r.m_state = r.m_mult * r.m_state + r.m_inc;
        union { unsigned int u; float f; } b;
        b.u = (r.m_mask & r.m_state) | r.m_biasBits;
        return b.f - 1.0f;
    }
    // [inferred] overload: a decision draw between `low` and `high`, always `low` while m_randomEnabled is clear.
    // Inlined in cCarAIObject::UseNemesis 0x004590b0 (the PS2 twin calls cRandqfloat::rand here).
    float GetCriticalRandFloat(float low, float high)
    {
        if (m_randomEnabled == 0)
            return low;
        return low + a0.GetScaledRand(high - low);
    }
    // [inferred] overload: 0 up to `scale`, always 0 while m_randomEnabled is clear; inlined in cWeaponNemesis::UpdateObject
    // 0x004878b0 and cWeaponCorkScrew::UpdatePhysics 0x004857b0.
    float GetCriticalRandFloat(float scale)
    {
        if (m_randomEnabled == 0)
            return 0.0f;
        return a0.GetScaledRand(scale);
    }
    // [inferred] overload: 0 up to `scale`; inlined in cWaterSheet::Drop 0x004f7690.
    float GetNonCriticalRandFloat(float scale) { return a1.GetScaledRand(scale); }
    // [inferred] overload: between `low` and `high`, the twin of GetCriticalRandFloat(low, high); both limits are copied before
    // the draw in cShootingStars::UpdateObject 0x004799bd, and the PS2 calls cRandqfloat::rand there.
    float GetNonCriticalRandFloat(float low, float high) { return low + a1.rand() * (high - low); }
    unsigned int GetNonCriticalRandInt() { return b1.Rand(); }   // [inferred] name
};
LR2_CHECK(sizeof(cRandomWrapper) == 0x4c);


// LR2.MAP gRandom__Fv (func,multidef; the Rain.cpp copy is PS2 0x2f3180, 8 bytes): a header inline.
inline cRandomWrapper *gRandom() { return cRandomWrapper::GetRandomWrapper(); }

#endif // LR2_RANDOM_H
