// Patches.cpp — cRegisterPatch. PS2 twin Patches.cpp. Backend base.
//
// NEW TU, created 2026-09-02. The oracle owns exactly TWO functions in Patches.cpp:
// cRegisterPatch::MakeGameObj(int,void*) (PS2 0x00219f10, 120 bytes) and __sinit_Patches.cpp -- the
// latter being the PS2's own file-scope static-initialiser, i.e. the PS2 analogue of the .data
// dynamic-initializer table this function was found through. So this TU is small by construction.
//
// BOTH PC functions are now reconstructed and byte-identical: the initialiser 0x004c2f60 and
// MakeGameObj 0x004c2f80. The only oracle symbol left for Patches.cpp is __sinit_Patches.cpp itself,
// which has no separate PC function (the PC spreads it across the .data table + jmp thunk), so this TU
// is COMPLETE against the oracle.

#include "Object.h"            // eObjType (+ its declared-only copy ctor, for the by-value arg)
#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)
#include "LegoBricks.h"          // cGeneralStatic
#include "Patches.h"
#include "MathsConstants.h"
#include "MobilePhysics.h"       // sInitAtomPhysics

sInitCObject DefaultState(2, String24("NoName"), String24(""));   // 0x0067a418

static sInitAtomPhysics DefaultPatchAtomPhysics(   // 0x0067a450
    Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 1.0f, 1.0f, 0);

// cRegisterPatch — object-registry factory for cPatch (PS2 cRegisterPatch, Patches.cpp).
// ORACLE: LR2.MAP attests __vt__14cRegisterPatch and MakeGameObj__14cRegisterPatchFiPv in Patches.cpp.
// The ctor itself has NO oracle address row (the PS2 build inlines it into __sinit_Patches.cpp), so its
// identity comes from the DECODED OPERANDS below, not from a symbol.
struct cRegisterPatch : cClassRegistration {
    cRegisterPatch();                                 // 0x004c2f60  the file-scope initialiser
    void *MakeGameObj(int version, void *initData);   // 0x004c2f80
};

// cRegisterPatch::MakeGameObj(int, void*)  (OG 0x004c2f80, 0x34 bytes; PS2 0x00219f10) -- a patch is a plain cGeneralStatic: both
// builds allocate its 0xb4 bytes and call its constructor (PC 0x004a3cd0, PS2 0x00302f10).
void *cRegisterPatch::MakeGameObj(int version, void *initData)
{
    return new cGeneralStatic(9, (sInitGeneralStatic *)initData);
}

// cRegisterPatch::cRegisterPatch()  (OG 0x004c2f60, 0x1a bytes; `ret` at 0x004c2f79, then SIX 0x90 onto
// the 16-aligned 0x004c2f80, which is MakeGameObj.) The 0x1a registration idiom, absolute-addressing
// encoding: `68 <imm32>` string + `b9 <imm32>` receiver + `e8 <rel32>` base call +
// `c7 05 <abs32> <imm32>` vtable store + ret; 5+5+5+10+1 == 0x1a.
//
// EVERY OPERAND DECODED FROM THE BYTES -- four of the five instructions are masked relocs, so the score
// cannot tell this apart from any other registration initialiser in the image:
//   push 0x0054a65c  -- the string there READS "cPatch"
//   mov  ecx,0x0067a480  -- RegisterPatch
//   call 0x004bd200  -- cClassRegistration::cClassRegistration
//   mov  dword ptr [0x0067a480],0x005365c0  -- the REGISTRY's own vtable at object+0; NO SLOTS READ

inline cRegisterPatch::cRegisterPatch()
    : cClassRegistration((char *)"cPatch")
{
}

cRegisterPatch RegisterPatch;    // 0x0067a480
