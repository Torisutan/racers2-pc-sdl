// sInitGeneralMobile -- the cGeneralMobile spawn descriptor. NAME PS2-attested:
// __ct__14cGeneralMobileF8eObjTypeP18sInitGeneralMobile (GenMobile.cpp, PS2 0x3035b0 / PC 0x004bce10).

#ifndef LR2_INITGENERALMOBILE_H
#define LR2_INITGENERALMOBILE_H
#include "LayoutCheck.h"

#include "FileName.h"
#include "InitCObject.h"
#include "MobilePhysics.h"   // sInitMobilePhysics (+0x34)

// Layout read off both cGeneralMobile ctors (PC 0x004bce10, PS2 0x3035b0): the whole record goes to
// cObject (sInitCObject at +0x00), init+0x34 to cMobilePhysics(cObject*, const sInitMobilePhysics*),
// init+0x6c to CreateRenderObject as the model file and `init+0xec & 1` as its last argument.
// Same shape as sInitGeneralStatic (InitGeneralStatic.h). Descriptive field names are inferred.
struct sInitGeneralMobile : sInitCObject {
    sInitMobilePhysics mobilePhysics;   // +0x34 [inferred name]
    sFileName          modelFile;       // +0x6c [inferred name]
    unsigned int       renderFlag : 1;  // +0xec [inferred name] CreateRenderObject's last argument
    unsigned int       m_bit1 : 1;      // the start-up rows clear the whole word, not only bit 0 [inferred split]
    unsigned int       m_rest : 30;

    // [inferred] signature, from the start-up rows of the descriptors (0x00481050, 0x0048d410, 0x004836e0...):
    // three copied parts, then the flag word. Bit 0 is 1 only in DefaultLegoWeaponInit 0x00481210 and the
    // skeletons (BergInitSkel 0x0043dee0); the other rows give no value.
    sInitGeneralMobile(const sInitCObject &object, const sInitMobilePhysics &physics, const sFileName &model,
                       int flag = 0)
        : sInitCObject(object), mobilePhysics(physics), modelFile(model)
    {
        renderFlag = (unsigned int)flag & 1;
        m_bit1 = 0;
        m_rest = 0;
    }
};
LR2_CHECK(sizeof(sInitGeneralMobile) == 0xf0);

#endif
