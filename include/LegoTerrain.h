#ifndef LR2_LEGOTERRAIN_H
#define LR2_LEGOTERRAIN_H

#include "Terrain2.h"   // cTerrain2 spine -- the real base ShutDownObject (0x004c8fe0)

// Lego Terrain.cpp — cLegoTerrain object-registry factory (PS2 twin Lego Terrain.cpp / cRegisterLegoTerrain).
// cLegoTerrain is a cTerrain2 subclass (same object size 0x4af0); its ctor 0x0044b170 calls the cTerrain2 base
// ctor 0x004c81e0, then installs its own vtable 0x005319c0 + a secondary vptr @+0x58 (0x00531970). The 0x4af0
// size collides with cTerrain2, so this factory is disambiguated from cRegisterTerrain2 by that derived ctor.
// ShutDownObject stores `this` into the terrain-host singleton's +0x48 slot (the current-terrain reference).
// A named view of one slot (+0x48) of the race-data block @0x0053e3c0, whose canonical name is `gpRaceData`
// (ORACLE-ATTESTED: LR2.MAP .sdata 003A16E8, Game Control.cpp -- derivation in include/GameData.h).
// This header used to declare `cTerrainHost *g_terrainHost` for it, a second symbol on the address; the view
// TYPE is kept (it names +0x48) and reached by cast (alias collapse 2026-07-30). It was invisible to
// `link_gaps.py --aliases` until iter 6 because its comment put `*(cTerrainHost**)` before the address.
// (cTerrainHost retired 03.12.2026: the slot is sRaceData::m_terrain -- include/RaceData.h.)
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

// The ctor hands its init block straight to the cTerrain2 base ctor: sInitLegoTerrain extends sInitTerrain2.
struct sInitLegoTerrain : sInitTerrain2 {
};
// t560 -- THE PAIR BELOW WAS SWAPPED UNTIL NOW, AND A GREEN GOLDEN COULD NOT SEE IT. 0x0044b1b0 was
// declared and implemented as ShutDownObject; it is InitialiseObject. Both bodies are the same 0x12-byte
// shape -- call the cTerrain2 base method of the SAME NAME, then write the current-terrain reference at
// gpRaceData+0x48 -- and the only differences are the callee (a MASKED RELOC, invisible to the byte gate)
// and the stored VALUE. That value is the discriminator, and both platforms agree:
//   InitialiseObject  PC 0x0044b1b0 `mov [eax+0x48],esi` (this)   PS2 0x2f5fb0 `sw s0,72(v1)`   (this)
//   ShutDownObject    PC 0x0044b1d0 `mov [eax+0x48],0`            PS2 0x2f5fe0 `sw zero,72(v1)` (zero)
// 72 decimal is 0x48, the same member on both sides. Declaration order follows the PS2 vtable, which puts
// InitialiseObject at slot 4 and ShutDownObject at slot 7.
// cLegoTerrain : cTerrain2 (MI: cObject @+0, secondary base @+0x58) -- the ctor's two vptr stores
// (0x005319c0 @+0, 0x00531970 @+0x58) are the compiler's own, after the cTerrain2 base ctor.
struct cLegoTerrain : cTerrain2 {
    cLegoTerrain(sInitLegoTerrain &init);   // 0x0044b170
    void InitialiseObject();     // 0x0044b1b0 (slot 4) cTerrain2 base init + SET the current-terrain ref @host+0x48
    void ShutDownObject();       // 0x0044b1d0 (slot 7) cTerrain2 base teardown + CLEAR that reference
};
#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// cRegisterLegoTerrain derives from cClassRegistration: its file-scope initializer 0x0044b200 runs the
// base ctor with the name "cLegoTerrain" (@0x00542ee4) and then overwrites the base vtable with its own
// (0x00531a14 -- the REGISTRY's vtable, distinct from cLegoTerrain's own 0x005319c0). The registry object
// itself is gRegisterLegoTerrain @0x0056ec50.
struct cRegisterLegoTerrain : cClassRegistration {
    cRegisterLegoTerrain();                           // 0x0044b200  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x0044b220  new(0x4af0) + cLegoTerrain ctor
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterLegoTerrain;   // 0x00542ee0  (Lego Terrain.cpp)

// Compiler-emitted vtable: address claim only (reloc_target_check).
extern int cRegisterLegoTerrain_vt;      // 0x00531a14 -- slots NOT read

#endif // LR2_LEGOTERRAIN_H
