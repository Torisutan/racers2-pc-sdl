#ifndef LR2_PARTITIONER_H
#define LR2_PARTITIONER_H

// scPartitioner.cpp — the top-level spatial partitioner (scInfoList + scPartitioner). PS2 oracle:
// scPartitioner.cpp (12 functions, 1 data). PC cluster 0x004f5140-0x004f549e.
//
// scPartitioner owns four heap sub-objects, stored +0 grid / +4 mobile / +8 master / +0xc pool.

#include "Maths.h"
#include "PartitionerList.h"
#include "PartitionerStatic.h"
#include "PartitionerMobile.h"

struct scPartitionerInfo;
struct cCollisionInfo;

// The master list of every registered scPartitionerInfo. Own vtable @0x00537084, which holds the
// same two pointers as the scListPtr base's (0x00537528) -- it overrides neither Add nor Update.
//
// Add/Remove take scPartitionerInfo*, not void*: they must NOT override the base's virtual
// Add(void*)/Remove(void*), and the OG returns an int tag from both where the base Add returns a
// node. A different parameter type is what makes that legal, and it matches every call site
// (scPartitioner::AddStatic/AddMobile pass an scPartitionerInfo*). [inferred: C++-legality + call
// sites; PS2 inlines both, so LR2.MAP attests only GetInfo/GetObject.]
struct scInfoList : scListPtr {
    scInfoList(scNodeBuffer *buffer);           // 0x004f5140  scListPtr(buffer, 0) + own vtable
    using scListPtr::Add;
    int   Add(scPartitionerInfo *info);         // 0x004f5160  base Add -> GetTag; returns the index
    int   Remove(scPartitionerInfo *info);      // 0x004f5180  base Remove, then returns -1
    void *GetInfo(int index) const;             // 0x004f5190  base GetItem
    void *GetObject(int index) const;           // 0x004f51a0  *GetInfo(index)
    void AddInfo(scPartitionerInfo *);                                  // LR2.MAP, unused; return type [inferred]
    void BuildObjectList(int &);                                        // LR2.MAP, unused; return type [inferred]
};

struct scPartitioner {
    scPartitionerStatic *grid;     // +0x00  static objects
    scPartitionerMobile *mobile;   // +0x04  sweep-and-prune (mobile objects)
    scInfoList          *master;   // +0x08  all infos
    scNodeBuffer        *pool;     // +0x0c  node pool

    scPartitioner(int a, const Vector &v, float f, int count, int e, int g); // 0x004f51b0

    // Add*/Remove* all return the master-list tag. Remove{Static,Mobile} return whatever
    // scInfoList::Remove returns, which is always -1 (`or eax,0xffffffff` at 0x004f518a); both
    // tail into it without touching EAX. scPartitionerInfo::Disable stores that -1 back into its
    // tag field, so the int return is load-bearing, not incidental.
    int  AddStatic(scPartitionerInfo *info);        // 0x004f5260
    int  RemoveStatic(scPartitionerInfo *info);     // 0x004f52d0
    void UpdateStatic(scPartitionerInfo *info);     // 0x004f5330
    int  AddMobile(scPartitionerInfo *info);        // 0x004f5290
    int  RemoveMobile(scPartitionerInfo *info);     // 0x004f52f0
    void UpdateMobile(scPartitionerInfo *info);     // 0x004f5340

    void Intersect();                               // 0x004f5370
    int  GetClosestMobiles(const Vector &v, float radius, struct cAtomPhysics **out, int max); // 0x004f53a0
    unsigned RayIntersect(const Vector &a, const Vector &b, cCollisionInfo &ci); // 0x004f53e0
    void BuildObjectList(int &);                                        // LR2.MAP, unused; return type [inferred]
    void DrawPartitionInfo(cCollisionObject *);                         // LR2.MAP, unused; return type [inferred]
};

// LR2.MAP names this scInterface.cpp global pPartitioner (PAL 0x003a2924).
// Its neighbor pCollisionManager owns the contact array returned by FindCollision.
extern scPartitioner *g_pPartitioner;   // 0x00679e38

#endif // LR2_PARTITIONER_H
