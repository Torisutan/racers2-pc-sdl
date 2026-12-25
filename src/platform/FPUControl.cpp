// FPU control.cpp -- precision and state of the x87 unit (PS2 compiland of the same name, whose functions are empty there).
// PC .obj 0x004e7b10..0x004e7b47, between Object Control.cpp and the message box helpers.
//
// The bodies are inline assembly: VC6 has no C++ form for finit, fstcw and fldcw, and _controlfp is a call.
#include "FPUControl.h"

static unsigned short savedControlWord;   // 0x006843ac [inferred name]

// Resets the FPU and rounds every result to 24 bits. (OG 0x004e7b10)
void FPUSetLowPrecisionMode()
{
    unsigned short controlWord;
    __asm {
        finit
        fstcw controlWord
        mov   ax, controlWord
        and   ax, 0FCFFh
        mov   controlWord, ax
        fldcw controlWord
        fwait
    }
}

// OG 0x004e7b30
void FPUSaveState()
{
    __asm {
        fstcw savedControlWord
    }
}

// OG 0x004e7b40
void FPURestoreState()
{
    __asm {
        fldcw savedControlWord
    }
}
