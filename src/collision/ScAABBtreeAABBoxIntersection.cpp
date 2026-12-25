// scAABBtree AABBox Intersection.cpp - scAABBtree box and sphere queries. PC 0x00509a90-0x0050acff. Backend: base.

#include "FloatBits.h"
#include "scFileRead.h"    // scAABBtree
#include "ScSphere.h"
#include "MathsConstants.h"

// [inferred] PC clears the binary32 sign bit; PAL uses the scalar ABS operation.
static inline float TreeFAbs(float value)
{
    int magnitude = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(magnitude);
}

// scAABBtree::Intersect(scOBox&, scColl&)  (OG 0x00509a90, 0x1b0 bytes; PS2 0x0036e860) -- gather the triangles near
// the box's axis-aligned bounds, then test the box against each.
int scAABBtree::Intersect(scOBox &box, scColl &coll)
{
    float extentX = TreeFAbs(box.m_axis[0].x) * box.m_halfExtent.x +
                    TreeFAbs(box.m_axis[1].x) * box.m_halfExtent.y +
                    TreeFAbs(box.m_axis[2].x) * box.m_halfExtent.z;
    float extentY = TreeFAbs(box.m_axis[0].y) * box.m_halfExtent.x +
                    TreeFAbs(box.m_axis[1].y) * box.m_halfExtent.y +
                    TreeFAbs(box.m_axis[2].y) * box.m_halfExtent.z;
    float extentZ = TreeFAbs(box.m_axis[0].z) * box.m_halfExtent.x +
                    TreeFAbs(box.m_axis[1].z) * box.m_halfExtent.y +
                    TreeFAbs(box.m_axis[2].z) * box.m_halfExtent.z;
    Vector max = box.m_centre;
    Vector min = box.m_centre;
    min.x -= extentX;
    min.y -= extentY;
    min.z -= extentZ;
    max.x += extentX;
    max.y += extentY;
    max.z += extentZ;
    if (!Intersect(min, max))
        return 0;
    return m_mesh.Intersect(box, TriList, coll);
}

// scAABBtree::Intersect(scSphere&, scColl&)  (OG 0x00509c40, 0xb1 bytes; PS2 0x0036e9d0) -- the same for a sphere.
int scAABBtree::Intersect(scSphere &sphere, scColl &coll)
{
    Vector max = sphere.centre;
    Vector min = sphere.centre;
    min.x -= sphere.radius;
    min.y -= sphere.radius;
    min.z -= sphere.radius;
    max.x += sphere.radius;
    max.y += sphere.radius;
    max.z += sphere.radius;
    if (!Intersect(min, max))
        return 0;
    return m_mesh.Intersect(sphere, TriList, coll);
}

// scAABBtree::Intersect1D(float, float, float) -- inlined into the three one-axis cases of Intersect.
inline int scAABBtree::Intersect1D(float min, float max, float centre) const
{
    static scStack StackSpace; // 0x00701580
    if (IsLeaf(0)) {
        AddLeafTriangles(&m_nodes[1], TriList);
        return 1;
    }
    StackSpace.Start(centre, 0.0f, 0.0f);
    const scBranch *branch = StackSpace.Front();
    while (!StackSpace.IsEmpty()) {
        if (IsLeaf(branch->m_node))
            AddLeafTriangles(&m_nodes[branch->m_node + 1], TriList);
        else if (StackSpace.IsFull())
            return 1;
        else
            Subdivide1D(min, max, branch, &StackSpace);
        branch = StackSpace.Pop();
    }
    return 1;
}

// scAABBtree::Intersect(const Vector&, const Vector&) const  (OG 0x00509d00, 0x3f4 bytes; PS2 0x0036eae0) -- gather
// the triangles near a box into TriList. 0 if the box misses the tree.
int scAABBtree::Intersect(const Vector &min, const Vector &max) const
{
    TriList.Clear();
    if (!Overlaps(min, max))
        return 0;
    switch (m_axisFlags) {
    case 4:
        if (!Intersect1D(min.x, max.x, m_box.m_centre.x))
            return 0;
        break;
    case 2:
        if (!Intersect1D(min.y, max.y, m_box.m_centre.y))
            return 0;
        break;
    case 1:
        if (!Intersect1D(min.z, max.z, m_box.m_centre.y))
            return 0;
        break;
    case 6:
        if (!Intersect2D(min.x, min.y, max.x, max.y, m_box.m_centre.x, m_box.m_centre.y))
            return 0;
        break;
    case 5:
        if (!Intersect2D(min.x, min.z, max.x, max.z, m_box.m_centre.x, m_box.m_centre.z))
            return 0;
        break;
    case 3:
        if (!Intersect2D(min.y, min.z, max.y, max.z, m_box.m_centre.y, m_box.m_centre.z))
            return 0;
        break;
    case 7:
        if (!Intersect3D(min.x, min.y, min.z, max.x, max.y, max.z))
            return 0;
        break;
    default:
        return 0;
    }
    return 1;
}

// scAABBtree::GetChildMask2D [inferred]
inline int scAABBtree::GetChildMask2D(const float *pos, float minX, float maxX, float minY, float maxY) const
{
    int mask = 0x1f;
    if (pos[0] < minX)
        mask &= 0x1a;
    else if (pos[0] > maxX)
        mask &= 0x15;
    if (pos[1] < minY)
        mask &= 0x1c;
    else if (pos[1] > maxY)
        mask &= 0x13;
    return mask;
}

// scAABBtree::Subdivide2D -- Subdivide1D for two axes, four children.
inline void scAABBtree::Subdivide2D(float minX, float minY, float maxX, float maxY, const scBranch *branch, scStack *stack) const
{
    const float *pos = branch->m_pos;
    int mask = GetChildMask2D(pos, minX, maxX, minY, maxY);
    int children = m_nodes[branch->m_node];
    int want = children & mask;
    if (want) {
        const scPoint *corner = m_cornerPairs;
        const unsigned short *child = &m_nodes[branch->m_node + 1];
        int scale = branch->m_scale * 2;
        float step = 1.0f / (float)scale;
        scBranch *top = stack->Top();
        for (int bit = 1, n = 4; n > 0; n--, bit <<= 1, corner++) {
            if (children & bit) {
                if (want & bit) {
                    top->Pos(0) = pos[0] + step * corner->x;
                    top->Pos(1) = pos[1] + step * corner->y;
                    top->m_scale = (unsigned short)scale;
                    top->m_node = (unsigned short)(branch->m_node + *child);
                    top = stack->Push();
                }
                child++;
            }
        }
    }
}

// scAABBtree::Intersect2D  (OG 0x0050a470, 0x292 bytes)
inline int scAABBtree::Intersect2D(float minX, float minY, float maxX, float maxY, float centreX, float centreY) const
{
    static scStack StackSpace; // 0x00700560
    if (IsLeaf(0)) {
        AddLeafTriangles(&m_nodes[1], TriList);
        return 1;
    }
    StackSpace.Start(centreX, centreY, 0.0f);
    const scBranch *branch = StackSpace.Front();
    while (!StackSpace.IsEmpty()) {
        if (IsLeaf(branch->m_node))
            AddLeafTriangles(&m_nodes[branch->m_node + 1], TriList);
        else if (StackSpace.IsFull())
            return 1;
        else
            Subdivide2D(minX, minY, maxX, maxY, branch, &StackSpace);
        branch = StackSpace.Pop();
    }
    return 1;
}

// scAABBtree::GetChildMask3D [inferred]  (OG 0x0050ab60, 0x8b bytes)
inline int scAABBtree::GetChildMask3D(const float *pos, float minX, float maxX, float minY, float maxY, float minZ, float maxZ) const
{
    int mask = 0x1ff;
    if (pos[0] < minX)
        mask &= 0x1aa;
    else if (pos[0] > maxX)
        mask &= 0x155;
    if (pos[1] < minY)
        mask &= 0x1cc;
    else if (pos[1] > maxY)
        mask &= 0x133;
    if (pos[2] < minZ)
        mask &= 0x1f0;
    else if (pos[2] > maxZ)
        mask &= 0x10f;
    return mask;
}

// scAABBtree::Subdivide3D -- Subdivide1D for three axes, eight children.
inline void scAABBtree::Subdivide3D(float minX, float minY, float minZ, float maxX, float maxY, float maxZ,
                                    const scBranch *branch, scStack *stack) const
{
    const float *pos = branch->m_pos;
    int mask = GetChildMask3D(pos, minX, maxX, minY, maxY, minZ, maxZ);
    int children = m_nodes[branch->m_node];
    int want = children & mask;
    if (want) {
        const Vector *corner = m_corners;
        const unsigned short *child = &m_nodes[branch->m_node + 1];
        int scale = branch->m_scale * 2;
        float step = 1.0f / (float)scale;
        scBranch *top = stack->Top();
        for (int bit = 1, n = 8; n > 0; n--, bit <<= 1, corner++) {
            if (children & bit) {
                if (want & bit) {
                    top->Pos(0) = pos[0] + step * corner->x;
                    top->Pos(1) = pos[1] + step * corner->y;
                    top->Pos(2) = pos[2] + step * corner->z;
                    top->m_scale = (unsigned short)scale;
                    top->m_node = (unsigned short)(branch->m_node + *child);
                    top = stack->Push();
                }
                child++;
            }
        }
    }
}

// scAABBtree::Intersect3D  (OG 0x0050a8b0, 0x2a7 bytes)
inline int scAABBtree::Intersect3D(float minX, float minY, float minZ, float maxX, float maxY, float maxZ) const
{
    static scStack StackSpace; // 0x006ff540
    if (IsLeaf(0)) {
        AddLeafTriangles(&m_nodes[1], TriList);
        return 1;
    }
    StackSpace.Start(m_box.m_centre.x, m_box.m_centre.y, m_box.m_centre.z);
    const scBranch *branch = StackSpace.Front();
    while (!StackSpace.IsEmpty()) {
        if (IsLeaf(branch->m_node))
            AddLeafTriangles(&m_nodes[branch->m_node + 1], TriList);
        else if (StackSpace.IsFull())
            return 1;
        else
            Subdivide3D(minX, minY, minZ, maxX, maxY, maxZ, branch, &StackSpace);
        branch = StackSpace.Pop();
    }
    return 1;
}

// scAABBtree::Subdivide1D(float, float, const scBranch*, scStack*)  (OG 0x0050abf0, 0x10f bytes; PS2 0x0036f7b0) --
// push the children of a branch split along one axis that overlap [lo, hi]: low child (bit 0) if lo is at or
// below the split, high child (bit 1) if hi is at or above it.
void scAABBtree::Subdivide1D(float lo, float hi, const scBranch *branch, scStack *stack) const
{
    int want = GetChildMask1D(branch->Pos(0), lo, hi);
    int children = m_nodes[branch->m_node];
    want &= children;
    if (want) {
        const unsigned short *child = &m_nodes[branch->m_node + 1];
        int scale = branch->m_scale * 2;
        float step = 1.0f / (float)scale;
        const float *axisStep = m_axisStep;
        scBranch *top = stack->Top();
        for (int bit = 1, n = 2; n > 0; n--, bit <<= 1, axisStep++) {
            if (children & bit) {
                if (want & bit) {
                    top->Pos(0) = branch->Pos(0) + step * *axisStep;
                    top->m_scale = (unsigned short)scale;
                    top->m_node = (unsigned short)(branch->m_node + *child);
                    top = stack->Push();
                }
                child++;
            }
        }
    }
}