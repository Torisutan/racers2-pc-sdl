// ScAABBtree.cpp — scAABBtree teardown (PS2 oracle: scAABBtree.cpp per LR2.MAP: __dt__10scAABBtree /
// Reset / GetSubdivisionInfo found in scAABBtree.cpp). PC cluster ~0x00508exx, audited BY ADDRESS. An
// scAABBtree owns tri/vertex heap data (Reset frees + clears it) plus an scMesh sub-object @+8. Backend: base.

#include "MemorySystem.h"   // cMemorySystem::GetMemorySys (0x4a3ed0) / FreeMemory (0x4a4150)
extern void operator delete(void *p);   // 0x004a41b0 (unused here, kept for parity)

#include "ScMesh.h"   // scMesh spine (Delete 0x004fb050 / Reset 0x004fb040)   // scMesh::Delete 0x004fb050 / Reset 0x004fb040 (scMesh @+8)

#include "scFileRead.h"   // scAABBtree (shared definition: members @+0/+4/+8 and the subdivision state)
#include "MathsConstants.h"

// The triangles gathered by the last box query.
scList16 scAABBtree::TriList;   // 0x006fdfd8

// scAABBtree::~scAABBtree()  (OG 0x00508ec0, 0x12 bytes; PS2 0x269830, non-virtual RealDtor) — Reset this tree
// (frees its owned heap buffers + clears state) then Delete the embedded scMesh (@+8). this-null-guard +
// op-delete of the tree itself live in the scalar-deleting wrapper. Body-confirmed == PS2 (PS2 inlines the
// Reset body + a second scMesh delete; the PC build outlines Reset and keeps two calls — PC is canonical).
scAABBtree::~scAABBtree()
{
    Reset();
    m_mesh.Delete();
}

// scAABBtree::Reset()  (OG 0x00508e50, 0x64 bytes; PS2 0x269970) — free the owned index/vertex buffer (@+0)
// through the memory system, tear down the embedded scMesh (@+8: Delete then Reset), clear @+0/+4, then zero
// the eight subdivision-state fields (@+0x94..+0xb0). Body-confirmed == PS2 scAABBtree::Reset.
void scAABBtree::Reset()
{
    if (m_nodes != 0) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(m_nodes);
    }
    m_mesh.Delete();
    m_nodes = 0;
    m_numNodes = 0;
    m_mesh.Reset();
    m_axisFlags = 0;
    m_numAxes = 0;
    m_min.x = 0;
    m_min.y = 0;
    m_min.z = 0;
    m_max.x = 0;
    m_max.y = 0;
    m_max.z = 0;
}

// scAABBtree::GetSubdivisionInfo()  (OG 0x00508ee0, 0x6e0; PS2 0x002698d0) -- work out how this box is split
// into children. An axis is worth splitting unless the box is more than six times longer along its longest
// axis than along this one; bit 4/2/1 of m_axisFlags = x/y/z. Two split axes give four children (and their
// 2D corners), anything else falls back to the full eight-way split.
void scAABBtree::GetSubdivisionInfo()
{
    m_min.x = m_box.m_centre.x - m_box.m_halfSize.x;
    m_min.y = m_box.m_centre.y - m_box.m_halfSize.y;
    m_min.z = m_box.m_centre.z - m_box.m_halfSize.z;
    m_max.x = m_box.m_centre.x + m_box.m_halfSize.x;
    m_max.y = m_box.m_centre.y + m_box.m_halfSize.y;
    m_max.z = m_box.m_centre.z + m_box.m_halfSize.z;

    float longest = (m_box.m_halfSize.x > m_box.m_halfSize.y) ? m_box.m_halfSize.x : m_box.m_halfSize.y;
    if (longest < m_box.m_halfSize.z)
        longest = m_box.m_halfSize.z;

    int splitX = (longest / m_box.m_halfSize.x < 6.0f) ? 1 : 0;
    int splitY = (longest / m_box.m_halfSize.y < 6.0f) ? 1 : 0;
    int splitZ = (longest / m_box.m_halfSize.z < 6.0f) ? 1 : 0;

    m_axisFlags = 0;
    m_numAxes = 0;
    if (splitX) {
        m_axisFlags |= 4;
        m_numAxes++;
    }
    if (splitY) {
        m_axisFlags |= 2;
        m_numAxes++;
    }
    if (splitZ) {
        m_axisFlags |= 1;
        m_numAxes++;
    }

    // The corners are read through a reference, as on PS2 ($a2 = this+0x24): every corner store may alias
    // it, so each one reloads the half-size -- the OG's fld-per-corner shape.
    const Vector &size = m_box.m_halfSize;
    switch (m_axisFlags) {
    case 0:
        return;

    case 6:     // x and y
        m_numCorners = 4;
        m_corners[0] = Vector(-size.x, -size.y, 0.0f);
        m_corners[1] = Vector(size.x, -size.y, 0.0f);
        m_corners[2] = Vector(-size.x, size.y, 0.0f);
        m_corners[3] = Vector(size.x, size.y, 0.0f);
        m_cornerPairs[0] = scPoint(-size.x, -size.y);
        m_cornerPairs[1] = scPoint(size.x, -size.y);
        m_cornerPairs[2] = scPoint(-size.x, size.y);
        m_cornerPairs[3] = scPoint(size.x, size.y);
        break;

    case 5:     // x and z
        m_numCorners = 4;
        m_corners[0] = Vector(-size.x, 0.0f, -size.z);
        m_corners[1] = Vector(size.x, 0.0f, -size.z);
        m_corners[2] = Vector(-size.x, 0.0f, size.z);
        m_corners[3] = Vector(size.x, 0.0f, size.z);
        m_cornerPairs[0] = scPoint(-size.x, -size.z);
        m_cornerPairs[1] = scPoint(size.x, -size.z);
        m_cornerPairs[2] = scPoint(-size.x, size.z);
        m_cornerPairs[3] = scPoint(size.x, size.z);
        break;

    case 3:     // y and z
        m_numCorners = 4;
        m_corners[0] = Vector(0.0f, -size.y, -size.z);
        m_corners[1] = Vector(0.0f, size.y, -size.z);
        m_corners[2] = Vector(0.0f, -size.y, size.z);
        m_corners[3] = Vector(0.0f, size.y, size.z);
        m_cornerPairs[0] = scPoint(-size.y, -size.z);
        m_cornerPairs[1] = scPoint(size.y, -size.z);
        m_cornerPairs[2] = scPoint(-size.y, size.z);
        m_cornerPairs[3] = scPoint(size.y, size.z);
        break;

    case 1:
    case 2:
    case 4:
    case 7:     // one axis or all three: split all three
        m_axisFlags = 7;
        m_numCorners = 8;
        m_corners[0] = Vector(-size.x, -size.y, -size.z);
        m_corners[1] = Vector(size.x, -size.y, -size.z);
        m_corners[2] = Vector(-size.x, size.y, -size.z);
        m_corners[3] = Vector(size.x, size.y, -size.z);
        m_corners[4] = Vector(-size.x, -size.y, size.z);
        m_corners[5] = Vector(size.x, -size.y, size.z);
        m_corners[6] = Vector(-size.x, size.y, size.z);
        m_corners[7] = Vector(size.x, size.y, size.z);
        break;
    }
}
