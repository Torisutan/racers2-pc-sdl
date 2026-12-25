// LegoObjectMessages.cpp -- engine message-name globals (PC reconstruction).
// OG compiland: "Lego Object Messages.cpp". LR2.MAP: every LRMSG_* is a 0x18-byte .bss object of this
// compiland (LRMSG_HitPits 00485370 .. LRMSG_HitIceSpike 004854f0), constructed at startup by
// `__sinit_Lego Object Messages.cpp`; a file-scope String24 built from a literal is the PC shape (MSVC6
// lowers it to the CRT dynamic initializer). Declaration order = the MAP .bss order, which the PC literal
// pool 0x00548ff0..0x005490d4 repeats string for string (07.12.2026).

#include "LegoObjectMessages.h"
#include "MathsConstants.h"

String24 LRMSG_HitPits("PIT SURFACE CONTACT");
String24 LRMSG_HitPickup("HIT A PICKUP");
String24 LRMSG_HitGoldenBrick("HIT A GOLDEN BRICK");
String24 LRMSG_HitBonusVortex("HIT A BONUS VORTEX");
String24 LRMSG_PlayerWantsWeapon("PLAYER WANTS WEAPON");
String24 LRMSG_PlayerDemandsWeapon("PLAYER DEMANDS WEAPON");
String24 LRMSG_PlayerFiresWeapon("PLAYER FIRES WEAPON");
String24 LRMSG_HitByCorkScrew("HIT BY CORK SCREW");
String24 LRMSG_HitBySlizer("HIT BY SLIZER");
String24 LRMSG_HitByBloodhound("HIT BY BLOODHOUND");
String24 LRMSG_HitBonusPickup("HIT A BONUS PICKUP");
String24 LRMSG_HitRacer("HIT A RACER");
String24 LRMSG_HitIceSpike("HIT AN ICE SPIKE");
