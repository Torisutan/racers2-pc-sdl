// ScOBBox.cpp — scOBox, the oriented bounding box. PC cluster 0x00505300-0x005071c0, audited BY ADDRESS;
// the cluster's upper boundary is scPartitionerList.cpp at 0x00507310 (scNodePtr::scNodePtr). PS2 oracle:
// LR2.MAP carries scOBox::BuildBoundingBox (0x00350750) and scOBox::GetBoundingSphere(scSphere&) const
// (0x00350450), so this .obj is scOBox.cpp. Backend: base.
//
// LAYOUT — scOBox is 0x3c = { Vector centre @+0x00; float rot[9] @+0x0c; Vector halfExtent @+0x30 }.
// NOT min/max, which is how it first read: BuildBoundingBox accumulates a min/max pair in LOCALS and
// only converts on the way out (centre = (min + max) * 0.5, halfExtent = (max - min) * 0.5), and
// GetBoundingSphere 0x005069e0 copies +0x00 as the sphere centre and stores |+0x30| as its radius.
//
// Cluster inventory (sized via Ghidra end_address, for whoever picks this up next):
//   0x00505300 0x65   scOBox::scOBox()            — value-init dance (two zero Vectors, one rebuilt slot)
//   0x00505370 0x160  }
//   0x005054d0 0x160  }  unidentified
//   0x00505630 0x4b0  }
//   0x00505ae0 0xaa0  }
//   0x00506580 0x170  }
//   0x005066f0 0x2f0  }
//   0x005069e0 0x43   scOBox::GetBoundingSphere(scSphere&) const 
//   0x00506a30 0x159  scOBox::GetPmin() const   <- OBB->AABB extent projection, 9 fabs + 9 mul, x87-heavy
//   0x00506b90 0x159  scOBox::GetPmax() const   <- twin of GetPmin
//   0x00506cf0 0x170  scOBox::FindCollisionDepth(const Vector&,const Vector&) const  [ATTESTED 2026-08-08j]
//   0x00506e60 0x2bf  scOBox::BuildBoundingBox(cCollisionObject**,int,const Vector*,const Vector*)
//   0x00507120 0x42   GetMin  [this file, BANKED]
//   0x00507170 0x42   GetMax  [this file, BANKED]
//   0x005071c0 0x127  scEdge::ComputeDepthAndNormal(scOBox*,cCollisionInfo*)
//
// CLUSTER FULLY RESOLVED 2026-08-08q. All 12 oracle symbols are placed and the arithmetic closes
// exactly: 15 PC functions - 12 oracle symbols = 3 PC-ONLY (0x005054d0, GetMin 0x00507120,
// GetMax 0x00507170). Every placement rests on PC-order == PS2-order plus the
// TERMINATOR ARITY, which is decisive here because the five candidates have five different arg counts:
//   0x005054d0 0x15b  ret 8     PC-ONLY helper [INFERRED -- no oracle name left]
//   0x00505630 0x481  ret 8     Intersect(scSphere&,int)                    PS2 0x0034e6a0 1616
//   0x00505ae0 0xa91  ret 0x10  Overlap(const scOBox&,Vector&,Vector*,float*) const  PS2 0x0034ecf0 2736
//                               ^ 2705 vs 2736 -- the strongest size correspondence in the cluster
//   0x00506580 0x170  ret 0x14  FindMinBoxOverlap(...) -- the ONLY 5-arg symbol  PS2 0x0034f7a0 508
//   0x005066f0 0x2cf  ret 4     Intersect(scOBox&) -- the ONLY 1-arg symbol     PS2 0x0034f9a0 2732
//                               ^ 719 vs 2732 (ratio 0.26): size does NOT corroborate, arity/order do
// ALL SIZES ABOVE ARE end_address-DERIVED, not adjacent-entry deltas.

#include "FloatBits.h"
#include "Maths.h"           // Vector
#include "CollisionSystem.h" // scOBox (scSphere is forward-declared there, defined below)
#include "MathsConstants.h"

#include <math.h>

// scSphere -- the spine type (include/ScSphere.h, 0x14). GetBoundingSphere writes the 3-dword centre and
// the fsqrt radius @+0x0c. (Was a TU-local 0x10 copy until 2026-12-05.)
#include "ScSphere.h"
#include "ScMesh.h"          // scEdge

// 0x005321f8 -- the NEGATIVE companion of g_pt05_52fae0 (== -0.05 at runtime): FindMax brackets each
// axis projection between the two, so the pair forms a symmetric dead-zone. Address-named; nothing in
// the tree or the oracle attests it. TODO name it when a second writer turns up.

// The projection of a direction on an axis. [inferred] helper; the PS2 twins expand it in Intersect(scOBox&) and add x, y, z.
// The named products and the named sum are [inferred] from retail's operand order in FindMin and FindMax.
static inline float Project(const Vector &dir, const Vector &axis)
{
    float dx = dir.x * axis.x;
    float dy = dir.y * axis.y;
    float dz = dir.z * axis.z;
    float distance = dx + dy + dz;
    return distance;
}

// scOBox::FindMin(const Vector&, Vector*) const  (OG 0x00505370, 0x15b; no PS2 body: LR2.MAP lists it as
// unreferenced and MWCC expands it in scOBox::Intersect(scOBox&) 0x0034f9a0) -- the corner of the box furthest
// against `dir`. An axis within 0.05 of square to `dir` contributes nothing, so the answer can be the middle of an
// edge or a face. (Was rowed as FindMax until 2026-12-22; the signs and all call sites say FindMin.)
void scOBox::FindMin(const Vector &dir, Vector *out) const
{
    float p0 = Project(dir, m_axis[0]);
    float p1 = Project(dir, m_axis[1]);
    float p2 = Project(dir, m_axis[2]);
    float s0, s1, s2;
    if (p0 < -0.05f)
        s0 = m_halfExtent.x;
    else if (p0 > 0.05f)
        s0 = -m_halfExtent.x;
    else
        s0 = 0.0f;
    if (p1 < -0.05f)
        s1 = m_halfExtent.y;
    else if (p1 > 0.05f)
        s1 = -m_halfExtent.y;
    else
        s1 = 0.0f;
    if (p2 < -0.05f)
        s2 = m_halfExtent.z;
    else if (p2 > 0.05f)
        s2 = -m_halfExtent.z;
    else
        s2 = 0.0f;
    *out = m_centre;
    out->AddScaled(s0, m_axis[0]);
    out->AddScaled(s1, m_axis[1]);
    out->AddScaled(s2, m_axis[2]);
}

// scOBox::FindMax(const Vector&, Vector*) const  (OG 0x005054d0, 0x15b; PS2 0x0034e490) -- the same along `dir`.
void scOBox::FindMax(const Vector &dir, Vector *out) const
{
    float p0 = Project(dir, m_axis[0]);
    float p1 = Project(dir, m_axis[1]);
    float p2 = Project(dir, m_axis[2]);
    float s0, s1, s2;
    if (p0 < -0.05f)
        s0 = -m_halfExtent.x;
    else if (p0 > 0.05f)
        s0 = m_halfExtent.x;
    else
        s0 = 0.0f;
    if (p1 < -0.05f)
        s1 = -m_halfExtent.y;
    else if (p1 > 0.05f)
        s1 = m_halfExtent.y;
    else
        s1 = 0.0f;
    if (p2 < -0.05f)
        s2 = -m_halfExtent.z;
    else if (p2 > 0.05f)
        s2 = m_halfExtent.z;
    else
        s2 = 0.0f;
    *out = m_centre;
    out->AddScaled(s0, m_axis[0]);
    out->AddScaled(s1, m_axis[1]);
    out->AddScaled(s2, m_axis[2]);
}

// This TU's absolute-value helper. The OG does NOT call fabs(): it type-puns the float and clears bit
// 31 with an integer `and eax,0x7fffffff` through a stack slot. `fabs()` emits the single x87 `fabs`
// instruction and cannot match. Taking the argument BY VALUE is what forces the round trip.
// Same idiom (and the same lesson) as CarFAbs in src/car/LegoCar.cpp, which is byte-matched.
// NOTE the difference from CarFAbs: this one masks into a SEPARATE output, not in place. The OG keeps
// the by-value copy in one slot (`mov [esp],eax`, left dead) and writes the masked bits to a DIFFERENT
// slot via a register (`mov edx,eax` / `and edx,0x7fffffff` / `mov [esp+N],edx` / `fld [esp+N]`).
// An in-place `*(int*)&f &= mask` collapses to `and dword ptr [esp],mask` and is 19 instructions short.
static inline float OBoxFAbs(float f)
{
    int i = FloatBits(f) & 0x7fffffff;
    return BitsToFloat(i);
}

// Keep the contact that was just written, unless the list is full. [inferred]
static inline void AddContact()
{
    scCollisionManager *manager = pCollisionManager;
    if (manager->numContacts < 255)
        manager->numContacts++;
}

// The sign bit of a float. [inferred]
static inline int IsNegative(float f)
{
    return (unsigned int)FloatBits(f) >> 31;
}

// scOBox::Intersect(scSphere&, int)  (OG 0x00505630, 0x481; PS2 0x0034e6a0) -- the contact of a sphere with the box.
// With `reversed` the hit point moves to the other surface and the normal turns round.
// UNPROVEN, instruction order only: the brackets round `radius - depth` and `radius - length` leave no code but set VC6's scheduling (0x005058e9, 0x00505923, 0x005059da).
int scOBox::Intersect(scSphere &sphere, int reversed)
{
    const Vector *axes = m_axis;
    const float *extent = &m_halfExtent.x;
    int outside = 0;   // one bit for each axis on which the centre lies outside the box
    float radius = sphere.radius;
    float distance[3];
    float depth[3];
    Vector offset = sphere.centre;
    offset -= m_centre;
    for (int i = 0; i < 3; i++) {
        float along = offset.z * axes[i].z + offset.x * axes[i].x + offset.y * axes[i].y;
        distance[i] = along;
        float magnitude = OBoxFAbs(along);
        depth[i] = radius + extent[i] - magnitude;
        if (depth[i] < 0.0f)
            return 0;
        outside |= magnitude < extent[i] ? 0 : 1 << i;
    }
    cCollisionInfo &contact = pCollisionManager->contacts[pCollisionManager->numContacts];
    switch (outside) {
    case 0: {
        // The centre is inside: leave through the nearest face.
        float smallest = depth[0];
        outside = 1;
        if (depth[1] < smallest) {
            smallest = depth[1];
            outside = 2;
        }
        if (depth[2] < smallest)
            outside = 4;
    }
        [[fallthrough]];
    case 1:
    case 2:
    case 4: {
        int axis;
        if (outside == 1)
            axis = 0;
        else
            axis = outside == 2 ? 1 : 2;
        const Vector &side = axes[axis];
        float sign = offset.Dot(side) > 0.0f ? -1.0f : 1.0f;
        contact.dist = depth[axis];
        contact.normal = side;
        contact.normal *= sign;
        contact.normalCopy = contact.normal;
        contact.hitPoint = sphere.centre;
        contact.triangleFeature = 0;
        contact.hitPoint.AddScaled(radius - depth[axis], contact.normal);
        if (reversed) {
            contact.hitPoint.AddScaled(contact.dist, contact.normalCopy);
            contact.normal *= -1.0f;
            contact.normalCopy = contact.normal;
        }
        break;
    }
    case 3:
    case 5:
    case 6:
    case 7: {
        // Outside on two or three axes: from the centre to the nearest edge or corner.
        Vector nearest(0.0f, 0.0f, 0.0f);
        if (outside & 1) {
            float step = IsNegative(distance[0]) ? (radius - depth[0]) : -(radius - depth[0]);
            nearest.AddScaled(step, axes[0]);
        }
        if (outside & 2) {
            float step = IsNegative(distance[1]) ? (radius - depth[1]) : -(radius - depth[1]);
            nearest.AddScaled(step, axes[1]);
        }
        if (outside & 4) {
            float step = IsNegative(distance[2]) ? (radius - depth[2]) : -(radius - depth[2]);
            nearest.AddScaled(step, axes[2]);
        }
        float lengthSquared = nearest.GetLengthSquared();
        if (lengthSquared > sphere.radiusSquared)
            return 0;
        float length = (float)sqrt(lengthSquared);
        nearest *= 1.0f / length;
        contact.dist = (radius - length);
        contact.normal = nearest;
        contact.normalCopy = nearest;
        contact.hitPoint = sphere.centre;
        contact.hitPoint.AddScaled(radius - contact.dist, contact.normalCopy);
        contact.triangleFeature = 0;
        if (reversed) {
            contact.hitPoint.AddScaled(contact.dist, contact.normalCopy);
            contact.normal *= -1.0f;
            contact.normalCopy = contact.normal;
        }
        break;
    }
    default:
        return 0;
    }
    AddContact();
    return 1;
}

// scOBox::Overlap(const scOBox&, Vector&, Vector*, float*) const  (OG 0x00505ae0, 0xa91; PS2 0x0034ecf0)
// -- the oriented-box separating-axis test. `offset` gets the centre-to-centre vector; for each of the
// 15 candidate axes (our three, the other box's three, then the nine cross products, other-box axis
// outer) the axis goes to `axes` and the projected overlap (radius sum less the projected distance)
// to `overlaps`. The first negative overlap is a separating axis: stop and report no contact.
// rXY = |our axis X . other axis Y|. Sums, brackets and the six references to the half extents as in the PS2 twin; the edge
// axes are other axis x our axis (0x00505fc8). The nine axis products are DotProduct: with it r00 and r01 get retail's stack
// slots. Not matched: same control flow and calls. Open: the factor order in many products.
int scOBox::Overlap(const scOBox &box, Vector &offset, Vector *axes, float *overlaps) const
{
    offset = box.m_centre;
    offset -= m_centre;
    const Vector *A = m_axis;
    const Vector *B = box.m_axis;
    const float &boxX = box.m_halfExtent.x;
    const float &boxY = box.m_halfExtent.y;
    const float &boxZ = box.m_halfExtent.z;
    const float &extentX = m_halfExtent.x;
    const float &extentY = m_halfExtent.y;
    const float &extentZ = m_halfExtent.z;
    float r00 = OBoxFAbs(B[0].DotProduct(A[0]));
    float r01 = OBoxFAbs(B[1].DotProduct(A[0]));
    float r02 = OBoxFAbs(B[2].DotProduct(A[0]));
    *axes = A[0];
    *overlaps = (boxZ * r02 + boxY * r01 + boxX * r00) + extentX - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    float r10 = OBoxFAbs(B[0].DotProduct(A[1]));
    float r11 = OBoxFAbs(B[1].DotProduct(A[1]));
    float r12 = OBoxFAbs(B[2].DotProduct(A[1]));
    *axes = A[1];
    *overlaps = (boxZ * r12 + boxY * r11 + boxX * r10) + extentY - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    float r20 = OBoxFAbs(B[0].DotProduct(A[2]));
    float r21 = OBoxFAbs(B[1].DotProduct(A[2]));
    float r22 = OBoxFAbs(B[2].DotProduct(A[2]));
    *axes = A[2];
    *overlaps = (boxZ * r22 + boxY * r21 + boxX * r20) + extentZ - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    *axes = B[0];
    *overlaps = extentX * r00 + extentZ * r20 + extentY * r10 + boxX - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    *axes = B[1];
    *overlaps = extentX * r01 + extentZ * r21 + extentY * r11 + boxY - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    *axes = B[2];
    *overlaps = extentX * r02 + extentZ * r22 + extentY * r12 + boxZ - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[0], A[0]);
    *overlaps = (extentY * r20 + extentZ * r10) + (boxY * r02 + boxZ * r01) - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[0], A[1]);
    *overlaps = (extentX * r20 + extentZ * r00) + (boxY * r12 + boxZ * r11) - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[0], A[2]);
    *overlaps = (extentX * r10 + extentY * r00) + (boxY * r22 + boxZ * r21) - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[1], A[0]);
    *overlaps = (extentY * r21 + extentZ * r11) + (boxX * r02 + boxZ * r00) - OBoxFAbs(offset.Dot(*axes));
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[1], A[1]);
    *overlaps = (extentX * r21 + extentZ * r01) + (boxX * r12 + boxZ * r10) - OBoxFAbs(offset.y * axes->y + offset.x * axes->x + offset.z * axes->z);
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[1], A[2]);
    *overlaps = (extentX * r11 + extentY * r01) + (boxX * r22 + boxZ * r20) - OBoxFAbs(offset.y * axes->y + offset.x * axes->x + offset.z * axes->z);
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[2], A[0]);
    *overlaps = (extentY * r22 + extentZ * r12) + (boxX * r01 + boxY * r00) - OBoxFAbs(offset.y * axes->y + offset.x * axes->x + offset.z * axes->z);
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[2], A[1]);
    *overlaps = (extentX * r22 + extentZ * r02) + (boxX * r11 + boxY * r10) - OBoxFAbs(offset.y * axes->y + offset.x * axes->x + offset.z * axes->z);
    if (*overlaps < 0.0f)
        return 0;
    axes++;
    overlaps++;
    axes->CrossProduct(B[2], A[2]);
    *overlaps = (extentX * r12 + extentY * r02) + (boxX * r21 + boxY * r20) - OBoxFAbs(offset.y * axes->y + offset.x * axes->x + offset.z * axes->z);
    if (*overlaps < 0.0f)
        return 0;
    return 1;
}


// scOBox::FindMinBoxOverlap(const scOBox&, Vector&, Vector&, float&, int&) const  (OG 0x00506580, 0x170 bytes; PS2
// 0x0034f7a0) -- the axis of Overlap along which the boxes overlap least, made unit length and pointing against
// `offset`, how deep, and its number. Edge pairs that are nearly parallel give no axis.
int scOBox::FindMinBoxOverlap(const scOBox &box, Vector &offset, Vector &axis, float &depth, int &axisIndex) const
{
    Vector axes[15];
    float overlaps[15];
    if (!Overlap(box, offset, axes, overlaps))
        return 0;

    depth = 1000000.0f;
    float minLength = 1.0f;
    for (int i = 0; i < 15; i++) {
        float lengthSquared = axes[i].x * axes[i].x + axes[i].z * axes[i].z + axes[i].y * axes[i].y;
        if (lengthSquared >= 1.0e-7f) {
            float length = (float)sqrt(lengthSquared);
            overlaps[i] /= length;
            if (overlaps[i] < depth) {
                depth = overlaps[i];
                axisIndex = i;
                minLength = length;
            }
        }
    }
    axis = axes[axisIndex];
    axis *= (float)(1.0f / minLength);
    if (offset.Dot(axis) > 0.0f)
        axis *= -1.0f;
    return 1;
}

// scOBox::GetPmin() const  (OG 0x00506a30, 0x159 bytes; PS2 0x003504a0) -- the minimum corner of the box's
// axis-aligned bound: the centre less the half extents projected onto each axis.
Vector scOBox::GetPmin() const
{
    Vector extent;
    extent.x = OBoxFAbs(m_axis[0].x) * m_halfExtent.x + OBoxFAbs(m_axis[2].x) * m_halfExtent.z +
               OBoxFAbs(m_axis[1].x) * m_halfExtent.y;
    extent.y = OBoxFAbs(m_axis[0].y) * m_halfExtent.x + OBoxFAbs(m_axis[2].y) * m_halfExtent.z +
               OBoxFAbs(m_axis[1].y) * m_halfExtent.y;
    extent.z = OBoxFAbs(m_axis[0].z) * m_halfExtent.x + OBoxFAbs(m_axis[2].z) * m_halfExtent.z +
               OBoxFAbs(m_axis[1].z) * m_halfExtent.y;
    Vector corner = m_centre;
    corner.x -= extent.x;
    corner.y -= extent.y;
    corner.z -= extent.z;
    return corner;
}

// scOBox::GetPmax() const  (OG 0x00506b90, 0x159 bytes; PS2 0x00350550) -- the maximum corner of the box's
// axis-aligned bound: the centre plus the half extents projected onto each axis.
Vector scOBox::GetPmax() const
{
    Vector extent;
    extent.x = OBoxFAbs(m_axis[0].x) * m_halfExtent.x + OBoxFAbs(m_axis[2].x) * m_halfExtent.z +
               OBoxFAbs(m_axis[1].x) * m_halfExtent.y;
    extent.y = OBoxFAbs(m_axis[0].y) * m_halfExtent.x + OBoxFAbs(m_axis[2].y) * m_halfExtent.z +
               OBoxFAbs(m_axis[1].y) * m_halfExtent.y;
    extent.z = OBoxFAbs(m_axis[0].z) * m_halfExtent.x + OBoxFAbs(m_axis[2].z) * m_halfExtent.z +
               OBoxFAbs(m_axis[1].z) * m_halfExtent.y;
    Vector corner = m_centre;
    corner.x += extent.x;
    corner.y += extent.y;
    corner.z += extent.z;
    return corner;
}

// scOBox::scOBox()  (OG 0x00505300, 0x65) -- zero the centre and the half-extent, leaving the 3x3
// rotation block at +0x0c untouched (BuildBoundingBox writes the identity there itself).
//
// The OG reserves one 12-byte slot (`sub esp,0xc`), fills it with zeros, copies it to +0x00, refills
// and copies it to +0x30: that is simply what VC6 emits for two `= Vector(0,0,0)` temporaries (measured
// 2026-12-05 on the real members; the earlier hand-reused local `v` was a stand-in). PS2 0x34e440 zeroes
// the same two Vectors and leaves the rotation (empty Vector ctors) alone.
scOBox::scOBox()
{
    m_centre = Vector(0.0f, 0.0f, 0.0f);
    m_halfExtent = Vector(0.0f, 0.0f, 0.0f);
}

// scOBox::Intersect(scOBox&)  (OG 0x005066f0, 0x2cf; PS2 0x0034f9a0) -- add the contact between two boxes: the corner of
// one inside a face of the other, or where two edges cross.
// Both axis pointers are set before anything else, as in the PS2 twin: that keeps the member offset out of the index
// (0x005068a8). The PS2 twin works out the high corner's distance before the test of the denominator, and writes the
// triangle flag as a bit field.
int scOBox::Intersect(scOBox &box)
{
    const Vector *A = m_axis;
    const Vector *B = box.m_axis;
    Vector offset;
    Vector axis;
    float depth;
    int axisIndex;
    if (!FindMinBoxOverlap(box, offset, axis, depth, axisIndex))
        return 0;

    cCollisionInfo &contact = pCollisionManager->contacts[pCollisionManager->numContacts];
    switch (axisIndex) {
    case 0:
    case 1:
    case 2:
        box.FindMax(axis, &contact.hitPoint);
        contact.triangleFeature = 0;
        contact.normal = axis;
        contact.normalCopy = axis;
        contact.dist = depth;
        contact.hitPoint.AddScaled(-contact.dist, contact.normal);
        AddContact();
        break;
    case 3:
    case 4:
    case 5:
        FindMin(axis, &contact.hitPoint);
        contact.triangleFeature = 0;
        contact.normal = axis;
        contact.normalCopy = axis;
        contact.dist = depth;
        AddContact();
        break;
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14: {
        int index = axisIndex - 6;
        int boxAxis = index / 3;
        int thisAxis = index - boxAxis * 3;
        contact.triangleFeature = 0;
        contact.normal = axis;
        contact.normalCopy = axis;
        contact.dist = depth;
        Vector low;
        Vector high;
        FindMin(contact.normal, &low);
        box.FindMax(contact.normal, &high);
        Vector cross;
        // boxDir, lowDot and t: [inferred, known only from the bytes (owner OK 24.12.2026)]
        const Vector &boxDir = B[boxAxis];
        cross.CrossProduct(contact.normal, boxDir);
        float highDot = high.DotProduct(cross);
        float fraction = A[thisAxis].DotProduct(cross);
        if (OBoxFAbs(fraction) < 1.0e-7f)
            return 0;
        float lowDot = low.DotProduct(cross);
        float t = (highDot - lowDot) / fraction;
        contact.hitPoint = low;
        contact.hitPoint.AddScaled(t, A[thisAxis]);
        AddContact();
        break;
    }
    }
    return 1;
}

// scOBox::GetBoundingSphere(scSphere&) const  (OG 0x005069e0, 0x43; PS2 0x00350450) -- the sphere that
// encloses the box: the box's centre, and a radius equal to the LENGTH OF THE HALF-EXTENT (the corner
// distance). This is the function that proves +0x00/+0x30 are centre/halfExtent rather than min/max --
// |max| would be a meaningless radius, |halfExtent| is exactly the circumradius.
void scOBox::GetBoundingSphere(scSphere &out) const
{
    out.centre = m_centre;
    out.radius = SquareRoot(m_halfExtent.x * m_halfExtent.x + m_halfExtent.y * m_halfExtent.y + m_halfExtent.z * m_halfExtent.z);
}

// The component-wise accumulators of BuildBoundingBox, which hands them the corners by value (0x00506f09, 0x00506f31).
// Free helpers: the PS2 twin has the comparisons in place, LR2.MAP lists the names as unused.

// 0x00507120 -- pull `dst` down to the component-wise minimum.
void GetMin(Vector &dst, Vector v)
{
    if (v.x < dst.x)
        dst.x = v.x;
    if (v.y < dst.y)
        dst.y = v.y;
    if (v.z < dst.z)
        dst.z = v.z;
}

// 0x00507170 -- push `dst` up to the component-wise maximum. Same shape as the minimum above; the only
// difference in the OG is the status-word mask: `test ah,1` (C0 = "less") for the minimum versus
// `test ah,0x41` (C0|C3 = "less or equal") plus an inverted branch here, which is exactly what `>`
// compiles to. VERIFIED INDIVIDUALLY, not assumed from its twin.
void GetMax(Vector &dst, Vector v)
{
    if (v.x > dst.x)
        dst.x = v.x;
    if (v.y > dst.y)
        dst.y = v.y;
    if (v.z > dst.z)
        dst.z = v.z;
}

// scOBox::FindCollisionDepth(const Vector&, const Vector&) const  (OG 0x00506cf0, 0x16d bytes; PS2 0x00350600) -- how
// far `point` has to move along `normal` to leave the box; 0 when it is outside.
float scOBox::FindCollisionDepth(const Vector &point, const Vector &normal) const
{
    const float *extent = &m_halfExtent.x;
    const Vector *side = m_axis;
    float depth = 1e7f;
    int hit = 0;
    for (int i = 0; i < 3; i++) {
        Vector axis = *side;
        if (axis.z * normal.z + axis.x * normal.x + axis.y * normal.y > 0.0f) {
            axis.x *= -1.0f;
            axis.y *= -1.0f;
            axis.z *= -1.0f;
        }
        Vector offset = point;
        offset.x -= m_centre.x;
        offset.y -= m_centre.y;
        offset.z -= m_centre.z;
        float speed = axis.z * normal.z + axis.x * normal.x + axis.y * normal.y;
        if (speed <= -1e-6f) {
            float distance = (-*extent - (offset.z * axis.z + offset.y * axis.y + offset.x * axis.x)) / speed;
            if (distance < depth) {
                depth = distance;
                hit = 1;
            }
        }
        extent++;
        side++;
    }
    if (!hit)
        return 0.0f;
    if (depth < 0.0f)
        return 0.0f;
    return depth;
}

// scOBox::BuildBoundingBox(cCollisionObject**, int, const Vector*, const Vector*)  (OG 0x00506e60, 0x2bf bytes; PS2
// 0x00350750) -- the axis-aligned box around the objects, clipped to the two optional limits. With nothing to
// enclose it is a cube of side 0.2.
void scOBox::BuildBoundingBox(cCollisionObject **objs, int count, const Vector *mn, const Vector *mx)
{
    Vector low(1000000.0f, 1000000.0f, 1000000.0f);
    Vector high(-1000000.0f, -1000000.0f, -1000000.0f);
    for (int i = 0; i < count; i++) {
        if (objs[i] != 0 && objs[i]->m_shell != 0) {
            scOBox box;
            objs[i]->GetOBox(box);
            Vector boxHigh = box.GetPmax();
            Vector boxLow = box.GetPmin();
            GetMin(low, boxLow);
            GetMax(high, boxHigh);
        }
    }
    if (low.x > high.x || low.y > high.y || low.z > high.z) {
        low = Vector(-0.1f, -0.1f, -0.1f);
        high = Vector(0.1f, 0.1f, 0.1f);
    }
    if (mn != 0) {
        if (low.x < mn->x)
            low.x = mn->x;
        if (low.y < mn->y)
            low.y = mn->y;
        if (low.z < mn->z)
            low.z = mn->z;
    }
    if (mx != 0) {
        if (high.x > mx->x)
            high.x = mx->x;
        if (high.y > mx->y)
            high.y = mx->y;
        if (high.z > mx->z)
            high.z = mx->z;
    }
    SetCorners(low, high);
}

// [inferred] The PC inlines this into ComputeDepthAndNormal.
static inline void ScaleNormal(Vector &normal, float scale)
{
    normal.x *= scale;
    normal.y *= scale;
    normal.z *= scale;
}

// scEdge::ComputeDepthAndNormal(scOBox*, cCollisionInfo*)  (OG 0x005071c0, 0x127 bytes; PS2 0x00350c50) -- the contact
// normal is the mean of the two triangles on the edge, or of its two vertices.
int scEdge::ComputeDepthAndNormal(scOBox *box, cCollisionInfo *contact)
{
    if (box == 0)
        return 0;
    if (otherTriangle && triangle) {
        contact->normal = triangle->normal;
        contact->normal += otherTriangle->normal;
    } else {
        contact->normal = v0->m_b;
        contact->normal += v1->m_b;
    }
    const Vector &sum = contact->normal;
    float length = SquareRoot(sum.x * sum.x + sum.y * sum.y + sum.z * sum.z);
    if (length < 0.0001f)
        return 0;
    ScaleNormal(contact->normal, 1.0f / length);
    ScaleNormal(contact->normal, -1.0f);
    contact->normalCopy = contact->normal;
    contact->dist = box->FindCollisionDepth(contact->hitPoint, contact->normal);
    return 1;
}
