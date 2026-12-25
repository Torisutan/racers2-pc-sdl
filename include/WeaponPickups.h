// Weapon Pickups.cpp — cWeaponPickup. PS2 twin Weapon Pickups.cpp / cWeaponPickup. Stringless cLegoWeapon subclass anchored by GetObjectSize
// = `mov eax,0xd0; ret` (unique @0x00489250). See [[legoweapons-subsystem]].

#ifndef WEAPONPICKUPS_H
#define WEAPONPICKUPS_H
#include "LayoutCheck.h"

#include "LegoBricks.h"   // cGeneralStatic spine -- the real base teardown (PC 0x004bcef0, PS2 0x00303170)

// cWeaponPickup : cGeneralStatic (primary vtable 0x00533a38 @+0) + secondary interface (vtable 0x005339e8
// @+0x58). Multiple inheritance. Registered "cWeaponPickup"@0x548b88, size 0xd0, made via new(0xd0)+ctor
// 0x00489220. Base dtor cGeneralStatic::~ = 0x004a3db0.
void operator delete(void *p);          // 0x004a41b0
#include "InitGeneralStatic.h"
// The ctor passes the record straight on as a sInitGeneralStatic; no member of its own is used [inferred base].
struct sInitWeaponPickup : sInitGeneralStatic {
};
struct cCollisionObject;
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830

// **REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat method view with a hand-written
// RealDtor/ScalarDeletingDtor pair and manual vtable stores). Deriving for real is what makes MSVC emit
// the adjustor thunk at 0x00489a00 -- `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x00489260 -- attested by LR2.MAP as
// @88@__dt__13cWeaponPickupFv, and impossible to write by hand. No layout impact: this view has no explicit
// fields, everything is reached by `(char *)this + off` casts.
struct cGeneralMobile;
struct cSoundEffect;   // the cSoundInterface::SfxGetSound handle
struct cWeaponPickup : cGeneralStatic {
    static const float m_SpawnTime;   // 0x005339e0  LR2.MAP, unused; seconds in status 1
    static const float m_WaitTime;    // 0x005339e4  LR2.MAP, unused; seconds until the next brick
    // ---- OWN DATA (03.12.2026), cGeneralStatic ends at 0xb4, GetObjectSize = 0xd0. Names [inferred]; the
    // shape mirrors cBonusPickup (state / timer / spawn / bob phase), whose +0x184 spawn is the same
    // new(0x180) + 0x004cce10 object.
    int             m_status;      // +0xb4  SetStatus mode (0..3); UpdateObject switches on it
    float           m_stateTimer;  // +0xb8  per-status timer (2.0f / 0 / 10.0f seeds)
    int             m_fBC;         // +0xbc  InitialiseObject 0; role unattested
    cGeneralMobile *m_spawn;       // +0xc0  the visible brick (cObject slots 0/4/7, m_State.m_flags, m_collObj)
    float           m_spin;        // +0xc4  UpdateFloatingBrick spin angle
    float           m_bobPhase;    // +0xc8  UpdateFloatingBrick bob phase
    cSoundEffect   *m_sound;       // +0xcc  looping pickup sound (PlayPickupSound slot 13; StopSound on shutdown)

    cWeaponPickup(sInitWeaponPickup *init); // 0x00489220 (PS2 __ct__13cWeaponPickupFP17sInitWeaponPickup)
    void  ShutDownObject();          // 0x004895b0 (PS2 ShutDownObject__13cWeaponPickup... slot 7)
    virtual void ProcessMessage(String24 &msg, void *data);   // slot 15, 0x00489970 (folded)
    void  InitialiseObject();        // 0x004892a0 (PS2 0x2e0800; vtable slot 4)
    // The tail helper both arms of InitialiseObject's trailing if/else call, with 0 or 2.
    // t564: ORACLE-ATTESTED. LR2.MAP has cWeaponPickup::SetStatus(int) at PS2 0x002e0d50, size 0x2e4,
    // in Weapon Pickups.cpp, and PS2 link order places it between UpdateObject 0x2e0c50 and
    // PlayPickupSound 0x2e1040 -- exactly this body's position between the rowed UpdateObject 0x00489600
    // and PlayPickupSound 0x00489850. The int parameter and the ratio 0x161/0x2e4 = 0.48 both agree.
    void  SetStatus(int mode);       // 0x004896e0  (PS2 0x002e0d50)
    // 0x00489600 (vtable slot 6; PS2 0x2e0c50). Returns int like the sibling cBonusPickup::UpdateObject.
    // **pc_size 0x241 in status.json is WRONG -- the real body is 0xc2; see the .cpp for the derivation.**
    int   UpdateObject(float dt);    // 0x00489600
    // The per-frame helper state 2 runs before advancing its phase.
    // t564: ORACLE-ATTESTED as cWeaponPickup::UpdateFloatingBrick(float), PS2 0x002e10b0 size 0x100,
    // Weapon Pickups.cpp. PS2 link order puts it between PreventCollisionImpulse 0x2e1060 and
    // ProcessMessage 0x2e11b0, which is this body's position between the rowed PreventCollisionImpulse
    // 0x00489860 and Render 0x00489980. Takes a float on both sides; ratio 0xc7/0x100 = 0.78.
    void  UpdateFloatingBrick(float dt);   // 0x004898a0  (PS2 0x002e10b0)
    // 0x00489850, 0xb: a bare tail-call thunk into the sound object at +0xcc.
    // t564: THE ROLE INFERENCE RECORDED HERE WAS RIGHT, AND IS NOW ATTESTED. LR2.MAP has
    // cWeaponPickup::PlayPickupSound() at PS2 0x002e1040 size 0x14, and its body is the SAME three-step
    // tail dispatch through the SAME member: lw a0,204(a0) -- 204 is 0xcc -- then lw t9,0(a0), then
    // lw t9 from the vtable and jr t9. Ours is `mov ecx,[ecx+0xcc]; mov eax,[ecx]; jmp [eax+0x34]`.
    // Only the vtable SLOT displacement differs (0x34 here vs 0x3c on PS2), which is expected: the two
    // toolchains number virtuals differently. Member offset, shape and arity all match.
    void  PlayPickupSound();         // 0x00489850  (PS2 0x002e1040)
    // 0x00489860 (PS2 PreventCollisionImpulse__13cWeaponPickupFP14cCollisionInfo 0x002e1060). OVERRIDE of the
    // cAtomPhysics slot-13 virtual (secondary vtable 0x005339e8 +0x34): `this` = the +0x58 subobject. Was a
    // TU-local `cWeaponPickupCollisionIface` view until 30.11.2026.
    int   PreventCollisionImpulse(struct cCollisionInfo *info);   // 0x00489860
    // 0x00489980 (vtable slot 12; PS2 Render__13cWeaponPickupFv 0x2e11c0) -- if the shared cObject
    // visibility gate passes, let the weapons manager draw this pickup's band. Near-clone of the
    // byte-matched cBonusPickup::Render 0x00496140; only the manager method differs.
    void  Render();
    virtual int   GetObjectSize() { return 0xd0; }   // 0x00489250 (PS2 cWeaponPickup::GetObjectSize) -- return 0xd0
    // ??1 0x00489280 + ??_G 0x00489260 + adjustor{88} thunk 0x00489a00, all three from this one
    // declaration. Restores both vtables (0x00533a38 @+0, 0x005339e8 @+0x58) then tail-jmps ~cGeneralStatic 0x004a3db0.
    virtual ~cWeaponPickup();
};
LR2_CHECK(sizeof(cWeaponPickup) == 0xd0);

#include "ClassRegistration.h"   // cClassRegistration -- the shared base of every cRegisterX factory

// cRegisterWeaponPickup — object-registry factory for cWeaponPickup (PS2 cRegisterWeaponPickup, Weapon Pickups.cpp).
// Derives for real (32d): the file-scope global's dynamic initializer at 0x004899b0 runs the
// cClassRegistration base ctor with the registry name "cWeaponPickup" (@0x00548b88) and then overwrites the
// base vtable with this class's own (0x00533a8c). Same shape as cRegisterSplineSkeleton, byte-matched.
struct cRegisterWeaponPickup : cClassRegistration {
    cRegisterWeaponPickup();                          // file-scope global's ctor, inlined into the .cpp's $E init
    void *MakeGameObj(int version, void *initData);   // 0x004899d0  new(0xd0) + cWeaponPickup ctor
};

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterWeaponPickup_vt;      // 0x00533a8c

#endif // WEAPONPICKUPS_H
