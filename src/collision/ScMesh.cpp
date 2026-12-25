#include "FloatBits.h"
#include "ScMesh.h"
#include "ScSphere.h"
#include "MathsConstants.h"

// PC 0x004fb3e0, PAL 0x002615c0.
int scMesh::RayIntersect(const Vector &origin, const Vector &direction,
                         cCollisionInfo &info, const scList16 &list)
{
    int hit = 0;
    pTrianglesArray = m_triangles;
    for (const scList16::Node *node = list.nodes + list.head.next;
         node != list.sentinel; node = list.nodes + node->next) {
        unsigned index = node->value;
        if (m_triangles[index].RayIntersect(origin, direction, info))
            hit = 1;
    }
    return hit;
}

// scMesh::Delete() (PC 0x004fb050, PAL 0x00261100)
void scMesh::Delete()
{
    if (m_vertices)
        delete[] m_vertices;
    if (m_triangles)
        delete[] m_triangles;
    Reset();
}

// scMesh::Reset() (PC 0x004fb040, PAL 0x002610e0)
void scMesh::Reset()
{
    m_triangles = 0;
    m_vertices = 0;
    m_numTriangles = 0;
    m_numVertices = 0;
}

// scMesh::Allocate(int, int) (PC 0x004fb080, PAL 0x00261160)
// The mesh builder fills the two counts as it populates these arrays.
void scMesh::Allocate(int nVerts, int nTris)
{
    Delete();
    m_triangles = new scTriangle[(size_t)nTris];
    m_vertices = new scVertex[(size_t)nVerts];
}

// [inferred] The PC inlines a binary32 sign-bit clear for the plane test.
static inline float MeshFAbs(float value)
{
    int magnitude = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(magnitude);
}

// PC 0x004fb180, PAL 0x00261240. As below, for the triangles in `list` only.
int scMesh::Intersect(scSphere &sphere, const scList16 &list, scColl &coll)
{
    pTrianglesArray = m_triangles;
    int hit = 0;
    for (const scList16::Node *node = list.nodes + list.head.next;
         node != list.sentinel; node = list.nodes + node->next) {
        const scTriangle *triangle = m_triangles + node->value;
        float distance = triangle->normal.z * sphere.centre.z + triangle->normal.y * sphere.centre.y +
                         triangle->normal.x * sphere.centre.x - triangle->planeK;
        if (MeshFAbs(distance) < sphere.radius && triangle->Intersect(sphere, distance, coll))
            hit = 1;
    }
    return hit;
}

// PC 0x004fb240, PAL 0x00261350.
int scMesh::Intersect(scOBox &box, const scList16 &list, scColl &coll)
{
    pTrianglesArray = m_triangles;
    int hit = 0;
    for (const scList16::Node *node = list.nodes + list.head.next;
         node != list.sentinel; node = list.nodes + node->next) {
        unsigned index = node->value;
        if (m_triangles[index].Intersect(box, coll))
            hit = 1;
    }
    return hit;
}

// PC 0x004fb2c0, PAL 0x00261410.
int scMesh::Intersect(scSphere &sphere, scColl &coll)
{
    if (m_numTriangles == 0)
        return 0;

    pTrianglesArray = m_triangles;
    scTriangle *triangle = m_triangles;
    scTriangle *end = triangle + m_numTriangles;
    int hit = 0;
    for (; triangle != end; ++triangle) {
        const Vector &normal = triangle->normal;
        float distance = (normal.z * sphere.centre.z + normal.x * sphere.centre.x) +
                         normal.y * sphere.centre.y - triangle->planeK;
        if (MeshFAbs(distance) < sphere.radius && triangle->Intersect(sphere, distance, coll))
            hit = 1;
    }
    return hit;
}

// scMesh::Intersect(scOBox&, scColl&) (PC 0x004fb380, PAL 0x00261510)
int scMesh::Intersect(scOBox &box, scColl &coll)
{
    if (m_numTriangles == 0)
        return 0;

    pTrianglesArray = m_triangles;
    scTriangle *triangle = m_triangles;
    scTriangle *end = triangle + m_numTriangles;
    int hit = 0;
    for (; triangle != end; ++triangle) {
        if (triangle->Intersect(box, coll))
            hit = 1;
    }
    return hit;
}

// scMesh::RayIntersect(const Vector&, const Vector&, cCollisionInfo&) (PC 0x004fb460, PAL 0x002616a0)
int scMesh::RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info)
{
    if (m_numTriangles == 0)
        return 0;

    pTrianglesArray = m_triangles;
    scTriangle *triangle = m_triangles;
    scTriangle *end = triangle + m_numTriangles;
    int hit = 0;
    for (; triangle != end; ++triangle) {
        if (triangle->RayIntersect(origin, direction, info))
            hit = 1;
    }
    return hit;
}
