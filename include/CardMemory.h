#ifndef LR2_CARDMEMORY_H
#define LR2_CARDMEMORY_H

// How the modern renderers speak of memory on the graphics card, whatever reaches it: Vulkan or Metal. Port only.
#include <stdint.h>

// A piece of memory on the graphics card.
struct sCardPart {
    int      block;             // -1 = nothing
    uint64_t offset, size;

    sCardPart() : block(-1), offset(0), size(0) {}
};

// Something written for one picture. The buffer and the address mean something only to who gave them, but are never 0; an address can be counted on from.
struct sCardPlace { uint64_t buffer, offset, address; };

// `count` indices from `first` on, drawn for one object. Laid out as the graphics card reads it
struct sCardCommand { uint32_t count, times, first; int32_t toPoints; uint32_t object; };

#endif // LR2_CARDMEMORY_H
