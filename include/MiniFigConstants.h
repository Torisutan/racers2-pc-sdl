#ifndef LR2_MINIFIGCONSTANTS_H
#define LR2_MINIFIGCONSTANTS_H

// Placeholder object name and animation blend times. LR2.MAP lists NoName, MF_IntoRunTime and
// MF_IntoRunBlend once per including compiland. Header name and the MF_Short names are [inferred].
#include "String24.h"

static String24 NoName("noname");

static float MF_IntoRunTime = 0.5f;
static float MF_IntoRunBlend = 1.0f / MF_IntoRunTime;

const float MF_ShortBlendTime = 0.25f;
const float MF_ShortBlend = 1.0f / MF_ShortBlendTime;

#endif
