#ifndef LR2_FPUCONTROL_H
#define LR2_FPUCONTROL_H

// FPU control.cpp -- precision and state of the x87 unit. The three names are PS2 symbols of that compiland.

void FPUSetLowPrecisionMode();   // 0x004e7b10
void FPUSaveState();             // 0x004e7b30
void FPURestoreState();          // 0x004e7b40

#endif // LR2_FPUCONTROL_H
