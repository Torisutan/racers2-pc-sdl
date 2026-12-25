// tests.cpp -- collision, physics and splines beside the original exe. The addresses are those of the ledger in
// racers2-pc-decomp.
#include <math.h>
#include "retail.h"
#include "Maths.h"
#include "BasicRenderer.h"
#include "Bone.h"
#include "CollisionSystem.h"
#include "ScMesh.h"
#include "ScSphere.h"
#include "scFileRead.h"
#include "MobilePhysics.h"
#include "Models.h"
#include "Object.h"
#include "PlatformSpecificAccelerator.h"
#include "RenderGroup.h"
#include "Skeleton.h"
#include "SkinProcess.h"
#include "Spline.h"
#include "ForceObjects.h"
#include "GameControl.h"
#include "LegoCar.h"
#include "LegoRacer.h"
#include "LegoWheel.h"
#include "RaceData.h"
#include "SurfaceManager.h"
#include "Terrain2.h"
#include "WalkerSkeleton.h"
#include "WaterCourses.h"

using namespace retail;

int RayCubeIntersect(const Vector &origin, const Vector &direction, float &distance, const Vector &centre, const Vector &halfSize);

static scCollisionManager manager;

void SetUp() { pCollisionManager = &manager; }

#ifdef WITH_ORIGINAL
void SetUpOriginal()
{
    // The original's own start-up code for the constants of the physics.
    static const unsigned startup[] = { 0x004a5e90, 0x004a5ec0, 0x004a5ef0, 0x004a5f20, 0x004a5f50, 0x004a5f80, 0x004a5fb0,
                                        0x004a5fe0, 0x004a6000, 0x004a6050 };
    for (int i = 0; i < sizeof(startup) / sizeof(startup[0]); i++)
        ((void (*)())startup[i])();

    Var<scCollisionManager *>(0x00679e30) = &manager;
    memcpy(&Var<scList16>(0x006fdfd8), &scAABBtree::TriList, sizeof(scList16));   // both use the same nodes
}
#endif

// ---- structures with pointers: the reference file has only what the tested functions change ----------------------------

static void W(const cCollisionInfo &c)
{
    Whole(&c, sizeof(c));
    W(c.hitPoint), W(c.normal), W(c.normalCopy), W(c.dist), W(c.impulse), W(c.secondHitPoint);
}
static void W(const cPhysicsCollInfo &c) { Whole(&c, sizeof(c)), W(c.v14), W(c.v20); }
static void W(const sPhysicalSurfaceProps &p)
{
    Whole(&p, sizeof(p));
    W(p.m_f00), W(p.m_f04), W(p.m_magnitude), W((int)p.m_surfaceId), W((int)p.m_bit0), W((int)p.m_bit1);
    W((int)p.m_colour.r), W((int)p.m_colour.g), W((int)p.m_colour.b), W((int)p.m_colour.a);
}
static void W(const cMaterialPoint &p) { Whole(&p, sizeof(p)), W(p.m_pos), W(p.m_accel), W(p.m_relPos), W((int)p.f28); }
static void WriteBody(const cMobilePhysics &p)
{
    W((int)(p.m_immobile | p.m_flag1 << 1)), W(p.quat), W(p.pos), W(p.mat), W(p.m_linMomentum), W(p.m_angMomentum), W(p.m_vel), W(p.m_angVel);
    W(p.m_matD8), W(p.m_accumFC), W(p.m_accum108);
}
static void W(const cForceContact &f) { Whole(&f, sizeof(f)), W(f.pts[0]), W(f.pts[1]), W(f.m_force), W(f.m_transform), W((int)f.m_bc); }
static void W(const cLegoWheel &w)
{
    Whole(&w, sizeof(w));
    WriteBody(w), W(w.m_relPos), W(w.m_relQuat), W(w.pts[0]), W(w.pts[1]), W(w.m_force), W(w.m_wheelAngle), W(w.m_f260), W(w.m_suspensionLength);
    W((int)(w.m_contactOwner != 0)), W(w.m_f284), W(w.m_treadVelocity), W((int)w.m_i2ac);
}
static void W(const cLegoCar &c)
{
    Whole(&c, sizeof(c));
    WriteBody(c), W((int)c.flags_214), W(c.f_22c), W(c.f_230), W(c.v_234);
}
static void W(const cWalkerSkeleton &w)
{
    Whole(&w, sizeof(w));
    WriteBody(w), W((int)w.m_skelFlags), W(w.m_surfaceNormal), W((int)w._unk2a8), W(w.m_forwardDir), W(w._unk2f8);
}

// ---- values ------------------------------------------------------------------------------------------------------------

static Vector V(float range) { float x = Size(range), y = Size(range), z = Size(range); return Vector(x, y, z); }

static Vector Unit()
{
    if (kind == 1) {
        static const Vector axes[6] = { Vector(1, 0, 0), Vector(-1, 0, 0), Vector(0, 1, 0), Vector(0, -1, 0), Vector(0, 0, 1), Vector(0, 0, -1) };
        return axes[Below(6)];
    }
    float x, y, z, length;
    do {
        x = Fraction() * 2 - 1, y = Fraction() * 2 - 1, z = Fraction() * 2 - 1;
        length = x * x + y * y + z * z;
    } while (length < 0.01f || length > 1.0f);
    length = 1.0f / sqrtf(length);
    return Vector(x * length, y * length, z * length);
}

static Quaternion UnitQ()
{
    if (kind == 1 && Below(2))
        return Quaternion(Vector(0, 0, 0), 1);
    float a[4], length;
    do {
        length = 0;
        for (int i = 0; i < 4; i++)
            a[i] = Fraction() * 2 - 1, length += a[i] * a[i];
    } while (length < 0.01f);
    length = 1.0f / sqrtf(length);
    return Quaternion(Vector(a[0] * length, a[1] * length, a[2] * length), a[3] * length);
}

static Matrix Rotation(const Quaternion &q)
{
    const float *f = (const float *)&q;   // x, y, z, w
    float x = f[0], y = f[1], z = f[2], w = f[3];
    Matrix m;
    m.m[0] = 1 - 2 * (y * y + z * z), m.m[1] = 2 * (x * y + w * z), m.m[2] = 2 * (x * z - w * y);
    m.m[3] = 2 * (x * y - w * z), m.m[4] = 1 - 2 * (x * x + z * z), m.m[5] = 2 * (y * z + w * x);
    m.m[6] = 2 * (x * z + w * y), m.m[7] = 2 * (y * z - w * x), m.m[8] = 1 - 2 * (x * x + y * y);
    return m;
}

static scOBox Box(float range)
{
    scOBox box;
    box.m_centre = V(range);
    Matrix m = Rotation(UnitQ());
    memcpy(box.m_axis, m.m, 36);
    float x = Fraction(), y = Fraction(), z = Fraction();
    box.m_halfExtent = Vector(0.25f + 2 * x, 0.25f + 2 * y, 0.25f + 2 * z);
    return box;
}

static scSphere Sphere(float range) { Vector centre = V(range); return scSphere(centre, 0.25f + 2 * Fraction()); }

static void Clear(cCollisionInfo &info) { memset((void *)&info, 0, sizeof(info)); info.dist = 1.0f; }

static void ResetManager()
{
    memset((void *)&manager, 0, sizeof(manager.contacts[0]) * 40);
    manager.numContacts = 0;
}
static void WriteManager()
{
    W(manager.numContacts);
    for (int i = 0; i < manager.numContacts; i++) {
        const cCollisionInfo &c = manager.contacts[i];   // the others are not always set; nothing reads the triangle
        W(c.hitPoint), W(c.normal), W(c.normalCopy), W(c.dist);
    }
}

// Eight triangles over sixteen vertices, so that they share some.
static scVertex vertices[16];
static scTriangle triangles[8];
static void MakeTriangles(float range)
{
    for (int i = 0; i < 16; i++) {
        vertices[i].m_a = V(range);
        vertices[i].m_b = Unit();
    }
    for (int i = 0; i < 8; i++) {
        scTriangle &t = triangles[i];
        int a = Below(16), b = (a + 1 + Below(7)) % 16, c = (b + 1 + Below(7)) % 16;
        t.v0 = &vertices[a], t.v1 = &vertices[b], t.v2 = &vertices[c];
        Vector p = t.v1->m_a, q = t.v2->m_a;
        p.x -= t.v0->m_a.x, p.y -= t.v0->m_a.y, p.z -= t.v0->m_a.z;
        q.x -= t.v0->m_a.x, q.y -= t.v0->m_a.y, q.z -= t.v0->m_a.z;
        Vector n(p.y * q.z - p.z * q.y, p.z * q.x - p.x * q.z, p.x * q.y - p.y * q.x);
        float length = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
        t.normal = length > 1e-6f ? Vector(n.x / length, n.y / length, n.z / length) : Vector(0, 1, 0);
        t.planeK = t.normal.x * t.v0->m_a.x + t.normal.y * t.v0->m_a.y + t.normal.z * t.v0->m_a.z;
    }
    pTrianglesArray = triangles;
    Var<scTriangle *>(0x006ff018) = triangles;
}

static scColl &NewColl(scOBox *box = 0)
{
    alignas(scColl) static char memory[sizeof(scColl)];
    scColl &coll = *new ((void *)memory) scColl(box);
    // What the constructor leaves unset is the same everywhere.
    memset((void *)coll.edges, 0x55, sizeof(coll.edges));
    memset(coll.points, 0x55, sizeof(coll.points));
    memset(coll.planes, 0x55, sizeof(coll.planes));
    memset((void *)coll.edgeRecords, 0x55, sizeof(coll.edgeRecords));
    memset((void *)coll.planeRecords, 0x55, sizeof(coll.planeRecords));
    memset((void *)coll.pointRecords, 0x55, sizeof(coll.pointRecords));
    return coll;
}
static int VertexNumber(const scVertex *v) { return v >= vertices && v < vertices + 16 ? (int)(v - vertices) : -1; }
static int TriangleNumber(const scTriangle *t) { return t >= triangles && t < triangles + 8 ? (int)(t - triangles) : -1; }
static void WriteRecord(cCollisionInfo *c) { W(c->hitPoint), W(c->normal), W(c->normalCopy), W(c->dist); }
static void WriteColl(scColl &coll)
{
    Whole(&coll, (int)((const char *)&coll.usedEdges - (const char *)&coll));    // all that the original has
    W(coll.edgeCount), W(coll.pointCount), W(coll.planeCount);
    for (int i = 0; i < 32; i++) {      // a free slot holds the number of the next one instead of an address
        bool edgeUsed = original || coll.IsEdgeUsed(i), pointUsed = original || coll.IsPointUsed(i);
        int v0 = edgeUsed ? VertexNumber(coll.edges[i].v0) : -1, v1 = edgeUsed ? VertexNumber(coll.edges[i].v1) : -1;
        int point = pointUsed ? VertexNumber(coll.points[i].vertex) : -1;
        W(v0), W(v1), W(point);
        if (v0 >= 0)
            WriteRecord(coll.GetEdgeRecord(i));
        if (point >= 0)
            WriteRecord(coll.GetPointRecord(i));
        int plane = i < 16 ? TriangleNumber(coll.planes[i]) : -1;
        W(plane);
        if (plane >= 0)
            WriteRecord(coll.GetPlaneRecord(i));
    }
}

// ---- boxes and spheres -------------------------------------------------------------------------------------------------

TEST(OBox_FindMin) { scOBox b = Box(4); Vector d = Unit(), r; (b MEMBER(0x00505370, &scOBox::FindMin))(d, &r); W(r); }
TEST(OBox_FindMax) { scOBox b = Box(4); Vector d = Unit(), r; (b MEMBER(0x005054d0, &scOBox::FindMax))(d, &r); W(r); }
TEST(OBox_GetPmin) { scOBox b = Box(4); W((b MEMBER(0x00506a30, &scOBox::GetPmin))()); }
TEST(OBox_GetPmax) { scOBox b = Box(4); W((b MEMBER(0x00506b90, &scOBox::GetPmax))()); }
TEST(OBox_GetBoundingSphere)
{
    scOBox b = Box(4);
    scSphere s(Vector(0, 0, 0), 0);
    (b MEMBER(0x005069e0, &scOBox::GetBoundingSphere))(s);
    W(s);
}
TEST(OBox_FindCollisionDepth)
{
    scOBox b = Box(1);
    Vector p = V(2), d = Unit();
    float f = (b MEMBER(0x00506cf0, &scOBox::FindCollisionDepth))(p, d);
    Hit(f != 0);
    W(f);
}
TEST(OBox_IntersectSphere)
{
    ResetManager();
    scOBox b = Box(2);
    scSphere s = Sphere(2);
    int r = (b MEMBER(0x00505630, static_cast<int (scOBox::*)(scSphere &, int)>(&scOBox::Intersect)))(s, Below(2));
    Hit(r);
    W(r);
    WriteManager();
}
TEST(OBox_Overlap)
{
    scOBox a = Box(2), b = Box(2);
    Vector offset, axes[15];
    float overlaps[15] = {};
    memset((void *)axes, 0, sizeof(axes));
    int r = (a MEMBER(0x00505ae0, &scOBox::Overlap))(b, offset, axes, overlaps);
    Hit(r);
    W(r), W(offset), W(axes), W(overlaps);
}
TEST(OBox_FindMinBoxOverlap)
{
    scOBox a = Box(2), b = Box(2);
    Vector offset, axis(0, 0, 0);
    float depth = 0;
    int index = 0;
    int r = (a MEMBER(0x00506580, &scOBox::FindMinBoxOverlap))(b, offset, axis, depth, index);
    Hit(r);
    W(r), W(offset), W(axis), W(depth), W(index);
}
TEST(OBox_IntersectBox)
{
    ResetManager();
    scOBox a = Box(2), b = Box(2);
    int r = (a MEMBER(0x005066f0, static_cast<int (scOBox::*)(scOBox &)>(&scOBox::Intersect)))(b);
    Hit(r);
    W(r);
    WriteManager();
}
TEST(Sphere_Intersect)
{
    ResetManager();
    scSphere a = Sphere(2), b = Sphere(2);
    int r = (a MEMBER(0x00509600, &scSphere::Intersect))(b);
    Hit(r);
    W(r);
    WriteManager();
}
TEST(Sphere_RayIntersect)
{
    scSphere a = Sphere(2);
    Vector origin = V(4), direction = V(6);
    cCollisionInfo info;
    Clear(info);
    int r = (a MEMBER(0x00509760, &scSphere::RayIntersect))(origin, direction, info);
    Hit(r);
    W(r), W(info);
}
TEST(Sphere_FindCollisionDepth)
{
    scSphere a = Sphere(1);
    Vector p = V(2), d = Unit();
    W((a MEMBER(0x00509920, &scSphere::FindCollisionDepth))(p, d));
}
TEST(Sphere_Transform)
{
    scSphere a = Sphere(4);
    scPhysics p;
    p.pos = V(10), p.mat = Rotation(UnitQ());
    (a MEMBER(0x00509a40, &scSphere::Transform))(&p);
    W(a);
}

// ---- triangles ---------------------------------------------------------------------------------------------------------

TEST(Triangle_RayIntersect)
{
    MakeTriangles(4);
    Vector origin = V(4), direction = V(8);
    int hits = 0;
    for (int i = 0; i < 8; i++) {
        cCollisionInfo info;
        Clear(info);
        int r = (triangles[i] MEMBER(0x0050bfd0, &scTriangle::RayIntersect))(origin, direction, info);
        hits |= r;
        W(r), W(info);
    }
    Hit(hits);
}
TEST(Triangle_FindMin)
{
    MakeTriangles(4);
    W(VertexNumber((triangles[0] MEMBER(0x0050c390, &scTriangle::FindMin))(Unit())));
}
TEST(Triangle_FastOverlap)
{
    MakeTriangles(3);
    scOBox b = Box(2);
    sTriBoxOverlapData data[13];
    memset((void *)data, 0, sizeof(data));
    int r = (triangles[0] MEMBER(0x0050cdb0, &scTriangle::FastOverlap))(b, data);
    Hit(r);
    W(r);
    if (r)
        W(data);
}
TEST(Triangle_FastMinAxisOverlap)
{
    MakeTriangles(3);
    scOBox b = Box(2);
    Vector axis(0, 0, 0);
    float depth = 0;
    int index = 0;
    int r = (triangles[0] MEMBER(0x0050cba0, &scTriangle::FastMinAxisOverlap))(b, axis, depth, index);
    Hit(r);
    W(r), W(axis), W(depth), W(index);
}
TEST(Triangle_IntersectBox)
{
    MakeTriangles(3);
    scOBox b = Box(1);
    scColl &coll = NewColl(&b);
    int hits = 0;
    for (int i = 0; i < 8; i++) {
        int r = (triangles[i] MEMBER(0x0050c410, static_cast<int (scTriangle::*)(const scOBox &, scColl &) const>(&scTriangle::Intersect)))(b, coll);
        hits |= r;
        W(r);
    }
    Hit(hits);
    coll.box = 0;
    WriteColl(coll);
}
TEST(Triangle_IntersectSphere)
{
    MakeTriangles(3);
    scSphere s = Sphere(1);
    scColl &coll = NewColl();
    int hits = 0;
    for (int i = 0; i < 8; i++) {
        const Vector &n = triangles[i].normal;
        float distance = n.x * s.centre.x + n.y * s.centre.y + n.z * s.centre.z - triangles[i].planeK;
        if (distance < 0 || distance > s.radius)
            continue;
        int r = (triangles[i] MEMBER(0x0050b4a0, static_cast<int (scTriangle::*)(const scSphere &, float, scColl &) const>(&scTriangle::Intersect)))(s, distance, coll);
        hits |= r;
        W(r);
    }
    Hit(hits);
    WriteColl(coll);
}
TEST(Edge_ComputeDepthAndNormal)
{
    MakeTriangles(3);
    scOBox b = Box(1);
    scEdge edge;
    edge.v0 = triangles[0].v0, edge.v1 = triangles[0].v1;
    edge.triangle = &triangles[0], edge.otherTriangle = Below(2) ? &triangles[1] : 0;
    cCollisionInfo info;
    Clear(info);
    info.hitPoint = V(2);
    int r = (edge MEMBER(0x005071c0, &scEdge::ComputeDepthAndNormal))(&b, &info);
    Hit(r);
    W(r), W(info);
}

// ---- triangle tree -----------------------------------------------------------------------------------------------------

static unsigned short nodes[2048];
static int numNodes;

// A node is a mask of its children and their offsets; a mask of 0 makes a leaf: a count and the sorted triangles.
static int MakeNode(int children, int depth)
{
    int at = numNodes;
    int mask = depth == 0 ? 0 : 1 + Below((1 << children) - 1);
    nodes[numNodes++] = (unsigned short)mask;
    if (mask == 0) {
        int count = numNodes++, n = 0;
        for (int i = 0; i < 8; i++)
            if (Below(3) == 0)
                nodes[numNodes++] = (unsigned short)i, n++;
        nodes[count] = (unsigned short)n;
        return at;
    }
    int first = numNodes, used = 0;
    for (int i = 0; i < children; i++)
        used += mask >> i & 1;
    numNodes += used;
    for (int i = 0; i < used; i++)
        nodes[first + i] = (unsigned short)(MakeNode(children, Below(4) ? depth - 1 : 0) - at);
    return at;
}

static scAABBtree &MakeTree(bool cube = false)
{
    alignas(scAABBtree) static char memory[sizeof(scAABBtree)];
    memset(memory, 0, sizeof(memory));
    scAABBtree &tree = *ObjectAt<scAABBtree>(memory);
    MakeTriangles(3);
    tree.m_mesh.m_triangles = triangles, tree.m_mesh.m_numTriangles = 8;
    tree.m_mesh.m_vertices = vertices, tree.m_mesh.m_numVertices = 16;
    tree.m_box.m_centre = V(1);
    float x = Fraction(), y = Fraction(), z = Fraction();
    tree.m_box.m_halfSize = Vector(3 + x, 3 + y, 3 + z);
    int flat = Below(5);
    if (flat < 3 && !cube)
        (&tree.m_box.m_halfSize.x)[flat] *= 0.0625f;
    tree.GetSubdivisionInfo();
    numNodes = 0;
    MakeNode(tree.m_axisFlags == 7 ? 8 : 4, Below(4));
    tree.m_nodes = nodes, tree.m_numNodes = numNodes;
    return tree;
}

static void WriteList()
{
    const scList16 &list = original ? Var<scList16>(0x006fdfd8) : scAABBtree::TriList;
    W(list.count);
    int next = list.head.next;
    for (int i = 0; i < list.count && next < list.capacity; i++) {
        W((int)list.nodes[next].value);
        next = list.nodes[next].next;
    }
}

TEST(Tree_GetSubdivisionInfo)
{
    scAABBtree &tree = MakeTree();
    memset((void *)tree.m_corners, 0, sizeof(tree.m_corners));
    memset((void *)tree.m_cornerPairs, 0, sizeof(tree.m_cornerPairs));
    for (int i = 0; i < 3; i++) {
        float size = (float)(1 + Below(64)) * 0.125f;
        (&tree.m_box.m_halfSize.x)[i] = kind ? size : size * (1.0f + Fraction());
    }
    (tree MEMBER(0x00508ee0, &scAABBtree::GetSubdivisionInfo))();
    Whole(&tree, sizeof(tree));
    W(tree.m_numCorners), W((int)tree.m_axisFlags), W((int)tree.m_numAxes), W(tree.m_min), W(tree.m_max);
    W(tree.m_corners), W(tree.m_cornerPairs);
}
TEST(Tree_IntersectBounds)
{
    scAABBtree &tree = MakeTree();
    Vector low = V(4), high = low;
    high.x += Fraction() * 3, high.y += Fraction() * 3, high.z += Fraction() * 3;
    int r = (tree MEMBER(0x00509d00, static_cast<int (scAABBtree::*)(const Vector &, const Vector &) const>(&scAABBtree::Intersect)))(low, high);
    Hit(r);
    W(r);
    if (r)
        WriteList();
}
TEST(Tree_IntersectBounds1D)   // GetSubdivisionInfo never sets these three
{
    scAABBtree &tree = MakeTree();
    tree.m_axisFlags = (unsigned int)(1 << Below(3)), tree.m_numCorners = 2;
    numNodes = 0;
    MakeNode(2, Below(4));
    Vector low = V(4), high = low;
    high.x += Fraction() * 3, high.y += Fraction() * 3, high.z += Fraction() * 3;
    tree.m_axisStep[0] = Size(2), tree.m_axisStep[1] = Size(2), tree.m_axisStep[2] = Size(2);
    int r = (tree MEMBER(0x00509d00, static_cast<int (scAABBtree::*)(const Vector &, const Vector &) const>(&scAABBtree::Intersect)))(low, high);
    Hit(r);
    W(r);
    if (r)
        WriteList();
}
TEST(Tree_IntersectBox)
{
    scAABBtree &tree = MakeTree();
    scOBox b = Box(1);
    scColl &coll = NewColl(&b);
    int r = (tree MEMBER(0x00509a90, static_cast<int (scAABBtree::*)(scOBox &, scColl &)>(&scAABBtree::Intersect)))(b, coll);
    Hit(r);
    W(r);
    coll.box = 0;
    WriteColl(coll);
}
TEST(Tree_IntersectSphere)
{
    scAABBtree &tree = MakeTree();
    scSphere s = Sphere(2);
    scColl &coll = NewColl();
    int r = (tree MEMBER(0x00509c40, static_cast<int (scAABBtree::*)(scSphere &, scColl &)>(&scAABBtree::Intersect)))(s, coll);
    Hit(r);
    W(r);
    WriteColl(coll);
}
TEST(Tree_RayIntersect)   // not with a flat tree: there the original uses a half size it has not set
{
    scAABBtree &tree = MakeTree(true);
    Vector origin = V(4), direction = V(8);
    cCollisionInfo info;
    Clear(info);
    int r = (tree MEMBER(0x0050ad20, &scAABBtree::RayIntersect))(origin, direction, info);
    Hit(r);
    W(r), W(info);
    WriteList();
}
TEST(RayCubeIntersect_)
{
    Vector origin = V(4), direction = V(8), centre = V(2);
    float x = Fraction(), y = Fraction(), z = Fraction();
    Vector half(x * 2, y * 2, z * 2);
    float distance = 1.0f;
    int r = At(0x0050ad60, &RayCubeIntersect)(origin, direction, distance, centre, half);
    Hit(r);
    W(r), W(distance);
}

// ---- whole shapes ------------------------------------------------------------------------------------------------------

static scSphere shapeSpheres[3];
static scOBox shapeBoxes[3];
static scShape &MakeShape(bool cube = false)
{
    alignas(scShape) static char memory[sizeof(scShape)];
    memset(memory, 0, sizeof(memory));
    scShape &shape = *ObjectAt<scShape>(memory);
    for (int i = 0; i < 3; i++) {
        shapeSpheres[i] = Sphere(2);
        shapeBoxes[i] = Box(2);
    }
    shape.m_numSpheres = Below(4), shape.m_numBoxes = Below(4);
    shape.m_spheres = shapeSpheres, shape.m_boxes = shapeBoxes;
    if (Below(2))
        shape.m_tree = &MakeTree(cube);
    ResetManager();
    return shape;
}
TEST(Shape_IntersectSphere)
{
    scShape &shape = MakeShape();
    scSphere s = Sphere(2);
    int r = (shape MEMBER(0x004f97f0, static_cast<int (scShape::*)(scSphere &)>(&scShape::Intersect)))(s);
    Hit(r);
    W(r);
    WriteManager();
}
TEST(Shape_IntersectBox)
{
    scShape &shape = MakeShape();
    scOBox b = Box(2);
    int r = (shape MEMBER(0x004f9d50, static_cast<int (scShape::*)(scOBox &)>(&scShape::Intersect)))(b);
    Hit(r);
    W(r);
    WriteManager();
}
TEST(Shape_RayIntersect)
{
    scShape &shape = MakeShape(true);
    Vector origin = V(4), direction = V(8);
    cCollisionInfo info;
    Clear(info);
    int r = (shape MEMBER(0x004fa210, &scShape::RayIntersect))(origin, direction, info);
    Hit(r);
    W(r), W(info);
}
TEST(Shape_ShapeBoxRayIntersect)
{
    scShape &shape = MakeShape();
    scOBox b = Box(2);
    b.m_halfExtent.x *= 4;
    cCollisionInfo info;
    Clear(info);
    int r = (shape MEMBER(0x004fa2b0, &scShape::ShapeBoxRayIntersect))(b, info);
    Hit(r);
    W(r), W(info);
}
TEST(Shape_GetPmin) { scShape &shape = MakeShape(); W((shape MEMBER(0x004f91f0, &scShape::GetPmin))()); }
TEST(Shape_GetPmax) { scShape &shape = MakeShape(); W((shape MEMBER(0x004f9340, &scShape::GetPmax))()); }

// ---- what a collision does ---------------------------------------------------------------------------------------------

struct Body {
    Vector linear, angular;
    Matrix inertia;
    cPhysicsCollInfo info;
    Body()
    {
        linear = V(500), angular = V(200);
        Matrix r = Rotation(UnitQ());
        float x = Fraction(), y = Fraction(), z = Fraction();
        Vector d(0.001f + x * 0.1f, 0.001f + y * 0.1f, 0.001f + z * 0.1f);
        for (int row = 0; row < 3; row++)
            for (int col = 0; col < 3; col++)
                inertia.m[row * 3 + col] = r.m[row] * d.x * r.m[col] + r.m[3 + row] * d.y * r.m[3 + col] + r.m[6 + row] * d.z * r.m[6 + col];
        memset((void *)&info, 0, sizeof(info));
        info.linearMomentum = &linear, info.angularMomentum = &angular, info.inverseInertia = &inertia;
        info.inverseMass = 1.0f / (1.0f + 500.0f * Fraction()), info.restitution = Fraction();
    }
    void Write() { W(info.v14), W(info.v20), W(linear), W(angular); }
};
static cCollisionInfo Contact()
{
    cCollisionInfo info;
    Clear(info);
    info.hitPoint = V(3), info.secondHitPoint = V(3), info.normal = Unit(), info.impulse = V(30);
    info.normalCopy = Below(4) ? info.normal : Unit();
    info.dist = Fraction();
    return info;
}
TEST(TrackCollisionImpulse)
{
    Body a;
    cCollisionInfo info = Contact();
    At(0x004fc050, &cCollisionPhysics::TrackCollisionImpulse)(a.info, info);
    Hit(a.info.v14.x != 0 || a.info.v14.y != 0);
    a.Write();
    W(info);
}
TEST(ObjectCollisionImpulse)
{
    Body a, b;
    cCollisionInfo info = Contact();
    At(0x004fc1f0, &cCollisionPhysics::ObjectCollisionImpulse)(a.info, b.info, info);
    Hit(a.info.v14.x != 0 || a.info.v14.y != 0);
    a.Write(), b.Write();
    W(info);
}

// ---- moving bodies -----------------------------------------------------------------------------------------------------

static cObject &Owner()
{
    alignas(cObject) static char memory[1024];
    memset(memory, 0, sizeof(memory));
    return *ObjectAt<cObject>(memory);
}
static cMobilePhysics &MakePhysics(void *memory, cObject *owner)
{
    static sInitMobilePhysics init(sInitAtomPhysics(Vector(0, 0, 0), Quaternion(Vector(0, 0, 0), 1), 0.5f, 0.5f, 0), 1, MatDiag(1, 1, 1));
    init.pos = V(100), init.quat = UnitQ();
    init.mass = 1.0f + Fraction() * 1000;
    float x = Fraction(), y = Fraction(), z = Fraction();
    init.inertia = MatDiag(1 + x * 200, 1 + y * 200, 1 + z * 200);
    cMobilePhysics &p = *new (memory) cMobilePhysics(owner, &init);
    p.m_physGroup = p.m_98 = 100;
    float scale = Below(8) ? 20 * init.mass : 500 * init.mass;
    p.m_linMomentum = V(scale), p.m_angMomentum = V(Below(8) ? 200.0f : 50000.0f);
    p.m_accumFC = V(1000), p.m_accum108 = V(1000);
    p.m_vel = V(20), p.m_angVel = V(10);
    return p;
}
static cMobilePhysics &MakeMobile(int which)
{
    alignas(cMobilePhysics) static char memory[2][sizeof(cMobilePhysics)];
    memset(memory[which], 0, sizeof(memory[which]));
    return MakePhysics(memory[which], &Owner());
}
static void WriteMobile(const cMobilePhysics &p) { Whole((const char *)&p + 8, sizeof(p) - 8), WriteBody(p); }   // without the pointers in front

TEST(Physics_constants)
{
    W(original ? Var<float>(0x005790d0) : cAtomPhysics::PhysicsDeltaTime);
    W(original ? Var<float>(0x00579114) : cAtomPhysics::PhysicsDeltaMS);
    W(original ? Var<float>(0x00579128) : cAtomPhysics::Physics30FPSRatio);
    W(original ? Var<float>(0x005790d8) : cMobilePhysics::MaxPhysicsAngSpeed);
    W(original ? Var<float>(0x00579124) : cMobilePhysics::MaxPhysicsAngSpeedSq);
    W(original ? Var<float>(0x005790dc) : cMobilePhysics::MaxPhysicsSpeedSq);
    W(original ? Var<float>(0x005790cc) : cMobilePhysics::AccelDueToGravity);
    W(original ? Var<float>(0x00579118) : cMobilePhysics::PhysicsDampingConst);
    W(original ? Var<float>(0x005790d4) : cMobilePhysics::DeltaTime);
}
TEST(Mobile_StoreCurrentInvI) { cMobilePhysics &p = MakeMobile(0); (p MEMBER(0x004a6480, &cMobilePhysics::StoreCurrentInvI))(); WriteMobile(p); }
TEST(Mobile_UpdateVelAndw) { cMobilePhysics &p = MakeMobile(0); (p MEMBER(0x004a64c0, &cMobilePhysics::UpdateVelAndw))(); WriteMobile(p); }
TEST(Mobile_StandardPreparePhysics)
{
    cMobilePhysics &p = MakeMobile(0);
    p.m_immobile = Below(8) == 0;
    W((p MEMBER(0x004a6620, &cMobilePhysics::StandardPreparePhysics))());
    WriteMobile(p);
}
TEST(Mobile_StandardUpdatePhysics)
{
    cMobilePhysics &p = MakeMobile(0);
    int r = (p MEMBER(0x004a67b0, &cMobilePhysics::StandardUpdatePhysics))();
    Hit(r);
    W(r);
    WriteMobile(p);
}
TEST(Mobile_60Steps)   // a second of the game: differences would add up
{
    cMobilePhysics &p = MakeMobile(0);
    for (int i = 0; i < 60; i++) {
        (p MEMBER(0x004a6620, &cMobilePhysics::StandardPreparePhysics))();
        (p MEMBER(0x004a67b0, &cMobilePhysics::StandardUpdatePhysics))();
    }
    WriteMobile(p);
}
TEST(Mobile_TryToSleep)
{
    cMobilePhysics &p = MakeMobile(0);
    p.m_vel = V(0.4f), p.m_angVel = V(5);
    (p MEMBER(0x004a6a60, &cMobilePhysics::TryToSleep))();
    Hit((int)p.m_flag1);
    WriteMobile(p);
}
TEST(MoveEmbeddedMobiles)
{
    cMobilePhysics &a = MakeMobile(0), &b = MakeMobile(1);
    cCollisionInfo info = Contact();
    At(0x004fc580, &cCollisionPhysics::MoveEmbeddedMobiles)(&a, &b, info);
    WriteMobile(a), WriteMobile(b);
}
TEST(MoveEmbeddedObject)
{
    cMobilePhysics &a = MakeMobile(0);
    cCollisionInfo info = Contact();
    At(0x004fc680, &cCollisionPhysics::MoveEmbeddedObject)(&a, info);
    WriteMobile(a);
}
TEST(Quaternion_CreateDirectionOri)
{
    Vector a = Unit(), b = Unit();
    Quaternion q(Vector(0, 0, 0), 1);
    (q MEMBER(0x004a5910, &Quaternion::CreateDirectionOri))(a, b, Below(3));
    W(q), W(b);
}

// ---- splines -----------------------------------------------------------------------------------------------------------

static cSpline &MakeSpline()
{
    alignas(cSpline) static char memory[sizeof(cSpline)], cubic[sizeof(cCubicSpline)];
    static cSplSection sections[6];
    memset(memory, 0, sizeof(memory));
    cSpline &s = *ObjectAt<cSpline>(memory);
    for (int i = 0; i < 6; i++) {
        sections[i].a = V(100), sections[i].b = Unit();
        sections[i].m_length = 0, sections[i].m_straight = Below(4) == 0;
    }
    s.m_sections = sections, s.m_numSections = 2 + Below(5), s.m_closed = Below(2);
    s.m_tension = Fraction(), s.m_cachedSection = -1;
    s.m_cubic = new ((void *)cubic) cCubicSpline(Below(3), s.m_tension);
    return s;
}
TEST(CubicSpline_CreateBasisMatrix)
{
    cCubicSpline c(0, 0);
    memset((void *)&c, 0, sizeof(c));
    c.m_type = Below(4), c.m_tension = Fraction();
    (c MEMBER(0x004d1610, &cCubicSpline::CreateBasisMatrix))();
    (c MEMBER(0x004d17d0, &cCubicSpline::CreateFirstDerivative))();
    W(c);
}
TEST(Spline_GetPoint) { cSpline &s = MakeSpline(); int n = Below(s.m_numSections - 1); Vector r(0, 0, 0); (s MEMBER(0x004d0f60, &cSpline::GetPoint))(r, n, Fraction()); W(r); }
TEST(Spline_GetDirection) { cSpline &s = MakeSpline(); int n = Below(s.m_numSections - 1); Vector r(0, 0, 0); (s MEMBER(0x004d11c0, &cSpline::GetDirection))(r, n, Fraction()); W(r); }
TEST(Spline_GetNormal) { cSpline &s = MakeSpline(); int n = Below(s.m_numSections - 1); Vector r(0, 0, 0); (s MEMBER(0x004d1390, &cSpline::GetNormal))(r, n, Fraction()); W(r); }
TEST(Spline_UpdateNormal) { Vector d = V(3), n = Unit(); At(0x004d1800, &cSpline::UpdateNormal)(d, &n); W(n); }
TEST(Spline_LengthAndPointAtDistance)
{
    cSpline &s = MakeSpline();
    float length = (s MEMBER(0x004d1a20, &cSpline::CalculateSplineLength))();
    W(length);
    for (int i = 0; i < s.m_numSections; i++)
        W(s.m_sections[i]);
    Vector r(0, 0, 0);
    int section = 0;
    W((s MEMBER(0x004d1d90, &cSpline::GetPointAtDistance))(r, Fraction() * length, section));
    W(r), W(section);
}

struct SurfaceManager : cSurfaceManagerBase {   // eight kinds of ground
    sPhysicalSurfaceProps props[8];
    SurfaceManager() : cSurfaceManagerBase(0) {}
    sPhysicalSurfaceProps *GetpSurface(int index) { return &props[index & 7]; }
    void CheatMode_RallySurfaces() {}
};
static void MakeSurfaces()
{
    static SurfaceManager surfaces;
    cSurfaceManagerBase::pSurfaceManager = Var<cSurfaceManagerBase *>(0x006843dc) = &surfaces;
    for (int i = 0; i < 8; i++) {
        sPhysicalSurfaceProps &p = surfaces.props[i];
        p.m_f00 = Fraction() * 2, p.m_f04 = Fraction(), p.m_magnitude = Fraction();
        p.m_colour.r = (unsigned char)Below(256), p.m_colour.g = (unsigned char)Below(256), p.m_colour.b = (unsigned char)Below(256), p.m_colour.a = (unsigned char)Below(256);
        p.m_surfaceId = Below(8) ? (short)Below(20) : 100, p.m_bit0 = (unsigned int)Below(2) & 1, p.m_bit1 = (unsigned int)Below(2) & 1;
    }
}

// ---- forces, wheels and cars -------------------------------------------------------------------------------------------
// The functions here call virtual functions only on the physics part of an object. So an object is zeroed memory of its size
// with a real cMobilePhysics inside.

template <class T> static T &Zeroed(int which = 0)
{
    alignas(T) static char memory[2][sizeof(T)];
    memset(memory[which], 0, sizeof(T));
    return *ObjectAt<T>(memory[which]);
}
#ifndef _MSC_VER
template <class T> static void StopBody(T *object) { object->cMobilePhysics::ZeroKineticEnergy(); }
#endif
template <class T> static T &MakeObject(int which = 0)
{
    T &object = Zeroed<T>(which);
#ifndef _MSC_VER
    // A wheel stops itself through ZeroKineticEnergy. Visual C++ finds it in the table of the physics part, so here that is the one of
    // cMobilePhysics, as with the original; other compilers look in the table at the start of the object, which gets it everywhere.
    typedef void (*Function)(T *);
    static Function table[64];
    for (Function &function : table)
        function = StopBody<T>;
    Function *start = table;
    memcpy((void *)&object, &start, sizeof(start));
#endif
    object.m_physics = &MakePhysics((void *)static_cast<cMobilePhysics *>(&object), &object);
    return object;
}
static cAtomPhysics &MakeGround()   // does not move
{
    alignas(cAtomPhysics) static char memory[sizeof(cAtomPhysics)];
    static sInitAtomPhysics init(Vector(0, 0, 0), Quaternion(Vector(0, 0, 0), 1), 0, 0, 0);
    cObject &owner = Zeroed<cObject>();
    init.pos = V(10), init.quat = UnitQ(), init.f50 = Fraction(), init.m_restitution = Fraction();
    memset(memory, 0, sizeof(memory));
    cAtomPhysics &p = *new ((void *)memory) cAtomPhysics(&owner, &init);
    owner.m_physics = &p;
    return p;
}
static void MakePoints(cPassiveForceObject &force, cAtomPhysics *a, cAtomPhysics *b, float reach)
{
    cAtomPhysics *bodies[2] = { a, b };
    for (int i = 0; i < 2; i++) {
        cMaterialPoint &p = force.pts[i];
        p.m_body = bodies[i];
        p.m_pos = V(reach), p.m_accel = V(20), p.m_relPos = V(reach);
        p.f28 = !bodies[i]->IsMobile(0);
    }
}

TEST(MaterialPoint)
{
    cMobilePhysics &body = MakeMobile(0);
    cForceContact &force = Zeroed<cForceContact>();
    MakePoints(force, Below(8) ? &body : &MakeGround(), &body, 3);
    cMaterialPoint &p = force.pts[0];
    Vector r;
    (p MEMBER(0x004cdec0, &cMaterialPoint::CacheWorldRelPos))(), W(p);
    (p MEMBER(0x004cdff0, &cMaterialPoint::CacheAccelVec))(), W(p);
    (p MEMBER(0x004cde60, &cMaterialPoint::GetWorldPos))(r), W(r);
    (p MEMBER(0x004cdf10, &cMaterialPoint::GetWorldVel))(r), W(r);
    (p MEMBER(0x004ce1c0, &cMaterialPoint::GetWorldAcceleration))(r), W(r);
    Matrix m;
    (p MEMBER(0x004ce300, &cMaterialPoint::GetEffectiveInvMassMatrix))(m), W(m);
}
TEST(Force_SetupContactPoints)
{
    cMobilePhysics &a = MakeMobile(0), &b = MakeMobile(1);
    cForceContact &force = Zeroed<cForceContact>();
    cCollisionInfo info = Contact();
    info.bodyA = &a, info.bodyB = Below(2) ? &b : &MakeGround();
    info.secondHitPoint = V(100);
    (force MEMBER(0x004cdb00, &cPassiveForceObject::SetupContactPoints))(&info);
    W(force.pts[0]), W(force.pts[1]);
}
TEST(ForceContact)
{
    cMobilePhysics &a = MakeMobile(0), &b = MakeMobile(1);
    cForceContact &force = Zeroed<cForceContact>();
    cAtomPhysics *other = Below(2) ? &b : &MakeGround();
    MakePoints(force, &a, other, 3);
    force.normal = Unit();
    a.f50 = Fraction(), b.f50 = Fraction();
    a.m_vel = V(1), b.m_vel = V(1);
    b.pos = a.pos;
    VIRTUAL(0x004fba30, force, cForceContact, PreparePhysics)();
    W(force);
    W(VIRTUAL(0x004fbab0, force, cForceContact, UpdatePhysics)());
    Hit(force.m_force.x != 0);
    W(force), WriteMobile(a), WriteMobile(b);
    VIRTUAL(0x004fbab0, force, cForceContact, UpdatePhysics)();
    W(force), WriteMobile(a), WriteMobile(b);
}

static cLegoCar &MakeCar(int which = 0)
{
    cLegoCar &car = MakeObject<cLegoCar>(which);
    cLegoRacer &racer = Zeroed<cLegoRacer>(which);
    static sPhysicalSurfaceProps props[2];
    car.racer = &racer;
    car.m_surfaceProps = &props[which];
    props[which].m_f00 = Fraction() * 2, props[which].m_bit0 = props[which].m_bit1 = 0;
    racer.m_driveAndBrakeScale = Fraction() * 2, racer.m_gripLoss = Fraction(), racer.m_shieldTexture = -1;
    car.m_f18c = Size(20000), car.m_f190 = Size(0.7f), car.m_f194 = Size(3000);
    car.f_21c = Fraction() * 4;
    car.m_motionLock = Below(4) ? 0 : 8;
    car.m_vel = V(40);
    return car;
}
static cLegoWheel &MakeWheel(cLegoCar &car)
{
    cLegoWheel &w = MakeObject<cLegoWheel>();
    w.m_objParent = w.m_requestedParent = &car;
    w.m_steerScale = Below(2) ? 1.0f : 0.0f, w.m_brakeTorqueScale = Fraction(), w.m_engineTorqueScale = Fraction();
    w.m_suspensionAxis = Vector(0, 1, 0), w.m_axleAxis = Vector(1, 0, 0);
    if (kind == 2)
        w.m_suspensionAxis = Unit(), w.m_axleAxis = Unit();
    w.m_radius = 0.2f + Fraction(), w.m_restLength = 0.1f + Fraction() * 0.5f;
    w.m_springRate = -50000.0f * Fraction(), w.m_springDamping = -7000.0f * Fraction();
    w.m_tyreGrip = Fraction() * 4, w.m_invWheelInertia = Fraction() * 0.05f, w.m_forceLeverScale = Fraction();
    w.m_i238 = 0x10 << Below(4);
    w.m_contactNormal = Unit(), w.m_contactDistance = Fraction();
    w.m_wheelAngle = Fraction() * 6, w.m_f260 = Size(150);
    w.m_suspensionLength = Fraction(), w.m_wheelOffset = V(3);
    w.m_grounded = Below(2), w.m_contactAge = Below(20);
    w.m_tyreMarks.handle = w.m_tyreMarks.iceHandle = -1;
    return w;
}

TEST(Car_Torque)
{
    cLegoCar &car = MakeCar();
    float gas = Size(2), speed = Size(100);
    W(((cCar &)car MEMBER(0x004c7fd0, &cCar::GetEngineTorque))(gas, speed));
    W(((cCar &)car MEMBER(0x004c8010, &cCar::GetSteerAngle))(Size(2)));
    W(((cCar &)car MEMBER(0x004c8020, &cCar::GetBrakeTorqueMagnitude))(Size(2)));
    W((car MEMBER(0x00444d70, &cLegoCar::GetSurfaceGrip))());
}
TEST(Wheel_GetWheelDirection)
{
    cLegoWheel &w = MakeWheel(MakeCar());
    Quaternion q;
    ((cWheel &)w MEMBER(0x004cd2d0, &cWheel::GetWheelDirection))(q, Below(2));
    W(q);
}
TEST(Wheel_MoveTheWheel)
{
    cLegoWheel &w = MakeWheel(MakeCar());
    float time = Fraction(), torque = Size(3000);
    ((cWheel &)w MEMBER(0x004cd3e0, &cWheel::MoveTheWheel))(time, torque);
    W(w);
}
TEST(LegoWheel_MoveTheWheel)
{
    cLegoWheel &w = MakeWheel(MakeCar());
    float time = Fraction(), torque = Size(3000);
    (w MEMBER(0x0044c750, &cLegoWheel::MoveTheWheel))(time, torque);
    W(w);
}
TEST(LegoWheel_UpdatePhysics)
{
    alignas(sRaceData) static char race[sizeof(sRaceData)];   // without a terrain
    gpRaceData = Var<sRaceData *>(0x0053e3c0) = ObjectAt<sRaceData>(race);
    cLegoCar &car = MakeCar();
    cLegoWheel &w = MakeWheel(car);
    cObject *otherObject = &MakeObject<cGeneralMobile>();
    cAtomPhysics *ground = Below(4) ? &MakeGround() : otherObject->m_physics;
    MakeSurfaces();
    ground->f58 = Below(8);
    car.racer->m_surfaceFX.m_surfaceId = (short)Below(20);
    if (Below(2))
        MakePoints(w, ground, car.m_physics, 3);
    else
        MakePoints(w, car.m_physics, ground, 3);
    // The contact is about where the wheel touches the ground, and mostly below it.
    Vector mount = w.m_wheelOffset, up = w.m_suspensionAxis;
    mount *= *car.MobilePhysics()->GetRotationMat(), up *= *car.MobilePhysics()->GetRotationMat();
    mount += *car.MobilePhysics()->GetPosition();
    mount.AddScaled(-2.0f * Fraction() * w.m_restLength, up);
    cMaterialPoint &point = w.pts[w.pts[0].m_body == car.m_physics];
    if (point.f28)
        point.m_pos = mount;
    if (Below(8))
        w.m_contactNormal = up;
    if (Below(16))
        car.m_i1b4 = 0xf0;
    car.m_killMotionTime = Below(8) ? 0.0f : 1.0f;
    W(VIRTUAL(0x0044b3d0, w, cLegoWheel, UpdatePhysics)());
    Hit(w.m_force.x != 0);
    W(w), W(car), Whole(car.racer, sizeof(cLegoRacer)), W(car.racer->m_surfaceFX);
}
TEST(LegoCar_CollisionCallBack)
{
    alignas(sRaceData) static char race[sizeof(sRaceData)];
    gpRaceData = Var<sRaceData *>(0x0053e3c0) = ObjectAt<sRaceData>(race);
    static const int modes[] = { 0, 1, 5, 6, 7 };
    gpRaceData->m_gameMode = modes[Below(5)];
    gTheGameManager.m_gameMode = Var<int>(0x00554450) = Below(5);
    cLegoCar &car = MakeCar();
    cMobilePhysics &other = MakeMobile(0);
    cCarShellManager &shell = Zeroed<cCarShellManager>();
    car.shellManager = &shell;
    shell.m_shellSize = 0.5f + Fraction() * 6;
    MakeSurfaces();
    cCollisionInfo info = Contact();
    cAtomPhysics *second = Below(2) ? &other : &MakeGround();
    info.bodyA = Below(2) ? car.m_physics : second;
    info.bodyB = info.bodyA == second ? car.m_physics : second;
    info.impulse = V(100);
    car.f_220 = Fraction(), car.f_22c = Below(8) ? 0.0f : 0.1f;
    cPhysicsCollInfo coll;
    memset((void *)&coll, 0, sizeof(coll));
    coll.v14 = V(100), coll.v20 = V(100);
    VIRTUAL(0x00444a00, car, cLegoCar, CollisionCallBack)(&info, coll);
    Hit(car.f_230 != 0);
    W(coll), W(car);
}

TEST(Walker_Move)
{
    cWalkerSkeleton &w = MakeObject<cWalkerSkeleton>();
    w.m_rootMove = Below(16) ? V(1) : V(0.02f);
    w._unk2a8 = Below(256), w._unk2f4 = Fraction() * 3, w._unk2f8 = Below(4) ? 0.0f : Size(0.1f);
    w.m_surfaceNormal = Unit(), w.m_forwardDir = Unit(), w.m_unk2c4 = Unit();
    if (fabsf(w.m_forwardDir.x * w.m_unk2c4.x + w.m_forwardDir.y * w.m_unk2c4.y + w.m_forwardDir.z * w.m_unk2c4.z) > 0.99f)
        w.m_unk2c4 = Vector(w.m_forwardDir.y, w.m_forwardDir.z, w.m_forwardDir.x);   // the original uses unset values if they are the same
    w.m_seed2e8.value = Below(2);
    float time = Fraction() * 5;
    (w MEMBER(0x004525b0, &cWalkerSkeleton::MoveWalkerSkeleton))(time, Below(4));
    Hit(w.m_accumFC.x != 0);
    W(w);
}

TEST(WaterCourse_GetBezierPoint)
{
    cWaterCourse &course = Zeroed<cWaterCourse>();
    sInitWaterCourse &init = Zeroed<sInitWaterCourse>();
    init.count = 2 + Below(5);
    for (int i = 0; i < init.count; i++)
        init.points[i].pos = V(100), init.points[i].width = Fraction() * 20;
    Vector pos;
    float width;
    (course MEMBER(0x00501460, &cWaterCourse::GetBezierPoint))(init, pos, width, Fraction());
    W(pos), W(width);
}

// ---- the terrain -------------------------------------------------------------------------------------------------------

static cTerrain2 &MakeTerrain()   // 33 x 33 points in 4 x 4 grids
{
    enum { POINTS = 33, GRIDS = 4, SPAN = 9 };
    static sHMapPoint map[POINTS * POINTS], points[GRIDS * GRIDS][SPAN * SPAN];
    static sGridInfo grids[GRIDS * GRIDS];
    cTerrain2 &t = Zeroed<cTerrain2>();
    static sInitAtomPhysics init(Vector(0, 0, 0), Quaternion(Vector(0, 0, 0), 1), 0, 0, 0);
    init.pos = Below(2) ? Vector(0, 0, 0) : V(100);
    init.quat = Below(2) ? Quaternion(Vector(0, 0, 0), 1) : UnitQ();
    t.m_physics = new ((void *)static_cast<cAtomPhysics *>(&t)) cAtomPhysics(&t, &init);
    float scaleX = Fraction(), scaleY = Fraction(), scaleZ = Fraction();
    t.m_scale = Vector(1 + scaleX * 3, 0.001f + scaleY * 0.01f, 1 + scaleZ * 3);
    t.m_invScale = Vector(1 / t.m_scale.x, 1 / t.m_scale.y, 1 / t.m_scale.z);
    t.m_dimX = t.m_dimZ = POINTS;
    t.m_centerX = t.m_centerZ = (POINTS - 1) / 2;
    t.m_gridRows = t.m_gridCols = GRIDS, t.m_numGrids = GRIDS * GRIDS;
    t.m_gridSpanX = t.m_gridSpanZ = SPAN;
    t.m_grids = grids, t.m_heightMap = map;
    t.m_minHeight = Below(1000), t.m_maxHeight = 1000 + Below(4000);
    memset((void *)grids, 0, sizeof(grids)), memset(map, 0, sizeof(map));
    int rough = 1 + Below(2000);
    for (int i = 0; i < POINTS * POINTS; i++) {
        map[i].height = (unsigned short)(1000 + Below(rough));
        for (int k = 0; k < 3; k++)
            map[i].normal[k] = (signed char)(Below(255) - 127);
        map[i].hollow = Below(16) == 0;
        map[i].weight0 = (unsigned int)Below(16) & 0xf, map[i].weight1 = (unsigned int)Below(16) & 0xf, map[i].weight2 = (unsigned int)Below(16) & 0xf, map[i].weight3 = (unsigned int)Below(16) & 0xf;
    }
    for (int g = 0; g < GRIDS * GRIDS; g++) {
        sGridInfo &grid = grids[g];
        grid.originX = (short)(g / GRIDS * (SPAN - 1)), grid.originZ = (short)(g % GRIDS * (SPAN - 1));
        grid.mip[0].points = points[g], grid.mip[0].width = grid.mip[0].height = SPAN;
        for (int z = 0; z < SPAN; z++)
            for (int x = 0; x < SPAN; x++)
                points[g][z * SPAN + x] = map[(grid.originZ + z) * POINTS + grid.originX + x];
        for (int k = 0; k < 4; k++)
            grid.terrainLayers[k] = (signed char)(Below(4) ? k : -1);
    }
    return t;
}
static Vector OnTerrain(const cTerrain2 &t)   // in the terrain's own axes
{
    float x = Size(18) * t.m_scale.x, z = Size(18) * t.m_scale.z;
    return Vector(x, (float)(1000 + Below(2000)) * t.m_scale.y, z);
}

TEST(Terrain_Lookups)
{
    cTerrain2 &t = MakeTerrain();
    int a = Below(33), b = Below(33);
    W((int)((t MEMBER(0x004cb680, &cTerrain2::GetHeightMapGrid))(a, b) - t.m_grids));
    W((int)(t MEMBER(0x004cb630, &cTerrain2::GetHeightmapPoint))(a, b)->height);
    Vector v;
    (t MEMBER(0x004ca630, &cTerrain2::GetVertexPos))(a, b, (unsigned short)Next(), v), W(v);
    (t MEMBER(0x004c9260, &cTerrain2::CalcSurfaceNormal))(v, a, b), W(v);
    W((t MEMBER(0x004c4140, &cTerrain2::GetPmin))()), W((t MEMBER(0x004c41a0, &cTerrain2::GetPmax))());
    Vector corners[4];
    memset((void *)corners, 0, sizeof(corners));
    a = Below(36) - 2, b = Below(36) - 2;
    W((t MEMBER(0x004c3f40, &cTerrain2::GetCornerPoints))(a, b, corners)), W(corners);
    int area[4] = {};
    Vector centre = OnTerrain(t);
    W((t MEMBER(0x004c4d30, &cTerrain2::GetTerrainCoverage))(centre, Fraction() * 8, area[0], area[1], area[2], area[3]));
    W(area);
}
TEST(Terrain_GetSurfacePropsAtPos)
{
    cTerrain2 &t = MakeTerrain();
    MakeSurfaces();
    for (int i = 0; i < 16; i++)
        t.m_surfaceIds[i] = Below(8);
    Vector p = OnTerrain(t);
    p *= *t.cAtomPhysics::GetRotationMat(), p += *t.cAtomPhysics::GetPosition();
    sPhysicalSurfaceProps out;
    VIRTUAL(0x004cb6d0, t, cTerrain2, GetSurfacePropsAtPos)(out, p, Fraction() * 4);
    W(out);
}
TEST(Terrain_GetSupportPoint)
{
    cTerrain2 &t = MakeTerrain();
    Vector p = OnTerrain(t), support(0, 0, 0), normal(0, 0, 0);
    p *= *t.cAtomPhysics::GetRotationMat(), p += *t.cAtomPhysics::GetPosition();
    int r = (t MEMBER(0x004c4200, &cTerrain2::GetSupportPoint))(p, support, normal);
    Hit(r);
    W(r), W(support), W(normal);
}
static scTerrain &MakeCollisionTerrain()
{
    static scTerrain &terrain = *new scTerrain;
    cTerrain2 &t = MakeTerrain();
    if (!terrain.m_mesh.m_vertices)
        terrain.Build(&t);
    memset((void *)terrain.m_mesh.m_vertices, 0, 0x5a * sizeof(scVertex));
    memset((void *)terrain.m_mesh.m_triangles, 0, 0x90 * sizeof(scTriangle));
    manager.numContacts = 0;
    return terrain;
}
TEST(Terrain_BuildCollisionTerrain)
{
    scTerrain &terrain = MakeCollisionTerrain();
    cTerrain2 &t = *terrain.m_terrain;
    Vector centre = OnTerrain(t);
    (t MEMBER(0x004c4cb0, &cTerrain2::BuildCollisionTerrain))(terrain, centre, Fraction() * 3);
    Hit(terrain.m_mesh.m_numTriangles);
    W(terrain.m_mesh.m_numVertices), W(terrain.m_mesh.m_numTriangles);
    Write(terrain.m_mesh.m_vertices, 0x5a * sizeof(scVertex));
    Whole(terrain.m_mesh.m_triangles, (int)((size_t)terrain.m_mesh.m_numTriangles * sizeof(scTriangle)));
    for (int i = 0; i < terrain.m_mesh.m_numTriangles; i++) {
        const scTriangle &triangle = terrain.m_mesh.m_triangles[i];
        for (int k = 0; k < 3; k++)
            W((int)(triangle.GetVertex(k) - terrain.m_mesh.m_vertices));
        W(triangle.normal), W(triangle.planeK);
    }
}
TEST(CollisionShell_FromTerrain)
{
    cTerrain2 &t = MakeTerrain();
    cCollisionShell &shell = Zeroed<cCollisionShell>();
#ifdef WITH_ORIGINAL
    typedef cCollisionShell *(__thiscall *Constructor)(cCollisionShell *, cTerrain2 *);
    if (original) {
        ((Constructor)0x004d7be0)(&shell, &t);
    } else
#endif
        new ((void *)&shell) cCollisionShell(&t);
    W(shell.m_type), W(shell.m_bound), W(shell.m_unk4c);
    shell.~cCollisionShell();
}

// ---- skins of characters -----------------------------------------------------------------------------------------------

enum { SKIN_BONES = 64, SKIN_VERTICES = 24, SKIN_GROUPS = 2, GROUP_VERTICES = 32 };

// A skin with a skeleton and a model whose vertices lie in ordinary memory, the first group with positions only, the second with
// everything a vertex can have. The original calls the port's buffers through their function table.
static cRenderSkin &MakeSkin()
{
    static cBone bones[SKIN_BONES];
    static sBlendVertex blended[SKIN_VERTICES];
    static short lookup[SKIN_GROUPS][GROUP_VERTICES];
    static sSkinLookup skinGroups[SKIN_GROUPS];
    static cRenderGroup renderGroups[SKIN_GROUPS];
    static cMemoryVertexBuffer buffers[SKIN_GROUPS];

    cSkeleton &skeleton = Zeroed<cSkeleton>();
    skeleton.m_animBuf = bones;
    skeleton.m_animBufSize = 1 + Below(SKIN_BONES);
    for (cBone &bone : bones)
        bone.rot = UnitQ(), bone.pos = V(4);

    memset((void *)blended, 0, sizeof(blended));
    for (sBlendVertex &vertex : blended) {
        const int weight = kind == 2 ? Below(65536) - 32768 : Below(257);
        const int second = kind == 2 ? Below(65536) - 32768 : 256 - weight;
        vertex.inf[0].weight = (short)weight, vertex.inf[1].weight = (short)second;
        for (sBlendInfluence &influence : vertex.inf)
            influence.pos = V(2), influence.bone = (short)Below(skeleton.m_animBufSize);
        vertex.count = (short)(1 + Below(2));
        vertex.pad2e = 7;
    }

    cModel &model = Zeroed<cModel>();
    model.m_detailLevels = &Zeroed<cDetailLevel>();
    model.m_detailLevels->groups = renderGroups;
    for (int i = 0; i < SKIN_GROUPS; i++) {
        if (!buffers[i].m_inUse)
            buffers[i].Create(i == 0 ? 1 : 0xf, GROUP_VERTICES, i, 1);
        memset(buffers[i].m_data, 0, (size_t)(buffers[i].GetVertexSize() * GROUP_VERTICES));
        renderGroups[i].fc = &buffers[i];
        skinGroups[i].vertexCount = 1 + Below(GROUP_VERTICES);
        skinGroups[i].lookup = lookup[i];
        for (short &index : lookup[i])
            index = (short)Below(SKIN_VERTICES);
    }

    cRenderSkin &skin = Zeroed<cRenderSkin>();
    skin.skel = &skeleton, skin.model = &model, skin.dirty = Below(16) != 0;
    skin.vertexCount = SKIN_VERTICES, skin.verts = blended;
    skin.groupCount = SKIN_GROUPS, skin.groups = skinGroups;
    return skin;
}
static void WriteSkin(const cRenderSkin &skin)
{
    W(skin.dirty);
    for (int i = 0; i < SKIN_VERTICES; i++)
        W(skin.verts[i].out), W((int)skin.verts[i].pad2e);
    for (int i = 0; i < SKIN_GROUPS; i++) {
        cVertexBuffer *buffer = skin.model->m_detailLevels->groups[i].fc;
        Write(buffer->GetVertexOffset(0), buffer->GetVertexSize() * GROUP_VERTICES);
    }
}
TEST(Skin_ProcessBlendVertices)
{
    cRenderSkin &skin = MakeSkin();
    Hit(skin.dirty);
    (skin MEMBER(0x004e8090, &cRenderSkin::ProcessBlendVertices))();
    WriteSkin(skin);
}
TEST(Skin_UpdateModel)
{
    cRenderSkin &skin = MakeSkin();
    for (int i = 0; i < SKIN_VERTICES; i++)
        skin.verts[i].out = V(4);
    Hit(1);
    (skin MEMBER(0x004e82b0, &cRenderSkin::UpdateModel))();
    WriteSkin(skin);
}
TEST(Skin_SkeletalPreRender)
{
    static cPCPlatformSpecificAccelerator accelerator;
    cRenderSkin &skin = MakeSkin();
    Hit(skin.dirty);
    W(VIRTUAL(0x004f5dd0, accelerator, cPCPlatformSpecificAccelerator, SkeletalPreRender)(&skin));
    WriteSkin(skin);
}
