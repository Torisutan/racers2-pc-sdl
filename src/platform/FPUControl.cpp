// FPU control.cpp -- precision and state of the FPU.
//
// The original computed with the x87 unit and set it to round every sum and product to 24 bits. The port computes with
// SSE floats, which are that size by themselves. The x87 mode must stay at its default: parts of the runtime library
// (log2, expm1 on 32-bit Windows) still use that unit and lose their precision in the original's mode. Where the original
// did not round, as in sin and cos, the port's functions say so; tools/mathtest checks them.
#include "FPUControl.h"

// (OG 0x004e7b10)
void FPUSetLowPrecisionMode()
{
}

// OG 0x004e7b30
void FPUSaveState()
{
}

// OG 0x004e7b40
void FPURestoreState()
{
}
