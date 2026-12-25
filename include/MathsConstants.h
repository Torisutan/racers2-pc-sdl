#ifndef LR2_MATHSCONSTANTS_H
#define LR2_MATHSCONSTANTS_H

// Angle constant shared by most compilands. Each file that includes this has its own copy, worked out
// in its start-up code. Header and constant names [inferred].
#include "Maths.h"   // PI

// [inferred] name in ATD's style: plain-named file-local header constants (LR2.MAP NoName / MF_IntoRunTime,
// 67x "(object,local)") and ALL-CAPS constants (PI, SLIZER_PARTICLE_COLOUR). NOT gTwoPi: that is the one real
// global at 0x006e4e7c (scPartitioner.cpp), and sharing its name bound all 31 copies to it in reloc_target_check.
// Spelling [inferred] from retail's .bss, which SP5 sorts by a hash of the names (1024 buckets): the copies stand between names of
// buckets 685 (pRayPos) and 693 (FF_SOUND_INIT). TWOPI is 687; the earlier TWO_PI is 901 and cannot be right.
const float TWOPI = PI + PI;

// Speed conversion from metres a second. 210 retail files keep this pair right behind their own PI. Names [inferred].
const float MPS_TO_MPH = 60.0f * 60.0f / 1609.0f;
const float MPS_TO_KPH = 60.0f * 60.0f / 1000.0f;

// Exchange two floats through their bits: the three xors in 0x004f8470 and in each axis of 0x0050ad60. A macro of three statements: as an
// inline function or as one expression RayTriangleIntersect 0x004f8470 gets too small an inline budget [inferred, inlining evidence only].
#define SwapFloats(a, b) { *(int *)&(a) ^= *(int *)&(b); *(int *)&(b) ^= *(int *)&(a); *(int *)&(a) ^= *(int *)&(b); }

#endif
