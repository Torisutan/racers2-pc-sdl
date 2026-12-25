// scFile Read.cpp — cCollisionShell binary reader (PS2 twin scFile Read.cpp). Backend base.

#include "scFileRead.h"
#include "MathsConstants.h"
// scMesh::Read is the shared sub-reader both scShape children forward into (scAABBtree at +8,
// scTerrain at +4). Included HERE rather than from scFileRead.h so the header's closure -- and
// therefore the gate blast radius -- stays exactly as it was.
#include "ScMesh.h"
#include "ScSphere.h"   // scSphere (0x14) -- scShape::Read publishes the sphere array

// scChilds -- the hierarchy node at cCollisionShell+0x38. TU-LOCAL VIEW, declaration only:
// [declared-only] the definition of Read lives in src/collision/ScHierarchy.cpp, the compiland
// LR2.MAP owns it to. Renamed from cCollisionShell::LinkChildren at t1241 -- see that file.
// scChilds: include/CollisionSystem.h (03.12.2026).

// cCollisionShell::Read(char*)  (OG 0x004fa8f0, 0x35) -- clear buf+0x4c; bail (return 0) unless the shell's tag
// (@+0) is 0x82; else read the shape (sub-reader @+0x4) from buf+0x50, then link the children (@+0x38) over the
// returned cursor.
int cCollisionShell::Read(char *buf)
{
    // The buffer is a serialized cCollisionShell image: clear its +0x4c slot, read the shape past the
    // 0x50-byte header.
    ((cCollisionShell *)buf)->m_unk4c = 0;
    if (m_type != 0x82)
        return 0;
    int r = m_shape.Read((int)(buf + sizeof(cCollisionShell)));
    return m_childs.Read(r);
}


int scShape::Read(int cursor)
{
    if (m_tree != 0) { m_tree = (scAABBtree *)cursor; cursor += 0x100; }
    if (m_terrain != 0) { m_terrain = (scTerrain *)cursor; cursor += 0x14; }
    m_spheres = m_numSpheres != 0 ? (scSphere *)cursor : 0;
    cursor = cursor + m_numSpheres * sizeof(scSphere);
    m_boxes = m_numBoxes != 0 ? (scOBox *)cursor : 0;
    cursor = cursor + m_numBoxes * sizeof(scOBox);
    if (m_tree != 0) cursor = m_tree->Read(cursor);
    if (m_terrain != 0)
        cursor = m_terrain->Read(cursor);
    return cursor;
}

// scAABBtree::Read(char*)  (OG 0x004fa9a0, 0x31; PS2 0x00268d60, 0x64) -- publish the node array over the
// cursor when the node count (@+4) is non-zero, hand the advanced cursor to the owned scMesh (@+8), then
// recompute the subdivision info. Returns the mesh's cursor, NOT the tree's: the OG parks the mesh result
// in edi across the GetSubdivisionInfo call and returns that.
int scAABBtree::Read(int cursor)
{
    int n = m_numNodes;
    m_nodes = n != 0 ? (unsigned short *)cursor : 0;
    int r = m_mesh.Read(cursor + n * sizeof(unsigned short));
    GetSubdivisionInfo();
    return r;
}


// scMesh::Read(char*)  (OG 0x004faa90, 0x44; PS2 0x00268dd0, 0x138) -- publish the mesh's two arrays over
// the cursor: triangles (count @+0xc, stride 0x1c) at @+0, then vertices (count @+8, stride 0x18) at @+4.
// Each pointer is stored only when its count is non-zero, otherwise 0. Before overwriting the vertex
// pointer it grabs the OLD one and hands it to ResetTriangleIndices, which is what lets every triangle
// rebase its three vertex pointers from the old base onto the new one. Returns the cursor past both arrays.
int scMesh::Read(int cursor)
{
    m_triangles = m_numTriangles ? (scTriangle *)cursor : 0;
    cursor += m_numTriangles * sizeof(scTriangle);
    scVertex *old = m_vertices;
    m_vertices = m_numVertices ? (scVertex *)cursor : 0;
    int vertexBytes = m_numVertices * sizeof(scVertex);
    ResetTriangleIndices(old);
    return cursor + vertexBytes;
}

// scMesh::ResetTriangleIndices(scVertex*)  (OG 0x004faa50, 0x37) -- walk the triangle array @+0 (count
// @+0xc, stride 0x1c) and let every triangle rebase its three vertex pointers from the OLD vertex base,
// passed in, onto the NEW one that scMesh::Read has just written to @+4. Named from the oracle's
// ADDRESS-LESS symbol list (ResetTriangleIndices__6scMeshFP8scVertex, scFile Read.cpp): the PS2 inlined
// it, so it has no call-tree node, and its single scVertex* argument matches the OG ret 4.
void scMesh::ResetTriangleIndices(scVertex *oldBase)
{
    for (int i = 0; i < m_numTriangles; i++)
        m_triangles[i].ResetIndices(m_vertices, oldBase);
}

// scTriangle::ResetIndices(scVertex*, scVertex*)  (OG 0x004fa9e0, 0x6a) -- a triangle stores its three
// corners as POINTERS into the mesh's vertex array (@+0/+4/+8). After a load moves that array, each
// pointer is converted back to an index against the old base and re-formed against the new one. The OG
// spells that as three copies of the same delta-divide-remultiply, which is what real pointer arithmetic
// on a 0x18-byte type compiles to: the 0x2aaaaaab reciprocal plus `sar edx,2` is a signed divide by 0x18,
// and `lea edx,[edx+edx*2]` + `lea eax,[base+edx*8]` is the multiply back.
void scTriangle::ResetIndices(scVertex *newBase, scVertex *oldBase)
{
    scVertex **v = (scVertex **)this;
    v[0] = newBase + (v[0] - oldBase);
    v[1] = newBase + (v[1] - oldBase);
    v[2] = newBase + (v[2] - oldBase);
}
