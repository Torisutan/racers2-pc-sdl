#ifndef LR2_PARTITIONERINFO_H
#define LR2_PARTITIONERINFO_H

// scPartitionerInfo.cpp — a partitioned object's record + its enable/disable lifecycle.
// PS2 oracle: scPartitionerInfo.cpp. PC cluster ~0x004fb5xx-0x004fb7xx.
//
// Layout confirmed against PS2 scPartitionerInfo::Enable (0x002cafc0) / Update (0x002cb1b0), which
// inline the bounds recompute the PC build calls out of line (see CalculateBoundingSquare below).

#include "PartitionerList.h"   // scNodePtr

struct Vector;
struct cCollisionObject;

struct scPartitionerInfo {
    cCollisionObject *owner;   // +0x00  the object this record tracks
    int    group;              // +0x04  0 = static, nonzero = mobile
    int    tag;                // +0x08  master-list index; -1 = not registered
    int    cell[4];            // +0x0c..+0x18  cached grid-cell span, cleared by Disable [inferred]
    float  minX;               // +0x1c  owner->pos.x - owner->radius
    float  minZ;               // +0x20  owner->pos.z - owner->radius
    float  maxX;               // +0x24  owner->pos.x + owner->radius
    float  maxZ;               // +0x28  owner->pos.z + owner->radius
    scNodePtr *xNode;          // +0x2c  this object's node in the mobile X-sorted span list
    scNodePtr *zNode;          // +0x30  ... and in the Z-sorted span list
                               // sizeof = 0x34

    scPartitionerInfo(cCollisionObject *obj);              // 0x004fb5xx [PS2 0x002cacc0]
    scPartitionerInfo(const Vector &a, const Vector &b);   // 0x004fb550  ray query record
    scPartitionerInfo(const Vector &centre, float radius); // 0x004fb610  sphere query record
    ~scPartitionerInfo();                                  // 0x004fb680

    // Recompute minX/minZ/maxX/maxZ from owner->pos +/- owner->radius. PC-ONLY out-of-line helper:
    // PS2 has no such function -- both Enable (0x002cafc0) and Update (0x002cb1b0) inline this body,
    // so the name is [inferred] from behaviour, not attested in LR2.MAP. Deliberately NOT called
    // Update: PS2's Update() is guard + bounds + scPartitioner::Update{Static,Mobile}, a strict
    // superset of this.
    void CalculateBoundingSquare();      // 0x004fb6e0

    void Disable();            // 0x004fb690  unregister + clear cached state
    void Enable();             // 0x004fb710  recompute bounds, register, store the tag
    void SetGroup(const int &group); // 0x004fb740  set group, re-registering on a static<->mobile flip
    // The REAL PS2 Update() (guard + bounds + scPartitioner::Update{Static,Mobile}) — a strict superset of
    // CalculateBoundingSquare above, which is why that one is deliberately named differently. PC address RESOLVED
    // 2026-07-29 from cCollisionObject::Update(const Vector&,const Matrix&,const int&) 0x004d7ff0, which
    // calls SetGroup then this, back to back, on the record embedded at cCollisionObject+0x3c.
    void Update();                   // 0x004fb7a0

    // Whether two records' groups may collide. Header inline: PS2 keeps an out-of-line copy
    // CanCollide__17scPartitionerInfoCFP17scPartitionerInfo 0x002cbb90 (shape below) with a multidef local static;
    // PC has no copy, only inlined bodies in scXSpanList::CanCollide 0x00507c20 and scTestList::CanCollide
    // 0x00507a00. Return type int [inferred].
    int CanCollide(scPartitionerInfo *other) const
    {
        static const int CollideTable[6][6] = {    // PC 0x0053753c, PS2 0x00387920 (identical bytes)
            { 0, 0, 1, 0, 1, 0 },
            { 0, 0, 0, 1, 0, 1 },
            { 1, 0, 0, 1, 0, 1 },
            { 0, 1, 1, 0, 0, 1 },
            { 1, 0, 0, 0, 0, 1 },
            { 0, 1, 1, 1, 1, 1 },
        };
        if (group == other->group)
            return 0;
        int g = group;
        int og = other->group;
        if (g < -4)
            g = -4;
        else if (g > 1)
            g = 1;
        if (og < -4)
            og = -4;
        else if (og > 1)
            og = 1;
        return CollideTable[g + 4][og + 4];
    }
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    int  Map(const Vector &pos, float radius, int flags); // PS2 0x002cced0
};

#endif // LR2_PARTITIONERINFO_H
