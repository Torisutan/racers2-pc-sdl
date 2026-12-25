// Script Actor.cpp — cScriptActor. PS2 twin Script Actor.cpp / cScriptActor. Backend base.

#include "ScriptActor.h"
#include "ActorFactory.h"   // cActorFactory::Instance / DeleteActor (cross-TU callees)
#include "Bodyparts.h"      // cBodypartManager::CacheFace
#include "AnimHandler.h"    // sAnimSlot (cAnimPlayer::m_entry -> length)
#include "AnimMaster.h"     // cAnimMaster::InitAnimIntoSlot / SetManual* / SetAnimBlend
#include "Skeleton.h"       // cSkeleton::HeadOverride
#include "Minifigs.h"         // cLegoSkeleton::m_minifig (+0x39c), cLegoMiniFig curHead / skeleton / PickExpression
#include "LegoNormalRacer.h"  // cLegoNormalRacer::m_miniFig / SetModeStanding (podium actors)
#include "CheckPoint.h"       // cCheckPointObjectInfo::m_i3c (race position)
#include "SplineSkeleton.h"   // cSplineSkeleton::StopMotion 0x004d65a0 (attested)
#include "MathsConstants.h"
#include <float.h>   // FLT_MAX
#include "MiniFigConstants.h"

// Global bodypart-manager singleton pointer (PS2 twin caches iRam0043268c into the CacheFace `this`; PC reads
// it directly as the guard + the CacheFace receiver). Typed from the confirmed CacheFace call.
#include "Bodyparts.h"   // cBodypartManager + gBodypartMgr @0x00554494
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// Anim blend window in seconds (SetNextAnim) and its inverse.  [inferred] names
const float ActorBlendTime = 0.4f;                     // 0x005331b8
const float ActorBlendScale = 1.0f / ActorBlendTime;   // 0x00572b30

float cScriptActor::m_Speed = 0.0f;   // 0x00572b58


#include "ObjectControlWord.h"   // cObjectControl

// The spline skeleton is the real cSplineSkeleton (SplineSkeleton.h): new(0xc0) + its ctor, then the virtual
// InitialiseObject (slot 4). +0x08 takes an UNGUARDED `or 0x400000` and a GUARDED bit-2 set (the
// m_State.sleepUpdate bitfield store); +0x9c (m_flags) an `and ~2`. (Three views retired 2026-12-11.)

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)

// cScriptActor::cScriptActor()  (OG 0x0047c060, 0x2b bytes; PS2 0x2ea350) -- no model, no actor type, empty names.
cScriptActor::cScriptActor()
    : m_skeleton(0),
      m_actorType(0),
      m_faceTexturesRequired(0)
{
}

// cScriptActor::Initialise()  (OG 0x0047c090, 0x152 bytes; PS2 0x2ea390) -- make the actor's spline skeleton,
// awake and flagged as an actor, then fetch the requested model from the actor factory and, when face textures
// are wanted, cache all eight faces of its minifig's head.
void cScriptActor::Initialise()
{
    sInitSplineSkeleton init;
    cSplineSkeleton *skel = new cSplineSkeleton(&init);
    m_splineSkeleton = skel;
    skel->InitialiseObject();

    skel->m_State.SetFlag22(1);
    skel->m_flags &= ~2;
    skel->m_State.SetSleepingUpdate(1);

    if (m_actorType != 0)
        m_skeleton = cActorFactory::Instance()->NewActor(m_actorType);

    if (m_faceTexturesRequired != 0) {
        m_minifig = ((cLegoSkeleton *)m_skeleton)->m_minifig;
        int face = m_minifig->curHead;
        cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;
        for (int i = 0; i < 8; i++)
            mgr->CacheFace(face, i, 1);
    }
}

// cScriptActor::Shutdown()  (OG 0x0047c1f0, 0x66 bytes; PS2 0x2ea590) -- tear the actor down: if it owns a
// face (this+0x24) and the bodypart manager exists, re-cache all 8 face expressions (7..0) back into the
// pool; if it holds a factory actor (this+4), delete it through cActorFactory::Instance()->DeleteActor;
// then shut down + delete the skeleton/model sub-object (this+0x7c). Body-confirmed == PS2 Shutdown.
// FLOOR (REIMPLEMENTED, no golden): 95.5% skeleton, 100% control-flow, behaviorally exact. Sole residual is a
// 1-insn scheduler transposition -- the OG loads+tests the mgr global (ebx) BEFORE completing the face load
// (ebp), sinking the face load into the test->jz shadow; MSVC (all 5 backends) emits the full base->face
// dependency chain first, then the mgr load. Invariant across every source shape tried (nested-if / flattened
// && / face-inside / direct-global / mgr-cached-early). Same class as the cInputFormat-ctor test-hoist floor.
void cScriptActor::Shutdown()
{
    if (m_faceTexturesRequired != 0) {
        int head = m_minifig->curHead;
        cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;
        if (mgr != 0) {
            for (int i = 7; i >= 0; i--)
                mgr->CacheFace(head, i, 0);
        }
    }
    if (m_actorType != 0)
        cActorFactory::Instance()->DeleteActor(m_actorType);
    m_splineSkeleton->ShutDownObject();
    delete m_splineSkeleton;
    m_splineSkeleton = 0;
}

// cScriptActor::StartScript()  (OG 0x0047c280, 0xee bytes; PS2 0x2ea680) -- begin the actor's script: for a
// podium mode (this+4 == 7 or 8) set up the podium actor; reset the anim/blend state (+0x48/+0x54/+0x4c=0,
// +0x68=10); grab the skeleton's cAnimMaster (skeleton@this+0 -> +0x1e4), mark it active (+0x84=1), load anim
// slot 0 then slot 1 (caching each element's paramC into +0x60/+0x64 and 1.0f into +0x58/+0x5c), snapshot the
// slot-0 duration into +0x50, prime the two manual-blend channels + clear the head-override; finally clear
// the flag bit 4 at (this+0x7c)+8. Body-confirmed == PS2 StartScript.
void cScriptActor::StartScript()
{
    if (m_actorType == 7 || m_actorType == 8)
        SetupPodiumActor();

    m_anim48 = 0;
    m_anim54 = 0;
    m_anim4c = 0;
    m_expression = 10;

    cAnimMaster *am = m_skeleton->m_animMaster;
    am->m_mode = 1;

    am->InitAnimIntoSlot(m_animName.d, 0);
    float d0 = am->Elem(0)->m_speed;
    m_manualSpeed0 = d0;
    m_animSpeed[0] = 1.0f;
    am->InitAnimIntoSlot(m_animName.d, 1);
    float d1 = am->Elem(1)->m_speed;
    m_manualSpeed1 = d1;
    m_animSpeed[1] = 1.0f;
    float d2 = am->Elem(0)->m_entry->length;
    m_anim50 = d2;

    am->SetManualParameters(0, 1.0f, 0.0f, 0.0f);
    am->SetManualParameters(1, 1.0f, 1.0f, 0.0f);
    am->SetManualBlend(0.0f);
    am->SetAnimBlend(0.0f, 2);
    am->SetAnimBlend(0.0f, 3);
    m_skeleton->HeadOverride(0);

    m_linked = 0;
    m_splineSkeleton->m_State.SetSleepingUpdate(0);
}

// cScriptActor::EndScript()  (OG 0x0047c370, 0x5d bytes; PS2 0x2ea7f0) -- end the actor's script: the mirror of
// StartScript's tail. Stop the current motion; grab the skeleton's cAnimMaster (skeleton@this+0 -> +0x1e4); re-load
// anim slots 0 and 1 from the actor's name buffer (@this+0xc); restore the two manual-blend channel speeds from the
// cached slot durations (@+0x60/+0x64); finally SET the flag bit 4 at (this+0x7c)+8 (StartScript clears it, EndScript
// sets it). f60/f64 pass as raw dwords (the OG uses integer MOV, same as SetManualSpeed's int-store). Body-confirmed
// == PS2 EndScript.
// cScriptActor::LinkToMobile(const cMobilePhysics *, const Vector &)  (OG 0x0047c9c0, 0x38 bytes; PS2
// `LinkToMobile__12cScriptActorFPC14cMobilePhysicsRC6Vector` 0x2eb1b0, 44B) -- attach this actor to a
// moving object: remember the mobile @+0x84 and the follow offset @+0x88, raise the linked flag @+0x80,
// then stop any spline motion.
//
// ANCHOR: the 0xc8 hole after StopMotion holds EXACTLY THREE occupants (0x0047c940 / 0x0047c970 /
// 0x0047c9c0), and PS2 Script Actor.cpp defines exactly three functions there in the same order --
// SetPosition(const Vector&) 0x2eb100, SetOrientation(const Quaternion&) 0x2eb150, LinkToMobile 0x2eb1b0.
// **THE SIGNATURE PICKS THIS ONE OUT: it is the only one of the three with TWO arguments (`ret 8`); the
// other two are `ret 4`.** Its single call is StopMotion 0x0047c930, already rowed in this file.
//
// EXTENT: 6 bytes of 0x90 leading filler (SetOrientation ends 0x0047c9ba); ends `c2 08 00` at +0x35.
//
// SHAPE: `mov eax,[esp+4]` reads the FIRST argument BEFORE `push esi`, so the second argument is then at
// [esp+0xc], not [esp+8]. The offset is a whole-Vector copy (three dword moves through esi/eax), and the
// `+0x80 = 1` store is SCHEDULED INTO THE MIDDLE of that copy -- source order is mob, offset, flag, call.
void cScriptActor::LinkToMobile(const cMobilePhysics *mob, const Vector &offset)
{
    m_linkMobile = mob;
    *(Vector *)m_linkOffset = offset;
    m_linked = 1;
    StopMotion();
}


// cScriptActor::SetPosition(const Vector&)  (OG 0x0047c940, 0x26, `ret 4`; PS2 0x2eb100, 80 bytes)
//
// Drop the link latch, stop any spline motion, then hand the position to the skeleton's embedded
// sub-object at +0x58.
//
// **THIS ADDRESS'S CLASS WAS THE OPEN QUESTION FROM TICK 31y, AND THE ORACLE SETTLES IT.**
// include/ScriptedEvents.h declares it as `cEventTarget::FireActorPos1(void *)`. But **cEventTarget has
// ZERO symbols anywhere in LR2.MAP** -- it is a cast-view name this tree invented for the events
// dispatch -- whereas the oracle owns Script Actor.cpp entirely with cScriptActor (16 symbols and no
// other class) and lists SetPosition immediately after StopMotion, exactly as the PC lays them out. The
// bytes already said so in 31y: `this` flows UNCHANGED in ecx into 0x0047c930, which this file has
// byte-matched as cScriptActor::StopMotion.
//
// ORDER IS PINNED BY THE BYTES: the +0x80 clear comes FIRST, before any call -- it is not folded in
// afterwards. `mov esi,[esi]` re-reads `*this` AFTER the StopMotion call because the call clobbers it,
// which is why the skeleton is spelled out again rather than hoisted into a local.
void cScriptActor::SetPosition(const Vector &pos)
{
    m_linked = 0;
    StopMotion();
    m_skeleton->SetPosition(pos);   // cMobilePhysics slot 8 via the +0x58 secondary base
}

// cScriptActor::SetOrientation(const Quaternion&)  (OG 0x0047c970, 0x4a, `ret 4`; PS2 0x2eb150, 92 bytes)
//
// The middle occupant of the same 0xc8 hole, and NOT a mirror of SetPosition -- it neither clears the
// +0x80 latch nor calls StopMotion. It hands the orientation to the skeleton's embedded sub-object
// (slot 9, +0x24, one slot past SetPosition's), then derives the forward vector: build a rotation
// matrix from the quaternion and push {0,0,1} through it.
//
// **THE FRAME PROVES THE TWO LOCALS AND THEIR ORDER**: `sub esp,0x30` = 48 bytes = a Vector (12) at
// [esp+0x08] plus a Matrix (36) at [esp+0x14], exactly and with nothing left over. Both callees were
// already declared and attested in include/Maths.h -- Matrix::operator=(const Quaternion&) 0x004a4d30
// and Vector::operator*=(const Matrix&) 0x004a4e00 -- so nothing new is minted here.
//
// The three {0,0,1} stores appear BETWEEN the matrix call's argument setup and the call itself; that is
// VC6 scheduling into the gap, not source order.
void cScriptActor::SetOrientation(const Quaternion &ori)
{
    m_skeleton->SetOrientation(ori);   // cMobilePhysics slot 9 via the +0x58 secondary base

    Vector dir;
    Matrix m;
    dir.x = 0.0f;
    dir.y = 0.0f;
    dir.z = 1.0f;
    m = ori;
    dir *= m;
}

// cScriptActor::StartMotion(cSpline *)  (OG 0x0047c900, 0x29 bytes; PS2 `StartMotion__12cScriptActorFP7cSpline`
// 0x2eb0b0, 56B) -- bind the spline and this actor's skeleton into the cSplineSkeleton sub-object @+0x7c,
// start its motion, then clear the actor's +0x80 flag.
//
// SIBLING OF StopMotion BELOW and spelled the same way: PS2 order runs SetNextExpression 0x2eafd0 ->
// StartMotion 0x2eb0b0 -> StopMotion 0x2eb0f0, and the PC runs 0x0047c870 -> THIS -> 0x0047c930, 1:1.
// Signature agrees (one pointer argument, `ret 4`). Checked per the 39x rule: no existing row claims
// cScriptActor::StartMotion.
//
// EXTENT: 7 bytes of 0x90 leading filler (SetNextExpression ends 0x0047c8f9, entry is 0x0047c900); ends
// `c2 04 00` at +0x26.
//
// **THE +0x7c SUB-OBJECT POINTER IS RE-READ BEFORE EACH CALL** (`mov ecx,[esi+0x7c]` twice), so it is NOT
// hoisted into a local -- the same member-re-read shape as cWorldSnowManager::Render's loop count, and the
// same spelling StopMotion below already uses. The actor's skeleton is `*(cSkeleton **)this` (+0x00, the
// slot SetSkeleton writes), pushed as SetSplineAndSkeleton's SECOND argument.
void cScriptActor::StartMotion(cSpline *spline)
{
    m_splineSkeleton->SetSplineAndSkeleton(spline, m_skeleton);
    m_splineSkeleton->StartMotion();
    m_linked = 0;
}

// cScriptActor::StopMotion()  (OG 0x0047c930, 0x7 bytes; PS2 0x2eb0f0) -- thin tail-call forwarder: hand off to the
// skeleton/model sub-object's own StopMotion (@this+0x7c -> 0x4d65a0), which clears the active anim slot's bit0 and
// sets the sub-object's +0x9c bit5. On PS2 the sub-object body is inlined here; on PC it is a real out-of-line method
// so this compiles to `mov ecx,[ecx+0x7c]; jmp 0x4d65a0`. Body-confirmed == PS2 StopMotion.
void cScriptActor::StopMotion()
{
    m_splineSkeleton->StopMotion();   // 0x004d65a0 attested
}

void cScriptActor::EndScript()
{
    StopMotion();

    cAnimMaster *am = m_skeleton->m_animMaster;
    am->InitAnimIntoSlot(m_animName.d, 0);
    am->InitAnimIntoSlot(m_animName.d, 1);
    am->SetManualSpeed(0, m_manualSpeed0);   // raw-dword setter (see SetNextAnim note)
    am->SetManualSpeed(1, m_manualSpeed1);

    m_splineSkeleton->m_State.SetSleepingUpdate(1);
}

// The racer objects found in the story-session list are cLegoNormalRacers; SetupPodiumActor stands the match up.

// The race-data block @0x0053e3c0 -- canonical gpRaceData (ORACLE-ATTESTED: LR2.MAP .sdata 003A16E8, Game
// Control.cpp; derivation in include/GameData.h). SetupPodiumActor below used to reach it through a raw
// `*(char **)0x0053e3c0`, which in the standalone build reads an UNMAPPED address (fixed iter 17).
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

// cScriptActor::SetupPodiumActor()  (OG 0x0047ca00, 0x53 bytes; PS2 0x002eb1e0) — scan the story session's object
// list (@0x53e3c0: count@+0x18, pointer array@+0x28) for the racer whose mobile flag (@+0x120 ->+0x3c) matches the
// wanted podium mode (2 if this->f4==7 else 3); bind that racer's skeleton (@+0x1f4 ->+0x64) into this->f0 and
// stand it up. Body-confirmed == PS2 SetupPodiumActor (PC +0x1f4 == PS2 +0x1f8, racer -4 shift).
// Plain counted for, re-reading gpRaceData (PS2 shape); the found arm returns from inside the loop.
void cScriptActor::SetupPodiumActor()
{
    int mode = m_actorType == 7 ? 2 : 3;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        cLegoNormalRacer *racer = (cLegoNormalRacer *)gpRaceData->m_racers[i];
        if (racer->m_checkPointInfo->m_i3c == mode) {
            m_skeleton = racer->m_miniFig->skeleton;
            racer->SetModeStanding();
            return;
        }
    }
}

// cScriptActor::SetSkeleton(cSkeleton*)  (OG 0x0047c260, 0x9 bytes; PS2 0x002ea660) — store the actor's
// skeleton pointer at @+0 (the first member).
void cScriptActor::SetSkeleton(cSkeleton *skel)
{
    *(cSkeleton **)this = skel;
}

// cScriptActor::SetFaceTexturesRequired()  (OG 0x0047c270, 0x8 bytes; PS2 0x002ea670) — mark that this actor
// requires its face textures to be loaded (@+0x24 = 1).
void cScriptActor::SetFaceTexturesRequired()
{
    m_faceTexturesRequired = 1;
}

// The engine's random wrapper (PS2 cRandomWrapper::GetRandomWrapper 0x004b99b0). Callers INLINE its LCG
// rather than calling a Next()/Rand() method: state@+0x24 = state*mult@+0x14 + inc@+0x18, then the mantissa
// trick (state & mask@+0x20) | bias@+0x1c reinterpreted as a float to land in [1,2).
#include "Random.h"   // canonical cRandomWrapper / cRandqfloat (owner src/random/Random.cpp)


// cScriptActor::Update(float)  (OG 0x0047c3d0, 0x3af; PS2 0x2ea8a0) -- one frame of a scripted actor: blend in the
// current anim, stop the old slot and start a queued anim once the blend is over, start the actor's own anim again
// at the end of the current one, retime both slots, run the facial expression and follow the linked mobile.
// Expressions 8 and 9 switch between a neutral and an open face at random moments: 8 shows face 1 or 6, 9 shows
// face 2 and, in between, 3 or 6. The locals for the random draws are [inferred]; they set the operand order.
void cScriptActor::Update(float dt)
{
    cSkeleton *skeleton = m_skeleton;
    cAnimMaster *am = skeleton->m_animMaster;
    skeleton->m_skelFlags |= 0x4000;
    m_anim4c += dt;
    if (m_anim4c < ActorBlendTime) {
        float blend = m_anim4c * ActorBlendScale;
        float amount = m_anim54 == 1 ? blend : 1.0f - blend;
        am->SetManualBlend(amount);
    } else if (m_anim4c < m_anim50) {
        am->StopAnim(m_anim54);
        if (m_anim48 != 0) {
            m_anim48 = 0;
            SetNextAnim(m_queuedName, m_queuedSpeed, m_queuedDuration);
        }
    } else {
        SetNextAnim(m_animName, 1.0f, FLT_MAX);
    }
    am->SetManualSpeed(0, m_Speed * m_animSpeed[0]);
    am->SetManualSpeed(1, m_Speed * m_animSpeed[1]);

    if (m_expression != 10) {
        m_expr6c += dt;
        if (m_expr6c < m_exprTime) {
            if (m_expression == 8) {
                if (m_expr6c > m_expr78) {
                    m_expr74 = m_expr74 == 0;
                    cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
                    int expression = random->GetNonCriticalRandFloat() < 0.65f ? 1 : 6;
                    m_minifig->PickExpression(m_expr74 * expression);
                    if (m_expr74 != 0) {
                        float draw = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
                        m_expr78 += draw * 0.2f + 0.1f;
                    } else {
                        float draw = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
                        m_expr78 += draw * 0.2f + 0.05f;
                    }
                }
            } else if (m_expression == 9) {
                if (m_expr6c > m_expr78) {
                    m_expr74 = m_expr74 == 0;
                    cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
                    int expression = random->GetNonCriticalRandFloat() < 0.65f ? 1 : 4;
                    m_minifig->PickExpression(m_expr74 != 0 ? 2 : expression + 2);
                    if (m_expr74 != 0) {
                        float draw = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
                        m_expr78 += draw * 0.2f + 0.1f;
                    } else {
                        float draw = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
                        m_expr78 += draw * 0.2f + 0.05f;
                    }
                }
            }
        } else {
            m_expression = 10;
            m_minifig->PickExpression(0);
        }
    }

    if (m_linked != 0) {
        const Quaternion *orientation = m_linkMobile->GetQuaternion();
        Vector position = *(const Vector *)m_linkOffset;
        Matrix rotation;
        rotation = *orientation;
        position *= rotation;
        position += *m_linkMobile->GetPosition();
        m_skeleton->SetPosition(position);
        m_skeleton->SetOrientation(*orientation);
    }
}

// cScriptActor::SetNextExpression(int, float)  (OG 0x0047c870, 0x89 bytes; PS2 0x002eafd0) -- queue the
// actor's next facial expression: record it (@+0x68), clear the elapsed timer (@+0x6c), stash the hold time
// (@+0x70) and cache the minifig (@+8 from skeleton+0x39c). Expressions 8 and 9 are the RANDOM ones: clear
// @+0x74 and roll a delay in [0.1,0.3) into @+0x78, then pick the neutral expression 0 instead.
// Body-confirmed 1:1 vs the twin, which names GetRandomWrapper / PickExpression and the constants 1.0/0.2/0.1.
void cScriptActor::SetNextExpression(int expr, float t)
{
    m_expression = expr;
    m_exprTime = t;   // pure float copy: VC6 moves it as an integer (mov, not fld/fstp)
    m_expr6c = 0;
    m_minifig = ((cLegoSkeleton *)m_skeleton)->m_minifig;

    if (expr == 8 || expr == 9) {
        m_expr74 = 0;
        m_expr78 = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 0.2f + 0.1f;
        m_minifig->PickExpression(0);
    } else {
        m_minifig->PickExpression(expr);
    }
}

#include "String24.h"   // String24 -- the anim name is copied in by value

// cScriptActor::SetNextAnim(String24&, float, float)  (OG 0x0047c780, 0xe8; PS2
// SetNextAnim__12cScriptActorFR8String24ff 0x2eae70) -- body-confirmed.
// While the current anim still has more than 0.4s of blend left (+0x4c), the request is QUEUED: the
// name is copied into +0x28, the speed and duration bit-patterns into +0x40/+0x44 and the pending
// flag +0x48 is set. Otherwise it starts immediately on the actor's cAnimMaster (skeleton->+0x1e4):
// load the anim into the current slot (+0x54), set the manual blend to 1.0 for slot 1 and 0 otherwise,
// then work out the play time -- when the caller passes 0 the anim's own length (slot elem ->+4 ->
// +0x144) divided by the speed, less the 0.4 blend window -- reset the elapsed timer, set the manual
// speed, record the speed in the per-slot array at +0x58, and flip to the other slot.
// RAW-DWORD SETTERS: cAnimMaster::SetManualParameters and cAnimMaster::SetManualSpeed are declared
// taking INTS, and their callers hand them float BIT PATTERNS (0x3f800000 = 1.0f), so every value
// going into one of them must be an int / a bit-cast *(int *)&f -- passing a float there would
// convert the number 1065353216 instead of moving its bits. SetManualBlend is NOT one of them: its
// parameter is a real float (PS2 SetManualBlend__11cAnimMasterFf), so the blend below is a float.
void cScriptActor::SetNextAnim(String24 &name, float speed, float duration)
{
    if (m_anim4c < ActorBlendTime) {
        m_queuedName = name;
        m_queuedSpeed = speed;
        m_queuedDuration = duration;
        m_anim48 = 1;
        return;
    }
    cAnimMaster *am = m_skeleton->m_animMaster;
    am->InitAnimIntoSlot((char *)&name, m_anim54);
    float blend = 1.0f;
    if (m_anim54 != 1)
        blend = 0.0f;
    am->SetManualBlend(blend);
    if (duration == 0.0f)
        m_anim50 = am->Elem(m_anim54)->m_entry->length / speed - ActorBlendTime;
    else
        m_anim50 = duration;
    m_anim4c = 0.0f;
    am->SetManualSpeed(m_anim54, speed);
    m_animSpeed[m_anim54] = speed;
    m_anim54 = (m_anim54 == 0);
}
