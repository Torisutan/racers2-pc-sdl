#ifndef LR2_FMEMCLEAR_H
#define LR2_FMEMCLEAR_H

// fmemclear(void*, int) -- the engine's fast zero fill, a header inline beside fmemcpy/fmemset (LR2.MAP:
// fmemclear__FPvi "multidef", first in Renderer.cpp). Header file name [inferred].
//
// PC: inline asm, the fmemset tail with a zero fill word --
//     mov edx,n / mov eax,0 / mov ecx,edx / mov edi,dst / shr ecx,2 / jecxz / rep stosd / mov ecx,edx /
//     and ecx,3 / jz / rep stosb
// (cNetworkManager::CreateSession 0x004b2185 / 0x004b2202, EnumerateSessions 0x004b1ef5), with the destination
// spilled to a frame slot, which no C memset spelling reproduces. Owner-approved 17.12.2026 under the same rules as
// fmemcpy/fmemset (pinned in tools/user_rulings.py).
inline void fmemclear(void *dst, int n)
{
    __asm {
        mov   edx, n
        mov   eax, 0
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
