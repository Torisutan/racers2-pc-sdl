#ifndef LR2_THRUSTERMOBILE_H
#define LR2_THRUSTERMOBILE_H
#include "LayoutCheck.h"

#include "InitGeneralMobile.h"   // sInitGeneralMobile (0xf0) -- sInitThrusterMobile's base
#include "RGBA.h"
#include "GenMobile.h"   // cGeneralMobile spine -- the real base teardown (PC 0x004bcef0, PS2 0x00303760)

// Thruster Mobile.cpp — cThrusterMobile object-registry factory (PS2 twin Thruster Mobile.cpp / cRegisterThrusterMobile). cRegisterThrusterMobile::MakeGameObj
// correlated to the PS2 factory by unique object size 0x19c. Backend base.
// The last four words are copied into the object by its constructor. Field names [inferred].
struct sInitThrusterMobile : sInitGeneralMobile {
    cRGBA        thrusterFlareColour;   // +0xf0
    cRGBA        steamColour;           // +0xf4
    cRGBA        flareColour;           // +0xf8
    int          flareKind;             // +0xfc  which flare texture
};
LR2_CHECK(sizeof(sInitThrusterMobile) == 0x100);

// **REAL MULTIPLE INHERITANCE 2026-08-06.** Found by the `83 e9 58 e9` enumeration: cThrusterMobile is the
// ONLY unrowed DESTRUCTOR thunk in the image (the other 22 unrowed thunks are non-dtor / Phase B).
//   ??1cThrusterMobile@@UAE@XZ     0x00451d60  real dtor -- vtable 0x00531db0 @+0 + 0x00531d60 @+0x58,
//                                              then tail-jmp ~cGeneralMobile 0x004bcea0
//   ??_GcThrusterMobile@@UAEPAXI@Z 0x00451d40  scalar deleting dtor (UNTRACKED before this conversion)
//   [adjustor{88}] thunk           0x00452350  `83 e9 58` + `e9` JMP 0x00451d40 = @88@__dt__15cThrusterMobileFv
struct cSteamPoint;   // Waterfalls.h
struct cThrusterMobile : cGeneralMobile {
    // Own data (2026-12-04). The two thruster effects are cObjects: PS2 ShutDownObject__15cThrusterMobileFv
    // vcalls their slot 7 (ShutDownObject) then deletes them through slot 0. Names [inferred]. Size 0x19c.
    int      m_markersPlaced;    // +0x180  cleared by the constructor
    cSteamPoint *m_thrusterA;    // +0x184
    cSteamPoint *m_thrusterB;    // +0x188  (torn down first)
    cRGBA    m_thrusterFlareColour;       // +0x18c  the four words of sInitThrusterMobile
    cRGBA    m_steamColour;               // +0x190
    cRGBA    m_flareColour;               // +0x194
    int          m_flareKind;             // +0x198
    cThrusterMobile(sInitThrusterMobile &init);   // 0x00451cd0
    void ShutDownObject();       // 0x004520d0 (PS2 ShutDownObject__15cThrusterMobileFv, slot 7)
    void InitialiseObject();     // 0x00451d80 (slot 4) 
    int  GetEffectPosition(Vector &position, const char *name);   // 0x00452110 (PS2 0x00355980)
    int  UpdateObject(float dt); // folded onto 0x004047a0 (PS2 0x00355970)
    virtual ~cThrusterMobile();  // 0x00451d60 (+ ??_G 0x00451d40 + adjustor thunk 0x00452350)
};
LR2_CHECK(offsetof(cThrusterMobile, m_thrusterFlareColour) == 0x18c);
LR2_CHECK(sizeof(cThrusterMobile) == 0x19c);
// The cClassRegistration BASE is proved by the file-scope initialiser at 0x00452330: it pushes the string
// at 0x00543548 ("cThrusterMobile"), sets ecx to the global 0x0056f6e0, calls the shared base ctor
// 0x004bd200, and stores the registry vtable 0x00531e00 at +0.
#include "ClassRegistration.h"
struct cRegisterThrusterMobile : cClassRegistration {
    cRegisterThrusterMobile();                        // 0x00452330  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x4522f0  new(0x19c) + cThrusterMobile ctor
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterThrusterMobile;   // 0x00543518  (Thruster Mobile.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterThrusterMobile_vt;                // 0x00531e00 -- slots NOT read

#endif // LR2_THRUSTERMOBILE_H