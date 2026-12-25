// ScInterface.cpp — public cCollisionSystem facade (PC reconstruction). PS2 oracle:
// scInterface.cpp (a DISTINCT .obj from scInterface Implementation.cpp /
// src/collision/ScInterfaceImplementation.cpp, which
// holds the ciCollisionSystem::*Internal implementations). PC cluster 0x004b97f0-0x004b9911.
//
// RENAMED FROM CollisionInterface.cpp AT t1270, on both t1265 assertions enforced by
// `audit_obj_split.py --unnamed`, and with the ZERO-SILENT preference of t1269: all 10 rows
// here are oracle-named and NONE is silent, so the rename claims nothing the oracle has not
// already said. Line 2 above has said "scInterface.cpp" since the file was written -- the
// ELEVENTH time in this run the right name was in the file beside the field contradicting it.
//
// ⚠ FOURTH NEAR-MISS COMPILAND PAIR, AND THE FIRST WITH BOTH HALVES IN ONE DIRECTORY:
// scInterface.cpp (this file) and scInterface Implementation.cpp
// (ScInterfaceImplementation.cpp, renamed at t1250) are DIFFERENT oracle compilands, and
// src/collision/ now holds both. The paragraph above already warned about the distinction;
// after this rename the two FILENAMES differ only by a suffix, so the warning matters more,
// not less. Capitalised `Sc` to match this directory (ScShell, ScMesh, ScOBox,
// ScInterfaceImplementation); resolution is case-insensitive, so the oracle's lowercase
// spelling is preserved in the comment rather than the filename.
//
// Each public method lazily ensures the singleton (InitCollisionSystem, OG 0x004b95e0 —
// builds the ciCollisionSystem instance + partitioner + collision-info globals) and then forwards
// to ciCollisionSystem::*Internal on the global instance pCollisionSystem (*0x00679e34). The methods
// are __cdecl statics (caller-cleaned, `ret`) except ChangeShell, which is a __thiscall MEMBER with a
// dead `this` (invoked on the singleton; PS2 mangling `...F...` = non-static; returns the object) and
// does a direct field-set instead of forwarding. See CollisionSystem.h for the full evidence. Backend: base.

#include "CollisionSystem.h"
#include "MobilePhysics.h"
#include "MathsConstants.h"

ciCollisionSystem *pCollisionSystem;   // 0x00679e34

// dupdef1 (2026-10-17): these two globals are DEFINED here because LR2.MAP puts them in this
// compiland. Both TUs that use them keep only the `extern` (Partitioner.h:61, CollisionSystem.h:54).
// Before the trim each had TWO definitions, which is an LNK2005 on a whole-image link (measured 8
// such errors across the tree; see src/partitioner/Unimplemented.cpp for the other six).
scPartitioner *g_pPartitioner;      // OG 0x00679e38 -- MAP-ATTESTED home: LR2.MAP:432 "pPartitioner
                                   // (object,global) found in scInterface.cpp", .sbss row LR2.MAP:23219.

scCollisionManager *pCollisionManager; // 0x00679e30

// --- lazy singleton builder ---------------------------------------------------------------------
// InitCollisionSystem (PC 0x004b95e0, PAL 0x00228950) lazily creates all three globals.
void InitCollisionSystem()
{
    if (pCollisionSystem == 0)
        pCollisionSystem = new ciCollisionSystem;
    if (g_pPartitioner == 0)
        g_pPartitioner = new scPartitioner(0x20, Vector(0.0f, 0.0f, 0.0f), 725.0f, 15000, 0x100, 0x80);
    if (pCollisionManager == 0)
        pCollisionManager = new scCollisionManager;
}

// PC 0x004b96f0, PAL 0x00228a60. Read the displacement before changing either contact.
void cCollisionInfo::SwapObjects(Vector *offset, cAtomPhysics *a, cAtomPhysics *b)
{
    Vector displacement;
    if (offset == 0) {
        displacement = *a->GetPosition();
        displacement -= *b->GetPosition();
    } else {
        displacement = *offset;
    }

    hitPoint.AddScaled(dist, normalCopy);
    normalCopy *= -1.0f;
    normal *= -1.0f;
    hitPoint += displacement;
    cAtomPhysics *previous = bodyA;
    bodyA = bodyB;
    bodyB = previous;
}

// cCollisionSystem::FixUpPointers(cCollisionShell*)  (OG 0x004b97f0, 0x16 bytes)
void *cCollisionSystem::FixUpPointers(cCollisionShell *shell)
{
    InitCollisionSystem();
    return pCollisionSystem->FixUpPointersInternal(shell);
}

// cCollisionSystem::Add(cCollisionShell*, cAtomPhysics*)  (OG 0x004b9810, 0x1b bytes)
void *cCollisionSystem::Add(cCollisionShell *shell, cAtomPhysics *atom)
{
    InitCollisionSystem();
    return pCollisionSystem->AddInternal(shell, atom);
}

// cCollisionSystem::DisableCollisions(cCollisionObject*)  (OG 0x004b9830, 0x16 bytes)
void cCollisionSystem::DisableCollisions(cCollisionObject *obj)
{
    InitCollisionSystem();
    pCollisionSystem->DisableObjectInternal(obj);
}

// cCollisionSystem::EnableCollisions(cCollisionObject*)  (OG 0x004b9850, 0x11 bytes)
// NB: no EnsureInstance call in the OG (its sibling Disable has one) — matched verbatim.
void cCollisionSystem::EnableCollisions(cCollisionObject *obj)
{
    pCollisionSystem->EnableObjectInternal(obj);
}

// cCollisionSystem::Delete(cCollisionObject*&)  (OG 0x004b9870, 0x16 bytes)
int cCollisionSystem::Delete(cCollisionObject *&obj)
{
    InitCollisionSystem();
    return pCollisionSystem->DeleteInternal(obj);
}

// cCollisionSystem::FreeMemory(cCollisionShell*&)  (OG 0x004b9890, 0x16 bytes)
int cCollisionSystem::FreeMemory(cCollisionShell *&shell)
{
    InitCollisionSystem();
    return pCollisionSystem->FreeMemoryInternal(shell);
}

// cCollisionSystem::AddTerrain(cTerrain2*)  (OG 0x004b98b0, 0x16 bytes)
void *cCollisionSystem::AddTerrain(cTerrain2 *terrain)
{
    InitCollisionSystem();
    return pCollisionSystem->AddTerrainInternal(terrain);
}

// cCollisionSystem::GenerateBoundingBox(cCollisionShell*&, cCollisionObject**, int, const Vector*, const Vector*)
// (OG 0x004b98d0, 0x2c bytes)
void cCollisionSystem::GenerateBoundingBox(cCollisionShell *&shell, cCollisionObject **objs,
                                           int count, const Vector *mn, const Vector *mx)
{
    InitCollisionSystem();
    pCollisionSystem->GenerateBoundingBoxInternal(shell, objs, count, mn, mx);
}

// cCollisionSystem::ChangeShell(cCollisionObject*, cCollisionShell*)  (OG 0x004b9900, 0x14 bytes)
// __thiscall MEMBER with a dead `this` (callers invoke it on pCollisionSystem), returning the object;
// direct field-set (obj->shell at +0), no forward. Null obj is a no-op. See the header for the evidence
// that this is NOT the `static __stdcall` it was previously modelled as.
cCollisionObject *cCollisionSystem::ChangeShell(cCollisionObject *obj, cCollisionShell *shell)
{
    if (obj == 0)
        return 0;
    obj->m_shell = shell;
    return obj;
}
