#ifndef LR2_DINPUTFORMAT_H
#define LR2_DINPUTFORMAT_H

// The force-feedback effect builders of DInputFormat.cpp. Names [inferred]. Each returns its own static record.
#include <dinput.h>

DIEFFECT *BuildAxisFormat(unsigned int axes, float x, float y);                                    // 0x004ec820
DIEFFECT *BuildPovFormat(unsigned int axes, float coefficient);                                    // 0x004eca50
DIEFFECT *BuildButtonFormat(unsigned int axes, float coefficient);                                 // 0x004ecbe0
DIEFFECT *BuildRelFormat(unsigned int axes, float x, float y);                                     // 0x004ecd70
DIEFFECT *BuildScaledFormat(unsigned int axes, float frequency, float magnitude);                  // 0x004ed030
DIEFFECT *BuildDualFormat(unsigned int axes, float frequency, float magnitude, float seconds);     // 0x004ed250
// Never written: retail returns 0 (folded into 0x00473140 with every other function that does).
DIEFFECT *BuildCurveFormat(unsigned int axes, float frequency, float magnitude, float seconds);

#endif // LR2_DINPUTFORMAT_H
