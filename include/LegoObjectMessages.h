#ifndef LR2_LEGOOBJECTMESSAGES_H
#define LR2_LEGOOBJECTMESSAGES_H

// Lego Object Messages.cpp -- the engine message-name globals (String24, 0x18 bytes each, built at
// startup by the compiland's dynamic initializer). Names and declaration order: LR2.MAP .bss
// 0x00485370..0x004854f0; the PC literal pool 0x00548ff0..0x005490d4 holds the texts in the same order.
#include "String24.h"

extern String24 LRMSG_HitPits;               // 0x00576fb0  "PIT SURFACE CONTACT"
extern String24 LRMSG_HitPickup;             // 0x00577078  "HIT A PICKUP"
extern String24 LRMSG_HitGoldenBrick;        // 0x00577060  "HIT A GOLDEN BRICK"
extern String24 LRMSG_HitBonusVortex;        // 0x00576f50  "HIT A BONUS VORTEX"
extern String24 LRMSG_PlayerWantsWeapon;     // 0x00576f80  "PLAYER WANTS WEAPON"
extern String24 LRMSG_PlayerDemandsWeapon;   // 0x00576ff8  "PLAYER DEMANDS WEAPON"
extern String24 LRMSG_PlayerFiresWeapon;     // 0x00577010  "PLAYER FIRES WEAPON"
extern String24 LRMSG_HitByCorkScrew;        // 0x00576fc8  "HIT BY CORK SCREW"
extern String24 LRMSG_HitBySlizer;           // 0x00577048  "HIT BY SLIZER"
extern String24 LRMSG_HitByBloodhound;       // 0x00576fe0  "HIT BY BLOODHOUND"
extern String24 LRMSG_HitBonusPickup;        // 0x00576f68  "HIT A BONUS PICKUP"
extern String24 LRMSG_HitRacer;              // 0x00577030  "HIT A RACER"
extern String24 LRMSG_HitIceSpike;           // 0x00576f98  "HIT AN ICE SPIKE"

// The parameters of LRMSG_PlayerWantsWeapon and LRMSG_PlayerDemandsWeapon; the one of LRMSG_PlayerFiresWeapon is the racer.
struct sRacerWantsWeapon {
    struct cLegoRacer    *racer;
    struct cWeaponPickup *pickup;
};
struct sRacerDemandsWeapon {
    struct cLegoRacer *racer;
    int                weapon;
};

#endif // LR2_LEGOOBJECTMESSAGES_H
