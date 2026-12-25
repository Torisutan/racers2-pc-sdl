// FPU control.cpp -- precision and state of the FPU.
//
// The physics must round every step to float. SSE, 64-bit code and other processors do that by themselves. 32-bit x86 code still
// uses the x87 unit for some functions that return a float, whatever the compiler's options, and that unit rounds later. There
// it is set to 24 bits, as the original set it. Code that needs doubles then (FpuPow) switches it back for itself.
#include "FPUControl.h"

#if defined(_MSC_VER) && defined(_M_IX86)
#include <float.h>
static unsigned int SetPrecision(unsigned int precision)
{
    unsigned int before, now;
    __control87_2(0, 0, &before, 0);
    __control87_2(precision, _MCW_PC, &now, 0);
    return before & _MCW_PC;
}
#elif defined(__GNUC__) && defined(__i386__)
enum { _PC_24 = 0, _PC_53 = 0x200 };
static unsigned int SetPrecision(unsigned int precision)
{
    unsigned short word;
    __asm__ __volatile__("fnstcw %0" : "=m"(word));
    unsigned int before = word & 0x300;
    word = (unsigned short)((word & ~0x300) | precision);
    __asm__ __volatile__("fldcw %0" : : "m"(word));
    return before;
}
#else
enum { _PC_24, _PC_53 };
static unsigned int SetPrecision(unsigned int) { return 0; }
#endif

static unsigned int sSaved = _PC_53;

// (OG 0x004e7b10)
void FPUSetLowPrecisionMode()
{
    SetPrecision(_PC_24);
}

// OG 0x004e7b30
void FPUSaveState()
{
    sSaved = SetPrecision(_PC_24);
}

// OG 0x004e7b40
void FPURestoreState()
{
    SetPrecision(sSaved);
}

cDoublePrecision::cDoublePrecision() : m_before(SetPrecision(_PC_53)) {}
cDoublePrecision::~cDoublePrecision() { SetPrecision(m_before); }
