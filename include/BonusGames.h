// Bonus Games subsystem (PC reconstruction) — shared class hierarchy. Byte-match target.
// PS2 oracle vtables: cBonusGameManager::__vt @0x0039ef90 (Bonus Games Common.cpp) + 5 per-world subclasses.
//
// HOW LOCATED (PC): HUD asset "Game Data\HUD\Bonus Games\PC\power crystals full.tga" @0x005495b0 + per-world
// pickup models "game data\common\models\pickups\bonus_*.md2". A type factory (FUN_00496760, switch 0..3+def)
// enumerates all five subclasses; each was mapped to its PS2 class by its pickup model (PC↔PS2 body-compare):
//   PS2 class (owner .obj)          PC ctor      PC vtable   pickup model
//   cSandyBonusGame  (Sandy …)      FUN_004985e0 0x00534780  (none; +0x204 = -1)
//   cArcticBonusGame (Arctic …)     FUN_00495680 0x005343dc  bonus_arctic.md2
//   cAdventurersBonusGame (Adv …)   FUN_00495480 0x00534334  bonus_dino.md2
//   cCarCrazeBonusGame (CC …)       FUN_004982c0 0x00534610  bonus_xalax.md2
//   cMarsBonusGame   (LOM …)        FUN_00498420 0x005346ac  bonus_mars.md2
// (Sandy confirmed by the +0xdc=0 / +0x204=-1 ctor shape matching PS2 __ct__15cSandyBonusGameFv; CarCraze vs
//  Adventurers disambiguated by decoding the PS2 ctors' model loads: CarCraze->bonus_xalax, Adv->bonus_dino.)

#ifndef BONUSGAMES_H
#define BONUSGAMES_H
#include "LayoutCheck.h"

// cRenderer — only LoadTexture is needed here (FUN_004c0b70; PS2 cRenderer::LoadTexture(const char*,eMapType,
// int,int,int)). The renderer singleton pointer lives at 0x00549dfc.
#include "Renderer.h"   // cRenderer spine (LoadTexture/UnloadTexture)

// SetState's two pointer parameters. Incomplete type is enough here; the .cpp that needs the members
// has the full Maths.h definition. Same spelling as include/BonusGamePickups.h, which owns the class.
struct Vector;

// The pickup object handed to ProcessPickup (cBonusPickup family, Bonus Game Pickups.cpp). f180 gates
// collection; IgnoreRacerCollision/SetState are non-virtual thiscall helpers (0x00496430 / 0x00496250).
//
// **`Collect(int, int, int)` WAS A WRONG TYPE MODEL AND WAS CORRECTED t300.** 0x00496250 is
// ORACLE-ATTESTED `SetState__12cBonusPickupFiP6VectorP6Vector` -- reconstructed byte-identical at t289
// as `cBonusPickup::SetState(int, Vector *, Vector *)` (include/BonusGamePickups.h). The old spelling
// was wrong on the NAME and on TWO of the three parameter types; it survived only because every call
// site so far passes 0 for both pointers, so `(int)` compiled and the codegen was identical. Writing
// cBonusGameManager::DropPickup (0x004974f0), which passes two REAL Vector addresses, is what exposed
// it: casting the two `&Vector` arguments to `int` would have been byte-identical too, and that is
// exactly the documented fingerprint of a wrong type model -- a cast that makes a wrong type work
// anyway. The types are fixed here instead. NOTE the parameters are pointers, not by-value.
// (sBonusPickup retired 2026-12-11: it was a view of cBonusPickup, BonusGamePickups.h -- f180 is its state.)
// (cPickupOwner retired 2026-12-11: the +0xe4/+0xe8 objects are cSoundEffects -- ShutDownObject frees both with
// SfxRemoveSound -- and the slot-13 call ProcessPickup/DropAllPickups make is cSoundEffect::StartSound.)
#include "SoundEffect.h"   // cSoundEffect::StartSound (slot 13)

// The two bonus-game HUD widgets used to be modelled here as one invented `cHUDElement` class with six
// FUN_ placeholder setters, on the stated grounds that "the exact roles are not recovered from PS2".
// They WERE recovered -- in include/Overlay.h, and all six addresses already had attested names there.
// Worse, the single view conflated TWO classes: +0x11c is a cTextString and +0x118 is a cOverlay.
//   0x004b3d40 cTextString::SetPosition(const sPoint&,int)   0x004b2e40 cOverlay::SetPosition(const sPoint&)
//   0x004b3e40 cTextString::SetFont(cFont&)                  0x004b2f30 cOverlay::SetSize(const sPoint&)
//   0x004b3e10 cTextString::SetLayer(int)                    0x004b3030 cOverlay::SetTexturePage(int)
// Collapsed 2026-07-31 -- six placeholder symbols removed. The SetPosition/SetFont pair is named by the
// PS2 twin of cLeagueTracks::SetTrackStrings, which calls both on a cTextString.
#include "Overlay.h"   // cTextString + cOverlay -- the real classes behind the former cHUDElement view
// cHUDManager + cHUDPositions — the HUD manager singleton (*(cHUDManager**)0x00554480); cBonusGameManager
// reads its hudPositions table (+0x64). The old `cHUD *` reading of this pointer was WRONG (fixed 2026-07-31).
// and tail-calls SetUpCarUpgrades. Unified 2026-07-19 onto the owner header (hud.cpp).
#include "Hud.h"   // cHUDManager / cHUDPositions spine (owner: hud.cpp) + g_hudManager @0x00554480
// 0x005544c4 is the font-manager singleton g_legoFontMgr (Font.h), NOT a separate HUD config block.
// This header used to read it as `extern int *g_hudConfig` and index [3] (= +0xc), which is exactly
// cLegoFontManager::m_fonts[3] -- a TRUNCATED int-view of a typed struct, and a second symbol on the
// same object. Collapsed 2026-07-30 (alias closure).
#include "Font.h"   // cLegoFontManager + g_legoFontMgr @0x005544c4 (m_fonts[4] @ +0x00..+0x0c)

// cSecondaryManager — the secondary (overlay) menu manager singleton (*(cSecondaryManager**)0x00554470).
// State handlers open award/quit overlays through StartMenu(eMenuType) (FUN_00427d90).
#include "Secondaries.h"   // cSecondaryManager spine (StartMenu)
// g_secondaryManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cEventList — a scripted-event list (cBonusGameManager caches one at +0xf4). IsRunning gates the intro/outro.
#include "EventList.h"   // cEventList spine (this TU uses IsRunning as the intro/outro run-gate)
// cLegoRacer — the player car the bonus game freezes during transitions (cached at +0xe0). Flat spine type
// (owner Lego Racer.cpp); StateOutro reaches the input-lock slot 29 (+0x74) via the cLegoRacerVT view's
// FreezeC (== the old "SetControlLock"). Unified 2026-07-19.
#include "LegoRacer.h"   // cLegoRacer (slot 29 = StopPlayerMoving, the control lock)
// cNPCTextManager — the tutorial/prompt VO manager singleton (*(cNPCTextManager**)0x00554490).
#include "NPCText.h"   // cNPCTextManager spine (StartNPCText(eNPCType,eNPCTextType,float,int) = FUN_0045faf0)
// 0x00554490: was `g_npcTextMgr` here, a second symbol on the object NPCText.h declares as
// g_npcTextMgr (included above). Collapsed 2026-07-30.

// The sound system (cSoundInterface): ShutDownObject stops the game's emitters through SfxRemoveSound (slot 15).
#include "SoundInterface.h"   // cSoundInterface (SfxRemoveSound slot 15)
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 -- the canonical getter

// cTextString — game text-string handle; ShutDownObject releases the status string (Free). Spine owner.
#include "Overlay.h"

// sBonusGameHUDItems — the 8-slot HUD descriptor passed to SetUpHUD (PS2 `18sBonusGameHUDItems`).
// PC-ONLY EXTRACTED HELPER (0x00497780): the best-bonus-time compare-and-store block that the PS2 keeps
// INLINE at the head of PrepareEndState. It has no PS2 name of its own -- declared-only, do NOT bless it
// as a named function (same situation as the documented cScreenPrint 0x45f900 helper).
// QuitBonus's collaborators. cGameManager/cHUDManager/cSecondaryManager are reached as singletons;
// the three quit-state words @0x00554450 are the same block RaceControl.h models as sQuitState (a/b/c
// = +0/+4/+8), declared here as a per-TU view.
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (object, not pointer)
// NOT a pointer: the OG loads its ADDRESS as an immediate (`mov ecx,<imm32>`), so the manager is a
// static OBJECT at a fixed address, not a pointer variable to dereference. The canonical
// `extern cGameManager gTheGameManager;` now lives in GameControl.h (included above).
#include "Hud.h"   // cHUDManager (ClearAllHUDs 0x00433090, PS2-attested) + g_hudManager @0x00554480
#include "Secondaries.h"   // cSecondaryManager + g_secondaryManager @0x00554470
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

struct sBonusGameHUDItems {
    // types from cHUD::InitialiseObject 0x0042ef26, which fills the record
    cOverlay   **f0;
    cOverlay    *f4;
    cOverlay   **f8;
    cOverlay    *fc, *f10;
    cOverlay    *f14;
    cTextString *f18;
    int          f1c;
};

#include "Object.h"                 // cObject spine base (0x58, polymorphic; eObjType; ctor FUN_004a2e20)

// cBonusGameManager — base for all per-world bonus games (Bonus Games Common.cpp). PC vtable 0x00534574.
// Object size 0x208. Only the fields touched by the reconstructed leaves are modelled (offsets in the names).
struct cBonusGameManager : cObject {
    int           count;                 // +0x58  per-world pickup count (Restart sets)
    int           field5c;               // +0x5c  bonus-completed flag (state end branches on)
    int           field60;               // +0x60  story-award event (StateOutro/EndPause branch)
    float         f64;                   // +0x64  (= f68)
    float         f68;                   // +0x68  a distance/threshold (Restart sets)
    float         m_dropTimer;           // +0x6c  [inferred] near-marker drop pacer: StateActive counts it down by
                                         //        dt while the racer is within range of m_markerPos and, on expiry,
                                         //        re-arms it (0.5) and fires slot 30; Begin/Restart zero it
    int           f70;                   // +0x70
    int           f74;                   // +0x74  score (Sandy RemoveMinifigAndUpdateScore bumps)
    int           f78;                   // +0x78  pickup-collected counter (ProcessPickup bumps)
    int           f7c;                   // +0x7c  world/difficulty flag (Restart branches on)
    int           texB;                  // +0x80  HUD texture handle (LoadTextures)
    int           texA;                  // +0x84  HUD texture handle (LoadTextures)
    Vector        m_markerPos;           // +0x88  drop-marker world position (marker spawn sets it; DropPickup aims at it)
    int           f94;                   // +0x94
    // +0x98 the per-world pickup objects and +0xd8 their count, filled by LoadPickups (base 0x00498120 and
    // cSandyBonusGame 0x00498db0) from cObject::GetcObject("pickup<n>") -- hence cObject*. 16 slots: the count
    // sits at exactly 0x98 + 16*4. In the Sandy game these are the waiting minifig passengers.
    cObject      *m_pickups[16];         // +0x98..+0xd7
    int           m_numPickups;          // +0xd8  re-read on every use (never cached by the OG)
    const char   *modelPath;             // +0xdc  pickup model path (each subclass ctor points this)
    cLegoRacer   *racer;                 // +0xe0  the player car (state handlers freeze it)
    cSoundEffect *objRef;                // +0xe4  pickup-collected sound (ProcessPickup StartSound; ShutDownObject removes)
    cSoundEffect *soundRefE8;            // +0xe8  drop-all sound (DropAllPickups StartSound; ShutDownObject removes)
    struct cSoundEffect *soundRefEC;     // +0xec  countdown beep emitter (ShutDownObject stops it; StateActive
                                         //        calls slot 7 then StartSound -- PS2 vcalls +0x24/+0x3c)
    int           m_countdownIdx;        // +0xf0  cursor into the descending countdown table 0x0054934c
                                         //        (StateActive bumps it each time a beep fires)
    cEventList   *eventList;             // +0xf4  intro/outro scripted event (IsRunning gate)
    int           statePhase;            // +0xf8  bonus-game state phase (NotifyBonusHasBeenAwarded sets 6)
    float         stateTimer;            // +0xfc  state timer/accumulator (Notify clears; state handlers add dt)
    cTextString  *textString;            // +0x100 status text (ShutDownObject frees it)
    cOverlay    **hud104;                // +0x104 HUD item (SetUpHUD copies from sBonusGameHUDItems)
    cOverlay     *hud108;                // +0x108 HUD item
    cOverlay    **hud10c;                // +0x10c HUD item
    cOverlay     *hud110;                // +0x110 HUD item
    cOverlay     *hud114;                // +0x114 HUD item
    cOverlay     *m_scoreOverlay;        // +0x118 HUD item: icon next to the score [inferred name]
    cTextString  *m_scoreText;           // +0x11c HUD item: "score/wanted" [inferred name]
    float         m_scoreTextScale;      // +0x120 (InitScoreHUDItems stores *Get(0x46)) [inferred name]
    int           tex124;                // +0x124 HUD item / texture handle (SetUpHUD + FreeTextures)
    int           field128;              // +0x128 (base ctor clears to 0; gates FreeTextures)
    // +0x12c..+0x14b the mini-map cache InitMapHUDItems fills and GetMapDotPosition reads (04.12.2026).
    sPoint        m_mapOrigin;           // +0x12c  HUD position 0x41
    sPoint        m_mapSize;             // +0x134  HUD position 0x42
    float         m_mapMinX;             // +0x13c  terrain GetPmin().x
    float         m_mapMinZ;             // +0x140  terrain GetPmin().z
    float         m_mapInvWidth;         // +0x144  1 / (Pmax.x - Pmin.x)
    float         m_mapInvDepth;         // +0x148  1 / (Pmax.z - Pmin.z)
    int           tex14c;                // +0x14c HUD texture handle (FreeTextures unloads)
    int           tex150;                // +0x150 HUD texture handle (FreeTextures unloads)
    int           tex154;                // +0x154 HUD texture handle (FreeTextures unloads)
    int           field158;              // +0x158 (StateIntro clears; StatePressWhenReady arms readiness)
    // SIZE CORRECTED 2026-07-21: the base ENDS here, at 0x15c. It used to run to 0x208, which made
    // `new <subclass>` allocate 520 bytes for every world. cBonusGameManager::Build (0x00496760) spells the
    // real sizes out -- 0x208 Sandy / 0x168 Arctic / 0x15c Adventurers, Mars, Car Craze -- and the base's own
    // GetObjectSize returns 0x15c. The fields past 0x15c belong to the two big subclasses, and the field
    // USERS agree exactly: f15c/f160/f164 are touched only by ArcticBonusGame.cpp (0x15c+0xc = 0x168), and
    // f1a0/f1a8/f1f8/f1fc/f200/field204 only by SandyBonusGame.cpp (ending at 0x208). Three independent
    // numbers, one split.

    cBonusGameManager();                 // FUN_00496700 (base ctor; REIMPLEMENTED floor)
    // --- virtual table, in exact PC slot order (cObject supplies slots 0..3) ---
    virtual ~cBonusGameManager();        // slot 0  (0x00496750, ??_G at 0x00496730)
    // SLOT METHODS RENAMED TO cObject's PLACEHOLDERS 2026-08-06 (Phase B): cObject now owns slots
    // 0..19, so these must OVERRIDE InitialiseObject/6/7 rather than declare new virtuals -- otherwise they
    // land at slot 20+ and every vcall through the class shifts. The attested names are kept in the
    // comments and on cObject's non-virtual views. See docs/ai/phaseb-loop-prompt.md (Path B).
    virtual void InitialiseObject();             // slot 4  = InitialiseObject 0x00496860
    virtual int  UpdateObject(float dt);     // slot 6  = UpdateObject      0x00496e70 (state dispatcher)
    virtual void ShutDownObject();             // slot 7  = ShutDownObject    0x00496e10
    virtual int  GetObjectSize() { return 0x15c; }        // slot 20 (0x004954a0; ret 0x15c)
    virtual void Begin(int arg);         // slot 21 (0x00496f00) — base reset/start (takes a difficulty arg)
    virtual void Restart();              // slot 22 (0x00497090)
    virtual void QuitBonus(int keepPhase);  // slot 23 (0x004971d0, PS2 0x00314400) -- ATTESTED name.
                                            // This slot and the former non-virtual QuitBonus decl
                                            // below were the SAME ADDRESS declared twice in one header.
    virtual void LoadTextures();         // slot 24 (0x00497f50)
    virtual void FreeTextures();         // slot 25 (0x00498070)
    // Slots 26..30: PS2 __vt__17cBonusGameManager (slot 26 = 0 = pure, 27 DropAllPickups, 28 StaticCollision(float),
    // 30 DropPickup) and the PC base vtable 0x00534574 agree slot for slot: 26 = _purecall 0x0051a08f,
    // 27 = 0x004975b0, 28 = the et 4 hub 0x00403930, 30 = 0x004974f0 (virtualised 2026-12-11).
    virtual void ProcessPickup(void *pickup) = 0;   // slot 26 (Arctic 0x004957d0; Mars/CC/Adventurers ICF 0x004984f0; Sandy empty)
    virtual void DropAllPickups();                  // slot 27 (0x004975b0; cSandyBonusGame overrides 0x00499410)
    virtual void StaticCollision(float /*dt*/) {}       // slot 28 (et 4 hub 0x00403930)
    // Slot 29 NAMED t316. The Arctic vtable slot 29 holds 0x00495830, which the oracle names
    // BonusGameGravity__16cArcticBonusGameFv (found in Arctic Bonus Game.cpp); the BASE vtable's slot 29
    // holds 0x004954b0, the ICF-folded cBonusGameManager::BonusGameGravity() that the other FIVE vtables
    // (base + CC + LOM + Sandy + Adventurers) all point at -- exactly the five compilands LR2.MAP lists a
    // .mwcats_BonusGameGravity__17cBonusGameManagerFv COMDAT copy for. Anchored on slots 28 and 30.
    virtual float BonusGameGravity() { return cMobilePhysics::AccelDueToGravity; }    // slot 29 (0x004954b0; cArcticBonusGame overrides at 0x00495830)
    virtual void DropPickup();                      // slot 30 (0x004974f0)
    virtual int  StateActive(float dt);  // slot 31 (0x004973c0; subclasses override)
    // Slots 32/33/35 NAMED t308 FROM THE VTABLE at 0x00534574, anchored on two already-rowed slots
    // either side (31 = StateActive 0x004973c0, 34 = UpdateCarriedHUDItems 0x00497ee0): the table reads
    // 0x00497c80, 0x00497d80, 0x00497ee0, 0x00498120 for slots 32..35. All four are oracle names from
    // the now-CLOSED Bonus Games Common.cpp set (26/26 rowed).
    virtual void InitCarriedHUDItems();  // slot 32 (0x00497c80)
    virtual void UpdateMapHUDItems();    // slot 33 (0x00497d80; cSandyBonusGame overrides at 0x00498e70)
    // slot 34 (0x00497ee0) — IDENTIFIED 2026-07-21: LR2.MAP UpdateCarriedHUDItems__17cBonusGameManagerFv,
    // body-confirmed against PS2 0x00315490 (two cOverlay loops over the +0x104 array, texA then texB).
    virtual void UpdateCarriedHUDItems();
    virtual void LoadPickups();          // slot 35 (0x00498120; cSandyBonusGame overrides at 0x00498db0)
    // --- non-virtual members ---
    void NotifyBonusHasBeenAwarded();    // FUN_00497280
    void SetUpHUD(sBonusGameHUDItems &items);  // FUN_00497a90
    void PrepareEndState(int textId);          // 0x00497820 (PS2 0x00314bc0)
    // 0x004981d0, 0x95. ORACLE-ATTESTED GetMapDotPosition__17cBonusGameManagerFR6sPointRC6Vector, and
    // the `ret 8` on a __thiscall confirms the two stack args before the body is read. Converts a world
    // position into map-overlay coordinates using the origin/size/reciprocals InitMapHUDItems caches at
    // +0x12c..+0x148.
    void GetMapDotPosition(sPoint &out, const Vector &pos);   // 0x004981d0
    // 0x00498270, 0x28. STATIC: the OG has a bare `ret` with the argument above the frame, i.e. no
    // `this`, matching the oracle's GetNumberOfRacers__17cBonusGameManagerFi.
    static int GetNumberOfRacers(int mode);    // 0x00498270
    void UpdateHUD();                          // 0x00498100 (0x1e; calls slots 33 and 34)
    // 0x00497d20, 0x58. **[inferred, PC-only] -- THIS ADDRESS HAS NO ORACLE NAME.** The Bonus Games
    // Common.cpp oracle set is CLOSED (26/26 rowed) and fully accounted for without it, so it is a
    // PC-only extracted helper, the same class as CheckForNewRecordTime. The name describes the body
    // (sprintf the score into the +0x11c cTextString and show the +0x118 overlay); it is NOT an
    // attestation and must not be laundered into one.
    void UpdateScoreHUDItems();                 // 0x00497d20  (LR2.MAP; PS2 inlines it into UpdateHUD)
    // DropPickup (slot 30) and DropAllPickups (slot 27) are virtual -- declared in the slot list above.
    // RETURNS int, not void: the OG sets EAX to 1 on the record-was-beaten path (mov eax,ebp with
    // ebp=1) and to 0 on the early-out (mov eax,esi with esi=0). PrepareEndState discards it, which is
    // why it read as void. Corrected 2026-08-08 from the body.
    int  CheckForNewRecordTime();                // 0x00497780 [PC-only extracted helper; no PS2 name]
    void InitMapHUDItems();              // FUN_00497b10 (FP floor)
    void InitScoreHUDItems();            // FUN_00497be0
    int  StateIntro(float dt);           // FUN_004972a0 (state handler)
    int  StatePressWhenReady(float dt);  // FUN_00497300 (state handler)
    int  StateEndPause(float dt);        // FUN_004978b0 (state handler)
    int  StateOutro(float dt);           // FUN_004979d0 (state handler)
    int  StatePostAwardMenu(float dt);   // FUN_00497a50 (state handler)
    static cBonusGameManager *Build(int type);  // FUN_00496760 (static factory; PS2 Build(int))
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    void Render();                                 // PS2 0x00312990
    int GetPickupIndex(cGeneralMobile *);                               // LR2.MAP, unused; return type [inferred]
    void StatePostRaceMenu(float);                                      // LR2.MAP, unused; return type [inferred]
};

// Per-world subclasses (each its own PS2 .obj). Ctor installs the vtable + pickup model; dtor is trivial.
// cSandyBonusGame — the only 0x208 bonus game; owns the +0x1a0..+0x207 tail (Build allocates 0x208).
struct cSandyBonusGame       : cBonusGameManager {
    // +0x15c the drop-off markers ("target<n>", LoadPickups), parallel to m_pickups. Their +0x58
    // physics subobject is vcalled for position/orientation (slots 5/7). [inferred] class: a static
    // world object (cObject + cAtomPhysics @+0x58); slots 5/7 are the same on the mobile variant, so the
    // bytes do not discriminate -- TODO confirm from the level data.
    struct cGeneralStatic *m_targets[16];  // +0x15c..+0x19b
    int           _unk19c;               // +0x19c  not read by any reconstructed body
    int           f1a0;                  // +0x1a0
    float         m_subStateTimer;       // +0x1a4  pick-up/drop-off sub-state timer (StatePickingUp/DroppingOff)
    // **float, NOT int -- CORRECTED t304, AND THE OLD SOURCE WAS ALREADY WORKING AROUND IT.**
    // StateDrivingSolo 0x004988d0 does `fld [esi+0x1a8]`, compares it against 0.0f and subtracts dt from
    // it: the stand-up-again countdown. The `int` survived because its only other writers store 0 --
    // except PingThePassengerOutOfTheTaxi, which had to spell 3.0f as `f1a8 = 0x40400000` to get the
    // right bits past the wrong type. **A CAST OR A BIT-PATTERN THAT MAKES A WRONG TYPE WORK ANYWAY IS
    // THE DOCUMENTED FINGERPRINT OF A WRONG TYPE MODEL** -- that literal was the defect announcing itself.
    float         f1a8;                  // +0x1a8  stand-up countdown (seconds)
    cEventList   *m_pickupEvent;         // +0x1ac  "pickup<n>" event list (StateDrivingSolo looks it up)
    cEventList   *m_dropOffEvent;        // +0x1b0  "dropoff<n>" event list (StateDrivingWithPassenger)
    int           m_subState;            // +0x1b4  0 = waiting, 1 = event playing
    int           m_routeState[16];      // +0x1b8..+0x1f7  per route: 0/1 waiting, 2 picked up, 3 delivered
    int           f1f8;                  // +0x1f8
    // **float, NOT int -- CORRECTED t303 FROM THE BYTES.** StateActive 0x00498770 does
    // `fld [esp+4]; fadd [esi+0x1fc]; fst [esi+0x1fc]` and then subtracts a 0.5f period off it: a blink
    // timer, accumulated in the FPU. Restart/Begin could not discriminate -- `f1fc = 0` and
    // `f1fc = 0.0f` are the same immediate store -- so the wrong type survived until a reader appeared.
    float         f1fc;                  // +0x1fc  blink timer (StateActive wraps it every 0.5s)
    int           f200;                  // +0x200
    int           field204;              // +0x204 (the ctor's -1 sentinel)
    cSandyBonusGame();       virtual ~cSandyBonusGame();
    virtual void Begin(int arg);
    virtual void Restart();
    virtual void LoadTextures();
    virtual void ProcessPickup(void *pickup);   // slot 26: PS2 0x3172b0 (8 B, empty); PC folds onto the ret-4 hub 0x00403930
    virtual void DropAllPickups();       // slot 27 override FUN_00499410 (PS2 DropAllPickups__15cSandyBonusGameFv)
    void MakeThePassengerSitDown();      // FUN_00499100 (PS2 MakeThePassengerSitDown__15cSandyBonusGameFv)
    void MakeThePassengerStandUpAgain(); // FUN_00499140 (PS2 MakeThePassengerStandUpAgain__15cSandyBonusGameFv)
    void RemoveMinifigAndUpdateScore();  // FUN_00499280 (PS2 RemoveMinifigAndUpdateScore__15cSandyBonusGameFv)
    // FUN_004992e0 (declared-only; called by DropAllPickups). **SIZE 0x12d (301 bytes) DERIVED 2026-08-14**
    // -- `ret` at 0x0049940c, `90`s to DropAllPickups at 0x00499410. `sub esp,0x24`, ~86 instructions.
    // MAP READ (so the next attempt starts from evidence, not a cold listing): passenger =
    // this->[+0x98 + f1f8*4]; re-enable its collision object (+0x60) via cCollisionSystem::EnableCollisions
    // 0x004b9850; clear flag bit 1 of +0x8 and bit 0 of +0x64; set +0x2e8 = 1; OR 0x40000 into +0x18c; take
    // the taxi node's orientation via slot 6 (+0x18) on (this->[+0xe0])->[+0x1f8] + 0x58 -- it returns a
    // MATRIX, and the body reads +0x4/+0x10/+0x1c = m[1]/m[4]/m[7], COLUMN 1 of the row-major 3x3 (the
    // "up" axis), DOUBLING each with `fadd st0,st0`. **The 0x24 frame is THREE Vectors, not one:** the
    // doubled up-axis, the new position, and a separate constant force {0, 2000.0f, 0} handed to
    // cSkeleton::SetExternalForce 0x004c24b0. Then read the node position (slot 5), add the DOUBLED
    // UP-AXIS component-wise (not the force), push it back (slot 8); finally
    // cAnimMaster::InitAnimIntoSlot("INAIR_LOOP" @0x00543490, 0) and (..., 1) on the passenger's anim
    // master at +0x1e4. **`fadd st0,st0` is a DOUBLING -- write `x + x`, not `x * 2.0f` (14c).**
    // **RECONSTRUCTED AND PARKED 2026-08-14 (tick 14l) at 70.1% skeleton / 70.1% reg-norm / CF 100.0%,
    // 86 vs 88 insns.** base/sp5/rtm all 70.1%, pack/pack5 68.2% -- base pinned. Behaviour is exact; the
    // body is in src/bonusgame/SandyBonusGame.cpp. TWO residuals, both recorded so a re-attempt starts
    // here rather than re-deriving:
    //   (1) THE COPIES GO THROUGH THE WRONG UNIT. The OG copies m[4] and m[7] into the local with the FP
    //       stack (`fld [eax+0x10]; fstp [S+0x14]`); VC6 here uses integer registers (`mov ecx,[eax+0x10];
    //       mov [S+0x14],ecx`). Same instruction COUNT, different unit, and it cascades through the whole
    //       vector block. Three source spellings were measured (see the .cpp comment) -- adjacent
    //       statements 70.1%, flag/force hoisted between copies and doubles 70.1% (identical output),
    //       float temporaries 59.8% AND the frame grew to 0x2c. Nothing flipped the unit choice.
    //   (2) The `+0xc` flag clear lands in ECX (`and ecx,imm8`, 3 bytes) where the OG uses EAX
    //       (`and al,0xfe`, 2 bytes -- the AL-specific encoding). Pure register allocation; writing it as
    //       the cSandyStandView bitfield (which is what MakeThePassengerStandUpAgain uses) did NOT change
    //       it. Likely to resolve on its own once (1) does.
    void PingThePassengerOutOfTheTaxi(); // FUN_004992e0
    void PutThePassengerInTheTaxi();     // 0x00498fe0
    // 0x00499450 (vtable slot 12; PS2 0x3171c0) -- draw the overhead marker above the held passenger.
    void Render();                       // 0x00499450
    // 0x00498770, 0x14a (slot 31, overriding cBonusGameManager::StateActive). ORDER/CALL-TREE ATTESTED
    // t302: its jump table dispatches [+0x200] to 0x004988d0 / 0x00498a70 / 0x00498b60 / 0x00498c80,
    // which are LR2.MAP's four handlers nested under StateActive__15cSandyBonusGameFf -- three of them
    // already rowed at exactly those addresses.
    virtual int  StateActive(float dt);
    // 0x004988d0, 0x195 -- switch arm 0, and the oracle nests MakeThePassengerStandUpAgain under it
    // while the body calls 0x00499140, already byte-DONE under that name.
    void StateDrivingSolo(float dt);           // 0x004988d0
    // 0x00498db0, 0xbe. Builds the three parallel route arrays (+0x98 minifigs, +0x15c drop-off
    // markers, +0x1b8 state) by looking up "pickup<n>"/"target<n>" until the first lookup fails; the
    // failure is what sets the +0xd8 count. IDENTIFIED t305 by enumerating the oracle set.
    virtual void LoadPickups();                // 0x00498db0 -- OVERRIDES base slot 35 (0x00498120)
    // 0x00498e70, 0x169 -- OVERRIDES base slot 33 (0x00497d80). Same shape as the base, but keyed on
    // the +0x1b8 per-route state rather than the pickup's own +0x180.
    virtual void UpdateMapHUDItems();          // 0x00498e70
    void StateDrivingWithPassenger(float dt);  // 0x00498a70 (PS2 0x316480)
    void StatePickingUp(float dt);             // 0x00498b60 (PS2 0x003165a0)
    void StateDroppingOff(float dt);           // 0x00498c80 (PS2 0x003166f0)
    // 0x004991c0. NAMED t305 BY ELIMINATION OVER A CLOSED SET: LR2.MAP nests exactly two functions
    // under StateDroppingOff, the other (RemoveMinifigAndUpdateScore) is already rowed at 0x00499280,
    // and this is the only other unnamed function StateDroppingOff calls. The body agrees -- it indexes
    // the +0x15c DROP-OFF MARKER array, not the taxi. Was the placeholder `Fn4991c0`.
    void PutThePassengerByTheStopSign();       // 0x004991c0
        // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    void StaticCollision(float dt);                // PS2 0x003172c0
}; // 0x00534780
LR2_CHECK((unsigned)&((cBonusGameManager *)0)->m_numPickups == 0xd8);
LR2_CHECK((unsigned)&((cSandyBonusGame *)0)->m_targets == 0x15c);
LR2_CHECK((unsigned)&((cSandyBonusGame *)0)->m_subStateTimer == 0x1a4);
LR2_CHECK((unsigned)&((cSandyBonusGame *)0)->m_routeState == 0x1b8);
LR2_CHECK((unsigned)&((cSandyBonusGame *)0)->f1f8 == 0x1f8);
LR2_CHECK(sizeof(cSandyBonusGame) == 0x208);
// cArcticBonusGame — 0x168: the base plus three gravity/pickup scalars (Build allocates 0x168).
struct cArcticBonusGame      : cBonusGameManager {
    float         f15c;                // +0x15c (Restart sets it from the global @0x5790cc)
    // **RETYPED int -> float t317 FROM THE BYTES.** StateActive 0x00495850 does `fadd [esi+0x160]` and
    // `fcomp` against it: an outro timer that accumulates dt. It was typed int only because the sole
    // writer known at the time (ProcessPickup) stores a ZERO into it -- the untyped-field fingerprint.
    // Casting at the use site instead would be the "a cast that makes a wrong type work anyway" smell.
    float         f160;                  // +0x160 outro timer (ProcessPickup clears on full)
    int           f164;                  // +0x164 outro step: 0 = show message, 1 = wait, 2 = done
    cArcticBonusGame();      virtual ~cArcticBonusGame();
    // IDENTIFIED t318, DELIBERATELY NOT DECLARED: LR2.MAP carries `Reset__16cArcticBonusGameFv (Arctic
    // Bonus Game.cpp)` in the ADDRESS-LESS symbol list (and as a .mwcats_ COMDAT), so it has NO .text
    // entry on either platform -- inlined away. `Fv` = NO PARAMETERS and it holds no vtable slot, so it
    // is a non-virtual nullary helper; Begin(int) and Restart() both end in the SAME five statements and
    // that shared tail IS this function. The difficulty branch above it cannot belong to it -- Begin
    // tests its ARG where Restart tests f7c.
    // ⛔ **EXTRACTING IT INTO A REAL void Reset() WAS MEASURED AND BROKE BOTH BYTE-DONE CALLERS**
    // (Begin 0x004956d0 +7 instructions, Restart 0x00495730 +6). The block stays OPEN-CODED in both.
    // A NAME THAT IS RIGHT DOES NOT MAKE THE REFACTOR THAT EXPRESSES IT BYTE-NEUTRAL.
    virtual void Begin(int arg); virtual void Restart(); virtual void LoadTextures(); virtual void ProcessPickup(void *pickup);
    // slot 29 override (0x00495830) -- scales the base gravity by GravityMultiplier[f78], i.e. by how
    // many pickups are currently held.
    virtual float BonusGameGravity();
    virtual int   StateActive(float dt); // slot 31 override (0x00495850) -- Arctic round clock + outro
}; // 0x005343dc
struct cAdventurersBonusGame : cBonusGameManager { cAdventurersBonusGame(); virtual ~cAdventurersBonusGame();
    virtual void Begin(int arg); virtual void Restart(); virtual void LoadTextures();
    virtual void ProcessPickup(void *pickup); }; // 0x00534334 (slot 26 ICF-folded with Mars/CC onto 0x004984f0)
struct cCarCrazeBonusGame    : cBonusGameManager { cCarCrazeBonusGame();    virtual ~cCarCrazeBonusGame();
    virtual void Begin(int arg); virtual void Restart(); virtual void LoadTextures();
    virtual void ProcessPickup(void *pickup); }; // 0x00534610 (slot 26 ICF-folded with Mars/Adventurers onto 0x004984f0)
struct cMarsBonusGame        : cBonusGameManager { cMarsBonusGame();        virtual ~cMarsBonusGame();
    virtual void Begin(int arg); virtual void Restart(); virtual void LoadTextures(); virtual void ProcessPickup(void *pickup); }; // 0x005346ac

#endif // BONUSGAMES_H
