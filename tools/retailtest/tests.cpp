// tests.cpp -- collision, physics and splines beside the original exe. The addresses are those of the ledger in
// racers2-pc-decomp.
#include <math.h>
#include "retail.h"
#include "Maths.h"
#include "CollisionSystem.h"
#include "ScMesh.h"
#include "ScSphere.h"
#include "scFileRead.h"
#include "MobilePhysics.h"
#include "Object.h"
#include "Spline.h"

using namespace retail;

int RayCubeIntersect(const Vector &origin, const Vector &direction, float &distance, const Vector &centre, const Vector &halfSize);

static scCollisionManager manager;

void SetUpOriginal()
{
    // The original's own start-up code for the constants of the physics.
    static const unsigned startup[] = { 0x004a5e90, 0x004a5ec0, 0x004a5ef0, 0x004a5f20, 0x004a5f50, 0x004a5f80, 0x004a5fb0,
                                        0x004a5fe0, 0x004a6000, 0x004a6050 };
    for (int i = 0; i < sizeof(startup) / sizeof(startup[0]); i++)
        ((void (*)())startup[i])();

    pCollisionManager = &manager;
    Var<scCollisionManager *>(0x00679e30) = &manager;
    memcpy(&Var<scList16>(0x006fdfd8), &scAABBtree::TriList, sizeof(scList16));   // both use the same nodes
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
    box.m_halfExtent = Vector(0.25f + 2 * Fraction(), 0.25f + 2 * Fraction(), 0.25f + 2 * Fraction());
    return box;
}

static scSphere Sphere(float range) { Vector centre = V(range); return scSphere(centre, 0.25f + 2 * Fraction()); }

static void Clear(cCollisionInfo &info) { memset(&info, 0, sizeof(info)); info.dist = 1.0f; }

static void ResetManager()
{
    memset(&manager, 0, sizeof(manager.contacts[0]) * 40);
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
    static char memory[sizeof(scColl)];
    memset(memory, 0x55, sizeof(memory));
    return *new ((void *)memory) scColl(box);
}
static void WriteColl(const scColl &coll) { Write(&coll, sizeof(coll)); }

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
    memset(axes, 0, sizeof(axes));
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
    W((int)(triangles[0] MEMBER(0x0050c390, &scTriangle::FindMin))(Unit()));
}
TEST(Triangle_FastOverlap)
{
    MakeTriangles(3);
    scOBox b = Box(2);
    sTriBoxOverlapData data[13];
    memset(data, 0, sizeof(data));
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
    nodes[numNodes++] = mask;
    if (mask == 0) {
        int count = numNodes++, n = 0;
        for (int i = 0; i < 8; i++)
            if (Below(3) == 0)
                nodes[numNodes++] = i, n++;
        nodes[count] = n;
        return at;
    }
    int first = numNodes, used = 0;
    for (int i = 0; i < children; i++)
        used += mask >> i & 1;
    numNodes += used;
    for (int i = 0; i < used; i++)
        nodes[first + i] = MakeNode(children, Below(4) ? depth - 1 : 0) - at;
    return at;
}

static scAABBtree &MakeTree(bool cube = false)
{
    static char memory[sizeof(scAABBtree)];
    memset(memory, 0, sizeof(memory));
    scAABBtree &tree = *(scAABBtree *)memory;
    MakeTriangles(3);
    tree.m_mesh.m_triangles = triangles, tree.m_mesh.m_numTriangles = 8;
    tree.m_mesh.m_vertices = vertices, tree.m_mesh.m_numVertices = 16;
    tree.m_box.m_centre = V(1);
    tree.m_box.m_halfSize = Vector(3 + Fraction(), 3 + Fraction(), 3 + Fraction());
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
    memset(tree.m_corners, 0, sizeof(tree.m_corners));
    memset(tree.m_cornerPairs, 0, sizeof(tree.m_cornerPairs));
    for (int i = 0; i < 3; i++)
        (&tree.m_box.m_halfSize.x)[i] = (1 + Below(64)) * 0.125f * (kind ? 1.0f : 1.0f + Fraction());
    (tree MEMBER(0x00508ee0, &scAABBtree::GetSubdivisionInfo))();
    W(tree);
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
    tree.m_axisFlags = 1 << Below(3), tree.m_numCorners = 2;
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
    Vector origin = V(4), direction = V(8), centre = V(2), half(Fraction() * 2, Fraction() * 2, Fraction() * 2);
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
    static char memory[sizeof(scShape)];
    memset(memory, 0, sizeof(memory));
    scShape &shape = *(scShape *)memory;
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
        Vector d(0.001f + Fraction() * 0.1f, 0.001f + Fraction() * 0.1f, 0.001f + Fraction() * 0.1f);
        for (int row = 0; row < 3; row++)
            for (int col = 0; col < 3; col++)
                inertia.m[row * 3 + col] = r.m[row] * d.x * r.m[col] + r.m[3 + row] * d.y * r.m[3 + col] + r.m[6 + row] * d.z * r.m[6 + col];
        memset(&info, 0, sizeof(info));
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
    static char memory[1024];
    memset(memory, 0, sizeof(memory));
    return *(cObject *)memory;
}
static cMobilePhysics &MakeMobile(int which)
{
    static char memory[2][sizeof(cMobilePhysics)];
    static sInitMobilePhysics init(sInitAtomPhysics(Vector(0, 0, 0), Quaternion(Vector(0, 0, 0), 1), 0.5f, 0.5f, 0), 1, MatDiag(1, 1, 1));
    init.pos = V(100), init.quat = UnitQ();
    init.mass = 1.0f + Fraction() * 1000;
    init.inertia = MatDiag(1 + Fraction() * 200, 1 + Fraction() * 200, 1 + Fraction() * 200);
    memset(memory[which], 0, sizeof(memory[which]));
    cMobilePhysics &p = *new ((void *)memory[which]) cMobilePhysics(&Owner(), &init);
    p.m_physGroup = p.m_98 = 100;
    float scale = Below(8) ? 20 * init.mass : 500 * init.mass;
    p.m_linMomentum = V(scale), p.m_angMomentum = V(Below(8) ? 200.0f : 50000.0f);
    p.m_accumFC = V(1000), p.m_accum108 = V(1000);
    p.m_vel = V(20), p.m_angVel = V(10);
    return p;
}
static void WriteMobile(const cMobilePhysics &p) { Write((const char *)&p + 8, sizeof(p) - 8); }   // without the pointers in front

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
    Hit(p.flags & 2);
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
    static char memory[sizeof(cSpline)], cubic[sizeof(cCubicSpline)];
    static cSplSection sections[6];
    memset(memory, 0, sizeof(memory));
    cSpline &s = *(cSpline *)memory;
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
    memset(&c, 0, sizeof(c));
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
