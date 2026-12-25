// Random.cpp — the game's per-stream linear-congruential RNG (PS2 oracle: Random.cpp). PC cluster ~0x004b99xx,
// audited BY ADDRESS. Each stream is {multiplier @+0, increment @+4, 1.0f scale @+8, mantissa mask @+0xc,
// current value @+0x10}. The stream pool is owned by cRandomWrapper (see Secondaries.cpp: the pool view whose
// active stream sits at +0x34); THIS is the per-stream initialiser, distinct from that pool. Backend: base.
//
// No standalone PS2 symbol: on PS2 the per-stream init is INLINED into cRandomWrapper::GetRandomWrapper
// (0x219d90), which builds four streams; the PC build OUTLINES each init block. Struct name [inferred] from the
// LCG constants (Numerical Recipes 1664525 / 0x3c6ef35f). No ps2_addr (inlined twin).

// The stream seeds come from cControlInterface::GetRealTimeInputFrame() (0x004b8570, PS2-attested; defined in
// src/control/ControlGeneric.cpp with its two sibling timing methods) on the singleton @0x0054a330. This TU
// used to reach it through a cast-only `cRandSeedView::Seed` view (renamed onto the real class 2026-12-05).
#include "ControlInterface.h"   // cControlInterface spine (the real type @0x0054a330)
#include "MathsConstants.h"

#include "Random.h"   // cRandqfloat / cRandqUINT32 / cRandomWrapper (this TU is their LR2.MAP owner)
#include "GameControl.h"

// cRandqfloat::cRandqfloat()  (OG 0x004b9940, 0x37 bytes; PS2 __ct__11cRandqfloatFv, Random.cpp -- inlined
// into PS2 GetRandomWrapper 0x219d90) -- multiplier 1664525, increment 0x3c6ef35f, bias 1.0f, mantissa mask
// 0x7fffff, then seed the state from the input frame counter.
cRandqfloat::cRandqfloat()
{
    m_mult  = 0x19660d;
    m_inc   = 0x3c6ef35f;
    m_bias  = 1.0f;
    m_mask  = 0x7fffff;
    m_state = 0;
    m_state = (unsigned int)g_controlInterface->GetRealTimeInputFrame();
}

// cRandqUINT32::cRandqUINT32()  (OG 0x004b9980, 0x29 bytes; PS2 __ct__12cRandqUINT32Fv, Random.cpp) -- the
// integer stream: multiplier + increment, then the seeded state (no bias/mask pair).
cRandqUINT32::cRandqUINT32()
{
    m_mult  = 0x19660d;
    m_inc   = 0x3c6ef35f;
    m_state = 0;
    m_state = (unsigned int)g_controlInterface->GetRealTimeInputFrame();
}

// cRandomWrapper::GetRandomWrapper()  (OG 0x004b99b0, 0x5f bytes; PS2 0x219d90) — the RNG singleton accessor
// referenced across the game. Meyers-singleton with a pointer cache: first call lazily constructs the four-stream
// pool (2 full + 2 short LCG streams) and registers its atexit teardown, then caches and returns the instance.
cRandomWrapper *cRandomWrapper::GetRandomWrapper()
{
    static cRandomWrapper *cached = 0;
    if (cached == 0) {
        static cRandomWrapper instance;
        cached = &instance;
    }
    return cached;
}
