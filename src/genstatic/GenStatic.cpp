// GenStatic.cpp — cGeneralStatic, the base for static (non-mobile) game objects. PS2 twin GenStatic.cpp /
// cGeneralStatic (LR2.MAP). Its ShutDownObject is the shared base teardown that many static-object subclasses
// (cLegoBrickObject, cBonusVortex, cGoldenBrick, ...) chain to via their own slot-7 ShutDownObject. Backend base.

#include "LegoBricks.h"   // cGeneralStatic view (declared-only receiver; m_renderObj sub-object @+0x48)

#include "RenderObject.h"   // cRenderObject spine (ShutDown 0x004a9b40 / Initialise 0x004a9880)
#include "MathsConstants.h"

// Base init/teardown callees (declared-only, reloc-masked thiscalls).

// cGeneralStatic::ShutDownObject()  (OG 0x004bcef0, 0x12 bytes; PS2 0x00303170) — run the cObject base
// shutdown, then shut down the owned render object (@+0x48).
void cGeneralStatic::ShutDownObject()
{
    cObject::ShutDownObject();
    ((cRenderObject *)((void *)cObject::m_renderObject))->ShutDown();
}

// cGeneralStatic::InitialiseObject()  (OG 0x004a3de0, 0x14 bytes; PS2 0x00303140) — initialise the owned render
// object (@+0x48) first, then run the cObject base init.
void cGeneralStatic::InitialiseObject()
{
    ((cRenderObject *)((void *)cObject::m_renderObject))->Initialise();
    cObject::InitialiseObject();
}


// cGeneralStatic::~cGeneralStatic() (PC 0x004a3db0, PS2 0x003030b0).
// Delete the render object; real MI base destructors emit both vtable restores and the cObject call.
cGeneralStatic::~cGeneralStatic()
{
    DeleteRenderObject();
}

// ---------------------------------------------------------------------------------------------------
// cGeneralStatic::cGeneralStatic(eObjType, sInitGeneralStatic*)  (OG 0x004a3cd0, 0xda = 218 bytes,
// terminator `c2 08 00` at 0x004a3da7 then three 0x90 before RealDtor at 0x004a3db0 -- SIZE VERIFIED AT
// THE TERMINATOR). The declaration already exists in include/LegoBricks.h, so no header edit.
//
// 2026-09-03: FOUR LOCAL PLACEHOLDERS RETIRED IN FAVOUR OF THE CANONICAL MATHS TYPES. This file used to
// declare `sGenStaticQuat`/`sGenStaticVec` POD views plus `sGenStaticQOps::Fn4a5310` and
// `sGenStaticMtx::SetFromQuat`, with the note "declared locally rather than using Maths.h's
// Quaternion/Vector: the sizes are what matter here and Maths.h is not in this TU". The sizes were
// right, but BOTH CALLEES ARE CANONICAL MATHS METHODS THAT WERE ALREADY DECLARED:
//   0x004a5310 = Quaternion::Normalise()            (Maths.h; returns float, which the OG discards
//                                                    with a bare `fstp st0` -- that is what the
//                                                    declared float return produces)
//   0x004a4d30 = Matrix::operator=(const Quaternion&) (Maths.h; PS2 0x002e39f0)
// Including Maths.h costs nothing here and removes two invented names. Codegen is unchanged -- the
// struct sizes are identical (Quaternion 4 dwords, Vector 3) and both calls are masked relocs; the ctor
// was re-measured across the change (42.2 pct skeleton / 92.3 CF, 76 OG insns vs 71, unmoved).
#include "Maths.h"   // Quaternion / Vector / Matrix
#include "InitGeneralStatic.h"   // sInitGeneralStatic (+0x34 atomPhysics, +0x5c modelFile)

// cRegisterGenStatic / cRegisterMergedGenStatic -- the object-registry factory objects for "cGeneralStatic"
// and "cMergedGeneralStatic". Each load-time initializer is the inlined ctor (26 bytes: push the class-name
// string, `mov ecx,<object>`, call the cClassRegistration base ctor 0x004bd200, store this class's vtable),
// the same shape as cRegisterFlare (src/flare/cFlare.cpp). Definition order = initializer order:
// 0x004a3e10 (thunk 0x004a3e00) then 0x004a3e40 (thunk 0x004a3e30). The two vtables differ (0x0053533c /
// 0x0053534c), so they are two classes.
// 2026-12-09 Shank-Mods/port1; shape matches Shank-Mods/racers2 (reference only).
#include "GenStatic.h"   // pRegisterGenStatic, pRegisterMergedGenStatic
#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

struct cRegisterGenStatic : cClassRegistration {
    cRegisterGenStatic();
    void *MakeGameObj(int version, void *initData);   // 0x004a3e60
};

inline cRegisterGenStatic::cRegisterGenStatic()
    : cClassRegistration((char *)"cGeneralStatic")
{
}

struct cRegisterMergedGenStatic : cClassRegistration {
    cRegisterMergedGenStatic();
    void *MakeGameObj(int version, void *initData);   // 0x004a3e60, the same body folded (PS2 0x003031a0)
};

inline cRegisterMergedGenStatic::cRegisterMergedGenStatic()
    : cClassRegistration((char *)"cMergedGeneralStatic")
{
}

cRegisterGenStatic gRegisterGenStatic;               // 0x00578c18
cClassRegistration *pRegisterGenStatic = &gRegisterGenStatic;   // 0x00549a74
cRegisterMergedGenStatic gRegisterMergedGenStatic;   // 0x00578c38
cClassRegistration *pRegisterMergedGenStatic = &gRegisterMergedGenStatic;   // 0x00549a78

// 08.12.2026: rewritten on the real bases. The PS2 twin 0x302f10 is exactly cObject(type, init, this) +
// the inline cAtomPhysics(this, &init->atomPhysics) + CreateRenderObject(init->modelFile, pos, quat, 0)
// (0x004aa410, PS2-attested). PS2 fetches pos/quat through GetPosition()/GetQuaternion(); the PC passes the
// member addresses directly.
cGeneralStatic::cGeneralStatic(eObjType type, sInitGeneralStatic *init)
    : cObject(type, init, this), cAtomPhysics(this, &init->atomPhysics)
{
    CreateRenderObject(init->modelFile, &pos, &quat, 0);
}

// cRegisterGenStatic::MakeGameObj(int, void *)  (PC 0x004a3e60, PAL 0x003033b0) -- object type 9. Bit 2 of the
// control word is forced on for every object this factory spawns.
void *cRegisterGenStatic::MakeGameObj(int version, void *initData)
{
    sInitGeneralStatic *init = (sInitGeneralStatic *)initData;
    if ((init->ctl & 4) != 4)
        init->ctl |= 4;
    return new cGeneralStatic(9, init);
}

// cRegisterMergedGenStatic::MakeGameObj(int, void *)  (PAL 0x003031a0) -- the same statements; the PC linker folded it with
// the one above: both vtables, 0x0053533c and 0x0053534c, hold 0x004a3e60.
void *cRegisterMergedGenStatic::MakeGameObj(int version, void *initData)
{
    sInitGeneralStatic *init = (sInitGeneralStatic *)initData;
    if ((init->ctl & 4) != 4)
        init->ctl |= 4;
    return new cGeneralStatic(9, init);
}
