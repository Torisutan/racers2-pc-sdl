// ScInterfaceImplementation.cpp — ciCollisionSystem facade (PC reconstruction). PS2 oracle:
// scInterface Implementation.cpp. See include/CollisionSystem.h for layout/anchors. Backend: base.
//
// RENAMED FROM CollisionSystem.cpp AT t1250. The old name was coined from the class cCollisionSystem
// and named a compiland that DOES NOT EXIST: `Collision System.cpp` has zero occurrences in
// docs/reference/LR2.MAP. All nine bodies here are `ciCollisionSystem::*` and all nine are attested
// `found in scInterface Implementation.cpp`, unanimously, so the FILE was the only thing wrong --
// the `owner` field on every row already said so. Nothing moved between TUs and no golden changed;
// the goldens keep their src/collision/goldens/ paths and their names.
//
// ⚠ include/CollisionSystem.h KEEPS ITS NAME ON PURPOSE. It is a shared spine holding cCollisionShell,
// cCollisionObject, scOBox, cCollisionInfo and BOTH facades, included by 40 files — a header is not
// required to match a compiland, and renaming this one would cost 40 edits to fix nothing.
//
// Every method ignores the singleton `this` and operates on the object/shell passed in — a thin
// pointer-management registry over cCollisionObject / cCollisionShell (scShell.cpp).

#include "CollisionSystem.h"
#include "MathsConstants.h"

// g_pPartitioner (0x00679e38) and pCollisionManager (0x00679e30) are DEFINED in
// src/collision/ScInterface.cpp (dupdef1 adjudication, 2026-10-17): LR2.MAP puts pPartitioner in
// scInterface.cpp, and this compiland -- scInterface Implementation.cpp -- owns no .sbss data at all.
// This TU keeps using both through the externs in Partitioner.h:61 / CollisionSystem.h:54.

// ciCollisionSystem::AddTerrainInternal(cTerrain2*)  (OG 0x004f4d30, 0x7e bytes)
// Build a collision shell from the terrain, serialize it into a fresh heap block, load the block
// back, drop the temporary shell, and hand back the block. Null terrain -> null.
void *ciCollisionSystem::AddTerrainInternal(cTerrain2 *terrain)
{
    if (terrain == 0)
        return 0;
    char *block = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh(0x1894, "Creating a new terrain.");   // 0x4a4050 (was mislabeled GetMemory)
    cCollisionShell *shell = new cCollisionShell(terrain);
    int err = 0;
    shell->Write(block, err, 0x1894);
    ((cCollisionShell *)block)->Read(block);
    if (shell != 0)
        delete shell;
    return block;
}

// ciCollisionSystem::GenerateBoundingBoxInternal(cCollisionShell*&, cCollisionObject**, int,
// const Vector*, const Vector*)  (OG 0x004f4ff0, 0xc2 bytes; PS2 0x00228620, 248B) -- ATTESTED by the
// exact 5-parameter signature (the PC terminator is `ret 0x14` = five dword args).
//
// Build an scOBox over `objs` (clamped by the optional mn/mx), then either seed a brand-new packed
// shell from it or, if the caller already has one, reset that shell's box in place.
//
// The new-shell path is the SAME serialise-and-reload idiom as AddTerrainInternal above (which is
// byte-matched): grab a high-memory block, construct a temporary shell, Write it into the block, Read
// the block back in place, drop the temporary, and hand the BLOCK back through the reference.
//
// `shell` is RE-READ for the delete (`mov edi,[ebx]` after the Read call) rather than reusing the
// temporary still in a register -- do not cache it.
void ciCollisionSystem::GenerateBoundingBoxInternal(cCollisionShell *&shell, cCollisionObject **objs,
                                                    int count, const Vector *mn, const Vector *mx)
{
    scOBox box;
    box.BuildBoundingBox(objs, count, mn, mx);
    if (shell == 0) {
        char *block = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh(0x8c, "Creating a new Bounding box shell.");
        cCollisionShell *tmp = new cCollisionShell(box);
        shell = tmp;
        int err = 0;
        tmp->Write(block, err, 0x8c);
        ((cCollisionShell *)block)->Read(block);
        if (shell != 0)
            delete shell;
        shell = (cCollisionShell *)block;
    } else {
        shell->ResetBoundingBox(box);
    }
}

// ciCollisionSystem::FixUpPointersInternal(cCollisionShell*)  (OG 0x004f4cc0, 0x1e bytes)
// Re-read the shell's fixed-up pointers after a load; drop the shell to null if Read fails.
void *ciCollisionSystem::FixUpPointersInternal(cCollisionShell *shell)
{
    if (shell == 0)
        return 0;
    return shell->Read((char *)shell) ? shell : 0;
}

// ciCollisionSystem::AddInternal(cCollisionShell*, cAtomPhysics*)  (OG 0x004f4cf0, 0x2e bytes)
// Allocate + construct a cCollisionObject wrapping the shell/physics; null on failure.
void *ciCollisionSystem::AddInternal(cCollisionShell *shell, cAtomPhysics *atom)
{
    if (shell != 0)
        return new cCollisionObject(shell, atom);
    return 0;
}

// ciCollisionSystem::DeleteInternal(cCollisionObject*&)  (OG 0x004f4dc0, 0x27 bytes)
// delete the object and null the caller's pointer.
int ciCollisionSystem::DeleteInternal(cCollisionObject *&obj)
{
    if (obj != 0)
        delete obj;
    obj = 0;
    return (int)obj;
}

// ciCollisionSystem::DisableObjectInternal(cCollisionObject*)  (OG 0x004f4df0, 0x10 bytes)
void ciCollisionSystem::DisableObjectInternal(cCollisionObject *obj)
{
    if (obj != 0)
        obj->Disable();
}

// ciCollisionSystem::EnableObjectInternal(cCollisionObject*)  (OG 0x004f4e00, 0x10 bytes)
void ciCollisionSystem::EnableObjectInternal(cCollisionObject *obj)
{
    if (obj != 0)
        obj->Enable();
}

// ciCollisionSystem::FreeMemoryInternal(cCollisionShell*&)  (OG 0x004f4e10, 0x25 bytes)
// Hand the shell's raw block back to the memory system and null the caller's pointer.
int ciCollisionSystem::FreeMemoryInternal(cCollisionShell *&shell)
{
    if (shell != 0) {
        cMemorySystem *sys = cMemorySystem::GetMemorySys();
        sys->FreeMemory(shell);
    }
    shell = 0;
    return (int)shell;
}

// PC 0x004f4e40, PAL 0x002284f0. Publish the manager's contact array and return its count.
int ciCollisionSystem::FindCollision(cCollisionInfo *&out)
{
    g_pPartitioner->Intersect();
    out = pCollisionManager->contacts;
    return pCollisionManager->numContacts;
}

// ciCollisionSystem::ClearAll()  (OG 0x004f4c50, 0x24 bytes; PS2 0x00228200)
// Walk the partitioner master list (g_pPartitioner->master, scListPtr::head at +0x04) and Disable every
// registered collision object. The object is *item -- a DOUBLE dereference (node->item points AT the
// object pointer), the same shape scInfoList::GetObject renders. PS2 reads its head at +0x00 of the same
// object; PC wins. The callee 0x004d8110 (cCollisionObject::Disable) is byte-DONE in ScShell.cpp.
void ciCollisionSystem::ClearAll()
{
    scNodePtr *node = g_pPartitioner->master->head;
    while (node != 0) {
        scNodePtr *next = node->next;
        (*(cCollisionObject **)node->item)->Disable();
        node = next;
    }
}

// ciCollisionSystem::UpdateBox(cCollisionObject*,int,const Vector&,const Quaternion&)
// (OG 0x004f4c80, 0x1f bytes; PS2 0x00228250) -- null-guarded forward onto cCollisionObject::UpdateBox.
void ciCollisionSystem::UpdateBox(cCollisionObject *obj, int index, const Vector &v, const Quaternion &q)
{
    if (obj != 0)
        obj->UpdateBox(index, v, q);
}

// ciCollisionSystem::UpdatePosition(cCollisionObject*,const Vector&,const Matrix&,int)
// (OG 0x004f4ca0, 0x1f bytes; PS2 0x00228280) -- null-guarded forward onto cCollisionObject::Update.
// The trailing int reaches the callee BY REFERENCE: the OG lea's the INCOMING ARG SLOT (lea eax,[esp+0x10])
// and never copies it. PS2 copies it to a frame slot -- PC wins; do not introduce a local.
void ciCollisionSystem::UpdatePosition(cCollisionObject *obj, const Vector &v, const Matrix &m, int group)
{
    if (obj != 0)
        obj->Update(v, m, group);
}

// ciCollisionSystem::GetClosestMobiles(const Vector&, float, void*)  (OG 0x004f4e70, 0x1d bytes;
// PS2 0x00228530) -- pure tail-forwarder onto the partitioner singleton (0x004f53a0, byte-DONE).
int ciCollisionSystem::GetClosestMobiles(const Vector &v, float radius, void *out)
{
    return g_pPartitioner->GetClosestMobiles(v, radius, out);
}

// ciCollisionSystem::RayIntersect(const Vector&, const Vector&, cCollisionInfo&)  (OG 0x004f4e90,
// 0x1d bytes; PS2 0x00228540) -- byte-identical twin of GetClosestMobiles above modulo the callee
// displacement (0x004f53e0, byte-DONE). ONE source shape twice -- keep both spellings in sync.
unsigned ciCollisionSystem::RayIntersect(const Vector &a, const Vector &b, cCollisionInfo &ci)
{
    return g_pPartitioner->RayIntersect(a, b, ci);
}

// PC 0x004f4eb0. PAL 0x00228550 inlines the empty interference test.
float ciCollisionSystem::RestObject(cCollisionObject *obj, const Vector &dir, float minimumStep)
{
    if (obj == 0)
        return 0.0f;
    if (minimumStep < 0.0001f)
        minimumStep = 0.0001f;

    Vector &pos = obj->m_physics.pos;
    Vector original = pos;
    float distance = 0.0f;
    for (float step = 0.1f; step >= minimumStep; step *= 0.5f) {
        while (!Interfer(obj)) {
            const float displacement = -step;
            distance += step;
            pos.x += displacement * dir.x;
            pos.y += displacement * dir.y;
            pos.z += displacement * dir.z;
        }
        distance -= step;
        const float displacement = -step;
        pos.x += displacement * dir.x;
        pos.y += displacement * dir.y;
        pos.z += displacement * dir.z;
    }
    pos = original;
    return distance;
}

// The probe shares the five-byte PC return-zero body at 0x004047a0. Its
// name is inferred from LR2.MAP; PAL folds the test inside RestObject.
int ciCollisionSystem::Interfer(cCollisionObject *obj)
{
    return 0;
}
