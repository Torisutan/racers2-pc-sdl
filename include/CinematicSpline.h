#ifndef LR2_CINEMATICSPLINE_H
#define LR2_CINEMATICSPLINE_H

// CinematicSpline.cpp — cCinematicSpline (PS2 oracle owner "CinematicSpline.cpp"). Thin wrapper around a
// cSpline used by cCinematicOperator path shots and owned by cCinematicCamera (@camera+0x7c).
// PROMOTED to a header 2026-07-29: cCinematicCamera::SetSpline 0x0045b580 allocates and constructs one, so
// a second consumer needs the complete type. Layout is the owner's (src/camera/CinematicSpline.cpp).
//
// Struct: the underlying cSpline* @+0x0 (which caches its total arc length @+0x68); the only field the
// constructor touches is @+0x10; the OG allocates 0x30 bytes.

#include "Maths.h"   // Vector (the m_point member)

struct cSpline;   // opaque; only ever passed through

struct cCinematicSpline {
    cSpline *spline;     // +0x00  (complete type: include/Spline.h; m_length @+0x68)
    Vector   m_point;    // +0x04  the point GetPoint fills and returns [inferred name]
    int   m_flag;        // +0x10 -- zeroed by the ctor
    char  pad_14[0xc];
    // +0x20: the body the last control point follows (SetLastCPPosition reads its rotation (slot 6) and
    // position (slot 5); PS2 dispatches through its cAtomPhysics vptr at +0x58). Name [inferred].
    struct cAtomPhysics *m_follow;   // +0x20
    char  pad_24[0xc];   // pad to the OG's 0x30 allocation size

    cCinematicSpline() { m_flag = 0; }

    float GetLength();            // 0x0045dc60 (PS2 0x0027bbf0)
    void  SetSpline(cSpline *s);  // 0x0045dc40 (PS2 SetSpline__16cCinematicSplineFP7cSpline) declared-only
    // Both ORACLE-ATTESTED (LR2.MAP CinematicSpline.cpp); GetPoint returns the point's address
    // in eax (its caller dereferences it). GetPointAtDistance fills `out` and drops the callee's float.
    Vector *GetPoint(float t);                                            // 0x0045db10 (PS2 0x0027ba40)
    void GetPointAtDistance(struct Vector &out, float d, int &seg);  // 0x0045dc70 (PS2 0x0027bc00)
    void SetLastCPPosition();     // 0x0045db50 (PS2 0x0027baa0)
};

#endif // LR2_CINEMATICSPLINE_H
