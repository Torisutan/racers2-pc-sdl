
#include "GenMobile.h"   // cGeneralMobile spine -- the real base teardown (PC 0x004bcef0, PS2 0x00303760)
// Bonus Game Pickups.cpp — cBonusPickup, the collectible object the per-world bonus games drop and gather.
// PS2 oracle: cBonusPickup::__vt @0x0039eed0; methods __dt/InitialiseObject/ShutDownObject/UpdateObject/
// StateActive/StateInAir/Render/PreventCollisionImpulse/UpdatePhysics/SetState/IgnoreRacerCollision @0x3129a0+.
// The manager's ProcessPickup/DropAllPickups drive it via SetState + the +0x190 collect timer (see BonusGames.h).
//
// PC cluster (Bonus Game Pickups.cpp .obj): IgnoreRacerCollision 0x00496430,
// SetState 0x00496250 (PS2 SetState__12cBonusPickupFiP6VectorP6Vector @0x003130f0). Object size 0x1c4.

#ifndef BONUSGAMEPICKUPS_H
#define BONUSGAMEPICKUPS_H
#include "LayoutCheck.h"

// cCollisionSystem statics that SetState toggles for the pickup's collision object (at cBonusPickup+0x60).
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830

// Was `extern float g_pickupCollectThreshold;` -- IgnoreRacerCollision compares the timer against the
// shared 0.0f pool constant. Collapsed 2026-07-30.

#include "Maths.h"   // Vector -- the launch and terrain-bound members are real value Vectors

// SetState's two parameters are ORACLE-ATTESTED `Vector *`:
// `SetState__12cBonusPickupFiP6VectorP6Vector`. (The +0x194/+0x1a0 members were a local BGVector
// spelling until 03.12.2026; they are real Vectors now -- every body copies them as Vectors.)

// The ctor's parameter, ORACLE-CORRECTED t287. LR2.MAP carries
// `__ct__12cBonusPickupFP18sInitGeneralMobile (Bonus Game Pickups.cpp)` -- a POINTER to
// sInitGeneralMobile, not a reference to an invented `sInitBonusPickup`. The old spelling was wrong on
// both counts and was never checked against the mangling. Incomplete type is enough for a pointer
// parameter, and cGeneralMobile's own ctor takes it as `void *init`.
struct sInitGeneralMobile;


// **REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat view with a hand-written RealDtor/ScalarDeletingDtor
// pair and manual vtable stores). Deriving for real is what makes MSVC emit the adjustor thunk at
// 0x004964c0 -- `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x00495b50 -- attested by LR2.MAP as
// @88@__dt__12cBonusPickupFv and impossible to write by hand.
//
// LAYOUT NOTE: the base subobject now occupies +0x00..0x5b (cObject 0x58, then cMobilePhysics's vptr at
// +0x58), so the old `char pad00[0x60]` placeholder shrinks to the 4 bytes that remain before collObj at
// +0x60. The static assert below fails the BUILD if that ever stops being true, rather than silently
// sliding every field down. The flag bytes at +0x04/+0x07 that SetState toggles are inside the cObject
// subobject and are still reached by `(char *)this + off` casts, so they are unaffected.
struct cBonusPickup : cGeneralMobile {
    // 0x00495b10, 0x3a bytes. NAME ATTESTED: __ct__12cBonusPickupFP18sInitGeneralMobile.
    cBonusPickup(sInitGeneralMobile *init);
    // 0x00495d30, 0x150 bytes (slot 4). Size CONFIRMED 16v from the bytes: bare `c3` at 0x00495e7f
    // (zero args, matching the name), `add esp,0x8c` balancing the head, next function at 0x00495e80.
    void  InitialiseObject();            // 0x00495d30 (slot 4)
    void  ShutDownObject();              // 0x00495e80 (slot 7)
    void  Render();                      // 0x00496140 (vtable slot) -- visibility gate then manager draw
    // 0x00495eb0 (vtable slot 6). ATTESTED by LR2.MAP order: PS2 lists UpdateObject 0x00312c50 ->
    // StateActive 0x00312cc0 -> StateInAir 0x00312e10 -> Render 0x00312f70, and the PC cluster runs
    // 0x00495eb0 -> 0x00495ef0 -> 0x00495ff0 -> 0x00496140 in the same order, with Render's position
    // independently confirmed by its own byte match.
    int   UpdateObject(float dt);
    // The two state handlers UpdateObject dispatches to. Declared-only (reloc-masked at their only use).
    // States 1 and 4 share StateActive; state 3 -- the launched state, which SetState(3) seeds with
    // spawnPos/spawnVel -- goes to StateInAir, and that semantic agreement corroborates the order-based
    // assignment rather than relying on it alone.
    void  StateActive(float dt);         // 0x00495ef0 (PS2 0x00312cc0)
    void  StateInAir(float dt);          // 0x00495ff0 (PS2 0x00312e10)
    // (+0x5c..+0x17f is the cMobilePhysics subobject since the skeleton spine run 27.11.2026: the former
    //  collObj @+0x60 is cMobilePhysics::m_collObj, field64 @+0x64 its m_physFlags, fieldA4 @+0xa4 its
    //  m_rotMat.m[8] -- none of the three was read under this class's own name.)
    int           state;                 // +0x180 current pickup state (SetState stores param)
    // +0x184 the visible spawn object. InitialiseObject allocates it with operator new(0x180) -- exactly
    // sizeof(cGeneralMobile) -- and constructs it through 0x004cce10 (eObjType 8, &myGenMobInit); it is then
    // driven only through cObject slots 0/4/7, its cObject flag word (+0x08) and its cMobilePhysics node
    // (+0x58: slots 5/8, m_collObj). [inferred] class: the concrete type behind 0x004cce10 is not named;
    // cGeneralMobile is the narrowest attested type that has every member used. Was `void *linkedPickup`
    // ("partner pickup") -- the SetState/StateActive bodies show it is this pickup's own visual.
    cGeneralMobile *m_spawn;             // +0x184
    // +0x188 the per-state timer: StateActive wraps it every 0.05s, StateInAir runs it up to the air time.
    float         m_stateTimer;          // +0x188
    float         m_bobPhase;            // +0x18c StateActive bob phase, wraps at g_bpBobPeriod (0.75s)
    // +0x190 the post-drop GRACE timer SetState primes to 2.0f; IgnoreRacerCollision returns >0. Kept the
    // `collectTimer` spelling because every caller reads it as "collectable once this expires" (t320).
    float         collectTimer;          // +0x190
    Vector        spawnPos;              // +0x194 launch origin (SetState state 3 copies)
    Vector        spawnVel;              // +0x1a0 launch delta (SetState state 3 computes target-origin)
    Vector        m_terrainMin;          // +0x1ac cTerrain2::GetPmin, cached by InitialiseObject
    Vector        m_terrainMax;          // +0x1b8 cTerrain2::GetPmax (UpdatePhysics clamps x/z 3.0 inside)
    // --- methods ---
    // ORACLE-ATTESTED t320: IgnoreRacerCollision__12cBonusPickupFv @PS2 0x003135B0. Was the invented
    // `CanCollect` tagged [inferred: not in LR2.MAP] -- that verdict expired; see the .cpp for the four
    // signals. Callers test `== 0`, which only reads correctly under THIS name.
    int   IgnoreRacerCollision();        // 0x00496430 (collectTimer > 0)
    // 0x00496250, 0x1c8. ATTESTED: SetState__12cBonusPickupFiP6VectorP6Vector.
    void  SetState(int newState, Vector *origin, Vector *target);
    // ??1 0x00495b70 + ??_G 0x00495b50 + adjustor{88} thunk 0x004964c0, all three from this one declaration.
    // Restores vtables 0x005344e0 @+0 and 0x00534490 @+0x58, then tail-jmps ~cGeneralMobile 0x004bcea0.
    virtual ~cBonusPickup();
    // PHASE B 2026-08-06 -- slot 11 ONLY (slot 12 is NOT overridden here). Located by byte-searching
    // .rdata for the thunk 0x004964b0: hit 0x005344bc, minus 0x2c = 0x00534490 = this class's secondary
    // vtable, so it is slot 11. DECLARED-ONLY: the real body 0x004961b0 is not reconstructed, and the
    // thunk's jmp is a masked reloc, so the 8 thunk bytes match regardless.
    virtual int UpdatePhysics();        // slot 11  -> @88@ thunk 0x004964b0 -> 0x004961b0
    // t319 -- slot 13 of the SAME secondary vtable 0x00534490: 0x005344c4 holds 0x00496160 **DIRECTLY,
    // with NO adjustor thunk**, unlike slots 11 and 18. That is why LR2.MAP's
    // `cBonusPickup::@88@PreventCollisionImpulse` (PS2 0x8) has NO PC counterpart -- a PS2-only artifact,
    // not a missing row. Since 30.11.2026 an OVERRIDE of the cMobilePhysics slot-13 virtual: an override of
    // a secondary-only virtual needs no thunk, which is exactly why the PC has none. `this` = +0x58 subobject.
    int PreventCollisionImpulse(struct cCollisionInfo *info);   // 0x00496160
};

// Build-time guard for the layout note above: the base region must end exactly at +0x5c so collObj lands
// on +0x60. A negative array size is the VC6-era static assert.
LR2_CHECK(sizeof(cGeneralMobile) == 0x180);
LR2_CHECK((unsigned)&((cBonusPickup *)0)->state == 0x180);
LR2_CHECK((unsigned)&((cBonusPickup *)0)->collectTimer == 0x190);
LR2_CHECK(sizeof(cBonusPickup) == 0x1c4);
LR2_CHECK((unsigned)&((cBonusPickup *)0)->m_terrainMax == 0x1b8);

void operator delete(void *p);           // 0x004a41b0

// StateActive's bob rate loads PI from this compiland's own .rdata copy (see the .cpp note).

#endif // BONUSGAMEPICKUPS_H
