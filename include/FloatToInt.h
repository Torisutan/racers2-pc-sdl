#ifndef LR2_FLOATTOINT_H
#define LR2_FLOATTOINT_H

// FloatToInt(float) -- the engine's round-to-nearest float->int, a header inline (LR2.MAP: FloatToInt__Ff
// "multidef", .mwcats copies in Snow, Lego Racer, Weapon Nemesis, Explosion Effects, Sunshine, Terrain
// Generic, Weapon Bloodhound, Weapon Oilslick, Bonus Vortex, Weapon Icespikes). Header file name [inferred].
//
// PS2 (out-of-line copy 0x0026cbc0, Snow.cpp): add +-0.49999 by sign, then truncate.
// PC: a bare `fld / fistp` under the default (round-to-nearest) FPU mode -- the inlined OG sites show
// `fstp tmp / fld tmp / fistp int / mov reg,int`, which no compiler switch reproduces (/QIfist emits a
// fistp QWORD). User-approved 06.12.2026 as the one attested inline-asm exception (journal floattoint-asm-helper).
inline int FloatToInt(float f)
{
    int i;
    __asm {
        fld   f
        fistp i
    }
    return i;
}

#endif
