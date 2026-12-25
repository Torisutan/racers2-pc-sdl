// cBonusVortex (Bonus Vortex.cpp) — PC reconstruction. Byte-match target.
// PS2 oracle: __vt__12cBonusVortex @0x003a0cd0 (Bonus Vortex.cpp); PC vtable 0x00530c00 (primary),
// 0x00530bb0 (cGeneralStatic secondary base, installed at this+0x58).
//
// HOW LOCATED (PC): the register type-name string "cBonusVortex" @0x00541b7c drives cRegisterBonusVortex's
// static init (0x00439560); GetObjectSize returns the unique object size 0x3170 (0x00439670 = the only
// `mov eax,0x3170; ret` in the image). The PC cluster is 0x00439560..0x004399d0 + dtor chain at 0x004a3db0.
//
// cBonusVortex : cGeneralStatic : cObject. cGeneralStatic is multiply-inherited (a second vtable ptr lives at
// this+0x58). The structural leaves reconstructed here (GetObjectSize / ShutDownObject / ??_G / MakeGameObj)
// never touch the +0x58 base, so it is modelled as single inheritance with the exact field/size layout; the
// ctor (which installs the +0x58 vtable) is a documented floor.

#ifndef BONUSVORTEX_H
#define BONUSVORTEX_H
#include "LayoutCheck.h"

// cRenderer — ShutDownObject releases the vortex's textures. Singleton pointer at 0x00549dfc.
#include "Renderer.h"   // cRenderer spine (UnloadTexture)
#include "RenderQuad.h" // sRenderQuad (the two quad banks)
#include "ClassRegistration.h"   // cClassRegistration base

// sInitBonusVortex -- the spawn descriptor handed to the ctor. Its first 0xdc bytes are exactly an
// sInitGeneralStatic (cGeneralStatic(eObjType, sInitGeneralStatic*) is the base ctor) [inferred: base, not member];
// only +0xdc is read on PC (a lifetime/param field).
#include "InitGeneralStatic.h"   // sInitGeneralStatic (0xdc)
struct sInitBonusVortex : sInitGeneralStatic {
    int  fdc;                                // +0xdc
};
LR2_CHECK((unsigned)&((sInitBonusVortex *)0)->fdc == 0xdc);

#include "LegoBricks.h"                      // cGeneralStatic spine (cObject @+0 0x58 + cAtomPhysics @+0x58; sizeof 0xb4)

// **REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat `: cObject` view with a `char pad58[0xb4-0x58]`
// placeholder standing in for the secondary base). Deriving for real is what makes MSVC emit the adjustor
// thunk at 0x004bcd80 -- `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x004391c0 -- attested by LR2.MAP as
// @88@__dt__12cBonusVortexFv and impossible to write by hand.
//
// cBonusVortex — a spiralling particle effect object. Size 0x3170. Two texture-handle arrays populated by
// InitialiseObject: texB[16] @+0x23f8 and texA[6] @+0x3158 (both released by ShutDownObject, high index first).
struct cBonusVortex : cGeneralStatic {
    // Colours of the vortex and of its circle, by state of the bonus.
    static const cBGRA VortexColourUndetermined;         // 0x0056cb70
    static const cBGRA VortexColourEasy;                 // 0x0056c310
    static const cBGRA VortexColourHard;                 // 0x0056c33c
    static const cBGRA VortexCircleColourUndetermined;   // 0x0056c334
    static const cBGRA VortexCircleColourEasy;           // 0x0056cb20
    static const cBGRA VortexCircleColourHard;           // 0x0056c344
    int  m_bonusId;                          // +0xb4  bonus id (read by cStoryManager::IsBonusVortexActive/Activated)
    int  m_slotFlag;                         // +0xb8  ==1 selects bonus slot 1
    int  m_fbc;                              // +0xbc  PreventCollisionImpulse 0x00439b10 only reacts while it is
                                             //        1 (`cmp [ecx+0x64],1` off the +0x58 subobject); meaning TODO
    // +0xc0..+0xf7 (2026-12-04, from PS2 UpdateObject__12cBonusVortexFf 0x362510 and InitialiseObject):
    // names [inferred]. UpdateObject animates +0xd0..+0xf4; InitialiseObject seeds them all.
    Vector m_centre;                         // +0xc0  spawn position (y lowered by 3.5)
    float  m_scale;                          // +0xcc
    float  m_frameTimer;                     // +0xd0  += 60*dt; each whole unit steps m_frame
    int    m_frame;                          // +0xd4  0..15 texture-animation frame (texB index)
    float  m_spinA;                          // +0xd8  += 0.5*dt
    float  m_spinB;                          // +0xdc  += 2*dt
    float  m_spinC;                          // +0xe0  += 2.6*dt
    float  m_bladeAngle[5];                  // +0xe4  blade i turns at (i+3)*dt, alternating direction
    // The two render-quad banks InitialiseObject builds (RenderQuad.h layout: kind, mode, flags, material,
    // four 0x18 vertices with (u,v) = (0,0) (1,0) (0,1) (1,1)). 5 x 16 tornado quads, 5 x 6 wisp quads.
    sRenderQuad m_tornadoQuads[5][16];       // +0xf8..0x23f7  (mode 1, material texB[0])
    int  texB[16];                           // +0x23f8..0x2437  (16 texture handles)
    sRenderQuad m_wispQuads[5][6];           // +0x2438..0x3157 (mode 2, material texA[j], end vertices faded)
    int  texA[6];                            // +0x3158..0x316f  (6 texture handles)

    cBonusVortex(sInitBonusVortex *pInit);   // 0x004395b0
    // --- virtual table, exact PC slot order (cObject supplies slots 0..3) ---
    // ??_G 0x004391c0 + adjustor{88} thunk 0x004bcd80, both from this one declaration. Restores both
    // vtables (0x00530c00 @+0, 0x00530bb0 @+0x58) then tail-jmps ~cGeneralStatic 0x004a3db0.
    virtual ~cBonusVortex();                 // slot 0  (??_G at 0x004391c0)
    // SLOT METHODS RENAMED TO cObject's PLACEHOLDERS 2026-08-06 (Phase B): cObject now owns slots
    // 0..19, so these must OVERRIDE InitialiseObject/6/7 rather than declare new virtuals -- otherwise they
    // land at slot 20+ and every vcall through the class shifts. The attested names are kept in the
    // comments and on cObject's non-virtual views. See docs/ai/phaseb-loop-prompt.md (Path B).
    virtual void InitialiseObject();                 // slot 4  = InitialiseObject 0x00439680 (FP floor)
    virtual int  UpdateObject(float dt);         // slot 6  = UpdateObject      0x00439a20 (FP floor)
    virtual void ShutDownObject();                 // slot 7  = ShutDownObject    0x004399d0
    virtual void Render();                         // slot 12 = Render            0x00439bd0 (PS2 0x00362760)
    // 0x00439b50 -- called by InitialiseObject with ECX = this (a cBonusVortex) and one stack arg.
    // *** CONFLICT, NOT RESOLVED HERE: include/GoldenBrick.h:32 declares this SAME address as
    // `cGoldenBrick::FadeVisHelper(int)`. *** RESOLVED t322 -- THE FOLD HYPOTHESIS WAS RIGHT AND THE ORACLE
    // NAMES BOTH SIDES THE SAME THING. LR2.MAP carries TWO functions called SwitchVisOnOff(int), at the SAME
    // SIZE 0xD0: SwitchVisOnOff__12cBonusVortexFi (Bonus Vortex.cpp, PS2 0x00362690) and
    // SwitchVisOnOff__12cGoldenBrickFi (Golden Brick.cpp, PS2 0x00352400). Only ONE PC body survives, at
    // 0x00439b50 -- identical name, identical size, two classes, so of course they folded. Both invented
    // names (`FadeHelper` here, `FadeVisHelper` in GoldenBrick.h) are now the one attested name. The row
    // lives on THIS side because the address sits inside the contiguous /Gy- cBonusVortex cluster.
    // (The old note "status.json has NO ROW for it" was ALSO stale -- the row was created at tick 32r.) ***
    void SwitchVisOnOff(int on);             // 0x00439b50
    // 0x00439b10 -- lives in the SECONDARY vtable (0x00530bb0 + 0x34 = slot 13). An OVERRIDE of the
    // cAtomPhysics slot-13 virtual (full cAtomPhysics vtable modelled 30.11.2026), so `this` is the +0x58
    // subobject. Overriding an inherited slot adds none -- the _chk_ size guards below still hold.
    int  PreventCollisionImpulse(struct cCollisionInfo *info); // 0x00439b10
    virtual int  GetObjectSize() { return 0x3170; }            // slot 20 (0x00439670; ret 0x3170)
};

// Build-time guard for the layout note above: the base subobject must end exactly at +0xb4 so m_bonusId
// keeps its attested offset. A negative array size is the VC6-era static assert.
LR2_CHECK(sizeof(cGeneralStatic) == 0xb4);
LR2_CHECK(sizeof(cBonusVortex) == 0x3170);

// cRegisterBonusVortex — the factory-registry stub (global instance @0x0056c318, vtable 0x00530ba0). Its
// MakeGameObj virtual constructs a cBonusVortex from the spawn descriptor and returns it.
struct cRegisterBonusVortex : cClassRegistration {
    cRegisterBonusVortex() : cClassRegistration("cBonusVortex") {}   // inlined in the start-up code 0x00439560
    void *MakeGameObj(int version, void *pInit);   // 0x00439580
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterBonusVortex;   // 0x00541b78  (Bonus Vortex.cpp)

#endif // BONUSVORTEX_H
