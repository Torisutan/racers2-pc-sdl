// scPartitionerInfo.cpp — enable/disable lifecycle (PC reconstruction). PS2 oracle: scPartitionerInfo.cpp.
// See include/PartitionerInfo.h for layout/anchors. Backend: base.

#include "PartitionerInfo.h"
#include "Partitioner.h"       // scPartitioner, g_pPartitioner @0x00679e38
#include "Maths.h"             // Vector (the query ctors take one by const reference)
#include "FMemset.h"           // fmemset — the ctors clear the whole 0x34-byte record
#include "MathsConstants.h"
#include "CollisionSystem.h"   // cCollisionObject

// scPartitionerInfo::Disable()  (OG 0x004fb690, 0x4a bytes) — unregister from the partitioner (static
// via the grid, mobile via sweep-and-prune), clear the cached partition state @+0xc..+0x30, and mark
// the tag @+0x8 disabled. The tag it stores is the -1 that scInfoList::Remove returns.
void scPartitionerInfo::Disable()
{
    if (tag != -1) {
        int t;
        if (group != 0)
            t = g_pPartitioner->RemoveMobile(this);
        else
            t = g_pPartitioner->RemoveStatic(this);
        cell[0] = 0;
        cell[1] = 0;
        cell[2] = 0;
        cell[3] = 0;
        minX = 0;
        minZ = 0;
        maxX = 0;
        maxZ = 0;
        xNode = 0;
        zNode = 0;
        tag = t;
    }
}

// scPartitionerInfo::SetGroup(const int&)  (OG 0x004fb740, 0x59 bytes) — set the group/type @+0x4. If the
// object is registered and the static-vs-mobile-ness flips (group 0 <-> nonzero), re-register it.
// One `group = newGroup` after the nested tests; VC6 duplicates it into the three exits.
void scPartitionerInfo::SetGroup(const int &newGroup)
{
    if (tag != -1) {
        if ((group == 0) ^ (newGroup == 0)) {
            Disable();
            group = newGroup;
            Enable();
        }
    }
    group = newGroup;
}

// scPartitionerInfo::scPartitionerInfo(cCollisionObject *obj)  (OG 0x004fb4f0, 0x57 bytes) — the OBJECT
// record: zero the struct, mark it unregistered, and remember the owner. ADDRESS RESOLVED BY BODY 2026-08-14
// (the header said only "0x004fb5xx"): this is the only ctor that stores -1 into the tag and a single
// pointer into +0x00. Store order is tag THEN owner, as the OG does.
scPartitionerInfo::scPartitionerInfo(cCollisionObject *obj)
{
    fmemset(this, 0, sizeof(*this));
    tag = -1;
    owner = obj;
}

// scPartitionerInfo::scPartitionerInfo(const Vector &a, const Vector &b)  (OG 0x004fb550, 0xb4 bytes) — the
// RAY-QUERY record: zero the struct, then take the X/Z extents of the segment's two endpoints.
scPartitionerInfo::scPartitionerInfo(const Vector &a, const Vector &b)
{
    fmemset(this, 0, sizeof(*this));
    minX = (a.x < b.x) ? a.x : b.x;
    minZ = (a.z < b.z) ? a.z : b.z;
    maxX = (a.x > b.x) ? a.x : b.x;
    maxZ = (a.z > b.z) ? a.z : b.z;
}

// scPartitionerInfo::scPartitionerInfo(const Vector &centre, float radius)  (OG 0x004fb610, 0x70 bytes) —
// the SPHERE-QUERY record: zero the whole 0x34-byte struct, then seed the X/Z bounds from centre +/- radius.
// Same LOAD-BEARING operand asymmetry as CalculateBoundingSquare (mins `centre - r`, maxes `r + centre`) and the same
// x-and-z-only reads; two independently-compiled functions sharing that spelling is what shows it is one
// source idiom.
// RETAIL BUG, kept: the second minimum is stored into minX as well (both `fstp [esi+0x1c]`, 0x004fb65a and
// 0x004fb663), so minZ stays 0 and minX ends up holding the Z bound.
scPartitionerInfo::scPartitionerInfo(const Vector &centre, float radius)
{
    fmemset(this, 0, sizeof(*this));
    minX = centre.x - radius;
    minX = centre.z - radius;   // sic: retail never sets minZ here
    maxX = radius + centre.x;
    maxZ = radius + centre.z;
}

// scPartitionerInfo::~scPartitionerInfo()  (OG 0x004fb680, 5 bytes) — unregister and clear. The whole body
// is the Disable() call, so MSVC tail-jumps to it; the census reports 16 bytes for this because it counts
// the alignment padding, but the real body is a single `jmp`.
scPartitionerInfo::~scPartitionerInfo()
{
    Disable();
}

// scPartitionerInfo::CalculateBoundingSquare()  (OG 0x004fb6e0, 0x2f bytes) -- the X/Z extents from the owner's
// position and radius. PS2 inlines this into both Enable and Update. The radius comes through GetRadius(): retail
// loads it before the position in all four sums.
void scPartitionerInfo::CalculateBoundingSquare()
{
    minX = owner->m_physics.pos.x - owner->GetRadius();
    minZ = owner->m_physics.pos.z - owner->GetRadius();
    maxX = owner->m_physics.pos.x + owner->GetRadius();
    maxZ = owner->m_physics.pos.z + owner->GetRadius();
}

// scPartitionerInfo::Update()  (OG 0x004fb7a0, 0x2a bytes) — if registered, recompute bounds and hand the
// record back to the partitioner so it can re-file it. Identity confirmed by callee set: LR2.MAP's call
// tree lists UpdateMobile/UpdateStatic directly under Update__17scPartitionerInfoFv, and this body calls
// exactly those two (0x004f5340 / 0x004f5330).
void scPartitionerInfo::Update()
{
    if (tag != -1) {
        CalculateBoundingSquare();
        if (group != 0) {
            g_pPartitioner->UpdateMobile(this);
            return;
        }
        g_pPartitioner->UpdateStatic(this);
    }
}

// scPartitionerInfo::Enable()  (OG 0x004fb710, 0x30 bytes) — recompute bounds and register with the
// partitioner (mobile or static), storing the returned tag @+0x8.
void scPartitionerInfo::Enable()
{
    if (tag == -1) {
        CalculateBoundingSquare();
        if (group != 0) {
            tag = g_pPartitioner->AddMobile(this);
            return;
        }
        tag = g_pPartitioner->AddStatic(this);
    }
}
