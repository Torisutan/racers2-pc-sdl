// LegoWeapons.cpp — cLegoWeapon state/collision helpers (PC reconstruction).
// PS2 oracle: Lego Weapons.cpp. See include/LegoWeapon.h for layout/anchors. Backend: base /O2.
//
// RENAMED FROM LegoWeapon.cpp AT t1271. Note the PLURAL: the compiland is `Lego Weapons.cpp`
// while the CLASS is `cLegoWeapon`, singular. t1270 flagged that as a near-miss shape worth
// checking, and the check came back CLEAN -- there is NO `Lego Weapon.cpp` in the 465-name set,
// only the plural, so the singular filename was simply wrong rather than ambiguous.
//
// Both t1265 assertions hold (nothing DISPLACED, nothing LEFT BEHIND) and it meets t1269's
// zero-silent preference: all 10 rows are oracle-named and NONE is silent. The first line already
// said "Lego Weapons.cpp" -- the TWELFTH time in this run the right name was in the file beside
// the field contradicting it. include/LegoWeapon.h keeps its singular name: it declares the
// CLASS, which really is singular, and a header need not match a compiland.

#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830
#include "LegoWeapon.h"
#include "GenMobile.h"   // cGeneralMobile base (ShutDownObject 0x004bcef0)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"

// The two common weapon descriptors (LR2.MAP, .bss, 0xf0 each). Nothing on PC reads the second.
sInitLegoWeapon DefaultWeaponInit = sInitGeneralMobile(   // 0x00572fc0
    sInitCObject(10),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    sFileName("game data\\common\\models\\pickups\\pickup.md2"));
sInitLegoWeapon DefaultLegoWeaponInit = sInitGeneralMobile(   // 0x005730b0
    sInitCObject(2),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    sFileName("game data\\common\\pickups\\pickup.md2"), 1);

// cLegoWeapon::cLegoWeapon(sInitLegoWeapon*)  (OG 0x004813c0, 0x36 bytes; PS2 __ct__11cLegoWeaponFP15sInitLegoWeapon)
// -- a class 0xb general mobile that starts idle.
cLegoWeapon::cLegoWeapon(sInitLegoWeapon *init) : cGeneralMobile(0xb, init), state(0)
{
}

// The object flags word @+0x08 (bit 2 = collision asleep) is cObject::m_State.GetWord() (03.12.2026; was a raw
// F(0x08) accessor macro).

// Pin the layout: the conversion must not have resized the object. 0x194 = the flat view's size, and
// cLegoWeapon::GetObjectSize returns it.
LR2_CHECK(sizeof(cLegoWeapon) == 0x194);

// cLegoWeapon::SelectWeapon()  (OG 0x004814f0, 0x0b bytes) — mark the weapon selected. PS2 0x2e7b80.
void cLegoWeapon::SelectWeapon()
{
    state = 3;
}

// Keep the tiny collision toggles out-of-line so callers (DeactivateWeapon) emit a real `call`
// (they are separate functions in the OG, not inlined).

// cLegoWeapon::SleepWeaponCollision()  (OG 0x00481450, 0x0f bytes) — put the weapon's collision
// object to sleep (if it has one). PS2 twin 0x2e7a50.
void cLegoWeapon::SleepWeaponCollision()
{
    if (m_collObj != 0)
        cCollisionSystem::DisableCollisions((cCollisionObject *)m_collObj);
}

// cLegoWeapon::WakeWeaponCollision()  (OG 0x00481460, 0x0f bytes) — wake the weapon's collision
// object (if it has one). PS2 twin 0x2e7a80.
void cLegoWeapon::WakeWeaponCollision()
{
    if (m_collObj != 0)
        cCollisionSystem::EnableCollisions((cCollisionObject *)m_collObj);
}


// cLegoWeapon::DeactivateWeapon()  (OG 0x00481500, 0x3b bytes) — return the weapon to idle: clear the
// state, drop its active target, flag the collision asleep, and sleep the collision object.
void cLegoWeapon::DeactivateWeapon()
{
    state = 0;
    gTheGameManager.m_weaponsMgr->WeaponIsInactive(this, m_target);
    m_State.SetSleepingUpdate(1);
    SleepWeaponCollision();
}


// cLegoWeapon::InitialiseObject()  (OG 0x00481410, 0x31 bytes; PS2 0x2e79d0, vtable slot 4) -- run the
// cGeneralMobile base init, then put the weapon in its idle state: clear the state word (@+0x184) and the
// active-target handle (@+0x190), flag the collision asleep (@+8 bit 2), and sleep the collision object.
// The two zero stores share one `xor eax,eax`, and the flag test is the same read/and/cmp/or idiom that
// DeactivateWeapon (already byte-matched in this TU) uses. Both calls are direct: the base init at
// 0x004bced0 and SleepWeaponCollision at 0x00481450.
void cLegoWeapon::InitialiseObject()
{
    cGeneralMobile::InitialiseObject();   // cGeneralMobile::InitialiseObject 0x004bced0
    state = 0;
    m_target = 0;
    m_State.SetSleepingUpdate(1);
    SleepWeaponCollision();
}

// Seconds an armed weapon has an effect. Name [inferred].
static const float WeaponEffectTime = 5.0f;   // 0x00533498

// cLegoWeapon::ActivateWeapon(cLegoRacer*)  (OG 0x004814b0, 0x3f bytes; PS2 0x2e7b00) -- arm the weapon: enter
// the live state (2), load the effect timer from the global constant, record the owning racer, tell the weapons
// manager, then clear the collision-asleep flag. Note the flag test here is `test al,4` (a plain !=0 test),
// NOT the read/and/cmp/or idiom InitialiseObject and DeactivateWeapon use for their `!= 4` comparison.
void cLegoWeapon::ActivateWeapon(cLegoRacer *racer)
{
    state = 2;
    timer = WeaponEffectTime;
    m_target = racer;
    gTheGameManager.m_weaponsMgr->WeaponIsActive(this, racer);
    m_State.SetSleepingUpdate(0);
}

// cLegoWeapon::StealWeapon()  (OG 0x00481540, 0x2f bytes; PS2 0x2e7c20) -- only a selected weapon (state 3) can
// be stolen: drop it back to state 1 and notify the manager, returning 1. Any other state returns 0 untouched.
int cLegoWeapon::StealWeapon()
{
    if (state != 3)
        return 0;
    cLegoRacer *r = m_target;
    state = 1;
    gTheGameManager.m_weaponsMgr->WeaponIsStolen(this, r);
    return 1;
}

// cLegoWeapon::StealWeaponFinish(cLegoRacer*)  (OG 0x00481570, 0x2d bytes; PS2 0x2e7c70) -- complete a steal that
// StealWeapon started (state 1): re-select the weapon (state 3) for its new owner and hand it over.
void cLegoWeapon::StealWeaponFinish(cLegoRacer *racer)
{
    if (state == 1) {
        state = 3;
        m_target = racer;
        gTheGameManager.m_weaponsMgr->GiveRacerStolenWeapon(this, racer);
    }
}

// cLegoWeapon::ShutDownObject()  (PS2 0x002e7a40, 8 bytes -- a pure tail-jump to
// cGeneralMobile::ShutDownObject 0x00303760). PC: ICF-folded into that base body at 0x004bcef0.
void cLegoWeapon::ShutDownObject()
{
    cGeneralMobile::ShutDownObject();
}

// cLegoWeapon::UpdateObject(float)  (OG 0x00481470, 0x3f; PS2 UpdateObject__11cLegoWeaponFf @0x2e7ab0)
// -- tick the base weapon. Only state 2 (the live/armed state) does anything: it counts the timer @+0x18c
// DOWN by the frame delta and, once that reaches zero, advances the weapon to state 3. Returns 1 when the
// weapon was ticked and 0 when it was not, which is how the caller knows whether it is still active.
int cLegoWeapon::UpdateObject(float dt)
{
    // A SWITCH, not an `if`: the OG dispatches with `mov eax,[ecx+388]` / `sub eax,2` / `jz`, which is
    // MSVC's switch-on-small-values form. Writing `if (state != 2)` folds into a single `cmp` on the
    // memory operand and loses both the load and the subtract.
    switch (state) {
    case 2:
        timer = timer - dt;
        if (timer <= 0.0f)
            state = 3;
        return 1;
    }
    return 0;
}

// Empty (LR2.MAP); the linker folded it into 0x00479030.
void cLegoWeapon::UseWeapon()
{
}
