// scAABBtree Ray Intersection.cpp - scAABBtree ray queries. PC 0x0050ad20-0x0050b451. Backend: base.

#include "scFileRead.h"    // scAABBtree
#include "MathsConstants.h"

// scAABBtree::RayIntersect(const Vector&, const Vector&, cCollisionInfo&)  (OG 0x0050ad20, 0x31 bytes;
// PS2 0x0036fbc0) -- gather the triangles along the ray, then keep the nearest hit.
int scAABBtree::RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info)
{
    Intersect(origin, direction, info);
    return m_mesh.RayIntersect(origin, direction, info, TriList);
}

// Below this the ray runs along the slab. The file's own constant 0x0053760c, not the literal pool's 1e-5 at 0x0052f2f8.
const float MinDirection = 1.0e-5f;   // 0x0053760c [inferred] name, as in Raytracing.cpp

// One axis of the slab test: cut [nearest, farthest] down to the part of the ray between `low` and `high`, 0 when
// nothing is left. PS2 0x0036fc30 has this expanded three times, each leaving a flag that the caller then tests.
// Names [inferred]; Raytracing.cpp has a local ClipAxis(float, float, float, float&, float&) of the same kind (LR2.MAP).
static inline int ClipRayAxis(float position, float direction, float low, float high, float &nearest, float &farthest)
{
    if (PointAbs(direction) < MinDirection)
        return position > low && position < high;

    // The outer parentheses round each quotient; they rest on retail's operand order in the next axis only [inferred].
    float t0 = ((low - position) / direction);
    float t1 = ((high - position) / direction);
    if (t0 > t1)
        SwapFloats(t0, t1);
    if (t0 > farthest || t1 < nearest)
        return 0;
    if (t0 > nearest)
        nearest = t0;
    if (t1 < farthest)
        farthest = t1;
    return 1;
}

// RayCubeIntersect(const Vector&, const Vector&, float&, const Vector&, const Vector&)  (OG 0x0050ad60, 0x325 bytes;
// PS2 0x0036fc30) -- does the ray reach the box centre +- halfSize within `distance`? `distance` is only read.
int RayCubeIntersect(const Vector &origin, const Vector &direction, float &distance, const Vector &centre, const Vector &halfSize)
{
    float nearest = 0.0f;
    float farthest = distance;
    if (!ClipRayAxis(origin.x, direction.x, centre.x - halfSize.x, centre.x + halfSize.x, nearest, farthest))
        return 0;
    if (!ClipRayAxis(origin.y, direction.y, centre.y - halfSize.y, centre.y + halfSize.y, nearest, farthest))
        return 0;
    if (!ClipRayAxis(origin.z, direction.z, centre.z - halfSize.z, centre.z + halfSize.z, nearest, farthest))
        return 0;
    if (farthest < nearest)
        return 0;
    return 1;
}

// scAABBtree::Intersect(const Vector&, const Vector&, cCollisionInfo&)  (OG 0x0050b090, 0x2e6 bytes; PS2 0x00370030) --
// gather the triangles of every branch the ray passes, up to the distance in `info`, into TriList.
void scAABBtree::Intersect(const Vector &origin, const Vector &direction, cCollisionInfo &info)
{
    static scStack StackSpace; // 0x006fe000
    TriList.Clear();
    float distance = info.dist;
    if (IsLeaf(0)) {
        AddLeafTriangles(&m_nodes[1], TriList);
        return;
    }
    StackSpace.Start(m_box.m_centre.x, m_box.m_centre.y, m_box.m_centre.z);
    const scBranch *branch = StackSpace.Front();
    while (!StackSpace.IsEmpty()) {
        if (IsLeaf(branch->m_node)) {
            // Not AddLeafTriangles: retail expands InsertSortedArray here and calls it for the root leaf above (inline_plan.py).
            const unsigned short *leaf = &m_nodes[branch->m_node + 1];
            int num = *leaf;
            const unsigned short *triangles = leaf + 1;
            TriList.InsertSortedArray(triangles, num);
        } else if (StackSpace.IsFull())
            return;
        else {
            const Vector *corner = m_corners;
            const Vector from(branch->Pos(0), branch->Pos(1), branch->Pos(2));
            int children = m_nodes[branch->m_node];
            int scale = branch->m_scale * 2;
            float step = 1.0f / (float)scale;
            const unsigned short *child = &m_nodes[branch->m_node + 1];
            // The original leaves the axis that is not split unset, so its half size was whatever lay on the stack.
            Vector halfSize = m_box.m_halfSize;
            FindBranchScale(step, halfSize);
            scBranch *top = StackSpace.Top();
            for (int bit = 1, n = m_numCorners; n > 0; corner++, bit <<= 1, n--) {
                if (children & bit) {
                    Vector to = from;
                    to.AddScaled(step, *corner);
                    top->Pos(0) = to.x;
                    top->Pos(1) = to.y;
                    top->Pos(2) = to.z;
                    if (RayCubeIntersect(origin, direction, distance, to, halfSize)) {
                        top->m_scale = (unsigned short)scale;
                        top->m_node = (unsigned short)(branch->m_node + *child);
                        top = StackSpace.Push();
                    }
                    child++;
                }
            }
        }
        branch = StackSpace.Pop();
    }
}

// scAABBtree::FindBranchScale(float, Vector&) const  (OG 0x0050b380, 0xd1 bytes; PS2 0x00370340) -- the half size of
// a branch: `scale` applies only to the axes the tree splits.
void scAABBtree::FindBranchScale(float scale, Vector &out) const
{
    const Vector &half = m_box.m_halfSize;
    switch (m_axisFlags) {
    case 0:
        out = half;
        break;
    case 4:
        out.x = scale * half.x;
        break;
    case 2:
        out.y = scale * half.y;
        break;
    case 1:
        out.z = scale * half.z;
        break;
    case 6:
        out.x = scale * half.x;
        out.y = scale * half.y;
        break;
    case 5:
        out.x = scale * half.x;
        out.z = scale * half.z;
        break;
    case 3:
        out.y = scale * half.y;
        out.z = scale * half.z;
        break;
    case 7:
        out.x = scale * half.x;
        out.y = scale * half.y;
        out.z = scale * half.z;
        break;
    }
}
