#ifndef LR2_SCFILEREAD_H
#define LR2_SCFILEREAD_H
#include "LayoutCheck.h"
// scFile Read.cpp — cCollisionShell / scShape binary readers. cCollisionShell canonical in CollisionSystem.h.
#include "CollisionSystem.h"
#include "ScMesh.h"    // scMesh -- embedded by value in scAABBtree @+8
#include "Point.h"     // sPoint -- the 2D corner pairs @+0xb4

// scShape MOVED to include/CollisionSystem.h (03.12.2026) with its data members: cCollisionShell embeds
// it by value. scShape::Write 0x004fab80 is the mirror of scShape::Read (0x100 block at +0, 0x14 block at
// +4, count @+0x10 stride 0x14, count @+0x14 stride 0x3c).
// [2026-09-02 tick 217 CORRECTION] These two were declared here as
//     extern int __stdcall scShapeChildA(int cursor);   // 0x004fa9a0
//     extern int __stdcall scShapeChildB(int cursor);   // 0x004fad30
// INVENTED names -- neither string occurs in LR2.MAP -- and the calling convention was wrong too: both
// are __thiscall methods, and scShape::Read loads ecx from a member before each call. The free-function
// spelling still compiled byte-identically because that same `mov ecx,[esi]` is the null test the source
// already performs, so ecx happened to hold the right object. A masked call reloc hid the rest.
//
// The oracle CALL TREE names both, and the PC bytes reproduce it edge-for-edge:
//     14] Read__7scShapeFPc            PC 0x004fa930 (rowed DONE), calls exactly these two
//      15] Read__10scAABBtreeFPc        PC 0x004fa9a0, calls exactly TWO things:
//       16] Read__6scMeshFPc             PC 0x004faa90  (this+8 -- an scAABBtree node owns a mesh at +8)
//       16] GetSubdivisionInfo__10scAABBtreeFv  PC 0x00508ee0 (x87, no stack args, sole caller is the above)
//      15] Read__9scTerrainFPc          PC 0x004fad30, forwards to scMesh::Read with this+4
// ScMesh.h independently recorded the +8 / +4 ownership before any of this was known, which is what
// makes the two `this` adjustments corroboration rather than assumption.
//
// MINIMAL reader-side declarations: neither class has a spine home yet, and nothing else in the tree
// declares either, so these cannot collide (C2011). Promote when the classes get real homes.
// The WRITE side, named 2026-09-02 tick 220 from the same call tree (see include/ScMesh.h for the full
// chain). Both take the family signature (char*, int&, int) -- ret 0xc on both -- and both end by
// forwarding to scMesh::Write on their owned mesh, at the same +8 / +4 offsets the Read side uses.
// DATA MEMBERS (03.12.2026, raw cleanup of scFile Read.cpp): node array @+0 published over the cursor with
// STRIDE 2 (Read: `lea eax,[ecx+eax*2]`, Write: `shl eax,1`), its count @+4, and the owned scMesh BY VALUE
// @+8 (ScAABBtree.cpp's ~scAABBtree / Reset delete it at this+8). Names [inferred]. The subdivision state
// up to +0xb4 is modelled below; the tail of the 0x100-byte record (+0xb4.. 2D corner pairs written by
// GetSubdivisionInfo cases 3/5/6) is not yet -- no TU takes sizeof(scAABBtree) or embeds it by value.
// scBranch / scStack -- the AABB-tree traversal records (PS2 manglings P8scBranch / P7scStack, scAABBtree AABBox
// Intersection.cpp). A branch is a node index, its scale and its split-plane position(s); the stack is a
// 256-entry ring (Subdivide1D: entry = m_entries[++m_count & 0xff], stride 0x10) with its top at +0x1004.
// Field names [inferred].
struct scBranch {
    unsigned short m_node;     // +0x00  index into scAABBtree::m_nodes
    unsigned short m_scale;    // +0x02
    float          m_pos[3];   // +0x04  split position(s); Subdivide1D uses [0]

    float &Pos(int axis) { return m_pos[axis]; }
    float Pos(int axis) const { return m_pos[axis]; }

    // [inferred, inlining evidence only] Name, arguments and form are a guess. Retail expands scStack::Start in
    // Intersect2D 0x0050a470, Intersect3D 0x0050a8b0 and the ray Intersect 0x0050b090 but calls Push inside it, so
    // Start spends inline budget on something before Push. Node and scale as arguments would make it too big for the
    // ray version (79 units, 77 left), where retail expands it. Owner OK 22.12.2026; replace it if better evidence turns up.
    void Set(float x, float y, float z)
    {
        m_node = 0;
        Pos(0) = x;
        Pos(1) = y;
        Pos(2) = z;
        m_scale = 1;
    }
};
struct scStack {
    scBranch     m_entries[256];  // +0x0000
    scBranch    *m_front;         // +0x1000  oldest entry, the next one visited
    scBranch    *m_top;           // +0x1004  next free entry
    int          m_popped;        // +0x1008  entries visited so far (ring index = m_popped & 0xff)
    int          m_count;         // +0x100c  pushes so far (ring index = m_count & 0xff)
    int          m_1010;          // +0x1010  only ever cleared

    // Method names [inferred].
    scBranch *Push()                           // 0x0050a890
    {
        m_count++;
        return m_top = &m_entries[m_count & 0xff];
    }
    scBranch *Pop()                            // 0x0050a2e0
    {
        m_popped++;
        return m_front = &m_entries[m_popped & 0xff];
    }
    // Empty the ring, then push the root branch.
    void Start(float x, float y, float z)      // 0x0050a280
    {
        m_count = 0;
        m_popped = 0;
        m_1010 = 0;
        m_top = m_entries;
        m_front = m_entries;
        scBranch *top = Top();
        top->Set(x, y, z);
        Push();
    }
    scBranch *Front() { return m_front; }
    scBranch *Top() { return m_top; }
    int IsEmpty() const { return m_popped == m_count; }
    int IsFull() const { return m_count + 8 - m_popped > 256; }  // no room for the eight children of a branch
};
LR2_CHECK(sizeof(scStack) == 0x1014);

// scAABBox -- NAME PS2-attested (__ct__8scAABBoxFRC6VectorRC6Vector, SubdivideBox__10scAABBtreeCFRC8scAABBoxP8scAABBox,
// scAABBtree.cpp). scShape::Allocate 0x004f9490 clears both vectors from one Vector(0,0,0), the half size first, before
// the tree's arrays are built, so the default constructor does it. Member names [inferred].
struct scAABBox {
    Vector m_centre;                // +0x00
    Vector m_halfSize;              // +0x0c

    scAABBox() { m_centre = m_halfSize = Vector(0.0f, 0.0f, 0.0f); }
};

// [inferred] name. The corner of a two-axis split. Not sPoint: the default constructor clears both (the array loop in
// scShape::Allocate 0x004f9490, PS2 0x00261ce0), and sPoint's is empty (0x00409190).
struct scPoint {
    float x, y;

    scPoint() { x = 0.0f; y = 0.0f; }
    scPoint(float px, float py) { x = px; y = py; }
};

struct scAABBtree {
    unsigned short *m_nodes;        // +0x00  [inferred element type: 2-byte stride]
    int             m_numNodes;     // +0x04
    scMesh          m_mesh;         // +0x08
    // Subdivision state (2026-12-04, from PS2 GetSubdivisionInfo__10scAABBtreeFv 0x2698d0, which reads the
    // centre/half-size and writes the rest; PC Reset zeroes +0x94..+0xb0). Names [inferred].
    scAABBox        m_box;          // +0x18  the root box
    Vector          m_corners[8];   // +0x30  subdivision child offsets (8 or 4 used)
    int             m_numCorners;   // +0x90  8 or 4
    unsigned int    m_axisFlags;    // +0x94  bit 4/2/1 = x/y/z axis worth splitting
    int             m_numAxes;      // +0x98  popcount of m_axisFlags
    Vector          m_min;          // +0x9c  centre - halfSize
    Vector          m_max;          // +0xa8  centre + halfSize
    // +0xb4  the four 2D corners of a two-axis split (GetSubdivisionInfo cases 3/5/6). Name [inferred].
    scPoint         m_cornerPairs[4];
    float           m_axisStep[3];  // +0xd4  per-split-axis child step: Subdivide1D scales it by 1/(2*branch scale) [inferred]
    float           m_unknownE0[8]; // +0xe0  TODO: no reader found yet; both builds allocate 0x100 bytes for a tree

    // Inline: expanded in scShape::Allocate 0x004f9490 (the PS2 copy calls Reset for the body).
    scAABBtree()
    {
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
    ~scAABBtree();                 // 0x00508ec0  (PS2 __dt__10scAABBtreeFv; non-virtual)
    void Reset();                  // 0x00508e50  (PS2 Reset__10scAABBtreeFv)
    int  Read(int cursor);          // 0x004fa9a0  (PS2 0x00268d60, 0x64)
    void GetSubdivisionInfo();      // 0x00508ee0  (PS2 0x002698d0, 0x4f4)
    // 0x004facd0 (PS2 Write__10scAABBtreeFPcRii 0x00269400, 0x120). Copies the node array (count @+4,
    // pointer @+0) at STRIDE 2 -- `shl eax,1` -- which is the same stride scAABBtree::Read advances the
    // cursor by (`lea eax,[ecx+eax*2]`), then hands the advanced cursor to the mesh at +8.
    int  Write(char *buf, int &total, int mode);   // 0x004facd0
    // The corners of the box. [inferred], inline in scShape::GetPmin and GetPmax.
    Vector GetPmin() const
    {
        Vector corner = m_box.m_centre;
        corner.x -= m_box.m_halfSize.x;
        corner.y -= m_box.m_halfSize.y;
        corner.z -= m_box.m_halfSize.z;
        return corner;
    }
    Vector GetPmax() const
    {
        Vector corner = m_box.m_centre;
        corner += m_box.m_halfSize;
        return corner;
    }
    int Intersect(scOBox &box, scColl &coll);      // 0x00509a90 (PS2 0x0036e860)
    int Intersect(scSphere &sphere, scColl &coll); // 0x00509c40 (PS2 0x0036e9d0)
    int Intersect(const Vector &min, const Vector &max) const; // 0x00509d00
    // Gather the triangles of every branch the ray passes into TriList.
    void Intersect(const Vector &origin, const Vector &direction, cCollisionInfo &info); // 0x0050b090 (PS2 0x00370030)
    int RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info); // 0x0050ad20 (PS2 0x0036fbc0)
    void FindBranchScale(float scale, Vector &out) const; // 0x0050b380 (PS2 0x00370340)
    // Does the box reach into the tree's? [inferred] name; PS2 Intersect 0x0036ed80 tests its 0 or 1 result.
    int Overlaps(const Vector &min, const Vector &max) const
    {
        if (min.x > m_max.x || m_min.x > max.x)
            return 0;
        if (min.y > m_max.y || m_min.y > max.y)
            return 0;
        if (min.z > m_max.z || m_min.z > max.z)
            return 0;
        return 1;
    }
    // The children of a one-axis split that [min, max] can touch, as a bit mask (bit 2 always set). [inferred]
    int GetChildMask1D(float pos, float min, float max) const
    {
        int mask = 7;
        if (pos < min)
            mask &= 6;
        else if (pos > max)
            mask &= 5;
        return mask;
    }
    // PS2 Subdivide1D__10scAABBtreeCFffPC8scBranchP7scStack 0x0036f7b0: push the children of a 1D-split branch that
    // overlap [lo, hi] onto the traversal stack.
    void Subdivide1D(float lo, float hi, const struct scBranch *branch, struct scStack *stack) const; // 0x0050abf0
    void Subdivide2D(float minX, float minY, float maxX, float maxY, const struct scBranch *branch, struct scStack *stack) const;
    void Subdivide3D(float minX, float minY, float minZ, float maxX, float maxY, float maxZ, const struct scBranch *branch,
                     struct scStack *stack) const;
    // Walk a tree that is split along one, two or three axes and gather the triangles of the leaves the box touches.
    int IsLeaf(int node) const { return m_nodes[node] == 0; }
    int Intersect1D(float min, float max, float centre) const;
    int Intersect2D(float minX, float minY, float maxX, float maxY, float centreX, float centreY) const; // 0x0050a470
    int Intersect3D(float minX, float minY, float minZ, float maxX, float maxY, float maxZ) const; // 0x0050a8b0
    int GetChildMask2D(const float *pos, float minX, float maxX, float minY, float maxY) const;
    int GetChildMask3D(const float *pos, float minX, float maxX, float minY, float maxY, float minZ, float maxZ) const; // 0x0050ab60
    static scList16 TriList; // 0x006fdfd8, PAL 0x00425c60 (scAABBtree.cpp)
};
LR2_CHECK(sizeof(scAABBtree) == 0x100);

// Add the triangles of a leaf, a count followed by the ascending indices. [inferred]  (OG 0x0050a300, 0x167 bytes)
inline void AddLeafTriangles(const unsigned short *leaf, scList16 &list)
{
    int num = *leaf;
    const unsigned short *triangles = leaf + 1;
    list.InsertSortedArray(triangles, num);
}

// Members 2026-12-04 (raw cleanup): same layout as src/collision/ScTerrain.cpp's owner definition --
// source cTerrain2* @+0, the owned scMesh BY VALUE @+4 (Read/Write forward to it).
struct cTerrain2;
struct scTerrain {
    cTerrain2 *m_terrain;           // +0x00
    scMesh     m_mesh;              // +0x04
    // [inferred] name; inline in the constructor and again in scShape::scShape(cTerrain2 *) 0x004f9110.
    void Reset()
    {
        m_mesh.Reset();
        m_terrain = 0;
    }
    scTerrain() { Reset(); }
    ~scTerrain();                  // 0x004fae20  (PS2 __dt__9scTerrainFv; non-virtual)
    void Build(cTerrain2 *t);      // 0x004faef0  (PS2 Build__9scTerrainFP9cTerrain2)
    int  Read(int cursor);       // 0x004fad30  (PS2 0x00269520)
    // 0x004fade0 (PS2 Write__9scTerrainFPcRii 0x00269780, 0xa8). A pure forwarder to scMesh::Write on
    // the mesh at +4 -- the exact analogue of scTerrain::Read, which is also a bare forward.
    int  Write(char *buf, int &total, int mode);   // 0x004fade0
    int Intersect(const scSphere &sphere);       // 0x004fae40
    int Intersect(scSphere &sphere, scColl &coll); // 0x004fae70
    int Intersect(scOBox &box, scColl &coll);     // 0x004faea0
    Vector GetPmin() const;                       // 0x004faf20
    Vector GetPmax() const;                       // 0x004faf40
    int RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info); // 0x004faf60
};
#endif
