#ifndef LR2_SCMESH_H
#define LR2_SCMESH_H
#include "LayoutCheck.h"

// scMesh owns the triangle and vertex arrays used by scTerrain and scAABBtree.
#include "Maths.h"
#include "CollisionSystem.h" // cCollisionInfo records in scColl
#include "MemorySystem.h"   // scList16 takes its array from the high heap

// PAL's array-construction thunk (0x00261220) clears both vectors. The PC caller
// prepares the two zero vectors in reverse argument order, then copies them
// into the fields in declaration order. The reference parameters are inferred.
struct scVertex {
    Vector m_a;
    Vector m_b;

    scVertex(const Vector &a = Vector(0.0f, 0.0f, 0.0f),
             const Vector &b = Vector(0.0f, 0.0f, 0.0f)) : m_a(a), m_b(b) {}

    int Interpolate(const scVertex &from, const scVertex &to, float fraction) { // PAL0x0022b2f0
        const float remaining = 1.0f - fraction;
        const Vector &fromA = from.m_a;
        const Vector &toA = to.m_a;
        m_a.x = fromA.x * remaining + toA.x * fraction;
        m_a.y = fromA.y * remaining + toA.y * fraction;
        m_a.z = fromA.z * remaining + toA.z * fraction;
        const Vector &fromB = from.m_b;
        const Vector &toB = to.m_b;
        m_b.x = fromB.x * remaining + toB.x * fraction;
        m_b.y = fromB.y * remaining + toB.y * fraction;
        m_b.z = fromB.z * remaining + toB.z * fraction;
        return 1;
    }
};

struct scOBox;
struct scSphere;
struct scColl;
struct cCollisionInfo;

// scList16, PAL InsertSortedArray 0x0036f5d0 and scAABBtree::TriList (0x18 bytes).
// Member names [inferred]; the embedded head has the same next link as array nodes.
struct scList16 {
    struct Node {
        unsigned short value;
        unsigned short next;
    };
    Node head;                // +0x00
    Node *nodes;              // +0x04
    Node *sentinel;           // +0x08
    int count;                // +0x0c
    int capacity;             // +0x10
    int unique;               // +0x14

    // Inlined into the start-up code of scAABBtree::TriList (PC 0x00508da0 / 0x00508e10). An empty list's
    // head links to the sentinel, entry 0xffff of the array.
    scList16()
    {
        capacity = 500;
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        nodes = (Node *)ms->GetMemoryHigh(capacity * sizeof(Node), "New list of UINT16s.");
        sentinel = nodes + 0xffff;
        unique = 1;
        count = 0;
        head.next = 0xffff;
    }
    ~scList16()
    {
        if (nodes != 0) {
            cMemorySystem *ms = cMemorySystem::GetMemorySys();
            ms->FreeMemory(nodes);
        }
    }
    int IsEmpty() const { return count == 0; }
    int IsFull() const { return count >= capacity; }
    void Clear()
    {
        count = 0;
        head.next = 0xffff;
    }
    // Take the next free node and link it behind `previous`. [inferred]
    void InsertAfter(Node *previous, int value)
    {
        int next = previous->next;
        previous->next = count;
        nodes[count].next = next;
        nodes[count].value = value;
        count++;
    }
    // Insert a value in ascending order, searching from the cursor on and leaving the cursor in front of it.
    // 0 if a unique list already has the value or the list is full. [inferred]  0x0050a710
    int InsertSorted(int value, Node *&cursor)
    {
        if (IsEmpty()) {
            if (IsFull())
                return 0;
            InsertAfter(&head, value);
            return 1;
        }
        Node *node = &nodes[cursor->next];
        int found;
        while (node != sentinel && (found = node->value) < value) {
            cursor = &nodes[cursor->next];
            node = &nodes[node->next];
        }
        if (found == value && unique)
            return 0;
        if (IsFull())
            return 0;
        InsertAfter(cursor, value);
        return 1;
    }
    // Link an ascending array in behind the cursor. [inferred]  0x0050a810
    void InsertArrayAfter(const unsigned short *values, int num, Node *&cursor)
    {
        int next = cursor->next;
        cursor->next = count;
        cursor = &nodes[count];
        const unsigned short *source = values;
        for (; num > 1; num--) {
            count++;
            cursor->value = *source;
            cursor->next = count;
            cursor++;
            source++;
        }
        cursor->value = *source;
        cursor->next = next;
        count++;
    }
    // PS2 InsertSortedArray__8scList16FPCUsi 0x0036f5d0.  0x0050a110. The second cursor lives to the end of the function:
    // where this is expanded (0x0050a470, 0x0050a8b0, 0x0050b090) it has a stack slot of its own, the first one shares.
    void InsertSortedArray(const unsigned short *values, int num)
    {
        int total = count + num;    // local known only from the bytes (owner OK 24.12.2026)
        if (total > capacity) {
            num = capacity - count;
            if (num <= 0)
                return;
        }
        if (num == 0)
            return;
        if (IsEmpty()) {
            Node *cursor = &head;
            InsertArrayAfter(values, num, cursor);
            return;
        }
        Node *cursor = &head;
        const unsigned short *source = values;
        for (int i = 0; i < num; i++) {
            unsigned short value = *source;     // as in scTestList::AddNewTest 0x00507910
            InsertSorted(value, cursor);
            source++;
        }
    }
};
LR2_CHECK(sizeof(scList16) == 0x18);

// scTriangle -- oracle-attested as a TYPE (scTriangle.cpp owns RayIntersect/Intersect overloads and a
// pTrianglesArray global). STRIDE 0x1c, proved from the bytes four times over: scMesh::Read scales its
// triangle count by 0x1c to advance the cursor; scMesh::ResetTriangleIndices walks the array with
// `add ebx,0x1c`; scMesh::RayIntersect forms an element address as base + idx*28 (`lea edx,[eax*8];
// sub edx,eax; lea ecx,[eax+edx*4]` at 0x004fb41f-0x004fb42b); and MSVC's signed divide-by-28 magic
// 0x92492493 sits at 0x0050b804 and 0x0050c34c (emulated byte-exactly: it computes 4*(n/28) for
// n = 0x1c*i, zero mismatches over i = 0..65535, so it is a /28 and NOT the "/112" algebra an
// earlier packet claimed).
//
// FIELDS SPELLED 2026-10-18 (queue spine-sccoll-sctriangle-layout-scmesh) from two INDEPENDENT T2
// evidence runs, each of which cites the instruction that proves each offset:
//   docs/evidence/collision/evidence-0050b4a0-scTriangle-Intersect-sphere-2026-10-18-tri2.md  section 7.4
//   docs/evidence/collision/evidence-0050bfd0-scTriangle-RayIntersect-cCollisionInfo-2026-10-18-tri3.md  s9
// NO GAP REMAINS: 3 pointers + Vector + float = 0x1c exactly, which is why the `char _pad[0x1c]`
// placeholder could be REPLACED rather than shrunk. The edit is ADDITIVE: sizeof(scTriangle) is 0x1c
// before and 0x1c after -- proven with the toolchain (VC6 negative-array-size typedef assert, with
// non-vacuity controls asserting 0x18 and 0x20 FAIL), not by hand arithmetic. MEMBER NAMES are
// [inferred] from role; only the offsets, the types and the read/write directions are attested.
// One candidate axis of the triangle/box overlap test (PS2 FastOverlap__10scTriangleCFRC6scOBoxP18sTriBoxOverlapData):
// the triangle's extent along it, relative to the box centre, and the box's. 0x18 bytes: scTriangle::FastOverlap
// 0x0050cdb0 steps `add esi,0x18`. Member and method names [inferred].
struct sTriBoxOverlapData {
    Vector axis;        // +0x00  not normalised for the nine edge axes
    float  triMin;      // +0x0c
    float  triMax;      // +0x10
    float  boxRadius;   // +0x14

    int IsSeparated() const;    // 0x0050d740
    // Inlines of scTriangle.cpp, names [inferred]: fill the record, 1 when the axis separates.
    int SetPlaneAxis(const scOBox &box, const Vector &axis0, const Vector &axis1, const Vector &axis2, float x, float y, float z,
                     float distance);
    int SetBoxAxis(const Vector &direction, float extent, const Vector &corner, float edgeDot1, float edgeDot2);
    int SetEdgeAxis(const Vector &boxAxis, const Vector &edge, float radius, const Vector &corner, const Vector &otherEdge); // 0x0050d770
};
LR2_CHECK(sizeof(sTriBoxOverlapData) == 0x18);

struct scTriangle {
    // Both binaries walk these three pointers in the sphere overload.
    union {
        struct { scVertex *v0, *v1, *v2; };
        scVertex *vertices[3]; // +0x00/+0x04/+0x08, indexed at PC 0x0050b8b7 and 0x0050b8cb
    };
    Vector    normal;   // +0x0c..+0x14  the PLANE NORMAL N: `lea esi,[ebx+0xc]` at 0x0050bfe5, kept live to
                         //        the tail and used as N in the cross/dot chain 0x0050b54f-0x0050b577 and as
                         //        the source of both contact-record normal writes (0x0050c314, 0x0050c368).
    float     planeK;   // +0x18  the PLANE CONSTANT K: the plane is dot(N,X) = K, so the signed distance of
                         //        P is K - dot(N,P). PROVEN as a FLOAT READ on BOTH platforms --
                         //        `fsubr dword ptr [ebx+0x18]` at 0x0050bff4 (the fsubr form is what makes
                         //        it K - dot and not dot - K), and the PS2 twin renders `param_1[6] - dot`.
                         //        UNPROVEN: the STORE site is unread (FL-5), so "plane constant" is a role
                         //        INFERRED from the formula that consumes it. Do not treat it as attested.
    // 0x004fa9e0 (PS2 ResetIndices__10scTriangleFP8scVertexP8scVertex, ADDRESS-LESS list, scFile Read.cpp
    // -- the PS2 inlined it, which is why the call tree shows no child here). Rebases the triangle's three
    // vertex pointers (@+0/+4/+8) from the OLD array base onto the NEW one, dividing each delta by
    // sizeof(scVertex) = 0x18 via the 0x2aaaaaab reciprocal. Arg order is proved by the caller: it pushes
    // the old base first and the new base second, so the NEW base is argument one. [declared-only]
    void ResetIndices(scVertex *newBase, scVertex *oldBase);
    int Intersect(const scSphere &sphere, float distance, scColl &coll) const; // PC 0x0050b4a0, PAL 0x0022a8e0
    int Intersect(const scOBox &box, scColl &coll) const;   // 0x0050c410
    // LR2.MAP FindMin__10scTriangleCFRC6Vector (scTriangle.cpp, address-less: PS2 inlined it into the box
    // Intersect, PC 0x0050c390 keeps it out of line) -- the corner with the smallest dot against `dir`.
    scVertex *FindMin(const Vector &dir) const;
    int FastMinAxisOverlap(const scOBox &box, Vector &axis, float &depth, int &axisIndex) const; // 0x0050cba0, PAL0x0022c670
    // Fills one record per candidate axis: the normal, the three box axes, the nine edge products. 0 when one separates.
    int FastOverlap(const scOBox &box, sTriBoxOverlapData *data) const; // 0x0050cdb0, PAL0x0022c980
    int RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info) const;   // 0x0050bfd0
};

extern scTriangle *pTrianglesArray;   // 0x006ff018

// scCollEdgeSlot -- one slot of scColl's EDGE array. Stride 0x10 is PROVEN (`shl ecx,4` at 0x0050bcb6
// sizes the index, and scColl::FindEdgeWithPoint 0x0050bbd7-0x0050bbeb scans from base +0x00 stepping
// `add ecx,0x10`, comparing [ecx] against [ecx+4]). The pair is ORDERED, not a min/max pair:
// scColl::FindEdge 0x0050bf06-0x0050bf10 compares v0 then v1 in that order.
struct scEdge {
    union { scVertex *v0; int nextFree0; }; // +0x00, pointer when active, free-list link otherwise.
                        // while the slot is IN USE. When the slot is FREE this same dword holds
                         //        the next-free index (`mov edx,[ecx+esi]` 0x0050bcb9). The in-use/free
                         //        UNION spelling is UNPROVEN -- either renders the same instructions.
    union { scVertex *v1; int nextFree1; }; // +0x04, duplicate link when inactive.
    scTriangle *triangle; // +0x08, AddEdgeCollision stores the optional owning triangle.
    scTriangle *otherTriangle; // +0x0c, the second triangle on the edge (ComputeDepthAndNormal adds both normals).
    int ComputeDepthAndNormal(scOBox *box, cCollisionInfo *contact); // PC 0x005071c0, PAL 0x00350c50
};

// scColl -- the BOUNDED CONTACT SET that the scMesh / scTriangle Intersect overloads accumulate into.
// PS2 mangling `R6scColl` (LR2.MAP:14283 Intersect__10scTriangleCFRC8scSpherefR6scColl). The type existed
// in NO header and NO .cpp before 2026-10-18 (measured: zero matches for "scColl" across include/*.h and
// src/), which is exactly why rows 0x0050b4a0, 0x0050c410, 0x0050ba00 and 0x0050bc70 were unimplementable.
//
// EVERY OFFSET BELOW IS PROVEN BY AN INSTRUCTION cited in
// docs/evidence/collision/evidence-0050b4a0-scTriangle-Intersect-sphere-2026-10-18-tri2.md section 7.2,
// read off the access bytes of six rowed scColl:: rows, and the TILING CLOSES EXACTLY IN SIX PLACES --
// which is what makes this a measurement rather than a guess:
//   +0x000 + 32*0x10 = +0x200     +0x200 + 32*4   = +0x280      +0x280 + 16*4    = +0x2c0
//   +0x2d0 + 32*0x4c = +0xc50     +0xc50 + 16*0x4c = +0x1110    +0x1110 + 32*0x4c = +0x1a90
//
// IT IS NOT cCollisionInfo AND THE TWO MUST NEVER BE MERGED. Tri3 section 8.2 proves distinctness four
// ways: (1) DISJOINT FIELD SURFACES -- of the 304 instructions in 0x0050bfd0, which takes a single
// contact record, not ONE uses an scColl displacement (its largest non-frame displacement is 0x4a);
// (2) INCOMPATIBLE SIZES -- the record's proven tail is 0x4c while scColl's proven floor is 0x1a9c;
// (3) DIFFERENT PROTOCOL -- the record is a closest-hit accumulator threaded through a triangle loop,
// scColl is a capped and deduping contact set; (4) THE ORACLE MIXES BOTH CLASSES IN ONE SIGNATURE:
// scColl::RemoveSpuriousCollisions(cCollisionInfo*,int&) (MAP:7422, PC row 0x004f9cb0).
struct scColl {
    scEdge         edges[32];   // +0x000  PC/PAL slot stride 0x10, PS2-attested type name
    union {
        scVertex *points[32];
        int pointFreeLinks[32]; // Inactive slot: next free index, PC0x0050b9cc/PAL0x0022b7bc.
    };                         // +0x200  POINT slots, cap 32 (`cmp ebp,0x20` at 0x0050b9a1). Written as the
                                //         scVertex* while in use (0x0050b9e3); FindPoint 0x0050bc06-0x0050bc17
                                //         compares pointer IDENTITY and returns -1 (`or eax,0xffffffff`) when
                                //         absent. Same UNPROVEN in-use/free union note as scCollEdgeSlot::v0.
    union { scTriangle *planes[16]; int planeFreeLinks[16]; }; // +0x280, cap16, active pointer/free index.
                                //         scTriangle* because 0x0050b989-0x0050b994 derefs each element and
                                //         compares its three vertex pointers.
    int            edgeFreeHead;   // +0x2c0  signed, < 0 means empty (read 0x0050bca8, `jl` 0x0050bcb2, written 0x0050bcbc)
    int            pointFreeHead;  // +0x2c4  (read 0x0050b9be, `jl` 0x0050b9c8, written 0x0050b9d3; the plane
                                   //         holder recycles a freed index onto it at 0x0050ba3c-0x0050ba49)
    int            planeFreeHead;  // +0x2c8  (read 0x0050bab2, pop/write 0x0050bac0-0x0050bacd)
    scOBox        *box;              // +0x2cc, passed to scEdge::ComputeDepthAndNormal
    // Raw storage: neither build constructs these records (no constructor loop in either scShape::Intersect, although the
    // PS2 compiler keeps such a loop even when it is empty, e.g. in scOBox::scOBox). Read through the Get...Record inlines.
    char edgeRecords[32 * sizeof(cCollisionInfo)];  // +0x2d0
    char planeRecords[16 * sizeof(cCollisionInfo)]; // +0xc50
    char pointRecords[32 * sizeof(cCollisionInfo)]; // +0x1110; full-record copies in PC/PAL scShape::Intersect
    int            planeCount;  // +0x1a90  cap 16 (0x0050ba10 read, 0x0050ba1a cmp, 0x0050bad4 write)
    int            edgeCount;   // +0x1a94  cap 32 (0x0050bc9d read, 0x0050bca3 cmp, 0x0050bcc4 write)
    int            pointCount;  // +0x1a98  cap 32 (0x0050b916 read, 0x0050b9a1 cmp, 0x0050b9dd write,
                                //         0x0050ba4f `dec` on the plane holder's recycle path)

    // Inlined by both scShape query overloads (PAL 0x262280 / PC 0x4f97f0).
    // The box is a parameter: 0x004f9d50 stores it once, ahead of the counts, where the sphere query stores 0.
    scColl(scOBox *collBox = 0) {
        box = collBox;
        planeCount = 0;
        pointCount = 0;
        edgeCount = 0;
        edgeFreeHead = -1;
        pointFreeHead = -1;
        planeFreeHead = -1;
    }
    void RemoveSpuriousCollisions(cCollisionInfo *contacts, int &count); // 0x004f9cb0

    cCollisionInfo *GetEdgeRecord(int slot) { return (cCollisionInfo *)edgeRecords + slot; }     // [inferred]
    cCollisionInfo *GetPlaneRecord(int slot) { return (cCollisionInfo *)planeRecords + slot; }   // [inferred]
    cCollisionInfo *GetPointRecord(int slot) { return (cCollisionInfo *)pointRecords + slot; }   // [inferred]

    // Header inlines, all of them: the out-of-line copies stand behind the first function that calls them, 0x0050bbd0,
    // 0x0050bc00 and 0x0050bc30 behind AddSpherePlaneContact 0x0050ba00, 0x0050bea0, 0x0050bef0 and 0x0050bf30 behind
    // AddSphereEdgeContact 0x0050bc70, 0x0050ca30, 0x0050ca70 and 0x0050cad0 behind scTriangle::Intersect 0x0050c410.
    int FindEdgeWithPoint(const scVertex *vertex) const { // 0x0050bbd0, PAL0x0022b260
        const scEdge *edge = edges;
        for (int remaining = edgeCount; remaining > 0; --remaining, ++edge) {
            if (edge->v0 == vertex || edge->v1 == vertex)
                return edgeCount - remaining;
        }
        return -1;
    }
    int FindPoint(const scVertex *vertex) const { // 0x0050bc00, PAL0x0022b2b0
        scVertex *const *point = points;
        for (int remaining = pointCount; remaining > 0; --remaining, ++point) {
            if (*point == vertex)
                return pointCount - remaining;
        }
        return -1;
    }
    int FindEdge(const scVertex *v0, const scVertex *v1) const { // 0x0050bef0, PAL0x0022c440
        int remaining = edgeCount;
        const scEdge *edge = edges;
        while (remaining > 0) {
            if (edge->v0 == v0 && edge->v1 == v1)
                return edgeCount - remaining;
            --remaining;
            ++edge;
        }
        return -1;
    }
    int FindPlaneWithEdge(const scVertex *v0, const scVertex *v1) const { // 0x0050bea0, PAL0x0022c3d0
        scTriangle *const *plane = planes;
        for (int remaining = planeCount; remaining > 0; --remaining, ++plane) {
            const scVertex *const *vertex = (*plane)->vertices;
            for (int i = 0; i < 3; ++i, ++vertex) {
                if (*vertex == v0 || *vertex == v1)
                    return planeCount - remaining;
            }
        }
        return -1;
    }
    int FindPlaneWithPoint(const scVertex *vertex) const { // 0x0050ca30, PAL0x0022c490
        scTriangle *const *plane = planes;
        for (int remaining = planeCount; remaining > 0; --remaining, ++plane) {
            const scTriangle &triangle = **plane;
            if (triangle.v0 == vertex || triangle.v1 == vertex || triangle.v2 == vertex)
                return planeCount - remaining;
        }
        return -1;
    }
    // Put a slot at the head of its free list. Names [inferred]; an edge keeps the old head in both links.
    void ReleasePoint(int slot) { // always expanded: 0x0050ba3c, 0x0050bf5f, 0x0050cb0a
        pointFreeLinks[slot] = pointFreeHead;
        pointFreeHead = slot;
        --pointCount;
    }
    void ReleaseEdge(int slot) { // 0x0050bc30
        edges[slot].nextFree0 = edgeFreeHead;
        edges[slot].nextFree1 = edgeFreeHead;
        edgeFreeHead = slot;
        --edgeCount;
    }
    // [inferred] name. Drop the edge a contact record belongs to. An inline around ReleaseEdge: retail calls ReleaseEdge in
    // scTriangle::Intersect 0x0050c8ce, where VC6 would expand it if it stood there directly.
    void RemoveEdgeCollision(cCollisionInfo *contact) { ReleaseEdge(contact - GetEdgeRecord(0)); }
    // [inferred] name. An edge takes over the contacts of its two corners.
    void ReleasePointContacts(const scVertex *v0, const scVertex *v1) { // 0x0050bf30
        int slot = FindPoint(v0);
        if (slot >= 0)
            ReleasePoint(slot);
        slot = FindPoint(v1);
        if (slot >= 0)
            ReleasePoint(slot);
    }
    // Header inline (LR2.MAP AddPointCollision__6scColl multidef); PC 0x0050b910 is its out-of-line copy and
    // scTriangle::Intersect(scOBox) 0x0050c410 inlines it. PAL 0x0022b6a0.
    cCollisionInfo *AddPointCollision(const scVertex *vertex) {
        if (FindPoint(vertex) >= 0)
            return 0;
        if (FindEdgeWithPoint(vertex) >= 0)
            return 0;
        if (FindPlaneWithPoint(vertex) >= 0)
            return 0;
        if (pointCount >= 32)
            return 0;
        int slot = pointCount;
        if (pointFreeHead >= 0) {
            slot = pointFreeHead;
            pointFreeHead = pointFreeLinks[slot];
        }
        ++pointCount;
        points[slot] = const_cast<scVertex *>(vertex);
        return GetPointRecord(slot);
    }
    cCollisionInfo *AddEdgeCollision(const scVertex *v0, const scVertex *v1,
                                     const scTriangle *triangle) { // PAL0x0022b380
        // As in PAL 0x0022b380 and AddPointCollision: every refusal returns at once. The no-triangle and triangle cases are
        // separate branches, each with its own allocation; a known edge met again by a triangle records that triangle as the
        // edge's second one (+0x0c).
        int slot = FindEdge(v0, v1);
        if (triangle == 0) {
            if (slot >= 0)
                return 0;
            if (FindPlaneWithEdge(v0, v1) >= 0)
                return 0;
            if (edgeCount >= 32)
                return 0;
            slot = edgeCount;
            if (edgeFreeHead >= 0) {
                slot = edgeFreeHead;
                edgeFreeHead = edges[slot].nextFree0;
            }
            ++edgeCount;
            edges[slot].v0 = const_cast<scVertex *>(v0);
            edges[slot].v1 = const_cast<scVertex *>(v1);
            ReleasePointContacts(v0, v1);
            return GetEdgeRecord(slot);
        }
        if (FindPlaneWithEdge(v0, v1) >= 0)
            return 0;
        if (slot >= 0) {
            edges[slot].otherTriangle = const_cast<scTriangle *>(triangle);
            return 0;
        }
        if (edgeCount >= 32)
            return 0;
        slot = edgeCount;
        if (edgeFreeHead >= 0) {
            slot = edgeFreeHead;
            edgeFreeHead = edges[slot].nextFree0;
        }
        ++edgeCount;
        edges[slot].v0 = const_cast<scVertex *>(v0);
        edges[slot].v1 = const_cast<scVertex *>(v1);
        edges[slot].triangle = const_cast<scTriangle *>(triangle);
        edges[slot].otherTriangle = 0;
        ReleasePointContacts(v0, v1);
        return GetEdgeRecord(slot);
    }
    int FindCoplanarPlane(const Vector &normal) const { // 0x0050ca70, PAL0x0022c4f0
        scTriangle *const *plane = planes;
        for (int remaining = planeCount; remaining > 0; --remaining, ++plane) {
            if ((*plane)->normal.Dot(normal) > 0.99f)
                return planeCount - remaining;
        }
        return -1;
    }
    // A plane takes over the contacts of its corners and of the edges at them.
    void DeletePlaneLinks(const scTriangle *triangle) { // 0x0050cad0, PAL0x0022c570
        for (int i = 0; i < 3; ++i) {
            int slot = FindPoint(triangle->vertices[i]);
            if (slot >= 0)
                ReleasePoint(slot);
            slot = FindEdgeWithPoint(triangle->vertices[i]);
            if (slot >= 0)
                ReleaseEdge(slot);
        }
    }
    cCollisionInfo *AddPlaneCollision(const scTriangle *triangle) { // PAL0x0022b0b0
        if (planeCount >= 16)
            return 0;
        DeletePlaneLinks(triangle);   // PS2 Intersect(scOBox) 0x0022bb10 and PC 0x0050c46c both call it here
        if (FindCoplanarPlane(triangle->normal) >= 0)
            return 0;
        int slot = planeCount;
        if (planeFreeHead >= 0) {
            slot = planeFreeHead;
            planeFreeHead = planeFreeLinks[slot];
        }
        ++planeCount;
        planes[slot] = const_cast<scTriangle *>(triangle);
        return GetPlaneRecord(slot);
    }
};                              // 0x1a9c IS A PROVEN FLOOR, NOT A PROVEN sizeof: the highest proven
                                //         member is +0x1a98 + 4 and NOTHING bounds what the OG may place
                                //         after it. No type embeds scColl by value anywhere yet -- every
                                //         call site passes it by reference (`push` of the object), so an
                                //         understated tail cannot move any frame. If a by-value embed is
                                //         ever added, this floor must be re-measured first.

struct scMesh {
    // Read/Write use strides of 0x1c for triangles and 0x18 for vertices.
    scTriangle *m_triangles;     // +0x00
    scVertex   *m_vertices;      // +0x04
    int         m_numVertices;   // +0x08
    int         m_numTriangles;  // +0x0c

    // 0x004fb2c0 (PS2 Intersect__6scMeshFR8scSphereR6scColl 0x00261410). Return value is
    // passed straight through by scTerrain::Intersect(scSphere&,scColl&), so it is a value (int).
    int  Intersect(scSphere &s, scColl &c);
    int  Intersect(scSphere &s, const scList16 &list, scColl &c);   // 0x004fb180 (PAL 0x00261240)
    int  Intersect(scOBox &b, const scList16 &list, scColl &c);     // 0x004fb240 (PAL 0x00261350)
    // 0x004fb380 (PAL 0x00261510)
    int  Intersect(scOBox &b, scColl &c);
    int  RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info);   // 0x004fb460
    int RayIntersect(const Vector &origin, const Vector &direction,
                     cCollisionInfo &info, const scList16 &list); // 0x004fb3e0

    scMesh() { Reset(); }         // inline: scShape::Allocate 0x004f9490 resets each new mesh twice
    void Reset();                 // 0x004fb040  clear the four record fields (@+0/+4/+8/+0xc)
    void Delete();                 // 0x004fb050  op-delete the two owned buffers, then Reset
    void Allocate(int nVerts, int nTris);   // 0x004fb080
    // 0x004faa90 (PS2 Read__6scMeshFPc 0x00268dd0, scFile Read.cpp). Named 2026-09-02 tick 217 from the
    // oracle CALL TREE, which gives scAABBtree::Read exactly two children -- scMesh::Read and
    // GetSubdivisionInfo -- and PC scAABBtree::Read 0x004fa9a0 makes exactly two calls, to this and to
    // 0x00508ee0. Its two callers are the two owners this header already names: scAABBtree::Read passes
    // `this+8` and scTerrain::Read passes `this+4`, matching the +8 / +4 ownership recorded above.
    // ADDITIVE and NON-VIRTUAL, so it cannot move a layout.
    int  Read(int cursor);         // 0x004faa90
    // 0x004fad40 (PS2 Write__6scMeshFPcRii 0x00269530, 0x248, scFile Write.cpp). Named 2026-09-02 tick
    // 220 from the oracle CALL TREE, which the PC binary reproduces edge-for-edge:
    //   16] cCollisionShell::Write  PC 0x004fab00 (rowed)
    //    17] scShape::Write          PC 0x004fab80 (rowed) -- calls EXACTLY the two below
    //        [was written `~0x004fabd0` until 2026-09-03. That approximation was 0x50 INTO the
    //         function's own body (extent 0x14f), i.e. a mid-body address of the same kind the t265/t266
    //         phantom sweep found -- the exact start was already rowed. Tilde retired.]
    //     18] scAABBtree::Write       PC 0x004facd0 -+- both call ONLY 0x004fad40
    //     18] scTerrain::Write        PC 0x004fade0 -+
    //      19] scMesh::Write           PC 0x004fad40
    // Independently: ret 0xc fixes three stack args matching (char*,int&,int), and the body is a thiscall
    // over an scMesh reading exactly this class's four fields -- triangle count @+0xc and pointer @+0,
    // vertex count @+8 and pointer @+4 -- copying each array at the SAME strides scMesh::Read publishes
    // them with, 0x1c and 0x18.
    int  Write(char *buf, int &total, int mode);   // 0x004fad40
    // 0x004faa50 (PS2 ResetTriangleIndices__6scMeshFP8scVertex). Named 2026-09-02 tick 218 from the
    // oracle's ADDRESS-LESS symbol list, which is where a PC function the PS2 INLINED gets named -- and
    // that is exactly why the call tree shows scMesh::Read with no children. The list entry is filed
    // under scFile Read.cpp, this TU, and its arity (one scVertex*) matches the OG's `ret 4`.
    // Walks the triangle array (count @+0xc, stride 0x1c) rebasing each triangle's vertex pointers.
    // ADDITIVE and NON-VIRTUAL, so it cannot move a layout.
    void ResetTriangleIndices(scVertex *v);   // 0x004faa50
};

#endif // LR2_SCMESH_H
