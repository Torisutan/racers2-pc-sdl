// Bonus Games Common.cpp — cBonusGameManager, the shared base for the per-world bonus games.
// See include/BonusGames.h for the anchor + PS2 vtable map. PS2 cBonusGameManager::__vt @0x0039ef90.
// Backend base.

#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "PortableMaths.h"
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 -- the canonical getter
#include "CmdLine.h"
#include "BonusGames.h"
#include "BonusGamePickups.h"   // cBonusPickup : cGeneralMobile -- SetPosition (cMobilePhysics slot 8), momentum/velocity
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "InitSoundEffect.h"   // sInitSoundEffect
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt01_534564 = 0.01f;   // 0x00534564
static const float g_pt5_53456c = 0.5f;   // 0x0053456c
#include "BonusGamesCommon.h"   // TimeGateValues + the intro-script name strings

float TimeGateValues[21] = {   // 0x0054934c
    30.0f, 25.0f, 20.0f,
    15.0f, 13.0f, 11.0f,
    9.0f, 7.0f, 5.0f,
    4.0f, 3.0f, 2.5f,
    2.0f, 1.66f, 1.33f,
    1.0f, 0.75f, 0.5f,
    0.25f, 0.0f, -1.0f,
};

// Every bonus game manager is built from the same spawn record.
const float BonusFadeTime = 1.0f;       // 0x00534558  [inferred]
const float BonusEndPauseTime = 5.0f;   // 0x0053455c  [inferred]
const float BonusAwardPauseTime = 3.0f; // 0x00534560  [inferred]
const float BonusDropSpeed = 10.0f;     // 0x00534570  [inferred]

static sInitCObject init(2, String24("NoName"), String24(""));   // 0x00578218

// Tints of the three kinds of dot on the bonus game's map: all opaque white. Names from LR2.MAP.
static const sPoint MAP_DOT_SIZE(0.02f, 0.026666665f);      // 0x005784a8
static const cBGRA PLAYER_DOT_COLOUR(255, 255, 255, 255);   // 0x00578254
static const cBGRA PICKUP_DOT_COLOUR(255, 255, 255, 255);   // 0x00578498
static const cBGRA TARGET_DOT_COLOUR(255, 255, 255, 255);   // 0x0057849c
// cBonusGameManager::cBonusGameManager()  (OG FUN_00496700, 0x2f) -- construct the cObject grand-base with
// type tag eObjType(9)==0x900, the sInitCObject blob @0x578218 and a null cAtomPhysics*, then clear field128
// and install the manager vtable. eObjType(9) is materialised in-place in cObject's first arg slot (9<<8).
cBonusGameManager::cBonusGameManager()
    : cObject(9, &init, 0)
    , field128(0)   // 20r: tried in the MEM-INITIALIZER LIST to see whether it precedes the vptr store
{
}

// cBonusGameManager::~cBonusGameManager()  (OG FUN_00496750, 0xb) -- trivial base dtor: reset the vptr to the
// manager vtable (0x00534574), then tail-chain to the grand-base dtor (FUN_004a2ed0).
cBonusGameManager::~cBonusGameManager()
{
}

// cBonusGameManager::InitialiseObject()  (OG 0x00496860, 0x576 bytes; PS2 0x003138b0, slot 4) -- make the status text
// in the middle of the screen and register the three sounds of the bonus games.
void cBonusGameManager::InitialiseObject()
{
    if (!m_State.flag23) {
        sTextStringProps props;
        textString = gOverlayManager.GetTextString(props, -1);
        textString->SetPosition(sPoint(0.5f, 0.5f), -1);
        textString->SetFont(*gTheGameManager.m_fontMgr->m_fonts[1]);

        static sInitSoundEffect scoreInit("BONUS_SCORE", "game data\\sounds\\common\\checkpt.vag", "noname", 1);
        static sInitSoundEffect guardInit("BONUS_GUARD", "game data\\sounds\\weapons\\ststeal.vag", "noname", 1);
        static sInitSoundEffect warnInit("TIMER_WARN", "game data\\sounds\\common\\timeout.vag", "noname", 1);
        scoreInit.m_flagsD8 = 0;
        guardInit.m_flagsD8 = 0;
        warnInit.m_flagsD8 = 0;

        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
        sound->SfxAddSound(&scoreInit, this, 0);
        sound->SfxAddSound(&guardInit, this, 0);
        sound->SfxAddSound(&warnInit, this, 0);
        objRef = sound->SfxGetSound(this, &String24("BONUS_SCORE"));
        soundRefE8 = sound->SfxGetSound(this, &String24("BONUS_GUARD"));
        soundRefEC = sound->SfxGetSound(this, &String24("TIMER_WARN"));
    }
    cObject::InitialiseObject();
    statePhase = 8;
}

// cBonusGameManager::NotifyBonusHasBeenAwarded()  (OG FUN_00497280, 0x1f) -- flag the award: enter state phase
// 6 (award/post-award), reset the state timer, then refresh the HUD's car-upgrade icons via the global cHUD
// singleton (tail-call cHUDManager::NotifyBonusHasBeenAwarded, 0x00433130 -- RE-ATTRIBUTED 2026-08-01
// from the invented `cHUD::SetUpCarUpgrades`; see include/Hud.h). PS2 twin @0x3144e0 inlines that scan.
void cBonusGameManager::NotifyBonusHasBeenAwarded()
{
    statePhase = 6;
    stateTimer = 0.0f;
    gTheGameManager.m_hudMgr->NotifyBonusHasBeenAwarded();
}

// cBonusGameManager::FreeTextures()  (OG FUN_00498070, 0x87) -- release the six HUD textures back to the
// renderer (map dot, score digits, carried icons, texA/texB, and the +0x124 handle), but only once they have
// been loaded (field128 != 0 gate). PS2 twin @0x3156c0 -- identical six-handle sequence. Uses the renderer
// singleton *(cRenderer**)0x549dfc; each UnloadTexture(handle, 1) frees one handle.
void cBonusGameManager::FreeTextures()
{
    if (field128 != 0) {
        gpRenderer->UnloadTexture(tex14c, 1);
        gpRenderer->UnloadTexture(tex150, 1);
        gpRenderer->UnloadTexture(tex154, 1);
        gpRenderer->UnloadTexture(texA, 1);
        gpRenderer->UnloadTexture(texB, 1);
        gpRenderer->UnloadTexture(tex124, 1);
    }
}

// cBonusGameManager::InitScoreHUDItems()  (OG FUN_00497be0, 0x94; PS2 @0x315100) -- wire up the score/carried HUD
// widgets from the HUD position table (g_hudManager->hudPositions, ids 0x43..0x46): configure the +0x11c widget (element 0x45,
// a config value, mode 4), stash element 0x46, and point the +0x118 widget at elements 0x43/0x44 and the score
// texture (texA). Helper setters keep FUN_ local names (no PS2 symbols recovered for them).
void cBonusGameManager::InitScoreHUDItems()
{
    cHUDManager *hud = gTheGameManager.m_hudMgr;
    m_scoreText->SetPosition(*(const sPoint *)hud->hudPositions.GetHUDPosition(0x45), -1);
    m_scoreText->SetFont(*gTheGameManager.m_fontMgr->m_fonts[3]);
    m_scoreText->SetLayer(4);
    m_scoreTextScale = *(float *)hud->hudPositions.GetHUDPosition(0x46);
    m_scoreOverlay->SetPosition(*(const sPoint *)hud->hudPositions.GetHUDPosition(0x43));
    m_scoreOverlay->SetSize(*(const sPoint *)hud->hudPositions.GetHUDPosition(0x44));
    m_scoreOverlay->SetTexturePage(texA);
}

// cBonusGameManager::SetUpHUD(items)  (OG FUN_00497a90, 0x6f; PS2 @0x314f60) -- install the shared HUD: copy the
// eight HUD descriptor slots into the manager (the +0x108 slot is stored out of order, matching the OG), then
// load the HUD textures (virtual LoadTextures), lay out the map + score HUD items, and run the per-world HUD
// hook (virtual slot 32).
void cBonusGameManager::SetUpHUD(sBonusGameHUDItems &items)
{
    hud104 = items.f0;
    hud10c = items.f8;
    hud110 = items.fc;
    hud114 = items.f10;
    m_scoreOverlay = items.f14;
    m_scoreText = items.f18;
    hud108 = items.f4;
    tex124 = items.f1c;
    LoadTextures();
    InitMapHUDItems();
    InitScoreHUDItems();
    InitCarriedHUDItems();   // was `vslot32()`; slot 32 NAMED t308 from the vtable at 0x00534574
}

// cBonusGameManager::UpdateObject(dt)  (OG FUN_00496e70, 0x63; PS2 UpdateObject(float)@0x314050) -- the per-frame
// state dispatcher (vtable slot 6): route to the handler for the current statePhase. Phase 2 (Active) is the one
// virtual leg so each world's subclass can override the gameplay; the rest are shared non-virtual handlers.
// Phases 5 and 7 fall through to the default (no-op, return 0).
int cBonusGameManager::UpdateObject(float dt)   // = UpdateObject (cObject vtable slot 6)
{
    switch (statePhase) {
    case 0:  return StateIntro(dt);
    case 1:  return StatePressWhenReady(dt);
    case 2:  return StateActive(dt);
    case 3:  return StateEndPause(dt);
    case 4:  return StateOutro(dt);
    case 5:  return 0;
    case 6:  return StatePostAwardMenu(dt);
    case 7:  return 0;
    default: return 0;
    }
}

// cBonusGameManager::ShutDownObject()  (OG FUN_00496e10, 0x54; PS2 @0x313fc0) -- teardown (vtable slot 7): run the
// cObject base teardown, stop the three sound emitters through the sound system (slot 0x3c), release the status
// text string, and free the HUD textures (virtual FreeTextures, slot 25).
void cBonusGameManager::ShutDownObject()   // = ShutDownObject (cObject vtable slot 7)
{
    cObject::ShutDownObject();
    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
    snd->SfxRemoveSound((cSoundEffect *)soundRefEC);
    snd->SfxRemoveSound(soundRefE8);
    snd->SfxRemoveSound(objRef);
    textString->Free();
    FreeTextures();
}

// cBonusGameManager::StateIntro(dt)  (OG FUN_004972a0, 0x54; PS2 @0x314500) -- the intro state: while the intro
// event list is still running, wait; once it stops, enter phase 1 (press-when-ready), clear the readiness
// latch (+0x158), freeze the player car and start the intro NPC prompt (npcType 0, textType 4). Returns 1 the
// frame the intro completes, else 0. `dt` is unused (the state ignores it). The +0x158 clear reuses the eax
// register that already holds the (zero) IsRunning result inside the taken branch.
int cBonusGameManager::StateIntro(float dt)
{
    if (eventList->IsRunning() == 0) {
        statePhase = 1;
        field158 = 0;
        racer->FreezePlayer(1);
        gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)4, -1.0f, 0);   // public entry FUN_0045faf0
        return 1;
    }
    return 0;
}

// Used by StatePressWhenReady.
#include "ControlInterface.h"   // cControlInterface (ReadController 0x004b8250, PS2-attested)  // 0x004b8250
// g_controlInterface (0x0054a330) is declared in GameControl.h (included above).
#include "InputManager.h"   // g_inputManager @0x00549e80 (cInputManager: Reset/Initialise/GetDevice virtuals)


// cBonusGameManager::StatePressWhenReady(dt)  (OG FUN_00497300, 0xbe bytes) -- phase 1: poll the
// controller (zeroed 4-byte buffer). With NO input, arm the readiness latch (+0x158=1) the first such frame.
// Once armed, the first frame WITH input fires: play music 3, reset the input manager,
// go to phase 2 (Active), unfreeze the player and clear the NPC prompt. `dt` is unused.
int cBonusGameManager::StatePressWhenReady(float dt)
{
    cControlData data;
    g_controlInterface->ReadController(racer, &data, 0, 1);
    unsigned pressed = data.GetButtons();
    if (!pressed && !field158) {
        field158 = 1;
        return 1;
    }
    if (pressed && field158) {
        gTheGameManager.PlayMusic(3, 1);
        g_inputManager->Reset(1);
        statePhase = 2;
        racer->FreezePlayer(0);
        gTheGameManager.m_npcTextMgr->RemoveNPCText();
        return 1;
    }
    return 0;
}

// cBonusGameManager::StateOutro(dt)  (OG FUN_004979d0, 0x80; PS2 @0x314e60) -- the outro state: once the outro
// event finishes, lock the player's controls (SetIgnoreControllerInputs + the racer's control-lock vtable slot),
// then open the correct end menu: the summary/quit menu (0x30, phase 5) when the bonus was both completed
// (field5c) and story-relevant (field60), otherwise the plain quit menu (0x29, phase 7). `dt` is unused.
int cBonusGameManager::StateOutro(float dt)
{
    if (eventList->IsRunning() == 0) {
        racer->SetIgnoreControllerInputs(1);
        racer->StopPlayerMoving(1);   // control-lock: primary vtable slot 29 (+0x74)
        if (field5c != 0 && field60 != 0) {
            statePhase = 5;
            gTheGameManager.m_secondaryMgr->StartMenu(0x30);
            return 1;
        }
        gTheGameManager.m_secondaryMgr->StartMenu(0x29);
        statePhase = 7;
        return 1;
    }
    return 0;
}

// cBonusGameManager::StatePostAwardMenu(dt)  (OG FUN_00497a50, 0x40; PS2 @0x314f00) -- the final state: hold
// for three seconds after the award menu, then re-open the quit/summary menu (eMenuType 0x29) and advance to
// phase 7 (done). stateTimer accumulates dt; the store-and-compare keeps the summed value in the FPU.
int cBonusGameManager::StatePostAwardMenu(float dt)
{
    stateTimer = dt + stateTimer;
    if (stateTimer > BonusAwardPauseTime) {
        gTheGameManager.m_secondaryMgr->StartMenu(0x29);
        statePhase = 7;
    }
    return 1;
}

// cBonusGameManager::Build(int)  (OG 0x00496760, 0xe6 bytes; PS2 Build(int)) -- the static per-world factory:
// allocate and construct the bonus game for `type` (0 Sandy 0x208 / 1 Arctic 0x168 / 2 Adventurers 0x15c /
// 3 Mars 0x15c / anything else Car Craze 0x15c), then run its InitialiseObject (vtable slot 4, +0x10) and
// return it. A failed allocation leaves a null object and still takes the shared vcall tail, which is MSVC's
// standard `new T` null-check codegen (the five cases cross-jump into one).
// (Reconstructed from the OG after the original definition was lost to a bad in-place edit; each case's class
// is pinned by its CTOR ADDRESS + object size, both of which the OG spells out.)
cBonusGameManager *cBonusGameManager::Build(int type)
{
    cBonusGameManager *obj;
    switch (type) {
    case 0:  obj = new cSandyBonusGame;       break;   // ctor 0x004985e0, sizeof 0x208
    case 1:  obj = new cArcticBonusGame;      break;   // ctor 0x00495680, sizeof 0x168
    case 2:  obj = new cAdventurersBonusGame; break;   // ctor 0x00495480, sizeof 0x15c
    case 3:  obj = new cMarsBonusGame;        break;   // ctor 0x00498420, sizeof 0x15c
    default: obj = new cCarCrazeBonusGame;    break;   // ctor 0x004982c0, sizeof 0x15c
    }
    obj->InitialiseObject();   // = InitialiseObject, VIRTUAL slot 4 -- the OG vcalls it (`mov eax,[esi]; call
                       // [eax+16]`), so it must go through the slot, not cObject's non-virtual view.
    return obj;
}

// cBonusGameManager::UpdateCarriedHUDItems()  (OG 0x00497ee0, 0x6c bytes; PS2 0x00315490) -- vtable slot 34.
// Re-page the carried-pickup HUD row: the first f78 (collected) icons get the "full" texture page (texA), the
// remaining ones up to f70 (total) get the "empty" page (texB); every icon is made visible either way. The
// icon array is a cOverlay* table behind +0x104. Body-confirmed vs PS2 0x315490: same two loops, same bounds,
// same texture-page fields, same SetVisibility(1) on both legs.
// NOTE the OG re-reads BOTH the array base (+0x104) and the loop bound (+0x78 / +0x70) on every iteration, so
// neither is hoisted into a local here.
void cBonusGameManager::UpdateCarriedHUDItems()
{
    int i;
    for (i = 0; i < f78; i++) {
        cOverlay *o = hud104[i];
        o->SetVisibility(1);
        o->SetTexturePage(texA);
    }
    for (i = f78; i < f70; i++) {
        cOverlay *o = hud104[i];
        o->SetVisibility(1);
        o->SetTexturePage(texB);
    }
}

// cBonusGameManager::LoadTextures()  (OG 0x00497f50, 0x113 bytes; PS2 0x00315560) -- vtable slot 24. Load the
// three shared bonus-game HUD textures, then style the fixed widgets: the arrow (+0x110) and the target
// (+0x114) get one colour/size/page each, and the 16-entry pickup-icon array behind +0x10c is styled and
// hidden. Finally mark the textures loaded (+0x128 = 1, the flag FreeTextures gates on).
// Body-confirmed vs PS2 0x315560: same three texture paths in the same order into +0x14c/+0x150/+0x154, same
// per-widget calls, same 16-iteration array loop, same trailing flag. The PS2 twin counts the loop with a
// separate index; the PC OG walks a BYTE offset (0,4,..,0x3c) and re-reads the array base each iteration --
// which a plain indexed loop over the icon array emits (an explicit `off / 4` index does NOT, 89.7%).
void cBonusGameManager::LoadTextures()
{
    tex14c = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\arrow.tga", 0, -1, 1, 1);
    tex150 = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\pickup.tga", 0, -1, 1, 1);
    tex154 = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\target.tga", 0, -1, 1, 1);
    hud110->SetColour(PLAYER_DOT_COLOUR);
    hud110->SetSize(MAP_DOT_SIZE);
    hud110->SetTexturePage(tex14c);
    hud114->SetColour(TARGET_DOT_COLOUR);
    hud114->SetSize(MAP_DOT_SIZE);
    hud114->SetTexturePage(tex154);
    for (int i = 0; i < 16; i++) {
        cOverlay *o = hud10c[i];
        o->SetColour(PICKUP_DOT_COLOUR);
        o->SetSize(MAP_DOT_SIZE);
        o->SetTexturePage(tex150);
        o->SetVisibility(0);
    }
    field128 = 1;
}

#include "StoryControl.h"   // cStoryManager spine (NotifyBonusGameWon 0x004114a0)
// g_storyMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cBonusGameManager::StateEndPause(dt)  (OG 0x004978b0, 0x120 bytes; PS2 0x00314d00) -- state phase 3: hold for
// five seconds while the status text blinks at 3 Hz, then decide how the bonus game ends. During an adventure
// session (the story block behind gpRaceData +4) pick the outro event: a win first notifies the story
// manager (a zero result means the win awarded nothing, so no event), a loss always uses "bonus_lose". With an
// event, activate it on the player and go to phase 4 (outro); otherwise open the summary menu (0x30, phase 5)
// when the game was both completed and story-relevant -- also locking the player's controls -- or the plain
// quit menu (0x29, phase 7). The status text is hidden on every exit.
// Body-confirmed vs PS2 0x314d00: same timer/threshold, same blink, same branch tree, same menus and phases.
// The two event names were READ from the exe: 0x005494b4 = "bonus_win", 0x005494a8 = "bonus_lose"; the two
// float constants likewise (0x0053455c = 5.0f, 0x0052f440 = 3.0f).

int cBonusGameManager::StateEndPause(float dt)
{
    stateTimer += dt;
    if (stateTimer < BonusEndPauseTime) {
        textString->SetVisibility(((int)(stateTimer * 3.0f)) & 1);
        return 1;
    }
    eventList = 0;
    if (gpRaceData->m_storyActive != 0) {
        if (field5c != 0) {
            field60 = gTheGameManager.m_storyMgr->NotifyBonusGameWon();
            if (field60 != 0)
                eventList = cEventList::GetEventList("bonus_win");
        } else {
            eventList = cEventList::GetEventList("bonus_lose");
        }
    }
    if (eventList != 0) {
        eventList->Activate(racer, 1);
        statePhase = 4;
    } else if (field5c != 0 && field60 != 0) {
        statePhase = 5;
        gTheGameManager.m_secondaryMgr->StartMenu(0x30);
        racer->SetIgnoreControllerInputs(1);
        racer->StopPlayerMoving(1);
    } else {
        gTheGameManager.m_secondaryMgr->StartMenu(0x29);
        statePhase = 7;
    }
    textString->SetVisibility(0);
    return 1;
}

// cBonusGameManager::PrepareEndState(int)  (OG 0x00497820, 0x88 bytes; PS2 0x00314bc0) — enter the
// end-of-bonus state: if the bonus was completed (@+0x5c == 1) record a possible new best time, set the
// state phase to 3, show `textId` centred (0.5, 0.5) in the status text string @+0x100, reset the state
// timer, and lock the player car out of controller input (both the direct call and the vtable slot-29
// control lock) before pinging the global object @0x549e80.
// The PS2 keeps the best-time compare-and-store INLINE at the head of this function; the PC build
// extracted it into 0x00497780, which has no PS2 name of its own. Body-confirmed vs PS2 0x314bc0
// (PS2 racer slot +0x7c == PC +0x74, the documented PS2 slot = PC + 8).
#include "Foyer.h"                    // cFadeHost / cFader + g_fadeHost @0x005544a0 (fader @+0x58, DoFade 0x00478dd0)
#include "SecondaryEffectsManager.h"   // cSecondaryEffectsManager::m_effect (+0x58) -> cEffectScreenFades
#include "SoundEffect.h"              // cSoundEffect: SetPitch(float) / StartSound (slot 13) on the +0xec emitter
#include "ScreenFades.h"             // cEffectScreenFades::ScreenFade(int,float) 0x00478dd0 (PS2 ScreenFade__18cEffectScreenFadesFif)

// The fade time is a named constant of this file, BonusFadeTime: retail loads it from 0x00534558.

// Begin/Restart reach the sound system through cSoundInterface (slot 11 MasterPauseSounds, slot 20 vp20(int):
// PS2 Restart vcalls +0x58 with 2) and the HUD through cHUDManager 0x00433050 (declared in Hud.h, placeholder
// name there; PS2 Restart calls GetHUDForRacer__11cHUDManagerFP10cLegoRacer at this point -- see Hud.h note).

// The intro-script names Begin picks between, and the "/script" command-line override. Declared as extern
// arrays (the GameControl.cpp precedent) so this TU pushes the OG's own .rdata addresses rather than
// emitting duplicate literals. Declared in BonusGamesCommon.h.


// cBonusGameManager::Begin(int)  (OG 0x00496f00, 0x182 bytes; PS2 Begin__17cBonusGameManagerFi @0x314110)
// -- vtable slot 21. Start a bonus-game run: fade in, pause the music channel, clear the per-run counters,
// record the difficulty/world arg, re-acquire the player car from the race session, point the HUD at it,
// activate its camera and freeze it, then resolve the intro script -- "bonus_intro_1" or "bonus_intro_2"
// by the arg, overridden by the "-script" command line if one is set. With a script, activate it; without
// one, fall straight through to the NPC-text prompt and arm the phase. Finally reset the frame pacer.
void cBonusGameManager::Begin(int arg)
{
    float fadeTime = BonusFadeTime;
    gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(2, fadeTime);
    cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
    stateTimer = 0.0f;
    m_dropTimer = 0.0f;
    f74 = 0;
    f78 = 0;
    f7c = arg;
    field60 = 0;
    m_countdownIdx = 0;
    racer = gpRaceData->m_racers[0];
    gTheGameManager.m_hudMgr->StartHUDOfMode7(racer);
    racer->m_camera->SetCameraActive();
    racer->FreezePlayer(1);

    if (gpRaceData->m_storyActive != 0) {
        char *name = "bonus_intro_2";
        if (arg == 0)
            name = "bonus_intro_1";
        eventList = cEventList::GetEventList(name);
    } else {
        eventList = 0;
    }

    char buf[0x20];
    if (CmdLine_HasArg("/script")) {
        CmdLine_GetArgValue("/script", buf, 0x1f);
        eventList = cEventList::GetEventList(buf);
    }

    if (eventList != 0) {
        eventList->Activate(racer, 1);
        statePhase = 0;
    } else {
        gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)4, -1.0f, 0);
        statePhase = 1;
        racer->FreezePlayer(1);
        field158 = 0;
    }

    cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
}

// cBonusGameManager::Restart()  (OG 0x00497090, 0x132 bytes; PS2 0x00314290, 364B) -- vtable slot 22.
// ATTESTED by both-ends bracketing: PC Begin(int) 0x00496f00 -> [this] -> QuitBonus(int) 0x004971d0
// mirrors PS2 Begin 0x00314110 -> Restart 0x00314290 -> QuitBonus 0x00314400.
//
// Tear the current run down and start it again: stop the music, clear every HUD, fade in, reset the
// per-run counters, re-acquire the player car from the race-data session, re-activate its camera and
// freeze it, reset the frame pacer, reinitialise the object managers, rebuild the HUD, replay the
// intro prompt, then unpause the sound system.
//
// `racer` (+0xe0) is RE-READ before each of the three uses that follow a call -- the calls clobber the
// register, and the OG reloads rather than spilling. Do not hoist it into a local.
void cBonusGameManager::Restart()
{
    gTheGameManager.StopMusic();
    gTheGameManager.m_hudMgr->ClearAllHUDs();
    float fadeTime = BonusFadeTime;
    gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(2, fadeTime);
    cSoundInterface::GetSoundSystem(1)->FlushCache(2);
    stateTimer = 0.0f;
    m_dropTimer = 0.0f;
    f74 = 0;
    f78 = 0;
    field60 = 0;
    m_countdownIdx = 0;
    racer = gpRaceData->m_racers[0];
    gTheGameManager.m_hudMgr->StartHUDOfMode7(racer);
    racer->m_camera->SetCameraActive();
    racer->FreezePlayer(1);
    cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
    gTheGameManager.ReinitialiseObjectsAndManagers();
    InitMapHUDItems();
    InitScoreHUDItems();
    InitCarriedHUDItems();   // was `vslot32()`; slot 32 NAMED t308 from the vtable at 0x00534574
    gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)4, -1.0f, 0);
    statePhase = 1;
    field158 = 0;
    racer->FreezePlayer(1);
    cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
}

// cBonusGameManager::CheckForNewRecordTime()  (OG 0x00497780, 0xa0 bytes) -- the compare-and-store block
// the PS2 keeps INLINE at the head of PrepareEndState; the PC build extracted it, so it has no PS2 name.
//
// elapsed = +0x68 minus +0x64. Store it iff there is no record yet (the stored time compares < 0) or we
// beat it. Returns 1 when the record was written, 0 otherwise -- PrepareEndState discards the result.
//
// The stored time arrives as [eax+0x14] loaded into an INT register and pushed to the stack before
// `fld` reads it back: float bits carried in an integer register, NOT a conversion.
int cBonusGameManager::CheckForNewRecordTime()
{
    // SINGLE EXIT with a result variable, not two `return` statements: the OG zeroes the result register
    // in the PROLOGUE (`xor esi,esi`, before the first call) and loads 1 into a SECOND register inside the
    // taken block (`mov ebp,1`), then falls into one shared `mov eax,<reg> / pop / add esp / ret` tail.
    int result = 0;
    // The world index is RE-READ from gpRaceData at BOTH call sites (`mov edx,[gpRaceData] / mov ecx,[edx+0xc]`
    // appears a second time inside the record block) -- do NOT hoist it into a local.
    sBestTime *best = gpGameData->m_bestTimes
                          .GetBestBonusTime(gpRaceData->m_world, f7c);
    // best->time is COPIED into a stack slot through an integer register (`mov ecx,[eax+0x14] /
    // mov [esp+8],ecx`) and both the fld and the fcom read THAT SLOT -- i.e. a local float, not two
    // direct memory reads. (MSVC copies a 4-byte float local via an int register.)
    float bestTime = best->time;
    float elapsed = f68 - f64;
    // The OG tests "no record yet" FIRST and jumps FORWARD into the record path on it, then falls
    // through to the beaten-the-record test -- i.e. the positive form below, not a combined early return.
    if (bestTime < 0.0f || elapsed < bestTime) {
        // Exactly 20 bytes are copied (mov ecx,5 / rep movsd) -- the holderName array only, NOT the whole
        // 0x18-byte sBestTime -- and `time` is written separately. A fixed-count rep movsd means a struct
        // assignment with a compile-time size, so model the name block as its own 20-byte type.
        // `result = 1` is the FIRST statement in the block, not the last: the OG sets it before the
        // rep-movsd (`mov ebp,1` precedes the copy) and therefore has to keep it in a CALLEE-SAVED
        // register across the SetBestBonusTime call (push ebp ... mov eax,ebp / pop ebp). Assigning it
        // at the bottom instead collapses to a plain `mov eax,1` in the tail.
        result = 1;
        sBestTime t(gpGameData->m_names[0], elapsed);   // the 20-byte player-1 name, then the time
        gpGameData->m_bestTimes.SetBestBonusTime(gpRaceData->m_world, f7c, t);
    }
    return result;
}

void cBonusGameManager::PrepareEndState(int textId)
{
    if (field5c == 1)
        CheckForNewRecordTime();

    statePhase = 3;
    textString->SetText(textId, 1, 0.0f);

    sPoint pt;
    pt.x = 0.5f;
    pt.y = 0.5f;
    textString->SetPosition(pt, -1);

    stateTimer = 0.0f;
    racer->SetIgnoreControllerInputs(1);
    racer->StopPlayerMoving(1);
    g_inputManager->Reset(0);
}

// cBonusGameManager::QuitBonus(int)  (OG 0x004971d0, 0xa2 bytes; PS2 0x00314400) — tear the bonus game
// down: stop the music, clear every HUD, destroy the track. Then, unless the caller asked to keep the
// current phase (`keepPhase` non-zero while already in phase 7), hand the session back to mode 7 and
// re-arm the secondary manager's race data, remembering the session's pending value. Finally set the
// quit state to {2, 0} and move to phase 8. Body-confirmed vs PS2 0x314400. The state stores are written out in both
// arms, with the world read into a local first, as in RaceControl.cpp; PS2 shows them once, behind the if.
void cBonusGameManager::QuitBonus(int keepPhase)
{
    gTheGameManager.StopMusic();
    // OG 0x004971dd `mov ecx,[0x00554480]` / call 0x00433090 -- the ONE cHUDManager. This used to call
    // ClearAllHUDs on 0x00554478 (the cBattleManager singleton): a WRONG RECEIVER, fixed 2026-10-16.
    gTheGameManager.m_hudMgr->ClearAllHUDs();
    gTheGameManager.DestroyTrack();

    if (gpRaceData->m_storyActive != 0 && (keepPhase == 0 || statePhase != 7)) {
        gpRaceData->m_gameMode = 7;
        gTheGameManager.m_secondaryMgr->SetRaceData();
        int world = gpRaceData->m_world;
        gTheGameManager.m_gameMode = 2;
        gTheGameManager.m_stateStarted = 0;
        gTheGameManager.m_pendingWorld = world;
        statePhase = 8;
    } else {
        gTheGameManager.m_gameMode = 2;
        gTheGameManager.m_stateStarted = 0;
        statePhase = 8;
    }
}

#include "Terrain2.h"   // cTerrain2::GetPmin 0x004c4140 / GetPmax 0x004c41a0 -- BOTH RETURN Vector BY VALUE

// cBonusGameManager::InitMapHUDItems()  (OG 0x00497b10, 0xc5, bare `ret`) -- wire up the mini-map HUD:
// copy two sPoint entries out of the HUD position table (ids 0x41 = map origin, 0x42 = map size) into
// +0x12c/+0x134, then cache the terrain's world extent and its RECIPROCAL so the per-frame map code can
// convert a world position to a map fraction with two multiplies instead of two divides.
//
// **THE PUSH BEFORE EACH GetPmin/GetPmax IS THE HIDDEN RETURN-VALUE BUFFER, NOT AN ARGUMENT.** Both are
// nullary `const` getters that return a Vector BY VALUE, so MSVC passes the address of a caller temporary;
// `sub esp,0xc` is exactly one Vector, which is the frame-size checksum for this body. Each of the four
// calls materialises a fresh temporary into that same slot, which is why GetPmin and GetPmax are each
// called TWICE rather than once with both components read.
//
// The two sPoint stores are STRUCT COPIES (two integer movs apiece), the tell this file's sibling
// InitScoreHUDItems already relies on. `fdivr` against the pooled 1.0f @0x0052f2d0 is `1.0f / extent`.
// The header called this an "FP floor"; the floating point here is two reciprocals and nothing more.
void cBonusGameManager::InitMapHUDItems()
{
    cHUDPositions *items = &gTheGameManager.m_hudMgr->hudPositions;

    m_mapOrigin = *(const sPoint *)items->GetHUDPosition(0x41);
    m_mapSize = *(const sPoint *)items->GetHUDPosition(0x42);

    cTerrain2 *t = (cTerrain2 *)gpRaceData->m_terrain;
    m_mapMinX = t->GetPmin().x;
    m_mapMinZ = t->GetPmin().z;
    m_mapInvWidth = 1.0f / (t->GetPmax().x - m_mapMinX);
    m_mapInvDepth = 1.0f / (t->GetPmax().z - m_mapMinZ);

    LoadPickups();   // was `vslot35()`; slot 35 NAMED t308 from the vtable at 0x00534574
}

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::StateActive(float)  (OG 0x004973c0, 0x12b; vtable slot 31) -- the state-2 arm of
// UpdateObject: run the round clock, announce the countdown, end the round on time-out or on the score
// target, and re-trigger the "get to the marker" prompt while the player loiters near it.
//
// SIZE 0x12b MEASURED FROM THE BYTES: `ret 4` ends at 0x004974ea then 90-padding; the `mov eax,1` in
// front of it confirms the int return that the slot-31 declaration claims. Found by GAP-MAPPING the TU
// (t297) -- it sits at the head of the largest hole, 0x004973be..0x00497780.
//
// ⭐ THE COUNTDOWN TABLE IS WHAT GIVES +0xf0 ITS MEANING. 0x0054934c reads 30, 25, 20, 15, 13, 11, 9, 7
// -- DESCENDING -- so [+0xf0] is an announcement CURSOR walking a ladder, not a generic array index.
// That came from reading the .rdata, not from the shape of the loop. 0x00534568 = 500.0f is compared
// against a SQUARED length (no fsqrt anywhere), and 0x0053456c = 0.5f is copied into +0x6c with an
// INTEGER mov -- a bit-copy, which is why it is spelled as a float object rather than a literal.
//
// The racer position/orientation are cLegoRacer::GetPosition/GetOrientation (slots 21/22, LegoRacer.h; PS2
// vcalls +0x5c on the racer). The +0xec emitter is a cSoundEffect: SetPitch(2.0f) then StartSound.



// TimeGateValues (LR2.MAP; 0x0054934c, 30/25/20/15/13/11/9/7 descending) is declared in BonusGamesCommon.h;
// g_pt5_53456c (0x0053456c = 0.5f, INTEGER-copied into +0x6c) in PoolConstants.h.

int cBonusGameManager::StateActive(float dt)
{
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

    if (f74 >= count) {
        field5c = 1;
        PrepareEndState(0x23);
    }

    if (f78 != 0) {
        Vector gap = m_markerPos;
        gap -= *racer->GetPosition();
        float distance = gap.GetLengthSquared();
        if (distance < 500.0f) {
            m_dropTimer = m_dropTimer - dt;
            if (m_dropTimer < 0.0f) {
                m_dropTimer = g_pt5_53456c;
                DropPickup();
            }
        }
    }

    return 1;
}

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::DropPickup()  (OG 0x004974f0, 0xbd; PS2 DropPickup__17cBonusGameManagerFv
// 0x00314820) -- give ONE carried pickup back to the world: find the first pickup in the manager's
// array that is in state 2 (carried), tell the owner, and re-launch it from the player toward the
// drop marker, then move one unit from the carried counter to the score.
//
// ORDER-ATTESTED (t299) BETWEEN TWO ALREADY-ROWED ANCHORS: LR2.MAP runs StateActive -> DropPickup ->
// DropAllPickups -> PrepareEndState and the PC cluster runs 0x004973c0 -> 0x004974f0 -> 0x004975b0 ->
// 0x00497820 in the same order, with StateActive rowed at t298 and PrepareEndState byte-DONE -- so the
// unknown is BRACKETED by rows, not floating. Size ratio 0xbd/0x118 = 0.71 agrees with DropAllPickups'
// 0x1c3/0x280 = 0.70. SIZE MEASURED: `ret` at 0x004975ac, three 90s, DropAllPickups at 0x004975b0.
//
// **THE SEMANTICS CONFIRM THE NAME, AND THE CALLEE IS WHY.** 0x00496250 is cBonusPickup::SetState,
// byte-matched at t289, and SetState(3, origin, target) seeds spawnPos/spawnVel -- the launch state.
// So this drops exactly one pickup, which is what DropPickup() means.
//
// **THE 0x18 FRAME IS TWO Vectors, AND THAT IS THE CHECKSUM ON THE LOCALS.** `origin` sits at the
// higher slot (esp+0x14) and `target` at the lower (esp+0x8), which is VC6's declaration order for
// two same-sized locals -- so origin is declared first. The two `fadd`s are against the pooled 2.0f
// and 6.0f OBJECTS (`fadd [0x0052f8a4]` / `fadd [0x00532984]`), not literals.
//
// ARGUMENT PUSH ORDER SETTLES WHICH VECTOR IS WHICH: the OG pushes &target, then &origin, then 3 --
// right-to-left -- so the call is SetState(3, &origin, &target) with origin taken from the RACER and
// target from this+0x88. Reaching the racer position through cLegoRacer::GetPosition (slot 21)
// StateActive uses (see the note there; widening cLegoRacerVT::v21 costs an 11-dir re-gate).
//
// TWO LEVERS TOOK THIS FROM 67.2% TO BYTE-IDENTICAL, BOTH OF THEM SOURCE SHAPE:
//
// (1) **A FLOAT LITERAL AND A NAMED `extern float` DO NOT SCHEDULE THE SAME WAY** (75.8 -> 90.3).
//     0x0052f8a4 and 0x00532984 already have names in the tree (g_two52f8a4 in PoolConstants.h,
//     g_6_532984 in CarBuilderManager.h), and spelling them that way looks strictly more informative --
//     but a named extern is a VARIABLE, so VC6 hoists its `fld` above the struct-copy stores and then
//     commutes the add, giving `fld [g]; fadd [slot]`. The OG has `fld [slot]; fadd [const]`, the
//     literal form. The pooled address is reached anyway because the linker folds identical float
//     constants -- which is why the OG's own source could not have told the two apart by address.
//     ⭐ THE OPERAND ORDER OF AN `fadd` IS EVIDENCE ABOUT THE SOURCE, NOT JUST ABOUT SCHEDULING.
//
// (2) **THE POINTER IS THE PRIMARY INDUCTION VARIABLE, NOT THE COUNTER** (90.3 -> 100). Written as
//     `for (i = 0; i < n; ++i) { p = pickups[i]; ... }` the whole residual was a 5-instruction
//     eax/ecx swap: VC6 gave EAX to the counter and ECX to the strength-reduced pointer, and hoisted
//     `xor eax,eax` into the prologue. The OG has it the other way round -- EAX for the pointer,
//     ECX for the counter, `xor ecx,ecx` after `mov esi,ecx`. Declaring the walking pointer as a real
//     variable and stepping it by hand flips both, because VC6 allocates EAX to whichever induction
//     variable the source defines first. ⭐ A PURE REGISTER-ALLOCATION RESIDUAL IS NOT AUTOMATICALLY
//     AN ALLOCATION FLOOR -- WHICH VARIABLE THE SOURCE MAKES PRIMARY IS STILL A SOURCE CHOICE.

void cBonusGameManager::DropPickup()
{
    int n = m_numPickups;
    cBonusPickup **pp = (cBonusPickup **)m_pickups;
    int i = 0;

    while (i < n) {
        cBonusPickup *p = *pp;
        if (p->state == 2) {
            objRef->StartSound();

            // THREE INTEGER MOVS APIECE = A STRUCT ASSIGNMENT, then the height bump IN PLACE. The OG
            // copies the whole Vector with `mov`s and only then does `fld [slot]; fadd const;
            // fstp [slot]` -- so the source is a copy followed by `y = y + k`, not a field-by-field
            // build with the addition folded into the initialiser (that emits `fld const; fadd mem`).
            Vector origin = *racer->GetPosition();
            origin.y = origin.y + 2.0f;
            Vector target = m_markerPos;
            target.y = target.y + 6.0f;

            p->SetState(3, &origin, &target);

            --f78;
            ++f74;
            break;
        }
        ++i;
        ++pp;
    }
}

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::DropAllPickups()  (OG 0x004975b0, 0x1c3; PS2 DropAllPickups__17cBonusGameManagerFv
// 0x00314940) -- the round is over: silence the emitter and scatter EVERY carried pickup. Each one is
// lifted one "up" unit out of the racer's frame, planted at that world position, given a launch velocity
// of {random +/-20, 10, random +/-20}, and put into state 4.
//
// ORDER-ATTESTED (t299) between StateActive and PrepareEndState, both rowed. SIZE MEASURED: `ret` at
// 0x00497772, thirteen 90s, CheckForNewRecordTime at 0x00497780. ⚠ `cSandyBonusGame::DropAllPickups`
// 0x00499410 is a DIFFERENT function -- the class qualifier is the discriminator.
//
// **IT NOTIFIES A DIFFERENT OWNER THAN DropPickup DOES**: +0xe8 (soundRefE8), not +0xe4, through the
// same slot 13. That contrast is what says the two +0xe4/+0xe8 objects are distinct roles, not aliases.
//
// The 0x50 frame: i, the draw's bits, pos, up, vel, m. The loop counter is spilled while the walking pointer keeps EBX;
// `[+0xd8]` is re-read every iteration, so the count is not a local.
//
// NOTHING NEW WAS MINTED -- every callee was already in the tree: cRandomWrapper::GetRandomWrapper
// 0x004b99b0 (Random.h), Matrix::operator=(const Quaternion&) 0x004a4d30 and Vector::operator*=(const
// Matrix&) 0x004a4e00 (Maths.h), and cBonusPickup::SetState 0x00496250, byte-DONE at t289.
//
// `t + t` is the OG's `fadd st0,st0` (PS2: 2 * (10 * (draw - 0.5))); the vectors are block locals, as the vtable load before
// SetPosition shows. The operand order of both draws follows from the number of locals before them.
#include "Random.h"   // cRandomWrapper::GetRandomWrapper 0x004b99b0 -- stream a1 @+0x14, LCG inlined

// BonusDropSpeed 0x00534570 = 10.0f, the next entry in this TU's own .rdata run after 0x00534568 (500.0f) and
// g_pt5_53456c (0x0053456c). **IT IS A NAMED FLOAT OBJECT, NOT A LITERAL, AND THE BYTES SAY SO**:
// `vel.y = 10.0f` as a literal compiles to one immediate store (`mov dword ptr [slot],41200000h`), but the
// OG spends TWO instructions going through the FPU -- `fld [0x00534570]; fstp [esp+0x34]` -- which is the
// tell for an extern whose value the compiler cannot see. It is the drop's vertical launch speed and,
// reused in the `fmul`, the half-width of the horizontal random spread (the PS2 has the literal 10.0 in both places).

#include "LegoNormalRacer.h"   // cLegoNormalRacer::m_car (+0x1f8) -- the player's car


void cBonusGameManager::DropAllPickups()
{
    soundRefE8->StartSound();

    cBonusPickup **pickup = (cBonusPickup **)m_pickups;
    for (int i = 0; i < m_numPickups; i++, pickup++) {
        cBonusPickup *p = *pickup;
        if (p->state == 2) {
            Vector pos = *racer->GetPosition();
            Vector up;
            up.x = 0.0f;
            up.y = 1.0f;
            up.z = 0.0f;
            Matrix m;
            m = *((cLegoNormalRacer *)racer)->m_car->GetQuaternion();
            up *= m;
            pos.x = pos.x + up.x;
            pos.y = pos.y + up.y;
            pos.z = pos.z + up.z;
            p->SetPosition(pos);

            Vector vel;
            float speed = BonusDropSpeed;
            vel.y = speed;
            {
                float t = (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() - 0.5f) * BonusDropSpeed;
                vel.x = t + t;
            }
            {
                float t = (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() - 0.5f) * BonusDropSpeed;
                vel.z = t + t;
            }
            p->m_linMomentum = vel;
            p->m_vel = vel;
            --f78;
            p->SetState(4, 0, 0);
        }
    }
}

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::UpdateMapHUDItems()  (OG 0x00497d80, 0x15f; PS2 UpdateMapHUDItems__17cBonusGameManagerFv)
// -- VTABLE SLOT 33. Redraw the mini-map each frame: one dot per pickup still lying in the world, the
// player arrow with its heading, and the blinking destination marker.
//
// **THE SLOT IS READ FROM THE VTABLE, NOT INFERRED** (t308): 0x00534574 slots 32..35 are 0x00497c80 /
// 0x00497d80 / 0x00497ee0 / 0x00498120, anchored on slot 31 = StateActive and slot 34 =
// UpdateCarriedHUDItems, both already rowed. cSandyBonusGame overrides this at 0x00498e70.
//
// THE 0x30 FRAME DECOMPOSES EXACTLY: 4 (the spilled loop counter) + 8 (one sPoint) + 0x24 (one Matrix),
// low-to-high in that declaration order -- the same shape as the Sandy override.
//
// ⚠⚠ **TWO REAL DIFFERENCES FROM THE SANDY OVERRIDE, BOTH READ OFF THE BYTES RATHER THAN ASSUMED.**
//   (1) THE PER-ITEM TEST IS THE PICKUP'S OWN STATE: `cmp [eax+0x180],1` on the object itself, where
//       Sandy tests its parallel +0x1b8 ROUTE state. Different array, different question.
//   (2) **THE CALL ORDER INSIDE THE LOOP IS REVERSED**: here it is SetVisibility(1) and THEN
//       SetPosition; Sandy positions first and shows second. Copying the sibling's statement order
//       would have cost the match for no visible reason -- REUSE THE IDIOM, RE-READ THE ORDER.
//   (3) The destination-marker block is gated on the +0x94 blink flag ALONE (Sandy also requires a held
//       passenger), it reads `this+0x88` directly rather than a route entry, and it shows the marker
//       with a LITERAL 1 where Sandy passes f94 itself.
//
// PI is Maths.h's per-compiland constant (this file's copy is 0x00534540), so it stays a separate load and is not
// folded with the 0.5.

#include <math.h>

void cBonusGameManager::UpdateMapHUDItems()
{
    int i;
    sPoint pt;
    Matrix m;

    for (i = 0; i < m_numPickups; i++) {
        if (((cBonusPickup *)m_pickups[i])->state == 1) {
            cOverlay *dot = hud10c[i];
            dot->SetVisibility(1);
            GetMapDotPosition(pt, *((cBonusPickup *)m_pickups[i])->GetPosition());
            dot->SetPosition(pt);
        } else {
            hud10c[i]->SetVisibility(0);
        }
    }

    GetMapDotPosition(pt, *racer->GetPosition());
    m = *racer->GetOrientation();
    hud110->SetAngle((float)(Atan2(m.m[2], -m.m[8]) - PI * 0.5f));
    hud110->SetPosition(pt);
    hud110->SetVisibility(1);

    if (f94 != 0) {
        GetMapDotPosition(pt, m_markerPos);
        hud114->SetPosition(pt);
        hud114->SetVisibility(1);
    } else {
        hud114->SetVisibility(0);
    }

    hud108->SetVisibility(1);
}

#include <stdio.h>       // sprintf

// cBonusGameManager::UpdateScoreHUDItems()  (OG 0x00497d20, 0x58) -- "collected/wanted" next to its icon
void cBonusGameManager::UpdateScoreHUDItems()
{
    char text[16];
    sprintf(text, "%d/%d", f74, count);
    m_scoreText->SetText((unsigned char *)text, 0, 0.0f);
    m_scoreText->SetScale(m_scoreTextScale);
    m_scoreOverlay->SetVisibility(1);
}

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::UpdateHUD()  (OG 0x00498100, 0x1e; PS2 UpdateHUD__17cBonusGameManagerFv) -- the
// per-frame HUD umbrella: refresh the score text, then the mini-map, then the carried-pickup icons.
//
// NO FRAME AT ALL -- `push esi; mov esi,ecx`, three calls, `pop esi; ret`.
//
// **THE TWO VIRTUAL CALLS ARE WHAT IDENTIFY IT** (t307): `call [eax+0x84]` and `call [edx+0x88]` are
// vtable slots 33 and 34, and slot 34 was ALREADY ROWED as UpdateCarriedHUDItems 0x00497ee0. The only
// remaining oracle name that DRIVES the carried-HUD updater rather than being driven by it is UpdateHUD.
//
// The first call is DIRECT, not virtual: UpdateScoreHUDItems 0x00497d20, which the PS2 twin has inlined here.
//
// The two virtual calls are written unqualified: VC6 does not devirtualise a call on `this`, so
// `UpdateMapHUDItems()` emits `mov eax,[esi]; call [eax+0x84]` exactly as the OG has it. Writing
// `cBonusGameManager::UpdateMapHUDItems()` would have forced a DIRECT call and broken the match.
void cBonusGameManager::UpdateHUD()
{
    UpdateScoreHUDItems();
    UpdateMapHUDItems();
    UpdateCarriedHUDItems();
}

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::GetMapDotPosition(sPoint &out, const Vector &pos)  (OG 0x004981d0, 0x95; PS2
// GetMapDotPosition__17cBonusGameManagerFR6sPointRC6Vector) -- convert a world position into mini-map
// overlay coordinates, using exactly what InitMapHUDItems 0x00497b10 cached at +0x12c..+0x148.
//
// **THE CALLING CONVENTION IDENTIFIED IT BEFORE THE BODY DID** (t307): `ret 8` on a __thiscall is two
// stack arguments plus `this`, which is precisely the oracle's `R6sPointRC6Vector`.
//
// ⚠⚠ **THE AXES ARE CROSSED, AND THAT IS WHAT THE BYTES SAY.** The chain fed by world **z** is scaled
// by the map size's **x** (+0x134) and lands in `out.x`; the chain fed by world **x** is scaled by the
// size's **y** (+0x138) and lands in `out.y`. The mini-map is rotated a quarter turn. Written the
// "obvious" way (x to x, z to y) this would compile and look right and be wrong.
//
// ⭐ THE 0.05f/0.8f PAIR IS A 5% MARGIN: each axis fraction is squeezed into [0.05, 0.85] of the map
// rect before being scaled. Both constants were READ FROM THE IMAGE (0x0052f3f8 = 0x3f4ccccd = 0.8f,
// 0x0052fae0 = 0x3d4ccccd = 0.05f) and both are already named in include/PoolConstants.h -- the values
// there matched, which is the cross-check, not the source of the claim.
//
// ⭐ THE `- 0.5f ... + 0.5f` PAIRS ARE NOT DEAD CODE. FP is not associative, so VC6 keeps them: they are
// a mirror about the axis centre, `-(t - 0.5f) + 0.5f` on the z chain (which also runs `1.0f - t` first)
// and the identity `(t - 0.5f) + 0.5f` on the x chain. Cancelling them algebraically loses four
// instructions.
//
// The out-parameter is seeded by a STRUCT ASSIGNMENT from the map origin at +0x12c -- two integer movs
// of what are really floats -- and each axis is then accumulated onto it.
void cBonusGameManager::GetMapDotPosition(sPoint &out, const Vector &pos)
{
    sPoint p;
    float t = -(1.0f - (pos.z - m_mapMinZ) * m_mapInvDepth - 0.5f);
    p.x = ((t + 0.5f) * 0.8f + 0.05f) * m_mapSize.x;
    p.y = (((pos.x - m_mapMinX) * m_mapInvWidth - 0.5f + 0.5f) * 0.8f + 0.05f)
          * m_mapSize.y;
    out = m_mapOrigin;
    out += p;
}

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::InitCarriedHUDItems()  (OG 0x00497c80, 0x97; PS2
// InitCarriedHUDItems__17cBonusGameManagerFv) -- VTABLE SLOT 32. Lay the five carried-pickup icons out in
// a row from the HUD position table and leave them all hidden; UpdateCarriedHUDItems 0x00497ee0 turns the
// right number of them back on each frame.
//
// ⭐ **AN INIT PLACES ITS ITEMS AND SETS THEM INVISIBLE -- THAT IS WHAT DISTINGUISHES IT FROM THE UPDATE**,
// and it is what settled the last two oracle names in this compiland against each other (t308).
//
// **THE 0x10 FRAME DECOMPOSES EXACTLY: TWO sPoints.** Table id 0x47 is the running POSITION (frame +0xc)
// and 0x48 is the item SIZE (frame +0x14) -- and the size is reused as the horizontal step, which is what
// makes the second one a size rather than a second position.
//
// The step constant 0x00534564 = 0x3c23d70a = **0.01f**, READ FROM THE IMAGE. It sits immediately before
// this file's own 500.0f (0x00534568) and g_pt5_53456c (0x0053456c).
//
// ⚠⚠ **THE LITERAL-vs-NAMED SPELLING IS UNOBSERVABLE HERE -- MEASURED, NOT ASSUMED.** A TU-LOCAL
// .rdata address is consistent with BOTH: a literal pools per-TU, and so does a file-scope `const float`
// defined in that TU, so the address narrows it to "this TU" and NOTHING MORE. Both spellings scored
// 96.1 pct, to the decimal. The name below is a readability choice, not a claim about the original.
//
// ⭐⭐ **THE LEVER WAS THE GROUPING LOCAL, NOT THE CONSTANT'S SPELLING (96.1 -> 100).** VC6 canonicalises
// a flat FP sum: written as one expression, `gap + pos.x + size.x` loads a MEMBER first however it is
// parenthesised, where the OG loads the CONSTANT first. Splitting it at the grouping boundary the OG
// shows -- `float step = gap + pos.x; pos.x = step + size.x;` -- reproduces it exactly. That is
// [[float-constant-literal-vs-named]] section 2, and it is the axis that mattered; section 4's
// address test was the wrong tool for this divergence.
//
// DIFFED AGAINST ITS BYTE-DONE TWIN UpdateCarriedHUDItems IN THIS FILE: that one also re-reads BOTH the
// array base (+0x104) and the texture handle on EVERY iteration rather than hoisting them, and the OG
// here does the same, so the member accesses stay inline. The slot gap is g_pt01_534564 (0.01f, PoolConstants.h).

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::LoadPickups()  (OG 0x00498120, 0xa9; PS2 LoadPickups__17cBonusGameManagerFv) --
// VTABLE SLOT 35. Build the pickup array at load time: look up "pickup0", "pickup1", ... until one is
// missing, arm each with SetState(1), and finally cache the drop marker's position.
//
// **THIS IS WHERE `this+0x88` COMES FROM** -- t300 reconstructed DropPickup launching a pickup toward
// `this+0x88` and could only call it "the drop marker". It is the world object literally named
// **"target"** (0x00549534, read from the image; NOT a format string, unlike the loop's `pickup%i` at
// 0x0054953c), looked up ONCE at load with mode 1, its position copied in as three integer movs.
// The Sandy override instead has one "target%i" per route -- same idea, per-route.
//
// **THE 0x28 FRAME DECOMPOSES EXACTLY**: a 0x10 name buffer plus ONE 24-byte String24. The trailing
// lookup's String24 reuses the same slot because the two scopes are disjoint -- which is the checksum
// that says there is one temporary here and not two.
//
// ⚠⚠ **EXPECT THE SANDY TWIN'S CEILING.** cSandyBonusGame::LoadPickups 0x00498db0 is parked at 41.6 pct
// on a named residual: VC6 CONSTANT-PROPAGATES the just-zeroed +0xd8 count into the first sprintf and
// PEELS the first iteration (`push 0` instead of `push [esi+0xd8]`), where the OG loads the member even
// on the first pass. **This OG copy does the same thing, so it is a SECOND WITNESS for the same
// question.** The loop-shape axis is 4-for-4 inert across the two functions -- do not re-permute it.
#include "String24.h"    // String24 value type + its const char* ctor (0x004a2130)
#include "LayerMask.h"   // cLayerMask -- the third parameter's type, per ObjectControl.cpp



void cBonusGameManager::LoadPickups()
{
    char name[16];

    m_numPickups = 0;
    while (1) {
        sprintf(name, "pickup%i", m_numPickups);
        cObject *obj = cObject::GetcObject(String24(name), 0, 0);
        if (obj == 0)
            break;
        m_pickups[m_numPickups] = obj;
        ((cBonusPickup *)obj)->SetState(1, 0, 0);
        ++m_numPickups;
    }

    cObject *marker = cObject::GetcObject(String24("target"), 1, 0);
    m_markerPos = *((cGeneralStatic *)marker)->GetPosition();
}

// ---------------------------------------------------------------------------------------------------
// cBonusGameManager::GetNumberOfRacers(int)  (OG 0x00498270, 0x28; PS2
// GetNumberOfRacers__17cBonusGameManagerFi) -- how many racers a given bonus-game mode runs. Every entry
// is 8, but the OG really does index a five-entry table rather than returning a constant.
//
// **IT IS A STATIC, AND THE CALLING CONVENTION SAID SO BEFORE THE BODY DID** (t307): a bare `ret` with
// the argument at `[esp+0x18]` -- above the 0x14 frame -- means there is no `this`, which matches the
// oracle's `Fi` (one int, no implicit object) exactly.
//
// **THE 0x14 FRAME IS FIVE ints, AND THAT IS THE CHECKSUM.** The table has to be a REAL LOCAL ARRAY:
// naming five constant locals never produces stack slots (t209/t210 measured that axis dead); a value
// gets a slot when the compiler must MATERIALISE it (t211), and an initialised local array is exactly
// that. Returning a bare 8 would fold the whole function away.
//
// ⭐ The OG hoists the repeated 8 into one register (`mov eax,8`) and stores it five times, which is the
// tell that all five initialisers are the SAME value rather than five separate immediates.
int cBonusGameManager::GetNumberOfRacers(int mode)
{
    int racers[5] = { 8, 8, 8, 8, 8 };
    return racers[mode];
}

void cBonusGameManager::InitCarriedHUDItems()
{
    cHUDPositions *items = &gTheGameManager.m_hudMgr->hudPositions;
    sPoint pos = *(const sPoint *)items->GetHUDPosition(0x47);
    sPoint size = *(const sPoint *)items->GetHUDPosition(0x48);
    int i;

    for (i = 0; i < 5; ++i) {
        cOverlay *o = hud104[i];
        o->SetTexturePage(texB);
        o->SetPosition(pos);
        o->SetSize(size);
        o->SetVisibility(0);
        float step = g_pt01_534564 + pos.x;
        pos.x = step + size.x;
    }
}
