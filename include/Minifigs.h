#ifndef LR2_MINIFIGS_H
#define LR2_MINIFIGS_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)

// Minifigs.cpp — cLegoMiniFig (the LEGO character: head/torso/legs/face part selection + modes).
// PS2 oracle: Minifigs.cpp / class cLegoMiniFig (LR2.MAP); query with
//   python tools/ps2_query.py owner "Minifigs.cpp"
// PC anchor (Ghidra): registration site 0x0043c590 pushes "cMiniFig" -> cRegister 0x0056ccb0 ->
// factory 0x0043c470 -> new(0x198) -> ctor 0x0044f450 -> object vtable 0x00531be4. Method cluster
// ~0x0044f0d0-0x004518xx. Object size 0x198 (408 bytes).
//
// Part fields (from the Pick* decompiles): head index @+0x90, torso part @+0x98, legs part @+0x9c,
// head/face part @+0xa0; forced-texture pair @+0x180/+0x184, forced-material @+0x188. Every Pick*
// resolves a part via the global part manager (gBodypartMgr @0x00554494), then re-skins the model of the
// part group: the chain this->0x64 (body) / 0x68 (head) ->0x48 ->0x8 LOADS a cModel * (measured in the OG
// Pick* bodies, e.g. PickLegs 0x0044f610 at 0x0044f634-0x0044f63b) and that pointer is the `this` of the
// callee cModel::ReplaceTexture(int,int) @0x004a95b0. The chain is a model lookup, NOT the swap itself.

// The Pick* setters' callee at 0x004a95b0 is cModel::ReplaceTexture(int,int) -- LR2.MAP
// "0020CB40 000000A8 .text ReplaceTexture__6cModelFii (Models.cpp)"; body reconstructed at
// src/models/Models.cpp. The declaration lives in the spine header include/Models.h -- reuse it, never
// declare a second copy. [2026-10-16] This header used to invent a view class for that address,
// `struct cPartSwapper { void SwapPart(void *, void *); };`; neither name occurs anywhere in LR2.MAP and
// the OG call sites (0x0044f637 / 0x0044f6ba) are direct calls to 0x004a95b0, so it is removed.
// The global part/model lookup manager singleton (OG global @0x00554494). Lookup method names are
// [inferred] from the Pick* call context (category/index -> a part pointer); addresses are evidence.
#include "Bodyparts.h"   // cBodypartManager + gBodypartMgr @0x00554494
#include "Models.h"      // cModel::ReplaceTexture(int,int) @0x004a95b0 -- the Pick* callee

#include "SoundInterface.h"             // cSoundInterface::GetSoundSystem + StopSound (slot 15)
#include "Renderer.h"                   // cRenderer::UnloadTexture (0x4c0ee0) / UnloadMaterial (0x4c1050)

// cLegoSkeleton — the minifig's animated skeleton (skeleton subclass; LR2.MAP places its methods in
// Minifigs.cpp). Its GetObjectSize is an ICF multidef fold @0x00445ee0 (`mov eax,0x3a0; ret`), shared by 3
// skeleton vtables (0x5313c0/0x531758/0x531be0). Minimal view — only the size accessor is reconstructed here.
#include "Skeleton.h"   // cSkeleton -- cWalkerSkeleton's base
#include "WalkerSkeleton.h"   // cWalkerSkeleton -- cLegoSkeleton's REAL base (corrected 2026-08-13)

// **`cLegoSkeleton : cSkeleton`, attested 2026-08-07 from .rdata.** Its primary vtable is 0x00531b90,
// anchored by slot 20 = 0x00445ee0 = cLegoSkeleton::GetObjectSize (byte-matched, single .rdata occurrence,
// no ICF fold); slots 4/6/7 hold cSkeleton's InitialiseObject/UpdateObject/ShutDownObject (0x004c1f50 /
// 0x004c1da0 / 0x004c2280), i.e. inherited unchanged. Secondary vtable 0x00531b40, slot 0 = 0x0042f210
// IsMobile (the attested cMobilePhysics slot 0).
//
// ⚠ UpdatePhysics ONLY -- this is deliberately NOT a pair. LR2.MAP attests
// `@88@UpdatePhysics__13cLegoSkeletonFv` but NO `@88@PreparePhysics__13cLegoSkeletonFv`, and the vtable
// agrees: secondary slot 11 = 0x00451a80 (this class's own thunk, unique in .rdata) while slot 12 holds
// 0x0043e9e0, an INHERITED thunk that is ICF-folded across FOUR vtables. Declaring PreparePhysics here
// would be wrong.
// **BASE CORRECTED 2026-08-13: `cLegoSkeleton : cWalkerSkeleton`, NOT `: cSkeleton`.** The header had
// recorded a GRANDPARENT as the parent. The evidence is this class's own constructor, 0x0044ec20, whose
// base call targets 0x00452460 -- already rowed as `cWalkerSkeleton::cWalkerSkeleton(sInitSkeleton&)`.
// ** ADDRESS CORRECTED t1165: this argument was made from 0x00445ec0, which is cMechSkeleton's
// constructor, not this class's. The CONCLUSION IS UNAFFECTED -- both ctors are near-identical twins
// and BOTH call cWalkerSkeleton's -- so the base correction stands on the right body now. The two are
// told apart by the vptr pair they install: 0x0044ec20 installs 0x00531b90/0x00531b40, whose secondary
// slot 11 is 0x00451a80, THE VERY THUNK THIS COMMENT BLOCK NAMES SIX LINES ABOVE as unique to this
// class. 0x00445ec0 installs 0x00531708/0x005316b8, which holds a different thunk there and carries
// cMechSkeleton::ProcessMessage and ::SpecialCameraControl as own-class slots. This file therefore
// contained BOTH halves of the contradiction, in one comment block, for over a year. **
// ** The +0x39c store corroborates from the third direction: 0x0044ec20 zeroes [esi+0x39c], which is
// exactly the ONE DWORD the size chain below predicts cLegoSkeleton adds over cWalkerSkeleton.
// 0x00445ec0 writes no such field. **
// A class deriving directly from cSkeleton would call cSkeleton's ctor (0x004c1ee0) instead.
// No contradiction upstream: WalkerSkeleton.h records `cWalkerSkeleton : cSkeleton`, attested 2026-08-07
// by decoding that same ctor.
//
// **THE SIZES CORROBORATE THE CHAIN INDEPENDENTLY** -- each class's GetObjectSize leaf gives its sizeof:
//     cSkeleton 0x2a4  ->  cWalkerSkeleton 0x39c  ->  cLegoSkeleton 0x3a0
// cLegoSkeleton is exactly FOUR bytes larger than cWalkerSkeleton, which is what a derived class adding
// one dword looks like. Against cSkeleton the gap would be 0xfc, with nothing to account for it.
//
// **THIS EDIT CHANGES NO LAYOUT IN OUR RECONSTRUCTION, AND THAT WAS CHECKED BEFORE MAKING IT.**
// cWalkerSkeleton declares NO data members, and its two `virtual`s (UpdatePhysics, PreparePhysics) are
// OVERRIDES of virtuals cSkeleton already declares -- so it adds neither bytes nor vtable slots on our
// side. (The REAL cWalkerSkeleton does add 0xf8 bytes over cSkeleton; this project reaches those fields
// by raw offset from `this` rather than modelling them, which is why our sizeof is unaffected.)
// t1168 -- THE RACER BACK-POINTER AT +0x39c, WRITTEN FROM THE MEMBER-INITIALIZER SLOT.
//
// The OG ctor 0x0044ec20 stores this field BEFORE its two vptr stores. MSVC6 emits vptr stores
// immediately after the base-ctor call and the constructor BODY after them, which is why the
// body-store shape cannot reproduce retail's order -- that is the documented ctor vptr-ordering
// floor. **MEASURED AT t1168 IN A STANDALONE PROBE: MSVC6 emits MEMBER INITIALIZERS *BEFORE* the
// vptr stores.** So expressing the store as a member initializer puts it exactly where retail has
// it. The floor's claim that "no source shape moves them" had only ever been tested against the
// constructor BODY.
//
// (Skeleton spine run 27.11.2026: the field is now the real member m_racer below.) The four bytes
// are attested: the size chain read off the
// GetObjectSize leaves is cSkeleton 0x2a4 -> cWalkerSkeleton 0x39c -> cLegoSkeleton 0x3a0, so
// cLegoSkeleton adds exactly one dword, and include/LegoBergRacer.h documents the sibling
// cBergSkeleton as the class whose "racer it drives hangs off +0x39c".

struct cLegoSkeleton : cWalkerSkeleton {
    virtual int UpdatePhysics();   // secondary slot 11 -> @88@ thunk 0x00451a80, target 0x004518d0
    cLegoSkeleton(struct sInitSkeleton &init);   // oracle __ct__13cLegoSkeletonFR13sInitSkeleton
    virtual int GetObjectSize() { return 0x3a0; }   // 0x00445ee0 (PS2 cLegoSkeleton::GetObjectSize 0x292230, multidef) -- return 0x3a0
    // 0x00451640 (PS2 CollisionEffectCallBack__13cLegoSkeletonFP14cCollisionInfo 0x291830). Override of
    // cMobilePhysics slot 4 (30.11.2026) -- the negative `this` offset is the +0x58 subobject `this`.
    void CollisionEffectCallBack(struct cCollisionInfo *info);
    // 0x00451960 (PS2 ProcessMessage__13cLegoSkeletonFR8String24Pv 0x291d00, 548 bytes). ORACLE-ATTESTED;
    // it fills the hole between UpdatePhysics 0x004518d0 (0x8c, ends 0x0045195c) and that method's own
    // @88@ thunk at 0x00451a80, both rowed to src/minifigs/Minifigs.cpp. A five-way message dispatcher.
    void ProcessMessage(struct String24 &msg, void *param);
    // +0x39c -- the ONE dword cLegoSkeleton adds over cWalkerSkeleton (skeleton spine run 27.11.2026: a real
    // member now that cWalkerSkeleton models its 0x39c bytes; was the raw `cLegoSkelRacerSlot` helper).
    // Zeroed by the ctor's member initializer, which MSVC6 emits BEFORE the vptr stores (t1168).
    // RETYPED 30.11.2026 from `cLegoRacer *m_racer`: the PS2 twin of CollisionEffectCallBack (0x00291830)
    // inlines cLegoMiniFig::TriggerShield on it and calls UpdateShield__12cLegoMiniFigFv(this->+0x39c), and
    // the PC body writes cLegoMiniFig::hitPos through it. It is the minifig riding this skeleton.
    struct cLegoMiniFig *m_minifig;   // +0x39c

    // 0x00451800 -- LR2.MAP SetFeedback__13cLegoSkeletonFf (address-less: the PS2 inlines it into
    // UpdatePhysics). The rumble/force-feedback tick; the float arg (speed) is unread on PC but kept (`ret 4`).
    void SetFeedback(float speed);
};
LR2_CHECK(sizeof(cLegoSkeleton) == 0x3a0);
void operator delete(void *p);          // 0x004a41b0
struct cSkeleton;

// Local view of the gTheGameManager singleton (canonical cGameManager, GameControl.h) @0x005543f8; only its
// RemoveFromShieldAnimator (PS2-confirmed: cGameManager::RemoveFromShieldAnimator(cRenderObject*)) is needed.
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (OBJECT, not a pointer)

struct Vector;

#include "LegoRacer.h"     // sRacerForcedTexture -- cLegoMiniFig::forcedTex (+0x180)
#include "RenderObject.h"   // cRenderObject (SetShadowable 0x004aa260, PS2-attested)  // 0x004aa260 cRenderObject::SetShadowable
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

// --- MakeTheMiniFigLookSomewhereInteresting callees/globals (declared-only views; reloc-masked) ---
struct cFoyerManager;   // fwd -- the real class @0x0055447c (include/Foyer.h owns it; forward-
                       // declared to avoid an include cycle, per the iter-33 rule)
// g_foyerManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
struct cRaceManager;   // fwd -- the real class @0x00554474 (RaceControl.h owns it;
                       // forward-declared here to avoid an include cycle)
// g_raceMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// --- ModeInitDriving callees (declared-only cross-TU views; reloc-masked) ---
#include "AnimMaster.h"    // cAnimMaster — the skeleton's animation controller, reached via skeleton+0x1e4
// cCollisionSystem::DisableCollisions(cCollisionObject*) — a FREE function on PC (`push arg; call;
// add esp,4`), not a member. Other TUs declare their own view of the same symbol.
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830


// cLegoMiniFig : cObject -- ATTESTED: the ctor 0x0044f450 hands its descriptor to cObject's ctor
// (cObject(eObjType, sInitCObject*, cAtomPhysics*), see sInitLegoMiniFig in Minifigs.cpp) and installs
// the primary vtable 0x00531be4 @+0. cObject is 0x58, so the minifig's own members start at +0x58.
// MEMBER LAYOUT (27.11.2026 raw cleanup): offsets are measured off the PC bodies in Minifigs.cpp and the
// PS2 twin cLegoMiniFig::InitialiseObject 0x0028de70 (same offsets on both builds from +0x58 up). Names
// are ours unless noted; widths are read off the loads/stores. Unread spans are `_unkNNN` padding that no
// function in this TU touches.
struct cLegoRacer;
// sInitLegoMiniFig -- the cLegoMiniFig spawn descriptor (0x64; LR2.MAP:1237 ctor, five 0x64 statics). Layout
// evidence and the ctor (0x0044e420) live with its body in src/minifigs/Minifigs.cpp. The four part ids at
// +0x3c..+0x48 are what cActorFactory's New* fill from cBodypartManager::GetHeadID/GetHeadID/GetTorsoID/
// GetLegsID (PS2 NewSanister/NewAlienQueen store the same offsets) and what the cLegoMiniFig ctor hands on
// as initHead/initFace/initTorso/initLegs; names [inferred] from those writers/consumers.
struct sInitLegoMiniFig : sInitCObject {
    cLegoRacer *racer;   // +0x34  arg0  (consumer: cLegoMiniFig+0x5c)
    int         f38;     // +0x38  arg1  -- values exactly {1,5,6}; meaning TODO (offset-named on purpose)
    int         head;    // +0x3c  arg2  -- head part id (GetHeadID)
    int         face;    // +0x40  the one field not fed by an argument (immediate 0); factories copy the head id
    int         torso;   // +0x44  arg3  -- torso part id (GetTorsoID)
    int         legs;    // +0x48  arg4  -- legs part id (GetLegsID)
    String24    f4c;     // +0x4c  arg5, copied in by an inlined 6-dword `rep movsd`. [name TODO]
    sInitLegoMiniFig(cLegoRacer *racer, int i1, int i2, int i3, int i4, const String24 &name);
};                        // 0x64

struct cLegoMiniFig : cObject {
    static const float m_FigRunSpeedDefault;   // 0x00531b30  these three: LR2.MAP
    static const float m_FigRunSpeedHigh;      // 0x00531b34
    static const float m_FigRunSpeedHighest;   // 0x00531b38

    int        mode;                    // +0x58  ChangeMiniFigMode mode (1 driving .. 6 standing)
    cLegoRacer *racer;                  // +0x5c  the racer this figure sits in (sInitLegoMiniFig::racer); 0 if none
    int        _unk60;                  // +0x60  zeroed by InitialiseObject
    cLegoSkeleton *skeleton;            // +0x64  the figure's skeleton (PS2: new(0x3a0) cLegoSkeleton)
    cGeneralMobileFadable *head;        // +0x68  the head object (PS2 InitialiseObject: new(0x18c) cGeneralMobileFadable)
    cModel    *origHeadModel;           // +0x6c  the head model before the first PickHead (restored on shutdown)
    int        initHead;                // +0x70  descriptor head/face/torso/legs ids (PS2 copies them to +0x84..+0x90)
    int        initFace;                // +0x74
    int        initTorso;               // +0x78
    int        initLegs;                // +0x7c
    int        figType;                 // +0x80  0 = normal, 1 = martian, 2 = rama skeleton
    int        curHead;                 // +0x84
    int        curTorso;                // +0x88
    int        curLegs;                 // +0x8c
    int        curFace;                 // +0x90  face index (PickFace / PickExpression)
    int        _unk94;                  // +0x94
    int        torsoTex;                // +0x98  current torso texture id (PickTorso)
    int        legsTex;                 // +0x9c  current legs texture id (PickLegs)
    int        faceTex;                 // +0xa0  current face/head texture id (PickFace/PickExpression/PickHead)
    String24   skelName;                // +0xa4  copied into the sInitSkeleton by InitialiseObject (PS2)
    Vector     startPos;                // +0xbc  pushed into the skeleton by InitialiseObject (PS2 slot 8)
    Quaternion startOrient;             // +0xc8  pushed into the skeleton by InitialiseObject / ModeInitStanding
    int        defTex[3];               // +0xd8  the three default textures (+0xd8/+0xdc/+0xe0)
    float      steerLean;               // +0xe4  [inferred] -1 left .. 1 right, follows the steering (ModeDriving)
    float      hitLean;                 // +0xe8  [inferred] -1 back .. 1 forward, after a crash (ModeDriving)
    int        _unkec;                  // +0xec  zeroed by ModeInitDriving
    int        hitAnim;                 // +0xf0  [inferred] slot 2 holds: 0 crash rear, 1 crash front, -1 stopped
    int        steerAnim;               // +0xf4  [inferred] slot 1 holds: 0 drive left, 1 drive right, -1 stopped
    int        animCrashFront;          // +0xf8  FindAnimationID("CRASH_FRONT")
    int        animCrashRear;           // +0xfc
    int        animDriveLeft;           // +0x100
    int        animDriveRight;          // +0x104
    float      leanSide;                // +0x108 TellMiniFigAboutCarHit: +-0.2
    float      leanFwd;                 // +0x10c TellMiniFigAboutCarHit: +0.2
    int        animRunLeft;             // +0x110
    int        animRunRight;            // +0x114
    int        animRunLoop;             // +0x118
    // +0x11c..+0x12c the state of ModeOnFoot 0x00450720. Names [inferred].
    int        footState;               // +0x11c  1 wait for the skeleton, 2 blend into the run, 3 run
    float      footBlend;               // +0x120  0..1 while blending in
    float      runBlend;                // +0x124  0 standing .. 1 running
    float      runLean;                 // +0x128  -1 .. 1, follows the steering
    float      runSpeed;                // +0x12c  speed of the run animations
    int        _unk130[2];              // +0x130
    float      builderFade;             // +0x138 SetNextBuilderAnim fade timer
    float      builderFadeRate;         // +0x13c
    char      *pendingAnim;             // +0x140
    int        builderSlot;             // +0x144 active anim slot (0/1)
    int        _unk148;                 // +0x148  zeroed by ModeInitBuilder; no reader measured
    // builder-mode blink and look-around timers (ModeInitBuilder 0x0044fec0 seeds them, PS2 ModeBuilder ticks
    // them) [inferred names]:
    int        blinkState;              // +0x14c  1 = eyes shut; the GetFaceTextureID expression arg
    float      blinkTimer;              // +0x150
    float      blinkTime;               // +0x154  next toggle at; re-rolled per toggle
    int        _unk158[3];              // +0x158
    float      lookTimer;               // +0x164
    float      lookTime;                // +0x168  next head-target re-roll at
    int        headLook;                // +0x16c last HeadOverride target
    float      shieldTimer;             // +0x170
    float      shieldDuration;          // +0x174
    int        shieldTex;               // +0x178
    int        shieldMat;               // +0x17c
    sRacerForcedTexture forcedTex;      // +0x180 the 8-byte forced-texture pair (SetForcedTexture)
    int        forcedMat;               // +0x188
    Vector     hitPos;                  // +0x18c written by cLegoSkeleton::CollisionEffectCallBack
                                        // 0x198 = sizeof (GetObjectSize)
    cLegoMiniFig(sInitLegoMiniFig &init);   // 0x0044f450 (PS2 __ct__12cLegoMiniFigFR16sInitLegoMiniFig)
    // Inlined into the four cActorFactory creators of minifig actors; name [inferred].
    void SetStartPosition(const Vector &pos, const Quaternion &orient)
    {
        startPos = pos;
        startOrient = orient;
    }
    void ChangeMiniFigMode(int mode);   // 0x0044f6e0 (thiscall)
    void ForceMinifigPosition(const Vector &pos);   // 0x0044f7c0 (PS2 ForceMinifigPosition 0x0028ef40)
    void DoSeatPositionThing(Vector *pos);          // 0x0044f820 (PS2 0x0028efc0)
    void SetNextBuilderAnim(char *anim, float speed, int head);  // 0x00450300 (PS2 0x0028ffe0)
    void TellMiniFigAboutCarHit(Vector *hit);  // 0x0044fe60
    virtual int  GetObjectSize() { return 0x198; }               // 0x0044f530  return 0x198 (vtable slot +0x50)
    void ResetForcedTexture();          // 0x00451280  *(this+0x180) = -1
    void ResetForcedMaterial();         // 0x00451290  *(this+0x188) = -1
    // NAMES INFERRED, NOT ORACLE-ATTESTED. These two are the setter counterparts of the Reset* pair
    // above -- same fields, adjacent addresses -- but the PS2 map has NOTHING between ShutdownFootsteps
    // (0x2914b0) and ResetForcedTexture (0x291520), i.e. PS2 INLINES them and MSVC emitted them
    // out-of-line. The ROLE is certain from the offsets; only the spelling is ours. TODO: rename if the
    // oracle ever attests them.
    void SetForcedTexture(const int *pair);   // 0x00451250  this+0x180 = pair[0], this+0x184 = pair[1]
    void SetForcedMaterial(int mat);          // 0x00451270  this+0x188 = mat
    void ShutDownObject();              // 0x0044f0d0  teardown (vtable slot 7): shut down parts, unload textures, re-cache bodyparts
    // 0x00450e40, vtable SLOT 17. ATTESTED without reading the body: (1) POSITIONAL -- LR2.MAP lists
    // cLegoMiniFig::SpecialCameraControl(cCamera*,int&) in Minifigs.cpp (PS2 0x00290F40, 0x30); (2) SLOT --
    // cObject::SpecialCameraControl is PS2 0x00208970 size 8, i.e. the STUB that is slot 17's generic
    // occupant (0x004038f0) in vtables that do not override it, and cLegoMiniFig does override it;
    // (3) ARITY -- the OG ends `c2 08 00`, exactly two args, matching (cCamera*, int&); (4) CALLEE -- it
    // forwards to 0x00449750, already rowed as cLegoRacer::ProcessNormalRacerCamera(cCamera*,int&,float,
    // float), which is precisely what a minifig delegating camera control to its racer would call.
    int  SpecialCameraControl(struct cCamera *cam, int &mode);   // 0x00450e40  slot 17
    void MakeTheMiniFigLookSomewhereInteresting();  // 0x00450d60  aim the head at a mode-dependent look target
    void ShutdownFootsteps();           // 0x00451210  stop the 2 footstep sounds (skeleton@+0x64, +0x310/+0x30c)
    // 0x004512a0, 0x14b bytes. Size RE-DERIVED from the bytes 16i: bare `c3` (zero args) at 0x004513ea,
    // 5 `90` to ShutdownShield at 0x004513f0; epilogue `add esp,0x68` confirms the 0x68 frame.
    void InitialiseShield();            // 0x004512a0  build the shield tex/material + add both objects to the animator
    void ShutdownShield();              // 0x004513f0  remove 2 shield render-objects from the animator + free tex/mat
    void UpdateShield();                // 0x00451440  fade the shield overlay on both render objects + expire it
    // 0x00451540 -- name from LR2.MAP `.mwcats` (mwcats_TriggerShield__12cLegoMiniFigFf); the addressed
    // oracle has no symbol here. Arms the shield for `duration` seconds.
    void TriggerShield(float duration);
    // RESOLVED 2026-08-01 via the PS2 map + BODY correlation (the naming oracle). The two head/face
    // setters were SWAPPED here; CharacterInfo.h, Select Racer.cpp and cCarBuilderManager already said so.
    //   * PC 0x0044f570 is the twin of PS2 cLegoMiniFig::PickHead (0x0028eb70): checks +0x6c, then
    //     ReplaceTexture(+0xa0,+0xdc), GetHeadModel, store, +0xa0=+0xdc.  => PickHead.
    //   * PC 0x0044f690 is the twin of PS2 cLegoMiniFig::PickFace (0x0028ed20): GetFaceTextureID,
    //     ReplaceTexture(+0xa0,result), +0xa0=result, +0x90=index -- the SAME +0xa0/+0x90 face fields
    //     PickExpression 0x0044f650 uses.  => PickFace.
    // The old "argument-correspondence favours the swap" and "body semantics favour keeping" signals were
    // BOTH resolved by tracing which cBodypartManager getter each calls: 0x0044f570->GetHeadModel,
    // 0x0044f690->GetFaceTextureID (so the SetUpMiniFig counts are +0x458=head, +0x470=face).
void PickFace(int index);           // 0x0044f690  (PS2 PickFace 0x0028ed20; GetFaceTextureID)
void PickHead(int index);           // 0x0044f570  (PS2 PickHead 0x0028eb70; GetHeadModel)
    void PickTorso(int category, int index); // 0x0044f5d0
    void PickLegs(int index);           // 0x0044f610
    void PickExpression(int index);     // 0x0044f650
    void ModeInitDriving();             // 0x0044f960 (PS2 ModeInitDriving__12cLegoMiniFigFv 0x0028f1d0)
    void InitialiseObject();            // 0x0044ec50 (PS2 0x0028de70), vtable slot 4
    int  UpdateObject(float dt);        // 0x0044f250 (PS2 0x0028e740), vtable slot 6
    void ModeBuilder(float dt);         // 0x00450070 (PS2 0x0028fc10)
    void ModeNoAnimation(float dt);     // 0x004ef550 [inferred] empty; shares its `ret 4` with other empty bodies (PS2 0x00290bd0)
    void ModeDriving(float dt);         // 0x0044fac0 (PS2 0x0028f3a0)
    void ModeOnFoot(float dt);          // 0x00450720 (PS2 0x00290540)
    void SetupLegodudeFootsteps();      // 0x00450e70 (PS2 0x00290f70)
    void ModeInitCarBuilder();          // 0x004503e0 (PS2 ModeInitCarBuilder__12cLegoMiniFigFv 0x002900f0)
    void ModeCarBuilder(float dt);      // 0x004504a0 (PS2 ModeCarBuilder__12cLegoMiniFigFf)
    void ModeInitOnFoot();              // 0x00450500 (PS2 ModeInitOnFoot 0x00290300)
    void LookSomewhereElse();           // Minifigs.cpp, inline  [inferred, inlining evidence only]
    void ModeInitBuilder();             // 0x0044fec0 (PS2 ModeInitBuilder 0x0028f9d0)
    void ModeInitNoAnimation();         // 0x00450c10 (PS2 ModeInitNoAnimation 0x00290bb0) sets mode=5, DisableCollisions
    void ModeInitStanding();            // 0x00450c30 (PS2 ModeInitStanding 0x00290be0) sets mode=6, IDLE_LOOP
    // 0x00450d10 (PS2 cLegoMiniFig::ModeStanding(float) 0xb8) -- the mode-6 per-frame tick. Non-virtual and
    // introduces a NEW name on this class: cLegoMiniFig has NO base, so nothing can be hidden. (The
    // ModeStanding on cLegoBergRacer/cLegoMechRacer are unrelated classes.) `dt` is accepted and UNUSED --
    // the OG's `ret 4` reserves the slot but the body never reads it.
    void ModeStanding(float dt);        // 0x00450d10
    // 0x0044f920 — PS2 cLegoMiniFig::PositionFigHead() 0x0028f170. The PS2 build INLINES
    // its body (GetHeadPosAndOrient + two placement vcalls on the +0x68 sub-object) into every caller;
    // the PC build keeps it out of line, so ModeInitCarBuilder is a plain `call` where the twin is not.
    void PositionFigHead();
    // 0x0044f560 ~cLegoMiniFig() (vptr 0x00531be4 + tail-jmp cObject base 0x4a2ed0); the compiler-generated
    // ??_GcLegoMiniFig 0x0044f540 is vtable slot 0.
    virtual ~cLegoMiniFig();
};
// compile-time layout checks (VC6 has no static_assert)
LR2_CHECK(sizeof(cLegoMiniFig) == 0x198);
LR2_CHECK((unsigned)&((cLegoMiniFig *)0)->skeleton == 0x64);
LR2_CHECK((unsigned)&((cLegoMiniFig *)0)->shieldTimer == 0x170);


#endif // LR2_MINIFIGS_H
