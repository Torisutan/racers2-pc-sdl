#ifndef LR2_CULLINGPLANES_H
#define LR2_CULLINGPLANES_H

#include "Maths.h"   // Vector

// cCullingPlanes::IsSphereInside -- the PS2 calls it out of line, and the PC inlines it at the call sites
// below. Proven byte-for-byte reproducible in tick 15u (cWeaponThunderBall::Render 0x0048fbf0) and reused
// by cSteamPoint::Render 0x004d0890.
//
// **CORRECTED 2026-09-02 (tick 178): the PC does NOT inline it at EVERY call site.** This header used to
// say it did, and that claim was load-bearing -- it is why no row was ever cut for the out-of-line copy.
// There IS one, at **0x004aa730** (0x5d, `ret 8`, thiscall), and cWaterSheet::Render 0x004f8050 calls it.
// The out-of-line body is this exact algorithm: end pointer at `this+0x90` (which is `cam+0x300` once
// `this` is `cam+0x270`), normals at `this+0x00`, positions at `this+0x48`, stride 12, `test ah,0x41`,
// bail on `<=`, return 1 only if every plane passes. That last part is what settles the oracle's two
// same-signature candidates: **returning 1 for NOT-clipped is IsSphereInside, not IsSphereClipped.**
// So BOTH forms exist in the PC image and both are correct: the inline one below for the three TUs that
// inline it, and the real member declared just under it for callers that call it.
//
// LR2.MAP lists IsSphereInside__14cCullingPlanesFPC6Vectorf as `multidef` (.mwcats copies in ten objects), so the dev
// function is a class inline. VC6 only emits the 0x004aa730 copy from a caller that does not expand it, and that is
// cObject::IsVisible, whose body is not finished. Until then the member stays defined in ObjectRendering.cpp and the
// callers that expand it use the free inline below, same body (journal issphereinside-inline).
//
// THE PLANE BLOCK hangs off the current camera and is DERIVED FROM THE LISTING ONLY -- the oracle has no
// `cCullingPlanes` symbol, so this layout is PC evidence, not attestation:
//   NORMALS   at cam+0x270 + i*12
//   POSITIONS at cam+0x270+0x48 + i*12     (two PARALLEL arrays sharing ONE cursor, stride 12)
//   cam+0x300 holds the **END POINTER**, not a count.
//

// The real, out-of-line member (OG 0x004aa730; PS2 IsSphereInside__14cCullingPlanesFPC6Vectorf 0x20d000).
// `this` is the plane block itself, i.e. `cam + 0x270`, so the end pointer the inline form reads at
// cam+0x300 is at this+0x90 here. Defined in src/object/ObjectRendering.cpp, beside its PC caller IsVisible.
// Layout from IsSphereInside: two parallel stride-12 arrays (plane normals @+0, a point on each plane @+0x48,
// six of each), then the end cursor of the live normals @+0x90. Member names repo-local [inferred].
struct cCullingPlanes {
    Vector  m_normal[6];        // +0x00
    Vector  m_point[6];         // +0x48
    Vector *m_normalEnd;        // +0x90  one past the last live plane normal
    int     m_numPlanes;       // +0x94, PAL IsPointInside / PC cObject::IsVisible
    cCullingPlanes() : m_normalEnd(&m_normal[6]), m_numPlanes(6) {}   // [inferred], inlined by cCamera's ctor
    int IsSphereInside(const Vector *pos, float radius);   // 0x004aa730
    int IsSphereClipped(const Vector *pos, float radius);  // PC 0x004a74b0, PAL 0x00209df0
    // [inferred] cCamera::SetCameraActive 0x004ba63f..0x004ba6e9 finishes the stores of one vector before it reads the
    // camera for the next.
    void SetNormal(int i, const Vector &normal) { m_normal[i] = normal; }
    void SetPoint(int i, const Vector &point) { m_point[i] = point; }
    // [inferred], inlined by cCamera::SetCameraActive 0x004ba6f6: take the first planes over from `planes`, turned and
    // moved from the camera's axes into the world's.
    void Transform(const cCullingPlanes &planes, int numPlanes, const Quaternion &quat, const Vector &position)
    {
        m_normalEnd = &m_normal[numPlanes];
        m_numPlanes = numPlanes;
        Matrix axes;
        axes = quat;
        for (int i = 0; i < m_numPlanes; i++) {
            Vector normal = planes.m_normal[i];
            Vector point = planes.m_point[i];
            normal *= axes;
            point *= axes;
            point += position;
            m_normal[i] = normal;
            m_point[i] = point;
        }
    }
    // PAL 0x00218b20, multidef. PC IsVisible inlines the IEEE sign-bit test,
    // including negative zero; the returned mask names the first rejecting plane.
    int IsPointInside(const Vector *pos, int &planeMask) {
        const Vector *normal = m_normal;
        const Vector *point = m_point;
        for (int i = 0; i < m_numPlanes; i++, normal++, point++) {
            union { float value; unsigned int bits; } distance;
            distance.value = (pos->x - point->x) * normal->x;
            distance.value += (pos->y - point->y) * normal->y;
            distance.value += (pos->z - point->z) * normal->z;
            if (distance.bits & 0x80000000u) {
                planeMask = 1 << i;
                return 0;
            }
        }
        planeMask = 0;
        return 1;
    }
};

// Load-bearing: the dot product is THREE statements (as one expression VC6 evaluates it z,y,x), and normals and points
// are walked by two pointers (one cursor over both loses the OG's `lea ecx,[eax+80]`).
inline int IsSphereInside(const cCullingPlanes &planes, const Vector *pos, float radius)
{
    const Vector *normal = planes.m_normal;
    const Vector *point = planes.m_point;
    const Vector *end = planes.m_normalEnd;
    float negR = -radius;
    while (normal < end) {
        float d = (pos->x - point->x) * normal->x;
        d = d + (pos->y - point->y) * normal->y;
        d = d + (pos->z - point->z) * normal->z;
        if (d <= negR)
            return 0;
        normal++;
        point++;
    }
    return 1;
}

#endif // LR2_CULLINGPLANES_H
