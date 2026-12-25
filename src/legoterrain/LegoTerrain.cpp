// Lego Terrain.cpp — cLegoTerrain object-registry factory. PS2 twin Lego Terrain.cpp. Backend base.

#include "LegoTerrain.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new

// cLegoTerrain::cLegoTerrain(sInitLegoTerrain&)  (OG 0x0044b170, 0x1e = 30 bytes, terminator `c2 04 00`
// at 0x0044b18d). Runs the cTerrain2 base ctor (0x004c81e0, init passed straight through); the two vptr
// stores that follow (0x005319c0 @+0, 0x00531970 @+0x58) are the compiler's own for cLegoTerrain : cTerrain2
// (MI: cObject + the secondary base @+0x58). De-rawed 2026-12-05 from explicit vptr stores.
cLegoTerrain::cLegoTerrain(sInitLegoTerrain &init)
    : cTerrain2(init)
{
}

// cRegisterLegoTerrain::MakeGameObj(int, void*)  (OG 0x0044b220, 0x25 bytes) — allocate a cLegoTerrain (0x4af0)
// and construct from init data; null on alloc fail. Size 0x4af0 collides with cTerrain2; disambiguated by the
// factory's ctor 0x0044b170 (the derived cLegoTerrain ctor, which calls the cTerrain2 base ctor 0x004c81e0).
void *cRegisterLegoTerrain::MakeGameObj(int version, void *initData)
{
    return new cLegoTerrain(*(sInitLegoTerrain *)initData);
}

// cLegoTerrain::InitialiseObject()  (OG 0x0044b1b0, 0x12 bytes; PS2 0x002f5fb0, vtable slot 4) — run the
// cTerrain2 base init, then store this terrain as the current-terrain reference (@ the host singleton +0x48).
//
// ⚠ THIS BODY WAS NAMED ShutDownObject UNTIL t560 AND ITS CALL WENT TO THE WRONG BASE METHOD. The golden
// stayed green throughout because the CALL OPERAND IS A MASKED RELOC -- the byte gate cannot see which
// function is called, only that a call of the right length is there. What settles it is the pair of
// callees plus the STORED VALUE, and both platforms agree:
//   here          CALL 0x004c84c0 = cTerrain2::InitialiseObject, then `mov [eax+0x48],esi`  (stores this)
//   PS2 0x2f5fb0  jal  0x00306b70 = cTerrain2::InitialiseObject, then `sw s0,72(v1)`        (stores this)
// and the sibling below is the exact mirror. 72 decimal is 0x48: the same member on both sides.
//
void cLegoTerrain::InitialiseObject()
{
    cTerrain2::InitialiseObject();   // 0x004c84c0
    gpRaceData->m_terrain = this;
}

// cLegoTerrain::ShutDownObject()  (OG 0x0044b1d0, 0x12 bytes; PS2 0x002f5fe0, vtable slot 7) — the mirror:
// run the cTerrain2 base teardown, then CLEAR the current-terrain reference.
//
// Found at t560 as the single real body in the 62-byte hole between the rowed ShutDownObject row above and
// cRegisterLegoTerrain::cRegisterLegoTerrain at 0x0044b200 (the rest of that hole is 14 pad bytes and a
// 5-byte e9 link stub). PC `mov dword ptr [eax+0x48],0` against PS2 `sw zero,72(v1)`.
void cLegoTerrain::ShutDownObject()
{
    cTerrain2::ShutDownObject();   // 0x004c8fe0
    gpRaceData->m_terrain = 0;
}

// cRegisterLegoTerrain::cRegisterLegoTerrain()  (OG 0x0044b200, 0x1a bytes; `ret` at 0x0044b219, then SIX
// `90` before cRegisterLegoTerrain::MakeGameObj at 0x0044b220 -- the +0x20 spacing.)
// ORACLE: LR2.MAP 7226 places gRegisterLegoTerrain in `Lego Terrain.cpp`, this TU; the .bss line at 24016
// gives the object 0x1c bytes, exactly sizeof(cClassRegistration).
//
// The sixteenth instance of the 0x1a registration idiom, and the SEVENTH in the absolute-addressing
// encoding: `b9 <imm32>` receiver (5B) + `c7 05 <abs32> <imm32>` store (10B). 5+5+5+10+1 == 0x1a.
// The call displacement is FORWARD here (0x0044b20f + 0x71ff1 == 0x004bd200), where the last two were
// backward -- which is exactly why the sign is computed rather than assumed.
//
// The pushed literal is at 0x00542ee4 and READS "cLegoTerrain".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// **NOTE THE TWO DISTINCT VTABLES: this initialiser stores 0x00531a14 into the REGISTRY object, which is
// NOT cLegoTerrain's own vtable 0x005319c0 recorded in the header. Registry and product each have their
// own. Slots of NEITHER were read.**
//
// Corroboration independent of the codegen: MakeGameObj at +0x20 opens `push 0x4af0` (imm32 form; far
// outside the sign-extended `6a imm8` range), the cLegoTerrain object size the header records -- itself
// shared with cTerrain2, which is why the header disambiguates this factory by the derived ctor instead.

inline cRegisterLegoTerrain::cRegisterLegoTerrain()
    : cClassRegistration((char *)"cLegoTerrain")
{
}

cRegisterLegoTerrain gRegisterLegoTerrain;    // 0x0056ec50
cClassRegistration *pRegisterLegoTerrain = &gRegisterLegoTerrain;   // 0x00542ee0
