#ifndef LR2_INITGENERALSTATIC_H
#define LR2_INITGENERALSTATIC_H
#include "LayoutCheck.h"

#include "FileName.h"
#include "InitCObject.h"
#include "Maths.h"
#include "MobilePhysics.h"   // sInitAtomPhysics (second base, +0x34)

// PC 0x004a3cd0 and PAL 0x00302f10. Descriptive field names are inferred.
struct sInitGeneralStatic : sInitCObject {
    // +0x34..+0x5b: the cAtomPhysics init record, passed to cAtomPhysics(cObject*, const sInitAtomPhysics*).
    // A MEMBER, not a second base: the PS2 ctor 0x302f10 reads init+0x34.. with no null-guarded conversion.
    sInitAtomPhysics atomPhysics;       // +0x34 [inferred name]
    sFileName modelFile;                // +0x5c  passed to CreateRenderObject

    // [inferred] The sInitGeneralMobile pattern: three copied parts. cScrollingMenu::InitIconObjects 0x004624c0
    // builds the three temporaries and copies them in (13, 10 and 32 dwords).
    sInitGeneralStatic(const sInitCObject &object, const sInitAtomPhysics &atom, sFileName model)
        : sInitCObject(object), atomPhysics(atom), modelFile(model) {}
};
LR2_CHECK(sizeof(sInitGeneralStatic) == 0xdc);

#endif
