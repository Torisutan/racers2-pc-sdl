
#include "LegoWeapon.h"   // cLegoWeapon base -- ShutDownObject PC 0x00451be0 (5-byte tail-jump to the folded base body 0x004bcef0), PS2 0x002e7a40
#include "GenMobile.h"    // cGeneralMobile spine -- the REAL base (dtor tail-jmp target 0x004bcea0)
// Weapon CorkScrew.cpp — cWeaponCorkScrew (the corkscrew/drill power-up, a cLegoWeapon subclass; multiply
// inherits a physics/collision base at this+0x58). PS2 twin Weapon CorkScrew.cpp / cWeaponCorkScrew.
// Stringless class anchored by GetObjectSize = `mov eax,0x5bc; ret` (unique @0x483ac0); primary vtable 0x5336b4.
// See [[legoweapons-subsystem]].

#ifndef WEAPONCORKSCREW_H
#define WEAPONCORKSCREW_H
#include "LayoutCheck.h"

struct cCollisionObject;
struct cWeaponSensor;   // WeaponSlizer.h
struct cSoundEffect;

// The three objects the corkscrew owns (@+0x1f4/+0x1f8/+0x208): its teardown runs their cObject::ShutDownObject
// (slot 7) and deletes them through the virtual dtor (slot 0, flag 1). +0x208 is also a mobile -- its
// collision object is read at +0x60 = cMobilePhysics(@+0x58)::m_collObj -- so it is at least a
// cGeneralMobile; the most-derived types are not attested [inferred]. (sCorkSub view retired 2026-12-11.)

// **REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat view whose `char pad00[0x60]` stood in for the whole
// base region; the ??_G was borrowed from the generic src/weapons/WeaponScalarDtor.cpp shape and re-homed
// here). Deriving for real is what makes MSVC emit the three destructor symbols retail has, including the
// one that cannot be hand-written:
//   ??1cWeaponCorkScrew@@UAE@XZ     0x00483b00  real dtor -- vtable 0x005336b4 @+0 + 0x00533664 @+0x58, then
//                                               tail-jmp ~cGeneralMobile 0x004bcea0 (read from the OG bytes)
//   ??_GcWeaponCorkScrew@@UAEPAXI@Z 0x00483ae0  scalar deleting dtor (slot 0 of the PRIMARY vtable)
//   [adjustor{88}] thunk            0x00485a00  `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x00483ae0 = LR2.MAP's
//                                               @88@__dt__16cWeaponCorkScrewFv.
// A cLegoWeapon subclass: the ctor 0x00483a50 runs cLegoWeapon's 0x004813c0 first. The real dtor's tail-jmp
// goes to ~cGeneralMobile, so the intervening cLegoWeapon has no destructor of its own.
// LAYOUT: the base subobject now occupies +0x00..0x5b, so the old `pad00[0x60]` placeholder shrinks to the
// 4 bytes that remain before coll60 at +0x60. The static asserts below fail the BUILD if that ever stops
// being true, rather than silently sliding every field down.
#include "RenderQuad.h"   // sRenderQuad -- the 0x70 mode-3 quad record

// The corkscrew's spawn record. Type name [inferred] after sInitWeaponSlizer: both records are built through a
// temporary sInitLegoWeapon (PC 0x00483880 and 0x0048b540 have the same extra copy; the bloodhound's has not).
struct sInitWeaponCorkScrew : sInitLegoWeapon {
    sInitWeaponCorkScrew(const sInitLegoWeapon &init) : sInitLegoWeapon(init) {}
};
extern sInitWeaponCorkScrew DefaultLWCorkScrewInit;   // 0x00573fb0

struct cWeaponCorkScrew : cLegoWeapon {
    // The two effect-time components; GetTotalWeaponEffectTime returns their sum. LR2.MAP .rodata
    // cWeaponCorkScrew::m_CorkBuildTime/m_CorkFireTime (PS2 4.5/0.0 == PC .rdata 0x0053365c/0x00533660).
    // Were the free globals g_corkBuildTime/g_corkFireTime until 16.12.2026 (wrong names).
    static const float m_CorkBuildTime;   // 0x0053365c
    static const float m_CorkFireTime;    // 0x00533660
    // Secondary (cMobilePhysics) vtable 0x00533664 (slot 0 = 0x0042f210 IsMobile), slots 11/12 -> the
    // `@88@` thunks 0x004859e0 / 0x004859f0. A REAL pair: LR2.MAP attests BOTH
    // @88@UpdatePhysics__16cWeaponCorkScrewFv and @88@PreparePhysics__16cWeaponCorkScrewFv, and both
    // addresses occur ONCE in .rdata. Targets 0x004857b0 / 0x00485520 also occupy PRIMARY slots 8/9 --
    // the two-vtable presence MSVC needs to emit the thunks. Primary vtable 0x005336b4, anchored by
    // slot 20 = 0x00483ac0 = GetObjectSize (byte-matched) and slot 0 = its own ??_G 0x00483ae0.
    // Declared-only: the real bodies are not reconstructed and each jmp operand is a masked reloc.
    // No ctor needed here -- this class already emits its vtable (its ??_G and the slot-18 dtor thunk
    // 0x00485a00 are both banked).
    virtual int UpdatePhysics();     // secondary slot 11 -> @88@ thunk 0x004859e0
    virtual int PreparePhysics();    // secondary slot 12 -> @88@ thunk 0x004859f0
    // 0x00485110 (primary slot 12; PS2 Render__16cWeaponCorkScrewFv 0x31d180) -- run the cObject base
    // render, then, only in state 3 (@+0x1a0), draw the eight 0x70-byte corkscrew segments from +0x22c,
    // each depth-sorted by cRenderer::GetZOrder on the position at segment+0x10.
    void Render();
    // (+0x60 coll60 is cMobilePhysics::m_collObj since the skeleton spine run 27.11.2026.)
    char              pad194[0x19c - 0x194];
    float             m_time;       // +0x19c  seconds since UseWeapon [inferred]
    int               m_phase;      // +0x1a0  3 = the corkscrew is drawn (Render); [name inferred]
    int               m_collided;   // +0x1a4 set to 1 by CollisionCallBack 0x00485980 (`[ecx+0x14c]` off the
                                    //        +0x58 subobject); meaning beyond "a collision happened": TODO
    int               m_released;   // +0x1a8  the fire button has been let go: the racer no longer rides along [inferred]
    // Launch state, set by UseWeapon from the racer's axes. Names [inferred].
    Vector            m_up;         // +0x1ac
    Vector            m_groundUp;   // +0x1b8  starts as m_up
    Vector            m_drive;      // +0x1c4  the facing times the launch impulse
    Vector            m_hold;       // +0x1d0  where it is held over the racer, in the racer's axes; UseWeapon (0, 2, 0) [inferred]
    Vector            m_furrowUp;   // +0x1dc  PreparePhysics 0x00485520 copies m_groundUp here
    float             m_driveSpeed; // +0x1e8  UseWeapon 50; PreparePhysics makes the wanted velocity this long
    char              pad1ec[0x1f0 - 0x1ec];
    int               m_i1f0;       // +0x1f0  UseWeapon 0
    cGeneralMobile   *sub1f4;    // +0x1f4
    cObject          *sub1f8;    // +0x1f8
    cBGRA             m_colour1fc; // +0x1fc  ActivateWeapon (255, 255, 128, 128) [inferred]
    cBGRA             m_colour200; // +0x200  ActivateWeapon (255, 255, 16, 128) [inferred]
    int               m_furrow;  // +0x204 cork furrow trail handle, -1 = none (StopFurrow) [inferred name]
    cWeaponSensor    *sub208;    // +0x208
    Vector            m_wantedVel;  // +0x20c  UpdatePhysics eases the velocity to it [inferred]
    // +0x218 the four engine-trail texture handles: UpdateEngineEffect (PS2 0x31d3c0) indexes them by
    // frame >> 1, ShutDownObject unloads all four. [name inferred]
    int               m_engineTex[4];  // +0x218..+0x227
    int               m_engineFrame; // +0x228  0..7, UpdateEngineEffect steps it; texture = m_engineTex[frame >> 1]
    sRenderQuad       m_quads[8];    // +0x22c..+0x5ab  the corkscrew segments (DrawBatch mode 3); ends at snd5ac
    cSoundEffect     *snd5ac;    // +0x5ac
    cSoundEffect     *snd5b0;    // +0x5b0
    cSoundEffect     *snd5b4;    // +0x5b4
    cSoundEffect     *snd5b8;    // +0x5b8

    cWeaponCorkScrew(sInitLegoWeapon *init);   // 0x00483a50 (PS2 0x0031b1f0)
    virtual ~cWeaponCorkScrew();       // 0x00483b00 (+ ??_G 0x00483ae0 + adjustor thunk 0x00485a00)
    virtual int   GetObjectSize() { return 0x5bc; }             // 0x00483ac0 (PS2 cWeaponCorkScrew::GetObjectSize) -- return 0x5bc
    // 0x00485980 (PS2 CollisionCallBack__16cWeaponCorkScrewFP14cCollisionInfoR16cPhysicsCollInfo
    // 0x0031dbf0, 12 bytes). OVERRIDE of cMobilePhysics slot 15 (secondary-only virtual, 30.11.2026):
    // `this` = the +0x58 subobject. Overriding adds no slot -- the slot belongs to cMobilePhysics.
    void  CollisionCallBack(struct cCollisionInfo *info, struct cPhysicsCollInfo &coll);   // 0x00485980
    // 0x00485990 (PS2 PreventCollisionImpulse__16cWeaponCorkScrewFP14cCollisionInfo 0x0031dc00, 132).
    // OVERRIDE of cMobilePhysics slot 13, same convention.
    int   PreventCollisionImpulse(struct cCollisionInfo *info);         // 0x00485990
    float GetTotalWeaponEffectTime();  // 0x00483ad0 (PS2 cWeaponCorkScrew::GetTotalWeaponEffectTime)
    int   UpdateObject(float dt);      // 0x00484a60  slot 6 (PS2 0x0031c910)
    void  InitialiseObject();          // 0x00483b20  slot 4 (PS2 0x0031b590)
    void  ShutDownObject();            // 0x004845b0  slot 7
    void  ActivateWeapon(cLegoRacer *racer);   // 0x004846c0 (PS2 0x0031c330)
    void  UseWeapon();                 // 0x00484750 (PS2 0x0031c3b0)
    void  InitEngineEffect();          // 0x00485270 (PS2 0x0031d270)
    void  DeactivateWeapon();          // 0x00484960
    void  AddFurrow(const Vector &position, int faint);      // 0x00485160 (LR2.MAP, unused)
    void  StopFurrow();                // 0x00485240
    void  UpdateEngineEffect();        // 0x004852e0 (PS2 UpdateEngineEffect__16cWeaponCorkScrewFv)
};

// Build-time guards for the layout note above: the base region must end exactly at +0x5c so coll60 lands on
// +0x60, and the whole object must still be the registered 0x5bc. Negative array size = VC6-era static assert.
LR2_CHECK(sizeof(cLegoWeapon) == 0x194);
LR2_CHECK((unsigned)&((cWeaponCorkScrew *)0)->sub1f4 == 0x1f4);
LR2_CHECK(sizeof(cWeaponCorkScrew) == 0x5bc);

#endif // WEAPONCORKSCREW_H
