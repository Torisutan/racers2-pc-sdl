// scPartitionerStatic.cpp — the static-object voxel grid (PC reconstruction). PS2 oracle:
// scPartitionerStatic.cpp. Only the small, confidently-attributed pieces are reconstructed here; the
// grid/Intersect/Add/Update bodies are FP/spatial-heavy (see Unimplemented.cpp).
// See include/PartitionerStatic.h for layout/anchors. Backend: base.

#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include "PartitionerStatic.h"
#include "PartitionerInfo.h"
#include "PartitionerMobile.h"
#include "CollisionSystem.h"
#include "scDebugOutput.h"   // pDebug* pair globals (scDebug Output.cpp)
#include "MathsConstants.h"
#include "Raytracing.h"   // Rasterise 0x004f8da0

extern void *operator new(unsigned int size);   // 0x004a4190
int FindPowerOfTwo(int x);                      // 0x004f90e0, scShape.cpp


// PC 0x00508a10, PAL 0x002cd2c0. Append contacts for one object pair.
int scCollisionManager::Intersect(cCollisionObject *a, cCollisionObject *b)
{
    objectA = a;
    objectB = b;
    state4c6c = 0;
    if (a->m_partInfo.group == -3 || b->m_partInfo.group == -3) {
        cCollisionInfo &contact = contacts[numContacts];
        contact.normal = Vector(0, 1, 0);
        contact.normalCopy = Vector(0, 1, 0);
        contact.hitPoint = Vector(0, 0, 0);
        contact.dist = 0;
        contact.bodyA = a->m_atom;
        contact.bodyB = b->m_atom;
        if (numContacts < 255)
            ++numContacts;
    } else {
        if (a->m_score < b->m_score) {
            objectA = b;
            objectB = a;
        }
        scPhysics *first = &objectA->m_physics;
        scPhysics *second = &objectB->m_physics;
        scPhysics *relative = &relativePhysics;
        relative->pos.x = second->pos.x - first->pos.x;
        relative->pos.y = second->pos.y - first->pos.y;
        relative->pos.z = second->pos.z - first->pos.z;
        relative->pos.TransposedMatMul(first->mat);
        relative->mat.GetMatMulTransposedFirst(first->mat, second->mat);

        int firstContact = numContacts;
        scShape *firstShape = &objectA->m_shell->m_shape;
        scShape *secondShape = &objectB->m_shell->m_shape;
        if (objectB->m_isRay) {
            if (!ShapeBoxRayIntersect(firstShape, secondShape->m_boxes))
                return 0;
        } else {
            pDebugStaticObject = objectA;
            pDebugMobileObject = objectB;
            pDebugStaticPhysics = &objectA->m_physics;
            pDebugMobilePhysics = &objectB->m_physics;
            int hit = firstShape->Intersect(secondShape);
            pDebugStaticObject = 0;
            pDebugMobileObject = 0;
            if (!hit)
                return 0;
        }

        scPhysics physics; // Present in both twins, despite no later use.
        for (int i = firstContact; i < numContacts; ++i) {
            cCollisionInfo &contact = contacts[i];
            contact.bodyA = objectA->m_atom;
            contact.bodyB = objectB->m_atom;
            contact.normal *= objectA->m_physics.mat;
            contact.normalCopy *= objectA->m_physics.mat;
            contact.hitPoint *= objectA->m_physics.mat;
        }
    }
    return 1;
}

// PC 0x00508ca0, PAL 0x002cd520. Copy and transform the box before the ray query.
int scCollisionManager::ShapeBoxRayIntersect(scShape *shape, scOBox *box)
{
    if (numContacts >= 255)
        return 0;
    cCollisionInfo &contact = contacts[numContacts];
    scOBox transformed = *box;
    scPhysics *physics = &pCollisionManager->relativePhysics;
    transformed.m_centre *= physics->mat;
    transformed.m_centre += physics->pos;
    transformed.m_axis[0] *= physics->mat;
    transformed.m_axis[1] *= physics->mat;
    transformed.m_axis[2] *= physics->mat;
    if (!shape->ShapeBoxRayIntersect(transformed, contact))
        return 0;
    ++numContacts;
    return 1;
}

// scVoxel::scVoxel()  (OG 0x005084b0, 0x09 bytes) — empty the cell.
scVoxel::scVoxel()
{
    head = 0;
}

// scPartitionerStatic::Remove(scPartitionerInfo*)  (OG 0x00508840, 0x4a bytes) — unlink the info from every
// voxel in its footprint: iterate the grid rectangle [info+0xc, info+0x10) x [info+0x14, info+0x18) and, for
// each cell, remove the info's node (the grid's node pool is @this+0x1c). Bounds reloaded each iteration.
void scPartitionerStatic::Remove(scPartitionerInfo *info)
{
    for (int x = info->cell[0]; x < info->cell[1]; x++)
        for (int y = info->cell[2]; y < info->cell[3]; y++) {
            scVoxel *c = GetVoxel(x, y);
            c->RemoveInfo(info, pool);
        }
}

// scPartitionerStatic::GetVoxel(int x, int y)  (OG 0x00508500, 0x18 bytes) — address of the voxel at grid coord
// (x,y): grid base (@+0x20) + (y*width + x)*sizeof(scVoxel), where the row shift (log2 width) is @+0x18.
scVoxel *scPartitionerStatic::GetVoxel(int x, int y)
{
    return &voxels[(y << shift) + x];
}



// scVoxel::Add(scPartitionerInfo*, scNodeBuffer*)  (OG 0x005084c0, 0x1a = 26 bytes, terminator `c2 08 00`
// at 0x005084d7 then six 0x90 -- SIZE VERIFIED AT THE TERMINATOR FROM THE PE).
//
// ORACLE-NAMED, and this time the address-less story is CHECKED rather than assumed (tick 59's lesson):
// LR2.MAP's scPartitionerStatic.cpp lists exactly ONE scVoxel .text row -- the constructor, PS2
// 0x002CC5F0 -- while carrying `Add__7scVoxelFP17scPartitionerInfoP12scNodeBuffer` and
// `Delete__7scVoxelFP17scPartitionerInfoP12scNodeBuffer` as symbols with NO address, i.e. inlined on PS2.
// The parse that established that absence returns the full 5802 .text rows, so the gap is real.
//
// The mangling gives both parameter types outright: scPartitionerInfo* then scNodeBuffer*. That second
// type is exactly what the body treats arg2 as -- the receiver of scNodeBuffer::New.
//
// BRACKETED by scVoxel::scVoxel (0x005084b0) and this class's Delete/RemoveInfo (0x005084e0), both DONE
// rows of this TU, with nothing rowed between. Add and Delete are the only two scVoxel methods the oracle
// names, and the Delete slot is already taken by 0x005084e0 -- so this is Add.
//
// Link a fresh node for `info` in front of this cell's chain (scNodeBuffer::New 0x00507420).
void scVoxel::Add(scPartitionerInfo *info, scNodeBuffer *pool)
{
    head = pool->New(info, head);
}

// scVoxel::RemoveInfo(scPartitionerInfo*, void* pool)  (OG 0x005084e0, 0x12 bytes) — forward to the pool's node
// scNodeBuffer::Delete.
void scVoxel::RemoveInfo(scPartitionerInfo *info, void *pool)
{
    ((scNodeBuffer *)pool)->Delete(info, head);
}


// scPartitionerStatic::Add(scPartitionerInfo*)  (OG 0x00508740, 0xff bytes; PS2 0x002cca30) -- convert the
// info's world-space bounding box (@+0x1c min x, @+0x20 min y, @+0x24 max x, @+0x28 max y) into the grid
// rectangle the Remove path above already iterates (@+0xc x0, @+0x14 y0, @+0x10 x1, @+0x18 y1), clamp it
// to the grid, then link the info into every voxel it covers.
// The min edges take -0.5 and the max edges +0.5 before truncation, which is how the OG rounds outward.
// The origin is NOT one point: x uses @this+0 and y uses @this+8. Scale @+0x10, grid width @+0x14.
// Bounds are re-read from the info at the bottom of every iteration, exactly as Remove spells it.
void scPartitionerStatic::Add(scPartitionerInfo *info)
{
    int w = width;
    float scale = cellScale;

    info->cell[0] = FloatToInt((info->minX - origin.x) * scale - 0.5f);
    info->cell[2] = FloatToInt((info->minZ - origin.z) * scale - 0.5f);
    info->cell[1] = FloatToInt((info->maxX - origin.x) * scale + 0.5f);
    info->cell[3] = FloatToInt((info->maxZ - origin.z) * scale + 0.5f);

    if (info->cell[0] < 0) info->cell[0] = 0;
    if (info->cell[2] < 0) info->cell[2] = 0;
    if (info->cell[1] >= w) info->cell[1] = w - 1;
    if (info->cell[3] >= w) info->cell[3] = w - 1;

    for (int x = info->cell[0]; x < info->cell[1]; x++)
        for (int y = info->cell[2]; y < info->cell[3]; y++) {
            scVoxel *c = GetVoxel(x, y);
            c->Add(info, pool);
        }
}

// scPartitionerStatic::Update(scPartitionerInfo*)  (OG 0x00508890, 0x1b bytes; PS2 0x002ccda0) -- re-place
// a static object whose bounds moved: drop it from every voxel it currently occupies, then re-insert it
// against its new box. The whole body is those two calls, in that order, on the same info.
// Both callees are byte-verified rows of this TU, and Update is one of the twelve oracle-attested
// scPartitionerStatic methods, so nothing here is inferred.
// The PS2 twin is 0x128 against this 0x1b because it does the work inline instead of calling the pair;
// a genuine forwarder sitting far below the TU's usual size band is expected, not an anomaly.
void scPartitionerStatic::Update(scPartitionerInfo *info)
{
    Remove(info);
    Add(info);
}

// scPartitionerStatic::Intersect(scPartitionerMobile*)  (OG 0x005088b0, 0x37 bytes) -- walk the mobile
// set's X-span node list (head @mobile+4) and hand every item to the per-item test at 0x00508520,
// skipping the three sentinel tags -1/-2/-3 that mark a non-participating entry. The node walk is the
// standard scNodePtr chain (item @+0x00, next @+0x08); the tag lives at item+0x04.
void scPartitionerStatic::Intersect(scPartitionerMobile *mobile)
{
    scNodePtr *node = mobile->xList.head;
    while (node != 0) {
        scPartitionerInfo *item = (scPartitionerInfo *)node->item;
        int tag = item->group;
        if (tag != -1 && tag != -2 && tag != -3)
            Intersect(item);
        node = node->next;
    }
}

// Tags of the static objects one mobile has been tested against.  [inferred] name
static int TestedTags[512];   // 0x006fd7c4

// scPartitionerStatic::Intersect(scPartitionerInfo*)  (OG 0x00508520, 0x16b bytes; PS2 0x002cc600) -- test the
// object against every static object in the voxels it covers, each only once.
void scPartitionerStatic::Intersect(scPartitionerInfo *info)
{
    cCollisionObject *object = info->owner;
    int numTested = 0;
    float scale = cellScale;
    int w = width;

    info->cell[0] = FloatToInt((info->minX - origin.x) * scale - 0.5f);
    info->cell[2] = FloatToInt((info->minZ - origin.z) * scale - 0.5f);
    info->cell[1] = FloatToInt((info->maxX - origin.x) * scale + 0.5f);
    info->cell[3] = FloatToInt((info->maxZ - origin.z) * scale + 0.5f);

    if (info->cell[0] < 0) info->cell[0] = 0;
    if (info->cell[2] < 0) info->cell[2] = 0;
    if (info->cell[1] >= w) info->cell[1] = w - 1;
    if (info->cell[3] >= w) info->cell[3] = w - 1;

    int x1 = info->cell[1];
    int y0 = info->cell[2];
    int y1 = info->cell[3];
    for (int x = info->cell[0]; x < x1; x++)
        for (int y = y0; y < y1; y++) {
            for (scNodePtr *node = GetVoxel(x, y)->head; node != 0; node = node->next) {
                scPartitionerInfo *other = (scPartitionerInfo *)node->item;
                int tag = other->tag;
                int *scan = TestedTags;
                int left;
                for (left = numTested; left > 0; left--, scan++) {
                    if (*scan == tag)
                        break;
                }
                if (left == 0) {
                    numTested++;
                    *scan = tag;
                    if (numTested >= 512)
                        return;
                    pCollisionManager->Intersect(object, other->owner);
                }
            }
        }
}

// scPartitionerStatic::scPartitionerStatic(int, const Vector&, float, int, scNodeBuffer*)  (OG 0x00508690, 0xa7 bytes;
// PS2 0x002cc960) -- a square of width x width voxels around `centre`. Width is a power of two.
scPartitionerStatic::scPartitionerStatic(int width, const Vector &centre, float half, int b, scNodeBuffer *pool)
{
    this->width = width;
    extent = half + half;
    cellScale = width / extent;
    origin = centre;
    origin.x -= half;
    origin.z -= half;
    shift = FindPowerOfTwo(width);
    this->pool = pool;
    voxels = new scVoxel[this->width * this->width];
}

const Vector *pRayPos;
const Vector *pRayDir;
cCollisionInfo *pCollInfo;
int Occluded;
cCollisionObject *Statics[128];
cCollisionObject **pLastStatic = Statics;
cCollisionObject **pMaxStatics = Statics + 128;
scPartitionerStatic *pPartitionerTested;

// scPartitionerStatic::RayIntersect(scPartitionerInfo*, const Vector&, const Vector&, cCollisionInfo&)
// (OG 0x005088f0, 0x7f bytes; PS2 0x002cd240) -- walk the voxels below the ray.
unsigned scPartitionerStatic::RayIntersect(scPartitionerInfo *info, const Vector &a, const Vector &dir,
                                           cCollisionInfo &ci)
{
    pPartitionerTested = this;
    pRayPos = &a;
    pRayDir = &dir;
    pCollInfo = &ci;
    Occluded = 0;
    pLastStatic = Statics;
    pMaxStatics = Statics + 128;
    Rasterise(a.x, a.z, dir.x, dir.z, origin.x, origin.z, extent, extent, width, width, ProcessRayVoxel);
    return Occluded;
}

// Where `object` is in Statics, or 0.  [inferred] name
inline cCollisionObject **FindStatic(cCollisionObject *object)
{
    for (cCollisionObject **scan = Statics; scan != pLastStatic; scan++) {
        if (*scan == object)
            return scan;
    }
    return 0;
}

int ProcessRayVoxel(int x, int y)
{
    for (scNodePtr *node = pPartitionerTested->GetVoxel(x, y)->head; node != 0; node = node->next) {
        cCollisionObject *object = ((scPartitionerInfo *)node->item)->owner;
        if (FindStatic(object) == 0) {
            if (pLastStatic == pMaxStatics)
                return 0;
            *pLastStatic++ = object;
            if (object->RayIntersect(*pRayPos, *pRayDir, *pCollInfo))
                Occluded = 1;
        }
    }
    return 1;
}
