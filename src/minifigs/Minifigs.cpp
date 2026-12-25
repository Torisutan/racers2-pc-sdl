// Minifigs.cpp — cLegoMiniFig (PC reconstruction). PS2 oracle: Minifigs.cpp / class cLegoMiniFig.
// Reconstructed leaf-up; see include/Minifigs.h for layout/anchors. Backend: TBD (sweep the batch).

#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830
#include "Minifigs.h"
#include "Maths.h"     // Vector (hit->z)
#include "Skeleton.h"  // cSkeleton::HeadOverride (0x4c26e0) — head look-override
#include "AnimMaster.h" // cAnimMaster::InitAnimIntoSlot/SetManualBlend/SetManualSpeed + cAnimPlayer (SetNextBuilderAnim)
#include "Bodyparts.h"   // cBodypartManager::CacheFace 0x0044e190 (attested)
#include "Foyer.h"   // cFoyerManager @0x0055447c (full type for the calls below)
#include "Textures.h"   // cMaterialProps / cMatPropBlock -- InitialiseShield builds one
#include "ControlInterface.h"   // cControlInterface::GetController 0x004b7f60 (plan row 56)
#include "ControlGeneric.h"     // cController::GetRealDevice 0x004b7dd0 (plan row 55)
#include "LegoRacer.h"          // cLegoRacer fields (ShutDownObject, ModeInitDriving, UpdatePhysics)
#include "StoryControl.h"       // RaceData() -- the typed gpRaceData view (player records)
#include "GameControl.h"        // gTheGameManager @0x005543f8 (m_bonusGameMgr @+0xbc)
#include "Secondaries.h"        // cSecondaryManager::m_carBuilder (ModeCarBuilder)
#include "CarBuilderManager.h"  // cCarBuilderManager::GetDriverPos
#include "Random.h"             // cRandomWrapper::GetNonCriticalRandFloat (ModeInitBuilder)
#include "BonusGames.h"         // cBonusGameManager::statePhase @+0xf8 (ModeStanding)
#include "RaceControl.h"        // cRaceManager::m_checkPoints -> cCheckPointSupervisor / cCheckPoint (head-look target)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "Skeleton.h"   // sInitSkeleton
#include "ShadowInfo.h"
#include "InitSoundEffect.h"
#include "SoundEffect.h"
#include "EffectsManager.h"
#include "FlameTrail.h"     // cEffectFlameTrails
#include "LegoCollisionEffects.h"

// The spawn descriptors of the minifig bodies and of the minifig head.
static sInitSkeleton MyInitSkel = sInitSkeleton(   // 0x0056f020
    sInitGeneralMobile(
        sInitCObject(0),
        sInitMobilePhysics(
            sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.2f, 0),
            100.0f, MatDiag(0.01f, 0.01f, 0.01f)),
        "game data\\characters\\bodies\\models\\minifig body.md2", 1),
    "game data\\characters\\bodies\\models\\minifig body.bsb",
    "game data\\characters\\bodies\\models\\minifig body.skn");

static sInitGeneralMobile MyInitHeadGM = sInitGeneralMobile(   // 0x0056f530
    sInitCObject(2, String24("MiniFigHead")),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    "game data\\characters\\heads\\models\\alexis.md2", 1);

static sInitSkeleton MyMartianSkel = sInitSkeleton(   // 0x0056ed10
    sInitGeneralMobile(
        sInitCObject(0),
        sInitMobilePhysics(
            sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.2f, 0),
            100.0f, MatDiag(0.01f, 0.01f, 0.01f)),
        "game data\\aliens\\alien bodies\\models\\alien body.md2", 1),
    "game data\\aliens\\alien bodies\\models\\alien body.bsb",
    "game data\\aliens\\alien bodies\\models\\alien body.skn");

static sInitSkeleton MyRamaSkel = sInitSkeleton(   // 0x0056f218
    sInitGeneralMobile(
        sInitCObject(0),
        sInitMobilePhysics(
            sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.2f, 0),
            100.0f, MatDiag(0.01f, 0.01f, 0.01f)),
        "game data\\ramas\\rama bodies\\models\\rama body.md2", 1),
    "game data\\ramas\\rama bodies\\models\\rama body.bsb",
    "game data\\ramas\\rama bodies\\models\\rama body.skn");
#include "EventList.h"   // cEventList::m_bAnyScriptActive (LR2.MAP static; address on the declaration)
#include "MobilePhysics.h"   // cAtomPhysics::Physics30FPSRatio @0x00579128

// [inferred] the 8 bytes SetForcedTexture copies as two dwords. Only TriggerShield builds one, and it
// writes the second dword as a SHORT plus two separate zero bytes, so the second dword is not a plain int.
// The field NAMES are ours; the widths and offsets are read off the stores.
struct sForcedTexturePair {
    int   mode;      // +0x00  always 1 here; ResetForcedTexture clears the destination @+0x180 to -1
    short texture;   // +0x04  the shield texture id, read as a WORD from +0x178
    char  pad6;      // +0x06
    char  pad7;      // +0x07
};

struct cCamera;
#include "LegoRacer.h"   // cLegoRacer::ProcessNormalRacerCamera 0x00449750 (declared-only; masked reloc)

// Speed of the run animations: normal, the limits with some rage and with full rage, and the offset that turns the speed
// into the length of a step. The first three names are in LR2.MAP, the last one is [inferred].
const float cLegoMiniFig::m_FigRunSpeedDefault = 1.25f;      // 0x00531b30
const float cLegoMiniFig::m_FigRunSpeedHigh = 3.0f;         // 0x00531b34
const float cLegoMiniFig::m_FigRunSpeedHighest = 4.0f;     // 0x00531b38
static const float RunSpeedOffset = 1.75f;      // 0x00531b3c
#include <math.h>
#pragma intrinsic(sqrt)


#include "String24.h"   // String24 + its INLINED operator== -- the whole of ProcessMessage below
#include "LegoObjectMessages.h"   // LRMSG_* message-name globals
// ===================== sInitLegoMiniFig -- the cLegoMiniFig spawn descriptor =====================
// sInitLegoMiniFig::sInitLegoMiniFig(cLegoRacer*,int,int,int,int,const String24&)  (OG 0x0044e420,
// 0x89 = 137 bytes, 44 instructions; PS2 0x0028dc50). Evidence:
// docs/evidence/minifigs/evidence-0044e420-sinitlegominifig-sinitlego-2026-10-20-lawrence-ix.md
//
// ** SIZE CONFLICT, PC WINS ** LR2.MAP:16419 gives the PS2 body 0x164; the PC body measures 0x89 four
// independent ways (terminator `c2 18 00` = ret 0x18 at 0x0044e4a6, then 7 x 90 pad, then a 5-byte
// `e9 0b 00 00 00` JMP THUNK at the 16-aligned 0x0044e4b0 -- NOT a body -- landing on MyInitSkel at
// 0x0044e4c0). Never pass 0x164 as --og-size. The reason PC is 0xAB smaller is UNREAD (Ghidra was down
// for the evidence run); PS2 is the layout oracle, PC is the deliverable.
//
// LAYOUT (0x64, closed): the head +0x00..+0x33 **IS** an sInitCObject -- the consumer
// cLegoMiniFig::cLegoMiniFig(sInitLegoMiniFig&) at 0x0044f450 hands this SAME descriptor pointer over
// UNCHANGED as cObject(eObjType, sInitCObject *, cAtomPhysics *)'s 2nd argument at 0x0044f46b, so a
// sInitLegoMiniFig * is accepted where an sInitCObject * is required. The ten unconditional writes tile
// +0x00..+0x63 with no gaps (4+24+24+4+4+4+4+4+4+24 = 100), and LR2.MAP attests 0x64 on five objects of
// this class (fig_init 24077, InitSparky 24121, InitAlienQueen 24122, InitRocketRacer 24123,
// InitSanister 24125). DERIVATION (not a flat head member) is the [inferred] spelling whose closing
// check is this matcher; the LAYOUT claim does not depend on it.
//
// THE HEAD IS NOT A VPTR. `mov dword ptr [ebx],2` at 0x0044e451 stores the immediate 2 into
// sInitCObject::ctl -- the packed cObjectControl value include/Object.h:55 documents. cLegoMiniFig's own
// vptr is installed separately by the CONSUMER (mov dword ptr [ebx],0x531be4 at 0x0044f51c). Modelling
// this store as a vtable write produces a wrong instruction.
struct cLegoRacer;   // pointer-only 1st parameter (LR2.MAP:1237); NULL at 7 of the 8 retail call sites.

// struct sInitLegoMiniFig: DEFINED in include/Minifigs.h since 06.12.2026 (cActorFactory fills its part ids).

// THE CONSTRUCTION-ORDER TRAP. The two temporaries are built EMPTY-FIRST but the fields are STORED
// "NoName"-FIRST, so a source shape that initialises +0x04 from "" and +0x1c from "NoName" is WRONG even
// though it contains the same two literals and the same three `rep movsd`s. Which retail instruction
// proves which slot:
//   * +0x04 = "NoName"  -- `push 0x0053e178` at 0x0044e437 feeds the SECOND ctor call at 0x0044e442; its
//     returned `this` is taken by `mov esi,eax` at 0x0044e44f and the `lea edi,[ebx+4]` at 0x0044e447
//     makes 0x0044e457's `rep movsd` land on +0x04.
//   * +0x1c = ""        -- `push 0x00553888` at 0x0044e429 feeds the FIRST ctor call at 0x0044e432; that
//     `this` is parked by `mov ebp,eax` at 0x0044e440, re-fetched by `mov esi,ebp` at 0x0044e465, and
//     `lea edi,[ebx+0x1c]` at 0x0044e45d makes 0x0044e46b's `rep movsd` land on +0x1c.
// That is exactly what a DELEGATING base initialiser does here, and it is why this is written as
// `: sInitCObject(2, "NoName", "")` rather than as two member initialisers: MSVC evaluates the base
// ctor's arguments RIGHT-TO-LEFT, so the `owner` temporary ("") is built first and the `name` temporary
// ("NoName") second, while the base's own fields are then initialised in DECLARATION order
// (ctl, name, owner) -- the OG's two ctor calls, then the head store, then the two copies in that order.
// Writing them as member initialisers instead would construct IN PLACE (lea ecx,[ebx+4] / call) and put
// the literals in the wrong slots. include/Object.h:62 records the same right-to-left reasoning for the
// 3-argument sInitCObject ctor; this body is the second witness.
//
// THE TEMPORARIES ARE WRITTEN EXPLICITLY, and that is load-bearing, not style.  Writing
//   : sInitCObject(2, "NoName", "")
// and letting the const char* convert IMPLICITLY gives the same two ctor calls and the same three
// copies, but MSVC then folds the temp addresses back into `lea esi,[esp+N]` at the use sites, so EBP
// is never allocated: 41 instructions instead of 44 (it drops push ebp / mov ebp,eax / pop ebp) and
// every later esp displacement shifts by 4.  Writing String24("NoName") / String24("") keeps the
// ctor's returned this live across the second call, which is what parks it in EBP.  Measured: the
// implicit form is 68.2 percent skeleton / counts-agree=no on base, and the SAME 41 insns on sp5,
// pack, pack5 and rtm -- so it is a SOURCE-SHAPE miss, not a register-allocation floor.  The explicit
// form is 100 percent skeleton with the byte layer clean.
//
// The asymmetry that keeps the copy count honest: arg5 is copied by an inlined `rep movsd` (MSVC treats
// String24 as trivially copyable, include/String24.h) while the two LITERALS go through the ctor. Three
// copies, two ctor calls -- do not let the toolchain route a literal through a copy or an arg through a
// ctor. Frame `sub esp,0x30` is exactly the two 24-byte temporaries and nothing else.
sInitLegoMiniFig::sInitLegoMiniFig(cLegoRacer *racer, int i1, int i2, int i3, int i4, const String24 &name)
    : sInitCObject(2, String24("NoName"), String24("")),
      racer(racer), f38(i1), head(i2), face(0), torso(i3), legs(i4), f4c(name)
{
}

// cLegoSkeleton::cLegoSkeleton(sInitSkeleton&) -- DOCUMENTED FLOOR, models no reconstructed OG body.
// Its only job is to force MSVC to emit cLegoSkeleton's vtable so the `@88@` adjustor thunk
// ?UpdatePhysics@cLegoSkeleton@@WFI@AEHXZ (OG 0x00451a80, attested by LR2.MAP as
// @88@UpdatePhysics__13cLegoSkeletonFv) exists to be matched. Oracle spells the arg as a reference:
// __ct__13cLegoSkeletonFR13sInitSkeleton. Do NOT delete: without it neither vtable nor thunk is emitted.
//
// BASE CORRECTED 2026-08-13 from `cSkeleton(init)` to `cWalkerSkeleton(init)`, following the header. The
// OG ctor at 0x0044ec20 calls 0x00452460 = cWalkerSkeleton::cWalkerSkeleton(sInitSkeleton&), not
// cSkeleton's 0x004c1ee0.
// ** ADDRESS CORRECTED t1165: this said 0x00445ec0, which is cMechSkeleton::cMechSkeleton -- a
// near-identical twin that also calls cWalkerSkeleton's ctor, so the base correction is unaffected.
// The real OG body is 0x0044ec20 (0x2a bytes), which was invisible because MyRamaSkel's extent
// wrongly claimed 0x20a and swallowed it. It installs 0x00531b90/0x00531b40 and zeroes [esi+0x39c],
// the one dword cLegoSkeleton adds over cWalkerSkeleton. ** The mem-initializer HAD to change with the declaration: cWalkerSkeleton
// declares a ctor, which suppresses its implicit default one, so leaving `: cSkeleton(init)` gave
// C2512 "no appropriate default constructor" plus C2614 "cSkeleton is not a base or member".
// t1168: the +0x39c store moved OUT of the body and into the MEMBER-INITIALIZER slot. t1167
// measured the body shape as a floor -- 11 vs 11 insns, the store transposed past the two vptr
// stores -- and recorded "member inits come after vptr stores" as an explicitly UNTESTED belief.
// It is FALSE: a standalone probe (two-directional, with the body shape as the positive control)
// showed MSVC6 emitting member initializers BEFORE the vptr stores, which is exactly where retail
// puts this store. See include/Minifigs.h for the slot helper and why the offset is raw.
cLegoSkeleton::cLegoSkeleton(sInitSkeleton &init)
    : cWalkerSkeleton(init), m_minifig(0)
{
}

// cLegoMiniFig::InitialiseObject()  (OG 0x0044ec50, 0x477; PS2 0x0028de70) -- on the first call pick the parts (from
// the player record of the racer, else from the descriptor), create the body and the head and load the default
// textures; then place the figure, dress it and start its mode.
void cLegoMiniFig::InitialiseObject()
{
    cBodypartManager *bpm = gTheGameManager.m_bodypartMgr;
    int created = 0;

    if (!m_State.flag23) {
        created = 1;
        if (racer) {
            int i = racer->m_playerSlot;
            curHead = gpRaceData->m_players[i].m_character.head;
            curFace = gpRaceData->m_players[i].m_character.face;
            curTorso = gpRaceData->m_players[i].m_character.torso;
            curLegs = gpRaceData->m_players[i].m_character.legs;
        } else {
            curHead = initHead;
            curFace = initFace;
            curTorso = initTorso;
            curLegs = initLegs;
        }

        sInitSkeleton *skelInit;
        if (curFace == -1) {
            skelInit = &MyMartianSkel;
            figType = 1;
            curFace = 0;
        } else if (curFace == -2) {
            skelInit = &MyRamaSkel;
            figType = 2;
            curFace = 0;
        } else {
            skelInit = &MyInitSkel;
            figType = 0;
        }
        skelInit->name = skelName;
        skeleton = new cLegoSkeleton(*skelInit);
        skeleton->m_State.SetFlag22(1);

        sFileName headModel = *bpm->GetHeadModelName(curHead, figType);
        MyInitHeadGM.modelFile = headModel;
        head = new cGeneralMobileFadable(8, &MyInitHeadGM);
        head->m_State.SetFlag22(1);
        skeleton->SetHeadMaxViewAngle(70.0f);

        defTex[0] = -1;
        defTex[1] = -1;
        defTex[2] = -1;
        switch (figType) {
        case 1:
            defTex[0] = gpRenderer->LoadTexture("game data\\Aliens\\alien bodies\\textures\\default body.tga", 0, -1, 1, 1);
            break;
        case 2:
            defTex[0] = gpRenderer->LoadTexture("game data\\ramas\\rama bodies\\textures\\default body.tga", 0, -1, 1, 1);
            break;
        default:
            defTex[0] = gpRenderer->LoadTexture("game data\\characters\\bodies\\textures\\default grey torso.tga", 0, -1, 1, 1);
            defTex[1] = gpRenderer->LoadTexture("game data\\characters\\heads\\textures\\null face.tga", 0, -1, 1, 1);
            defTex[2] = gpRenderer->LoadTexture("game data\\characters\\bodies\\textures\\default grey legs.tga", 0, -1, 1, 1);
            break;
        }

        bpm->CacheTorso(curTorso, figType, 1);
        if (figType == 0) {
            bpm->CacheLegs(curLegs, 1);
            bpm->CacheFace(curFace, 0, 1);
        }
        SetupLegodudeFootsteps();
    }

    cObject::InitialiseObject();
    m_State.SetFlags13_20(6);
    _unk94 = 0;
    origHeadModel = 0;
    skeleton->InitialiseObject();
    if (created == 1) {
        cRenderObject *ro = skeleton->m_renderObject;
        cModel *model = ro->m_model;
        ro->SetShadowable(1, "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
        model->m_shadowInfo->SetDimensions(*model->m_boundingBox, 1.75f, 3.5f);
        InitialiseShield();
    }

    shieldTimer = 0.0f;
    ResetForcedTexture();
    ResetForcedMaterial();
    skeleton->cObject::m_State.SetFlags13_20(6);
    skeleton->m_minifig = this;
    skeleton->SetPosition(startPos);
    skeleton->SetOrientation(startOrient);
    skeleton->InitialiseWalkingValues(racer, 0);
    head->InitialiseObject();
    head->cObject::m_State.SetFlags13_20(1);

    if (figType == 0) {
        torsoTex = defTex[0];
        faceTex = defTex[1];
        legsTex = defTex[2];
        PickFace(curFace);
        PickExpression(0);
        PickTorso(curTorso, 0);
        PickLegs(curLegs);
    } else if (initFace == -1) {
        torsoTex = defTex[0];
        PickTorso(curTorso, figType);
    } else {
        torsoTex = defTex[0];
        PickTorso(curTorso, figType);
    }

    if (racer)
        skeleton->m_physGroup = racer->m_i60;
    _unk60 = 0;
    ChangeMiniFigMode(mode);
    hitPos = Vector(0.0f, 0.0f, 0.0f);
}

// cLegoMiniFig::ShutDownObject()  (OG 0x0044f0d0, 0x17c bytes; PS2 0x28e490, vtable slot 7) — tear the minifig
// down: hand the head/body swapper sub-objects (@+0x68/+0x64) their ShutDownObject (slot 7) then scalar-dtor
// (slot 0); clear the body render-obj shadow flag; run the cObject base ShutDownObject; stop footsteps/shield;
// unload the 3 (or 1) forced textures; and, if the bodypart manager is live, re-cache this minifig's face/legs/
// torso back into it (from the player-table record when a player owns it, else from the direct fields).
// HEAD/BODY are re-derived inline at every use (no local cache) so MSVC reloads *(this+0x68)/*(this+0x64)
// each time instead of promoting them into callee-saved ebx/ebp — matching the OG's per-use `mov ecx,[esi+off]`.
void cLegoMiniFig::ShutDownObject()
{
    if (origHeadModel != 0)
        head->m_renderObject->m_model = origHeadModel;
    head->ShutDownObject();
    ShutdownShield();
    skeleton->m_renderObject->SetShadowable(0, 0, 1);
    skeleton->ShutDownObject();
    cObject::ShutDownObject();
    ShutdownFootsteps();
    if (figType <= 0 || 2 < figType) {
        gpRenderer->UnloadTexture(defTex[2], 1);
        gpRenderer->UnloadTexture(defTex[1], 1);
    }
    gpRenderer->UnloadTexture(defTex[0], 1);
    cBodypartManager *bpm = (cBodypartManager *)gTheGameManager.m_bodypartMgr;   // attested class for CacheFace 0x0044e190   // OG caches the manager once (ebp) and reuses it per call
    if (bpm != 0) {
        if (racer != 0) {
            int i = racer->m_playerSlot;
            if (figType == 0) {
                bpm->CacheFace(RaceData()->m_players[i].m_character.face, 0, 0);
                bpm->CacheLegs(RaceData()->m_players[i].m_character.legs, 0);
            }
            bpm->CacheTorso(RaceData()->m_players[i].m_character.torso, figType, 0);
        } else {
            if (figType == 0) {
                bpm->CacheFace(initFace, 0, 0);
                bpm->CacheLegs(initLegs, 0);
            }
            bpm->CacheTorso(initTorso, figType, 0);
        }
    }
    delete head;
    delete skeleton;
}

// cLegoMiniFig::UpdateObject(float)  (OG 0x0044f250, 0x1dc bytes; PS2 0x0028e740) -- vtable slot 6. The figure takes its
// racer's fade, stealth and fade camera, shows the shield's forced material on head and body, then runs its mode.
int cLegoMiniFig::UpdateObject(float dt)
{
    float fade = 0.0f;
    int castShadow = 1;
    int stealth = 1;
    cCamera *fadeCamera = 0;
    if (racer) {
        if (!cEventList::m_bAnyScriptActive)
            fade = racer->GetFadeAmount();
        fadeCamera = racer->m_fadeCamera;
        stealth = racer->m_i80;
        if (racer->m_cameraMode == 1)
            castShadow = 0;
    }
    skeleton->m_renderObject->m_model->m_shadowInfo->m_enabled = castShadow;
    head->SetFadeAmount(fade);
    skeleton->SetFadeAmount(fade);

    cRenderObject *render = head->m_renderObject;
    render->m_forcedMaterial = (short)forcedMat;
    render->UpdateForcedMaterialFlag();
    head->m_renderObject->SetForcedTexture((cTextureBlend &)forcedTex);
    head->m_renderObject->m_flags |= 0x20;
    skeleton->m_renderObject->SetForcedMaterial((short)forcedMat);
    skeleton->m_renderObject->SetForcedTexture((cTextureBlend &)forcedTex);
    skeleton->m_renderObject->m_flags |= 0x20;
    UpdateShield();

    if (stealth) {
        head->m_stealth = 1;
        skeleton->m_stealth = 1;
    } else {
        head->ShowInCameraOnly(fadeCamera);
        skeleton->ShowInCameraOnly(fadeCamera);
    }

    switch (mode) {
    case 1:
        ModeDriving(dt);
        break;
    case 3:
        ModeBuilder(dt);
        break;
    case 4:
        ModeCarBuilder(dt);
        break;
    case 2:
        ModeOnFoot(dt);
        break;
    case 6:
        ModeStanding(dt);
        break;
    case 5:
    default:
        ModeNoAnimation(dt);
        break;
    }
    return 1;
}

// cLegoMiniFig::cLegoMiniFig(sInitLegoMiniFig&)  (OG 0x0044f450, 0xdc; PS2 0x0028e9f0). Hand the descriptor
// to cObject as type 10, copy the mode, racer, four part ids and skeleton name out of it, start at the
// origin with an identity orientation, and clear the forced texture/material overrides.
cLegoMiniFig::cLegoMiniFig(sInitLegoMiniFig &init)
    : cObject(10, &init, 0), mode(init.f38), racer(init.racer),
      initHead(init.head), initFace(init.face), initTorso(init.torso), initLegs(init.legs),
      skelName(init.f4c), startPos(0.0f, 0.0f, 0.0f), startOrient(Vector(0.0f, 0.0f, 0.0f), 1.0f),
      forcedTex(-1, -1, 0x0f, 3)
{
}

// cLegoMiniFig::~cLegoMiniFig()  (OG 0x0044f560, 0x0b bytes) — restore the vtable (0x00531be4) @+0 then
// tail-call (jmp) the cObject base dtor 0x004a2ed0. The body stays out of line, so the
// ??_G thunk emits a real masked-reloc CALL.
// The compiler emits the vptr store + base jmp itself, and generates ??_GcLegoMiniFig (OG 0x0044f540).
cLegoMiniFig::~cLegoMiniFig()
{
}

// cLegoMiniFig::PickHead(int index)  (OG 0x0044f570, 0x5f bytes; PS2 PickHead 0x0028eb70) -- swap the head
// MODEL for `index`: on first call remember the original head model @+0x6c; swap the current head part
// (+0xa0 -> +0xdc) via the head group's model; look up the new head model from gBodypartMgr and store it
// into the model slot ([0x68]->[0x48]->[8], the cModel * that ReplaceTexture is called on); +0xa0 = +0xdc.
void cLegoMiniFig::PickHead(int index)
{
    cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;   // OG hoists the global into edi at entry
    if (origHeadModel == 0)
        origHeadModel = ((cObject *)head)->m_renderObject->m_model;
    ((cObject *)head)->m_renderObject->m_model->ReplaceTexture(faceTex, defTex[1]);
    cModel *newModel = mgr->GetHeadModel(index);
    ((cObject *)head)->m_renderObject->m_model = newModel;
    faceTex = defTex[1];
}

// Each Pick* re-skins a model reached through the pointer chain `this-><o>->0x48->0x8`. There are TWO
// sub-objects on the minifig, confirmed from the OG `mov reg,[esi+off]` first hop of each Pick*:
// the BODY group @+0x64 (Torso @+0x98, Legs @+0x9c) and the HEAD group @+0x68 (Head/Expression @+0xa0).
// The chain ENDS in a cModel * and that pointer is the callee's `this`: the OG PickLegs 0x0044f610 is
//   mov ecx,[0x00554494]; push idx; call 0x0044d920 GetLegTextureID; mov edx,[esi+0x64]; mov edi,eax;
//   mov ecx,[esi+0x9c]; mov eax,[edx+0x48]; push edi; push ecx; mov ecx,[eax+8];
//   call 0x004a95b0; mov [esi+0x9c],edi; ret 4      (e8 74 9f 05 00 at 0x0044f637)
// and 0x004a95b0 is cModel::ReplaceTexture(int,int) per LR2.MAP -- NOT an invented cPartSwapper::SwapPart.
// (These offsets are masked by the all-immediates-masked legacy skeleton, so a wrong one passes verify_tu;
// use tools/audit_bytematch.py to catch it. A prior shared-0x64 macro had Head/Expression off-by-4.)
// (27.11.2026: the chain is now spelled through real members -- cObject::m_renderObject (+0x48) and
// cRenderObject::m_model (+0x08) -- instead of the former PART_MODEL offset macro.)

// The Pick* part setters (OG 0x0044f5d0/610/650/690). Each resolves a part from the global part
// manager and swaps it in for the current part, storing the new one.

// cLegoMiniFig::PickTorso(int category, int index)  (OG 0x0044f5d0, 0x3c bytes) — torso part @+0x98.
void cLegoMiniFig::PickTorso(int category, int index)
{
    cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;
    int part = mgr->GetTorsoTextureID(category, index);
    ((cObject *)skeleton)->m_renderObject->m_model->ReplaceTexture(torsoTex, part);
    torsoTex = part;
}

// cLegoMiniFig::PickLegs(int index)  (OG 0x0044f610, 0x37 bytes) — legs part @+0x9c.
void cLegoMiniFig::PickLegs(int index)
{
    int part = gTheGameManager.m_bodypartMgr->GetLegTextureID(index);
    ((cObject *)skeleton)->m_renderObject->m_model->ReplaceTexture(legsTex, part);
    legsTex = part;
}

// cLegoMiniFig::PickExpression(int index)  (OG 0x0044f650, 0x3e bytes) — head part @+0xa0 for the
// current head index @+0x90.
void cLegoMiniFig::PickExpression(int index)
{
    cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;
    int part = mgr->GetFaceTextureID(curFace, index);
    ((cObject *)head)->m_renderObject->m_model->ReplaceTexture(faceTex, part);
    faceTex = part;
}

// cLegoMiniFig::PickFace(int index)  (OG 0x0044f690, 0x41 bytes; PS2 PickFace 0x0028ed20) — swap the face
// texture @+0xa0, remembering the face index @+0x90. Body-correlated to the PS2 twin, which calls
// GetFaceTextureID + ReplaceTexture; Minifigs.h formerly had this SWAPPED with PickHead (0x0044f570).
void cLegoMiniFig::PickFace(int index)
{
    int part = gTheGameManager.m_bodypartMgr->GetFaceTextureID(index, 0);
    ((cObject *)head)->m_renderObject->m_model->ReplaceTexture(faceTex, part);
    faceTex = part;
    curFace = index;
}

// cLegoMiniFig::ChangeMiniFigMode(int mode)  (OG 0x0044f6e0, 0xbe bytes; PS2 ChangeMiniFigMode 0x0028ed90) --
// skeleton->SetSkeletonDisplayOff(mode == 5) (PS2 calls it by name), render-sleep the head to match, clear
// the skeleton's physics m_immobile bit (PS2: skeleton+0x60 &= ~1), then dispatch to the per-mode ModeInit*.
// Switch cases written in the OG's physical block order (Driving/OnFoot/Builder/CarBuilder/NoAnimation/Standing).
// The flag work is the inline cObjectControl::SetSleepingRender and cAtomPhysics::SetImmobile.
void cLegoMiniFig::ChangeMiniFigMode(int mode)
{
    if (mode == 5) {
        skeleton->SetSkeletonDisplayOff(1);
        head->m_State.SetSleepingRender(1);
    } else {
        skeleton->SetSkeletonDisplayOff(0);
        head->m_State.SetSleepingRender(0);
    }
    skeleton->SetImmobile(0);
    switch (mode) {
    case 1: ModeInitDriving();     break;
    case 2: ModeInitOnFoot();      break;
    case 3: ModeInitBuilder();     break;
    case 4: ModeInitCarBuilder();  break;
    case 6: ModeInitStanding();    break;   // 0x450c30 (IDLE_LOOP)
    default: ModeInitNoAnimation(); break;  // 0x450c10 (mode 5)
    }
}

// cLegoMiniFig::ForceMinifigPosition(const Vector&)  (OG 0x0044f7c0, 0x5d bytes; PS2 0x0028ef40) -- snap the
// minifig to `pos`: in seat mode (+0x58 == 1) run the seat-placement path on a local copy of pos; otherwise
// push pos straight into the skeleton root node's SetPosition (slot 8 on the node embedded @skeleton+0x58).
// Either way, re-seat the head afterwards. The Vector is copied to a stack local unconditionally (the OG
// keeps the original ref in a register for the else path).
void cLegoMiniFig::ForceMinifigPosition(const Vector &pos)
{
    Vector v = pos;
    if (mode == 1)
        DoSeatPositionThing(&v);
    else
        skeleton->SetPosition(pos);   // cMobilePhysics slot 8 on the skeleton's physics base @+0x58
    PositionFigHead();
}

// cLegoMiniFig::DoSeatPositionThing(Vector*)  (OG 0x0044f820, 0xf1 bytes; PS2 0x28efc0) -- place the
// minifig at its seat: take the seat offset for this racer out of the race-data record, rotate it by
// the racer's orientation, add the racer's position (or the caller's override), and push the result
// into the skeleton's physics sub-record.
//
// The record stride is 0x344 and the seat offset lives at +0x360 -- the same indexing the bodypart
// cache above already does (gpRaceData + i * 0x344 + 0x374).
void cLegoMiniFig::DoSeatPositionThing(Vector *pos)
{
    Quaternion q = *racer->GetOrientation();
    int i = racer->m_playerSlot;
    Vector v = gpRaceData->m_players[i].m_seat;
    v += Vector(0.0f, 0.2f, -0.1f);
    Matrix m;
    m = q;
    v *= m;
    if (pos != 0)
        v += *pos;
    else
        v += *racer->GetPosition();
    skeleton->SetPosition(v);
    skeleton->SetOrientation(q);
}

// cLegoMiniFig::PositionFigHead()  (OG 0x0044f920, 0x3f bytes; PS2 0x0028f170) -- re-seat the minifig's head:
// ask the skeleton (+0x64) for the current head position + orientation, then push them into the head node
// (@+0x68 sub-object's +0x58 node) via SetPosition (slot 8) and SetOrientation (slot 9).
void cLegoMiniFig::PositionFigHead()
{
    Vector pos;
    Quaternion orient;
    skeleton->GetHeadPosAndOrient(pos, orient);   // cSkeleton::GetHeadPosAndOrient 0x004c2b60
    head->SetPosition(pos);                       // cMobilePhysics slot 8 (head's physics base @+0x58)
    head->SetOrientation(orient);                 // cMobilePhysics slot 9
}

// cLegoMiniFig::ModeInitDriving()  (OG 0x0044f960, 0x15f bytes; PS2 ModeInitDriving__12cLegoMiniFigFv
// 0x0028f1d0) -- switch the minifig into the in-car driving pose. Set the mode flag (+0x58) and clear the
// four lean/state words, wake the skeleton's cAnimMaster (skeleton+0x1e4, its +0x84 flag), resolve the seven
// driving/crash/run animation ids by NAME and cache them on the minifig, bind DRIVE_CENTRE into slot 0 plus
// the DRIVE_RIGHT/CRASH_FRONT ids into slots 1 and 2, prime the four slots' manual blend parameters, then
// hand the skeleton the car's collision reference (+0x5c -> +0x60) and disable its own collisions.
// Body-confirmed 1:1 vs PS2 0x28f1d0 -- that twin names FindAnimationID (0x4c5560) and InitAnimIDIntoSlot
// (0x4c5640), both now declared in include/AnimMaster.h.
void cLegoMiniFig::ModeInitDriving()
{
    mode = 1;
    _unkec = 0;
    steerLean = 0.0f;
    hitLean = 0.0f;
    leanFwd = 0.0f;
    leanSide = 0.0f;

    cAnimMaster *am = skeleton->m_animMaster;
    am->m_mode = 1;

    animCrashFront = am->FindAnimationID("CRASH_FRONT", 1);
    animCrashRear  = am->FindAnimationID("CRASH_REAR", 1);
    animDriveLeft  = am->FindAnimationID("DRIVE_LEFT", 1);
    animDriveRight = am->FindAnimationID("DRIVE_RIGHT", 1);
    animRunLoop    = am->FindAnimationID("RUN_LOOP", 1);
    animRunLeft    = am->FindAnimationID("RUN_LEFTTURN_LOOP", 1);
    animRunRight   = am->FindAnimationID("RUN_RIGHTTURN_LOOP", 1);

    am->InitAnimIntoSlot("DRIVE_CENTRE", 0);
    am->InitAnimIDIntoSlot(animDriveRight, 1);
    am->InitAnimIDIntoSlot(animCrashFront, 2);
    am->SetManualParameters(0, 1.0f, 1.0f, 0.0f);
    am->SetManualParameters(1, 1.0f, 0.0f, 0.0f);
    am->SetManualParameters(2, 1.0f, 0.0f, 0.0f);
    am->SetManualParameters(3, 1.0f, 0.0f, 0.0f);

    steerAnim = 1;
    hitAnim = 1;
    // skeleton+0xf4 is the physics subobject's m_physGroup (0x58 + 0x9c); the racer side is still flat/raw.
    skeleton->m_physGroup = racer->m_i60;
    cCollisionSystem::DisableCollisions(skeleton->m_collObj);
}

// cLegoMiniFig::ModeDriving(float)  (OG 0x0044fac0, 0x393; PS2 0x0028f3a0) -- lean with the steering and rock after a
// crash: pick the animations of slots 1 and 2 by the sign of the two leans and blend them over the driving pose.
void cLegoMiniFig::ModeDriving(float dt)
{
    DoSeatPositionThing(0);
    PositionFigHead();
    MakeTheMiniFigLookSomewhereInteresting();

    cControlData control = *racer->GetControlData(0);
    float steer = (float)control.m_axis[0] * (1.0f / 127.0f);
    if (steer < 0.0f) {
        steerLean -= dt * 4.0f;
        if (steerLean < -1.0f)
            steerLean = -1.0f;
    } else if (steer > 0.0f) {
        steerLean += dt * 4.0f;
        if (steerLean > 1.0f)
            steerLean = 1.0f;
    }

    cAnimMaster *am = skeleton->m_animMaster;
    if (steerLean < 0.0f) {
        if (steerAnim != 0) {
            am->InitAnimIDIntoSlot(animDriveLeft, 1);
            steerAnim = 0;
        }
        steerLean += dt;
        if (steerLean > 0.0f) {
            steerLean = 0.0f;
            am->StopAnim(1);
            steerAnim = -1;
        }
    } else if (steerLean > 0.0f) {
        if (steerAnim != 1) {
            am->InitAnimIDIntoSlot(animDriveRight, 1);
            steerAnim = 1;
        }
        steerLean -= dt;
        if (steerLean < 0.0f) {
            steerLean = 0.0f;
            am->StopAnim(1);
            steerAnim = -1;
        }
    }

    if (leanFwd > 0.0f) {
        leanFwd -= dt;
        if (leanFwd < 0.0f)
            leanFwd = 0.0f;
        hitLean += leanSide;
        if (hitLean < -1.0f)
            hitLean = -1.0f;
        else if (hitLean > 1.0f)
            hitLean = 1.0f;
    }

    if (hitLean < 0.0f) {
        if (hitAnim != 0) {
            am->InitAnimIDIntoSlot(animCrashRear, 2);
            hitAnim = 0;
        }
        hitLean += dt * 4.0f;
        if (hitLean > 0.0f) {
            hitLean = 0.0f;
            am->StopAnim(2);
            hitAnim = -1;
        }
    } else if (hitLean > 0.0f) {
        if (hitAnim != 1) {
            am->InitAnimIDIntoSlot(animCrashFront, 2);
            hitAnim = 1;
        }
        hitLean -= dt * 4.0f;
        if (hitLean < 0.0f) {
            hitLean = 0.0f;
            am->StopAnim(2);
            hitAnim = -1;
        }
    }

    float side = steerLean;
    if (side < 0.0f)
        side = -side;
    am->SetAnimBlend(1.0f - side, 0);
    am->SetAnimBlend(side, 1);

    float hit = hitLean;
    if (hit < 0.0f)
        hit = -hit;
    if (hit > 0.0f) {
        float centreBlend = am->GetAnimBlend(0);
        float rest = 1.0f - hit;
        float sideBlend = am->GetAnimBlend(1) * rest;
        am->SetAnimBlend(rest * centreBlend, 0);
        am->SetAnimBlend(sideBlend, 1);
    }
    am->SetAnimBlend(hit, 2);
}

// shared pooled float const @0x0052f2f0 (0.0f; the car-hit z threshold — PS2 body compares against 0.0).
// Was `extern const float gFloat_52f2f0;` -- see the note in src/car/LegoCar.cpp (const mangles as @@3MB).

// cLegoMiniFig::TellMiniFigAboutCarHit(Vector*)  (OG 0x0044fe60, 0x5d; PS2 0x28f980) -- set the minifig's lean
// (+0x108 sideways, +0x10c forward) from the car-hit direction: lean right (+0.2) when the hit z (+8) is
// positive, else lean left (-0.2); the forward lean (+0x10c) is always +0.2. (PC duplicates the +0x10c store
// into each branch with an early return.)
void cLegoMiniFig::TellMiniFigAboutCarHit(Vector *hit)
{
    Vector v = *hit;
    if (v.z > 0.0f) {
        leanSide = 0.2f;
        leanFwd = 0.2f;
        return;
    }
    leanSide = -0.2f;
    leanFwd = 0.2f;
}

// cLegoMiniFig::ModeInitBuilder()  (OG 0x0044fec0, 0x1a1; PS2 ModeInitBuilder__12cLegoMiniFigFv) -- enter
// mode 3: idle anim in slot 0, figure at the origin, builder anim state reset, blink/look timers seeded
// and a random head-look target. Statement order is the PS2 twin's (PositionFigHead inlined there).
void cLegoMiniFig::ModeInitBuilder()
{
    mode = 3;
    cAnimMaster *am = skeleton->m_animMaster;
    am->m_mode = 1;
    am->InitAnimIntoSlot("IDLE_LOOP", 0);
    am->SetManualParameters(0, 1.0f, 0.0f, 0.0f);
    am->SetManualParameters(1, 1.0f, 1.0f, 0.0f);
    am->SetManualBlend(0.0f);

    skeleton->SetPosition(Vector(0.0f, 0.0f, 0.0f));
    PositionFigHead();

    _unk148 = 0;
    pendingAnim = 0;
    builderSlot = 1;
    builderFade = 100.0f;
    headLook = 0;
    SetNextBuilderAnim("IDLE_LOOP", 1.0f, 1);

    blinkState = 0;
    blinkTimer = 0.0f;
    blinkTime = 1.0f;
    lookTimer = 0.0f;
    lookTime = 1.3f;

    LookSomewhereElse();
    cCollisionSystem::DisableCollisions(skeleton->m_collObj);
}

// cLegoMiniFig::ModeBuilder(float)  (OG 0x00450070, 0x28b bytes; PS2 0x0028fc10) -- in the character builder: blend
// into the queued animation and back to the idle one, blink, and look somewhere else now and then.
void cLegoMiniFig::ModeBuilder(float dt)
{
    cAnimMaster *am = skeleton->m_animMaster;
    builderFade += dt;
    if (builderFade <= MF_ShortBlendTime) {
        float in = builderFade * MF_ShortBlend;
        float blend;
        if (builderSlot == 1)
            blend = in;
        else
            blend = 1.0f - in;
        am->SetManualBlend(blend);
    } else if (builderFade < builderFadeRate) {
        if (pendingAnim) {
            char *anim = pendingAnim;
            pendingAnim = 0;
            SetNextBuilderAnim(anim, 1.0f, 0);
        }
    } else {
        SetNextBuilderAnim("IDLE_LOOP", 1.0f, 1);
    }

    blinkTimer += dt;
    if (blinkTimer > blinkTime) {
        blinkTimer = 0.0f;
        blinkState = !blinkState;
        PickExpression(blinkState);
        if (blinkState == 1)
            blinkTime = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.5f) + 0.25f;
        else
            blinkTime = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(2.0f) + 1.0f;
    }

    lookTimer += dt;
    if (lookTimer > lookTime) {
        lookTimer = 0.0f;
        LookSomewhereElse();
        lookTime = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(1.5f) + 0.5f;
    }
    PositionFigHead();
}

// cLegoMiniFig::SetNextBuilderAnim(char*, float, int)  (OG 0x00450300, 219B; PS2 0x0028ffe0) -- queue the next
// builder animation. While the current builder anim is still fading in (+0x138 > 0.25), start `anim` in the
// free slot (+0x144) of the skeleton's cAnimMaster (skeleton+0x1e4): load it, set its manual blend to 1.0 when
// slot 1 is active else 0, reset the fade timer, seed the fade rate (+0x13c) from the clip length (elem's
// data +0x144) over `speed`, apply the manual speed, then flip the active slot. Finally, if the head look-at
// target changed, push it through cSkeleton::HeadOverride. If the anim is not yet fading (+0x138 <= 0.25),
// just remember it in the pending slot (+0x140) and return.
//
// REIMPLEMENTED (not blessed): operationally exact (the direct twin of the byte-matched
// cScriptActor::SetNextAnim, 0x47c... in src/events -- same InitAnimIntoSlot / `int blend=1.0f-bits else 0` /
// clip-length-over-speed fade seed / SetManualSpeed / slot flip), 75.2% skel (base=sp5; pack 65%). The residual
// is a global register-allocation cascade: the OG lands `blend` in a stack temp (which frees EAX so the +0x144
// toggle uses SETZ AL and +0x16c loads after it), whereas our VC6 keeps blend in a register -- a choice driven
// by the twins' differing live-value pressure (SetNextAnim spills a String24 + two floats), not by the body,
// which matches instruction-for-instruction modulo register names. 0x00531b24 is MF_ShortBlendTime.
void cLegoMiniFig::SetNextBuilderAnim(char *anim, float speed, int head)
{
    if (builderFade <= MF_ShortBlendTime) {
        pendingAnim = anim;
        return;
    }
    cAnimMaster *am = this->skeleton->m_animMaster;
    am->InitAnimIntoSlot(anim, builderSlot);
    float blend = 1.0f;
    if (builderSlot != 1)
        blend = 0.0f;
    am->SetManualBlend(blend);
    builderFade = 0.0f;
    cAnimPlayer *elem = am->Elem(builderSlot);
    builderFadeRate =
        elem->m_entry->length / speed - MF_ShortBlendTime;
    am->SetManualSpeed(builderSlot, speed);
    builderSlot = (builderSlot == 0);
    if (head != headLook) {
        this->skeleton->HeadOverride(head);
        headLook = head;
    }
}

// cLegoMiniFig::ModeInitCarBuilder()  (OG 0x004503e0, 0xbf bytes; PS2 ModeInitCarBuilder__12cLegoMiniFigFv
// 0x002900f0) -- put the minifig into the car-builder pose: mode 6 -> 4 (+0x58), wake the cAnimMaster
// (skeleton+0x1e4, flag +0x84), bind DRIVE_CENTRE into slot 0 and prime all four slots' manual parameters
// exactly as ModeInitDriving does, park the skeleton's placement node at the origin, re-seat the head, and
// disable collisions. Body-confirmed vs PS2 0x2900f0 -- the twin INLINES PositionFigHead (defined above;
// PS2 0x28f170) where the PC build calls it, which is what accounts for the size difference.
void cLegoMiniFig::ModeInitCarBuilder()
{
    mode = 4;
    cAnimMaster *am = skeleton->m_animMaster;
    am->m_mode = 1;

    am->InitAnimIntoSlot("DRIVE_CENTRE", 0);
    am->SetManualParameters(0, 1.0f, 1.0f, 0.0f);
    am->SetManualParameters(1, 1.0f, 0.0f, 0.0f);
    am->SetManualParameters(2, 1.0f, 0.0f, 0.0f);
    am->SetManualParameters(3, 1.0f, 0.0f, 0.0f);

    // The OG zero-fills this Vector with three `mov [esp+N],0` IMMEDIATES, not from a hoisted zero
    // register — so the documented const-0 hoisting floor does not apply and the plain ctor is correct.
    Vector origin(0.0f, 0.0f, 0.0f);
    skeleton->SetPosition(origin);   // cMobilePhysics slot 8 (physics base @+0x58)
    PositionFigHead();
    cCollisionSystem::DisableCollisions(skeleton->m_collObj);
}

// Turn the head to another point near the front. Name [inferred, inlining evidence only].
inline void cLegoMiniFig::LookSomewhereElse()
{
    Vector target(cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.5f) - 0.25f,
                  cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.3f) - 0.25f, 1.0f);
    skeleton->SetHeadTarget(target);
}

// cLegoMiniFig::ModeCarBuilder(float)  (OG 0x004504a0, 0x5b; PS2 ModeCarBuilder__12cLegoMiniFigFf) -- the
// mode-4 tick: sit the figure at the car builder's driver seat, nudged up 0.16 and back 0.1, then re-seat
// the head (PS2 inlines PositionFigHead; the PC calls it).
void cLegoMiniFig::ModeCarBuilder(float dt)
{
    Vector pos;
    gTheGameManager.m_secondaryMgr->m_carBuilder->GetDriverPos(pos);
    pos += Vector(0.0f, 0.16f, -0.1f);
    skeleton->SetPosition(pos);
    PositionFigHead();
}

// cLegoMiniFig::ModeInitOnFoot()  (OG 0x00450500, 0x214; PS2 0x00290300) -- thrown out of the car: stand on the car's
// roof, face the way the car does, and take off straight up at rest otherwise.
void cLegoMiniFig::ModeInitOnFoot()
{
    mode = 2;
    cAnimMaster *am = skeleton->m_animMaster;
    am->m_mode = 1;
    am->InitAnimIntoSlot("IDLE_LOOP", 0);
    am->InitAnimIntoSlot("INAIR_LOOP", 1);
    am->SetManualParameters(0, 1.0f, 1.0f, 0.0f);
    am->SetManualParameters(1, 1.0f, 0.0f, 0.0f);
    am->SetManualBlend(0.0f);

    footState = 1;
    footBlend = 0.0f;
    runLean = 0.0f;

    Vector pos = *racer->GetPosition();
    pos.y += 1.0f;
    skeleton->SetPosition(pos);

    Quaternion orient = *racer->GetOrientation();
    Matrix rotation;
    rotation = orient;
    Vector forward;
    rotation.GetColumn(2, forward);
    forward.y = 0.0f;
    if (forward.x == 0.0f && forward.z == 0.0f)
        forward.z = 1.0f;
    forward.Normalise();
    skeleton->m_forwardDir = forward;

    skeleton->m_skelFlags |= 0x60000;
    Vector lift(0.0f, 20000.0f, 0.0f);
    skeleton->SetExternalForce(lift);
    skeleton->GetVel() = Vector(0.0f, 0.0f, 0.0f);
    skeleton->SetMomentum(Vector(0.0f, 0.0f, 0.0f));
    cCollisionSystem::EnableCollisions(skeleton->m_collObj);
}

// cLegoMiniFig::ModeOnFoot(float)  (OG 0x00450720, 0x4ee bytes; PS2 0x00290540) -- the driver runs after losing the car:
// steer and lean with the controls, run faster and trail flames with rage, blend the run animations and move the skeleton.
void cLegoMiniFig::ModeOnFoot(float dt)
{
    float turn = 0.0f;
    cControlData control = *racer->GetControlData(0);
    cAnimMaster *am = skeleton->m_animMaster;
    switch (footState) {
    default:
        if (skeleton->_unk2a8 & 4) {
            footState = 2;
            runBlend = 0.0f;
            footBlend = 0.0f;
            runSpeed = m_FigRunSpeedDefault;
        }
        break;

    case 3: {
        if (control.m_driving.accelerate) {
            runBlend += 0.05f;
            if (runBlend > 1.0f)
                runBlend = 1.0f;
        } else {
            runBlend -= 0.03f;
            if (runBlend < 0.0f)
                runBlend = 0.0f;
        }

        float steer = (float)control.m_axis[0] * (1.0f / 127.0f);
        float step = dt * 3.0f;
        if (steer > 0.1f) {
            turn = 100.0f;
            runLean -= step;
            if (runLean < -1.0f)
                runLean = -1.0f;
        } else if (steer < -0.1f) {
            turn = -100.0f;
            runLean += step;
            if (runLean > 1.0f)
                runLean = 1.0f;
        } else if (runLean < 0.0f) {
            runLean += step;
            if (runLean > 0.0f)
                runLean = 0.0f;
        } else if (runLean > 0.0f) {
            runLean -= step;
            if (runLean < 0.0f)
                runLean = 0.0f;
        }

        float left = runBlend * runLean;
        float right = -left;
        if (left < 0.0f)
            left = 0.0f;
        if (right < 0.0f)
            right = 0.0f;
        am->SetAnimBlend(left, 2);
        am->SetAnimBlend(right, 3);
        am->SetManualBlend(1.0f - runBlend);
        if (turn != 0.0f)
            skeleton->SteerWalkerSkeletonByAngle(turn);

        float rage = racer->m_rageStrength;
        if (rage != 0.0f) {
            runSpeed += dt * 2.0f;
            if (rage == 0.25f) {
                if (runSpeed > m_FigRunSpeedHigh)
                    runSpeed = m_FigRunSpeedHigh;
            } else {
                if (runSpeed > m_FigRunSpeedHighest)
                    runSpeed = m_FigRunSpeedHighest;
            }
            Matrix matrix;
            matrix = skeleton->m_renderObject->m_orientation;
            Vector up(matrix.m[1], matrix.m[4], matrix.m[7]);
            if (up.y > 0.25f) {
                Vector pos = hitPos;
                pos.y += 0.2f;
                gTheGameManager.m_effectsMgr->flameTrails->DropTrail(pos, up, m_physics, 1);
            }
        } else {
            runSpeed -= dt * 5.0f;
            if (runSpeed < m_FigRunSpeedDefault)
                runSpeed = m_FigRunSpeedDefault;
        }
        am->SetManualSpeed(1, runSpeed);
        am->SetManualSpeed(2, runSpeed);
        am->SetManualSpeed(3, runSpeed);
        skeleton->MoveWalkerSkeleton((RunSpeedOffset + m_FigRunSpeedDefault) / (RunSpeedOffset + runSpeed) * 5.0f, 1);
        if (runBlend > 0.05f)
            skeleton->ProcessFootsteps(1);
        break;
    }

    case 2:
        footBlend += dt * 3.0f;
        am->SetManualBlend(footBlend);
        if (footBlend > 1.0f) {
            am->InitAnimIDIntoSlot(animRunLoop, 1);
            am->InitAnimIDIntoSlot(animRunLeft, 2);
            am->InitAnimIDIntoSlot(animRunRight, 3);
            am->SetManualParameters(1, m_FigRunSpeedDefault, 0.0f, 0.0f);
            am->SetManualParameters(2, m_FigRunSpeedDefault, 0.0f, 0.0f);
            am->SetManualParameters(3, m_FigRunSpeedDefault, 0.0f, 0.0f);
            am->SetManualBlend(1.0f);
            footState = 3;
            footBlend = 0.0f;
            skeleton->SetPhysicsGroup(racer->m_i60 + 1);
        }
        break;
    }
    PositionFigHead();
    MakeTheMiniFigLookSomewhereInteresting();
}

// cLegoMiniFig::ModeInitNoAnimation()  (OG 0x00450c10, 0x15 bytes; PS2 0x00290bb0) -- the trivial mode-5 init:
// set the mode field @+0x58 to 5 and disable the minifig's collision object (this->[0x64]->[0x60]).
void cLegoMiniFig::ModeInitNoAnimation()
{
    mode = 5;
    cCollisionSystem::DisableCollisions(skeleton->m_collObj);
}

// PS2 0x00290bd0. Empty on PS2 and PC.
void cLegoMiniFig::ModeNoAnimation(float dt)
{
}

// 0x00452a40 on the SKELETON is cWalkerSkeleton::SetForwardDirFromQuat (include/WalkerSkeleton.h; was a
// TU-local `cMiniFigSkelOrient::SetOrientation` view until 27.11.2026).

// cLegoMiniFig::ModeInitStanding()  (OG 0x00450c30, 0xe0 bytes, bare `ret` at 0x00450d0c then THREE `90`;
// PS2 ModeInitStanding 0x00290be0) -- the idle-standing mode init: mode 6 (+0x58), wake the cAnimMaster
// (skeleton+0x1e4, flag +0x84), bind "IDLE_LOOP" into slots 0/1/2, prime two slots' manual parameters and
// the manual blend, RE-ENABLE collisions (the mirror of ModeInitNoAnimation, which disables them), then
// fix up two flag words and re-seat the skeleton's orientation from the minifig's quaternion @+0xc8.
//
// **"IDLE_LOOP" IS READ FROM THE BYTES AT 0x0054233c, not taken from the header comment that predicted it.**
//
// The two flag fix-ups are the two documented flag idioms, side by side:
//   - node@skeleton+0x58, +0xc: **SET BIT 0 TO A BOOL, UNGUARDED** -- `x ^ ((x ^ b) & 1)`, which is what
//     MSVC emits for a plain `(x & ~1) | (b & 1)`. Note this is the UNGUARDED form, NOT BonusVortex's
//     compare-first variant.
//   - skeleton+8, bit 1: the **32e/32q REDUNDANT RE-TEST** -- test, and only OR the bit in if it is clear.
void cLegoMiniFig::ModeInitStanding()
{
    mode = 6;
    cAnimMaster *am = skeleton->m_animMaster;
    am->m_mode = 1;

    am->InitAnimIntoSlot("IDLE_LOOP", 0);
    am->InitAnimIntoSlot("IDLE_LOOP", 1);
    am->InitAnimIntoSlot("IDLE_LOOP", 2);
    am->SetManualParameters(0, 1.0f, 0.0f, 0.0f);
    am->SetManualParameters(1, 1.0f, 1.0f, 0.0f);
    am->SetManualBlend(1.0f);

    cCollisionSystem::EnableCollisions(skeleton->m_collObj);

    cMobilePhysics *node = skeleton->MobilePhysics();   // the physics subobject @skeleton+0x58
    unsigned int on = 1;
    if (node->IsMobile(0) == 0)
        on = 0;
    int *nf = &node->flags;
    *nf = (*nf & ~1) | (on & 1);

    skeleton->m_State.SetFlag1(1);

    skeleton->SetForwardDirFromQuat(startOrient);   // cWalkerSkeleton 0x00452a40
}

// cLegoMiniFig::ModeStanding(float)  (OG 0x00450d10, 0x4d; PS2 0xb8) -- the mode-6 (IDLE_LOOP) per-frame
// tick: re-seat the head, then, ONLY while the game is in state 6 with no jump-point transition pending and
// the minifig un-parented, keep the walker skeleton ticking at full rate.
//
// NAME PINNED BY A FOUR-DEEP ONE-TO-ONE ORACLE BRACKET. LR2.MAP's Minifigs.cpp runs ModeInitStanding /
// ModeStanding(float) / MakeTheMiniFigLookSomewhereInteresting / SpecialCameraControl, and the PC addresses
// run ModeInitStanding's / THIS / MakeTheMiniFig...'s / (SpecialCameraControl) in exactly that order (addresses
// not spelled here: demote_asm_raw maps by any OG address in this block) -- the other three are already
// rowed with those names. `ret 4` matches the single float parameter, and the first call is
// cLegoMiniFig::PositionFigHead (defined above, banked) on `this`, which is what an idle tick does.
//
// **THE `dt` PARAMETER IS ACCEPTED AND NEVER READ.** The OG's `ret 4` reserves the argument slot but no
// instruction touches [esp+4]; the skeleton call passes a literal 1.0f, not dt. Do not "use" it.
//
// SIZE 0x4d RE-DERIVED: `c2 04 00` at 0x00450d5a, then three 0x90 up to
// MakeTheMiniFigLookSomewhereInteresting at 0x00450d60.
//
// 0x005544b4 IS gTheGameManager.m_bonusGameMgr (0x005543f8 + 0xbc): PS2 ModeStanding reads
// gTheGameManager+0xbc -> +0xf8 at the same offsets. +0xf8 = cBonusGameManager::statePhase (1 or 2 allow the tick).
void cLegoMiniFig::ModeStanding(float dt)
{
    PositionFigHead();

    if (gTheGameManager.m_gameMode != 6)
        return;
    // BOTH globals are read up front, before any of the three remaining tests: the OG loads gpRaceData and
    // the bonus-game manager back-to-back and only then starts branching. Reading `mode` at its point of use
    // instead sinks the load past two branches and costs the match.
    int pending = gpRaceData->m_world;
    int mode = gTheGameManager.m_bonusGameMgr->statePhase;

    if (pending != 0)
        return;
    if (racer != 0)
        return;
    if (mode != 1 && mode != 2)
        return;

    skeleton->MoveWalkerSkeleton(1.0f, 1);
}

// cLegoMiniFig::MakeTheMiniFigLookSomewhereInteresting()  (OG 0x00450d60, 0xd9 bytes; PS2 0x290e10) — point the
// minifig's head at a mode-dependent target: in foyer mode (3) at the foyer manager's target position; in race
// mode (4) at the position of the race object selected by the racer's look index. Both set the head-look vector
// (@skeleton+0x19c/+0x1a0/+0x1a4) plus the look weight (@+0x1cc = 1.0f) and enable the head override.
void cLegoMiniFig::MakeTheMiniFigLookSomewhereInteresting()
{
    skeleton->HeadOverride(0);
    if (gTheGameManager.m_gameMode == 3) {
        Vector v;
        if (gTheGameManager.m_foyerMgr->GetTargetPos(v)) {
            cSkeleton *sk = skeleton;
            sk->m_headTarget = v;
            sk->m_headBlend = 1.0f;
            skeleton->HeadOverride(1);
        }
    } else if (gTheGameManager.m_gameMode == 4) {
        cCheckPointObjectInfo *info = racer->m_checkPointInfo;
        if (info != 0) {
            int id = info->m_nextCheckPoint;
            if (id == 0)
                id = gTheGameManager.m_raceMgr->m_checkPoints->m_lapCheckPoint;
            Vector target = gTheGameManager.m_raceMgr->m_checkPoints->m_checkPoints[id - 1]->m_polygon.centre;
            skeleton->HeadOverride(1);
            cSkeleton *sk = skeleton;
            sk->m_headTarget = target;
            sk->m_headBlend = 1.0f;
        }
    }
}

// cLegoMiniFig::SpecialCameraControl(cCamera*, int&)  (OG 0x00450e40, 0x24 bytes; PS2 0x00290F40, 0x30)
// -- vtable slot 17. Hand the camera request straight to the racer at +0x5c with the two fixed tuning
// constants, and report that it was handled (return 1). Discovered by the vtable walk (slot 17, no row);
// see include/Minifigs.h for the four-strand attestation of the name.
int cLegoMiniFig::SpecialCameraControl(cCamera *cam, int &mode)
{
    racer->ProcessNormalRacerCamera(cam, mode, 6.0f, 1.0f);
    return 1;
}

// cLegoMiniFig::SetupLegodudeFootsteps()  (OG 0x00450e70, 0x37d; PS2 0x00290f70) -- load the two footstep sounds and
// lay out the two steps of the run. Same shape as cLegoBergRacer::SetupFootsteps; descriptors Step1 and Step2 (PS2 names).
void cLegoMiniFig::SetupLegodudeFootsteps()
{
    sWalkerFootsteps *fs = &skeleton->m_footsteps;
    fs->enabled = 1;

    cSoundInterface *sfx = cSoundInterface::GetSoundSystem(1);

    String24 &name = skeleton->m_objName;
    static sInitSoundEffect Step1("MFStep1", "game data\\sounds\\footstep\\grass04.vag", name, 1);
    static sInitSoundEffect Step2("MFStep2", "game data\\sounds\\footstep\\grass05.vag", name, 1);

    sfx->SfxAddSound(&Step1, skeleton, 0);
    sfx->SfxAddSound(&Step2, skeleton, 0);

    fs->sounds[0] = sfx->SfxGetSound(skeleton, &String24("MFStep1"));
    fs->sounds[1] = sfx->SfxGetSound(skeleton, &String24("MFStep2"));

    fs->sounds[0]->SetVol(0.5f, 0.5f);
    fs->sounds[0]->SetPitch(1.0f);
    fs->sounds[0]->SetFlags(0x80);
    fs->sounds[0]->StopSound();
    fs->sounds[1]->SetVol(0.5f, 0.5f);
    fs->sounds[1]->SetPitch(1.0f);
    fs->sounds[1]->SetFlags(0x80);
    fs->sounds[1]->StopSound();

    fs->m_08 = 2;
    fs->m_stepCount = 2;
    fs->m_steps[0].trigger = 6.0f;
    fs->m_steps[0].m_4 = 0.0f;
    fs->m_steps[0].surface = 0;
    fs->m_steps[1].trigger = 16.0f;
    fs->m_steps[1].m_4 = 0.0f;
    fs->m_steps[1].surface = 1;
}

// cLegoMiniFig::ShutdownFootsteps()  (OG 0x00451210, 0x32 bytes) — stop the two footstep sound handles held
// on the skeleton (@+0x64) at +0x310 and +0x30c, via the sound system.
void cLegoMiniFig::ShutdownFootsteps()
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    sWalkerFootsteps *fs = &skeleton->m_footsteps;        // footstep block on the skeleton (+0x304)
    ss->SfxRemoveSound((cSoundEffect *)fs->sounds[1]);                         // +0x310
    ss->SfxRemoveSound((cSoundEffect *)fs->sounds[0]);                         // +0x30c
}

// cLegoMiniFig::SetForcedTexture(const int*)  (OG 0x00451250, 0x18 bytes) and SetForcedMaterial(int)
// (OG 0x00451270, 0x0d bytes) -- the setter counterparts of the Reset* pair below, writing the exact
// fields those clear (+0x180 and +0x188).
//
// NAMES INFERRED, NOT ORACLE-ATTESTED: the PS2 map has nothing between ShutdownFootsteps (0x2914b0) and
// ResetForcedTexture (0x291520), so PS2 inlines both and only MSVC emitted them out-of-line. The ROLE is
// certain from the offsets and the sibling pair; the spelling is ours. Found in the 62-byte hole between
// ShutdownFootsteps and ResetForcedTexture (14 bytes of padding, then 0x00451250, then 9 more, then
// 0x00451270, then 3 more).
void cLegoMiniFig::SetForcedTexture(const int *pair)
{
    forcedTex.mode = pair[0];
    forcedTex.word1 = pair[1];
}

void cLegoMiniFig::SetForcedMaterial(int mat)
{
    forcedMat = mat;
}

// cLegoMiniFig::ResetForcedTexture()  (OG 0x00451280, 0x0b bytes) — clear the forced-texture id @+0x180.
void cLegoMiniFig::ResetForcedTexture()
{
    forcedTex.mode = -1;
}

// cLegoMiniFig::ResetForcedMaterial()  (OG 0x00451290, 0x0b bytes) — clear the forced-material id @+0x188.
void cLegoMiniFig::ResetForcedMaterial()
{
    forcedMat = -1;
}

// cLegoMiniFig::InitialiseShield()  (OG 0x004512a0, 0x14b bytes) -- build the shield material and
// texture, clear the shield timers, and register BOTH render objects with the game manager's shield
// animator at rate 0. The trio's other two members (ShutdownShield 0x004513f0, UpdateShield 0x00451440)
// are byte-DONE and corroborate every field offset used here.
//
// SIZE 0x14b re-derived from the bytes: bare `c3` (zero args) at 0x004513ea, 5 `90` to ShutdownShield.
// Frame `sub esp,0x68; push ebx; push esi` => esp = E-0x70, and `props` sits at [esp+0x18] = E-0x58.
// `xor ebx,ebx` at the top; ebx stays 0 for the whole body (every zero store and both 0.0f args).
//
// The colours are set in the PS2 order (first, light, second, third); same block as cBonusPickupRenderer::Initialise.
void cLegoMiniFig::InitialiseShield()
{
    cMaterialProps props;
    props.props.m_colour0     = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_lightColour = sColour(1.0f, 1.0f, 1.0f, 1.0f);
    props.props.m_colour10    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_colour20    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_unknown40   = 0.0f;
    props.props.m_unknown44   = 0.5f;
    props.props.m_blendMode   = 1;
    props.SetAnimName("SHIELD");

    shieldMat = gpRenderer->LoadMaterial(&props, 1);
    shieldTex = gpRenderer->LoadTexture("game data\\common\\textures\\shield\\shield.tga", 1, -1, 1, 1);
    shieldTimer = 0;
    shieldDuration = 0;

    gTheGameManager.AddToShieldAnimator(((cObject *)head)->m_renderObject, 0.0f);
    gTheGameManager.AddToShieldAnimator(((cObject *)skeleton)->m_renderObject, 0.0f);
}

// cLegoMiniFig::ShutdownShield()  (OG 0x004513f0, 0x4d bytes) — remove the two shield render-objects (reached
// via skeleton@+0x64 and object@+0x68, each at +0x48) from the game manager's shield animator, then free the
// shield texture (@+0x178) and material (@+0x17c).
void cLegoMiniFig::ShutdownShield()
{
    cGameManager *gm = &gTheGameManager;
    gm->RemoveFromShieldAnimator(((cObject *)skeleton)->m_renderObject);
    gm->RemoveFromShieldAnimator(((cObject *)head)->m_renderObject);
    gpRenderer->UnloadTexture(shieldTex, 1);
    gpRenderer->UnloadMaterial(shieldMat);
}

// **"A SCRIPTED EVENT LIST IS ACTIVE."** (PS2 reads it gp-relative, so it carries no PS2 name.)
//
// SCOPE CORRECTED 2026-08-13. This comment used to read "the global that suppresses shield updates",
// which is what the one reader in THIS file does with it -- but that is far too narrow. It has EIGHT
// readers and gates at least four unrelated behaviours: cLegoMiniFig::UpdateShield below,
// cBonusAIObject's retargeting (whose own comment already says "while updates are enabled (== 0)"),
// cLegoSkeleton::CollisionEffectCallBack 0x00451640, and cScriptTrigger::UpdateObject 0x0047eab0;
// the remaining reads are at 0x0040b5a3, 0x0044f26b, 0x00451540, 0x004557a0 and 0x004569aa.
//
// THE WRITERS SETTLE WHAT IT MEANS, WHICH THE READERS COULD NOT. `references_to` reports exactly TWO
// WRITE sites and they are mirror images, both inside Scripted Event List.cpp:
//   cEventList::Activate(cLegoRacer*, int)  0x0047fa00 -- `mov [g],1`,   then CLEARS bit 0x4 of [esi+8]
//   cEventList::DeActivate()                0x0047fb70 -- `mov [g],edi`, then SETS   that same bit
// An enter/leave pair, not a mode value. So every reader is coherent: shield visuals, AI retargeting,
// script triggers and skeleton collision effects are all suppressed while a scripted event runs.
//
// NOT ASSERTED: that DeActivate writes ZERO. `edi`'s value at that store was never read out of the
// bytes -- only that the two writes mirror each other.
// cLegoMiniFig::UpdateShield()  (OG 0x00451440, 0xf8; PS2 UpdateShield__12cLegoMiniFigFv 0x2916e0) --
// body-confirmed. The minifig twin of cLegoRacer::UpdateShield (0x0044aec0): same 0.2s ramp-down /
// 2.0s ramp-up curve, but it drives TWO render objects (skeleton @+0x64 and object @+0x68, each +0x48)
// and bleeds the timer by Physics30FPSRatio * (1/30) rather than by a raw tick. Written with the twin's
// EARLY RETURNS; the OG's single shared Reset tail is MSVC merging the two exit paths.
void cLegoMiniFig::UpdateShield()
{
    if (shieldTimer <= 0.0f)
        return;
    if (cEventList::m_bAnyScriptActive == 1) {
        ResetForcedTexture();
        ResetForcedMaterial();
        return;
    }
    float v;
    if (shieldDuration - 0.2f < shieldTimer) {
        v = 1.0f - (shieldDuration - shieldTimer) * 5.0f;
    } else {
        float span = shieldDuration - 2.0f;
        if (span < shieldTimer)
            v = 0.0f;
        else
            v = (span - shieldTimer) / span;
    }
    cGameManager *gm = &gTheGameManager;
    gm->SetShieldAnimator(((cObject *)head)->m_renderObject, v);
    gm->SetShieldAnimator(((cObject *)skeleton)->m_renderObject, v);
    float t = shieldTimer - (1.0f / 30.0f) * cAtomPhysics::Physics30FPSRatio;
    shieldTimer = t;
    if (t < 0.0f) {
        shieldTimer = 0.0f;
        ResetForcedTexture();
        ResetForcedMaterial();
    }
}

// cLegoMiniFig::TriggerShield(float)  (OG 0x00451540, 0x7b, `ret 4`) -- start the shield for `duration`
// seconds. Refuses while a scripted event is running, and refuses to retrigger while the previous shield
// is still counting down (+0x170 > 0). Otherwise it forces the shield texture and material onto the
// minifig, runs one UpdateShield immediately, and arms both timers.
//
// NAME from LR2.MAP's `.mwcats` section (`mwcats_TriggerShield__12cLegoMiniFigFf`) -- the ADDRESSED oracle
// has nothing between UpdateShield and cLegoSkeleton::CollisionEffectCallBack, which is why this function
// had no row until the 0x108 hole at 0x00451538 was read. The class is proven by the direct call to
// cLegoMiniFig::UpdateShield below, not inferred. cLegoRacer::TriggerShield(float) is the separate
// racer-side twin at 0x0044afb0.
void cLegoMiniFig::TriggerShield(float duration)
{
    if (cEventList::m_bAnyScriptActive == 1)
        return;
    if (shieldTimer > 0.0f)
        return;

    // The address is taken, so this really is the whole 8-byte frame the OG's `sub esp,8` allocates.
    sForcedTexturePair pair;
    pair.mode = 1;
    pair.texture = (short)shieldTex;   // read as a WORD from +0x178
    pair.pad6 = 0;
    pair.pad7 = 0;
    SetForcedTexture(&pair.mode);
    SetForcedMaterial(shieldMat);
    UpdateShield();

    shieldTimer = duration;
    shieldDuration = duration;
}

// Both round-tripped from the image (19y); named here rather than spelled as literals so the addresses
// stay attached to the values.

// ---------------------------------------------------------------------------------------------------
// File-scope global at 0x0056f638 -- PS2-ATTESTED name gLegoCollisionEffects (Minifigs.cpp .bss 0x004280b0, 0x5c B;
// __sinit_Minifigs.cpp builds the cAtomPhysics inside it with the inline default ctor and registers ~cLegoCollisionEffects).
// 0x00531c3c is cAtomPhysics's own vtable. MSVC emits the whole dynamic-init cluster from this one line
// (obj labels as VC6 numbers them in this TU):
//   _$E17 (OG 0x004515c0, 0xa)   init thunk: call _$E14, jmp _$E16
//   _$E14 (OG 0x004515d0, 0x25)  inline cAtomPhysics() expanded on the global (absolute addressing, bare ret)
//   ??_GcAtomPhysics@@UAEPAXI@Z (OG 0x00451600, 0x20)  scalar deleting dtor COMDAT (vtable slot 18)
//   _$E16 (OG 0x00451620, 0xc)   atexit(_$E15)
//   _$E15 (OG 0x00451630, 0xb)   inline ~cAtomPhysics() on the global (vptr re-stamp only)
// Replaces the hand-written sStatic56f638 view (vptr stores = raw) of 19z..29k.
cLegoCollisionEffects gLegoCollisionEffects;   // 0x0056f638
cLegoCollisionEffects *gpLegoCollisionEffects = &gLegoCollisionEffects;   // 0x005430f8

// ---------------------------------------------------------------------------------------------------
// cLegoSkeleton::CollisionEffectCallBack and the three helpers it shares with cLegoWheel/cLegoCarBrick.
//
// 0x004403a0 / 0x004403d0 / 0x004403f0 are called by EXACTLY the three CollisionEffectCallBacks and
// nothing else (references_to, 19w): the PC outlines them, the PS2 inlined them into all three copies.

// (sSkelContactParty / sSkelEffectParams were views of cAtomPhysics and sPhysicalSurfaceProps; replaced
// 30.11.2026 by the real types -- MobilePhysics.h.)

// cLegoSkeleton::CollisionEffectCallBack(cCollisionInfo *)  (OG 0x00451640, 0x1b8, `ret 4`;
// PS2 CollisionEffectCallBack__13cLegoSkeletonFP14cCollisionInfo 0x291830, 1300 bytes)
//
// Spawn the skeleton's collision effect, then two follow-ups. Suppressed entirely while a scripted event
// is running. `ecx`/`edi` in the OG are always "my party" and "the other party" respectively -- the swap
// below is exact rather than defensive, because if bodyB is not mine then bodyA is.
//
// The 0.26/0.38/0.34 PC-vs-PS2 size ratios across this family have ONE cause: the three shared helpers
// above, which the PS2 inlined into every copy.
void cLegoSkeleton::CollisionEffectCallBack(cCollisionInfo *info)
{
    if (cEventList::m_bAnyScriptActive)
        return;


    // Override of cMobilePhysics slot 4: `this` is the +0x58 subobject, `[ebx-4]` is m_physics.
    cAtomPhysics *mine = info->bodyA;
    cAtomPhysics *other = info->bodyB;
    sPhysicalSurfaceProps p;     // inline ctor seeds {1.0f, 0, 0, colour 0, id 0, bits 0/1/0}
    if (other == m_physics) {
        mine = info->bodyB;
        other = info->bodyA;
    }

    Vector a = info->hitPoint;
    a += *mine->GetPosition();
    other->GetSurfacePropsAtPos(p, a, 1.0f);

    const Vector *rel = &info->impulse;
    gpLegoCollisionEffects->MakeCollisionDust(a, rel->GetLength(), p.m_colour, p.m_magnitude);

    // m_minifig is RE-READ at each use, not cached in a local: the OG loads `[ebx+0x344]` three separate
    // times (the guard, the TriggerShield call, and the tail store).
    if (!m_minifig)
        return;

    if (other->IsMobile(0)) {
        float d = rel->z * info->normal.z + rel->y * info->normal.y + rel->x * info->normal.x;
        if (d < -10.0f)
            m_minifig->TriggerShield(5.0f);
    }

    if (!(info->hitPoint.y < -0.4f))
        return;

    Vector hit = *info->bodyA->GetPosition();
    hit += info->hitPoint;
    m_minifig->hitPos = hit;
}

// cLegoSkeleton::SetFeedback(float)  (OG 0x00451800, 0xd0 bytes, NO padding -- 0x004518d0 is
// UpdatePhysics above). `mov edi,ecx` = __thiscall; BOTH exits are `ret 4`. Defined on the view rather
// than on cLegoSkeleton because the view is already what the call site casts to, and Minifigs.h stays
// untouched. The class is still cLegoSkeleton: this reads `[edi+0x39c]`, the same own-dword.
//
// **THE FLOAT PARAMETER IS DEAD.** With `push esi` / `push edi` and no `sub esp`, argument 1 sits at
// [esp+0xc] and NOTHING in the 0xd0 bytes reads it. The floats that appear are pushed LITERALS (0.5f
// twice, 100.0f once). It must still be declared or `ret 4` will not match.
//
// **EIGHT GUARDS ALL REACH 0x004518cb** (`pop edi/pop esi/ret 4`) -- computed, not assumed -- so this is
// a nested-if chain, not early returns. The float compare is the only two-way branch, and its arms each
// end in their own `ret 4` (tail duplication, still a plain if/else): `fld [esi+0x194]` /
// `fcomp [g_zero52f2f0]` / `fnstsw` / `test ah,0x41` / `jz`, i.e. the GREATER path jumps.
//
// The OG RE-READS `[edi+0x39c]->[0x5c]` after the three vcalls rather than reusing the earlier load, so
// that is spelled as a fresh read here.
//
// Push order gives the argument order: `push 0.5f` then `push 100.0f` means 100.0f is arg1.
//
// [NO NAME IS CLAIMED for this function or any callee; the vtable slots below are BYTE OFFSETS only.]
void cLegoSkeleton::SetFeedback(float speed)
{
    cLegoMiniFig *a = m_minifig;
    if (a != 0) {
        cLegoRacer *b = a->racer;
        if (b != 0 && b->m_racerControl == 1) {
            cController *it = g_controlInterface->GetController((void *)b, 0, 0, 1);
            if (it != 0) {
                cInputDevice *dev = (cInputDevice *)it->GetRealDevice();
                if (dev != 0 && dev->IsAForceFeedbackDevice() != 0) {
                    dev->ApplySpring(0.5f);
                    dev->ApplyFriction(0.0f);
                    cLegoRacer *r = m_minifig->racer;
                    r->m_feedback.SetRagePower(r->m_rageStrength);
                }
            }
        }
    }
}

// cLegoSkeleton::UpdatePhysics()  (OG 0x004518d0, 0x8c bytes; bare `ret` at 0x0045195b then FOUR `90`
// to 0x00451960) -- the target of the `@88@` adjustor thunk 0x00451a80 above, secondary slot 11.
//
// **ALL FOUR GUARDS JUMP TO THE SAME LABEL (0x00451953)** -- verified by computing each displacement,
// not assumed. So the trailing cWalkerSkeleton::UpdatePhysics() call is UNCONDITIONAL and this is a nested if-chain, NOT
// four early returns. Writing it as `if (...) return;` would put that call inside the guarded region.
//
// `[esi+0x39c]` is cLegoSkeleton's OWN first member: sizeof(cWalkerSkeleton) is 0x39c and
// sizeof(cLegoSkeleton) is 0x3a0, so the four added bytes ARE this pointer. That corroborates the
// `: cWalkerSkeleton` base from a different direction than the GetObjectSize argument above.
//
// The OG re-reads +0x39c and ->+0x5c for the second test rather than reusing the first load, so both
// are spelled as fresh reads here.
//
// 1.0f goes to +0xe4 and +0xe8 from ONE `mov ecx,0x3f800000` (the value-CSE signal), and +0xf4 is a
// 16-BIT store (`mov word ptr [eax+0xf4],0`), so that field is a short.
//
// The x87 block is a self-contained expression tree -- three floats from a 12-byte block at +0x118,
// squared, summed, `fsqrt`, scaled -- with NO frame temporaries and no `sub esp` at all. That is why it
// is not the interleaved-x87 floor shape. The scale constant is 0x400f31cd = 2.2374146f (the old literal 2.2372882f was a mis-decode that
// reloc_target_check caught 02.12.2026: byte-identical code, wrong .rdata value); **its MEANING
// is unknown -- it is close to the m/s-to-mph factor 2.2369363 but not equal, so it is NOT that.**
//
// RETURN TYPE: the header declares `virtual int UpdatePhysics()` (the oracle's slot signature) but NO
// path in the OG sets eax -- the epilogue is a bare `ret`. Declared `int` to match the header, with no
// `return`, which is exactly what the OG emits. [Header clash recorded on the row, not resolved here.]
// Declared rather than #include <math.h> (this TU builds /Zl). `#pragma intrinsic` is what makes /Oi
// lower it to a bare `fsqrt` instead of a CRT call, which is what the OG has.
int cLegoSkeleton::UpdatePhysics()
{
    if (_unk300 == 0) {
        cLegoMiniFig *p = m_minifig;
        cLegoRacer *q = p->racer;
        if (q != 0 && p->mode == 2) {
            q->m_surfaceFX.m_surfaceId = 0;
            q->m_surfaceFX.m_f04 = 1.0f;
            q->m_surfaceFX.m_f00 = 1.0f;
            cLegoRacer *r = m_minifig->racer;
            if (r != 0) {
                Vector *v = &r->m_mobile->m_vel;
                SetFeedback((float)sqrt(v->x * v->x + v->y * v->y + v->z * v->z) * 2.2374146f);
            }
        }
    }
    // 0x00452fc0 = cWalkerSkeleton::UpdatePhysics (PS2 sibling 0x34b9f0): the base-class update.
    return cWalkerSkeleton::UpdatePhysics();
}

// ---------------------------------------------------------------------------------------------------
// cLegoSkeleton::ProcessMessage(String24&, void*)  (OG 0x00451960, 0x11f, ends `c2 08 00` at 0x00451a7c
// then ONE `90`; PS2 0x291d00, 548 bytes) -- a FIVE-way message dispatcher, and every arm forwards to
// the same target object: `*(void **)(*(char **)(this + 0x39c) + 0x5c)`.
//
// ORACLE-ATTESTED, and the address is the hole between UpdatePhysics 0x004518d0 (0x8c, ending
// 0x0045195c) and that method's own @88@ adjustor thunk at 0x00451a80 -- both rowed to this TU.
//
//   "PIT SURFACE CONTACT" 0x00576fb0  -> target slot 26 (+0x68) with *(void **)param DEREFERENCED
//   "HIT A PICKUP"        0x00577078  -> NOTHING. The arm exists and consumes the message; the OG
//                                        branches straight to the epilogue.
//   LRMSG_HitRacer        0x00577030  -> slot 15 (+0x3c), but ONLY IF THE TARGET IS NON-NULL --
//                                        this is the one arm that null-checks.
//   0x00577060 / 0x00576f50           -> slot 15 as well, no null check.
//
// **TWO OF THE FIVE NAME STRINGS ARE UNREAD.** 0x00577060 and 0x00576f50 have no `push <lit>; mov ecx,
// <global>` ctor in the block this tick searched, so they are ADDRESS-NAMED here. The literal table at
// 0x00548ff0 runs "PIT SURFACE CONTACT" | "HIT A PICKUP" | "HIT A GOLDEN BRICK" | "HIT A BONUS VORTEX" |
// "PLAYER WANTS WEAPON", and the two middle entries are the only ones not yet bound to a global -- so
// they are the CANDIDATES, but which is which is NOT established and the names below do not claim it.
//
// The last compare uses eax as its own induction pointer (`mov dl,[eax]` / `mov bl,[edi+eax]` /
// `cmp bl,dl`) where the earlier four keep eax as the base and walk edx. Same source, different register
// pressure at the tail -- do not read it as a different comparison.

// TU-LOCAL. The first two names are READ FROM THE IMAGE; the last three are ADDRESS-NAMED (LRMSG_HitRacer
// is also declared in include/WeaponStealth.h at the same address).
void cLegoSkeleton::ProcessMessage(String24 &msg, void *param)
{
    // The target is the rider's racer (m_minifig +0x39c -> racer +0x5c), seen through its vtable.
    if (msg == LRMSG_HitPits) {
        m_minifig->racer->HitThePits(*(float *)param);
    } else if (msg == LRMSG_HitPickup) {
        return;
    } else if (msg == LRMSG_HitRacer) {
        cLegoRacer *t = m_minifig->racer;
        if (t != 0)
            t->ProcessMessage(LRMSG_HitRacer, param);
    } else if (msg == LRMSG_HitGoldenBrick) {
        m_minifig->racer->ProcessMessage(LRMSG_HitGoldenBrick, param);
    } else if (msg == LRMSG_HitBonusVortex) {
        m_minifig->racer->ProcessMessage(LRMSG_HitBonusVortex, param);
    }
}
