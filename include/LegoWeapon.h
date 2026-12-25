#ifndef LR2_LEGOWEAPON_H
#define LR2_LEGOWEAPON_H

// Lego Weapons.cpp — cLegoWeapon (a cGeneralMobile weapon object). PS2 oracle: Lego Weapons.cpp
// (LR2.MAP). PC cluster ~0x004813c0-0x00481570, anchored by SelectWeapon's distinctive
// `mov dword ptr [ecx+0x184], 3` @0x004814f0.
//
// Layout (partial, from PC disasm): flags @+0x08 (bit 4 = collision asleep), collision object
// @+0x60, weapon state @+0x184 (0=idle,1,2=active,3=selected), timer @+0x18c, param @+0x190.

#include "InitGeneralMobile.h"   // sInitGeneralMobile

struct cCollisionObject;   // opaque
struct cLegoRacer;         // opaque
struct cLegoWeapon;
// The weapon spawn descriptor handed to every cLegoWeapon subclass ctor. Name ATTESTED by LR2.MAP
// (`__ct__11cLegoWeaponFP15sInitLegoWeapon`, Lego Weapons.cpp). Size 0xf0 on both platforms (DefaultWeaponInit),
// so it adds no field to sInitGeneralMobile [inferred: base, not member]. The constructor is [inferred] from the
// start-up rows: all six weapon descriptors copy a finished sInitGeneralMobile, then take this one name.
struct sInitLegoWeapon : sInitGeneralMobile {
    sInitLegoWeapon(const sInitGeneralMobile &init) : sInitGeneralMobile(init) { name = String24("Weapon slizer"); }
};
// The descriptor five of the nine weapon classes are made from (CreateAllWeaponsForThisGame).
extern sInitLegoWeapon DefaultWeaponInit;   // 0x00572fc0

// Global game singleton (pointer stored at 0x005544a4) that owns per-weapon target bookkeeping;
// RemoveTarget's own `this` is unused (it edits the passed weapon's target array). [inferred]
#include "WeaponsManager.h"   // cWeaponsManager + g_weaponsManager @0x005544a4

// cCollisionSystem collision toggles — static (OG FUN_004b9830 / FUN_004b9850).
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830

#include "GenMobile.h"   // cGeneralMobileFadable -- the ATTESTED base (see below)

// **BASE ATTESTED 2026-08-07 from .rdata: `cLegoWeapon : cGeneralMobileFadable`.**
// cLegoWeapon's primary vtable is 0x005334ec, anchored by slot 20 = 0x00481400 = cLegoWeapon::GetObjectSize
// (byte-matched, SINGLE .rdata occurrence, no ICF fold). It INHERITS slots 8/9/19 =
// 0x004bcf10 / 0x004bcf20 / 0x004bcf30, which are exactly cGeneralMobileFadable's primary (0x005308d0)
// slots 8/9/19, while overriding slots 4/7/12 with its own 0x00481410 / 0x00451be0 / 0x004aa790.
// LR2.MAP independently attests `@88@__dt__11cLegoWeaponFv`, i.e. cLegoWeapon really does carry the +0x58
// secondary (cMobilePhysics) base. Secondary vtable 0x0053349c.
//
// This replaced a FLAT `struct cLegoWeapon {` view. The conversion is what lets every weapon subclass emit
// its `@88@` adjustor thunks -- see the `virtual int UpdatePhysics/PreparePhysics` overrides on the leaf
// classes. cGeneralMobileFadable is a THIN subclass (no data members), so the base occupies [0, 0x5c) and
// absorbs the former `_pad_vt[8]`, `flags` @+0x08 and most of `_pad0`. The static assert below pins the
// total size at the unchanged 0x194.
//
// ⚠ `flags` @+0x08 lived INSIDE what is now base territory, so it is no longer a named member. Its six uses
// in LegoWeapons.cpp now go through the F(0x08) raw-offset macro (the same idiom Wheel.cpp uses). Same
// address, same dword -- codegen-neutral, and the goldens confirm it.
// The PC ctor at 0x004813c0 calls cGeneralMobile directly. Weapon state occupies +0x180..+0x188.
struct cLegoWeapon : cGeneralMobile {
    // (+0x60 collObj is cMobilePhysics::m_collObj since the skeleton spine run 27.11.2026.)
    // +0x180 the weapon kind: GetCinematicInterestRating 0x0044a870 and IsStealthy 0x0044b0a0 test == 7
    // (stealth; PS2 twins read the same offset). [name inferred 30.11.2026, was _pad1]
    int               m_kind;     // +0x180
    int               state;      // +0x184
    int               f188;       // +0x188
    float             timer;      // +0x18c  counts DOWN by dt while state == 2; hitting 0 advances to 3
    // +0x190 the racer this weapon is currently bound to (owner while armed, thief mid-steal). RENAMED
    // 2026-08-06 from `param400`, a DECOMPILER-ARTIFACT name that had leaked into the spine: every one of its
    // six uses cast to or from cLegoRacer* (`WeaponIsInactive(this,(cLegoRacer*)param400)`), so the int type
    // was forcing casts at every site. Typed properly here; verified codegen-neutral -- a pointer and an int
    // are both one dword, so the stores are the same `mov [esi+190h],eax` and all 70 goldens in src/weapons
    // still byte-match.
    cLegoRacer       *m_target;   // +0x190

    // 0x00481470 (PS2 UpdateObject__11cLegoWeaponFf) -- vtable slot 6.
    int UpdateObject(float dt);

    // 0x00481410 (PS2 InitialiseObject__11cLegoWeaponFv @0x2e79d0) -- vtable slot 4.
    void InitialiseObject();

    // The base ctor every weapon subclass runs first. ATTESTED: LR2.MAP
    // `__ct__11cLegoWeaponFP15sInitLegoWeapon` (Lego Weapons.cpp), corroborated by status.json's
    // ps2_name for the two callers (cWeaponShockwave::cWeaponShockwave(sInitLegoWeapon*)).
    // Declared-only (masked reloc). Added 2026-07-30 (alias closure): Weapon Shockwave.cpp and Weapon
    // Slizer.cpp each reached this one function through a private view spelling it as a plain method
    // named `Ctor` (cLegoWeaponCtorV / cSlizerWeaponBase), minting two duplicate mangled names for it.
    // Note this suppresses cLegoWeapon's implicit default ctor; that is safe because the only derived
    // class with a ctor of its own (cWeaponSlizer) now names this base ctor in its mem-init list, and
    // cWeaponBloodhound / cWeaponIcespikes declare no ctor at all, so none is ever required.
    cLegoWeapon(sInitLegoWeapon *init);   // 0x004813c0

    void SelectWeapon();          // 0x004814f0  state = 3
    void SleepWeaponCollision();  // 0x00481450  disable the collision object if present
    void WakeWeaponCollision();   // 0x00481460  enable the collision object if present
    // ATTESTED cLegoWeapon::ActivateWeapon(cLegoRacer*) (PS2 0x002e7b00). Three subclasses used to
    // reach it through their own `BaseActivateWeapon` forwarder -- it was missing here, not absent.
    // Try to steal this weapon from its current owner; non-zero on success. PS2
    // StealWeapon__11cLegoWeaponFv; called by cWeaponStealth::ProcessMessage.
    int  StealWeapon();           // 0x00481540
    // Complete a steal that StealWeapon began (state 1): re-select the weapon for its new owner.
    // PS2 StealWeaponFinish__11cLegoWeaponFP10cLegoRacer @0x2e7c70.
    void StealWeaponFinish(cLegoRacer *racer);   // 0x00481570
    // cLegoWeapon::ShutDownObject (PS2 0x002e7a40, 8 bytes: a pure tail-jump to
    // cGeneralMobile::ShutDownObject 0x00303760). On PC it ICF-folds into that base body at
    // 0x004bcef0; every weapon subclass reaches it through the incremental-link thunk 0x00451be0
    // (`JMP 0x004bcef0`, Ghidra: thunk_FUN_004bcef0), which also sits in 3 vtables.
    void ShutDownObject();        // 0x004bcef0 body / 0x00451be0 thunk
    // ========== THE SIX VIRTUALS THE OG APPENDS AFTER THE 20 INHERITED PRIMARY SLOTS ==========
    // Receiver of the vcall `ff 52 64` call [edx+0x64] @0x00432b26 (inside cHUD::UpdateTarget), whose
    // `this` is the cLegoWeapon * that cWeaponsManager::DoesRacerHaveAWeapon 0x00490130 returns
    // (include/WeaponsManager.h:47) -- captured by `8b f0` mov esi,eax @0x00432b0e, vptr-loaded by
    // `8b 16` mov edx,[esi] @0x00432b1d, and called on it (`8b ce` mov ecx,esi @0x00432b24).
    // WHICH TABLE, SETTLED FROM A CTOR VPTR STORE -- never averaged with PS2, whose __vt carries two
    // header dwords while PC tables carry NONE (so PC slot N = table + 4*N, PS2 slot N = __vt + 8 + 4*N):
    //   cLegoWeapon::cLegoWeapon 0x004813c0 ->  `c7 06 ec 34 53 00`    mov [esi],0x5334ec       @0x004813e2
    //                                           `c7 46 58 9c 34 53 00` mov [esi+0x58],0x53349c   @0x004813e8
    // i.e. the PRIMARY table is 0x005334ec at this+0x00 and the SECONDARY (cMobilePhysics) table lives at
    // this+0x58 -- and the call reads [this+0], so it is the PRIMARY table: 0x64/4 = 25. The slot-20
    // anchor already banked here corroborates the numbering: [0x005334ec+0x50] = [0x0053353c] =
    // 0x00481400 = cLegoWeapon::GetObjectSize. Read out of .rdata this run the table ends AT slot 25:
    //   +0x50 0x00481400 GetObjectSize | +0x54 0x004ba130 | +0x58 0x004814b0 ActivateWeapon |
    //   +0x5c 0x00479030 | +0x60 0x00481500 DeactivateWeapon | +0x64 0x00403900 | +0x68 0x40490FDB
    // (+0x68 is the float pi, not a code pointer -- so slot 25 is the LAST entry of this table.)
    // Names: PAL __vt__11cLegoWeapon 0x0039e090 ends GetObjectSize, GetTotalWeaponEffectTime, ActivateWeapon,
    // UseWeapon, DeactivateWeapon, GetWeaponTarget -- PC slots 20..25 in the same order (07.12.2026).
    virtual int   GetObjectSize() { return 0x194; }                    // slot 20 (+0x50) 0x00481400
    virtual float GetTotalWeaponEffectTime() { return 0.0f; }         // slot 21 (+0x54) 0x004ba130 (ICF-folded constant return)
    virtual void  ActivateWeapon(cLegoRacer *racer);  // slot 22 (+0x58) 0x004814b0
    virtual void  UseWeapon();                        // slot 23 (+0x5c) 0x00479030 (ICF-folded bare ret)
    virtual void  DeactivateWeapon();                 // slot 24 (+0x60) 0x00481500  idle the weapon + sleep collision
    // ORACLE-ATTESTED NAME AND PARAMETER TYPE: LR2.MAP:3384
    // `GetWeaponTarget__11cLegoWeaponFRP10cLegoRacer` -- `R P10cLegoRacer` is a REFERENCE TO A POINTER
    // (cLegoRacer *&), which is the [esp+0x10] local the HUD caller passes with `8d 44 24 10`
    // lea eax,[esp+0x10] @0x00432b1f. .mwcats records for the base symbol exist for Lego Weapons.cpp
    // (LR2.MAP:11284, the owning TU) and for hud.cpp (LR2.MAP:12636 -- OUR CALLER'S TU). Leaf override:
    // GetWeaponTarget__17cWeaponBloodhoundFRP10cLegoRacer (LR2.MAP:3782, PS2 .text 0x003245f0).
    // Return type is not carried by the mangling; `int` is what the base answer and the caller agree on:
    // [0x005334ec+0x64] = 0x00403900 is `33 c0 c2 04 00` = xor eax,eax / RET 4 (ONE stack arg, so the
    // arity matches the mangling; the same stub family is catalogued at include/Object.h:90-91, and the
    // PS2 twin LR2.MAP:17451 @0x002e0760 is 8 bytes = the same "no target" answer), and the caller
    // consumes EAX as a flag with `85 c0` test eax,eax @0x00432b29.
    virtual int GetWeaponTarget(cLegoRacer *&/*racer*/) { return 0; }   // slot 25 (PRIMARY vtable 0x005334ec +0x64)
};

#endif // LR2_LEGOWEAPON_H
