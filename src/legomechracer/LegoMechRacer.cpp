// Lego Mech Racer.cpp — cLegoMechRacer (the mech walker racer variant). PS2 twin Lego Mech Racer.cpp /
// cLegoMechRacer. Backend base. Located via tools/worklist.py; each body PS2-confirmed vs its twin.

#include "LegoMechRacer.h"
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem (footstep-sound stop)
#include "AnimMaster.h"  // cAnimMaster::SetManualParameters 0x004c56a0 (ModeStanding)
#include "LegoRacer.h"   // cLegoRacer::CanHaveShield 0x0044b060 (base method, was aliased onto the subclass)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "Skeleton.h"         // sInitSkeleton
#include "Models.h"           // cModel (m_boundingBox, m_shadowInfo)
#include "ShadowInfo.h"
#include "CollisionSystem.h"
#include "InitSoundEffect.h"
#include "SoundEffect.h"

// Run animation speed limits, change per frame and blend rate.
const float cLegoMechRacer::m_MinRunScale = 0.6f;   // 0x005316a8
const float cLegoMechRacer::m_MaxRunScale = 1.3f;   // 0x005316ac
const float cLegoMechRacer::m_RunScaleAddition = 0.05f;   // 0x005316b0
const float cLegoMechRacer::m_IdleToRunFade = 1.2f;   // 0x005316b4

// The mech skeleton's init descriptor, the twin of BergInitSkel. cActorFactory::NewBossMech uses it too.
sInitSkeleton MechInitSkel = sInitSkeleton(   // 0x0056e2a0
    sInitGeneralMobile(
        sInitCObject(0, String24("BIG STOMPY MECH RACER")),
        sInitMobilePhysics(
            sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.2f, 0),
            2000.0f, MatDiag(0.005f, 0.005f, 0.005f)),
        "game data\\animation\\bluemech\\bluemech.md2", 1),
    "game data\\animation\\bluemech\\bluemech.bsb",
    "game data\\animation\\bluemech\\bluemech.skn");

// cLegoMechRacer::cLegoMechRacer(sInitLegoRacer*)  (OG 0x00445ef0, 0x19 = 25 bytes, terminator `c2 04 00`
// at 0x00445f06 then seven 0x90 -- SIZE VERIFIED AT THE TERMINATOR FROM THE PE).
//
// THE VTABLE IDENTIFIES THE CLASS, with no inference: the ctor installs 0x0053175c, and that vtable holds
// 0x00445f40 at slot 4, 0x004461e0 at slot 6 and 0x00446180 at slot 7 -- cLegoMechRacer's InitialiseObject,
// UpdateObject and ShutDownObject, the last of which is already a byte-matched golden of this TU.
// The oracle agrees on both name and position: __ct__14cLegoMechRacerFP14sInitLegoRacer, PS2 0x0032fc40,
// size 0x34, listed as the FIRST function of Lego Mech Racer.cpp -- and on PC this address precedes
// InitialiseObject (0x00445f40) exactly as the PS2 order does.
//
// SIZE RATIO STATED: PS2 0x34 = 52 bytes against this 25, ratio 0.48. The PC ctor only chains the base and
// stores one vptr; the PS2 side plausibly inlines more of the base. An explanation, not a proof -- the
// standing guard only rejects a PC body LARGER than 3x its oracle entry.
//
// BOTH CTOR PRE-CHECKS RUN BEFORE WRITING: no eObjType by-value tell in this range, and status.json holds
// no `@88@` adjustor-thunk row for cLegoMechRacer, so the ctor-vptr-ordering floor does not apply.
//
// PS2 0x0032fc40 contains only the base constructor and the compiler's derived-vtable store.
// cLegoRacer now inherits cObject, so the real constructor emits that store itself.
cLegoMechRacer::cLegoMechRacer(sInitLegoRacer *init)
    : cLegoRacer(init)   // 0x004484b0
{
}

#include "Maths.h"   // Quaternion -- SetDefaultMode copies the racer orientation into a frame local


// cLegoMechRacer::SetDefaultMode()  (OG 0x004463b0, 0x57 bytes, ends 0x00446406 then nine `90`;
// PS2 0x003302d0, 0x54) -- return the mech to its default standing state. Read the racer's orientation
// through vtable slot 22, copy it into a frame local, hand that to the walker skeleton @+0x1f4, swap the
// current mobile from @+0x1e8 to @+0x1f4, then run InitModeStanding.
//
// THE QUATERNION LOCAL IS REAL, not an artifact: the OG copies all four dwords out of the returned pointer
// into the frame and then passes the FRAME's address (`lea eax,[esp+4]` / `push eax`). A `const Quaternion&`
// bound straight to the returned pointer would have pushed that pointer with no copy, so the source names
// a local.
void cLegoMechRacer::SetDefaultMode()
{
    Quaternion ori = *GetOrientation();   // cLegoRacer slot 22 (virtual)
    m_skeleton->SetForwardDirFromQuat(ori);   // 0x00452a40
    ChangeCurrentMobile(m_mobile, m_skeleton);
    InitModeStanding();
}

// cLegoMechRacer::ChangeMechMode(int)  (OG 0x00446380, 0x27 bytes, ends 0x004463a6 then nine `90`) -- dispatch to
// the matching InitMode leaf for a mech mode value. Classic VC6 dense-switch codegen: `mov eax,[esp+4]` /
// `sub eax,6` / `jz` then `dec`/`jz`, `dec`/`jnz`, i.e. cases 6, 7, 8 with no default body. `this` is never
// reloaded -- it simply flows through ecx into each thiscall leaf.
//
// >>> NO ORACLE NAME FITS, so ChangeMechMode is OURS (see the row). LR2.MAP's two unassigned entries in this PC
// gap are cMechSkeleton::SpecialCameraControl(cCamera*,int&) -- two args, a DIFFERENT class, and it is the
// function ending at 0x00446376 with `ret 8` -- and cLegoMechRacer::SetDefaultMode(), which takes NO
// arguments. This one takes exactly one. Most likely a PC-only outlined helper: the PS2 build would have
// this switch inlined into its caller(s).
void cLegoMechRacer::ChangeMechMode(int mode)
{
    switch (mode) {
    case 6:
        InitModeStanding();
        break;
    case 7:
        InitModeRunning();
        break;
    case 8:
        InitModeJumping();
        break;
    }
}

// The two pool constants ModeStanding compares against, plus its decay rate. All are reached by `fld`/`fcomp`
// against MEMORY rather than an immediate, which is what says the source names extern const floats.

// cLegoMechRacer::ModeStanding(float)  (OG 0x00446420, 0x9f bytes, ends 0x004464be; PS2 0x00330340, 0xd4)
// -- the per-frame standing state. If the control edge asks (bit 8 of the first dword of GetControlData(0)),
// request mode 7 (running). Then decay the stand-blend @+0x224 by rate*dt, clamped at zero. Finally push two
// animation blends into the walker's anim master @+0x1f8: channel 0 gets (1.0f, 1 - blend) and channel 1 gets
// (@+0x220, blend).
//
// ALL FPU WORK IS AGAINST MEMORY OPERANDS -- no `st(n)` anywhere -- so the sequence follows source term order
// (see the tick 26 entry: that is the difference between an x87 function that reproduces and one that floors).
// The literal 1.0f is pushed as an IMMEDIATE by the OG while the subtraction reads 0x0052f2d0 from memory, so
// the two spellings are deliberately different here.
//
// REIMPLEMENTED, 95.3% skeleton -- 43/43 instructions, control flow 100%, and EVERY float operation matches.
// The entire residue is TWO instructions of register choice: the OG reuses the call's return register
// (`mov eax,[eax]` / `test ah,1`) where VC6 gives us `mov ecx,[eax]` / `test ch,1`. Naming the loaded value
// as a local `int` does not move it, and the backend sweep is NOT uniform (base/sp5/rtm 95.3%, pack/pack5
// 86.0%), so no codegen flag reaches it either. Left as the best shape.
void cLegoMechRacer::ModeStanding(float dt)
{
    cControlData edge = *GetControlData(0);
    if (edge.m_driving.accelerate)
        ChangeMechMode(7);
    if (m_standBlend > 0.0f) {
        m_standBlend -= m_IdleToRunFade * dt;
        if (m_standBlend < 0.0f)
            m_standBlend = 0.0f;
    }
    m_animMaster->SetManualParameters(0, 1.0f, 1.0f - m_standBlend, 0.0f);
    m_animMaster->SetManualParameters(1, m_runScale, m_standBlend, 0.0f);
}

// cLegoMechRacer::ShutdownFootsteps()  (OG 0x00447120, 0x61 bytes; PS2 0x00331670) -- stop the mech's 6 looping
// footstep sounds: fetch the sound system, then stop each handle stored in the walker sub-object (@+0x1f4),
// high offset first (@+0x320, 0x31c, 0x318, 0x314, 0x310, 0x30c). Body-confirmed vs PS2 0x331670 (6 StopSound);
// twin of cLegoBergRacer::ShutdownFootsteps (which stops only the single @+0x30c handle).
void cLegoMechRacer::ShutdownFootsteps()
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    sWalkerFootsteps *h = &m_skeleton->m_footsteps;   // +0x304 block base (OG strength-reduces to this)
    ss->SfxRemoveSound((cSoundEffect *)h->sounds[5]);   // sub+0x320
    ss->SfxRemoveSound((cSoundEffect *)h->sounds[4]);   // sub+0x31c
    ss->SfxRemoveSound((cSoundEffect *)h->sounds[3]);   // sub+0x318
    ss->SfxRemoveSound((cSoundEffect *)h->sounds[2]);   // sub+0x314
    ss->SfxRemoveSound((cSoundEffect *)h->sounds[1]);   // sub+0x310
    ss->SfxRemoveSound((cSoundEffect *)h->sounds[0]);   // sub+0x30c
}

// cLegoMechRacer::InitModeRunning()  (OG 0x004464c0, 0xb bytes; PS2 0x00330420) — set mode @+0xdc = 7.
// Body-confirmed vs PS2 0x330420.
void cLegoMechRacer::InitModeRunning()
{
    m_cameraMode = 7;
}

// cLegoMechRacer::InitModeStanding()  (OG 0x00446410, 0xb bytes; PS2 0x00330330) — set mode @+0xdc = 6.
// Body-confirmed vs PS2 0x330330.
void cLegoMechRacer::InitModeStanding()
{
    m_cameraMode = 6;
}

// cLegoMechRacer::InitModeJumping()  (OG 0x00446620, 0xb bytes; PS2 InitModeJumping__14cLegoMechRacerFv) -- set
// mode @+0xdc = 8 (the third mode-state leaf, twin of Standing=6 / Running=7). Value read from the OG bytes.
void cLegoMechRacer::InitModeJumping()
{
    m_cameraMode = 8;
}

// cLegoMechRacer::SetIgnorePlayerInputs(int)  (OG 0x00446630, 0x0d bytes; PS2 0x00330610, vtable slot 31)
void cLegoMechRacer::SetIgnorePlayerInputs(int ignore)
{
    SetIgnoreControllerInputs(ignore);
}

// PS2 0x00330620. Empty on PS2 and PC.
void cLegoMechRacer::TurboBoost(float amount)
{
}

// cRenderObject::SetShadowable as this teardown uses it. Per-TU view with a unique name, matching the
// established pattern for 0x004aa260 (cf. cBergRenderObj, cMiniFigShadowObj, cStomperRenderObj).
#include "RenderObject.h"   // cRenderObject (SetShadowable 0x004aa260, PS2-attested)   // 0x004aa260

// cGameManager::RemoveFromShieldAnimator(cRenderObject*) (0x0045e960), reached on the gTheGameManager singleton
// OBJECT at 0x005543f8 -- the OG loads the address as an immediate (`mov ecx,0x5543f8`).
// This TU once declared its own view of that singleton under a unique name, which used to be the pattern
// here; the alias-closure phase collapsed every such view onto the one canonical global in GameControl.h.
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (OBJECT, not a pointer)

// cLegoMechRacer::ShutDownObject()  (OG 0x00446180, 0x60 bytes; PS2 0x0032ff20) -- cObject vtable slot 7.
// Twin of cLegoBergRacer::ShutDownObject with one extra leading branch: a shielded racer must first drop its
// shield render object (minifig@+0x1f4 -> +0x48) from the gTheGameManager shield animator. Then chain the cLegoRacer base
// teardown, un-shadow the render object hanging off the sub-object at +0x1e8, shut the minifig down through
// its own slot 7, stop the footsteps, and delete the minifig. Body-confirmed 1:1 against the twin. NOTE both
// inner offsets are +0x48 on PC where the PS2 twin reads +0x44 -- the recorded +4 sub-object shift; trust the
// PC listing. `this+0x1f4` is re-derived at each use, as the OG reloads it.
void cLegoMechRacer::ShutDownObject()
{
    if (CanHaveShield() == 1)   // 0x0044b060 base method
        gTheGameManager.RemoveFromShieldAnimator(m_skeleton->m_renderObject);
    cLegoRacer::ShutDownObject();   // 0x00448f40 (real base)
    m_mobile->m_renderObject->SetShadowable(0, 0, 1);
    m_skeleton->ShutDownObject();         // cObject slot 7 = ShutDownObject
    ShutdownFootsteps();
    delete m_skeleton;
}

#include "String24.h"   // String24 + its INLINED operator== -- the whole of ProcessMessage below

// cMechSkeleton::cMechSkeleton(sInitSkeleton&)  (OG 0x00445ec0, 0x20 bytes, `ret 4`, returns this;
// oracle __ct__13cMechSkeletonFR13sInitSkeleton, NAME-ONLY in LR2.MAP under Lego Mech Racer.cpp --
// the PS2 inlined it, which removes the ADDRESS and not the NAME.)
//
// **t1166 -- THIS WAS BLOCKED FOR A YEAR BY A REFUSAL WRITTEN ABOUT A DIFFERENT CLASS.** The row
// carried tick 29l's note that "this ctor's own class already has a BANKED @88@ MI adjustor thunk,
// and per the ctor vptr-ordering floor it is EITHER/OR per class". Three things were wrong with
// that, each independently sufficient:
//   1. The address was misnamed. 0x00445ec0 is cMechSkeleton's ctor; the cLegoSkeleton ctor that
//      argument was about is 0x0044ec20 (rowed t1165). cMechSkeleton has NO banked @88@ thunk.
//   2. The per-CLASS either/or was falsified at t287 (cBonusPickup is byte-identical WITH both
//      thunks banked). The constraint is PER FUNCTION: it bites only when retail put body stores
//      BEFORE the vptr stores. This body has NO body stores at all -- base call, then the two
//      vptrs, which is exactly where MSVC6 puts them. Nothing can disagree.
//   3. The technique that makes it free was already banked in this tree. cBergSkeleton's ctor
//      (0x0043e0c0) is byte-DONE with a golden and differs from this body in SIX BYTES, all of
//      them reloc operands -- the call displacement and the two vtable addresses. Keeping a FLAT
//      view and writing the vptr stores BY HAND sidesteps the ordering floor entirely, and costs
//      the class nothing: cBergSkeleton has both its ctor and its methods byte-matched.
// The standing rule "before excluding ANY shape, grep status.json for a banked instance of it"
// would have caught this; it was never run.
// 02.12.2026: now a REAL derived ctor (cMechSkeleton : cWalkerSkeleton, include/LegoMechRacer.h) -- the
// base call and both vptr stores are compiler-emitted, as for the cBergSkeleton twin.
cMechSkeleton::cMechSkeleton(sInitSkeleton &init)
    : cWalkerSkeleton(init)
{
}

// cMechSkeleton::SpecialCameraControl(cCamera*, int&)  (OG 0x00446350, 0x27 bytes, ends 0x00446376 then
// nine `90`; PS2 0x003302a0, 0x30) -- hand the camera to the racer's normal-camera worker with a FIXED
// pitch of 20.0f and speed 1.0f, then report handled. The racer hangs off this+0x39c.
//
// EXACT TWIN of cBergSkeleton::SpecialCameraControl (0x0043e450, banked tick 33): same shape, same
// callee, same +0x39c, same two push-IMMEDIATE floats -- ONLY the pitch differs (20.0f here, 8.0f there).
// The cLegoCar twin (0x00443c00) is NOT a copy: it computes its pitch and reads four constants from
// memory. Two of the three share a body; the third does not.
int cMechSkeleton::SpecialCameraControl(cCamera *cam, int &mode)
{
    m_racer->ProcessNormalRacerCamera(cam, mode, 20.0f, 1.0f);
    return 1;
}

#include "LegoObjectMessages.h"   // LRMSG_* message-name globals
#include "LegoWeapon.h"           // cLegoWeapon::DeactivateWeapon (slot 24)

// cMechSkeleton::ProcessMessage(String24&, void*)  (OG 0x004466c0, 0xc9, ends `c2 08 00` at 0x00446786;
// PS2 ProcessMessage__13cMechSkeletonFR8String24Pv 0x330790, 412 bytes)
//
// Forward three weapon-hit messages to the object at `*(this + 0x2a4)`, but only while that object's
// +0x64 reads 2.
//
// **THE GUARD IS TWO SEPARATE EARLY RETURNS, NOT A SHORT-CIRCUIT `&&`** -- each test jumps
// independently to the shared epilogue, which is what an `&&` would not produce.
//
// **NONE OF THE THREE ARMS RETURNS**; each falls through into the next compare, so they are three
// independent `if` statements sharing one epilogue -- and consequently VC6 emits exactly ONE `ret 8`
// here, where every other dispatcher in this vein duplicated it per returning arm.
//
// THE ASYMMETRY IS THE OG's OWN: arm 1 reuses the pointer the guard already loaded, while arms 2 and 3
// re-read `*(this + 0x2a4)`. Spelled out exactly that way rather than tidied into one local.
void cMechSkeleton::ProcessMessage(String24 &msg, void *param)
{
    cLegoRacer *t = m_msgTarget;   // the racer (its +0x64 player-record word)
    if (t == 0)
        return;
    if (t->m_i64 != 2)
        return;

    if (msg == LRMSG_HitByCorkScrew)
        t->HitRacerWithWeapon(4, 255.0f, 0);
    if (msg == LRMSG_HitBySlizer) {
        m_msgTarget->HitRacerWithWeapon(5, 0.0f, 0);
        ((cLegoWeapon *)param)->DeactivateWeapon();   // param = the cWeaponSlizer (it sends `this`)
    }
    if (msg == LRMSG_HitByBloodhound)
        m_msgTarget->HitRacerWithWeapon(3, 170.0f, 0);
}

// cLegoMechRacer::HitRacerWithWeapon(int,float,void*)  (OG 0x004466b0, 0xd; PS2 0x00330770) -- weapons do not
// hurt the mech: it only shows its shield for five seconds.
void cLegoMechRacer::HitRacerWithWeapon(int weapon, float strength, void *source)
{
    TriggerShield(5.0f);
}

// cLegoMechRacer::SetPosition(const Vector&,int)  (OG 0x00446640, 0x6e; PS2 0x00330630) -- move the skeleton,
// and when `update` is set take the racer's own seat position from it.
void cLegoMechRacer::SetPosition(const Vector &pos, int update)
{
    m_skeleton->SetPosition(pos);
    if (update) {
        m_position = *m_skeleton->GetPosition();
        m_position += m_seatOffset;
    }
}

// PS2 0x003306e0; folded with the berg one (0x0043e710)
void cLegoMechRacer::SetOrientation(const Quaternion &q, int update)
{
    m_skeleton->SetOrientation(q);
    if (update) {
        Quaternion *dst = &m_orientation;
        Quaternion *src = m_skeleton->GetQuaternion();
        Quaternion *arg = &m_seatOrient;
        *dst = *src;
        *dst *= *arg;
    }
}

// cLegoMechRacer::ModeRunning(float)  (OG 0x004464d0, 0x14a; PS2 0x00330430) -- blend from standing to running,
// change the animation speed with the pedals and stand still again below the lowest speed.
void cLegoMechRacer::ModeRunning(float dt)
{
    if (m_standBlend < 1.0f) {
        m_standBlend += m_IdleToRunFade * dt;
        if (m_standBlend > 1.0f)
            m_standBlend = 1.0f;
        m_animMaster->SetManualParameters(0, 1.0f, 1.0f - m_standBlend, 0.0f);
    }

    cControlData edge = *GetControlData(0);
    if (edge.m_driving.brake) {
        m_runScale -= m_RunScaleAddition * 3.0f;
    } else if (edge.m_driving.accelerate) {
        if (m_runScale < m_MaxRunScale) {
            m_runScale += m_RunScaleAddition;
            if (m_runScale > m_MaxRunScale)
                m_runScale = m_MaxRunScale;
        }
    } else {
        m_runScale -= m_RunScaleAddition * 0.2f;
    }

    if (m_runScale < m_MinRunScale) {
        m_runScale = m_MinRunScale;
        ChangeMechMode(6);
    }

    m_animMaster->SetManualParameters(1, m_runScale, m_standBlend, 0.0f);
    if (m_runScale > 0.0f)
        m_skeleton->ProcessFootsteps(1);
}

// PS2 0x003305e0. Empty on PS2 and PC.
void cLegoMechRacer::ModeJumping(float dt)
{
}

// PS2 0x003305f0. Empty on PS2 and PC.
void cLegoMechRacer::StopPlayerMoving(int stop)
{
}

// PS2 0x00330600. Empty on PS2 and PC.
void cLegoMechRacer::KillPlayerMotion()
{
}

// cLegoMechRacer::InitialiseObject()  (OG 0x00445f40, 0x233; PS2 0x0032fc80) -- create the mech skeleton on the
// first call, set up its shadow, collisions and the two animations, then run the cLegoRacer part and start
// standing. Twin of cLegoBergRacer::InitialiseObject; only the mech can carry a shield.
void cLegoMechRacer::InitialiseObject()
{
    int created = 0;

    if (!m_State.flag23) {
        created = 1;
        m_skeleton = new cMechSkeleton(MechInitSkel);
        m_skeleton->m_State.SetFlag22(1);
        m_skeleton->m_racer = this;
        SetupFootsteps();
    }

    m_skeleton->InitialiseObject();
    m_mobile = m_skeleton;

    if (created == 1) {
        cRenderObject *ro = m_mobile->m_renderObject;
        cModel *model = ro->m_model;
        ro->SetShadowable(1, "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
        model->m_shadowInfo->SetDimensions(*model->m_boundingBox, 1.5f, 1.25f);
        model->m_shadowInfo->SetNoOffset();
    }

    // SetFlags13_20(6); the call removes a local, which tips the declaration-count tie in SetupFootsteps.
    unsigned &ctl = m_skeleton->m_State.m_flags;
    ctl = (ctl & 0xffe01fff) | 0xc000;
    cCollisionSystem::EnableCollisions(m_skeleton->m_collObj);

    {
        static char AIName[] = "cMechAIObject";   // LR2.MAP AIName, a function static
        String24 aiName(AIName);
        m_aiName = aiName;
    }

    m_animMaster = m_skeleton->m_animMaster;
    m_animMaster->m_mode = 1;
    m_idleAnimId = m_animMaster->FindAnimationID("IDLE_LOOP", 1);
    m_runAnimId = m_animMaster->FindAnimationID("SUPERRUN_LOOP", 1);
    m_animMaster->InitAnimIDIntoSlot(m_idleAnimId, 0);
    m_animMaster->InitAnimIDIntoSlot(m_runAnimId, 1);
    m_animMaster->SetManualParameters(0, 1.0f, 1.0f, 0.0f);
    m_animMaster->SetManualParameters(1, 1.0f, 0.0f, 0.0f);

    m_runScale = m_MinRunScale;
    m_standBlend = 0.0f;
    m_v214 = Vector(0.0f, 0.0f, 0.0f);

    m_skeleton->InitialiseWalkingValues(this, 1);
    cLegoRacer::InitialiseObject();
    if (CanHaveShield() == 1)
        gTheGameManager.AddToShieldAnimator(m_skeleton->m_renderObject, 0.0f);
    m_skeleton->m_renderObject->SetFading(0);
    SetDefaultMode();
}

// cLegoMechRacer::UpdateObject(float)  (OG 0x004461e0, 0x164; PS2 0x00330070) -- the racer update, the shield
// look of the skeleton, the current mode and the steering.
int cLegoMechRacer::UpdateObject(float dt)
{
    int r = cLegoRacer::UpdateObject(dt);

    if (CanHaveShield() == 1) {
        m_skeleton->m_renderObject->SetForcedMaterial((short)m_forcedMaterial);
        m_skeleton->m_renderObject->SetForcedTexture((cTextureBlend &)m_forcedTexture);
        m_skeleton->m_renderObject->m_flags |= 0x20;
        if (m_shieldDuration > 0.0f)
            gTheGameManager.SetShieldAnimator(m_skeleton->m_renderObject, GetShieldStrength());
    }

    switch (m_cameraMode) {
    case 6: ModeStanding(dt); break;
    case 7: ModeRunning(dt);  break;
    case 8: ModeJumping(dt);  break;
    }

    cControlData control = *GetControlData(0);
    float axis = (float)control.m_axis[0] * (1.0f / 127.0f);
    float turn = 0.0f;
    if (axis > 0.1f)
        turn = 100.0f;
    else if (axis < -0.1f)
        turn = -100.0f;

    m_skeleton->SteerWalkerSkeletonByAngle(turn);
    m_skeleton->MoveWalkerSkeleton(1.0f, 0);
    return r;
}

// cLegoMechRacer::SetupFootsteps()  (OG 0x00446790, 0x927; PS2 0x00330930) -- load the foot, piston and swivel sounds
// of both legs and lay out the six steps of the walk. Twin of cLegoBergRacer::SetupFootsteps; the
// descriptor names are the PS2 statics BlueSound1..BlueSound6.
void cLegoMechRacer::SetupFootsteps()
{
    sWalkerFootsteps *fs = &m_skeleton->m_footsteps;
    fs->enabled = 1;

    cSoundInterface *sfx = cSoundInterface::GetSoundSystem(1);

    String24 &name = m_skeleton->m_objName;
    static sInitSoundEffect BlueSound1("Thud", "game data\\sounds\\mars\\bluemech\\foot.vag", name, 1);
    static sInitSoundEffect BlueSound2("Piston", "game data\\sounds\\mars\\bluemech\\pressure.vag", name, 1);
    static sInitSoundEffect BlueSound3("Swivel", "game data\\sounds\\mars\\bluemech\\turner.vag", name, 1);
    static sInitSoundEffect BlueSound4("Thud2", "game data\\sounds\\mars\\bluemech\\foot.vag", name, 1);
    static sInitSoundEffect BlueSound5("Piston2", "game data\\sounds\\mars\\bluemech\\pressure.vag", name, 1);
    static sInitSoundEffect BlueSound6("Swivel2", "game data\\sounds\\mars\\bluemech\\turner.vag", name, 1);

    sfx->SfxAddSound(&BlueSound1, m_skeleton, 0);
    sfx->SfxAddSound(&BlueSound2, m_skeleton, 0);
    sfx->SfxAddSound(&BlueSound3, m_skeleton, 0);
    sfx->SfxAddSound(&BlueSound4, m_skeleton, 0);
    sfx->SfxAddSound(&BlueSound5, m_skeleton, 0);
    sfx->SfxAddSound(&BlueSound6, m_skeleton, 0);

    fs->sounds[0] = sfx->SfxGetSound(m_skeleton, &String24("Thud"));
    fs->sounds[1] = sfx->SfxGetSound(m_skeleton, &String24("Piston"));
    fs->sounds[2] = sfx->SfxGetSound(m_skeleton, &String24("Swivel"));
    fs->sounds[3] = sfx->SfxGetSound(m_skeleton, &String24("Thud2"));
    fs->sounds[4] = sfx->SfxGetSound(m_skeleton, &String24("Piston2"));
    fs->sounds[5] = sfx->SfxGetSound(m_skeleton, &String24("Swivel2"));
    fs->m_08 = 6;

    for (int i = 0; i < 6; i++) {
        fs->sounds[i]->SetVol(0.5f, 0.5f);
        fs->sounds[i]->SetPitch(1.0f);
        fs->sounds[i]->SetFlags(0x80);
        fs->sounds[i]->StopSound();
    }

    fs->m_stepCount = 6;
    fs->m_steps[0].trigger = 0.0f;
    fs->m_steps[0].surface = 0;
    fs->m_steps[0].m_4 = 8.0f;
    fs->m_steps[1].trigger = 2.0f;
    fs->m_steps[1].surface = 1;
    fs->m_steps[1].m_4 = 0.0f;
    fs->m_steps[2].trigger = 5.0f;
    fs->m_steps[2].surface = 2;
    fs->m_steps[2].m_4 = 0.0f;
    fs->m_steps[3].trigger = 15.0f;
    fs->m_steps[3].surface = 3;
    fs->m_steps[3].m_4 = 8.0f;
    fs->m_steps[4].trigger = 17.0f;
    fs->m_steps[4].surface = 4;
    fs->m_steps[4].m_4 = 0.0f;
    fs->m_steps[5].trigger = 20.0f;
    fs->m_steps[5].surface = 5;
    fs->m_steps[5].m_4 = 0.0f;
}
