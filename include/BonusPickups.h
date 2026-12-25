#ifndef LR2_BONUSPICKUPS_H
#define LR2_BONUSPICKUPS_H

// Bonus Game Pickups.cpp — cBonusPickup object-registry factory (PS2 twin Bonus Game Pickups.cpp / cRegisterBonusPickup). Object size 0x1c4; assigned
// via ctor disambiguation: object-type tag 0xa (== PS2 objType 0xa00) + cGeneralMobile base ctor + secondary vptr; size 0x1c4 collides with cAwardDisplay (a cGeneralStatic subtype). Backend base.
#include "BonusGamePickups.h"   // cBonusPickup spine (full layout + ctor)

// The registry's compiler-emitted vtable: an address claim only (reloc_target_check); no slots read.
extern int cRegisterBonusPickup_vt;     // 0x00534530

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterBonusPickup;   // 0x00549334  (Bonus Game Pickups.cpp)

#endif // LR2_BONUSPICKUPS_H