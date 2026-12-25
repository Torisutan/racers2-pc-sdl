// CDF MiniFigs.cpp -- globals of this compiland.

#ifndef LR2_CDFMINIFIGS_H
#define LR2_CDFMINIFIGS_H

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterMiniFig;   // 0x00541fec  (CDF MiniFigs.cpp)

// Compiler-emitted vtable: address claim only (reloc_target_check).
extern int cRegisterMiniFig_vt;      // 0x00531028

// The character-name table a minifig descriptor's index selects (PS2 MiniFigCharacters; PC 0x00541f10:
// "alexis sanister", "rocket racer", "postman", ...).
extern const char *MiniFigCharacters[];   // 0x00541f10

#endif // LR2_CDFMINIFIGS_H
