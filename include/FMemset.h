#ifndef LR2_FMEMSET_H
#define LR2_FMEMSET_H

// fmemset(void*, int, int) -- the engine's fast fill, a header inline beside fmemcpy (LR2.MAP: fmemset__FPvii
// "multidef"). Header file name [inferred].
//
// PC: inline asm -- the fill byte is spread over a dword, then
//     mov ecx,edx / mov edi,dst / shr ecx,2 / jecxz / rep stosd / mov ecx,edx / and ecx,3 / jz / rep stosb
// with the arguments living in memory, which no C memset spelling reproduces. Owner-approved 15.12.2026 under the
// same rules as fmemcpy (pinned in tools/user_rulings.py).
inline void fmemset(void *dst, int value, int n)
{
    __asm {
        mov   edx, n
        mov   ecx, value
        and   ecx, 0xff
        mov   eax, ecx
        shl   ecx, 8
        or    eax, ecx
        shl   ecx, 8
        or    eax, ecx
        shl   ecx, 8
        or    eax, ecx
        mov   ecx, edx
        mov   edi, dst
        shr   ecx, 2
        jecxz dwords_done
        rep   stosd
    dwords_done:
        mov   ecx, edx
        and   ecx, 3
        jz    bytes_done
        rep   stosb
    bytes_done:
    }
}

#endif
