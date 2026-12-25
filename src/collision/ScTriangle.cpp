#include "FloatBits.h"
#include "ScMesh.h"
#include "ScSphere.h"
#include "CollisionSystem.h"
#include <math.h>
#include "MathsConstants.h"


scTriangle *pTrianglesArray;   // 0x006ff018, PAL 0x003a292c (scTriangle.cpp)

// PC 0x0050bfd0, PAL 0x0022b810.
// The last Dot is an out-of-line call in retail (0x0050c2f2) and here.
int scTriangle::RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info) const
{
    float distance = planeK - origin.DotProduct(normal);
    if (distance > 1.0e-7f)
        return 0;
    float denominator = direction.DotProduct(normal);
    if (!(denominator <= -1.0e-7f))
        return 0;
    distance /= denominator;
    if (!(distance <= info.dist && distance >= 0.0f))
        return 0;
    Vector hit = origin;
    hit.x += distance * direction.x;
    hit.y += distance * direction.y;
    hit.z += distance * direction.z;
    Vector edge = v1->m_a;
    Vector relative = v0->m_a;
    edge -= relative;
    relative -= hit;
    Vector cross;
    if (normal.Dot(cross.CrossProduct(relative, edge)) < -1.0e-7f)
        return 0;
    edge = v2->m_a;
    relative = v1->m_a;
    edge -= relative;
    relative -= hit;
    if (normal.Dot(cross.CrossProduct(relative, edge)) < -1.0e-7f)
        return 0;
    edge = v0->m_a;
    relative = v2->m_a;
    edge -= relative;
    relative -= hit;
    if (normal.Dot(cross.CrossProduct(relative, edge)) < -1.0e-7f)
        return 0;
    info.dist = distance;
    info.normal = normal;
    info.hitPoint = hit;
    info.triangleFeature = 1;
    info.triangleIndex = (unsigned int)(this - pTrianglesArray) & 0x3fff;
    info.normalCopy = normal;
    return 1;
}

// PC 0x0050b4a0, PAL 0x0022a8e0 and its three contact builders. All three are inlines [inferred names]: the copies
// of the plane and edge ones stand behind Intersect, their first caller, where VC6 puts an inline it did not
// expand, and the point one is expanded at both of Intersect's corner exits (0x0050b6ad and 0x0050b793).
inline int AddSphereEdgeContact(const scTriangle *triangle, const scSphere &sphere,
                                 const scVertex *from, const scVertex *to,
                                 const Vector &/*edgeOffset*/, const scVertex * /*start*/,
                                 float fraction, scColl &coll) // 0x0050bc70 [inferred]
{
    cCollisionInfo *contact = coll.AddEdgeCollision(from, to, 0);
    if (!contact)
        return 0;
    contact->triangleFeature = 1;
    contact->triangleIndex = (unsigned int)(triangle - pTrianglesArray) & 0x3fff;

    scVertex interpolated;
    interpolated.Interpolate(*from, *to, fraction);
    contact->hitPoint = interpolated.m_a;
    contact->normal = interpolated.m_b;

    const float normalSquared = contact->normal.GetLengthSquared();
    if (normalSquared < 1.0e-5f)
        return 0;
    const float length = -sqrtf(normalSquared);
    contact->normal *= 1.0f / length;
    contact->normalCopy = contact->normal;
    contact->dist = sphere.FindCollisionDepth(contact->hitPoint, contact->normal);
    return 1;
}

// PC0x0050ba00; PAL fills this record in scTriangle::Intersect after AddPlaneCollision.
inline int AddSpherePlaneContact(const scTriangle *triangle, const Vector &normal,
                                  float radius, const Vector &centre, float distance, scColl &coll)
{
    float depth = radius - distance;
    cCollisionInfo *contact = coll.AddPlaneCollision(triangle);
    if (!contact)
        return 0;
    contact->normal = normal;
    contact->normal *= -1.0f;
    contact->normalCopy = contact->normal;
    contact->dist = depth;
    contact->hitPoint = centre;
    contact->hitPoint.AddScaled(-distance, normal);
    contact->triangleFeature = 1;
    contact->triangleIndex = (unsigned int)(triangle - pTrianglesArray) & 0x3fff;
    return 1;
}

inline int AddSpherePointContact(const scTriangle *triangle, const scSphere &sphere,
                                         const scVertex *vertex, Vector &offset, float length,
                                         scColl &coll)
{
    if (length < 0.0001f)
        return 0;
    offset *= -1.0f / length;
    cCollisionInfo *contact = coll.AddPointCollision(vertex);
    if (!contact)
        return 0;
    contact->hitPoint = vertex->m_a;
    contact->triangleFeature = 1;
    contact->triangleIndex = (unsigned int)(triangle - pTrianglesArray) & 0x3fff;
    contact->normal = vertex->m_b;
    contact->normal *= -1.0f;
    contact->normalCopy = contact->normal;
    contact->dist = sphere.FindCollisionDepth(contact->hitPoint, contact->normalCopy);
    return 1;
}

int scTriangle::Intersect(const scSphere &sphere, float distance, scColl &coll) const
{
    const float planeRadiusSquared = sphere.radiusSquared - distance * distance;
    int from = 2;
    Vector relative = sphere.centre;
    relative -= GetVertex(from)->m_a;
    for (int to = 0; to < 3; ++to) {
        Vector edge = GetVertex(to)->m_a;
        edge -= GetVertex(from)->m_a;
        Vector cross;
        cross.CrossProduct(edge, normal);
        float side = cross.DotProduct(relative);
        if (side > 0.0f) {
            float edgeLengthSquared = edge.GetLengthSquared();
            float inverseEdgeLengthSquared = 1.0f / edgeLengthSquared;
            if (inverseEdgeLengthSquared * side * side > planeRadiusSquared)
                return 0;
            float projection = relative.Dot(edge);
            if (projection < 0.0f) {
                float squared = relative.GetLengthSquared();
                if (squared > sphere.radiusSquared)
                    return 0;
                return AddSpherePointContact(this, sphere, GetVertex(from), relative, sqrtf(squared), coll);
            }
            float projectedSquared = projection * projection * inverseEdgeLengthSquared;
            if (projectedSquared > edgeLengthSquared) {
                relative -= edge;
                float squared = relative.GetLengthSquared();
                if (squared > sphere.radiusSquared)
                    return 0;
                return AddSpherePointContact(this, sphere, GetVertex(to), relative, sqrtf(squared), coll);
            }
            if (relative.GetLengthSquared() - projectedSquared > sphere.radiusSquared)
                return 0;
            float fraction = projection * inverseEdgeLengthSquared;
            edge *= fraction;
            return AddSphereEdgeContact(this, sphere, GetVertex(from), GetVertex(to),
                                        edge, GetVertex(from), fraction, coll);
        }
        relative -= edge;
        from = to;
    }
    return AddSpherePlaneContact(this, normal, sphere.radius, sphere.centre, distance, coll);
}

// [inferred] This TU's absolute value: the OG clears bit 31 of a by-value copy in its stack slot
// (0x0050c888..0x0050c89b, and eax,0x7fffffff) and compares against a float, not fabs()'s double.
static inline float TriangleFAbs(float value)
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

// [inferred] The sign bit of a by-value copy (0x0050d7f3..0x0050d7fb).
static inline int IsNegative(float value)
{
    return HasSignBit(value);
}

// scTriangle::FindMin(const Vector&) const  (PC 0x0050c390; LR2.MAP FindMin__10scTriangleCFRC6Vector, which the
// PS2 inlined into Intersect(scOBox) 0x0022bb10) -- the corner lying furthest against `dir`.
scVertex *scTriangle::FindMin(const Vector &dir) const
{
    float minDot = v0->m_a.Dot(dir);
    scVertex *best = v0;
    float dot = v1->m_a.Dot(dir);
    if (dot < minDot) {
        minDot = dot;
        best = v1;
    }
    if (v2->m_a.Dot(dir) < minDot)
        return v2;
    return best;
}

// scTriangle::Intersect(const scOBox&,scColl&) const  (PC 0x0050c410, PAL 0x0022bb10) -- find the axis of least
// overlap between the box and this triangle and record one contact for it: the triangle's plane (axis 0),
// its deepest corner (axes 1..3) or a triangle edge against a box axis (axes 4..12).
int scTriangle::Intersect(const scOBox &box, scColl &coll) const
{
    float depth;
    int axisIndex;
    Vector axis;
    cCollisionInfo *contact;
    if (!FastMinAxisOverlap(box, axis, depth, axisIndex))
        return 0;

    switch (axisIndex) {
    case 0: {
        contact = coll.AddPlaneCollision(this);
        if (!contact)
            return 0;
        box.FindMax(axis, &contact->hitPoint);
        contact->dist = depth;
        contact->normal = axis;
        contact->normalCopy = axis;
        float back = -depth;
        contact->hitPoint.AddScaled(back, axis);
        contact->triangleFeature = 1;
        contact->triangleIndex = (unsigned int)(this - pTrianglesArray) & 0x3fff;
        return 1;
    }
    case 1:
    case 2:
    case 3: {
        scVertex *vertex = FindMin(axis);
        contact = coll.AddPointCollision(vertex);
        if (!contact)
            return 0;
        contact->hitPoint = vertex->m_a;
        contact->normal = axis;
        contact->triangleFeature = 1;
        contact->triangleIndex = (unsigned int)(this - pTrianglesArray) & 0x3fff;
        contact->normalCopy = contact->normal;
        contact->dist = box.FindCollisionDepth(contact->hitPoint, contact->normal);
        return 1;
    }
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12: {
        int edgeStart[3] = { 1, 2, 2 };   // [inferred] names; PS2 copies them from the statics _1259 and _1260, the
        int edgeEnd[3] = { 0, 0, 1 };     // start one first, as retail does (0x0050c694)
        int index = axisIndex - 4;
        int boxAxis = index / 3;
        int edge = index - boxAxis * 3;
        const scVertex *from = GetVertex(edgeStart[edge]);
        const scVertex *to = GetVertex(edgeEnd[edge]);
        contact = coll.AddEdgeCollision(from, to, this);
        if (!contact)
            return 0;
        Vector point;
        box.FindMax(axis, &point);
        Vector cross;
        cross.CrossProduct(axis, box.m_axis[boxAxis]);
        float pointDot = point.Dot(cross);
        Vector direction;
        direction = to->m_a;
        direction -= from->m_a;
        float fraction = direction.Dot(cross);
        if (TriangleFAbs(fraction) < 1.0e-7f) {
            coll.RemoveEdgeCollision(contact);
            return 0;
        }
        fraction = (pointDot - from->m_a.Dot(cross)) / fraction;
        scVertex interpolated;
        interpolated.Interpolate(*from, *to, fraction);
        contact->hitPoint = interpolated.m_a;
        return 1;
    }
    }
    return 0;
}

// [inferred] The square of a length from its three parts, summed z, x, y as in scSphere::FindCollisionDepth. The parts
// are loaded last to first before any product (0x0050cca5), as the arguments of a call are.
static inline float SumOfSquares(float x, float y, float z)
{
    float sum = z * z;
    sum += x * x;
    sum += y * y;
    return sum;
}

// scTriangle::FastMinAxisOverlap(const scOBox&,Vector&,float&,int&) const  (OG 0x0050cba0, 0x203 bytes; PS2 0x0022c670) --
// the axis along which box and triangle overlap least, how deep, and its number. The edge axes (4..12) come without
// being normalised, and one of the first four has to be better by a margin.
int scTriangle::FastMinAxisOverlap(const scOBox &box, Vector &axis, float &depth, int &axisIndex) const
{
    sTriBoxOverlapData data[13];
    if (!FastOverlap(box, data))
        return 0;

    axisIndex = 0;
    depth = 1e7f;
    int i;
    sTriBoxOverlapData *candidate = data;
    for (i = 0; i < 4; i++, candidate++) {
        float above = candidate->triMax + candidate->boxRadius;
        float below = candidate->boxRadius - candidate->triMin;
        const Vector &direction = candidate->axis;
        float side = direction.x * normal.x;
        side += direction.z * normal.z;
        side += direction.y * normal.y;
        if (side > 0.0f) {
            if (above < depth - 0.01f) {
                axisIndex = i;
                depth = above;
                candidate->axis *= -1.0f;
            }
        } else {
            if (below < depth - 0.001f) {
                axisIndex = i;
                depth = below;
            }
        }
    }
    for (; i < 13; i++, candidate++) {
        float above = candidate->triMax + candidate->boxRadius;
        float below = candidate->boxRadius - candidate->triMin;
        float lengthSquared = SumOfSquares(candidate->axis.x, candidate->axis.y, candidate->axis.z);
        if (lengthSquared >= 1.0e-7f) {
            float inverse = 1.0f / (float)sqrt(lengthSquared);
            if (above < below) {
                above *= inverse;
                if (above < depth - 0.001f) {
                    axisIndex = i;
                    depth = above;
                    candidate->axis *= -inverse;
                }
            } else {
                below *= inverse;
                if (below < depth - 0.01f) {
                    axisIndex = i;
                    depth = below;
                    candidate->axis *= inverse;
                }
            }
        }
    }
    axis = data[axisIndex].axis;
    return 1;
}

// [inferred] By value: retail compares the first operand from the register it was just stored from (0x0050cfd6..0x0050cfea).
static inline float Lower(float a, float b)
{
    return a > b ? b : a;
}

static inline float Higher(float a, float b)
{
    return a > b ? a : b;
}

// sTriBoxOverlapData::IsSeparated() const  (OG 0x0050d740, 0x25 bytes) -- do the two extents miss each other? An inline:
// retail expands it in SetEdgeAxis 0x0050d770 and calls it from FastOverlap.
inline int sTriBoxOverlapData::IsSeparated() const
{
    if (boxRadius < triMin || -boxRadius > triMax)
        return 1;
    return 0;
}

// [inferred] The three kinds of axis. Each fills the record and answers 1 when the axis separates triangle and box; the PS2
// twin expands all of them and keeps that answer in a register. The triangle's own plane: one distance, no extent.
inline int sTriBoxOverlapData::SetPlaneAxis(const scOBox &box, const Vector &axis0, const Vector &axis1, const Vector &axis2,
                                            float x, float y, float z, float distance)
{
    float dot0 = TriangleFAbs(z * axis0.z + x * axis0.x + y * axis0.y);
    float dot1 = TriangleFAbs(x * axis1.x + y * axis1.y + z * axis1.z);
    float dot2 = TriangleFAbs(x * axis2.x + y * axis2.y + z * axis2.z);
    boxRadius = box.m_halfExtent.x * dot0 + box.m_halfExtent.z * dot2 + box.m_halfExtent.y * dot1;
    triMin = distance - (box.m_centre.x * x + box.m_centre.y * y + box.m_centre.z * z);
    if (TriangleFAbs(triMin) > boxRadius)
        return 1;
    axis.x = x;
    axis.y = y;
    axis.z = z;
    triMax = triMin;
    return 0;
}

// [inferred] A box axis: the first corner's projection and the two others, which lie the edge projections away from it.
inline int sTriBoxOverlapData::SetBoxAxis(const Vector &direction, float extent, const Vector &corner, float edgeDot1,
                                          float edgeDot2)
{
    axis = direction;
    boxRadius = extent;
    float dot0 = corner.Dot(axis);
    edgeDot1 += dot0;
    edgeDot2 += dot0;
    triMin = Lower(dot0, edgeDot1);
    triMin = Lower(triMin, edgeDot2);
    triMax = Higher(dot0, edgeDot1);
    triMax = Higher(triMax, edgeDot2);
    return IsSeparated();
}

// PC 0x0050d770 [inferred]: the copy VC6 calls for the last three axes. A box axis crossed with a triangle edge: both ends of
// that edge project alike, so the first corner and the end of another edge are enough.
inline int sTriBoxOverlapData::SetEdgeAxis(const Vector &boxAxis, const Vector &edge, float radius, const Vector &corner,
                                           const Vector &otherEdge)
{
    axis.CrossProduct(boxAxis, edge);
    boxRadius = radius;
    float dot = corner.Dot(axis);
    float length = otherEdge.DotProduct(axis);
    if (IsNegative(length)) {
        triMin = dot + length;
        triMax = dot;
    } else {
        triMax = dot + length;
        triMin = dot;
    }
    return IsSeparated();
}

// scTriangle::FastOverlap(const scOBox&,sTriBoxOverlapData*) const  (PC 0x0050cdb0, PS2 0x0022c980) -- the separating axis
// test of the triangle against the box: its plane, the three box axes, then every box axis crossed with every edge.
// 0 as soon as one axis separates them. OPEN: control flow, calls, inline decisions and frame are retail's; the order of the
// terms in the dot products and the stack slots of dot01..dot12 are not.
int scTriangle::FastOverlap(const scOBox &box, sTriBoxOverlapData *data) const
{
    const float &extentX = box.m_halfExtent.x;
    const float &extentY = box.m_halfExtent.y;
    const float &extentZ = box.m_halfExtent.z;
    const Vector &axis0 = box.m_axis[0];
    const Vector &axis1 = box.m_axis[1];
    const Vector &axis2 = box.m_axis[2];
    if (data->SetPlaneAxis(box, axis0, axis1, axis2, normal.x, normal.y, normal.z, planeK))
        return 0;
    data++;

    float x0 = v0->m_a.x;
    float y0 = v0->m_a.y;
    float z0 = v0->m_a.z;
    float e1x = v1->m_a.x - x0;
    float e1y = v1->m_a.y - y0;
    float e1z = v1->m_a.z - z0;
    float e2x = v2->m_a.x - x0;
    float e2y = v2->m_a.y - y0;
    float e2z = v2->m_a.z - z0;
    Vector corner;
    corner.x = x0 - box.m_centre.x;
    corner.y = y0 - box.m_centre.y;
    corner.z = z0 - box.m_centre.z;

    float dot01 = axis0.x * e1x + axis0.y * e1y + axis0.z * e1z;
    float dot02 = axis0.x * e2x + axis0.y * e2y + axis0.z * e2z;
    if (data->SetBoxAxis(axis0, extentX, corner, dot01, dot02))
        return 0;
    data++;
    float dot11 = axis1.z * e1z + axis1.y * e1y + axis1.x * e1x;
    float dot12 = axis1.z * e2z + axis1.y * e2y + axis1.x * e2x;
    if (data->SetBoxAxis(axis1, extentY, corner, dot11, dot12))
        return 0;
    data++;
    float dot21 = axis2.x * e1x + axis2.y * e1y + axis2.z * e1z;
    float dot22 = axis2.x * e2x + axis2.y * e2y + axis2.z * e2z;
    if (data->SetBoxAxis(axis2, extentZ, corner, dot21, dot22))
        return 0;
    data++;

    dot11 = BitsToFloat(FloatBits(dot11) & 0x7fffffff);
    dot21 = BitsToFloat(FloatBits(dot21) & 0x7fffffff);
    Vector edge1(e1x, e1y, e1z);
    Vector edge2(e2x, e2y, e2z);
    if (data->SetEdgeAxis(axis0, edge1, extentY * dot21 + extentZ * dot11, corner, edge2))
        return 0;
    data++;
    dot12 = BitsToFloat(FloatBits(dot12) & 0x7fffffff);
    dot22 = BitsToFloat(FloatBits(dot22) & 0x7fffffff);
    if (data->SetEdgeAxis(axis0, edge2, extentY * dot22 + extentZ * dot12, corner, edge1))
        return 0;
    data++;
    Vector edge3 = edge2;
    edge3 -= edge1;
    float dot23 = TriangleFAbs(axis2.x * edge3.x + axis2.y * edge3.y + axis2.z * edge3.z);
    float dot13 = TriangleFAbs(axis1.Dot(edge3));
    if (data->SetEdgeAxis(axis0, edge3, extentY * dot23 + extentZ * dot13, corner, edge1))
        return 0;
    data++;
    dot01 = BitsToFloat(FloatBits(dot01) & 0x7fffffff);
    dot02 = BitsToFloat(FloatBits(dot02) & 0x7fffffff);
    if (data->SetEdgeAxis(axis1, edge1, extentX * dot21 + extentZ * dot01, corner, edge2))
        return 0;
    data++;
    if (data->SetEdgeAxis(axis1, edge2, extentX * dot22 + extentZ * dot02, corner, edge1))
        return 0;
    data++;
    float dot03 = TriangleFAbs(axis0.x * edge3.x + axis0.y * edge3.y + axis0.z * edge3.z);
    if (data->SetEdgeAxis(axis1, edge3, extentX * dot23 + extentZ * dot03, corner, edge1))
        return 0;
    data++;
    if (data->SetEdgeAxis(axis2, edge1, extentX * dot11 + extentY * dot01, corner, edge2))
        return 0;
    data++;
    if (data->SetEdgeAxis(axis2, edge2, extentX * dot12 + extentY * dot02, corner, edge1))
        return 0;
    data++;
    return !data->SetEdgeAxis(axis2, edge3, extentX * dot13 + extentY * dot03, corner, edge1);
}
