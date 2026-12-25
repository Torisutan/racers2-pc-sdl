#ifndef LR2_FMEMSET_H
#define LR2_FMEMSET_H

#include <string.h>

// fmemset(void*, int, int) -- the engine's fast fill, a header inline beside fmemcpy (LR2.MAP: fmemset__FPvii
// "multidef"). Header file name [inferred].
//
// PC: inline asm -- the fill byte is spread over a dword, then
//     mov ecx,edx / mov edi,dst / shr ecx,2 / jecxz / rep stosd / mov ecx,edx / and ecx,3 / jz / rep stosb
// with the arguments living in memory, which no C memset spelling reproduces. Owner-approved 15.12.2026 under the
// same rules as fmemcpy (pinned in tools/user_rulings.py).
inline void fmemset(void *dst, int value, size_t n)
{
    memset(dst, value, n);
}

#endif
