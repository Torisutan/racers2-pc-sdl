// GenStatic.cpp -- globals of this compiland.

#ifndef LR2_GENSTATIC_H
#define LR2_GENSTATIC_H

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterGenStatic;   // 0x00549a74  (GenStatic.cpp)
extern cClassRegistration *pRegisterMergedGenStatic;   // 0x00549a78  (GenStatic.cpp)

#endif // LR2_GENSTATIC_H
