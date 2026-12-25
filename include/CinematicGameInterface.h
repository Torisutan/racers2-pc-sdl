#ifndef LR2_CINEMATICGAMEINTERFACE_H
#define LR2_CINEMATICGAMEINTERFACE_H

// cCinematicGameInterfaceLR2 — the LR2 game-side implementation of the cinematic system's game interface
// (viewport count/camera queries + shot-list build). PS2 oracle: CinematicGameInterfaceLR2.cpp. PC cluster
// ~0x0045c340-0x0045c400; vtable 0x005324a0. Home TU: src/cinematicgameinterface/CinematicGameInterfaceLR2.cpp.
struct sCinematicShot;
struct cCamera;

// 0x0053e3c0 is gpRaceData (ORACLE-ATTESTED: LR2.MAP .sdata 003A16E8, Game Control.cpp -- see
// include/GameData.h for the full derivation). This header used to call it `g_cameraStateTable` (`int *`),
// a second symbol on the address; the int-array reading is kept as a CAST at the use sites.
// [0] == 1 -> split-screen -> 2 viewports; that is the same +0 "mode" word cRaceContext::mode names.
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
// g_viewportCameras: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

void operator delete(void *p);              // 0x004a41b0

// cCinematicGameInterface -- the abstract game interface the cinematic director calls (PS2: CinematicDirector.cpp,
// ~cCinematicGameInterface 0x278fa0, __vt 0x39bc20). PC base vtable 0x005324a0: slot 0 = the (ICF-folded) ??_G
// 0x0045c340, slots 1..5 = _purecall. Slot order from the LR2 vtable 0x00532488 (PS2 __vt 0x39bca0, confirmed).
struct cCinematicGameInterface {
    virtual ~cCinematicGameInterface() {}
    virtual void InitGameInterface() = 0;                                   // slot 1
    virtual void ShutdownGameInterface() = 0;                               // slot 2
    virtual int  GetNumViewports() = 0;                                     // slot 3
    virtual cCamera *GetViewportCamera(int viewport) = 0;                   // slot 4 (InitOperators stores it into cCinematicOperator::m_camera)
    // slot 5: fills `shots` (at most `max`) for a viewport and returns how many it wrote -- SelectShot 0x0045c010
    // stores the result as its shot count (+0xc10). Parameter names [inferred].
    virtual int  BuildShotList(int viewport, int max, sCinematicShot *shots) = 0;
};

// The LR2 implementation (vtable 0x00532488). Its ??_G 0x0045c340 is compiler-generated from the inline virtual
// dtor: the LR2 vptr restore is dead-stored away and only the base vptr (0x005324a0) store survives, exactly the
// PS2 __dt__26cCinematicGameInterfaceLR2Fv 0x27a050 sequence (LR2 vt, then base vt, then delete).
struct cCinematicGameInterfaceLR2 : cCinematicGameInterface {
    cCinematicGameInterfaceLR2();        // 0x0045c330 (PS2 0x279d80)
    virtual ~cCinematicGameInterfaceLR2() {}
    virtual void InitGameInterface() {}       // PS2 0x279da0 (8 bytes: empty); PC slot -> shared empty 0x00479030
    virtual void ShutdownGameInterface() {}   // PS2 0x279db0 (8 bytes: empty); PC slot -> shared empty 0x00479030
    virtual int  GetNumViewports();           // 0x0045c360  (*((int *)gpRaceData) == 1) ? 2 : 1  (branchless sbb)
    virtual cCamera *GetViewportCamera(int viewport); // 0x0045c370 (gTheGameManager.m_cameras[viewport])
    virtual int  BuildShotList(int viewport, int max, sCinematicShot *shots);   // 0x0045c380 (PS2 0x00279e00)
    int _unk04;   // +0x04  never touched by a measured body; the object is 8 bytes (new(8) on both builds)
};

#endif // LR2_CINEMATICGAMEINTERFACE_H
