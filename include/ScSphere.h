#ifndef LR2_SCSPHERE_H
#define LR2_SCSPHERE_H
#include "LayoutCheck.h"

// scSphere -- {Vector centre @+0x00; float radius @+0x0c}, 0x14 bytes. Oracle-attested as a TYPE (LR2.MAP:
// scOBox::GetBoundingSphere(scSphere&) const, scTerrain::Intersect(const scSphere&), scMesh::Intersect(
// scSphere&,scColl&)). Radius @+0x0c is read by scTerrain::Intersect(const scSphere&) 0x004fae47 and written
// by scOBox::GetBoundingSphere 0x005069e0.
//
// TODO(spine): src/collision/ScOBBox.cpp still carries an identical TU-local definition (it does not include
// this header). Collapse it onto this header when that TU is next touched; same layout, no codegen change.
#include "Maths.h"   // Vector
struct scPhysics;

// SIZE 0x14, not 0x10 (open item scsphere-size, resolved 2026-12-05): PS2 scShape::Allocate 0x261ce0 builds
// scSphere[] with __construct_new_array(..., scSphere::scSphere() 0x261f50, 0, 0x14, n) and the PC Allocate
// 0x004f9490 allocates n*0x14; PC cCollisionObject::UpdateBox 0x004d8300 indexes the array at 0x14.
// The triangle sphere overload and FindCollisionDepth use +0x10 as squared radius on both platforms.
struct scSphere {
    Vector centre;   // +0x00
    float  radius;   // +0x0c
    float  radiusSquared; // +0x10 [inferred]

    // Header inlines. The empty default ctor leaves scShape::Allocate's array loop without a body (0x004f94bf); the
    // other one, signature [inferred], is expanded in the cCollisionObject ctor 0x004d7eb0.
    scSphere() {}
    scSphere(const scSphere &other) : centre(other.centre), radius(other.radius), radiusSquared(other.radiusSquared) {}
    scSphere &operator=(const scSphere &other); // inline, body in ScSphereCopy.h [inferred]
    scSphere(const Vector &middle, float size) : centre(middle), radius(size), radiusSquared(size * size) {}

    int Intersect(scSphere &other);  // PC 0x00509600, PAL 0x0022a350
    void Transform(scPhysics *physics); // PC 0x00509a40, PAL 0x0022a870
    int RayIntersect(const Vector &origin, const Vector &direction, struct cCollisionInfo &contact); // 0x00509760
    float FindCollisionDepth(const Vector &point, const Vector &normal) const; // PC 0x00509920, PAL 0x0022a750
};
LR2_CHECK(sizeof(scSphere) == 0x14);

#endif // LR2_SCSPHERE_H
