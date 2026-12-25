#ifndef LR2_FMEMCPY_H
#define LR2_FMEMCPY_H

// fmemcpy(void*, const void*, int) -- the engine's fast copy, a header inline (LR2.MAP: fmemcpy__FPvPCvi
// "multidef", .mwcats copies in Textures, Splines, scFile Write, AI System, Weapons Manager, Renderer,
// Weapon ThunderBall, Terrain Generic, Water Courses, Shooting Stars, Lightning). Header file name [inferred].
//
// PS2 (inlined, e.g. scChilds::Write 0x00335de0): an alignment-tested word loop, else a byte loop.
// PC: inline asm -- every inlined OG site is
//     mov edx,n / mov edi,dst / mov ecx,edx / mov esi,src / shr ecx,2 / jecxz / rep movsd /
//     mov ecx,edx / and ecx,3 / jz / rep movsb
// with the arguments living in memory (the inlined-__asm frame), which no C memcpy spelling reproduces
// (the intrinsic emits the guard-free expansion). User-approved 07.12.2026 as the second attested inline-asm
// exception after FloatToInt (journal fmemcpy-asm-ruling; pinned in tools/user_rulings.py).
inline void fmemcpy(void *dst, const void *src, int n)
{
    __asm {
        mov   edx, n
        mov   edi, dst
        mov   ecx, edx
        mov   esi, src
        shr   ecx, 2
        jecxz words_done
        rep   movsd
    words_done:
        mov   ecx, edx
        and   ecx, 3
        jz    bytes_done
        rep   movsb
    bytes_done:
    }
}

#endif
