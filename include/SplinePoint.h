#ifndef LR2_SPLINEPOINT_H
#define LR2_SPLINEPOINT_H
#include "LayoutCheck.h"

// Start position of spline points and AI quad corners. Header name [inferred].
#include "Maths.h"   // Vector

// Where a new spline point or AI quad corner starts. Name [inferred]; both cSpline::cSpline 0x004d0c80 and
// cAIQuad::cAIQuad 0x004b57f0 fill their arrays from it.
extern Vector DefaultSplinePoint;   // 0x006e4e20  (0, 0, 7)
extern Vector DefaultSplineNormal;  // 0x006e4e58  (0, 1, 0) cSpline::cSpline fills the second vector from it. [inferred]
extern Quaternion DefaultOrientation;   // 0x0067b700

// One spline section (stride 0x20, the cSpline::m_sections array). MakeModel reads the two Vectors;
// ReCalculateSplineLength sums the cached per-section length at +0x18.
struct cSplSection {
    Vector       a;                // +0x00
    Vector       b;                // +0x0c
    float        m_length;         // +0x18  cached section arc length (ReCalculateSplineLength sums it)
    unsigned int m_straight : 1;   // +0x1c  the section is a straight line (GetPoint lerps a->next a) [inferred]
    unsigned int m_unused   : 31;

    // cSpline::cSpline (0x004d0cef) runs it on every section, the start-up code 0x004f49a0 on the default one.
    cSplSection() : a(DefaultSplinePoint), b(DefaultSplineNormal) { m_straight = 0; m_unused = 0; }
};
LR2_CHECK(sizeof(cSplSection) == 0x20);
extern cSplSection DefaultSplineSection;   // 0x006e4e30 [inferred]

// A Vector that starts at the default point. Name [inferred].
struct sSplinePoint : Vector {
    sSplinePoint() : Vector(DefaultSplinePoint) {}
};

#endif // LR2_SPLINEPOINT_H
