// Waveforms.cpp — cWaveForm and its six shape subclasses. PS2 twin Waveforms.cpp. Backend base.

#include <math.h>   // sin -- VC6 /O2 implies /Oi, so this inlines to the OG bare fsin (precedent
#include "PortableMaths.h"
                    // src/weapons/WeaponStealth.cpp:3)
#include "Waveforms.h"
#include "MathsConstants.h"

extern void *operator new(unsigned int size);   // engine op-new wrapper (OG 0x004a4190)

// cWaveForm::Factory(const sInitWaveForm &)  (OG 0x0047ad80, 0x13c; PS2
// Factory__9cWaveFormFRC13sInitWaveForm 0x35cc60) -- body-confirmed. Allocate the waveform subclass the
// init record selects and hand it back; null when the allocation fails.
//
// PS2 twin shape: one `new <Shape>(init)` per arm. The inline cWaveForm ctor copies init +4..+0x10 by
// mem-initializers and the empty shape ctor installs the vtable; MSVC drops the dead base vptr store, which
// leaves the OG's "copy four dwords, then one vtable store" arm and the in-arm return of the new-expression.
cWaveForm *cWaveForm::Factory(const sInitWaveForm &init)
{
    switch (init.type) {
    case 1:  return new cWaveFormTriangle(init);
    case 2:  return new cWaveFormSquare(init);
    case 3:  return new cWaveFormSaw(init);
    case 4:  return new cWaveFormInvSaw(init);
    case 5:  return new cWaveFormNoise(init);
    default: return new cWaveFormSin(init);
    }
}

// --- PhaseEvaluate bodies (impl-tier1-waveforms-4rows-87b, 2026-10-18) ---------------------------------
// Every body read from the retail image (bytes in the per-row comments). The shape classes are the real
// cWaveForm subclasses in include/Waveforms.h (04.12.2026; were TU-local non-virtual views).

// cWaveFormSin::PhaseEvaluate(float)  (OG 0x0047af30, 0x18 bytes; PS2 0x0035CF80, size 0x4C) --
//   return sin((phase + f14) * 2*PI) * f08 + f04;
// OG instruction order measured this run: FLD [ESP+4] / FADD [ECX+0x14] / FMUL [0x00572734] / FSIN /
// FMUL [ECX+8] / FADD [ECX+4] / RET 4. The operand of FMUL is the start-up computed TWOPI
// (MathsConstants.h), not a literal. fsin comes from the VC6 /Oi intrinsic of sin() (proven byte-DONE:
// src/weapons/WeaponStealth.cpp:23, src/bonusgame/BonusGamePickups.cpp:359/405). Argument shape is
// (t + f14) * twoPi -- writing it as f14 + t * twoPi changes the FLD/FADD order and diverges first.
float cWaveFormSin::PhaseEvaluate(float phase)
{
    return (float)Sin((phase + f14) * TWOPI) * f08 + f04;
}

// cWaveFormSaw::PhaseEvaluate(float)  (OG 0x0047b0d0, 0x18 bytes; PS2 0x0035D380, size 0x34) --
//   return (((phase + f14) * 2.0f) - 1.0f) * f08 + f04;
// OG measured: FLD [ESP+4] / FADD [ECX+0x14] / FADD ST,ST / FSUB [0x0052f2d0] / FMUL [ECX+8] /
// FADD [ECX+4] / RET 4. FADD ST,ST is VC6 folding * 2.0f (documented in
// src/bonusgame/BonusGamePickups.cpp). FSUB computes ST(0)-mem, so the 1.0f (shared pool scalar
// g_one52f2d0, include/PoolConstants.h:37) sits on the RIGHT: x*2 - 1.
float cWaveFormSaw::PhaseEvaluate(float phase)
{
    return ((phase + f14) * 2.0f - 1.0f) * f08 + f04;
}

// cWaveFormInvSaw::PhaseEvaluate(float)  (OG 0x0047b130, 0x18 bytes; PS2 0x0035D480, size 0x34) --
//   return (1.0f - ((phase + f14) * 2.0f)) * f08 + f04;
// Byte-identical to cWaveFormSaw::PhaseEvaluate EXCEPT one instruction: FSUBR [0x0052f2d0] (d82d)
// for FSUB (d825) at +9 (measured this run). FSUBR computes mem-ST(0): the inverted saw is 1 - x*2.
// Put 1.0f on the wrong side in either function and the first divergence is 0x0047b0d9 / 0x0047b139.
float cWaveFormInvSaw::PhaseEvaluate(float phase)
{
    return (1.0f - (phase + f14) * 2.0f) * f08 + f04;
}

// --- Evaluate members, the three remaining shapes, ~cWaveForm (matcher-2 tier-1 batch, 2026-11-27) ------
// Every body below was read off the OG this run (match_function_2 --dump-og over 0x0047aed0..0x0047b210)
// and cross-read against the PS2 twins named per row.
//
// EVALUATE SHAPE (all five Evaluate bodies share the same 13-instruction head):
//   f14 = t * f10 + f0c;                 // advance the phase accumulator
//   f14 -= (float)round(f14 - 0.5f);     // wrap to [0,1): the PS2 twin spells it as +-0.49999 rounding,
//                                        // the PC as a hand-written FLD/FISTP (round-to-nearest) -> floor
//   return <shape>(f14);                 // the PhaseEvaluate body without the +f14 addend
// The PC head is FLD [EBP+8] / FISTP [EBP-4] / FILD [EBP-4] inside an EBP frame: the inlined dev helper
// FloatToInt (include/FloatToInt.h; the PS2 twin's +-0.49999 is the same helper's PS2 body). VC6 parks
// the (f14 - 0.5f) argument in the dead `t` slot ([EBP+8]). 0.5f is the pool scalar g_half52f408.
#include "FloatToInt.h"   // FloatToInt (attested header inline, fld/fistp)

                              // (src/circularthing/CircularThing.cpp:23)




// cWaveForm::~cWaveForm() [scalar deleting destructor]  (OG 0x0047aed0, 0x20; PS2 twin 0x0035C560)
// The virtual destructor is defined in Waveforms.h. Slot 0 of the PC base table and all six shape
// tables points here. The wrapper restores the base table (0x00533174) and deletes on flag bit 0.
// Each PAL shape has its own slot-0 destructor, followed by its Evaluate and PhaseEvaluate slots.

// cWaveFormSin::Evaluate(float)  (OG 0x0047aef0, 0x3c; PS2 0x0035CEB0)
float cWaveFormSin::Evaluate(float t)
{
    f14 = t * f10 + f0c;
    int i = FloatToInt(f14 - 0.5f);
    f14 = f14 - (float)i;
    return (float)Sin(f14 * TWOPI) * f08 + f04;
}

// cWaveFormSaw::Evaluate(float)  (OG 0x0047b090, 0x3c; PS2 0x0035D2C0) -- tail = Saw::PhaseEvaluate shape.
float cWaveFormSaw::Evaluate(float t)
{
    f14 = t * f10 + f0c;
    int i = FloatToInt(f14 - 0.5f);
    f14 = f14 - (float)i;
    return (f14 * 2.0f - 1.0f) * f08 + f04;
}

// cWaveFormInvSaw::Evaluate(float)  (OG 0x0047b0f0, 0x3c; PS2 0x0035D3C0) -- FSUBR: 1 - 2x.
float cWaveFormInvSaw::Evaluate(float t)
{
    f14 = t * f10 + f0c;
    int i = FloatToInt(f14 - 0.5f);
    f14 = f14 - (float)i;
    return (1.0f - f14 * 2.0f) * f08 + f04;
}

// cWaveFormTriangle::Evaluate(float)  (OG 0x0047af50, 0x5b; PS2 0x0035CFD0) -- tail = Triangle::PhaseEvaluate shape.
float cWaveFormTriangle::Evaluate(float t)
{
    f14 = t * f10 + f0c;
    int i = FloatToInt(f14 - 0.5f);
    f14 = f14 - (float)i;
    if (f14 < 0.5)
        return (f14 * 2.0f - 1.0f) * f08 + f04;
    return (1.0f - f14 * 2.0f) * f08 + f04;
}

// cWaveFormTriangle::PhaseEvaluate(float)  (OG 0x0047afb0, 0x34; PS2 0x0035D0F0)
// Compared against a DOUBLE 0.5 (fcom qword [0x00533180] = 0x3fe0000000000000, read this run) before the
// doubling: below the midpoint 2x-1 (FSUB), else 1-2x (FSUBR).
float cWaveFormTriangle::PhaseEvaluate(float phase)
{
    float x = phase + f14;
    if (x < 0.5)
        return (x * 2.0f - 1.0f) * f08 + f04;
    return (1.0f - x * 2.0f) * f08 + f04;
}

// cWaveFormSquare::PhaseEvaluate(float)  (OG 0x0047b050, 0x32; PS2 0x0035D270)
// fcomp float 0.5f (0x0052f408); low half -1.0f (0x0052f2d4), high half 1.0f (0x0052f2d0).
float cWaveFormSquare::PhaseEvaluate(float phase)
{
    return (phase + f14 < 0.5f ? -1.0f : 1.0f) * f08 + f04;
}

// cWaveFormSquare::Evaluate(float)  (OG 0x0047aff0, 0x59; PS2 0x0035D1A0)
float cWaveFormSquare::Evaluate(float t)
{
    f14 = t * f10 + f0c;
    int i = FloatToInt(f14 - 0.5f);
    f14 = f14 - (float)i;
    return (f14 < 0.5f ? -1.0f : 1.0f) * f08 + f04;
}

#include "Random.h"   // cRandomWrapper

// cWaveFormNoise::Evaluate(float)  (OG 0x0047b150, 0x6c; PS2 0x0035D4C0) -- the sine times a random [0,1).
float cWaveFormNoise::Evaluate(float t)
{
    f14 = t * f10 + f0c;
    int i = FloatToInt(f14 - 0.5f);
    f14 = f14 - (float)i;
    float v = (float)Sin(f14 * TWOPI) * f08 + f04;
    return cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * v;
}

// cWaveFormNoise::PhaseEvaluate(float)  (OG 0x0047b1c0, 0x4f; PS2 0x0035D5E0)
// Sine envelope times a uniform draw from the SECOND full RNG stream (cRandomWrapper +0x14), inlined LCG:
// state(+0x10) = state * mult(+0) + inc(+4); bits = (state & mask(+0xc)) | bias(+8) -> float in [1,2).
float cWaveFormNoise::PhaseEvaluate(float phase)
{
    float v = (float)Sin((phase + f14) * TWOPI) * f08 + f04;
    return v * cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
}
