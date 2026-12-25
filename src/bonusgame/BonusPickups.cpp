// Bonus Game Pickups.cpp — cBonusPickup object-registry factory. PS2 twin Bonus Game Pickups.cpp. Backend base.

#include "BonusPickups.h"

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
// placement new now comes from CollisionSystem.h (included here); a second definition is C2084.

// The registry entry of this file, constructed at start-up by 0x00496490.
#include "ClassRegistration.h"

struct cRegisterBonusPickup : cClassRegistration {
    cRegisterBonusPickup() : cClassRegistration("cBonusPickup") {}
    void *MakeGameObj(int version, void *initData);   // slot 1, 0x00496450, 0x25
};

// cRegisterBonusPickup::MakeGameObj(int, void*)  (OG 0x496450, 0x25 bytes) — allocate a cBonusPickup (0x1c4) and construct from the
// init data; null on alloc fail. Size-collision assignment disambiguated by: object-type tag 0xa (== PS2 objType 0xa00) + cGeneralMobile base ctor + secondary vptr; size 0x1c4 collides with cAwardDisplay (a cGeneralStatic subtype).
void *cRegisterBonusPickup::MakeGameObj(int version, void *initData)
{
    // t287: the parameter is a POINTER to sInitGeneralMobile, not a reference to an invented
    // `sInitBonusPickup` -- LR2.MAP's __ct__12cBonusPickupFP18sInitGeneralMobile settles it. The
    // emitted bytes are unchanged (a reference argument is passed as the same pointer value); this
    // row was re-measured after the change and is still byte-identical.
    return new cBonusPickup((sInitGeneralMobile *)initData);
}

cRegisterBonusPickup theBonusPickupRegistration;   // 0x005781f8  [ORACLE NAME]
cClassRegistration *pRegisterBonusPickup = &theBonusPickupRegistration;   // 0x00549334
