#ifndef LR2_ACTIVELIGHTS_H
#define LR2_ACTIVELIGHTS_H
#include "LayoutCheck.h"

#include "Maths.h"

// PAL/MAP SetupLights(const Vector*,float,int,cActiveLights&) names the type.
// PC 0x4bf150 tests the first word for -1, then reads/writes three floats.
// RenderDirectly supplies the embedded block at cRenderObject +0xd4.
struct cActiveLights {
    unsigned int mask; // enabled-light bits; -1 requests recalculation [inferred]
    Vector direction; // accumulated and normalised lighting direction [inferred]

    // 0x0043b880: this constructor out of line, laid out after its caller cGoldenBrick::InitialiseObject 0x0043b550.
    cActiveLights() : mask(0xffffffff), direction(0.0f, 0.0f, 0.0f) {}
    // [inferred] cRenderObject's constructor 0x004c8e90 stores all four words before its vtable, so they are initialisers.
    cActiveLights(unsigned int lights) : mask(lights), direction(0.0f, 0.0f, 0.0f) {}
};

LR2_CHECK(sizeof(cActiveLights) == 0x10);

#endif
