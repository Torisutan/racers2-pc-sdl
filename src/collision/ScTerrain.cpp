// ScTerrain.cpp — scTerrain (PS2 oracle: scTerrain.cpp per LR2.MAP: __dt__9scTerrain / Intersect x3 /
// Build / GetPmin / GetPmax). PC cluster ~0x004faexx-0x004faf5x, audited BY ADDRESS. An scTerrain holds the
// source cTerrain2 (@+0) and wraps an scMesh (@+4) as its collision geometry. Backend: base.

extern void operator delete(void *p);   // parity

#include "Terrain2.h"         // cTerrain2::GetPmin/GetPmax 0x004c4140/0x004c41a0, BuildCollisionTerrain 0x004c4cb0
#include "ScMesh.h"           // scMesh spine (Delete / Allocate / Intersect x2), scColl
#include "ScSphere.h"         // scSphere {centre, radius}
#include "CollisionSystem.h"  // scOBox::GetBoundingSphere 0x005069e0
#include "MathsConstants.h"

struct scTerrain {
    cTerrain2 *m_terrain;   // +0x00  source terrain (Build stores it; GetPmin/GetPmax/Intersect read it)
    scMesh     m_mesh;      // +0x04..+0x13  collision geometry

    ~scTerrain();                                // 0x004fae20
    int    Intersect(const scSphere &s);         // 0x004fae40
    int    Intersect(scSphere &s, scColl &c);    // 0x004fae70
    int    Intersect(scOBox &b, scColl &c);      // 0x004faea0
    void   Build(cTerrain2 *t);                  // 0x004faef0
    int    RayIntersect(const Vector &from, const Vector &direction, cCollisionInfo &info);   // 0x004faf60
    Vector GetPmin() const;                      // 0x004faf20
    Vector GetPmax() const;                      // 0x004faf40
};

// scTerrain::Build(cTerrain2*)  (OG 0x004faef0, 0x2a bytes; PS2 0x2312e0) — allocate the embedded scMesh
// as a 0x5a-vertex x 0x90-triangle collision buffer, then record the source terrain and the counts.
// Body-confirmed == PS2 scTerrain::Build.
void scTerrain::Build(cTerrain2 *t)
{
    m_mesh.Allocate(0x5a, 0x90);
    m_mesh.m_numVertices = 0x5a;
    m_terrain = t;
    m_mesh.m_numTriangles = 0x90;
}

// scTerrain::~scTerrain()  (OG 0x004fae20, 0x14 bytes; PS2 0x231140, non-virtual RealDtor) — Delete the
// embedded scMesh twice (the explicit call plus the member's own teardown, which the PC build outlines as a
// second Delete). Body-confirmed == PS2 scTerrain dtor.
scTerrain::~scTerrain()
{
    m_mesh.Delete();
    m_mesh.Delete();
}

// scTerrain::Intersect(const scSphere&)  (OG 0x004fae40, 0x22; PS2 0x2311b0) — rebuild the mesh from the
// terrain triangles inside the sphere; hit iff any triangle was gathered.
int scTerrain::Intersect(const scSphere &s)
{
    m_terrain->BuildCollisionTerrain(*this, s.centre, s.radius);
    return m_mesh.m_numTriangles > 0;
}

// scTerrain::Intersect(scSphere&, scColl&)  (OG 0x004fae70, 0x2a; PS2 0x2311f0)
int scTerrain::Intersect(scSphere &s, scColl &c)
{
    if (!Intersect((const scSphere &)s))
        return 0;
    return m_mesh.Intersect(s, c);
}

// scTerrain::Intersect(scOBox&, scColl&)  (OG 0x004faea0, 0x45; PS2 0x231260) — gather by the box's
// bounding sphere, then run the exact box test against the gathered mesh.
int scTerrain::Intersect(scOBox &b, scColl &c)
{
    scSphere s;
    b.GetBoundingSphere(s);
    if (!Intersect((const scSphere &)s))
        return 0;
    return m_mesh.Intersect(b, c);
}

// scTerrain::GetPmin() const  (OG 0x004faf20, 0x13; PS2 0x231330) — forward to the source terrain.
Vector scTerrain::GetPmin() const
{
    return m_terrain->GetPmin();
}

// scTerrain::GetPmax() const  (OG 0x004faf40, 0x13; PS2 0x231360)
Vector scTerrain::GetPmax() const
{
    return m_terrain->GetPmax();
}

// PC 0x004faf60, PS2 0x00231390 -- info.dist is the ray's length on entry and the distance to the hit on return.
int scTerrain::RayIntersect(const Vector &from, const Vector &direction, cCollisionInfo &info)
{
    Vector to = from;
    float t = 1.0f;
    Vector hit;
    Vector normal;
    float length = info.dist;
    to.x += direction.x * length;
    to.y += direction.y * length;
    to.z += direction.z * length;
    if (!m_terrain->RayOccluded(from, to, t, hit, normal))
        return 0;
    info.hitPoint = hit;
    info.normal = normal;
    info.dist = t * info.dist;
    return 1;
}
