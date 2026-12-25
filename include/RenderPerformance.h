#ifndef LR2_RENDERPERFORMANCE_H
#define LR2_RENDERPERFORMANCE_H
#include "LayoutCheck.h"

// Name from PAL cPS2Renderer::GetPerformanceStats(sGraphicsPerformance&).
// PC 0x4dd240 writes six floats; individual statistic names remain unconfirmed.
struct sGraphicsPerformance {
    float values[6];
};

// PC-only names [inferred]. The counter constructor is 0x4abe90, inline: the renderer's constructor 0x004ab9e0 expands it
// for the first array and hands the copy to the array helper for the others.
struct sRenderCounter {
    unsigned int first;
    unsigned int second;
    sRenderCounter() : first(0), second(0) {}
};

// At renderer+0x245e8. 0x004ab9e0 clears the first pair of counts and leaves the second alone.
struct cPCPerformanceCounters {
    int primitiveCount;
    int frameCount;
    sRenderCounter stateChanges[172];
    sRenderCounter textureChanges[8];
    sRenderCounter finalCounter;
    int previousPrimitiveCount;
    int previousFrameCount;
    sRenderCounter previousStateChanges[172];
    sRenderCounter previousTextureChanges[8];
    sRenderCounter previousFinalCounter;
    cPCPerformanceCounters() : primitiveCount(0), frameCount(0) {}
    ~cPCPerformanceCounters();         // empty: 0x004ab54c calls the folded 0x00479030
    void Read(sGraphicsPerformance &); // 0x4dd240, PC's statistics implementation
};

LR2_CHECK(sizeof(sGraphicsPerformance) == 24);
LR2_CHECK(sizeof(sRenderCounter) == 8);
LR2_CHECK(sizeof(cPCPerformanceCounters) == 0xb60);

#endif
