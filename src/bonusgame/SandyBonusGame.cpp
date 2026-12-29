// Sandy Bonus Game.cpp — cSandyBonusGame (the Sandy-Bay bonus game). PS2 __vt @0x0039f170.
// PC vtable 0x00534780. Unlike the other worlds it carries no pickup model (modelPath = 0) and initialises a
// -1 sentinel at +0x204 (this ctor shape is what identifies it vs PS2 __ct__15cSandyBonusGameFv). Backend base.

#include "SoundEffect.h"   // cSoundEffect -- the +0xe8 / +0xec emitters
#include "PortableMaths.h"
#include "BonusGames.h"
#include "AnimMaster.h"
#include "CollisionSystem.h"   // cCollisionSystem::EnableCollisions (MakeThePassengerStandUpAgain)
#include "ScreenFades.h"   // cEffectScreenFades::ScreenFade 0x00478dd0 (plan row 25: was cEventTarget::FireScreenFade)
#include "WalkerSkeleton.h"   // cWalkerSkeleton -- the passengers held in m_pickups (+0x1e4 anim, +0x2e8 seed)
#include "LegoBricks.h"       // cGeneralStatic -- the drop-off markers in m_targets
#include "LegoNormalRacer.h"  // cLegoNormalRacer::m_car -- the taxi (racer +0x1f8)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "SandyBonusGame.h"
#include "BonusGamesCommon.h"
#include <iterator>      // std::size

const int MyNPCs[7] = { 30, 18, 23, 12, 14, 29, 26 };   // 0x00534760

// The passenger object itself (not its +0x58 node). 0x00452a40 is a shared helper also called from
// cLegoBergRacer::UpdateObject (0x0043e4d1) and cLegoMechRacer::UpdateObject (0x004463e1), so it is a
// real engine method, not Sandy-specific. The old note ended "but nothing attests its name, so it stays
// address-named" -- **THAT SEARCH CLAIM HAS EXPIRED**: it is rowed byte-DONE as
// cWalkerSkeleton::SetForwardDirFromQuat(const Quaternion&).
struct cSandyPassengerView {
    // 2026-09-03: was `Fn452a40`. 0x00452a40 is rowed BYTE-DONE as
    // `cWalkerSkeleton::SetForwardDirFromQuat(const Quaternion&)` (src/skeleton/WalkerSkeleton.cpp,
    // PS2 0x0034b4a0) and the parameter type already matched exactly, so the address-name is retired.
    // The VIEW keeps its own spelling; only the method takes the attested name.
    void SetForwardDirFromQuat(const Quaternion &q);   // 0x00452a40 (__thiscall, one stack arg)
};

// cSandyBonusGame::cSandyBonusGame()  (OG FUN_004985e0, 0x26) -- base-construct, install vtable, clear
// modelPath, set the +0x204 sentinel to -1.
cSandyBonusGame::cSandyBonusGame()
{
    modelPath = 0;
    field204 = -1;
}

// cSandyBonusGame::~cSandyBonusGame()  (OG FUN_00498630, 0xb) -- trivial dtor (+ ??_G at FUN_00498610).
cSandyBonusGame::~cSandyBonusGame()
{
}

// cSandyBonusGame::Begin(int)  (OG FUN_00498640, PS2 Begin__15cSandyBonusGameFi 0x315f40) -- start the Sandy
// bonus game at difficulty `arg`: base begin, drop distance @+0x68 + count @+0x58 (240/5 hard, 300/3 easy),
// f70=1, mirror @+0x64=f68, then clear Sandy's own tail state: f94=0, f1a0=0, f1f8=-1, f1fc=0, f200=0, f1a8=0.
// Body-confirmed vs OG bytes (all the =0 fields share one zeroed register). Twin of the other worlds' Begin.
void cSandyBonusGame::Begin(int arg)
{
    cBonusGameManager::Begin(arg);
    if (arg != 0) {
        f68 = 240.0f;
        count = 5;
    } else {
        f68 = 300.0f;
        count = 3;
    }
    f70 = 1;
    f64 = f68;
    f94 = 0;
    f1a0 = 0;
    f1f8 = -1;
    f1fc = 0;
    f200 = 0;
    f1a8 = 0;
}

// cSandyBonusGame::LoadTextures()  (OG FUN_00498720, PS2 LoadTextures__15cSandyBonusGameFv) -- base LoadTextures,
// then the two passenger HUD indicator textures into texA(@+0x84)/texB(@+0x80). OG strings @0x54964c / @0x54961c.
void cSandyBonusGame::LoadTextures()
{
    cBonusGameManager::LoadTextures();
    texA = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\people full.tga", 0, -1, 1, 1);
    texB = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\people grey.tga", 0, -1, 1, 1);
}

// cSandyBonusGame::Restart()  (OG FUN_004986b0, PS2 0x315fd0) -- base Restart, then Sandy's pickup count/drop
// distance by difficulty (this+0x7c) plus the taxi-passenger state reset (+0x1a0/0x1a8/0x1f8/0x1fc/0x200).
void cSandyBonusGame::Restart()
{
    cBonusGameManager::Restart();
    if (f7c != 0) {
        f68 = 240.0f;
        count = 5;
    } else {
        f68 = 300.0f;
        count = 3;
    }
    f70 = 1;
    f64 = f68;
    f94 = 0;
    f1a0 = 0;
    f1f8 = -1;
    f1fc = 0;
    f200 = 0;
    f1a8 = 0;
}

// cSandyBonusGame::DropAllPickups()  (OG FUN_00499410, 0x35; PS2 0x317160) -- when the taxi is holding a
// passenger (+0x200==1), stop the passenger sound emitter (+0xe8 slot 13), fling the passenger back out of
// the taxi, then reset the drop-off distance (+0x1a8 = 3.0f), the holding flag (+0x200), and the pickup
// counter (+0x78).
void cSandyBonusGame::DropAllPickups()
{
    if (f200 == 1) {
        soundRefE8->StartSound();
        PingThePassengerOutOfTheTaxi();
        f1a8 = 3.0f;   // was `f1a8 = 0x40400000` -- the bit pattern spelled out to get past a wrong
                       // `int` declaration. t304 retyped the field to float; same immediate store.
        f200 = 0;
        f78 = 0;
    }
}

// cSandyBonusGame::MakeThePassengerSitDown()  (OG FUN_00499100, 0x40; PS2 0x316cd0) -- the currently-held
// passenger (skeleton at +0x98[+0x1f8]) plays the "DRIVE_CENTRE" sit-down animation into anim slots 0/1/2
// (its cAnimMaster back-pointer lives at skeleton+0x1e4).
void cSandyBonusGame::MakeThePassengerSitDown()
{
    cWalkerSkeleton *passenger = (cWalkerSkeleton *)m_pickups[f1f8];
    cAnimMaster *anim = passenger->m_animMaster;
    anim->InitAnimIntoSlot("DRIVE_CENTRE", 0);
    anim->InitAnimIntoSlot("DRIVE_CENTRE", 1);
    anim->InitAnimIntoSlot("DRIVE_CENTRE", 2);
}

// cSandyBonusGame::PutThePassengerByTheStopSign()  (OG 0x004991c0, 0xbb; PS2
// PutThePassengerByTheStopSign__15cSandyBonusGameFv) -- place the held passenger beside the current
// DROP-OFF MARKER: take a fixed offset in the marker's local frame, rotate it by the marker's
// orientation, add the marker's position, and push the result into the passenger's transform node.
//
// **NAMED t305. IT WAS CALLED `Fn4991c0` AND THIS COMMENT USED TO SAY `the PS2 twin inlines this, so no
// oracle name exists`. THAT SEARCH CLAIM HAD EXPIRED.** LR2.MAP nests EXACTLY TWO functions under
// StateDroppingOff__15cSandyBonusGameFf: PutThePassengerByTheStopSign and RemoveMinifigAndUpdateScore.
// The second is already rowed at 0x00499280 and is called from StateDroppingOff; this is the only OTHER
// unnamed function StateDroppingOff calls, and PutThePassengerByTheStopSign was the only Sandy oracle
// symbol left that could be it. **AN ELIMINATION OVER A CLOSED SET IS AN IDENTIFICATION.**
//
// THE BODY AGREED INDEPENDENTLY, AND THE OLD NAME FOR THE LOCAL IS WHY IT READ WRONG: the array is
// `this + 0x15c`, the DROP-OFF MARKER array -- not the taxi. StateDrivingWithPassenger already indexes
// the same +0x15c array with f1f8 to find the marker it measures distance to. The local was called
// `taxiObj`, and that one word is what made a stop-sign helper look like a taxi helper for weeks.
//
// SHAPE NOTES (this is the same idiom as cLegoMiniFig::DoSeatPositionThing 0x0044f820):
//  * the +0x1f8 selector is RE-READ for the second array, not cached;
//  * GetQuaternion is called THREE separate times on the source node rather than held in a local;
//  * the offset Vector is three constant stores, so it is a plain 3-arg Vector construction.
void cSandyBonusGame::PutThePassengerByTheStopSign()
{
    cGeneralStatic *marker = m_targets[f1f8];
    Vector v(0.5f, -0.2f, 1.5f);
    Matrix m;
    m = *marker->GetQuaternion();
    v *= m;
    const Vector *p = marker->GetPosition();
    v.x = v.x + p->x;
    v.y = v.y + p->y;
    v.z = v.z + p->z;
    cWalkerSkeleton *passenger = (cWalkerSkeleton *)m_pickups[f1f8];
    passenger->SetPosition(v);
    passenger->SetOrientation(*marker->GetQuaternion());
    passenger->SetForwardDirFromQuat(*marker->GetQuaternion());
}

// cSandyBonusGame::RemoveMinifigAndUpdateScore()  (OG FUN_00499280, 0x56; PS2 0x316f40) -- snap the dropped
// passenger's transform node (skeleton+0x58) back to the origin (slot-8 SetPosition of a zero vec3), clear
// the held-passenger index (+0x1f8 = -1) and pickup counter (+0x78), and bump the score (+0x74).
// 08.12.2026 byte-identical on the typed passenger: cAtomPhysics slot 8 SetPosition(const Vector&) through
// the cWalkerSkeleton's physics base (PS2 0x316f40: vcall slot 8 on skeleton+0x58 with a zeroed vec3).
void cSandyBonusGame::RemoveMinifigAndUpdateScore()
{
    Vector zero;
    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    cWalkerSkeleton *passenger = (cWalkerSkeleton *)m_pickups[f1f8];
    passenger->SetPosition(zero);
    f1f8 = -1;
    f78 = 0;
    f74 = f74 + 1;
}

// cSandyBonusGame::MakeThePassengerStandUpAgain()  (OG FUN_00499140, 0x7f; PS2 0x316d40) -- mark the held
// passenger (skeleton at +0x98[+0x1f8]) as standing (+0x2e8 = 1), stand its node up (slot-0 vcall) and record
// the result in the node's low-bit flag (+0x64), re-enable its collision object (+0x60), then play the
// "IDLE_LOOP" animation into anim slots 0/1/2 (cAnimMaster back-pointer at skeleton+0x1e4).
void cSandyBonusGame::MakeThePassengerStandUpAgain()
{
    cWalkerSkeleton *passenger = (cWalkerSkeleton *)m_pickups[f1f8];
    passenger->m_seed2e8.value = 1;
    cMobilePhysics *node = passenger->MobilePhysics();
    int stood = 1;
    if (node->IsMobile(0) == 0)
        stood = 0;
    node->m_immobile = (unsigned int)stood & 1;
    cCollisionSystem::EnableCollisions(passenger->m_collObj);
    cAnimMaster *anim = passenger->m_animMaster;
    anim->InitAnimIntoSlot("IDLE_LOOP", 0);
    anim->InitAnimIntoSlot("IDLE_LOOP", 1);
    anim->InitAnimIntoSlot("IDLE_LOOP", 2);
}



#include <stdio.h>
#include "EventList.h"   // cEventList::GetEventList (0x0047f990) -- the CANONICAL spelling
#include "Maths.h"       // Vector -- the marker position is COPIED as a struct, see the note
#include "LegoRacer.h"   // cLegoRacer::SetIgnoreControllerInputs (0x0044a550)

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_250_53474c = 250.0f;   // 0x0053474c
static const float g_zero_534750 = 0.0f;   // 0x00534750
static const float g_pt5_534754 = 0.5f;   // 0x00534754
static const float g_7pt5_534758 = 7.5f;   // 0x00534758
static const float g_4_53475c = 4.0f;   // 0x0053475c
static const float g_3_53477c = 3.0f;   // 0x0053477c

// cSandyBonusGame::StateDrivingWithPassenger(float)  (OG 0x00498a70, 0xe7; PS2
// StateDrivingWithPassenger__15cSandyBonusGameFf 0x316480) -- body-confirmed.
// Keep the passenger seated, then test whether the taxi reached the current drop-off point: if the
// squared distance from marker to player is under 250, advance to state 3, mark that route entry
// done, lock the controls, freeze the racer and load the matching "dropoff%i" event list.
// dt is unused -- the OG never reads it.
void cSandyBonusGame::StateDrivingWithPassenger(float /*dt*/)
{
    PutThePassengerInTheTaxi();
    Vector m = *m_targets[f1f8]->GetPosition();
    Vector *pp = racer->GetPosition();
    float dx = m.x - pp->x;
    float dy = m.y - pp->y;
    float dz = m.z - pp->z;
    if (dx * dx + dy * dy + dz * dz < g_250_53474c) {
        f200 = 3;
        m_routeState[f1f8] = 3;
        racer->SetIgnoreControllerInputs(1);
        racer->StopPlayerMoving(1);
        char name[16];
        snprintf(name, std::size(name), "dropoff%i", f1f8);
        m_dropOffEvent = cEventList::GetEventList(name);
        m_subStateTimer = 0;
        m_subState = 0;
    }
}

#include "Foyer.h"          // cFadeHost / cEventTarget host g_fadeHost @0x5544a0 (fader @+0x58, FireScreenFade)
#include "SecondaryEffectsManager.h"   // cSecondaryEffectsManager::m_effect -> cEffectScreenFades::ScreenFade
#include "ScriptedEvents.h" // cEventTarget::FireScreenFade (0x00478dd0)
#include "NPCText.h"        // cNPCTextManager + g_npcTextMgr @0x554490 (StartNPCText id-overload 0x0045ffb0)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// The passenger pick-up wait consts (Sandy Bonus Game.cpp .rdata): the timer threshold @0x534750 (0.0f -- fires
// on the first update), the NPC-text duration @0x534758 (7.5f), and the per-route NPC-text-type table @0x534760.

// cSandyBonusGame::StatePickingUp(float dt)  (OG 0x00498b60, 273B; PS2 0x003165a0) -- the "collect the marooned
// minifig" state. State 0 (waiting to reach the passenger): age the +0x1a4 timer by dt; once it passes the
// threshold, if the pick-up event list (+0x1ac) exists play it (Activate the racer, fade the screen in, start the
// route's NPC dialogue, sit the passenger down, freeze the player) and advance to state 1; otherwise just clear
// +0x1a0, unfreeze, and sit the passenger. State 1 (event playing): once the event list stops running, unfreeze,
// flag done (+0x200=1) and fade out; while it runs, keep the passenger in the taxi.
void cSandyBonusGame::StatePickingUp(float dt)
{
    switch (m_subState) {
    case 0: {
        float timer = dt + m_subStateTimer;
        m_subStateTimer = timer;
        if (timer > g_zero_534750) {
            if (m_pickupEvent != 0) {
                m_pickupEvent->Activate(racer, 1);
                gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(1, 0);
                int idx = f1f8;
                gTheGameManager.m_npcTextMgr->StartNPCText(MyNPCs[idx], idx + 0x121, g_7pt5_534758, 0);
                MakeThePassengerSitDown();
                racer->FreezePlayer(1);
                m_subState = 1;
            } else {
                f1a0 = 0;
                racer->FreezePlayer(0);
                MakeThePassengerSitDown();
            }
        }
        break;
    }
    case 1:
        if (m_pickupEvent->IsRunning() == 0) {
            racer->FreezePlayer(0);
            f200 = 1;
            gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(2, 0);
        } else {
            PutThePassengerInTheTaxi();
        }
        break;
    }
}


// cSandyBonusGame::StateDroppingOff(float dt)  (OG 0x00498c80, 296B; PS2 0x003166f0) -- the "deliver the
// passenger" state, the twin of StatePickingUp but keyed on the drop-off event list @+0x1b0. State 0: age the
// +0x1a4 timer; on expiry, if the drop-off event list exists play it (Activate / fade in / route drop-off NPC
// line (strId 0x128, dur 4.0f) / stand the passenger up again / PutThePassengerByTheStopSign / freeze ->
// state 1), else unfreeze,
// clear the done flag (+0x200=0) and score the drop (RemoveMinifigAndUpdateScore). State 1: once the event
// stops, unfreeze, clear +0x200, score it and fade out; while it runs, keep
// PutThePassengerByTheStopSign ticking.
void cSandyBonusGame::StateDroppingOff(float dt)
{
    switch (m_subState) {
    case 0: {
        float timer = dt + m_subStateTimer;
        m_subStateTimer = timer;
        if (timer > g_zero_534750) {
            if (m_dropOffEvent != 0) {
                m_dropOffEvent->Activate(racer, 1);
                gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(1, 0);
                int idx = f1f8;
                gTheGameManager.m_npcTextMgr->StartNPCText(MyNPCs[idx], 0x128, g_4_53475c, 0);
                MakeThePassengerStandUpAgain();
                PutThePassengerByTheStopSign();
                racer->FreezePlayer(1);
                m_subState = 1;
            } else {
                racer->FreezePlayer(0);
                f200 = 0;
                RemoveMinifigAndUpdateScore();
            }
        } else {
            PutThePassengerInTheTaxi();
        }
        break;
    }
    case 1:
        if (m_dropOffEvent->IsRunning() == 0) {
            racer->FreezePlayer(0);
            f200 = 0;
            RemoveMinifigAndUpdateScore();
            gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(2, 0);
        } else {
            PutThePassengerByTheStopSign();
        }
        break;
    }
}


// cSandyBonusGame::PutThePassengerInTheTaxi()  (OG 0x00498fe0, 0x118) -- seat the held passenger in the
// taxi: take the racer's seat offset out of gpRaceData, nudge it, rotate it into the taxi's frame, add the
// taxi's world position, push position + orientation into the passenger's transform node, then park the
// passenger (clear +0x2e8) and disable its collision object.
//
// SIZE 0x118 RE-DERIVED AND CONFIRMED: `ret` at 0x004990f7, eight `90` bytes, next function
// (MakeThePassengerSitDown) at 0x00499100.
//
// FRAME ARITHMETIC IS EXACT: `sub esp,0x30` = 12 (the Vector at S+0xc) + 36 (the 3x3 Matrix at S+0x18).
// Every byte accounted for, and the 36 is what confirms the second local is a Matrix and not a Vector.
//
// THIRD MEMBER OF THE orient-and-place-a-local-Vector FAMILY (cLegoMiniFig::DoSeatPositionThing 0x0044f820,
// cSandyBonusGame::PutThePassengerByTheStopSign 0x004991c0). Same 0x344-stride seat record at
// gpRaceData+0x360.
//
// CACHING IS PER SITE, AND THIS FUNCTION DIFFERS FROM ITS OWN SIBLING: GetQuaternion is called ONCE and
// held in a register across the whole body (PutThePassengerByTheStopSign calls it THREE times), while
// `this+0xe0` is RE-READ
// three times and the taxi node is RE-DERIVED for GetPosition rather than kept. Read the listing per site.
//
// The three constants were read out of the image: 0x00530c5c = 1.2f, 0x0052f6e4 = 0.2f, 0x0052f3c8 = 0.1f.
// Plain literals -- VC6 pools them itself and emits the memory-operand fadd/fsub.
void cSandyBonusGame::PutThePassengerInTheTaxi()
{
    cWalkerSkeleton *passenger = (cWalkerSkeleton *)m_pickups[f1f8];
    const Quaternion *q = ((cLegoNormalRacer *)racer)->m_car->GetQuaternion();

    const Vector *seat = &gpRaceData->m_players[racer->m_playerSlot].m_seat;
    Vector v = *seat;
    v.x += 1.2f;
    v.y += 0.2f;
    v.z -= 0.1f;

    Matrix m;
    m = *q;
    v *= m;

    v += *((cLegoNormalRacer *)racer)->m_car->GetPosition();

    passenger->SetPosition(v);
    passenger->SetOrientation(*q);
    passenger->SetForwardDirFromQuat(*q);
    passenger->m_seed2e8.value = 0;
    cCollisionSystem::DisableCollisions(passenger->GetCollisionObject());
}

#include "ScriptTriggerManager.h"   // cTriggerManager::Instance (0x0047e360) -- owns the shared marker @+0x7c

// This TU's OWN 3.0f, at 0x0053477c -- immediately before the cSandyBonusGame vtable at 0x00534780.
// cScriptTrigger::Render uses the SAME VALUE from a DIFFERENT address (g_three_53325c @0x0053325c), so each
// TU carries its own copy; naming it per-TU is what keeps the reloc pointing at the right one.

// cSandyBonusGame::Render()  (OG 0x00499450, 0x8b, vtable slot 12; PS2 0x3171c0) -- while a passenger is
// held (+0x204 is not the -1 sentinel), draw the overhead marker above them: take the passenger's world
// position, raise it by 3.0f, copy it into the shared trigger marker (cTriggerManager::Instance()+0x7c, at
// its +0x10), and submit that marker to the renderer's draw list keyed by cRenderer::GetZOrder.
//
// SIZE 0x8b DERIVED (the row said 'end not determined') -- AND IT IS A 14d THUNK TRAP: `ret` at
// 0x004994da, FIVE `90` bytes, then `jmp 0x004994f0` at 0x004994e0. That `jmp` is an incremental-link
// thunk, not this function's tail, because padding separates it from the `ret`. Size = 0x004994db -
// 0x00499450 = 0x8b. Taking the span to the next listed function would have been wrong by ~0x50.
//
// SHRINK-WRAPPED: the early-out `jz` at 0x0049945c targets the epilogue at 0x004994d7, which does NOT pop
// ESI -- because ESI is pushed at 0x00499465, after the branch. `sub esp,0xc` is the one Vector local.
//
// SAME FAMILY AS cScriptTrigger::Render 0x0047ed20 (14d): identical marker object, identical
// `*(Vector *)(marker + 0x10) = v`, identical GetZOrder + Submit(2, 0, marker, z) tail.
//
// The constant is loaded first here because it is a named one of this file (see above).
void cSandyBonusGame::Render()
{
    if (field204 == -1)
        return;

    Vector v = *m_pickups[field204]->m_physics->GetPosition();
    v.y += g_3_53477c;

    cParticle *marker = cTriggerManager::Instance()->m_marker;
    marker->m_pos = v;

    int z = gpRenderer->GetZOrder(&v);
    gpRenderer->groupedCache->Add(RENDER_TYPE_2, 0, marker, z);
}

#include "Skeleton.h"   // cSkeleton::SetExternalForce(Vector&) 0x004c24b0

// cSandyBonusGame::PingThePassengerOutOfTheTaxi()  (OG 0x004992e0, 0x12d) -- eject the held passenger:
// re-enable their collision, clear the two "riding" flag bits, mark them airborne, shove them straight up
// with a 2000-unit external force, nudge their transform two units along the taxi's up-axis, and start the
// in-air animation on both blend slots.
//
// SIZE 0x12d DERIVED: `ret` at 0x0049940c, `90`s to DropAllPickups at 0x00499410.
//
// SetImmobile(0) is the header inline that cSplineLinker::StopMotion uses.
void cSandyBonusGame::PingThePassengerOutOfTheTaxi()
{
    cWalkerSkeleton *passenger = (cWalkerSkeleton *)m_pickups[f1f8];
    cAnimMaster *anim = passenger->m_animMaster;
    cCollisionSystem::EnableCollisions(passenger->m_collObj);

    passenger->m_State.SetFlag1(0);

    passenger->m_seed2e8.value = 1;
    cMobilePhysics *node = passenger->MobilePhysics();
    node->SetImmobile(0);

    Vector up;
    ((cLegoNormalRacer *)racer)->m_car->GetRotationMat()->GetColumn(1, up);
    up *= 2.0f;

    passenger->m_skelFlags |= 0x40000;
    Vector force(0.0f, 2000.0f, 0.0f);
    passenger->SetExternalForce(force);

    Vector np = *node->GetPosition();
    np += up;
    node->SetPosition(np);

    anim->InitAnimIntoSlot("INAIR_LOOP", 0);
    anim->InitAnimIntoSlot("INAIR_LOOP", 1);
}

// ---------------------------------------------------------------------------------------------------
// cSandyBonusGame::StateActive(float)  (OG 0x00498770, 0x14a; PS2 StateActive__15cSandyBonusGameFf;
// vtable slot 31) -- Sandy's override of the round-clock state: run the marker blink, run the base
// class's countdown ladder and end conditions, then dispatch to whichever taxi sub-state is current.
//
// ATTESTED BY ITS OWN JUMP TABLE (t302). LR2.MAP nests exactly four handlers under
// StateActive__15cSandyBonusGameFf -- StateDrivingSolo, StateDrivingWithPassenger, StatePickingUp,
// StateDroppingOff -- and `jmp [eax*4 + 0x4988bc]` dispatches [+0x200] to 0x004988d0 / 0x00498a70 /
// 0x00498b60 / 0x00498c80, the last three ALREADY ROWED under exactly those names. Four targets, three
// independently confirmed, in the oracle's own order.
//
// ⚠ SIZE 0x14a IS CODE ONLY. The last `ret 4` ends at 0x004988b9; two bytes of `8b ff` (`mov edi,edi`)
// then align the 0x10-byte JUMP TABLE at 0x004988bc, and four 90s run to StateDrivingSolo at 0x004988d0.
// A slice that swallowed the table would disassemble data as instructions.
//
// **+0x1fc IS A float, AND THIS FUNCTION IS WHAT PROVED IT** -- see the header. Restart and Begin only
// ever store 0 into it, and `f1fc = 0` and `f1fc = 0.0f` are the same immediate store, so the wrong
// `int` survived until a reader turned up. `fadd`/`fst` on it here is unambiguous.
//
// THE COUNTDOWN LADDER IS THE BASE CLASS'S, VERBATIM -- descending table 0x0054934c indexed by the
// +0xf0 cursor, slot 7 with 2.0f then slot 13 on the +0xec emitter, and both PrepareEndState calls.
// Transcribed from cBonusGameManager::StateActive in BonusGamesCommon.cpp rather than re-derived.
// ⚠ ONE REAL DIFFERENCE FROM THE BASE, READ OFF THE BYTES: the score test is `cmp ecx,eax / jnz`, i.e.
// EQUALITY (`f74 == count`), where the base has `>=`. Do not copy the base's comparison.
//
// The two dt-restoring arms are not symmetry for its own sake: arms 2 and 3 (picking up / dropping off)
// add dt back into f64, so the round clock does not run while the taxi is stopped. Arms 0 and 1 let it
// run. That is the whole point of doing the subtract before the switch.

// 0x00534754 = 0.5f, READ FROM THE IMAGE (00 00 00 3f), not inferred. It is a NAMED object rather than
// a literal by the t283 rule: the OG's `fcom` sits BELOW the member store (`fst [esi+0x1fc]` then
// `fcom [0x00534754]`), which is where a named extern's load gets pinned; a literal's would hoist above.

int cSandyBonusGame::StateActive(float dt)
{
    f1fc = f1fc + dt;
    field204 = -1;
    if (f1fc > g_pt5_534754) {
        f1fc = f1fc - g_pt5_534754;
        f94 = (f94 == 0);
    }

    f64 = f64 - dt;
    if (f64 < TimeGateValues[m_countdownIdx]) {
        soundRefEC->SetPitch(2.0f);
        soundRefEC->StartSound();
        ++m_countdownIdx;
    }

    if (f64 < 0.0f) {
        f64 = 0.0f;
        field5c = 0;
        PrepareEndState(0x8b);
    }

    if (f74 == count) {
        field5c = 1;
        PrepareEndState(0x23);
    }

    switch (f200) {
    case 0:
        StateDrivingSolo(dt);
        return 1;
    case 1:
        StateDrivingWithPassenger(dt);
        return 1;
    case 2:
        StatePickingUp(dt);
        f64 = dt + f64;
        return 1;
    case 3:
        StateDroppingOff(dt);
        f64 = dt + f64;
        break;
    }

    return 1;
}

// ---------------------------------------------------------------------------------------------------
// cSandyBonusGame::StateDrivingSolo(float)  (OG 0x004988d0, 0x195; PS2 StateDrivingSolo__15cSandyBonusGameFf)
// -- switch arm 0 of StateActive: the taxi is empty. Either run out the stand-up countdown on the
// passenger we just ejected, or hunt for the nearest waiting minifig and, on the button, go pick it up.
//
// ATTESTED TWICE OVER (t302): it is arm 0 of StateActive's jump table and LR2.MAP lists StateDrivingSolo
// first among the four nested handlers; and the call tree closes it -- the oracle nests
// MakeThePassengerStandUpAgain under StateDrivingSolo, and this body calls 0x00499140, already byte-DONE
// under exactly that name.
//
// **+0x1a8 IS A float, AND THE OLD SOURCE WAS ALREADY WORKING AROUND THE WRONG TYPE.** See the header:
// PingThePassengerOutOfTheTaxi had to write `f1a8 = 0x40400000` to get 3.0f past an `int` declaration.
// A bit pattern that makes a wrong type work anyway is the documented fingerprint of a wrong type model.
//
// ⭐ `0x7f7fffff` SEEDED INTO THE RUNNING MINIMUM IS FLT_MAX, and that single constant is what makes this
// loop a NEAREST-search rather than a threshold test. No `fsqrt` anywhere, so every comparison is on
// SQUARED lengths -- including the 250.0f range cap, which is the same g_250_53474c that
// StateDrivingWithPassenger uses.
//
// THE ARGUMENT SLOT IS REUSED AS A LOCAL: `best` lives in dt's home slot at [esp+0x20]. dt is dead in
// this branch (it is only read in the countdown arm, which is mutually exclusive), so VC6 takes the slot.
// That is why the frame is only 0x10 -- one `char name[16]`, which the racer-position Vector shares
// because their scopes are disjoint.
//
// ⚠⚠ `st[i] = 2` AT THE END USES THE POST-LOOP `i`, NOT `f1f8`. The OG really does write through EBX,
// which still holds the loop counter (== the array count, or 0 if the loop was skipped) rather than the
// winning index it just stored into +0x1f8. Reproduced faithfully -- this is the original's behaviour,
// not a transcription slip, and "fixing" it would break the match AND the game's observed behaviour.
//
// The two nearby indices are NOT the same thing: +0x98 is the candidate array and +0x1b8 is a parallel
// per-route state array, which is why the OG walks one pointer and reaches the second as [edi+0x120]
// (0x98 + 0x120 == 0x1b8). Cross-checked against StateDrivingWithPassenger, which writes 3 into the same
// +0x1b8 array indexed by f1f8.

// The button read is cLegoRacer::GetControlData(1)->m_buttons[1] & 0x20 -- cControlData is complete
// (LegoRacer.h) with byte members, so VC6 emits the OG's `test byte ptr [eax+1],0x20` directly.

void cSandyBonusGame::StateDrivingSolo(float dt)
{
    if (f1a8 > 0.0f) {
        f1a8 = f1a8 - dt;
        if (f1a8 < 0.0f) {
            MakeThePassengerStandUpAgain();
            m_routeState[f1f8] = 1;
        }
    } else {
        float best = 3.402823466e+38f;   // FLT_MAX, stored as the immediate 0x7f7fffff
        int i;

        for (i = 0; i < m_numPickups; ++i) {
            int s = m_routeState[i];
            if (s == 0 || s == 1) {
                Vector v = *racer->GetPosition();
                const Vector *p = ((cWalkerSkeleton *)m_pickups[i])->GetPosition();
                float dx = v.x - p->x;
                float dy = v.y - p->y;
                float dz = v.z - p->z;
                float d = dz * dz + dy * dy + dx * dx;
                if (d < best && d < g_250_53474c) {
                    best = d;
                    field204 = i;
                }
            }
        }

        if (field204 != -1) {
            if ((racer->GetControlData(1)->m_buttons[1] & 0x20) != 0) {
                f1f8 = field204;
                f200 = 2;
                char name[16];
                snprintf(name, std::size(name), "pickup%i", f1f8);
                m_pickupEvent = cEventList::GetEventList(name);
                m_subStateTimer = 0;
                m_subState = 0;
                f78 = 1;
                m_routeState[f1f8] = 2;         // port: retail has i, one past the last passenger
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------
// cSandyBonusGame::LoadPickups()  (OG 0x00498db0, 0xbe; PS2 LoadPickups__15cSandyBonusGameFv) -- build
// the route table at load time: for n = 0, 1, 2, ... look up the world object called "pickup<n>" and,
// while one exists, pair it with the object called "target<n>", clear that route's state and keep going.
// The loop's own failure to find "pickup<n>" is what sets the count.
//
// **THE THREE PARALLEL ARRAYS ARE WHAT NAME IT** (t305): +0x98 holds the waiting minifigs, +0x15c the
// drop-off markers and +0x1b8 the per-route state, and this is the only function that fills them --
// exactly the three that StateDrivingSolo, StateDrivingWithPassenger and StateDroppingOff read.
//
// **THE 0x40 FRAME DECOMPOSES EXACTLY**: 0x10 for the name buffer plus TWO 24-byte String24 temporaries
// at +0x14 and +0x2c -- one per GetcObject call, each with its own slot because String24 has a ctor.
// That is the frame-size checksum, and it is what says there are two temporaries rather than one reused.
//
// The count at +0xd8 is a MEMBER re-read on every use, not a local -- which is why every consumer in
// this TU re-reads it too. `target%i` at 0x00549688 and `pickup%i` at 0x0054953c were both read from the
// image; StateDrivingSolo uses the same `pickup%i` format for the EVENT LIST name, not the object name.
//
// Nothing new was minted: String24's const char* ctor (0x004a2130) and cObject::GetcObject (0x004a37f0) are
// both already rowed byte-DONE, and the `cObject::GetcObject(String24(name), 0, 0)` idiom is spelled here
// exactly as src/ai/AISystem.cpp and src/object/ObjectControl.cpp already spell it.
//
// **PARKED AT 41.6% (t306). BEHAVIOUR IS EXACT; THE RESIDUAL IS ONE PRECISELY NAMED OPTIMISATION.**
// VC6 PEELS THE FIRST ITERATION because it CONSTANT-PROPAGATES the just-zeroed +0xd8 count into the
// first sprintf's third argument: ours emits `push 0` (and reorders the `mov [esi+0xd8],0` down past the
// argument pushes, which is the proof it had already folded), where the OG emits `mov eax,[esi+0xd8] /
// push eax` even on the very first pass. One folded constant costs a duplicated loop head, and that
// duplication is the whole 41.6%.
//
// ⛔ PROBED AND INERT TO THE DECIMAL -- DO NOT RE-SPEND THESE FOUR:
//   * `break` vs `return` for the mid-loop exit               -- 41.6%, identical
//   * `char name[16]` declared inside the loop vs outside     -- 41.6%, identical
//   * an explicit `goto again;` loop instead of `for (;;)`    -- 41.6%, identical
//   * a backend sweep: pack/pack5 give 51 vs 51 instructions (the OG's count!) but WORSE control flow,
//     82.4% against base/sp5's 87.5% -- so by the documented triage this is NOT the loop-rotation
//     backend class either.
// Four probes moving the score by ZERO is the t290 signal, twice over. **The rotation is not reachable
// from the loop's SHAPE; it follows from the count being provably 0 at the head.** A re-attempt should
// start by asking what makes the initial value opaque to VC6 -- not by re-permuting the loop.
#include "String24.h"    // String24 value type + its const char* ctor (0x004a2130)
#include "LayerMask.h"   // cLayerMask -- the third parameter's type, per ObjectControl.cpp's declaration


void cSandyBonusGame::LoadPickups()
{
    char name[24];

    m_numPickups = 0;
    // while (1), NOT for (;;): VC6 rotates the for(;;) form (forwarding the 0 into the first sprintf); the
    // OG keeps the unrotated loop with the jmp back to the top. PS2 0x316860 is a while(true).
    while (1) {
        snprintf(name, sizeof(name), "pickup%i", m_numPickups);
        cObject *obj = cObject::GetcObject(String24(name), 0, 0);
        if (obj == 0)
            break;
        m_pickups[m_numPickups] = obj;

        snprintf(name, std::size(name), "target%i", m_numPickups);
        m_targets[m_numPickups] = (cGeneralStatic *)cObject::GetcObject(String24(name), 0, 0);
        m_routeState[m_numPickups] = 0;
        ++m_numPickups;
    }
}

// ---------------------------------------------------------------------------------------------------
// cSandyBonusGame::UpdateMapHUDItems()  (OG 0x00498e70, 0x169; PS2 UpdateMapHUDItems__15cSandyBonusGameFv)
// -- VTABLE SLOT 33, overriding cBonusGameManager::UpdateMapHUDItems 0x00497d80. Redraw the mini-map:
// one dot per route that is still live, the player arrow with its heading, and the destination marker.
//
// **THE SLOT IS READ FROM THE VTABLE, NOT INFERRED** (t308): 0x00534574 lists slots 32..35 as
// 0x00497c80 / 0x00497d80 / 0x00497ee0 / 0x00498120, anchored on slot 31 = StateActive and slot 34 =
// UpdateCarriedHUDItems, both already rowed.
//
// **THE 0x30 FRAME DECOMPOSES EXACTLY**: 4 (the loop counter, spilled) + 8 (one sPoint) + 0x24 (one
// Matrix) = 0x30, laid out low-to-high in that declaration order.
//
// ⭐ `fchs` + `fpatan` IS A HEADING: atan2(m[2], -m[8]) on the racer's orientation matrix, i.e. the
// forward vector's x against its negated z. `atan2` is an /O2 INTRINSIC in VC6 and compiles to the bare
// `fpatan` with no call -- the same device src/camera/CinematicOperator.cpp documents for `atan`.
//
// **PI IS A LITERAL HERE, NOT include/Maths.h's `extern const float PI`, AND THE ADDRESS PROVES IT.**
// The `fld` reads 0x0053473c, which sits inside THIS TU's own .rdata run next to g_250_53474c
// and g_zero_534750 -- a per-TU pooled copy, which is what a literal produces. The shared
// `PI` object lives at 0x0053708c and would have relocated there instead. (The base class's copy of the
// same function reads its OWN copy at 0x00534540. Same value, three addresses, one per TU.)
// ⭐ The 0.5f, by contrast, IS the shared pool object g_half52f408 -- and it HAS to be, because if both
// operands were literals VC6 would fold `PI * 0.5f` into a single constant and the `fmul` would vanish.
// **The pair only survives because exactly one of the two is opaque to the compiler.**
#include "Overlay.h"        // cOverlay::SetPosition/SetVisibility/SetAngle + sPoint

#include <math.h>
// CORRECTED 03.12.2026 by reloc_target_check: the OG is `fld [0x0053473c] (PI); fmul [0x0052f408] (0.5)`.
// The old `3.141593f * g_half52f408` literal compiled to the SWAPPED pair (fld half; fmul PI) -- same bytes
// under the masked relocs, wrong targets. VC6 emits `a * b` here as fld b; fmul a (measured: both orders checked), and a literal always goes second, so the PI the OG loads FIRST
// must be a named object: this TU's own copy at 0x0053473c.

void cSandyBonusGame::UpdateMapHUDItems()
{
    int i;
    sPoint pt;
    Matrix m;

    for (i = 0; i < m_numPickups; ++i) {
        cOverlay *dot = hud10c[i];
        int s = m_routeState[i];
        if (s == 0 || s == 1) {
            GetMapDotPosition(pt, *((cWalkerSkeleton *)m_pickups[i])->GetPosition());
            dot->SetPosition(pt);
            dot->SetVisibility(1);
        } else {
            dot->SetVisibility(0);
        }
    }

    GetMapDotPosition(pt, *racer->GetPosition());
    m = *racer->GetOrientation();
    hud110->SetAngle((float)(Atan2(m.m[2], -m.m[8]) - (double)(0.5f * PI)));
    hud110->SetPosition(pt);
    hud110->SetVisibility(1);

    if (f1f8 != -1 && f200 == 1) {
        GetMapDotPosition(pt, *m_targets[f1f8]->GetPosition());
        hud114->SetPosition(pt);
        hud114->SetVisibility(f94);
    } else {
        hud114->SetVisibility(0);
    }

    hud108->SetVisibility(1);
}

// cSandyBonusGame::ProcessPickup(void*)  (PS2 0x3172b0, 8 B: an empty override -- the taxi game collects
// passengers through its own state machine). PC: slot 26 of 0x00534780 is the shared `ret 4` hub 0x00403930.
void cSandyBonusGame::ProcessPickup(void * /*pickup*/)
{
}

// PS2 0x003172c0. Empty on PS2 and PC.
void cSandyBonusGame::StaticCollision(float /*dt*/)
{
}
