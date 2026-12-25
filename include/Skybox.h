#ifndef LR2_SKYBOX_H
#define LR2_SKYBOX_H
#include "LayoutCheck.h"

#include "FileName.h"
#include "Object.h"

struct Vector;

// Skybox.cpp. The PAL factory at 0x00302e00 passes the descriptor to cObject
// and its file name to cObject::CreateRenderObject.
struct sInitSkyBox : sInitCObject {
    sFileName modelFile;     // +0x34 [inferred]
};


struct cSkyBox : cObject {
    cSkyBox(sInitSkyBox *init);        // 0x004e8ea0, PAL __ct__7cSkyBoxFP11sInitSkyBox
    virtual ~cSkyBox();               // 0x004e8f80, deleting destructor 0x004e8f60
    virtual void InitialiseObject();          // InitialiseObject, 0x004e8fc0, PAL 0x00302890
    virtual int ReInitialisable() { return 0; }   // ReInitialisable, PAL 0x00302df0
    virtual void ShutDownObject();          // ShutDownObject, 0x004e9360
    void SetPosition(const Vector &pos);   // 0x004e9390

    int m_texture;                    // +0x58, default environment map texture handle
};
LR2_CHECK(sizeof(cSkyBox) == 0x5c);

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterSkyBox;   // 0x0054aff4  (Skybox.cpp)

#endif // LR2_SKYBOX_H
