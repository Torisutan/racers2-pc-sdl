// CinematicSpline.cpp — cCinematicSpline (PS2 oracle owner "CinematicSpline.cpp",
// SLES_504.43). Thin wrapper around a cSpline used by cCinematicOperator path shots.
// PC .obj sits in the tail of the 0x45cxxx-0x45dxxx Cinematic cluster (DISTINCT .obj
// from CinematicOperator.cpp — routed by address, per one-obj-one-src).
//
// Struct: spline (cSpline*) @+0x0; the spline caches its total arc length @+0x68.

#include "CinematicSpline.h"   // canonical layout (this TU is its LR2.MAP owner)
#include "Spline.h"            // cSpline : cObject (m_length @+0x68), shared since 03.12.2026
#include "MathsConstants.h"
#include "MobilePhysics.h"     // cAtomPhysics::GetRotationMat / GetPosition (SetLastCPPosition)

// PS2 0x27bbf0 / PC 0x45dc60 (6B). Cached total arc length of the underlying spline.
float cCinematicSpline::GetLength()
{
    return spline->m_length;
}

// PC 0x0045dc40, PAL 0x0027bbe0. Rebuild the length cache when attaching the spline.
void cCinematicSpline::SetSpline(cSpline *s)
{
    spline = s;
    s->CalculateSplineLength();
}
// cCinematicSpline::GetPoint(float)  (OG 0x0045db10, PS2 0x0027ba40) -- the point at fraction t of the spline's
// length (re-placing the last control point first when a body is followed).
Vector *cCinematicSpline::GetPoint(float t)
{
    if (m_flag)
        SetLastCPPosition();
    int section;
    spline->GetPointAtDistance(m_point, spline->GetLength() * t, section);
    return &m_point;
}

// PC 0x0045dc70, PAL 0x0027bc00 (a bare tail-jump into the spline's own method).
void cCinematicSpline::GetPointAtDistance(Vector &out, float distance, int &section)
{
    spline->GetPointAtDistance(out, distance, section);
}

// The third column of a rotation: the way it faces. [inferred]
static inline Vector GetFront(const Matrix &rotation)
{
    return Vector(rotation.m[2], rotation.m[5], rotation.m[8]);
}

// Seven units behind something that faces `front`, and two above. [inferred]
static inline Vector GetPlaceBehind(const Vector &front)
{
    return Vector(-front.x * 7.0f, 2.0f - front.y * 7.0f, -front.z * 7.0f);
}

// cCinematicSpline::SetLastCPPosition()  (OG 0x0045db50, 0xed bytes; PS2 0x0027baa0) -- put the spline's last
// control point 7 units behind the followed body and 2 above it, then re-measure the last curve and the spline.
void cCinematicSpline::SetLastCPPosition()
{
    int numSections = spline->m_numSections;
    Matrix rotation = *m_follow->GetRotationMat();
    Vector position = *m_follow->GetPosition();
    position.y += 2.0f;
    Vector front = GetFront(rotation);
    position += GetPlaceBehind(front);
    cSpline *path = spline;
    int last = numSections - 1;
    path->m_sections[last].a = position;
    path->CalculateCurveLength(last - 1, 1.0f, 0.0f, 1);
    path->ReCalculateSplineLength();
}
