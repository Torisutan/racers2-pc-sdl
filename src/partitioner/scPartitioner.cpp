// scPartitioner.cpp — top-level spatial partitioner (PC reconstruction). PS2 oracle: scPartitioner.cpp.
// See include/Partitioner.h for layout/anchors. Backend: base.
//
// RENAMED FROM Partitioner.cpp AT t1267, on BOTH t1265 assertions now enforced by
// `audit_obj_split.py --unnamed`: nothing DISPLACED (no other src file resolves to
// scPartitioner.cpp) and nothing LEFT BEHIND (all 12 rows attesting it are here). The first line
// above already said scPartitioner.cpp -- the ninth time in this run the right name was in the
// file beside the field contradicting it. include/Partitioner.h keeps its name: 4 files include it.

#include "Partitioner.h"
#include "PartitionerInfo.h"
#include "CollisionSystem.h"   // pCollisionManager @0x00679e30
#include "MathsConstants.h"    // TWOPI: this compiland's copy is 0x006e4e78 (start-up code 0x004f5130)

// g_pPartitioner (0x00679e38) is DEFINED in src/collision/ScInterface.cpp -- LR2.MAP:432 says the
// object lives in scInterface.cpp, not in this compiland. This TU uses it through the extern in
// Partitioner.h:61. (It had a second definition here until the dupdef1 trim, 2026-10-17.)

// scInfoList::scInfoList(scNodeBuffer*)  (OG 0x004f5140, 0x18 bytes) — construct the base scListPtr
// (buffer, no comparator) then install the scInfoList vtable.
scInfoList::scInfoList(scNodeBuffer *nodeBuffer)
    : scListPtr(nodeBuffer, 0)
{
}

// scInfoList::Add(scPartitionerInfo*)  (OG 0x004f5160, 0x19 bytes) — insert into the list, return the
// node's index. The OG pushes the EAX returned by scListPtr::Add straight into GetTag, which is what
// pins scListPtr::Add's return type to scNodePtr*.
int scInfoList::Add(scPartitionerInfo *info)
{
    return GetTag(scListPtr::Add(info));
}

// scInfoList::Remove(scPartitionerInfo*)  (OG 0x004f5180, 0x10 bytes) — remove the node holding
// `info`; return -1 (`or eax,0xffffffff`). Callers rely on that -1: it is the value
// scPartitioner::Remove{Static,Mobile} hand back, and scPartitionerInfo::Disable stores it as the
// "not registered" tag.
int scInfoList::Remove(scPartitionerInfo *info)
{
    scListPtr::Remove(info);
    return -1;
}

// scInfoList::GetInfo(int) const  (OG 0x004f5190, 0x0d bytes) — the info (item) at `index`.
void *scInfoList::GetInfo(int index) const
{
    return GetItem(index);
}

// scInfoList::GetObject(int) const  (OG 0x004f51a0, 0x0f bytes) — the object pointer stored at the info.
void *scInfoList::GetObject(int index) const
{
    return *(void **)GetInfo(index);
}

// scPartitioner::scPartitioner(int, const Vector&, float, int, int, int)  (OG 0x004f51b0) — build the
// four heap sub-objects: the node pool, the master info list, the static grid and the mobile set.
// Each `new` carries the compiler's null-check-then-construct idiom; stores land as pool, master,
// grid, mobile (the OG's +0xc, +8, +0, +4 order).
scPartitioner::scPartitioner(int a, const Vector &v, float f, int count, int e, int /*g*/)
{
    pool   = new scNodeBuffer(count);
    master = new scInfoList(pool);
    grid   = new scPartitionerStatic(a, v, f, e, pool);
    mobile = new scPartitionerMobile(0x200, pool, master);
}

// scPartitioner::AddStatic(scPartitionerInfo*)  (OG 0x004f5260, 0x29 bytes) — register a static object:
// add it to the master list, and on success insert it into the grid. Returns its master-list index.
int scPartitioner::AddStatic(scPartitionerInfo *info)
{
    int tag = master->Add(info);
    if (tag != -1)
        grid->Add(info);
    return tag;
}

// scPartitioner::RemoveStatic(scPartitionerInfo*)  (OG 0x004f52d0, 0x1e bytes) — remove a static object
// from the grid and the master list, handing back the master list's -1.
int scPartitioner::RemoveStatic(scPartitionerInfo *info)
{
    grid->Remove(info);
    return master->Remove(info);
}

// scPartitioner::UpdateStatic(scPartitionerInfo*)  (OG 0x004f5330, 0x0f bytes) — re-grid a static object.
void scPartitioner::UpdateStatic(scPartitionerInfo *info)
{
    grid->Update(info);
}

// scPartitioner::AddMobile(scPartitionerInfo*)  (OG 0x004f5290, 0x35 bytes) — register a mobile object:
// add to the master list, and on success insert into both sweep-and-prune span lists (X @+0, Z @+0x14).
// The OG makes two DIRECT calls (0x508330 / 0x5083e0), so AddInfo is non-virtual and the X and Z
// versions are genuinely separate functions.
int scPartitioner::AddMobile(scPartitionerInfo *info)
{
    int tag = master->Add(info);
    if (tag != -1) {
        scPartitionerMobile *m = mobile;
        m->xList.AddInfo(info);
        m->zList.AddInfo(info);
    }
    return tag;
}

// scPartitioner::RemoveMobile(scPartitionerInfo*)  (OG 0x004f52f0, 0x3a bytes) — unlink the object's
// cached nodes from each span list (when present), then remove it from the master list.
int scPartitioner::RemoveMobile(scPartitionerInfo *info)
{
    scPartitionerMobile *m = mobile;
    if (info->xNode != 0)
        m->xList.Remove(info->xNode);
    if (info->zNode != 0)
        m->zList.Remove(info->zNode);
    return master->Remove(info);
}

// scPartitioner::UpdateMobile(scPartitionerInfo*)  (OG 0x004f5340, 0x24 bytes) — re-sort the object's
// node in both span lists. The OG dispatches through vtable slot 1 (`call dword ptr [eax+4]`), so the
// lists are reached via an scListPtr* here; naming the concrete member would let VC6 devirtualize.
void scPartitioner::UpdateMobile(scPartitionerInfo *info)
{
    scPartitionerMobile *m = mobile;
    scListPtr *x = &m->xList;
    x->Update(info->xNode);
    scListPtr *z = &m->zList;
    z->Update(info->zNode);
}

// scPartitioner::Intersect()  (OG 0x004f5370) — reset the contact count, run the static
// grid against the mobile set, then let the mobile set sweep itself.
void scPartitioner::Intersect()
{
    pCollisionManager->numContacts = 0;
    grid->Intersect(mobile);
    mobile->Intersect();
}

// scPartitioner::GetClosestMobiles(const Vector&, float, void*)  (OG 0x004f53a0) — probe the mobile set
// with a temporary query record covering the sphere (centre, radius).
int scPartitioner::GetClosestMobiles(const Vector &v, float radius, struct cAtomPhysics **out, int max)
{
    scPartitionerInfo info(v, radius);
    return mobile->GetMobilesInArea(&info, out, max);
}

// scPartitioner::RayIntersect(const Vector&, const Vector&, cCollisionInfo&)  (OG 0x004f53e0) — cast a
// ray a->b against both the mobile set and the static grid; OR the two hit results.
unsigned scPartitioner::RayIntersect(const Vector &a, const Vector &b, cCollisionInfo &ci)
{
    scPartitionerInfo info(a, b);
    Vector dir = b;
    dir.x -= a.x;
    dir.y -= a.y;
    dir.z -= a.z;
    ci.dist = 1.0f;
    unsigned rMobile = mobile->RayIntersect(&info, a, dir, ci);
    unsigned rStatic = grid->RayIntersect(&info, a, dir, ci);
    return rStatic | rMobile;
}
