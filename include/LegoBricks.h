// Lego Bricks.cpp - cLegoBrickObject. PS2 twin Lego Bricks.cpp / cLegoBrickObject. Anchored by GetObjectSize = `mov eax,0x104; ret`
// (unique @0x00403970, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef LEGOBRICKS_H
#define LEGOBRICKS_H
#include "LayoutCheck.h"

#include "Maths.h"   // Vector - spine value type (ctors + implicit copy-assign)
#include "Object.h"  // eObjType (spine type) - the 1-dword type tag passed by value to the base ctor
#include "MobilePhysics.h"   // cAtomPhysics -- the ATTESTED secondary base of cGeneralStatic @+0x58
#include "InitGeneralStatic.h"   // sInitGeneralStatic


// The brick spawn descriptor (type name from the cLegoBrickObject ctor). CreateALegoBrick 0x00403fd0 builds a
// sInitGeneralStatic and copies all 0x37 dwords of it into this record, so it adds no field [inferred base].
struct sInitLegoBrickObject : sInitGeneralStatic {
    sInitLegoBrickObject(const sInitGeneralStatic &init) : sInitGeneralStatic(init) {}
};

// cGeneralStatic - the static-object base of cLegoBrickObject (PS2 InitialiseObject chains
// cGeneralStatic::InitialiseObject, PC 0x004a3de0, which itself tail-chains cObject::InitialiseObject).
// Declared-only receiver view: cLegoBrickObject reaches it via a `this`-offset-0 cast (the flat-struct
// model avoids re-homing every field onto a real base). `Construct` is the real base ctor 0x004a3cd0.
// **REAL MULTIPLE INHERITANCE 2026-08-06.** Retail is `cGeneralStatic : cObject, cAtomPhysics` -- cObject
// at +0 (polymorphic, vptr@+0, size 0x58) and the cAtomPhysics subobject at +0x58, which is the `88` in
// the oracle's `@88@` adjustor-thunk names. That makes sizeof 0x58 + 0x5c = 0xb4, and cLegoBrickObject
// below independently corroborates it: its first OWN field (m_stateFlags) sits at exactly +0xb4.
struct cGeneralStatic : cObject, cAtomPhysics {
    // Out-of-line destructor in GenStatic.cpp (PC 0x004a3db0, PS2 0x003030b0).
    // Its primary vtable contains the compiler-generated deleting destructor at 0x004391c0.
    virtual ~cGeneralStatic();
    // DECLARED-ONLY base constructor, same entity as Construct() below (both 0x004a3cd0). Added 2026-08-06
    // so a REAL derived class can name it in a mem-initializer: that is the only form that makes MSVC build
    // the by-value eObjType temp DIRECTLY in the outgoing argument slot, which is the documented
    // eObjType-byval ctor floor. Purely additive -- cGeneralStatic had no usable implicit default ctor
    // anyway (cObject has no default ctor), so nothing could have been relying on one.
    cGeneralStatic(eObjType type, sInitGeneralStatic *init);  // 0x004a3cd0
    void Construct(eObjType type, sInitGeneralStatic *init);  // 0x004a3cd0 (real: cGeneralStatic::cGeneralStatic)
    void InitialiseObject();   // 0x004a3de0 (declared only; chains render-obj init + cObject::InitialiseObject)
    void ShutDownObject();     // 0x004bcef0 (declared only; cObject::ShutDownObject + cRenderObject::ShutDown)
};

// cLegoBrickObject state lives in a bit-flags word @+0xb4 (InitialiseObject sets it to 1). The select/
// wireframe/activate methods just toggle bits in it. Layout is opaque below +0xb4 (base + engine fields).
// **REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat view whose `char _pad00[0x48]` + `_pad4c` stood in
// for the whole cGeneralStatic base region). Deriving for real is what makes MSVC emit the three destructor
// symbols retail has, including the one that cannot be hand-written:
//   ??1cLegoBrickObject@@UAE@XZ     0x004039a0  real dtor -- vtable 0x0052f368 @+0 + 0x0052f318 @+0x58, then
//                                               tail-jmp ~cGeneralStatic 0x004a3db0 (read from the OG bytes)
//   ??_GcLegoBrickObject@@UAEPAXI@Z 0x00403980  scalar deleting dtor (slot 0 of the PRIMARY vtable)
//   [adjustor{88}] thunk            0x00403fa0  `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x00403980 = LR2.MAP's
//                                               @88@__dt__16cLegoBrickObjectFv.
// LAYOUT: the cGeneralStatic subobject is exactly 0xb4 and covers +0x00..0xb3, so the whole
// `_pad00 / m_renderObj / _pad4c` placeholder trio is absorbed by the base and m_stateFlags keeps its
// attested +0xb4. The render-object pointer at +0x48 lives inside the base subobject now and is reached
// by a `(char *)this + 0x48` cast (same instruction as the old named field).
struct cLegoBrickObject : cGeneralStatic {
    int    m_stateFlags;    // +0xb4  bit-flags word (InitialiseObject sets =1)
    Vector m_wireframePos;  // +0xb8  wireframe-effect position (zero-inited by InitialiseObject)
    int    field_c4;        // +0xc4
    int    field_c8;        // +0xc8  cleared by InitialiseObject
    // +0xcc/+0xd0 -- the unique-block id and quarter-turn rotation (0..3) this brick was built from. Names
    // [inferred] from their readers: cBrickManager::GetCurrentBrickUniqueID returns +0xcc, and
    // RotateSelectedBrick passes (+0xcc, +0xd0 + delta wrapped to 0..3) to ChangeBrickToNewUniqueBlock(id, rotation).
    int    m_uniqueId;      // +0xcc
    int    m_rotation;      // +0xd0
    void  *m_model;         // +0xd4  model pointer (from GetModelPointer)
    void  *m_modelDup;      // +0xd8  duplicate of m_model
    // +0xdc -- how many placed bricks sit ON this one: FlagCoveredBricks adds +1/-1 per XZ overlap and
    // CycleThruActiveBricks skips a brick while it is > 0. Name [inferred]; cleared by InitialiseObject.
    int    m_coveredCount;  // +0xdc
    // +0xe0..+0x103 -- the wireframe-fade effect state, read off its two writers StartFadingWireframeEffect
    // 0x00403e00 / SetNewWireframeEffectPos 0x00403ea0 (copy `from` to +0xe0, +0xe4 += m_wireframePos.y and
    // mirrored to +0xf0, +0xec = to.y + m_wireframePos.y, flag arg -> +0xf4, rate -> +0xf8, countdown +0xfc,
    // timer +0x100) and its reader Render 0x00403bf0 (SetPosition(+0xe0), then y replaced by +0xf0).
    // Fills the object exactly to GetObjectSize 0x104. Names [inferred].
    Vector m_wireframeStart;   // +0xe0
    float  m_wireframeTargetY; // +0xec
    float  m_wireframeY;       // +0xf0
    int    m_wireframeFlag;    // +0xf4
    float  m_wireframeRate;    // +0xf8
    int    m_wireframeCount;   // +0xfc
    float  m_wireframeTime;    // +0x100

    cLegoBrickObject(sInitLegoBrickObject &init);  // 0x00403890 (PS2 0x002c0fa0) -- base ctor + vtables + clear +0xd8
    virtual int  GetObjectSize() { return 0x104; }            // 0x00403970 (PS2 cLegoBrickObject::GetObjectSize) -- return 0x104
    void SelectBrick();              // 0x00403da0 (PS2 0x002c1720) -- set flag bit 0x20 @+0xb4
    void EndFadingWireframeEffect(); // 0x00403f90 (PS2 0x002c19a0) -- clear flag bit 0x100 @+0xb4
    void InitialiseObject();         // 0x004039c0 (PS2 0x002c10a0) -- reset state + fetch model + Deactivate
    int  UpdateObject(float dt);     // 0x00403a50 (vtable slot 6) -- hide/show + the wireframe-fade tick
    void Render();                   // 0x00403bf0 (vtable 0x0052f368 slot 12) -- the wireframe-fade pass
    void ShutDownObject();           // 0x00403a30 (PS2 0x002c1100) -- restore model slot + chain base ShutDown
    void *GetModelPointer();         // 0x004037e0 (Brick Modifier.cpp; declared only) -- *(*(this+0x48)+8)
    // 0x00403d10 (PS2 cLegoBrickObject::Activate, Lego Bricks.cpp) -- the exact complement of Deactivate
    // below: SET flag bits 4|5 @+0xb4 and clear the two hide/sleep bits @+8, where Deactivate clears bit 4
    // and sets them. Non-virtual and introduces a NEW name (no Activate exists on cObject or
    // cGeneralStatic, so nothing is hidden); the class already has a vtable, so this is layout-neutral.
    void Activate();                 // 0x00403d10
    void Deactivate();               // 0x00403d50 (PS2 0x002c1670; declared only here) -- clear active bit
    // Attested siblings the per-TU brick view used to carry (ps2_query cLegoBrickObject):
    void DeselectBrick();            // 0x00403db0 (PS2 0x002c1730)
    void MoveThisBrick(Vector &d);   // 0x004037f0 (PS2 0x002c0ee0, Brick Modifier.cpp)
    // 0x00403850 (PS2 cLegoBrickObject::PositionThisBrick, Brick Modifier.cpp) -- declared-only.
    // Places the brick at a WORLD position: reads the transform subobject at +0x58, vtable slot +0x14
    // (its GetPos), then writes the delta. Layout-neutral (non-virtual, class already has a vtable).
    void PositionThisBrick(Vector &p);   // 0x00403850
    // 0x00403ea0 (PS2 SetNewWireframeEffectPos__16cLegoBrickObjectFRC6VectorRC6Vectori) -- NAMED
    // 2026-08-01 from the cBrickManager::Update twin. Retarget the placement-preview wireframe.
    void SetNewWireframeEffectPos(const Vector &from, const Vector &to, int snapped);
    // 0x004037b0 (PS2 ChangeBrickModel__16cLegoBrickObjectFiiP6cModel) -- NAMED 2026-08-01 from the
    // ChangeBrickToNewUniqueBlock twin. Re-point this brick at another unique block's model.
    void ChangeBrickModel(int block, int rotation, struct cModel *model);
    void StartFadingWireframeEffect(const Vector &a, const Vector &b, int flag);  // 0x00403e00 (PS2 0x002c1820)
    // ??1 0x004039a0 + ??_G 0x00403980 + adjustor{88} thunk 0x00403fa0, all three from this one declaration.
    virtual ~cLegoBrickObject();
    void ChangeBrickProperties(char *);                                 // LR2.MAP, unused; return type [inferred]
    void HideBrick(int);                                                // LR2.MAP, unused; return type [inferred]
    void TagBrick();                                                    // LR2.MAP, unused; return type [inferred]
    void TurnMD2IntoALegoBrickObject(char *);                           // LR2.MAP, unused; return type [inferred]
    void UntagBrick();                                                  // LR2.MAP, unused; return type [inferred]
};

// Build-time guards for the layout note above: the base subobject must be exactly 0xb4 so m_stateFlags keeps
// its attested offset, and the modelled fields must still FIT inside the registered 0x104 (GetObjectSize).
// The wireframe-effect tail (+0xe0..+0x103) closes the object exactly at the registered size.
// A negative array size is the VC6-era static assert.
LR2_CHECK(sizeof(cGeneralStatic) == 0xb4);
LR2_CHECK(sizeof(cLegoBrickObject) == 0x104);

void operator delete(void *p);   // 0x004a41b0

#endif // LEGOBRICKS_H
