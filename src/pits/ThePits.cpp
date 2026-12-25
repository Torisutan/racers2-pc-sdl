// The Pits.cpp - cThePits. PS2 twin The Pits.cpp / cThePits. Backend base.
#include "LegoBricks.h"   // cGeneralStatic::RealDtor 0x004a3db0 (the real base dtor body)
#include "MathsConstants.h"
#include "MiniFigConstants.h"

#include "ThePits.h"
#include "CollisionSystem.h"       // cCollisionInfo
#include "LegoObjectMessages.h"    // LRMSG_HitPits @0x00576fb0

// cThePits::cThePits(sInitThePits *)  (PC 0x00451b30, inlined on PAL) -- object type 9.
// VC6 keeps it out-of-line for MakeGameObj below.
cThePits::cThePits(sInitThePits *init)
    : cGeneralStatic(9, init)
{
}

// cThePits::~cThePits()  (OG 0x00451b90, 0x12 bytes) — restore both vtables (primary 0x00531cf0 @+0,
// secondary 0x00531ca0 @+0x58) then tail-call (jmp) the cGeneralStatic base dtor 0x004a3db0.
// VC6 keeps it out-of-line so the ??_G thunk emits a real masked-reloc CALL.
// The body is EMPTY on purpose: MSVC generates both vptr restores and the tail-jmp to ~cGeneralStatic
// 0x004a3db0 from the class shape, and derives ??_G plus the adjustor{88} thunk from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cThePits::~cThePits()
{
}

// cThePits::~cThePits() [scalar deleting destructor]  (OG 0x00451b70, 0x1e bytes) — MSVC ??_G thunk
// (vtable slot 0): run ~cThePits() (RealDtor 0x00451b90), then operator delete(this) iff the deleting
// flag (hidden arg bit0) is set.

// cThePits::ShutDownObject()  (OG 0x00451be0, 0x05 bytes; PS2 0x002d5cf0, vtable slot 7) — cThePits owns no
// teardown work of its own, so it simply tail-calls (jmp) the cGeneralStatic base ShutDownObject.
void cThePits::ShutDownObject()
{
    cGeneralStatic::ShutDownObject();   // cGeneralStatic::ShutDownObject PC 0x004bcef0 / PS2 0x00303170
}

// cThePits::PreventCollisionImpulse(cCollisionInfo*)  (OG 0x00451bf0, 0x38 bytes; PS2 0x002d5d00) -- of the
// two colliding bodies, pick the one that is NOT this pit and tell it (slot 15) "PIT SURFACE CONTACT" with
// a 0.3f impulse. Always returns 1. Same shape as cBonusVortex::PreventCollisionImpulse.
int cThePits::PreventCollisionImpulse(cCollisionInfo *info)
{
    cObject *other = info->bodyA->m_owner;
    if (this == other)
        other = info->bodyB->m_owner;

    float impulse = 0.3f;
    other->ProcessMessage(LRMSG_HitPits, &impulse);
    return 1;
}

// cThePits::InitialiseObject()  (OG 0x00451bb0, 0x28 bytes; PS2 0x002d5c70, vtable slot 4) — run the
// cGeneralStatic base init, then set the "pits initialised" state flag (bit 3 @+8) if it isn't already.
void cThePits::InitialiseObject()
{
    cGeneralStatic::InitialiseObject();   // cGeneralStatic::InitialiseObject 0x004a3de0 (real base)
    m_State.SetSleepingRender(1);
}

// ---------------------------------------------------------------------------------------------
// cRegisterThePits::MakeGameObj(int, void*)  (OG 0x00451c60, 0x38 bytes; PS2 cRegisterThePits::MakeGameObj
// @0x002d5d70) -- the object-registry factory: force the "needs physics" flag bit in the init block, then
// allocate a cThePits (0xb4 = its GetObjectSize) and construct it; null on allocation failure.
// ANCHORED 2026-08-05 by the Tier B anchor sweep (prologue `PUSH ESI` / `JZ +4; OR AL,4; MOV [reg],EAX` /
// `push 0xb4` at start+0x16 / `CALL 0x004a4190`). Same shape as cRegisterGoldenBrick::MakeGameObj 0x0043b4b0,
// plus the flag-set preamble that the GoldenBrick factory does not have.
extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)

void *cRegisterThePits::MakeGameObj(int version, void *initData)
{
    unsigned int *flags = (unsigned int *)initData;
    if ((*flags & 4) != 4)
        *flags = *flags | 4;
    return new cThePits((sInitThePits *)initData);
}

// cRegisterThePits::cRegisterThePits()  (OG 0x00451c40, 0x1a bytes; `ret` at 0x00451c59, then SIX `90`
// before cRegisterThePits::MakeGameObj at 0x00451c60 -- the +0x20 spacing this vein always shows).
// ORACLE: LR2.MAP 8521 places gRegisterThePits in `The Pits.cpp`, this TU; the .bss line at 23948 gives
// the object 0x1c bytes, exactly sizeof(cClassRegistration).
//
// The twelfth instance of the 0x1a registration idiom, and the THIRD in the absolute-addressing encoding
// (cRegisterClouds 0x0046b2a0, cRegisterSunFlare 0x0046f6d0): `b9 <imm32>` receiver (5B) +
// `c7 05 <abs32> <imm32>` store (10B). 5+5+5+10+1 == 0x1a, the same total as the `c7 06` register-form
// variants in cFlare/cSkyBox.
//
// The pushed literal is at 0x0054350c and READS "cThePits".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// **NOTE: THIS TU'S FACTORY IS 0x38, WHICH IS NOT ANY OF THE THREE SHAPES THE VEIN HAS CATALOGUED
// (0x22-0x25 separate-ctor, 0x3b-0x4e inlined-ctor, 0x105). It opens `push esi` / `mov esi,[esp+0xc]`
// rather than `push <sizeof>`, because it does flag work on the init data BEFORE allocating -- see the
// already-byte-matched body above. Recorded as an observation; the initialiser is unaffected.**

inline cRegisterThePits::cRegisterThePits()
    : cClassRegistration((char *)"cThePits")
{
}

cRegisterThePits gRegisterThePits;   // 0x0056f698
cClassRegistration *pRegisterThePits = &gRegisterThePits;   // 0x00543508
