#ifndef LR2_DINPUTFORMAT_H
#define LR2_DINPUTFORMAT_H

// The force-feedback effect builders of DInputFormat.cpp. Names [inferred]. Each returns its own static record.
#include <dinput.h>

DIEFFECT *BuildAxisFormat(int axes, float x, float y);                                    // 0x004ec820
DIEFFECT *BuildPovFormat(int axes, float coefficient);                                    // 0x004eca50
DIEFFECT *BuildButtonFormat(int axes, float coefficient);                                 // 0x004ecbe0
DIEFFECT *BuildRelFormat(int axes, float x, float y);                                     // 0x004ecd70
DIEFFECT *BuildScaledFormat(int axes, float frequency, float magnitude);                  // 0x004ed030
DIEFFECT *BuildDualFormat(int axes, float frequency, float magnitude, float seconds);     // 0x004ed250
// Never written: retail returns 0 (folded into 0x00473140 with every other function that does).
DIEFFECT *BuildCurveFormat(int axes, float frequency, float magnitude, float seconds);

#endif // LR2_DINPUTFORMAT_H
