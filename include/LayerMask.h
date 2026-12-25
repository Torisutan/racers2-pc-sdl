#ifndef LR2_LAYERMASK_H
#define LR2_LAYERMASK_H

// cLayerMask — a 256-bit collision-layer bitset (0x20 bytes = 8 dwords). PS2 oracle: IsLayerOn/FlipLayer
// owned by Object Control.cpp (the cObject god-object TU); a (unsigned char) ctor lives in cReverbArea.cpp.
// SPINE HEADER: was defined 2x — the declared-only view in LoadWorld.h and the owning definition in
// src/object/ObjectControl.cpp. Unified here. IsLayerOn returns bool (the owner's reconstructed
// signature; LoadWorld used int, invisible to the byte-match and int-compatible at call sites).
struct cLayerMask {
    unsigned int bits[8];                     // +0x00  dword bitset: index (n>>5), bit (n&0x1f); size 0x20
    // All layers off: PS2 0x002ca2e4 expands this loop for each mask of cLayerManager, PC 0x004e6568 as one rep stosd.
    cLayerMask() { for (int i = 0; i < 8; i++) bits[i] = 0; }
    // PS2 __ct__10cLayerMaskFUc 0x3576c0. The mask with layer n on; 0xfc switches every layer on. A header inline: the
    // copy 0x0043d260 stands behind its one caller 0x0043cf40, cCheckPoint's constructor 0x004bba9d and the AI
    // system expand it.
    cLayerMask(unsigned char n)
    {
        unsigned int fill = 0;
        if ((char)n == -4)
            fill = 0xffffffff;
        unsigned int *p = bits;
        int i = 8;
        do {
            *p = fill;
            p++;
        } while (--i != 0);
        if ((char)n != -4)
            FlipLayer(n);
    }
    int  IsLayerOn(unsigned char n) const;    // 0x004a3a20 (PS2 0x217210) -- returns BOOL(int): callers compare
                                              // the full eax (e.g. ShutdownGameObjects `cmp eax,[f20]`), so a
                                              // `bool` return (al-only, `and eax,0xff`/`test al,al`) mis-codegens them.
    void FlipLayer(unsigned char n);          // 0x004a3a60 (PS2 0x217260)
};

#endif // LR2_LAYERMASK_H
