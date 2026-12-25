#ifndef LR2_PARTITIONERSTATIC_H
#define LR2_PARTITIONERSTATIC_H

// scPartitionerStatic.cpp — the static-object voxel grid. PS2 oracle: scPartitionerStatic.cpp
// (12 functions, 9 data). PC cluster ~0x005084xx-0x005089xx. The grid/Intersect/Add/Update bodies
// are FP/spatial-heavy and not yet reconstructed; see src/partitioner/Unimplemented.cpp.

#include "Maths.h"
#include "PartitionerList.h"

struct cCollisionObject;
struct scPartitionerInfo;
struct scPartitionerMobile;
struct cCollisionInfo;

// A grid cell: the head of a singly-linked list of the objects occupying it. Attributed HIGH — the
// grid ctor (0x00508690) builds its voxel array by looping this ctor.
struct scVoxel {
    scNodePtr *head;   // +0x00  chain of the infos overlapping this cell (scNodeBuffer nodes)
    scVoxel();    // 0x005084b0
    // LR2.MAP Add__7scVoxelFP17scPartitionerInfoP12scNodeBuffer (no address: inlined on PS2)
    void Add(scPartitionerInfo *info, scNodeBuffer *pool);   // 0x005084c0
    void RemoveInfo(scPartitionerInfo *info, void *pool);   // 0x005084e0 unlink info's node from this cell [DONE base]
    void Delete(scPartitionerInfo *, scNodeBuffer *);                   // LR2.MAP, unused; return type [inferred]
};

// 0x24 bytes. Layout read off the ctor 0x00508690 (all names [inferred], PS2 map carries no members):
// origin = v - (f,0,f); extent = 2f; cellScale = width / extent; shift = log2(width) (0x004f90e0);
// voxels = new scVoxel[width*width]. Add uses origin + cellScale + width, GetVoxel shift + voxels.
struct scPartitionerStatic {
    Vector        origin;     // +0x00  centre - (half, 0, half); y is unused by the grid
    float         extent;     // +0x0c  2 * half
    float         cellScale;  // +0x10  width / extent
    int           width;      // +0x14  cells per side
    int           shift;      // +0x18  log2(width): row stride of GetVoxel
    scNodeBuffer *pool;       // +0x1c  node pool shared with the voxel chains
    scVoxel      *voxels;     // +0x20  width*width cells
                              // sizeof = 0x24

    scPartitionerStatic(int width, const Vector &centre, float half, int b, scNodeBuffer *pool); // 0x00508690, b unused
    // [2026-09-03 tick 223 CORRECTION] These two carried INVENTED names, GetCell and Insert. The oracle
    // gives scPartitionerStatic exactly twelve method symbols -- Add, AddUnique, GetVoxel, Intersect,
    // RayIntersect, Remove, Update, ctor, dtor and their mwcats aliases -- and neither GetCell nor
    // Insert is among them. GetVoxel was already the ps2_name on 0x00508500's own row, so the header
    // had been disagreeing with the ledger; Add is the oracle name for 0x00508740.
    // WHY THE NAME AUDIT MISSED Insert: tools/audit_header_names.py tested `name in MAP`, a bare
    // substring over the whole map, and Insert matched scList32::InsertItem in a DIFFERENT class. The
    // tool now requires the class-scoped mangled form Name__<len><Class>.
    scVoxel *GetVoxel(int x, int y);                   // 0x00508500 voxel at grid coord (x,y) [DONE base]
    // Return type corrected to void with the name: the OG leaves whatever the loop counter happens to
    // hold in eax and never sets a result deliberately, which is what a void function does. The old
    // `int` was part of the same invented declaration.
    void Add(scPartitionerInfo *info);                 // 0x00508740
    void Remove(scPartitionerInfo *info);              // 0x00508840
    void Update(scPartitionerInfo *info);              // 0x00508890
    void Intersect(scPartitionerInfo *info);           // 0x00508520 (PS2 0x002cc600)
    void Intersect(scPartitionerMobile *mobile);       // 0x005088b0
    unsigned RayIntersect(scPartitionerInfo *info, const Vector &a, const Vector &dir,
                          cCollisionInfo &ci);         // 0x005088f0
    void AddUnique(int, int *, int &);                                  // LR2.MAP, unused; return type [inferred]
    scVoxel *GetVoxel(int, int) const;                                  // LR2.MAP, unused; return type [inferred]
};

// State of the ray query RayIntersect hands to ProcessRayVoxel. Names from LR2.MAP, types [inferred].
extern const Vector        *pRayPos;              // 0x006fdfc4
extern const Vector        *pRayDir;              // 0x006fd7bc
extern cCollisionInfo      *pCollInfo;            // 0x006fdfcc
extern int                  Occluded;             // 0x006fd7c0  the ray hit something
extern cCollisionObject    *Statics[128];         // 0x006fd5bc  objects already tried by this ray
extern cCollisionObject   **pLastStatic;          // 0x0054c100  end of the used part of Statics
extern cCollisionObject   **pMaxStatics;          // 0x0054c104  end of Statics
extern scPartitionerStatic *pPartitionerTested;   // 0x006fdfd0

// Rasterise callback: try the ray on the objects of one voxel. Returns 0 to stop.
int ProcessRayVoxel(int x, int y);                // 0x00508970 (PS2 0x002cd150)

#endif // LR2_PARTITIONERSTATIC_H
