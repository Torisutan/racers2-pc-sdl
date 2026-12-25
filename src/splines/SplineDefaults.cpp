// The start values of spline points (file name [inferred]). Its .obj is 0x004f4910..0x004f49ff and holds start-up code
// only: Network.cpp ends before it, and MultimediaTimer.cpp's own start-up code begins at 0x004f4a00.
#include "SplinePoint.h"
#include "MathsConstants.h"

Vector DefaultSplinePoint(0.0f, 0.0f, 7.0f);    // 0x006e4e20
Vector DefaultSplineNormal(0.0f, 1.0f, 0.0f);   // 0x006e4e58
cSplSection DefaultSplineSection;               // 0x006e4e30
