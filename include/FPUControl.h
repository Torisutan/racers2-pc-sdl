#ifndef LR2_FPUCONTROL_H
#define LR2_FPUCONTROL_H

// FPU control.cpp -- precision and state of the x87 unit. The three names are PS2 symbols of that compiland.

void FPUSetLowPrecisionMode();   // 0x004e7b10
void FPUSaveState();             // 0x004e7b30
void FPURestoreState();          // 0x004e7b40

// While it exists, doubles are doubles, also on 32-bit x86. Not in the original.
struct cDoublePrecision {
    cDoublePrecision();
    ~cDoublePrecision();
    unsigned int m_before;
};

#endif // LR2_FPUCONTROL_H
