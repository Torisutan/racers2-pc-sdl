// ScShape.cpp — scShape teardown (PS2 oracle: scShape.cpp per LR2.MAP: Delete/Reset/GetPmin/GetPmax/Allocate
// all found in scShape.cpp). PC cluster ~0x004f91f0-0x004f96xx, audited BY ADDRESS. scShape owns an scAABBtree
// @+0, an scTerrain @+4, and two heap buffers @+8/@+0xc. Backend: base.

#include "scFileRead.h"    // scShape
#include "ScSphere.h"
#include "MathsConstants.h"
#include "ScSphereCopy.h"
extern void operator delete(void *p);   // 0x004a41b0 engine op-delete

// [inferred] PC clears the binary32 sign bit; PAL uses the scalar ABS operation.
static inline float ShapeAbs(float value)
{
    int magnitude = *(int *)&value & 0x7fffffff;
    return *(float *)&magnitude;
}

// PC 0x004fa2b0, PAL 0x00263420.
int scShape::ShapeBoxRayIntersect(scOBox &box, cCollisionInfo &contact)
{
    int hit = 0;
    const Vector &axis = box.m_axis[0];
    Vector direction = axis;
    direction *= box.m_halfExtent.x;
    contact.dist = 1.0f;
    if (m_numSpheres) {
        scSphere *sphere = m_spheres;
        scSphere *end = sphere + m_numSpheres;
        for (; sphere != end; ++sphere)
            if (sphere->RayIntersect(box.m_centre, direction, contact))
                hit = 1;
    }
    if (m_numBoxes) {
        scOBox *item = m_boxes;
        scOBox *end = item + m_numBoxes;
        for (; item != end; ++item) {
        }
    }
    if (m_tree || m_terrain) {
        if (m_tree) {
            const Vector &half = box.m_halfExtent;
            float extentX = ShapeAbs(axis.x) * half.x + ShapeAbs(box.m_axis[1].x) * half.y + ShapeAbs(box.m_axis[2].x) * half.z;
            float extentY = ShapeAbs(axis.y) * half.x + ShapeAbs(box.m_axis[1].y) * half.y + ShapeAbs(box.m_axis[2].y) * half.z;
            float extentZ = ShapeAbs(axis.z) * half.x + ShapeAbs(box.m_axis[1].z) * half.y + ShapeAbs(box.m_axis[2].z) * half.z;
            Vector max = box.m_centre;
            Vector min = box.m_centre;
            min.x -= extentX;
            min.y -= extentY;
            min.z -= extentZ;
            max.x += extentX;
            max.y += extentY;
            max.z += extentZ;
            if (m_tree->Intersect(min, max) &&
                m_tree->m_mesh.RayIntersect(box.m_centre, direction, contact, scAABBtree::TriList))
                hit = 1;
        }
        if (m_terrain) {
            scSphere bounds;
            bounds.centre = box.m_centre;
            bounds.radius = box.m_halfExtent.x * 0.5f;
            bounds.centre.AddScaled(bounds.radius, axis);
            float length = box.m_halfExtent.x;
            bounds.radiusSquared = length * length;
            if (m_terrain->Intersect(bounds) &&
                m_terrain->m_mesh.RayIntersect(box.m_centre, direction, contact))
                hit = 1;
        }
    }
    return hit;
}

// PC 0x004f9cb0, PAL 0x002629b0.
void scColl::RemoveSpuriousCollisions(cCollisionInfo *contacts, int &count)
{
    int i = 0;
    while (i < count) {
        bool removed = false;
        if (contacts[i].normalSide) {
            bool opposite = false;
            const Vector &normal = contacts[i].normal;
            for (int j = 0; j < count; ++j) {
                if (contacts[j].normalSide)
                    continue;
                const Vector &otherNormal = contacts[j].normal;
                float dot = normal.z * otherNormal.z;
                dot += otherNormal.x * normal.x;
                dot += normal.y * otherNormal.y;
                if (dot < 0.0f) {
                    opposite = true;
                    break;
                }
            }
            if (opposite) {
                for (int j = i; j < count - 1; ++j)
                    contacts[j] = contacts[j + 1];
                --count;
                removed = true;
            }
        }
        if (!removed)
            ++i;
    }
}

// [inferred] Which side of the contact plane the sphere centre lies on; the three contact lists store it the same way.
// Append what one query gathered in `coll` to the contacts of the collision manager; `centre` tells the side of each contact.
// Name [inferred, inlining evidence only]: the block is the same in both queries below, and only as a helper of its own does
// VC6 expand five of the six Dot calls and call the last one, as retail does in both.
static inline void AddContacts(scColl &coll, const Vector &centre)
{
    int i;
    int visited;
    int &count = pCollisionManager->numContacts;
    cCollisionInfo *contacts = pCollisionManager->contacts;
    // PS2 loads the planes once, adds planes, edges and points in this order, and tests the loaded count again below.
    int planes = coll.planeCount;
    int total = planes + coll.edgeCount + coll.pointCount;
    if (total && count + total <= 256) {
        int firstContact = count;
        if (planes) {
            i = 0;
            visited = 0;
            for (; visited < coll.planeCount && i < 16; ++i) {
                if (coll.planeFreeLinks[i] > 16) {
                    contacts[count] = *coll.GetPlaneRecord(i);
                    contacts[count].normalSide = centre.Dot(contacts[count].normal) > contacts[count].hitPoint.Dot(contacts[count].normal);
                    ++count;
                    ++visited;
                }
            }
        }
        if (coll.pointCount) {
            i = 0;
            visited = 0;
            for (; visited < coll.pointCount && i < 32; ++i) {
                if (coll.pointFreeLinks[i] > 32) {
                    contacts[count] = *coll.GetPointRecord(i);
                    contacts[count].normalSide = centre.Dot(contacts[count].normal) > contacts[count].hitPoint.Dot(contacts[count].normal);
                    ++count;
                    ++visited;
                }
            }
        }
        if (coll.edgeCount) {
            i = 0;
            visited = 0;
            for (; visited < coll.edgeCount && i < 32; ++i) {
                scEdge &edge = coll.edges[i];
                if (edge.nextFree0 > 32) {
                    // [inferred, known only from the bytes (owner OK 24.12.2026)]
                    cCollisionInfo *record = coll.GetEdgeRecord(i);
                    if (edge.ComputeDepthAndNormal(coll.box, record)) {
                        contacts[count] = *record;
                        contacts[count].normalSide = centre.Dot(contacts[count].normal) > contacts[count].hitPoint.Dot(contacts[count].normal);
                        ++count;
                    }
                    ++visited;
                }
            }
        }
        int appended = count - firstContact;
        coll.RemoveSpuriousCollisions(&contacts[firstContact], appended);
        count = firstContact + appended;
    }
}

// PC 0x004f97f0, PAL 0x00262280. Append primitive and mesh contacts for one sphere.
int scShape::Intersect(scSphere &sphere)
{
    int hit = 0;
    if (m_numSpheres) {
        scSphere *item = m_spheres;
        scSphere *end = item + m_numSpheres;
        for (; item != end; ++item)
            if (item->Intersect(sphere))
                hit = 1;
    }
    if (m_numBoxes) {
        scOBox *item = m_boxes;
        scOBox *end = item + m_numBoxes;
        for (; item != end; ++item)
            if (item->Intersect(sphere, 0))
                hit = 1;
    }
    if (m_tree || m_terrain) {
        scColl coll;
        int intersects;
        if (m_tree)
            intersects = m_tree->Intersect(sphere, coll);
        else
            intersects = m_terrain->Intersect(sphere, coll);
        if (intersects) {
            hit = 1;
            AddContacts(coll, sphere.centre);
        }
    }
    return hit;
}

// scShape::Intersect(scOBox&)  (OG 0x004f9d50, 0x4b4 bytes; PS2 0x00262b80) -- append the contacts of one box.
int scShape::Intersect(scOBox &box)
{
    int hit = 0;
    if (m_numSpheres) {
        scSphere *item = m_spheres;
        scSphere *end = item + m_numSpheres;
        for (; item != end; ++item)
            if (box.Intersect(*item, 1))
                hit = 1;
    }
    if (m_numBoxes) {
        scOBox *item = m_boxes;
        scOBox *end = item + m_numBoxes;
        for (; item != end; ++item)
            if (item->Intersect(box))
                hit = 1;
    }
    if (m_tree || m_terrain) {
        scColl coll(&box);
        int intersects;
        if (m_tree)
            intersects = m_tree->Intersect(box, coll);
        else
            intersects = m_terrain->Intersect(box, coll);
        if (intersects) {
            hit = 1;
            AddContacts(coll, box.m_centre);
        }
    }
    return hit;
}

// PC 0x004f96a0, PAL 0x00262000. Query each primitive in the relative object frame.
int scShape::Intersect(scShape *other)
{
    int hit = 0;
    if (other->m_numSpheres) {
        scSphere transformed;
        scSphere *sphere = other->m_spheres;
        scSphere *end = sphere + other->m_numSpheres;
        for (; sphere != end; ++sphere) {
            transformed = *sphere;
            transformed.Transform(&pCollisionManager->relativePhysics);
            if (Intersect(transformed))
                hit = 1;
        }
    }
    if (other->m_numBoxes) {
        scOBox transformed;
        scOBox *box = other->m_boxes;
        scOBox *end = box + other->m_numBoxes;
        for (; box != end; ++box) {
            scPhysics *physics = &pCollisionManager->relativePhysics;
            transformed = *box;
            transformed.m_centre *= physics->mat;
            transformed.m_centre += physics->pos;
            transformed.m_axis[0] *= physics->mat;
            transformed.m_axis[1] *= physics->mat;
            transformed.m_axis[2] *= physics->mat;
            if (Intersect(transformed))
                hit = 1;
        }
    }
    return hit;
}

// Delete's `delete m_terrain` / `delete m_tree` use the real non-virtual dtors declared in scFileRead.h
// (~scTerrain 0x004fae20, ~scAABBtree 0x00508ec0): MSVC inlines the scalar delete into dtor call + op-delete.

// FindPowerOfTwo(int)  (OG 0x004f90e0, 0x19 bytes; PS2 0x00261760) -- which power of two x is, or -1 for 0.
int FindPowerOfTwo(int x)
{
    int idx = -1;
    int i = 0;
    do {
        if (x == 1)
            idx = i;
        i++;
        x >>= 1;
    } while (i < 0x20);
    return idx;
}

// scShape::scShape()  (OG 0x004f9100, 0xc bytes; PS2 0x002617a0)
scShape::scShape()
{
    Reset();
}

// scShape::scShape(cTerrain2*)  (OG 0x004f9110, 0x3d; PS2 0x70) -- construct a collision shape over a
// terrain: reset the six fields, allocate the shape with a single terrain slot, reset the owned scTerrain's
// embedded scMesh (@terrain+4), clear the terrain's first field, then hand the cTerrain2 to
// scTerrain::Build. Returns `this` (`mov eax,esi`), and `ret 4` = ONE stack argument.
//
// NAME PINNED WITHOUT USING THE FOLDER, WHICH WOULD HAVE MISLED. The address sits beside rows once named cBoundingBox
// (in a file of their own until 24.12.2026), and the oracle files cBoundingBox under Models.cpp -- neither owns it.
// The class comes from the CALLEES: the first two calls take ecx = this and resolve to scShape::Reset and
// scShape::Allocate, so `this` IS an scShape. LR2.MAP's scShape.cpp then supplies the exact overload --
// it lists BOTH `scShape::scShape()` (0x28) and `scShape::scShape(cTerrain2*)` (0x70), and `ret 4` selects
// the second. The argument type is corroborated by the last callee, scTerrain::Build(cTerrain2*).
scShape::scShape(cTerrain2 *terrain)
{
    Reset();
    Allocate(0, 0, 0, 1);

    m_terrain->Reset();
    m_terrain->Build(terrain);
}

// scShape::Reset()  (OG 0x004f9150, 0x14 bytes; PS2 0x00261840)
void scShape::Reset()
{
    m_tree = 0;
    m_terrain = 0;
    m_spheres = 0;
    m_boxes = 0;
    m_numBoxes = 0;
    m_numSpheres = 0;
}

// GetMinVector(Vector&, const Vector&)  (OG 0x004f9170, 0x3e bytes; LR2.MAP: scShape.cpp, inlined on PS2) -- pull `out` down
// to the smaller of the two in each component.
void GetMinVector(Vector &out, const Vector &v)
{
    if (v.x < out.x)
        out.x = v.x;
    if (v.y < out.y)
        out.y = v.y;
    if (v.z < out.z)
        out.z = v.z;
}

// GetMaxVector(Vector&, const Vector&)  (OG 0x004f91b0, 0x3e bytes; LR2.MAP: scShape.cpp, inlined on PS2)
void GetMaxVector(Vector &out, const Vector &v)
{
    if (v.x > out.x)
        out.x = v.x;
    if (v.y > out.y)
        out.y = v.y;
    if (v.z > out.z)
        out.z = v.z;
}

// scShape::Allocate(int,int,int,int)  (OG 0x004f9490, 0x1b0; PS2 0x00261ce0) -- throw the old parts away and make room for
// the given numbers of spheres and boxes, and for a tree or a terrain if asked for.
void scShape::Allocate(int spheres, int boxes, int tree, int terrain)
{
    Delete();
    if (spheres > 0)
        m_spheres = new scSphere[spheres];
    else
        m_spheres = 0;
    if (boxes > 0)
        m_boxes = new scOBox[boxes];
    else
        m_boxes = 0;
    if (tree)
        m_tree = new scAABBtree;
    else
        m_tree = 0;
    if (terrain)
        m_terrain = new scTerrain;
    else
        m_terrain = 0;
}

// scShape::Delete()  (OG 0x004f9640, 0x5b bytes; PS2 0x261f60) — release the shape's owned resources: destroy
// + op-delete the scTerrain (@+4) then the scAABBtree (@+0), op-delete the two heap buffers (@+8, @+0xc) if
// present, then Reset the six fields. The scalar-delete of each sub-object is split on PC into RealDtor +
// op-delete. Body-confirmed == PS2 scShape::Delete (PS2 renders the buffer frees as delete[] with the alloc-
// header offset + inlines Reset; PC calls plain operator delete + the out-of-line Reset — PC is canonical).
// Statement shape from the PS2 twin (Delete__7scShapeFv 0x261f60): the two owned objects are plain
// delete (the compiler's own null test), the two arrays carry an explicit source null test as well.
void scShape::Delete()
{
    delete m_terrain;
    delete m_tree;
    if (m_spheres)
        delete[] m_spheres;
    if (m_boxes)
        delete[] m_boxes;
    Reset();
}

// scShape::GetPmin() const  (OG 0x004f91f0, 0x14a bytes; PS2 0x00261860) -- the minimum corner of everything the
// shape owns.
Vector scShape::GetPmin() const
{
    Vector out(1e8f, 1e8f, 1e8f);
    int i;
    for (i = 0; i < m_numSpheres; i++) {
        const scSphere &sphere = m_spheres[i];
        Vector corner(sphere.centre.x - sphere.radius, sphere.centre.y - sphere.radius,
                      sphere.centre.z - sphere.radius);
        GetMinVector(out, corner);
    }
    for (i = 0; i < m_numBoxes; i++)
        GetMinVector(out, m_boxes[i].GetPmin());
    if (m_tree)
        GetMinVector(out, m_tree->GetPmin());
    if (m_terrain)
        GetMinVector(out, m_terrain->GetPmin());
    return out;
}

// scShape::GetPmax() const  (OG 0x004f9340, 0x14a bytes; PS2 0x00261aa0) -- the maximum corner of everything the
// shape owns.
Vector scShape::GetPmax() const
{
    Vector out(-1e8f, -1e8f, -1e8f);
    int i;
    for (i = 0; i < m_numSpheres; i++) {
        const scSphere &sphere = m_spheres[i];
        Vector corner(sphere.centre.x + sphere.radius, sphere.centre.y + sphere.radius,
                      sphere.centre.z + sphere.radius);
        GetMaxVector(out, corner);
    }
    for (i = 0; i < m_numBoxes; i++)
        GetMaxVector(out, m_boxes[i].GetPmax());
    if (m_tree)
        GetMaxVector(out, m_tree->GetPmax());
    if (m_terrain)
        GetMaxVector(out, m_terrain->GetPmax());
    return out;
}

// scShape::RayIntersect(const Vector&, const Vector&, cCollisionInfo&)  (OG 0x004fa210, 0x91 bytes;
// PS2 0x002632b0) -- the boxes are not tested.
int scShape::RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info)
{
    int hit = 0;
    for (int i = 0; i < m_numSpheres; i++) {
        if (m_spheres[i].RayIntersect(origin, direction, info))
            hit = 1;
    }
    if (m_tree || m_terrain) {
        int meshHit;
        if (m_tree)
            meshHit = m_tree->RayIntersect(origin, direction, info);
        else
            meshHit = m_terrain->RayIntersect(origin, direction, info);
        if (meshHit)
            return 1;
    }
    return hit;
}
