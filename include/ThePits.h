// The Pits.cpp - cThePits. PS2 twin The Pits.cpp / cThePits. Anchored by GetObjectSize = `mov eax,0xb4; ret`
// (unique @0x00451b60, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef THEPITS_H
#define THEPITS_H

#include "InitGeneralStatic.h"   // sInitGeneralStatic
#include "LegoBricks.h"   // cGeneralStatic spine -- the real base InitialiseObject (0x004a3de0)

// cThePits : cGeneralStatic (primary vtable 0x00531cf0 @+0) + secondary interface (vtable 0x00531ca0
// @+0x58). Multiple inheritance (PS2 @88@PreventCollisionImpulse thunk). Registered "cThePits", size
// 0xb4, made via new(0xb4)+ctor 0x00451b30. Base dtor cGeneralStatic::~ = 0x004a3db0.
void operator delete(void *p);          // 0x004a41b0
// The registry init block handed to MakeGameObj. The ctor passes it unchanged to cGeneralStatic; own members,
// if any, are never read. [inferred base]
struct sInitThePits : sInitGeneralStatic {
};
// **REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat method view with a hand-written
// RealDtor/ScalarDeletingDtor pair and manual vtable stores). Deriving for real is what makes MSVC emit
// the adjustor thunk at 0x00451ca0 -- `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x00451b70 -- attested by LR2.MAP as
// @88@__dt__8cThePitsFv, and impossible to write by hand. No layout impact: this view has no explicit
// fields, everything is reached by `(char *)this + off` casts.
struct cThePits : cGeneralStatic {
    cThePits(sInitThePits *init);       // 0x00451b30 (inlined on PAL)
    virtual int   GetObjectSize() { return 0xb4; }   // 0x00451b60 (PS2 cThePits::GetObjectSize) -- return 0xb4
    void  InitialiseObject();           // 0x00451bb0  (slot 4) base init + set state flag bit 3 (@+8)
    void  ShutDownObject();             // 0x00451be0  (slot 7) tail-call the cGeneralStatic base teardown
    // 0x00451bf0 (PS2 cThePits::PreventCollisionImpulse 0x002d5d00). OVERRIDE of the cAtomPhysics slot-13
    // virtual reached through the +0x58 subobject; always returns 1 (impulse prevented).
    int   PreventCollisionImpulse(struct cCollisionInfo *info);   // 0x00451bf0
    // ??1 0x00451b90 + ??_G 0x00451b70 + adjustor{88} thunk 0x00451ca0, all three from this one
    // declaration. Restores both vtables (0x00531cf0 @+0, 0x00531ca0 @+0x58) then tail-jmps ~cGeneralStatic 0x004a3db0.
    virtual ~cThePits();
};

// cRegisterThePits -- the object-registry factory for cThePits (PS2 cRegisterThePits, The Pits.cpp).
// Anchored 2026-08-05 by the Tier B sweep: PC 0x00451c60, PS2 0x002d5d70.
#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// cRegisterThePits derives from cClassRegistration: its file-scope initializer 0x00451c40 runs the base
// ctor with the name "cThePits" (@0x0054350c) and then overwrites the base vtable with its own
// (0x00531d44). The registry object itself is gRegisterThePits @0x0056f698.
struct cRegisterThePits : cClassRegistration {
    cRegisterThePits();                               // 0x00451c40  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x00451c60
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterThePits;   // 0x00543508  (The Pits.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterThePits_vt;      // 0x00531d44 -- slots NOT read

#endif // THEPITS_H
