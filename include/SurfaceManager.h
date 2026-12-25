#ifndef LR2_SURFACEMANAGER_H
#define LR2_SURFACEMANAGER_H
#include "LayoutCheck.h"

#include "ClassRegistration.h"
#include "MobilePhysics.h"
#include "Object.h"

// PAL 0x0032f1f0 copies 64 property records and 64 strings. The field copies match
// cAtomPhysics::GetSurfacePropsAtPos at 0x00214830, and each string uses the twelve
// byte-pair copies seen for cObject's two String24 names at 0x00215d50. Member names are inferred.
struct sSurfaceManagerData {
    enum { SurfaceCount = 64 };
    sPhysicalSurfaceProps surfaces[SurfaceCount];
    String24 names[SurfaceCount];                 // +0x500
};

// Both factories copy the surface data immediately following the sInitCObject.
struct sInitSurfaceManager : sInitCObject {       // [inferred type name]
    sSurfaceManagerData data;                     // +0x34
};

// The PC base vtable at 0x00536d64 ends with two pure virtuals. The derived table
// at 0x00536d08 implements both and appends GetObjectSize.
class cSurfaceManagerBase : public cObject {
public:
    cSurfaceManagerBase(sInitCObject *init) : cObject(9, init, 0)
    {
        pSurfaceManager = this;
    }

    virtual ~cSurfaceManagerBase() { pSurfaceManager = 0; }
    virtual sPhysicalSurfaceProps *GetpSurface(int index) = 0; // PC slot 20
    virtual void CheatMode_RallySurfaces() = 0;                // PC slot 21
    static cSurfaceManagerBase *pSurfaceManager;               // 0x006843dc
};

class cSurfaceManager : public cSurfaceManagerBase {
public:
    cSurfaceManager(sInitSurfaceManager *init)
        : cSurfaceManagerBase(init), m_data(init->data) {}
    virtual sPhysicalSurfaceProps *GetpSurface(int index);     // 0x004e7de0
    virtual void CheatMode_RallySurfaces();                    // 0x004e7ec0
    virtual int GetObjectSize();                               // 0x004e7e80, slot 22

private:
    sSurfaceManagerData m_data;                   // +0x58
};

LR2_CHECK(sizeof(sSurfaceManagerData) == 0xb00);
LR2_CHECK(sizeof(cSurfaceManager) == 0xb58);

struct cRegisterSurfaceManager : cClassRegistration {
    cRegisterSurfaceManager() : cClassRegistration("cSurfaceManager") {}
    virtual void *MakeGameObj(int version, void *initData);
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterSurfaceManager;   // 0x0054af40  (Physical Surface Properties.cpp)

#endif
