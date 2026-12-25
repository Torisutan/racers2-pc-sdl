// Lego Berg Racer.cpp — cLegoBergRacer (the berg/snow racer variant). PS2 twin Lego Berg Racer.cpp /
// cLegoBergRacer. Backend base. See include/LegoBergRacer.h. Located via tools/worklist.py; each body
// PS2-confirmed vs its twin before reconstructing.

#include "LegoBergRacer.h"
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem (footstep-sound stop)
#include "Maths.h"            // Quaternion (SetDefaultMode's 0x10-byte orientation temp)
#include "AnimMaster.h"       // cAnimMaster (m_animMaster: SetManualParameters / FindAnimationID / InitAnimIDIntoSlot)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "Skeleton.h"         // sInitSkeleton

// Run animation speed limits, change per frame and blend rate.
const float cLegoBergRacer::m_MinRunScale = 0.3f;   // 0x00531310
const float cLegoBergRacer::m_MaxRunScale = 1.1f;   // 0x00531314
const float cLegoBergRacer::m_RunScaleAddition = 0.05f;   // 0x00531318
const float cLegoBergRacer::m_IdleToRunFade = 1.2f;   // 0x0053131c

// The berg skeleton's static init descriptor. PS2 .bss `BergInitSkel` (0x1f0) in Lego Berg Racer.cpp;
// the PS2 twin passes it to the skeleton ctor exactly as PC does.
static sInitSkeleton BergInitSkel = sInitSkeleton(   // 0x0056cdb8
    sInitGeneralMobile(
        sInitCObject(0, String24("BIG BERG RACER")),
        sInitMobilePhysics(
            sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.8f, 0.1f, 0),
            1000.0f, MatDiag(0.005f, 0.005f, 0.005f)),
        "game data\\animation\\theberg\\theberg.md2", 1),
    "game data\\animation\\theberg\\theberg.bsb",
    "game data\\animation\\theberg\\theberg.skn");

                              // g_zero52f2f0 (0x0052f2f0) comes in via LegoRacer.h

// The shadow texture SetShadowable asks the renderer for. This
// file used to pass the truncated prefix "game data\\common\\effects"; the OG pushes 0x00542348 at
// 0x0043e180, the full path to mini_shadow.tga (its only occurrence in the image), so bergs shadow onto a
// file that does not exist as written. Repo-local name, like every pooled literal here.
// ModeRunning's two run-scale multipliers are SOURCE LITERALS, not named externs: 3.0f pools to
// g_three52f440 (0x0052f440) and 0.2f to g_fifth52f6e4 (0x0052f6e4). Writing them as the externs made VC6
// commute both products and TAIL-MERGE the shared `fmul` -- see the note on ModeRunning below.

// (04.12.2026: the per-TU cBergAnimView view is retired -- include/AnimMaster.h now declares the oracle's float
// SetManualParameters(int,float,float,float), so m_animMaster is called directly.)

// cControlData is only forward-declared in LegoRacer.h, so reaching the button word through the shared
// accessor needs a value CAST -- and that extra cast node costs the load its register (VC6 stops reusing
// the returned pointer's EAX). A per-TU view whose GetControlData returns a COMPLETE type makes the button
// read a plain member access. +0x00 is the held-button bitfield; 0x100 is the "start running" button.
// cBergSkeleton::SpecialCameraControl(cCamera*, int&)  (OG 0x0043e450, 0x27 bytes, ends 0x0043e476 then
// nine `90`; PS2 0x00360740, 0x30) -- hand the camera straight to the racer's normal-camera worker with a
// FIXED pitch of 8.0f and speed 1.0f, then report handled. The racer pointer hangs off this+0x39c.
//
// BOTH FLOATS ARE LITERALS, NOT EXTERNS: the OG pushes `68 00 00 80 3f` and `68 00 00 00 41` as
// IMMEDIATES. Contrast cLegoCar::SpecialCameraControl (0x00443c00), which computes its pitch and reads
// four constants from MEMORY -- the berg skeleton just passes fixed values.
// ---------------------------------------------------------------------------------------------------
// The two CONSTRUCTORS of this compiland, at 0x0043e0c0 and 0x0043e0e0. Both sit BELOW every previously
// rowed function of the TU, which is why the gap map never surfaced them -- it only spans rowed addresses.
//
// Their base ctors are what identify them, and both are already rowed: 0x00452460 is
// cWalkerSkeleton::cWalkerSkeleton(sInitSkeleton&) and 0x004484b0 is
// cLegoRacer::cLegoRacer(sInitLegoRacer*). Each agrees argument-for-argument with the oracle's spelling of
// the corresponding derived ctor (__ct__13cBergSkeletonFR13sInitSkeleton takes a REFERENCE,
// __ct__14cLegoBergRacerFP14sInitLegoRacer takes a POINTER).
//
// THE VTABLE ADDRESSES ARE SELF-VERIFYING, not assumed: 0x005313c4 holds 0x0043e100 at +0x10,
// 0x0043e370 at +0x18, 0x0043e330 at +0x1c and 0x0043e710 at +0x60 -- four functions byte-matched in this
// very file (InitialiseObject, UpdateObject, ShutDownObject, SetOrientation). A vtable containing our own
// goldens is proof of which class it belongs to. It also confirms this file's cBergRacerVT slot reading:
// +0x5c is cLegoRacer::SetPosition 0x00446640 and +0x60 is cLegoBergRacer::SetOrientation 0x0043e710.

// A REAL derived ctor (02.12.2026): the base-ctor call and both vptr stores (primary 0x00531370, MI
// secondary 0x00531320 at +0x58) are emitted by the compiler -- no hand-written vtable stores.
cBergSkeleton::cBergSkeleton(sInitSkeleton &init)
    : cWalkerSkeleton(init)
{
}

// 0x0043e0e0. PS2 0x003601d0: base construction only; the compiler installs the derived vtable.
cLegoBergRacer::cLegoBergRacer(sInitLegoRacer *init)
    : cLegoRacer(init)   // 0x004484b0
{
}

int cBergSkeleton::SpecialCameraControl(cCamera *cam, int &mode)
{
    m_racer->ProcessNormalRacerCamera(cam, mode, 8.0f, 1.0f);
    return 1;
}

// cBergSkeleton::ProcessMessage(String24&,void*)  (vtable slot 15, folded at 0x00489970)
void cBergSkeleton::ProcessMessage(String24 &, void *)
{
}

// cLegoBergRacer::ChangeBergMode(int)  (OG 0x0043e480, 0x17 bytes) -- the mode dispatcher: mode 10 is
// RUNNING, anything else is STANDING. ATTESTED: the PS2 oracle carries the symbol
// `ChangeBergMode__14cLegoBergRacerFi` in Lego Berg Racer.cpp (no .text row -- the PS2 build inlined it),
// and the body is exactly a dispatch to this class's two Init*Mode leaves, both already DONE anchors.
// ARM ORDER read off the body layout: the fall-through arm is InitModeStanding, so the tested condition
// is `!= 10`, not `== 10`. Neither call reloads ECX -- `this` survives in ECX across the compare.
void cLegoBergRacer::ChangeBergMode(int mode)
{
    if (mode != 10)
        InitModeStanding();
    else
        InitModeRunning();
}

                                // include/PoolConstants.h, declared locally per this file's convention

// The base cLegoRacer::UpdateObject(float) 0x00448fc0 (ROWED, src/racer/LegoRacer.cpp) as a DIRECT
// thiscall. A TU-local view rather than a member on the shared LegoRacer.h spine, per this file's
// standing preference -- the call is non-virtual and reloc-masked either way.
// (cBergBaseUpdate view removed 07.12.2026: 0x00448fc0 is cLegoRacer::UpdateObject, the real base.)

// cLegoBergRacer::UpdateObject(float)  (OG 0x0043e370, 0xde bytes, ends 0x0043e44d then two `90`; oracle
// UpdateObject__14cLegoBergRacerFf) -- the per-frame tick. Run the base racer update and keep its result
// for the return, tick whichever mode the racer is in, convert the analog steering axis into a discrete
// +-100 turn command for the walker, drive it at a fixed speed, then sync the racer's own position and
// orientation FROM the walker's mobile sub-object.
//
// SIZE CORRECTED THIS TICK: the row carried pc_size 0x187, which would run to 0x0043e4f7 and swallow THREE
// byte-matched goldens (SpecialCameraControl 0x43e450, ChangeBergMode 0x43e480, SetDefaultMode 0x43e4a0).
// The body ends at 0x0043e44b with `c2 04 00` RET 4, so the true size is 0xde.
//
// THE STEERING BYTE IS ATTESTED, NOT INFERRED: the multiplier at 0x005303d0 is already named gAnalogScale
// in include/PoolConstants.h (= 0.007874015718698502f = 1/127), which is exactly the raw-stick normalizer,
// so the `movsx` of the signed byte at controldata+2 is an analog axis. It is read through a byte cast
// rather than by adding a member to cBergControlData, so ModeStanding's existing shape is untouched.
//
// THE TWO THRESHOLD COMPARES ARE AGAINST MEMORY (`fcom [52f3c8]` / `fcomp [52f2f4]`) so both are EXTERN
// CONSTS, while the three results are IMMEDIATE stores (`mov [esp+10h],42C80000h`) so 0.0f/100.0f/-100.0f
// are SOURCE LITERALS. Both shapes in one function, exactly as the standing lever predicts.
// DEFINED BELOW, after cBergRacerVT -- the virtual view it calls through is declared further down this
// file and C++ needs it complete at the call site. The skeleton's position/orientation are its real
// cMobilePhysics slots 5/7 (02.12.2026).

// cLegoBergRacer::ModeStanding(float)  (OG 0x0043e510, 0x9f bytes; PS2 0x003607f0, 212B) -- the idle-mode
// per-frame tick. ATTESTED by a one-to-one bracket between the two DONE anchors InitModeStanding (0x43e500)
// and InitModeRunning (0x43e5b0): exactly one PS2 symbol and exactly one PC function lie between them.
//
// Poll the racer's control block (GetControlData(0), the cLegoRacer base accessor -- `this` is still live
// in ECX, which is why the OG call looks like a free call); button 0x100 kicks the racer into RUNNING.
// Then decay the idle->run blend weight @+0x224 towards zero at m_IdleToRunFade per second, clamping at 0,
// and push the two blend weights into the anim master @+0x1f8: channel 0 gets the complement (1 - w) and
// channel 1 gets the stored run scale @+0x220 with weight w.
//
// The 1.0f appears TWICE in two different shapes and both are the same source literal: as an FP-expression
// operand it is `fld` from the pooled constant (g_one52f2d0), as a float ARGUMENT it is `push 3f800000h`.
//
// PARKED at 95.3% skeleton / 100% control-flow / 43-vs-43 instructions. The whole residual is ONE
// instruction pair: the OG loads the button word back into the pointer's own register (`mov eax,[eax]` /
// `test ah,1`), ours picks a fresh one (`mov ecx,[eax]` / `test ch,1`). REGISTER-ALLOCATION FLOOR --
// backend sweep is flat (base 95.3, sp5 95.3, rtm 95.3, pack/pack5 86.0, so base IS the maximum) and FOUR
// source constructs were disconfirmed, all returning exactly 95.3%:
//   (1) hoisting the returned POINTER into a local;  (2) a complete-return-type view so the button read
//   needs no value cast;  (3) dropping the `!= 0` from the boolean context;  (4) hoisting the loaded VALUE
//   into a local.  The FP-compare orientation WAS a real source fact and is fixed below (writing it as
//   `0.0f < w` instead of `w > 0.0f` cost 9.3 points and both control-flow diffs).
void cLegoBergRacer::ModeStanding(float dt)
{
    cControlData edge = *GetControlData(0);
    if (edge.m_driving.accelerate)
        ChangeBergMode(10);
    if (m_runBlend > 0.0f) {
        m_runBlend -= m_IdleToRunFade * dt;
        if (m_runBlend < 0.0f)
            m_runBlend = 0.0f;
    }
    m_animMaster->SetManualParameters(0, 1.0f, 1.0f - m_runBlend, 0.0f);
    m_animMaster->SetManualParameters(1, m_runScale, m_runBlend, 0.0f);
}

// cLegoBergRacer::InitModeRunning()  (OG 0x0043e5b0, 0xb bytes; PS2 0x003608d0) — set the anim/mode state
// @+0xdc = 10. Body-confirmed vs PS2 0x3608d0.
void cLegoBergRacer::InitModeRunning()
{
    m_cameraMode = 10;
}

// cLegoBergRacer::InitModeStanding()  (OG 0x0043e500, 0xb bytes; PS2 0x003607e0) — set the state @+0xdc = 9.
// Body-confirmed vs PS2 0x3607e0.
void cLegoBergRacer::InitModeStanding()
{
    m_cameraMode = 9;
}

// cLegoBergRacer::GetSurfaceNormal()  (OG 0x0043e9c0, 0xc bytes; PS2 0x00360f70) — return the address of the
// surface-normal field (@+0x2ac) inside the physics/contact sub-object (ptr @+0x1f4). Body-confirmed vs PS2
// 0x360f70 (PS2 reads +0x1f8; PC +0x1f4 -- layout diff, identical operation).
const Vector &cLegoBergRacer::GetSurfaceNormal()
{
    return m_skeleton->m_surfaceNormal;
}

// PS2 0x00361010. Empty on PS2 and PC.
void cLegoBergRacer::RepairRacer()
{
}

// PS2 0x00361020. Empty on PS2 and PC.
void cLegoBergRacer::HitThePits(float dt)
{
}

// cLegoBergRacer::GetLastGroundContact()  (OG 0x0043e9b0, 0xc bytes; PS2 0x00360f60) — return the address of
// the last-ground-contact field (@+0x2dc) inside the same sub-object (@+0x1f4). Body-confirmed vs PS2 0x360f60.
const Vector &cLegoBergRacer::GetLastGroundContact()
{
    return m_skeleton->m_lastContact;
}

// cLegoBergRacer::ShutdownFootsteps()  (OG 0x0043e980, 0x23 bytes; PS2 0x360f20) -- stop the racer's looping
// footstep sound: fetch the sound system and stop the handle stored in the physics sub-object (@+0x1f4 -> +0x30c).
void cLegoBergRacer::ShutdownFootsteps()
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveSound((cSoundEffect *)m_skeleton->m_footsteps.sounds[0]);
}

// cRenderObject::SetShadowable as this teardown uses it. Per-TU view with a unique name, matching the
// established pattern for 0x004aa260 (cf. cMiniFigShadowObj, cStomperRenderObj, cBHRenderObj).
#include "RenderObject.h"   // cRenderObject (SetShadowable 0x004aa260, PS2-attested)   // 0x004aa260
#include "WalkerSkeleton.h" // cWalkerSkeleton::ProcessFootsteps 0x00453210 (plan row 19)

// (cBergRacerVT retired 10.12.2026: slots 22/23/24/28 are cLegoRacer's real virtuals GetOrientation /
//  SetPosition / SetOrientation / SetDefaultMode, called unqualified -> through the vtable.)

// cLegoBergRacer::SetDefaultMode()  (OG 0x0043e4a0, 0x57 bytes; PS2 0x00360770, 84B) -- put the racer
// back into its default (on-foot, standing) configuration: hand the racer's current orientation to the
// minifig, make the minifig the current mobile in place of the vehicle body (@+0x1e8), and enter
// STANDING mode. ANCHORED by order + size + body: PC order matches PS2 order across this cluster, and
// the body ends in a direct call to InitModeStanding 0x43e500 (a DONE anchor), which is exactly what
// "set the default mode" means for this class.
//
// NOTE this function is NOT in Ghidra's `functions list` for the cluster -- it lives in the gap after
// ChangeBergMode's 9 bytes of `90` padding and was found only by reading the listing across that gap.
//
// The 0x10-byte quaternion copy is a WHOLE-STRUCT assignment (VC6 expands it to four dword pairs
// inline), not four hand-written stores; the OG interleaves the last store and the two ECX loads into
// that sequence, which is scheduling, not source.
// ---------------------------------------------------------------------------------------------------
// cLegoBergRacer::InitialiseObject() support.
extern void *operator new(unsigned int size);   // 0x004a4190 (engine op-new wrapper), per this repo's
                                                // standing convention -- see include/CollisionSystem.h
#include "Models.h"           // cModel (m_boundingBox +0x14, m_shadowInfo +0x28)
#include "ShadowInfo.h"       // sShadowInfo::SetDimensions 0x004c75d0 / SetNoOffset 0x004c7700 (PS2-attested)
#include "CollisionSystem.h"  // cCollisionSystem::EnableCollisions 0x004b9850 (static)

// cLegoBergRacer::InitialiseObject()  (OG 0x0043e100, 0x222 bytes; PS2 0x00360210) -- statement shape
// from the PS2 twin. On the first call (m_State.m_flags bit 0x800000 clear) create the berg skeleton, flag it
// persistent, back-link the racer and set the footstep sound up; then initialise it (cObject slot 4),
// adopt it as the current mobile and -- only when just created -- make it shadowable and size its shadow.
// Copy the physics group and collision flags across, name the AI object, resolve IDLE_LOOP / RUN_LOOP into
// anim slots 0/1, reset the run state, then the walker values, the base racer init and virtual slot 28.
void cLegoBergRacer::InitialiseObject()
{
    int created = 0;

    if (!m_State.flag23) {
        created = 1;
        m_skeleton = new cBergSkeleton(BergInitSkel);
        m_skeleton->m_State.SetFlag22(1);
        m_skeleton->m_racer = this;
        SetupFootsteps();
    }

    m_skeleton->InitialiseObject();          // cObject slot 4 = InitialiseObject
    m_mobile = m_skeleton;

    if (created == 1) {
        cRenderObject *ro = m_mobile->m_renderObject;
        cModel *model = ro->m_model;
        ro->SetShadowable(1, "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
        model->m_shadowInfo->SetDimensions(*model->m_boundingBox, 0.8f, 1.25f);
        model->m_shadowInfo->SetNoOffset();
    }

    m_skeleton->m_physGroup = m_i60;
    // The OG forms &m_State.m_flags first (`add eax,8`) and edits through it -- the codegen of an inline
    // cObjectControl member (LR2.MAP: Object Control.cpp) on the word; a reference
    // stands in for it. PS2 mask = the 8-bit field at bits 13..20 := 6.
    m_skeleton->m_State.SetFlags13_20(6);
    cCollisionSystem::EnableCollisions(m_skeleton->m_collObj);

    // A NAMED local in its own block: the OG re-takes the local's address for the copy source
    // (`lea esi,[esp+0Ch]`) and its 0x18-byte frame is the name buffer alone (reused below).
    {
        static char AIName[] = "cBergAIObject";   // LR2.MAP AIName, a function static
        String24 aiName(AIName);
        m_aiName = aiName;
    }

    m_animMaster = m_skeleton->m_animMaster;
    m_animMaster->m_mode = 1;
    m_idleAnimId = m_animMaster->FindAnimationID("IDLE_LOOP", 1);
    m_runAnimId = m_animMaster->FindAnimationID("RUN_LOOP", 1);
    m_animMaster->InitAnimIDIntoSlot(m_idleAnimId, 0);
    m_animMaster->InitAnimIDIntoSlot(m_runAnimId, 1);
    m_animMaster->SetManualParameters(0, 1.0f, 1.0f, 0.0f);
    m_animMaster->SetManualParameters(1, 1.0f, 0.0f, 0.0f);

    m_runScale = m_MinRunScale;
    m_runBlend = 0.0f;
    m_v214 = Vector(0.0f, 0.0f, 0.0f);

    m_skeleton->InitialiseWalkingValues(0, 0);
    cLegoRacer::InitialiseObject();
    SetDefaultMode();                      // slot 28, vtable +0x70 (virtual)
    m_skeleton->m_renderObject->SetFading(0);
}

// cLegoBergRacer::UpdateObject(float) -- body; see the header comment block earlier in this file for the
// evidence. Placed here because it calls through cBergRacerVT, declared above.
int cLegoBergRacer::UpdateObject(float dt)
{
    int r = cLegoRacer::UpdateObject(dt);

    switch (m_cameraMode) {
    case 9:  ModeStanding(dt); break;
    case 10: ModeRunning(dt);  break;
    }

    float axis = (float)GetControlData(0)->m_axis[0] * (1.0f / 127.0f);
    float turn = 0.0f;
    if (axis > 0.1f)
        turn = 100.0f;
    else if (axis < -0.1f)
        turn = -100.0f;

    m_skeleton->SteerWalkerSkeletonByAngle(turn);
    m_skeleton->MoveWalkerSkeleton(3.5f, 0);

    SetPosition(*m_skeleton->GetPosition(), 1);
    SetOrientation(*m_skeleton->GetQuaternion(), 1);
    return r;
}

// cLegoBergRacer::SetOrientation(const Quaternion&, int)  (OG 0x0043e710, 0x5e bytes; PS2 0x00360b90, 136B)
// -- push the orientation down into the minifig's mobile sub-object, and when `update` is set, read it
// straight back out and cache it in the racer's own orient field (@+0x158), post-processing through
// Quaternion::operator*= 0x004a5500 with m_seatOrient (+0x13c).
//
// BODY-CONFIRMED, not merely ordered: the four dwords land on this+0x158, which include/LegoRacer.h already
// pins as the racer orient quaternion. `ret 8` corroborates the arity, but could NOT have chosen between
// this and the sibling SetPosition(const Vector&,int) -- also `ret 8`. SIZE DID NOT CORROBORATE: 94 PC bytes
// vs the PS2 symbol's 136.
//
// The four-dword copy is a whole-struct assignment THROUGH POINTERS (dst/src locals) --
// following the byte-matched precedent cMobilePhysics::GetAttachedQ 0x004a7040 (slot-7 read + copy +
// Quaternion::operator*=).
void cLegoBergRacer::SetOrientation(const Quaternion &q, int update)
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

// cLegoBergRacer::ModeRunning(float)  (OG 0x0043e5c0, 0x14a bytes; PS2 0x003608e0, 440B) -- the running-mode
// per-frame tick and the mirror of ModeStanding: fade the idle->run blend weight (@+0x224) UP towards 1
// instead of down towards 0, then drive the run scale (@+0x220) from the controls -- button 0x200 brakes
// hard (3x the addition), button 0x100 accelerates up to m_MaxRunScale, neither coasts down (0.2x) --
// clamp at m_MinRunScale and drop back to STANDING if it falls through, push both weights into the anim
// master, and run the footstep processor once the racer is actually moving.
//
// THE FOUR CLASS STATICS LAND CONSECUTIVELY AND IN THE ORACLE'S OWN ORDER (m_MinRunScale 0x00531310,
// m_MaxRunScale 0x00531314, m_RunScaleAddition 0x00531318, m_IdleToRunFade 0x0053131c) -- a layout that
// closes exactly like that is itself corroboration that the four address-less oracle rows are these.
//
// The two `-=` arms share the OG's `fsubr [esi+0x220] / fstp [esi+0x220]` tail: that is VC6 tail-merging
// two arms of one if/else-if/else, not a source-level goto.
//
// THE ONE LEVER THAT MATTERED -- LITERAL vs NAMED EXTERN CHANGED HOW FAR THE TAIL-MERGE REACHED.
// Written as `m_RunScaleAddition * g_three52f440` / `* g_fifth52f6e4` this scored 99.4% (83 vs 82) with a
// single `fmul` missing: VC6 COMMUTED both products, loading the constant and multiplying by the shared
// m_RunScaleAddition, which made `fmul [m_RunScaleAddition]` part of the common suffix and merged it into
// ONE instruction. As source literals `3.0f` / `0.2f` the products keep the OG's operand order, the merge
// stops at the `fsubr`, and it is byte-identical. Both constants still resolve to the same pooled floats.
void cLegoBergRacer::ModeRunning(float dt)
{
    if (m_runBlend < 1.0f) {
        float w = m_IdleToRunFade * dt + m_runBlend;
        m_runBlend = w;
        if (w > 1.0f)
            m_runBlend = 1.0f;
        m_animMaster->SetManualParameters(0, 1.0f, 1.0f - m_runBlend, 0.0f);
    }

    int buttons = *(int *)GetControlData(0);
    if (buttons & 0x200) {
        m_runScale -= m_RunScaleAddition * 3.0f;
    } else if (buttons & 0x100) {
        if (m_runScale < m_MaxRunScale) {
            float s = m_RunScaleAddition + m_runScale;
            m_runScale = s;
            if (s > m_MaxRunScale)
                m_runScale = m_MaxRunScale;
        }
    } else {
        m_runScale -= m_RunScaleAddition * 0.2f;
    }

    if (m_runScale < m_MinRunScale) {
        m_runScale = m_MinRunScale;
        ChangeBergMode(9);
    }

    m_animMaster->SetManualParameters(1, m_runScale,
                              m_runBlend, 0.0f);

    if (m_runScale > 0.1f)
        m_skeleton->ProcessFootsteps(1);
}

// PS2 0x00360aa0. Empty on PS2 and PC.
void cLegoBergRacer::StopPlayerMoving(int stop)
{
}

// PS2 0x00360ab0. Empty on PS2 and PC.
void cLegoBergRacer::KillPlayerMotion()
{
}

// PS2 0x00360ac0; folded with the mech one (0x00446630)
void cLegoBergRacer::SetIgnorePlayerInputs(int ignore)
{
    SetIgnoreControllerInputs(ignore);
}

// PS2 0x00360ad0. Empty on PS2 and PC.
void cLegoBergRacer::TurboBoost(float amount)
{
}

// PS2 0x00360ae0; folded with the mech one (0x00446640)
void cLegoBergRacer::SetPosition(const Vector &pos, int update)
{
    m_skeleton->SetPosition(pos);
    if (update) {
        m_position = *m_skeleton->GetPosition();
        m_position += m_seatOffset;
    }
}

void cLegoBergRacer::SetDefaultMode()
{
    Quaternion q = *GetOrientation();
    m_skeleton->SetForwardDirFromQuat(q);
    ChangeCurrentMobile(m_mobile, m_skeleton);
    InitModeStanding();
}

// cLegoBergRacer::ShutDownObject()  (OG 0x0043e330, 0x40 bytes; PS2 0x00360490, 116B) -- cObject vtable
// slot 7. Chain the cLegoRacer base teardown, un-shadow the render object hanging off the sub-object at
// +0x1e8, shut the minifig (@+0x1f4) down through its own slot 7, stop the footsteps, then delete the
// minifig. Body-confirmed 1:1 against the twin. NOTE the SetShadowable receiver is at base+0x48 on PC
// where the PS2 twin reads base+0x44 -- the same +4 sub-object shift already recorded for cTerrain2's
// teardown; trust the PC listing. `this+0x1f4` is re-derived at each use, as the OG reloads it.
#include "FileName.h"   // sDirectoryName (the .vag path member of the descriptor) + String24

#include "InitSoundEffect.h"   // sInitSoundEffect (shared; Sound Engine.cpp)

#include "SoundEffect.h"   // cSoundEffect: SetVol/SetPitch/SetFlags/StopSound (PAL vtable 0x39d430)

// cLegoBergRacer::SetupFootsteps()  (OG 0x0043e770, 0x1f7; PS2 SetupFootsteps__14cLegoBergRacerFv 0x00360c40)
// Register the one-time static footstep sound (PS2 static `BergSound1`), fetch it back by name into the
// skeleton's footstep block, prime it stopped, and fill a two-record step table.
// Shape evidence: the skeleton name is bound BEFORE the static guard in both binaries (PS2 computes skel+0xc
// above the `if`, PC `add esi,16` above `test al,1`) -> a reference local; PC addresses the step table off
// &m_footsteps (EBP, disp8) -> it is part of sWalkerFootsteps. Byte-identical (4 reloc-addend renders).
void cLegoBergRacer::SetupFootsteps()
{
    sWalkerFootsteps *fs = &m_skeleton->m_footsteps;
    fs->enabled = 1;

    cSoundInterface *sfx = cSoundInterface::GetSoundSystem(1);

    String24 &name = m_skeleton->m_objName;
    static sInitSoundEffect BergSound1("Thud", "game data\\sounds\\footstep\\grass07.vag",
                                       name, 1);   // PS2 static BergSound1

    sfx->SfxAddSound(&BergSound1, m_skeleton, 0);

    fs->sounds[0] = sfx->SfxGetSound(m_skeleton, &String24("Thud"));
    fs->m_08 = 1;

    fs->sounds[0]->SetVol(0.5f, 0.5f);
    fs->sounds[0]->SetPitch(1.0f);
    fs->sounds[0]->SetFlags(0x80);
    fs->sounds[0]->StopSound();

    fs->m_stepCount = 2;
    fs->m_steps[0].trigger = 0.0f;
    fs->m_steps[0].m_4 = 1.0f;
    fs->m_steps[0].surface = 0;
    fs->m_steps[1].trigger = 15.0f;
    fs->m_steps[1].m_4 = 1.0f;
    fs->m_steps[1].surface = 0;
}

void cLegoBergRacer::ShutDownObject()
{
    cLegoRacer::ShutDownObject();   // 0x00448f40 (real base)
    m_mobile->m_renderObject->SetShadowable(0, 0, 1);
    m_skeleton->ShutDownObject();         // cObject slot 7 = ShutDownObject
    ShutdownFootsteps();
    delete m_skeleton;
}

void cLegoBergRacer::HitRacerWithWeapon(int weapon, float strength, void *source)
{
}
