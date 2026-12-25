// Patches.h -- globals of this compiland.

#ifndef LR2_PATCHES_H
#define LR2_PATCHES_H

#include "InitCObject.h"

extern sInitCObject DefaultState;   // 0x0067a418

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterPatch_vt;      // 0x005365c0 -- slots NOT read

#endif // LR2_PATCHES_H
