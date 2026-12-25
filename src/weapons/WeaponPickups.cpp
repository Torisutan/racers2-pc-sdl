// Weapon Pickups.cpp — cWeaponPickup. PS2 twin Weapon Pickups.cpp / cWeaponPickup. Backend base.
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830
#include "PortableMaths.h"
#include "LegoBricks.h"   // cGeneralStatic::RealDtor 0x004a3db0 (the real base dtor body)

#include "WeaponPickups.h"
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem / SfxAddSound / SfxGetSound / StopSound
#include "SoundEffect.h"     // cSoundEffect (m_sound)
#include "InitSoundEffect.h" // sInitSoundEffect (the 0x118 registration block)
#include "FileName.h"         // sDirectoryName (0x80) -- the second function-local static in InitialiseObject

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
// placement new now comes from CollisionSystem.h (included here); a second definition is C2084.

#include "GenMobile.h"        // cGeneralMobile: the m_spawn object (cObject slots, m_State.m_flags, m_collObj, Set*)
#include "RaceData.h"         // gpRaceData->m_gameMode (the InitialiseObject tail test)
#include "WeaponsManager.h"   // cWeaponsManager::RenderPickupBand + g_weaponsManager @0x005544a4
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "InitGeneralMobile.h"   // sInitGeneralMobile
#include "MathsConstants.h"

const float cWeaponPickup::m_SpawnTime = 2.0f;   // 0x005339e0
const float cWeaponPickup::m_WaitTime = 10.0f;   // 0x005339e4

// The spinning brick over a pickup (LR2.MAP).
static sInitGeneralMobile MyInitSpinBrickGM = sInitGeneralMobile(   // 0x00575920
    sInitCObject(2, String24("PowerupBrick")),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    "game data\\common\\models\\pickups\\yellow_brick.md2");

// cWeaponPickup::cWeaponPickup(sInitWeaponPickup*)  (OG 0x00489220, 0x2c bytes)
cWeaponPickup::cWeaponPickup(sInitWeaponPickup *init) : cGeneralStatic(9, init)
{
}

// cWeaponPickup::Render()  (OG 0x00489980, 0x1a bytes; PS2 0x2e11c0, vtable slot 12) -- draw the pickup's
// band, but only when the shared cObject visibility/LOD gate says it is on screen.
//
// *** THE ROW'S RECORDED pc_size 0x4a IS WRONG; THE REAL SIZE IS 0x1a. *** The body ends on the `ret` at
// 0x00489999 with `90` padding through 0x0048999f. 0x004899a0 is a SEPARATE 5-byte `jmp 0x004899b0` thunk,
// and 0x004899b0 is another function entirely (it ends `ret` at 0x004899c9 -- which is where 0x4a lands).
// So 0x4a would have swallowed three functions and disassembled two of them as this body. Re-derived from
// the listing before matching, exactly as the standing rule requires.
//
// NEAR-CLONE OF THE BYTE-MATCHED cBonusPickup::Render 0x00496140 (src/bonusgame/BonusGamePickups.cpp):
// same gate, same g_weaponsManager receiver, same single argument -- only the manager method differs
// (RenderPickupBand 0x004911e0 here vs 0x004917c0 there).
//
// BOTH CALLEES ARE ORACLE-ATTESTED by this function's PS2 twin, which spells them `IsVisible__7cObjectFv`
// and `RenderPickupBand__15cWeaponsManagerFP13cWeaponPickup`. The first retires an INFERRED name: 0x004aa540
// was carried as `cBPVisGate::ShouldRender` in BonusGamePickups.cpp, and is really cObject::IsVisible.
void cWeaponPickup::Render()
{
    if (((cObject *)this)->IsVisible())
        gTheGameManager.m_weaponsMgr->RenderPickupBand(this);
}

// cWeaponPickup::ShutDownObject()  (OG 0x004895b0, 0x4b; slot 7) -- disable the pickup's collision object,
// stop its effect sub-object (slot 7 @+0xc0), run the cGeneralStatic base teardown, stop its active sound
// (+0xcc), then scalar-delete the sub-object if present.
void cWeaponPickup::ShutDownObject()
{
    cCollisionSystem::DisableCollisions(m_collObj);
    m_spawn->ShutDownObject();   // cObject slot 7 = ShutDownObject
    cGeneralStatic::ShutDownObject();   // cGeneralStatic::ShutDownObject PC 0x004bcef0 / PS2 0x00303170
    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
    snd->SfxRemoveSound((cSoundEffect *)m_sound);   // StopSound's `int handle` parameter is [inferred]; the value is the object
    if (m_spawn != 0)
        delete m_spawn;     // virtual: `push 1; call [vt+0]`
}

// cRegisterWeaponPickup::MakeGameObj(int, void*)  (OG 0x004899d0, 0x25 bytes) — allocate a cWeaponPickup (0xd0
// = its GetObjectSize) and construct from init data; null on alloc fail. Correlated to PS2 by unique size 0xd0.
void *cRegisterWeaponPickup::MakeGameObj(int version, void *initData)
{
    return new cWeaponPickup((sInitWeaponPickup *)initData);
}

// The file-scope object-registry global `RegisterWeaponPickup` and its DYNAMIC INITIALIZER (OG 0x004899b0,
// 0x1a bytes, ends `ret` at 0x004899c9 then SIX `90`), reached through the 5-byte jump thunk at 0x004899a0.
// Same shape as SplineSkeleton.cpp's RegisterSplineSkeleton pair, which is already byte-matched.
//
// The initializer runs the cClassRegistration base ctor (0x004bd200) with the registry name -- the literal
// the OG pushes lives at 0x00548b88 and reads "cWeaponPickup", which is what this header's own comment
// already recorded -- then overwrites the base vtable with cRegisterWeaponPickup's own, 0x00533a8c.
//
// `push <name>` comes BEFORE `mov ecx,<global>`: the argument is pushed first, the receiver loaded second.

inline cRegisterWeaponPickup::cRegisterWeaponPickup()
    : cClassRegistration((char *)"cWeaponPickup")
{
}

cRegisterWeaponPickup RegisterWeaponPickup;   // 0x00575900

// cWeaponPickup::~cWeaponPickup()  (OG 0x00489280, 0x12 bytes) — restore both vtables (primary 0x00533a38
// @+0, secondary 0x005339e8 @+0x58) then tail-call (jmp) the cGeneralStatic base dtor 0x004a3db0.
// VC6 keeps it out-of-line so the ??_G thunk emits a real masked-reloc CALL.
// The body is EMPTY on purpose: MSVC generates both vptr restores and the tail-jmp to ~cGeneralStatic
// 0x004a3db0 from the class shape, and derives ??_G plus the adjustor{88} thunk from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cWeaponPickup::~cWeaponPickup()
{
}

// cWeaponPickup::~cWeaponPickup() [scalar deleting destructor]  (OG 0x00489260, 0x1e bytes) — MSVC ??_G
// thunk (vtable slot 0): run ~cWeaponPickup() (RealDtor 0x00489280), then operator delete(this) iff the
// deleting flag (hidden arg bit0) is set.

// ---------------------------------------------------------------------------------------------------
// cWeaponPickup::InitialiseObject()  (OG 0x004892a0, 0x2e9; vtable slot 4)
//
// SIBLING OF THE MEASURED cBonusPickup::InitialiseObject 0x00495d30 (60.7%, src/bonusgame/
// BonusGamePickups.cpp). Shared instruction for instruction: the `test [this+8],0x800000` gate, the
// `operator new(0x180)` + eObjType(8) + ctor 0x004cce10 pair, the `or [obj+8],0x400000` flag, the
// node at this+0x58 driven slot5 -> `fadd 0.5f` -> slot8, DisableCollisions([obj+0x60]), the LATE base
// call, and the global 0x0053e3c0. Only the spawned-object slot moves: +0xc0 here vs +0x184 there.
//
// FRAME (settled from the entry bytes, esp tracked): `sub esp,0x13c` + push ebx/ebp/esi/edi; ebp = this,
// edi = the shared zero. With L = esp after the four pushes, the init struct is at L+0x1c -- which is
// what `lea ecx,[esp+0x20]` resolves to AFTER `push edi`, so that is a post-push confirmation, not an
// assumption. Its size is 0x118.
//
// ** Tick 17a's map said [esp+0xf4] was written 1 then overwritten 0. THAT WAS WRONG. ** The first store
// is pre-push and the second is post-push, so they are TWO DIFFERENT FIELDS (+0xd8 = 1 and +0xd4 = 0).
// Re-deriving with esp tracked is the only reason the struct closes at 0x118.
//
// TWO VC6 FUNCTION-LOCAL STATICS share ONE guard byte at 0x00575a10, one bit each in DECLARATION order
// (bit 1 = the String24 @0x00575a18, bit 2 = the sDirectoryName @0x00575a30). Both sit INSIDE the gated
// block. The atexit registrations and their stubs (0x004895a0 / 0x00489590) are deliberately NOT
// hand-written: the compiler is expected to emit them from the plain block-scope declarations.
// [ADDRESS-NAMED GLOBALS: the four string literals have no rows and no oracle lines.]
// The 0x180 spawn object, identical to BonusGamePickups.cpp's view (SAME ctor 0x004cce10).
// [TU-LOCAL INVENTED VIEW -- the ctor has no row and no oracle line.]


void cWeaponPickup::InitialiseObject()
{
    if (!m_State.flag23) {
        m_spawn = new cGeneralMobile(8, &MyInitSpinBrickGM);   // 0x004bce10 (PS2 __ct__14cGeneralMobileF8eObjTypeP18sInitGeneralMobile)
        m_spawn->m_State.SetFlag22(1);

        cSoundInterface *sys = cSoundInterface::GetSoundSystem(1);

        // PS2 0x2e0800: the two function statics are a String24 and an sFileName (__ct__9sFileNameFPCc).
        static String24 s_fxName("Rev");
        static sFileName s_fxFile("Game Data\\sounds\\common\\weppick.vag");

        // sInitSoundEffect (LR2.MAP ctor; layout 0x118): name, file, owner, flagsD8 = 1, all else default --
        // the default group is String24("Empty"), the temp-then-copy PS2 shows at +0xb0.
        sInitSoundEffect init(s_fxName, s_fxFile, m_objName, 1);

        sys->SfxAddSound(&init, this, 0);
        m_sound = sys->SfxGetSound(this, &s_fxName);

        m_sound->SetVol(1.0f, 1.0f);
        m_sound->SetPitch(1.0f);
        m_sound->SetFlags(0x80);
        m_sound->StopSound();      // slot 14 (PS2 +0x40 = StopSound in the cPS2SoundEffect table)

        Vector v = *GetPosition();   // PS2: three word copies, then y + 0.5
        v.y = v.y + 0.5f;
        SetPosition(v);
    }

    cGeneralStatic::InitialiseObject();
    m_occlRadius = 1.0f;
    gTheGameManager.m_weaponsMgr->RegisterPickup(this);
    m_State.SetFlags13_20(2);

    m_spawn->InitialiseObject();   // cObject slot 4 = InitialiseObject
    cCollisionSystem::DisableCollisions(
        m_spawn->m_collObj);

    m_fBC = 0;
    m_spin = 0;
    m_bobPhase = 0;

    if (gpRaceData->m_gameMode == 5)
        this->SetStatus(0);
    else
        this->SetStatus(2);
}

// ---------------------------------------------------------------------------------------------------
// cWeaponPickup::UpdateObject(float)  (OG 0x00489600, vtable slot 6; PS2 0x2e0c50)
//
// *** SIZE CORRECTED 0x241 -> 0xc2. *** The row's forward scan took "the LAST `c2 04 00`" and landed at
// 0x00489840 -- but that terminator belongs to SetStatus, a SEPARATE function (InitialiseObject
// calls it too). This body has FOUR `c2 04 00` epilogues of its own; the last is at 0x004896bf, ending
// at 0x004896c2. After it come `8b ff` padding, the 16-byte JUMP TABLE at 0x004896c4
// ({0x004896bc, 0x00489619, 0x00489653, 0x0048968e} for states 0..3), twelve `90`, then 0x004896e0
// opening `mov eax,[esp+4]`. So 0x241 swallowed the table, the padding and the whole helper.
//
// *** THE ROW'S HEADLINE FINDING IS THEREFORE RETRACTED. *** It recorded "Ratio 2.25 -- a NEW MAXIMUM,
// widening the observed PC/PS2 band to 0.11-2.25 (a 20x spread)". The real PC size is 194 bytes against
// the PS2 twin's 256, a ratio of 0.76 -- entirely unremarkable. The outlier was an artifact of the
// oversized slice, so the widened band should not be cited as calibration data.
//
// A 4-state machine on the state int at +0xb4 with a phase float at +0xb8 (the first two fields past the
// 0xb4-byte cGeneralStatic base, which is consistent: InitialiseObject clears +0xbc/+0xc4/+0xc8 and
// never touches these two).
//   state 0 / default : nothing
//   state 1 : count the phase DOWN by dt; on reaching zero, clamp it to zero and hand off with mode 2
//   state 2 : run the per-frame helper, then advance the phase by dt and WRAP it at 0.05
//   state 3 : count the phase DOWN by dt; on reaching zero, hand off with mode 1 (no clamp -- unlike
//             state 1, which does zero it first; the asymmetry is in the OG, not a transcription slip)
// Always returns 0 (`xor eax,eax` precedes every one of the four `ret 4`s).
//
// 0x0052fae0 = 0.05f -- read from .rdata this tick, a constant not previously in the resolved list.
// [SetStatus and UpdateFloatingBrick are ADDRESS-NAMED: neither has a row nor an oracle line.]

int cWeaponPickup::UpdateObject(float dt)
{
    switch (m_status) {
    // case 0 returns directly: the OG's jump table has FOUR entries (0x004896c4; entry 0 -> the shared
    // exit 0x004896bc). An empty `case 0: break;` folds into the default and VC6 falls back to a dec chain;
    // a distinct `return 0` keeps the label alive and with it the table.
    case 0:
        return 0;
    case 1:
        m_stateTimer = m_stateTimer - dt;
        if (m_stateTimer < 0.0f) {
            m_stateTimer = 0.0f;
            this->SetStatus(2);
        }
        break;

    case 2:
        this->UpdateFloatingBrick(dt);
        // The OG keeps the sum LIVE in st(0) across the compare (`fcom` before `fst`, and a bare
        // `fstp st0` on the not-taken arm), so no explicit temporary is written here.
        m_stateTimer = dt + m_stateTimer;
        if (m_stateTimer > 0.05f)
            m_stateTimer = m_stateTimer - 0.05f;
        break;

    case 3:
        m_stateTimer = m_stateTimer - dt;
        if (m_stateTimer < 0.0f)
            this->SetStatus(1);
        break;
    }

    return 0;
}

// ---------------------------------------------------------------------------------------------------
// cWeaponPickup::UpdateFloatingBrick(float)  (OG 0x004898a0, 0xc7) -- the per-frame float-and-spin the state-2
// arm of UpdateObject above runs. [ADDRESS-NAMED: no row, no oracle line. The body reads exactly like
// the roster's UpdateFloatingBrick(float), but 0x00489xxx interleaves src/weapons with src/ai so roster
// ORDER attests nothing, and this address is not a vtable slot either -- so the name is NOT claimed.]
//
// Two independent phases advance by dt: +0xc8 drives a vertical bob, +0xc4 a spin. The bob is
// sin(phase * 3.0f) * 0.2f added to the pickup's own reported position (its +0x58 node, slot 5); the
// spin is a quaternion built from an axis {0, cos(spin), 0} with w = sin(spin). Both are then pushed
// into the SPAWN sub-object at +0xc0 through ITS +0x58 node -- slot 8 for the position (already used by
// InitialiseObject above) and slot 9 for the orientation.
//
// The two calls RE-FETCH *(void **)(this + 0xc0) rather than sharing one pointer: the OG loads it twice
// (0x004898f9 and 0x0048994c), so the source spells the whole view expression out twice.
//
// PS2 calls sinf and cosf and builds the quaternion with its constructor.
void cWeaponPickup::UpdateFloatingBrick(float dt)
{
    Vector pos = *GetPosition();

    m_bobPhase += dt;
    m_spin += dt;
    pos.y += (float)Sin(m_bobPhase * 3.0f) * 0.2f;

    Quaternion q(Vector(0.0f, (float)Cos(m_spin), 0.0f), (float)Sin(m_spin));
    m_spawn->SetPosition(pos);
    m_spawn->SetOrientation(q);
}

// cWeaponPickup::ProcessMessage(String24&,void*)  (vtable slot 15, folded at 0x00489970)
void cWeaponPickup::ProcessMessage(String24 &, void *)
{
}

// cWeaponPickup::PlayPickupSound()  (OG 0x00489850, 0xb, then FIVE `90`) -- a bare tail-call thunk:
// `mov ecx,[ecx+0xcc]; mov eax,[ecx]; jmp [eax+0x34]`, i.e. slot 13 of the sound object stored at +0xcc
// by InitialiseObject above. NO `ret` -- a one-call body is tail-called (40d), and the jmp's 0x34
// displacement IS literal in the strict skeleton, so the SLOT NUMBER is verified even though a call
// target would not be.
// [ADDRESS-NAMED. It is DIRECT-CALL-ONLY -- no .rdata dword anywhere -- so it is not a vtable slot and
//  41j's anchor does not apply. Its single caller is the pickup-collected path in WeaponsManager.cpp,
//  which calls it and then immediately calls SetStatus(3). Reads as PlayPickupSound(); NOT claimed.]
void cWeaponPickup::PlayPickupSound()
{
    m_sound->StartSound();
}

// ---------------------------------------------------------------------------------------------------
// cWeaponPickup::SetStatus(int)  (OG 0x004896e0, 0x161, ends `c2 04 00` at 0x0048983e then FIFTEEN
// `90`) -- the state-machine entry point. Both arms of InitialiseObject's tail call it (0 or 2) and two
// arms of UpdateObject call it (1 or 2), so every caller in the TU is already written above.
// [ADDRESS-NAMED: no row, no oracle line -- same standing as UpdateFloatingBrick.]
//
// A four-way switch on the mode, dispatched by the `dec eax / jz` chain (mode 1, 2, 3, then the
// fall-through default). Each arm sets the state word @+0xb4 and the phase float @+0xb8, and three of
// them also move the visibility flag on BOTH this object @+8 and its spawn sub-object @(+0xc0)+8, then
// enable or disable collisions on the collision object @+0x60.
//   mode 1  : state 1, phase 2.0f. NO flag work, NO collision call -- the only cheap arm.
//   mode 2  : CLEAR both flags, phase 0, state 2, EnableCollisions, then UpdateFloatingBrick(0.0f).
//   mode 3  : SET both flags, phase 10.0f, state 3, DisableCollisions.
//   default : state 0, phase 0, SET both flags, DisableCollisions.
//
// **THE FLAG BLOCK IS THE 32e REDUNDANT CONSTRUCT, FOUR TIMES** -- twice SET, twice CLEAR. Written
// exactly as cLegoBrickObject::DeselectBrick (src/brick/LegoBricks.cpp) has it, which is byte-matched and
// documents the one probe that matters: **the inner re-test is `== 0` in BOTH forms**, even though the
// outer tests are opposite, so the dead `or 0x2000000` is always the "bit came out CLEAR" branch.
//
// `mov ebp,[esi+0x60]` is HOISTED ABOVE THE DISPATCH even though mode 1 never uses it -- that is what a
// local declared before the switch produces, not a per-arm load.
//
// `push 0` for the UpdateFloatingBrick call is the float 0.0f, whose bit pattern is zero; VC6 does not need a
// constant pool for it.
//
// The two times sit in .rdata right before cWeaponPickup's own secondary vtable at 0x005339e8, in the order
// LR2.MAP lists the names.
void cWeaponPickup::SetStatus(int mode)
{
    cCollisionObject *col = m_collObj;
    switch (mode) {
    case 1:
        m_status = 1;
        m_stateTimer = m_SpawnTime;
        break;

    case 2: {
        m_State.SetSleepingRender(0);
        m_spawn->m_State.SetSleepingRender(0);
        m_stateTimer = 0.0f;
        m_status = 2;
        cCollisionSystem::EnableCollisions(col);
        this->UpdateFloatingBrick(0.0f);
        break;
    }

    case 3: {
        m_State.SetSleepingRender(1);
        m_spawn->m_State.SetSleepingRender(1);
        m_stateTimer = m_WaitTime;
        m_status = 3;
        cCollisionSystem::DisableCollisions(col);
        break;
    }

    default: {
        m_status = 0;
        m_stateTimer = 0.0f;
        m_State.SetSleepingRender(1);
        m_spawn->m_State.SetSleepingRender(1);
        cCollisionSystem::DisableCollisions(col);
        break;
    }
    }
}

// ---- cWeaponPickup's SECONDARY collision interface ---------------------------------------------
// OG 0x00489860 (0x31, `ret 4`); PS2 PreventCollisionImpulse__13cWeaponPickupFP14cCollisionInfo.
// Secondary vtable 0x005339e8 slot 13 (offset 0x34); the single .rdata reference to this address is at
// 0x00533a1c, inside that table. include/WeaponPickups.h already attributes 0x005339e8 to cWeaponPickup
// as the interface at +0x58.
//
// Override of the cAtomPhysics slot-13 virtual (cWeaponPickup : cGeneralStatic), so `this` arrives as the
// +0x58 subobject and both retail `-0x58`s (compare, pushed argument) are `this` as the pickup object.
// Tell the other colliding party it HIT A PICKUP and always refuse the impulse.
#include "CollisionSystem.h"   // cCollisionInfo / cAtomPhysics::m_owner
#include "String24.h"
#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

int cWeaponPickup::PreventCollisionImpulse(cCollisionInfo *info)
{
    cObject *other = info->bodyA->m_owner;
    if (this == other)
        other = info->bodyB->m_owner;
    other->ProcessMessage(LRMSG_HitPickup, this);
    return 1;
}
