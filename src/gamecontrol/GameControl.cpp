// Game Control.cpp — cGameManager (PC reconstruction). PS2 oracle: Game Control.cpp / cGameManager.
// See include/GameControl.h for layout/anchors. Backend: TBD (sweep the batch).

#include "Log.h"
#include "StateHash.h"
#include "Times.h"
#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "CmdLine.h"          // CmdLine_HasArg
#include "PortOptions.h"
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 -- the canonical getter
#include "GameControl.h"
#include "ControlInterface.h"   // cControlInterface::ReassignController 0x004b8010
#include "NetworkControl.h"   // cNetworkControl::m_netMode / LoadingComplete (LoadTrack)
#include "RaceControl.h"
#include "Localisation.h"   // cLocalisationStringsManager::GetString (loc mgr @ this+0x74)
#include "GameData.h"       // sGameData::SetPlayerName (@+0x130) — canonical home (Game Data.cpp)
#include "StoryControl.h"   // sPlayerName spine + story-session
#include "LoadWorld.h"      // cLegoWorld::ShutdownGameObjects/RemoveLayerMask + String24
#include "Foyer.h"          // cFoyerManager::DestroyJumpPointScripts
#include "OverlayTextures.h" // cOverlayTextureManager::RemovePlayerFaceTextures
#include "NPCText.h"        // cNPCTextManager::DestroyNPCs
#include "ObjectList.h"     // cObjectList::GetpObjList + ReInitialiseAllObjects
#include "Overlay.h"      // cOverlayManager spine -- UnregisterLocalisationManager (0x004b3890)
#include "LegoRacer.h"      // cLegoRacer::m_playerSlot (+0x58)
#include "TextBox.h"        // cTextBoxManager::EndAllTextBoxes (0x00439030)
#include "MenuCtor.h"       // cMenuManager::ModeShutDown / ModeInitialise / FixUpFonts
#include "EffectsManager.h" // cEffectsManager (slot 4 InitialiseObject, flameTrails @+0x88)
#include "ControlGeneric.h" // cController (+0x170 field written by SetHumanInputRecorded)
#include "FireWorks.h"   // cFireWorkManager::SwitchFireWorks 0x00475b80
#include "Hud.h"            // cHUDManager (ctor 0x00432e40, size 0x3f4); DestroyTrack shuts down + deletes m_hudMgr
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"


// The manager singleton. DEFINED HERE as its single LR2.MAP owner: the oracle carries
// `gTheGameManager (object,global) found in Game Control.cpp` and `004325F0 00009BC8 .bss` -- a
// 0x9BC8 zero-initialised VALUE (not a pointer), which corroborates the modelled struct size.
// It is constructed by a CRT dynamic initialiser: PC 0x00406f50 is `push 0x5542c0; mov ecx,0x5543f8;
// call 0x00406fa0; ret` = cGameManager::cGameManager(sInitGameManager*) on this object with the
// descriptor at 0x005542c0.
// Declared `extern` in include/GameControl.h for every consumer.
static sInitGameManager GameManagerInit(sInitCObject(2, String24("Game Manager"), String24("")));   // 0x005542c0
cGameManager gTheGameManager(&GameManagerInit);   // 0x005543f8  (LR2.MAP .bss 004325F0, 0x9BC8 bytes)

// Path of the language string files.
#include "FileName.h"   // sDirectoryName
sDirectoryName LocalisationFileRootName("Game Data\\Text\\Lego Strings");   // 0x0055dfe0
// Values read from the PC image (16.12.2026).
char LocalisationFileExtensions[9][4] = {   // 0x0053e3c4
    "dan", "dut", "bri", "ame", "fre", "ger", "ita", "spa", "swe"
};

// gpGameData / gpRaceData -- the two session-window pointers. BOTH are ORACLE-ATTESTED by name and owner:
// LR2.MAP `003A16E4 4 .sdata gpGameData (Game Control.cpp)` and `003A16E8 4 .sdata gpRaceData
// (Game Control.cpp)`, so this compiland defines both. Their VALUES are read out of the PC image at
// 0x0053e3bc = 0x00554528 and 0x0053e3c0 = 0x0055c4e4: neither is NULL and neither slot has a WRITE xref,
// so both are STATIC pointer initialisers. Both targets are INSIDE the gTheGameManager singleton
// (@0x005543f8 .. +0x9BC8), i.e. they are windows onto two of its sub-blocks, not separate objects; the
// offsets are pure image arithmetic, written against gTheGameManager so the exe stays self-consistent at
// any link base:
//   0x00554528 - 0x005543f8 = 0x130  game-data block -- corroborated independently, since GameData.h puts
//                                    sGameData::SetPlayerName (0x0040ad30) at cGameManager+0x130.
//   0x0055c4e4 - 0x005543f8 = 0x80ec race/session table -- the block every consumer reads as +0x0 mode,
//                                    +0x8 demo tag, +0xc world, +0x10 track, +0x18 racer count, +0x20
//                                    float, +0x28 racer* array (8 records of stride 0x344 per GameData.h,
//                                    ending at +0x9b0c -- still inside the 0x9BC8 object).
// Both are now member addresses (27.11.2026): cGameManager::m_gameData @+0x130 and the m_raceData block
// @+0x80ec (include/GameControl.h, size-asserted against GetObjectSize 0x9be0).
sGameData *gpGameData = &gTheGameManager.m_gameData;                       // 0x0053e3bc
sRaceData *gpRaceData = &gTheGameManager.m_raceData;                       // 0x0053e3c0

#include "Random.h"   // cRandomWrapper::GetRandomWrapper() @0x004b99b0 -- the canonical static getter


// DestroyTrack helpers (declared-only; addresses masked): the CRT sprintf, the cRaceManager deferred-sound
// unload (a no-`this` forward on PC), and the 4 track/battle/bonus/static layer-name strings.
#include <stdio.h>
#include <iterator>      // std::size

// GetWorldName helpers (addresses masked as relocs). FUN_004b4a60 = "is a levelname override set?" (__cdecl,
// returns int); FUN_004b4a80 = copy the override into a caller buffer (__cdecl). World-name string literals +
// the "%s.wrl" save-path format live in the .rdata pool. A 128-byte sDirName path buffer holds the result.
#include <string.h>

// cGameManager::GetWorldName(int)  (OG 0x00408910, 0xdf bytes; PS2 0x2b8880) -- build the save-file world path.
// t1174 SIZE CORRECTED, and all three candidate values were in circulation at once: the ledger row said
// 0xf0, this comment said 0xdc, and the body actually ends on `c2 04 00` (`ret 4`) at 0x004089ee -> 0xdf.
// Bracketed by measurement against this same source: 0xf0 -> OG 78 insns / skeleton 77.6 / CF 100.0 (it
// swallows the 0x90 pad and the four-entry switch JUMP TABLE at 0x004089f0, which decode as NINE phantom
// instructions); 0xdf -> OG 69 / 81.1 / CF 100.0; 0xdc -> OG 68 / 81.4 but CF falls to 96.6 because it
// clips a real instruction. Only 0xdf keeps the control flow whole. The residual 81.1 is the genuine
// REIMPL floor and is unaffected by any of this.
// Byte-identical with one strcpy per case, as in the PS2 twin (0x002b8880); VC6 merges the five copies into one tail.
// If a cmdline level-name override is set, use it; otherwise pick the world's base name by index (1..4 else the
// default), then sprintf "Game_Data\Saved\Worlds\<name>.wrl" into a lazily-constructed static path buffer and
// return it. The 128-byte sDirName static is guard-constructed (ctor 0x4a2360 + atexit dtor) on first use.
char *cGameManager::GetWorldName(int world)
{
    char local[0x40];
    if (CmdLine_HasArg("/levelname") != 0) {
        CmdLine_GetArgValue("/levelname", local, 0x40);
    } else {
        switch (world) {
        case 1: strcpy(local, "arctic"); break;
        case 2: strcpy(local, "dino"); break;
        case 3: strcpy(local, "mars"); break;
        case 4: strcpy(local, "carcraze"); break;
        default: strcpy(local, "sandy");
        }
    }
    static sDirectoryName worldPath;               // 0x0055e060 (guard 0x0055e108)
    snprintf(worldPath.path, std::size(worldPath.path), "Game Data\\Saved Worlds\\%s.wrl", local);
    return worldPath.path;
}

// cGameManager::SetDefaultPlayerNames()  (OG 0x0040a3d0, 0x67 bytes; PS2 0x2bb8d0) -- fill player slots 0 and 1
// with the default localised names (string ids 0x391/0x392) resolved through the localisation manager (@+0x74),
// wrapped into an sPlayerName temp and stored in the embedded sGameData (@+0x130). Body-confirmed == PS2.
void cGameManager::SetDefaultPlayerNames()
{
    unsigned short *str;
    m_localisationMgr->GetString(0x391, str);
    m_gameData.SetPlayerName(sPlayerName(str), 0);
    m_localisationMgr->GetString(0x392, str);
    m_gameData.SetPlayerName(sPlayerName(str), 1);
}

// DestroyWorld callees. EndAllTextBoxes clears the on-screen text-box manager @this+0x94; the two Delete()s
// are static frees of the singleton trigger/cinematic managers; g_obj549e80 is a global sub-object whose vtable
// slot 0 is pinged with 0; ReadController polls a zeroed 4-byte control buffer to flush pending input.
#include "ScriptTriggerManager.h"
#include "CinematicDirector.h"
#include "InputManager.h"   // g_inputManager @0x00549e80 (cInputManager: Reset/Initialise/GetDevice virtuals)
                            // this TU's former `cGlobalObj549` view
#include "ControlInterface.h"   // cControlInterface (ReadController 0x004b8250, PS2-attested)   // 0x004b8250

// cGameManager::DestroyWorld()  (OG 0x00408850, 0xb6 bytes; PS2 0x2b8750) -- tear down the loaded world: end the
// text boxes, shut down + delete the world object (@+0xdc), free the trigger/cinematic singletons, destroy the
// in-game managers/cameras/ever-present things, mark no-world (+0xe0=-1), reset the global sub-object, flush a
// zeroed controller poll, then quiet the sound system (fade @slot7(-1) + stop @slot20(0)). Body-confirmed == PC.
void cGameManager::DestroyWorld()
{
    cTimed timed("Unloading the world");
    m_textBoxMgr->EndAllTextBoxes();
    // The world is a cObject-derived game object: slot 7 ShutDownObject, then the slot-0 deleting dtor.
    cObject *w = (cObject *)m_world;
    if (w != 0) {
        w->ShutDownObject();
        delete (cObject *)m_world;
        m_world = 0;
    }
    cTriggerManager::Delete();
    cCinematicDirector::Delete();
    DestroyInGameManagers();
    DestroyCameras();
    DestroyEverPresentThings(0);
    m_worldIndex = -1;
    g_inputManager->Reset(0);
    cControlData cd;
    g_controlInterface->ReadController(this, &cd, 0, 1);
    cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem(-1);
    cSoundInterface::GetSoundSystem(1)->FlushCache(0);
}

#include "WeaponsManager.h"

// Port: takes down what is loaded, in the order in which the game leaves it for the menu. For the end of the program: retail shuts down
// all objects in the order of the list there, and the racers then use models that are deleted already.
void cGameManager::LeaveWorld()
{
    if (m_hudMgr != 0) {            // there as long as a track or the foyer is loaded
        m_hudMgr->ClearAllHUDs();
        if (m_gameMode == 3)
            DestroyFoyer();
        else {
            m_weaponsMgr->DeActivateAllWeapons();
            DestroyTrack();
        }
    }
    if (m_world != 0)
        DestroyWorld();
}

// cGameManager::DestroyFoyer()  (OG 0x00409880, 0xc1 bytes; PS2 0x2ba800) -- tear down the foyer world:
// destroy its jump-point scripts (foyer @+0x84, only in the non-Explore foyer), cache face expressions, shut
// down + delete the two foyer sub-objects (story-session @+0x28 and @+0x88), shut down the world's game objects
// (@+0xdc), then unwind the layer named "Foyer"/"Explore" per the foyer flag (@+0x84 +0xe4). Body-confirmed == PS2.
void cGameManager::DestroyFoyer()
{
    cFoyerManager *foyer = m_foyerMgr;
    if (foyer->m_committed == 0)
        foyer->DestroyJumpPointScripts(m_worldIndex);
    CachePlayerExpressions(0);

    ((cObject *)RaceData()->m_racers[0])->ShutDownObject();
    delete (cObject *)RaceData()->m_racers[0];
    RaceData()->m_racers[0] = 0;

    ((cObject *)m_hudMgr)->ShutDownObject();
    delete (cObject *)m_hudMgr;
    m_hudMgr = 0;

    m_world->ShutdownGameObjects();

    if (m_foyerMgr->m_committed != 0)
        m_world->RemoveLayerMask(String24("Explore"));
    else
        m_world->RemoveLayerMask(String24("Foyer"));
}

// cGameManager::DestroyInGameManagers()  (OG 0x004091e0, 0xea bytes; PS2 0x2b9360) -- shut down + delete the
// five in-game sub-managers (@+0xd0/+0xbc/+0xa0/+0xac/+0xa4; each: slot 7 ShutDownObject then delete via slot 0
// ScalarDtor(1), then null the slot), and between the first two and the last three, drop the player face
// textures (overlay mgr @0x554488, story-session @+0x370) and destroy the NPCs (npc mgr @+0x98). Body == PS2.
void cGameManager::DestroyInGameManagers()
{
    // Each sub-manager is a cObject-derived game object: slot 7 ShutDownObject, then `delete` through
    // the slot-0 deleting dtor (which re-reads and re-tests the member), then null it.
    if (m_collisionSfxMgr != 0) {
        ((cObject *)m_collisionSfxMgr)->ShutDownObject();
        delete (cObject *)m_collisionSfxMgr;
        m_collisionSfxMgr = 0;
    }
    if (m_bonusGameMgr != 0) {
        ((cObject *)m_bonusGameMgr)->ShutDownObject();
        delete (cObject *)m_bonusGameMgr;
        m_bonusGameMgr = 0;
    }
    // +0x370 of the race block = the first player record's character (record base +0x4c, +0x324).
    gTheGameManager.m_overlayTextureMgr->RemovePlayerFaceTextures(
        (const sCharacterInfo *)&RaceData()->m_players[0].m_character);
    m_npcTextMgr->DestroyNPCs(m_worldIndex);
    if (m_uniqueBlocks != 0) {
        ((cObject *)m_uniqueBlocks)->ShutDownObject();
        delete (cObject *)m_uniqueBlocks;
        m_uniqueBlocks = 0;
    }
    if (m_weaponsMgr != 0) {
        ((cObject *)m_weaponsMgr)->ShutDownObject();
        delete (cObject *)m_weaponsMgr;
        m_weaponsMgr = 0;
    }
    if (m_effectsMgr != 0) {
        ((cObject *)m_effectsMgr)->ShutDownObject();
        delete (cObject *)m_effectsMgr;
        m_effectsMgr = 0;
    }
}

// cGameManager::DestroyTrack()  (OG 0x00409e50, 0x16b bytes; PS2 0x2bb080) -- tear down the loaded track/
// battle/bonus world: flush the PC-sound-engine deferred sounds (only with a live race sub-object @+0x7c),
// cache face expressions, walk the story-session object array (@host+0x28, count @host+0x18) backward
// shutting down + deleting each entry (freeing its @+0x11c buffer), stop all sounds, tear down the @+0x88
// object, shut down the world's game objects (@+0xdc), unwind the mode-specific + "Static" layer masks, then
// tear down the race sub-object @+0x7c. Body-confirmed == PS2 DestroyTrack.
void cGameManager::DestroyTrack()
{
    cTimed timed("Unloading the track");
    if (m_raceMgr != 0)
        m_raceMgr->RemoveSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr();
    CachePlayerExpressions(0);

    for (int i = gpRaceData->m_numRacers - 1; i >= 0; i--) {
        if (gpRaceData->m_racers[i] != 0) {
            gpRaceData->m_racers[i]->ShutDownObject();   // ShutDownObject (vtable slot 7)
            if (gpRaceData->m_racers[i]->m_ghostCar != 0)
                delete gpRaceData->m_racers[i]->m_ghostCar;
            delete gpRaceData->m_racers[i];
            gpRaceData->m_racers[i] = 0;
        }
    }
    for (cCamera *camera : m_cameras) {     // port: they moved once more with the deleted cars when the network ended the race
        if (camera != 0)
            camera->m_target = 0;
    }

    cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem(-1);

    m_hudMgr->ShutDownObject();   // ShutDownObject
    delete m_hudMgr;
    m_hudMgr = 0;

    m_world->ShutdownGameObjects();

    char buf[20];
    if (m_gameMode == 4)
        snprintf(buf, std::size(buf), "Track %d", gpRaceData->m_track);
    else if (m_gameMode == 5)
        snprintf(buf, std::size(buf), "Battle");
    else
        snprintf(buf, std::size(buf), "Bonus");
    m_world->RemoveLayerMask(String24(buf));
    m_world->RemoveLayerMask(String24("Static"));

    if (m_raceMgr != 0) {
        m_raceMgr->ShutDownObject();   // ShutDownObject
        delete m_raceMgr;
        m_raceMgr = 0;
    }
}

// ---- cGameManager::ShutDownObject() support types ---------------------------------------------
// [inferred] views for the five teardown slots whose destructor runs DIRECTLY -- a plain 5-byte call,
// never a vcall -- onto the image-wide 1-byte ret stub 0x00479030 (rowed DONE as cMenuItem::ShutDown,
// the ICF hub; here it stands for ~cLoadingScreensManager, ~cStoryManager, ~cOverlayTextureManager,
// ~cLegoFontManager and ~cLocalisationStringsManager), plus the two ShutDowns at +0xd4/+0x8c that PC
// also folds onto that same stub. The real classes declare NEITHER those destructors nor those two
// ShutDowns (include/LoadingScreens.h, StoryControl.h, OverlayTextures.h, Font.h, Localisation.h all
// declare none), so they go on a TU-local view instead of editing five spine headers.
// DECLARED-ONLY (no body) is deliberate twice over: an empty "{}" destructor is inlined away and emits
// nothing, while the OG emits a real call at every one of the 7 stub sites (so each site needs a
// 5-byte call to EXIST -- the matcher masks call targets, so the fold itself is not required here);
// and a user-declared destructor is the lever that stops VC6 folding delete's own null-check into the
// caller's guard where the OG keeps two tests (precedent: include/ScriptedEvents.h:170 and the LEVER
// note at src/events2/ScriptedEvents.cpp:591).

// The overlay manager singleton. IT IS AN OBJECT AT 0x00655228, NOT A POINTER -- the OG loads its
// address (`mov ecx,0x00655228` = b9 28 52 65 00 at 0x00408267). 0x00655228 is PAST the 0x00554000
// raw-data end (.bss), so no value may ever be asserted for it and it must stay a symbol reference.
// Declared by VALUE here (same as the owner TU, src/overlay/Overlay.cpp:31) so the call site emits
// that same `mov ecx,offset` shape. Declared-only externs of this symbol also live in
// include/BuilderCommon.h:41, DemoMode.h:40 and MenuItems.h:68 (NOT in Overlay.h, which owns only the
// type -- packet section 7 is wrong on that one detail).

// cGameManager::ShutDownObject()  (OG 0x00407f40, 0x35e = 862 bytes / 284 instructions; PS2 0x2b79d0
// -- LR2.MAP 16810, size 0x4EC with an INCLUSIVE end address; vtable 0x0052f528 slot 7, read off the
// row's ??_G 0x004071d0) -- the game manager's own teardown: free the +0xd8 table, unregister the
// material animators, tear down 19 owned sub-managers in a fixed order, then run the base teardown.
// 25 blocks; the ORDER is itself twin evidence -- the PS2 body has the same 25 in the same order at
// the same offsets (mod the measured +0x18 rule) and shows the SAME two missing null stores.
//
// MUST BE PRESERVED, every one byte-observable on BOTH oracles (packet 12.7):
//   - +0xd8 (the 0x2f0-byte table) and +0xcc (cLegoFontManager) are freed WITHOUT nulling the slot.
//     A correct-looking implementation nulls both; the OG does not, on PC or PS2. Not a bug to fix.
//   - +0x70 and +0xb4 are RAW deletes: operator delete only, no destructor call at all.
//   - +0x90 runs its destructor ONLY -- there is no ShutDown call for that slot.
//   - the 8-entry +0x110 loop counts DOWN in EBX (lea edi,[esi+0x110]; mov ebx,8; add edi,4;
//     dec ebx; jnz) and push ebx / pop ebx hug that loop and nothing else.
//   - EBP is the KNOWN-ZERO sentinel: 41 of 41 cmp instructions compare against EBP, none against
//     memory, and there is no frame pointer and no sub esp. VC6 spends EBP on that only when it is
//     otherwise free, which here follows from ESI (this), EDI (the freed pointer) and EBX (the loop
//     counter) all being live -- a consequence of the shape, not hand-forced.
//   - 9 of 9 add esp,4 sit immediately after a call of operator delete (0x004a41b0) -- the cdecl
//     cleanup pattern, reproduced by writing the frees as operator delete calls.
// The 14 shape-A sites go through the cObject base (ShutDownObject = ShutDownObject
// at +0x1c, slot 0 = the scalar deleting dtor with push 1), which is the idiom this TU already
// byte-matches in DestroyInGameManagers. Offsets whose class neither oracle names stay fieldNN.
void cGameManager::ShutDownObject()
{
    // 1. +0xd8 -- the 0x2f0-byte table. Clear its header word and its +0x2ec word (PS2 writes the
    //    same two as [t] and t[0xbb]; 0xbb * 4 = 0x2ec), free it, and -- DELIBERATELY -- do not null
    //    the +0xd8 slot.
    cCredits *credits = m_credits;
    if (credits != 0) {
        credits->count = 0;
        credits->activeFlag = 0;
        operator delete(credits);
    }

    // 2. drop the eight material animators (0x0045f6c0, its own row; emitted into Material Animators.cpp)
    UnregisterMaterialAnimators();

    // 3. +0x9bdc cScreenPrinter (identity attested by this TU's DONE FixUpFonts) -- shape A.
    //    NB the slot is 0x9bdc, not PS2's 0x9bc4: measured +0x18 shift for offsets above +0xd8.
    if (m_screenPrint != 0) {
        ((cObject *)m_screenPrint)->ShutDownObject();
        delete (cObject *)m_screenPrint;
        m_screenPrint = 0;
    }

    // 4. +0xd4 cLoadingScreensManager -- ShutDown(), then delete, then null. On PC BOTH the ShutDown
    //    and the destructor are the 1-byte stub 0x00479030. delete re-tests the slot because the
    //    call above invalidates the cached pointer, which is the second guard the OG has here.
    if (m_loadingScreensMgr != 0) {
        m_loadingScreensMgr->ShutDown();
        delete m_loadingScreensMgr;
        m_loadingScreensMgr = 0;
    }

    // 5. the eight +0x110 slots -- delete and null, nothing else (no dtor, no vcall). Counter in EBX.
    for (int j = 0; j < MOST_RACERS; j++)
        if (m_playerRecords[j] != 0) {
            delete m_playerRecords[j];
            m_playerRecords[j] = 0;
        }

    // 6. +0xc8 cDemoManager (attested: InitialiseObject packet section 5) -- shape A.
    if (m_demoMgr != 0) {
        ((cObject *)m_demoMgr)->ShutDownObject();
        delete (cObject *)m_demoMgr;
        m_demoMgr = 0;
    }

    // 7. +0xb8 cNetworkControl (attested: InitialiseObject packet section 5) -- shape A.
    if (m_networkControl != 0) {
        ((cObject *)m_networkControl)->ShutDownObject();
        delete (cObject *)m_networkControl;
        m_networkControl = 0;
    }

    // 8. +0xb4 field_b4 -- shape B: ONE vcall at primary slot 1, then a RAW operator delete (no dtor
    //    at all -- the pointer is re-read but NOT re-tested, so there is only the outer guard), null.
    if (m_specialCharMgr != 0) {
        m_specialCharMgr->ShutDown();
        delete m_specialCharMgr;
        m_specialCharMgr = 0;
    }

    // 9. +0xb0 field_b0 -- shape A.
    if (m_menuMgr != 0) {
        ((cObject *)m_menuMgr)->ShutDownObject();
        delete (cObject *)m_menuMgr;
        m_menuMgr = 0;
    }

    // 10. +0xa8 field_a8 -- shape A.
    if (m_secondaryFxMgr != 0) {
        ((cObject *)m_secondaryFxMgr)->ShutDownObject();
        delete (cObject *)m_secondaryFxMgr;
        m_secondaryFxMgr = 0;
    }

    // 11. +0x98 field_98 -- shape A.
    if (m_npcTextMgr != 0) {
        ((cObject *)m_npcTextMgr)->ShutDownObject();
        delete (cObject *)m_npcTextMgr;
        m_npcTextMgr = 0;
    }

    // 12. +0x94 field_94 -- shape A.
    if (m_textBoxMgr != 0) {
        ((cObject *)m_textBoxMgr)->ShutDownObject();
        delete (cObject *)m_textBoxMgr;
        m_textBoxMgr = 0;
    }

    // 13. +0x84 field_84 -- shape A.
    if (m_foyerMgr != 0) {
        ((cObject *)m_foyerMgr)->ShutDownObject();
        delete (cObject *)m_foyerMgr;
        m_foyerMgr = 0;
    }

    // 14. +0x80 field_80 -- shape A.
    if (m_battleMgr != 0) {
        ((cObject *)m_battleMgr)->ShutDownObject();
        delete (cObject *)m_battleMgr;
        m_battleMgr = 0;
    }

    // 15. +0xc4 field_c4 -- shape A.
    if (m_reverbAreaMgr != 0) {
        ((cObject *)m_reverbAreaMgr)->ShutDownObject();
        delete (cObject *)m_reverbAreaMgr;
        m_reverbAreaMgr = 0;
    }

    // 16. +0xc0 field_c0 -- shape A.
    if (m_killSphereSupervisor != 0) {
        ((cObject *)m_killSphereSupervisor)->ShutDownObject();
        delete (cObject *)m_killSphereSupervisor;
        m_killSphereSupervisor = 0;
    }

    // 17. +0x78 field_78 -- shape A.
    if (m_secondaryMgr != 0) {
        ((cObject *)m_secondaryMgr)->ShutDownObject();
        delete (cObject *)m_secondaryMgr;
        m_secondaryMgr = 0;
    }

    // 18. +0x8c cStoryManager -- ShutDown() + delete + null, exactly like block 4 (both calls are the
    //     0x00479030 stub on PC; PS2 names them ShutDown__13cStoryManagerFv and __dt__...).
    if (m_storyMgr != 0) {
        m_storyMgr->ShutDown();
        delete m_storyMgr;
        m_storyMgr = 0;
    }

    // 19. +0x90 cOverlayTextureManager -- DESTRUCTOR ONLY: no ShutDown call exists for this slot.
    //     One guard only here (delete's own check folds into the caller's, the ScriptedEvents lever).
    if (m_overlayTextureMgr != 0) {
        delete m_overlayTextureMgr;
        m_overlayTextureMgr = 0;
    }

    // 20. +0x9c field_9c -- shape A.
    if (m_bodypartMgr != 0) {
        ((cObject *)m_bodypartMgr)->ShutDownObject();
        delete (cObject *)m_bodypartMgr;
        m_bodypartMgr = 0;
    }

    // 21. +0x70 field_70 -- RAW delete (no dtor at all) + null.
    if (m_pauseController != 0) {
        operator delete(m_pauseController);
        m_pauseController = 0;
    }

    // 22. +0x6c field_6c -- shape A.
    if (m_pauseDetector != 0) {
        ((cObject *)m_pauseDetector)->ShutDownObject();
        delete (cObject *)m_pauseDetector;
        m_pauseDetector = 0;
    }

    // 23. +0xcc cLegoFontManager -- real ShutDown (0x0042ce80, include/Font.h:40) then delete via the
    //     stub destructor -- and DELIBERATELY no null store on +0xcc (both oracles agree).
    if (m_fontMgr != 0) {
        m_fontMgr->ShutDown();
        delete m_fontMgr;
    }

    // 24. +0x74 cLocalisationStringsManager -- unregister it from the overlay manager singleton
    //     (thiscall on &gOverlayManager, so the callee pops: NO add esp after 0x004b3890), Destroy() its
    //     own buffers, delete it via the stub destructor, null. Every use RE-READS the slot -- the
    //     intervening calls invalidate it -- which is why the OG has three loads and two guards here.
    if (m_localisationMgr != 0) {
        gOverlayManager.UnregisterLocalisationManager(m_localisationMgr);
        m_localisationMgr->Destroy();
        delete m_localisationMgr;
        m_localisationMgr = 0;
    }

    // 25. base teardown -- cObject::ShutDownObject() 0x004a2fe0 (this stays in ESI: mov ecx,esi).
    cObject::ShutDownObject();
}

// cGameManager::~cGameManager()  (OG 0x00407240, 0x0b bytes) — restore the vtable (0x0052f528) @+0 then
// tail-call the cObject base destructor. PS2 0x002b5e90 has the same empty derived body;
// its optional delete is part of the ABI destructor, generated by VC6 as ??_G at 0x004071d0.
cGameManager::~cGameManager()
{
}

// cGameManager::SetHumanInputRecorded(cLegoRacer*, int)  (OG 0x0040a150, 0x20 bytes)
// Set the "input recorded" flag @+0x170 on the player-controller object for `racer`'s slot (the slot
// index lives at racer+0x58; ignored when >= 8).
void cGameManager::SetHumanInputRecorded(cLegoRacer *racer, int recorded)
{
    int slot = racer->m_playerSlot;
    const cControlLock lock(g_controlInterface);
    if (slot < MOST_RACERS)
        m_controllers[slot]->deviceId = recorded;   // TODO naming: ControlGeneric.h calls +0x170 deviceId
}

// cGameManager::StopMusic()  (OG 0x0040a3b0, 0x11 bytes)
// Tail-call the sound interface's Stop method (vtable +0x60) on the singleton.
void cGameManager::StopMusic()
{
    cSoundInterface::GetSoundSystem(1)->CdStopTrack();
}

// cGameManager::AssignController(cLegoRacer*)  (OG 0x00409fc0, 0x1f bytes; PS2 0x2bb2a0) -- give the
// racer's player slot a controller (no-op when the slot index @racer+0x58 is >= 8).
void cGameManager::AssignController(cLegoRacer *racer)
{
    int slot = racer->m_playerSlot;
    if (slot < MOST_RACERS)
        g_controlInterface->ReassignController(this, racer, slot, 0);
}

// cGameManager::UnassignController(cLegoRacer*)  (OG 0x00409fe0, 0x1f bytes; PS2 0x2bb2e0) -- mirror of
// AssignController with swapped object args and c/d.
void cGameManager::UnassignController(cLegoRacer *racer)
{
    int slot = racer->m_playerSlot;
    if (slot < MOST_RACERS)
        g_controlInterface->ReassignController(racer, this, 0, slot);
}

#include "MouseControl.h"
#include "Secondaries.h"          // cSecondaryManager::RequestExitGame

// cGameManager::DestroyEverPresentThings(int)  (OG 0x0040a1d0, 0x51 bytes; PS2 0x2bb500) -- tear down
// the always-loaded sub-systems (menu/text-box/sounds/special-char/fonts).
void cGameManager::DestroyEverPresentThings(int keep)
{
    if (!keep) {        // port: the pointer of the menus in a race
        if (m_secondaryMgr->m_mouse != 0)
            m_secondaryMgr->m_mouse->End();
        gTheGameManager.m_overlayTextureMgr->RemoveMouseCursorTextures();
    }
    m_menuMgr->ModeShutDown(keep ? eMenuModeFrontEnd : eMenuModePause);
    gTheGameManager.m_overlayTextureMgr->RemoveTextBoxTextures();
    m_secondaryMgr->RemoveSounds();
    m_specialCharMgr->UnloadTextures();
    m_fontMgr->DestroyFonts(keep != 0);
}

// cGameManager::FixUpFonts()  (OG 0x0040a230, 0x1b bytes; PS2 0x2bb570) -- re-fix the menu + screen-print
// fonts (PC cScreenPrint sub-object @+0x9bdc).
void cGameManager::FixUpFonts()
{
    m_menuMgr->FixUpFonts();
    m_screenPrint->FixUpFonts();
}

// cGameManager::LoadEverPresentThings(int)  (OG 0x0040a170, 0x59 bytes; PS2 0x2bb470) -- (re)load the
// always-loaded sub-systems (fonts/special-char/sounds/text-box/menu).
void cGameManager::LoadEverPresentThings(int keep)
{
    m_fontMgr->LoadFonts(keep != 0);
    FixUpFonts();
    m_specialCharMgr->LoadTextures();
    m_secondaryMgr->LoadSounds(keep);
    gTheGameManager.m_overlayTextureMgr->LoadTextBoxTextures();
    if (!keep)
        gTheGameManager.m_overlayTextureMgr->LoadMouseCursorTextures();     // port: for the menus in a race
    m_menuMgr->ModeInitialise(keep ? eMenuModeFrontEnd : eMenuModePause);
}

// cGameManager::CreateCamera(int, const cRect &, int, int) [inferred]  (OG 0x00408a10, 0x1d6 bytes) -- make viewport
// camera `index`; one that is heard gets the sound system's listener.
void cGameManager::CreateCamera(int index, const cRect &rect, int viewport, int withSound)
{
    sInitCObject object(0);
    sInitCamera init(object, rect, Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), Vector(0.0f, 0.0f, 0.0f),
                     (unsigned int)index, 0, 0, 0, 1, 0.01f);
    cCamera *camera = new cCamera(&init);
    m_cameras[index] = camera;
    camera->InitialiseObject();
    camera->m_active = 0;
    camera->m_viewer = viewport;
    if (withSound != 0) {
        cSoundInterface::GetSoundSystem(1)->ListenerAdd(&camera->m_objName, camera);
        camera->_unk34c = 1;
    } else {
        camera->m_affectsWorld = 0;
    }
}

// The whole screen. [inferred]
inline cRect FullScreenRect()
{
    return cRect(0, 0, g_screenSize->w, g_screenSize->h);
}

// cGameManager::CreateCameras()  (OG 0x004092d0, 0x169 bytes) -- the viewport cameras for the current split-screen
// mode, and with a split screen a third one over the whole screen.
void cGameManager::CreateCameras()
{
    switch (RaceData()->m_viewportLayout) {
    case 0:
        CreateCamera(0, FullScreenRect(), 0, 1);
        break;
    case 1: {
        int w = g_screenSize->w;
        int h = (int)((unsigned int)g_screenSize->h >> 1);
        CreateCamera(0, cRect(0, 0, w, h), 1, 1);
        CreateCamera(1, cRect(0, h, w, h), 2, 1);
        CreateCamera(2, FullScreenRect(), 0, 0);
        break;
    }
    case 2: {
        int w = (int)((unsigned int)g_screenSize->w >> 1);
        int h = g_screenSize->h;
        CreateCamera(0, cRect(0, 0, w, h), 1, 1);
        CreateCamera(1, cRect(w, 0, w, h), 2, 1);
        CreateCamera(2, FullScreenRect(), 0, 0);
        break;
    }
    }
}

// cGameManager::ResetCameraViewports()  (OG 0x00409440, 0x103 bytes, BARE `ret` at 0x00409542 then
// THIRTEEN `90`; PS2 ResetCameraViewports__12cGameManagerFv) -- lay the 3 viewport cameras @+0xe4..+0xec
// out for the current split-screen mode.
//
// **THE GUARD IS A SWITCH, NOT AN if/else CHAIN.** The OG spells it `mov eax,[gpRaceData+0x1c]` /
// `sub eax,0` / `jz` / `dec eax` / `jz` / `dec eax` / `jnz <ret>` -- the small-switch dispatch shape, with
// K (the lowest case label) = 0, which is why the first subtract is `sub eax,0` rather than a bare `dec`.
//
// **EACH cRect IS A BY-VALUE STRUCT ARGUMENT, NOT A NAMED LOCAL.** `sub esp,0x10` / `mov reg,esp` / four
// dword stores through that register / `call` is MSVC building the 16-byte argument in place, and
// cCamera::SetDimensions(cRect) taking it by value is what pins the field order to {x, y, w, h}.
//
// Both split cases end with their own m_cameras[2] call, as in PS2 0x2ba1b0; VC6 merges the two tails.
void cGameManager::ResetCameraViewports()
{
    switch (RaceData()->m_viewportLayout) {
    case 0:
        m_cameras[0]->SetDimensions(cRect(0, 0, g_screenSize->w, g_screenSize->h));
        return;
    case 1: {
        int w = g_screenSize->w;
        int h = (int)((unsigned int)g_screenSize->h >> 1);
        m_cameras[0]->SetDimensions(cRect(0, 0, w, h));
        m_cameras[1]->SetDimensions(cRect(0, h, w, h));
        m_cameras[2]->SetDimensions(cRect(0, 0, g_screenSize->w, g_screenSize->h));
        break;
    }
    case 2: {
        int w = (int)((unsigned int)g_screenSize->w >> 1);
        int h = g_screenSize->h;
        m_cameras[0]->SetDimensions(cRect(0, 0, w, h));
        m_cameras[1]->SetDimensions(cRect(w, 0, w, h));
        m_cameras[2]->SetDimensions(cRect(0, 0, g_screenSize->w, g_screenSize->h));
        break;
    }
    default:
        return;
    }
}

// ---------------------------------------------------------------------------------------------
// PlayBootVideos scaffolding.
#include "FileName.h"                 // sFileName -- PlayVideo takes one by CONST REFERENCE


// 0x00553888 -- a RUNTIME-FILLED .data name buffer, not an .rdata literal; src/brick/BrickBuilder.cpp
// already names it. It is the path PREFIX the movie names are appended to.

// 0x0049a390 -- ORACLE-ATTESTED. LR2.MAP 704-710 ("PS2 Play Movie.c") gives
// `GetVideoPlayer__15cVideoInterfaceFv`, the local static object `VideoInterface$1644`, and the player
// methods `PlayVideo__18cPS2VideoInterfaceFRC9sFileNamei`, `IsVideoPlaying`, `StopVideo`.
// The PC body is a Meyers singleton: guard bit 0 of 0x00578620, a one-time vptr store of 0x0053496c
// into the object at 0x00578624, an atexit thunk at 0x0049a3d0 (a bare `ret` -- a trivial dtor), then
// `mov eax,0x578624`. **PlayVideo's `const sFileName &` is what makes the 0x80-byte stack buffer an
// sFileName rather than a raw char array.**
#include "MovieTextureRenderer.h"   // eMovieSkip
#include "PlayMovie.h"

// cGameManager::PlayBootVideos()  (OG 0x0040a440, 0xf5 bytes, BARE `ret` at 0x0040a534 then ELEVEN
// `90`; PS2 PlayBootVideos__12cGameManagerFv @0x002BB950) -- play the three boot splash movies.
//
// **THE THREE STRINGS WERE READ FROM THE BYTES** at 0x0053e8ec / 0x0053e8cc / 0x0053e8ac, and the
// format at 0x0053e8a4 is literally "%s%s". Playback order is LEGO, then ATD (Attention to Detail, the
// developer), then LR2. **THE STORE ORDER INTO THE ARRAY IS THE REVERSE OF THE WALK ORDER** -- the OG
// fills [1],[2],[3] and only then [0], which is why the prefix assignment comes last.
//
// **THE TAIL IS THE FUNCTION-LOCAL-STATIC CONSTRUCT, IDENTICAL TO BonusGamesCommon.cpp's:** guard bit 0
// of 0x006ff500 gates the ctor + atexit(0x004038d0) on the object at 0x006ff520, then the same object is
// reset UNGUARDED. The ctor(int) aliases ResetTimer at 0x004a3810 by an ICF fold, so both statements
// compile to one call target -- the CONSTRUCT is what is matched, not the reloc.
void cGameManager::PlayBootVideos()
{
    const char *paths[3];

    m_bootVideosPlayed = 1;
    if (PortOption_Get(OPTION_SKIP_INTRO)) {        // port
        cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
        return;
    }
    paths[0] = "Game Data\\Movies\\LEGO splash.mpg";
    paths[1] = "Game Data\\Movies\\ATD splash.mpg";
    paths[2] = "Game Data\\Movies\\LR2 splash.mpg";

    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
    if (snd->IsSuspended() == 0)
        snd->Suspend();

    cVideoInterface *player = cVideoInterface::GetVideoPlayer();
    sFileName path;
    int i;
    for (i = 0; i < 3; i++) {
        strcpy(path.name, paths[i]);
        player->PlayVideo(path, SKIP_WITH_MORE_KEYS);       // port: in the original the first one cannot be skipped
    }

    cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);

    snd->Restore();
}


// cGameManager::PlayMusic(eMusicType,int)  (OG 0x0040a290, 0x106 bytes; PS2 0x002bb630) -- unless "/nomusic":
// stream "game data\music\<name>" where the name is the race world's (types 1 and 4), "bonus"
// (type 3) or "menu"; start at track `track` when positive, then apply the music volume to both channels.
void cGameManager::PlayMusic(int type, int track)
{
    if (CmdLine_HasArg("/nomusic"))
        return;
    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
    sFileName file;
    const char *name;
    switch (type) {
    case 1:
    case 4:
        switch (gpRaceData->m_world) {
        case 1: name = "arctic"; break;
        case 2: name = "dino"; break;
        case 3: name = "mars"; break;
        case 4: name = "xalax"; break;
        default: name = "sandybay"; break;
        }
        break;
    case 3:
        name = "bonus";
        break;
    default:
        name = "menu";
        break;
    }
    snprintf(file.name, std::size(file.name), "game data\\music\\%s", name);
    snd->CdStopTrack();
    snd->CdSetStreamingMusic(file, 1);
    if (track > 0)
        snd->CdPlayTrack(track);
    // Port: Sandy Bay has an intro and a tune for driving around that nothing plays.
    if (type == 2 && track == 1 && gpRaceData->m_world == 0 && HasRestoredContent()) {
        snd->CdStopTrack();
        snd->CdSetStreamingMusic(sFileName("game data\\music\\sandybay"), 1);
        snd->CdPlayTrack(3);
        snd->CdSetNextTrack(4);
    }
    float volume = gpGameData->m_soundSetting98;
    snd->CdSetVol(volume, volume);
}

// cGameManager::SetCamerasActive()  (OG 0x004095b0, 0x21 bytes; PS2 0x2ba3f0) -- activate each of the
// 3 viewport cameras @+0xe4..+0xec that is present.
void cGameManager::SetCamerasActive()
{
    for (int i = 0; i < 3; i++)
        if (m_cameras[i] != 0)
            m_cameras[i]->SetCameraActive();
}

// cGameManager::ResetInGameManagers()  (OG 0x004091a0, 0x34 bytes; PS2 0x2b92f0) -- reset the two
// in-game managers @+0xac/+0xa4 (vtable slot 4) then reset the flame-trails effect @(+0xa4)->+0x88.
void cGameManager::ResetInGameManagers()
{
    // vtable slot 4 is cObject's InitialiseObject slot: re-initialising IS the reset.
    cObject *m1 = (cObject *)m_weaponsMgr;
    if (m1 != 0)
        m1->InitialiseObject();
    cEffectsManager *m2 = m_effectsMgr;
    if (m2 != 0)
        m2->InitialiseObject();                    // InitialiseObject (slot 4)
    m_effectsMgr->flameTrails->Reset();
}

// cGameManager::ReinitialiseObjectsAndManagers()  (OG 0x004086e0, 0x30; PS2 0x2b8520) -- re-init every game
// object, reset the in-game managers, then reseed the RNG singleton from its saved seed and re-arm it.
void cGameManager::ReinitialiseObjectsAndManagers()
{
    cObjectList::GetpObjList()->ReInitialiseAllObjects();
    ResetInGameManagers();
    cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
    random->a0.m_state = random->m_netSeed[0];
    random->b0.m_state = random->m_netSeed[1];
    random->m_randomEnabled = 1;
}

// cGameManager::DestroyCameras()  (OG 0x00409550, 0x5f bytes; PS2 0x2ba330) -- tear down each of the 3
// cameras @+0xec..+0xe4: stop its sounds (if the +0x34c flag is set), ShutDown, delete, null the slot.
// REIMPLEMENTED FLOOR (CF 94.1%, all 5 backends): the OG emits a REDUNDANT delete-null-check
// `test esi,esi; jz; call [eax]` (the scalar-deleting-dtor guard) even though `cam` is provably non-null
// inside `if(cam!=0)`. The intervening virtual ShutDown() call makes MSVC6's OG build re-emit the guard;
// every vendored backend elides it. Documented genuine "delete-null-check elision" floor. Not blessed.
void cGameManager::DestroyCameras()
{
    for (int i = 2; i >= 0; i--) {
        if (m_cameras[i] != 0) {
            cCamera *cam = m_cameras[i];
            if (cam->_unk34c != 0) {
                cSoundInterface::GetSoundSystem(1)->ListenerRemove(m_cameras[i]);
                cam->_unk34c = 0;
            }
            cam->ShutDownObject();
            delete cam;
            m_cameras[i] = 0;
        }
    }
}

#include "LoadingScreens.h"       // cLoadingScreensManager: SetLoadingProgress / Update / End
#include "ActorFactory.h"
#include "LegoRacer.h"            // cLegoRacer::CreateARacer (static)
#include "ScriptTriggerManager.h" // cTriggerManager::Instance
#include "MemorySystem.h"         // cMemorySystem::GetMemorySys / ReadAllMemory
#include "Renderer.h"             // gpRenderer @0x00549dfc

// The loading-screen singleton End() is called on. NOTE it is a DIFFERENT object from the one this
// manager drives for progress: SetLoadingProgress/Update take `this->+0xd4`, but End takes this global.
// Not declared anywhere else in the tree; address-named.
// g_loadingScreens5544cc: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)


// cGameManager::LoadFoyer()  (OG 0x004095e0, 0x296 bytes; PS2 0x2ba450) -- load the foyer world end to end,
// posting loading-screen progress between each stage.
//
// TWO RECEIVER FACTS THAT ONLY THE LISTING SHOWS (Ghidra's decompile drops ECX): the progress pair
// SetLoadingProgress/Update runs on `this->+0xd4`, but End() runs on the SEPARATE singleton at 0x005544cc;
// and SwitchFireWorks' receiver is `(*(this+0xa4))->+0x80`, not the story manager that supplies its arg.
//
// BRANCH-ARM ORDER, checked against the OG before compiling: the layer-mask `jz` jumps to the "Foyer"
// case, so the FALL-THROUGH is the NON-ZERO ("Explore") arm and the source tests non-zero first.
void cGameManager::LoadFoyer()
{
    cTimed timed("Loading the foyer");
    if (m_foyerMgr->m_pending != 0)
        m_world->LoadLayerMask(String24("Explore"), 1);
    else
        m_world->LoadLayerMask(String24("Foyer"), 1);

    m_loadingScreensMgr->SetLoadingProgress(0.25f);
    m_loadingScreensMgr->Update(0);
    m_world->InitialiseGameObjects(0.25f, 0.8f);

    sInitHUDManager init(sInitCObject(2, String24("HUD Manager")), 2);
    m_hudMgr = new cHUDManager(&init);
    m_hudMgr->InitialiseObject();
    m_hudMgr->m_State.SetFlag22(1);

    m_loadingScreensMgr->SetLoadingProgress(0.9f);
    m_loadingScreensMgr->Update(0);

    gpRaceData->m_players[0].m_viewport = 0;
    gpRaceData->m_racers[0] = cLegoRacer::CreateARacer(0);
    m_foyerMgr->m_racer = gpRaceData->m_racers[0];

    m_loadingScreensMgr->SetLoadingProgress(0.95f);
    m_loadingScreensMgr->Update(0);
    CachePlayerExpressions(1);
    m_loadingScreensMgr->SetLoadingProgress(0.97f);
    m_loadingScreensMgr->Update(0);

    if (m_foyerMgr->m_pending == 0)
        m_foyerMgr->LoadJumpPointScripts(m_worldIndex);

    cTriggerManager *trig = cTriggerManager::Instance();
    trig->m_storyMode = 1;
    trig->m_racer = gpRaceData->m_racers[0];

    m_loadingScreensMgr->SetLoadingProgress(0.99f);
    m_loadingScreensMgr->Update(0);

    cFireWorkManager *firework = m_effectsMgr->firework;
    firework->SwitchFireWorks(m_storyMgr->ShouldFireworksBeOn());

    m_loadingScreensMgr->SetLoadingProgress(1.0f);
    m_loadingScreensMgr->Update(0);
    gTheGameManager.m_loadingScreensMgr->End();

    if (gpRenderer->SetLoadingState(2) == 0)
        cSecondaryManager::RequestExitGame();

    ResetCameraViewports();
    gpGameData->m_i218 = gpRenderer->GetVideoRAMScheme();
    cSoundInterface::GetSoundSystem(1)->UpLoadAllSounds();
    cMemorySystem::GetMemorySys()->ReadAllMemory();
}

// --- views the LoadTrack body below needs. Derived from the 0x00409950 listing alone; nothing here
// is quoted from another compiland's model, and no offset below is unattested by THIS body. ---------
#include "Object.h"                 // sInitCObject (ctl +0x00 / name +0x04 / owner +0x1c) + cObject


struct cLayerMask;   // pointer-only 3rd parameter of the named-object lookup below

// cGameManager::LoadTrack()  (OG 0x00409950, 0x4FA = 1274 bytes; PS2 0x002ba910) -- bring the race up:
// reseed the RNG, build the race manager (+0x7c) when the mode is a track, load the Static and the
// per-mode layer masks, initialise the game objects, build the HUD manager (+0x88), hook the AI and
// checkpoint supervisors into the race manager, spawn any missing racers, then wire triggers,
// fireworks and the network loader and kick the sound/memory systems.
//
// EXTENT: LR2.MAP:16831 claims 0x770 (the PS2 size). PC measures 0x4FA -- one `ret` at 0x00409e49, six
// 90 pads, and a fresh __thiscall prologue at the 16-aligned 0x00409e50. PC WINS; the conflict is
// recorded, not fixed toward the PS2. Evidence packet:
// docs/evidence/gamecontrol/evidence-00409950-LoadTrack-2026-10-20-liebig-ix.md
//
// WHAT THE LISTING SAYS AND A DECOMPILE HIDES:
//   * ZERO FPU instructions in the whole body -- every progress value is an inline `push imm32`, so the
//     floats below are source literals (each round-trips to its exact 32-bit pattern), not results.
//   * ZERO IAT references, so nothing here is forced through a thunk.
//   * The mode field (+0x58) is an INT compared against 4 / 5 / 6 -- it is NOT the second vtable the
//     card warns about for other classes (this body never uses it as a base register for a vptr fetch).
//   * The checkpoint-supervisor store at [race+0x64] is UNGUARDED -- no null test on the race manager,
//     unlike the AI-supervisor store at +0x68 two statements earlier, which IS guarded.
void cGameManager::LoadTrack()
{
    cTimed timed("Loading the track");
    cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
    random->SetNetSeed(0, random->a0.m_state);
    random->SetNetSeed(1, random->b0.m_state);
    unsigned int seed;
    if (StateHash_GetSeed(seed)) {
        random->SetNetSeed(0, seed);
        random->SetNetSeed(1, seed);
        random->a1.m_state = random->b1.m_state = seed;     // decoration and the views of the demo camera, which is where one hears from
    }
    random->m_randomEnabled = 0;

    if (m_gameMode == 4) {
        sInitRaceManager init(sInitCObject(2, String24("Race Manager"), String24("")));
        m_raceMgr = new cRaceManager(&init);
        m_raceMgr->m_State.SetFlag22(1);
        m_raceMgr->InitialiseObject();
    }

    m_loadingScreensMgr->SetLoadingProgress(0.23f);
    m_loadingScreensMgr->Update(0);
    m_world->LoadLayerMask(String24("Static"), 1);
    m_loadingScreensMgr->SetLoadingProgress(0.24f);
    m_loadingScreensMgr->Update(0);

    // The layer NAME is sprintf'd per mode, and a mode outside 4/5/6 leaves the buffer untouched --
    // the OG really does hand String24 an uninitialised buffer in that case, so no default is written.
    char buf[20];
    if (m_gameMode == 4)
        snprintf(buf, std::size(buf), "Track %d", gpRaceData->m_track);
    else if (m_gameMode == 5)
        snprintf(buf, std::size(buf), "Battle");
    else if (m_gameMode == 6)
        snprintf(buf, std::size(buf), "Bonus");
    m_world->LoadLayerMask(String24(buf), 0);

    m_loadingScreensMgr->SetLoadingProgress(0.25f);
    m_loadingScreensMgr->Update(0);
    m_world->InitialiseGameObjects(0.25f, 0.85f);

    sInitHUDManager init(sInitCObject(2, String24("HUD Manager")), 0);
    if (m_gameMode == 6)
        init.mapMode = 1;
    m_hudMgr = new cHUDManager(&init);
    m_hudMgr->InitialiseObject();
    m_hudMgr->m_State.SetFlag22(1);

    m_loadingScreensMgr->SetLoadingProgress(0.9f);
    m_loadingScreensMgr->Update(0);

    if (m_gameMode != 5) {
        // The AI supervisor is looked up under the BONUS name and only re-named for a track; the
        // buffer is the String24 itself, so the sprintf overwrites what the ctor just wrote.
        String24 aiName("AI Supervisor Bonus");
        if (m_gameMode == 4)
            snprintf(aiName.d, std::size(aiName.d), "AI Supervisor Track %d", gpRaceData->m_track);
        cObject *ai = cObject::GetcObject(aiName, 1, 0);
        if (m_raceMgr != 0)
            m_raceMgr->m_aiSupervisor = ai;
    }

    if (m_gameMode == 4) {
        String24 cpName;
        snprintf(cpName.d, std::size(cpName.d), "CP Supervisor Track %d", gpRaceData->m_track);
        cCheckPointSupervisor *cp = (cCheckPointSupervisor *)cObject::GetcObject(cpName, 1, 0);
        m_raceMgr->m_checkPoints = cp;
        cp->SetLaps(gpRaceData->m_numLaps, gpRaceData->m_gameMode == 5);

        if (gpRaceData->m_gameMode == 6) {
            gTheGameManager.m_storyMgr->SetStoryRaceDifficulty();
        } else {
            switch (gpRaceData->m_world) {
            default:
                gpRaceData->m_difficulty = 0.7f;
                break;
            case 2:
                gpRaceData->m_difficulty = 0.5f;
                break;
            case 0:
                gpRaceData->m_difficulty = 0.35f;
                break;
            }
            if (gpRaceData->m_mode == 2)        // port: an option of the host
                gpRaceData->m_difficulty *= m_networkControl->GetStrengthFactor();
        }
    }

    // Racer slots: the pointer array is at +0x28 (stride 4) and the record array at +0x58 (stride
    // 0x344); a record flag of 1 adopts the running spawn counter, anything else poisons the slot
    // with -1. TODO(packet T5): the record stride is attested by this loop alone.
    int nSpawned = 0;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_racers[i] == 0) {
            if (gpRaceData->m_players[i].m_control == 1)
                gpRaceData->m_players[i].m_viewport = nSpawned++;
            else
                gpRaceData->m_players[i].m_viewport = -1;
            gpRaceData->m_racers[i] = cLegoRacer::CreateARacer(i);
        }
    }

    m_loadingScreensMgr->SetLoadingProgress(0.95f);
    m_loadingScreensMgr->Update(0);
    CachePlayerExpressions(1);
    m_loadingScreensMgr->SetLoadingProgress(0.98f);
    m_loadingScreensMgr->Update(0);

    cTriggerManager *trig = cTriggerManager::Instance();
    if (gpRaceData->m_storyActive != 0) {
        trig->m_storyMode = 1;
        trig->m_racer = gpRaceData->m_racers[0];
    } else {
        trig->m_storyMode = 0;
    }

    // The receiver is loaded BEFORE the argument is computed (the OG reads [(this+0xa4)+0x80] into a
    // callee-saved register, THEN calls ShouldFireworksBeOn, then moves it back into ecx) -- a hoisted
    // local is the spelling that keeps that order; the inline cast form evaluates the argument first.
    cFireWorkManager *fw = m_effectsMgr->firework;
    fw->SwitchFireWorks(m_storyMgr->ShouldFireworksBeOn());

    if (m_networkControl->m_netMode != 3)
        m_networkControl->LoadingComplete();

    m_loadingScreensMgr->SetLoadingProgress(1.0f);
    m_loadingScreensMgr->Update(0);
    gTheGameManager.m_loadingScreensMgr->End();

    if (gpRenderer->SetLoadingState(2) == 0)
        cSecondaryManager::RequestExitGame();

    ResetCameraViewports();
    gpGameData->m_i218 = gpRenderer->GetVideoRAMScheme();

    if (m_gameMode == 4)
        m_raceMgr->LoadSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr();

    // Slot 14 of the sound singleton: the table the getter's own ctor installs puts a CRT purecall
    // stub here, so the concrete table must be installed by a later path. Positional name, INFERRED;
    // do not read it as an attested method (packet TODO T2).
    cSoundInterface::GetSoundSystem(1)->UpLoadAllSounds();
    cMemorySystem::GetMemorySys()->ReadAllMemory();
}

// cGameManager::CachePlayerExpressions(int)  (OG 0x0040a250, 0x36 bytes; PS2 0x2bb5b0) -- for each of the
// 8 player slots, cache the current face expression via the bodypart manager (@+0x9c). No-op when the active
// world/face-set index (story session @0x53e3c0 +0x374) is negative. Body-confirmed = PS2 CachePlayerExpressions.
void cGameManager::CachePlayerExpressions(int expr)
{
    // +0x374 of the race block = word 1 of the first player record's sCharacter (+0x4c + 0x324 + 4).
    int set = RaceData()->m_players[0].m_character.face;
    if (set >= 0) {
        int i = 0;
        do {
            m_bodypartMgr->CacheFace(set, i, expr);
            i++;
        } while (i < 8);
    }
}

// cGameManager::cGameManager(sInitGameManager*)  (OG 0x00406fa0, 0x1f9; PS2 0x002b5a50) -- the singleton's
// constructor (run by the CRT initialiser 0x00406f50 on gTheGameManager). PS2 statement shape: cObject base
// (eObjType 9), then the mem-initialisers in declaration order -- every sub-manager slot zeroed EXCEPT +0xa8
// (secondary effects), +0xc8 (demo) and +0xcc (font), which neither build stores -- world index -1, then the
// embedded sGameData / sRaceData member construction, then a body loop clearing the three cameras (PS2
// 0x2b5cd8: index loop i < 3).
cGameManager::cGameManager(sInitGameManager *init)
    : cObject(9, init, 0),
      m_gameMode(0), m_stateStarted(0), m_pendingWorld(-1), m_bootVideosPlayed(0),
      m_pauseDetector(0), m_pauseController(0), m_localisationMgr(0), m_secondaryMgr(0), m_raceMgr(0),
      m_battleMgr(0), m_foyerMgr(0), m_hudMgr(0), m_storyMgr(0), m_overlayTextureMgr(0), m_textBoxMgr(0),
      m_npcTextMgr(0), m_bodypartMgr(0), m_uniqueBlocks(0), m_effectsMgr(0), m_weaponsMgr(0), m_menuMgr(0),
      m_specialCharMgr(0), m_networkControl(0), m_bonusGameMgr(0), m_killSphereSupervisor(0),
      m_reverbAreaMgr(0), m_collisionSfxMgr(0), m_loadingScreensMgr(0), m_credits(0), m_world(0),
      m_worldIndex(-1)
{
    for (int i = 0; i < 3; i++)
        m_cameras[i] = 0;
}

// cGameManager::SetDefaultControllerMappings(sLegoControllerMappings*, eDeviceType, int)  (OG 0x0040a000,
// 0x141 bytes; PS2 0x2bb310) -- fill a controller-mapping struct with the default button
// bindings for `device`/`player`: header (player,device,enabled), a 9-entry action loop zeroed, a 2-entry
// pair zeroed, the fixed action-id table, then the per-player default DInput key scancodes (player 0 vs
// non-0). Body-confirmed = PS2 SetDefaultControllerMappings (identical scancode blocks; `this` unused).
void cGameManager::SetDefaultControllerMappings(sLegoControllerMappings *map, int device, int player)
{
    map->m_player = player;
    map->m_device = device;
    map->m_enabled = 1;

    int i;
    for (i = 0; i < 9; i++) {
        map->m_altAction[i].axis = 0;
        map->m_action[i].axis = 0;
    }
    for (i = 0; i < 2; i++)
        map->m_pair[i].axis = 0;

    // The joypad bindings.
    map->m_altAction[0].button = 0;
    map->m_altAction[1].button = 3;
    map->m_altAction[2].button = 4;
    map->m_altAction[3].button = 6;
    map->m_altAction[4].button = 7;
    map->m_altAction[5].button = 1;
    map->m_altAction[6].button = 2;
    map->m_altAction[7].button = 1;
    map->m_altAction[7].axis = 2;
    map->m_altAction[8].button = 1;
    map->m_altAction[8].axis = 1;

    // DirectInput key codes.
    if (player == 0) {
        map->m_pair[0].button = 0xcb;
        map->m_pair[1].button = 0xcd;
        map->m_action[0].button = 0xc8;
        map->m_action[1].button = 0x39;
        map->m_action[2].button = 0xd0;
        map->m_action[3].button = 2;
        map->m_action[4].button = 3;
        map->m_action[5].button = 4;
        map->m_action[6].button = 5;
        map->m_action[7].button = 6;
        map->m_action[8].button = 7;
    } else {
        map->m_pair[0].button = 0x4b;
        map->m_pair[1].button = 0x4d;
        map->m_action[0].button = 0x48;
        map->m_action[1].button = 0x4c;
        map->m_action[2].button = 0x50;
        map->m_action[3].button = 0xd2;
        map->m_action[4].button = 0xc7;
        map->m_action[5].button = 0xc9;
        map->m_action[6].button = 0xd3;
        map->m_action[7].button = 0xcf;
        map->m_action[8].button = 0xd1;
    }
}

// ⛔⛔ 0x004278d0 MOVED TO src/secondaries/Secondaries.cpp AT t1245. LR2.MAP puts
// RemoveSounds__17cSecondaryManagerFv in Secondaries.cpp (PS2 .text 0x002A1DC0, immediately
// after LoadSounds 0x002A1B60 -- and the PC holds the same pair in the same order at
// 0x004276e0 / 0x004278d0). include/GameControl.h's view has said so on the declaration all
// along: "0x004278d0 = cSecondaryManager::RemoveSounds() (PS2 0x002A1DC0)".
//
// The call site above stays -- only the DEFINITION left, and the view in include/GameControl.h
// is [declared-only] for it now. The class is NOT renamed to cSecondaryManager: that class
// lives in include/Secondaries.h, which TEN TUs include, so the rename would re-gate all ten
// for a cosmetic change. It is recorded as OWED.


// ===== cGameManager::GetLR2DirectoryPath ==============================================================
#include "IniFile.h"
#include "PlatformFile.h"
#include <string.h>     // strcat -> inlined (/O2 /Oi) to the OG's scasb + rep-movs append
#include "File.h"       // cFileCat, FileExists

// settings.ini in the game's folder below the documents. Port only.
static void GetSettingsPath(sDirectoryName &path, int makeDirs)
{
    cGameManager::GetLR2DirectoryPath(path, makeDirs);
    strcat(path.path, "\\settings.ini");
}

// Nobody can change what they cannot find, so the file is there from the first start on. The README has the same list. The language is only a comment: without
// one the game asks for it, or takes that of the saved game.
void cGameManager::CreateSettings()
{
    static const char text[] = "; Settings of LEGO Racers 2. They are read when the game starts. What they do is in README.md.\n"
                               "\n"
                               "[Game]\n"
                               "; 0 to 8. Without it the game asks, or takes the language of the saved game.\n"
                               ";Language = 3\n"
                               "CarBricks = 36\n"
                               "Restored = 0\n"
                               "SmartBosses = 0\n"
                               "; 1 = all worlds, tracks and cars in games with several players, also those not yet won\n"
                               "UnlockMultiplayer = 0\n"
                               "\n"
                               "[Rendering]\n"
                               "; 0 = automatic, 1 = modern, 2 = Vulkan, 3 = OpenGL\n"
                               "Renderer = 0\n"
                               "; Of the modern renderer: 0 = as fits the graphics card, 1 = low, 2 = middle, 3 = high, 4 = highest\n"
                               "Quality = 0\n"
                               "; 0 = every pixel, 1 = quality, 2 = balanced, 3 = performance\n"
                               "Upscaling = 0\n"
                               "FSR = 0\n"
                               "HDR = 0\n"
                               "MotionBlur = 0\n"
                               "DepthOfField = 0\n"
                               "RayReflections = 0\n"
                               "; The next ones are for all renderers\n"
                               "FullScreen = 1\n"
                               "Dithering = 1\n"
                               "AntiAliasing = 0\n"
                               "WriteOnlyVBs = 1\n"
                               "LargeVBs = 1\n"
                               "HardwareTransformAndLighting = 1\n"
                               "NVidia = 0\n"
                               "VSync = 1\n"
                               "TripleBuffer = 0\n"
                               "; Pictures per second at most, 0 = no limit\n"
                               "FrameRate = 0\n"
                               "; Pictures run ahead of the calculation, so that the controls are seen sooner\n"
                               "LessLag = 1\n"
                               "; The picture in full screen, 0 = the size of the screen\n"
                               "Width = 0\n"
                               "Height = 0\n"
                               "GraphicsDetail = 10\n"
                               "EffectsDetail = 10\n"
                               "TextureCompression = 1\n"
                               "\n"
                               "[Network]\n"
                               "; The name or the address of a server for games over the internet, such as server.example.org\n"
                               "Server =\n"
                               "; Of the games that you open, also in the lobby under \"Race options\": 0 to 15, and 0 = easy, 1 = medium, 2 = hard\n"
                               "ComputerDrivers = 0\n"
                               "Strength = 1\n";
    sDirectoryName path;
    GetSettingsPath(path, 1);
    if (PlatformPathExists(path.path))
        return;
    cPlatformFile *const file = PlatformOpenFile(path.path, FILE_MODE_WRITE);
    const int size = (int)sizeof(text) - 1, written = PlatformWriteFile(file, text, size);
    if (!PlatformCloseFile(file) || written != size)
        Log("settings.ini could not be written.");
}

int cGameManager::ReadSetting(const char *section, const char *name, int *value)
{
    sDirectoryName path;
    GetSettingsPath(path, 0);
    return ReadIniNumber(path.path, section, name, value);
}

// What the game was meant to have and does not offer: docs/RESTORED.md. Asked once, so it cannot change in the middle of a game.
int cGameManager::HasRestoredContent()
{
    return PortOption_Get(OPTION_RESTORED);
}

// The bosses of Mars and the Arctic look for obstacles, as all other drivers do: docs/BUGS.md. Changes their races, so only on request.
int cGameManager::HasSmartBosses()
{
    return PortOption_Get(OPTION_SMART_BOSSES);
}

// Everything can be chosen in a game with several players, on one computer or over the network. Only the menus ask, the saved games stay as they are.
int cGameManager::IsAllUnlocked()
{
    return PortOption_Get(OPTION_UNLOCK_MULTIPLAYER) && (gpRaceData->m_mode == 1 || gpRaceData->m_mode == 2);
}

int cGameManager::ReadSettingText(const char *section, const char *name, char *value, int size)
{
    sDirectoryName path;
    GetSettingsPath(path, 0);
    return ReadIniText(path.path, section, name, value, size);
}

int cGameManager::WriteSetting(const char *section, const char *name, int value)
{
    sDirectoryName path;
    GetSettingsPath(path, 1);
    return WriteIniNumber(path.path, section, name, value);
}

// cGameManager::LanguageSetting(int, int *)  (OG 0x0040a540, 0xb9 bytes; PC-only, name [inferred]) -- write or read the
// language, in the original the value "Language" in the registry. 1 when a language number below 9 went through.
int cGameManager::LanguageSetting(int write, int *language)
{
    if (write)
        return *language >= 0 && *language < 9 && WriteSetting("Game", "Language", *language);
    return ReadSetting("Game", "Language", language) && *language >= 0 && *language < 9;
}

void cGameManager::GraphicsSettings(int write)
{
    const struct {
        const char *name;
        int        *value, best, most;
    } options[] = {
        { "GraphicsDetail", &gpGameData->m_numRacersSetting, 10, 10 },
        { "EffectsDetail", &gpGameData->m_i210, 10, 10 },
        { "TextureCompression", &gpGameData->m_i214, 1, 5 },
    };
    for (const auto &option : options) {
        if (write)
            WriteSetting("Rendering", option.name, *option.value);
        else if (!ReadSetting("Rendering", option.name, option.value) || *option.value < 1 || *option.value > option.most)
            *option.value = option.best;
    }
    gpRenderer->SetOptions(gpGameData->m_numRacersSetting, gpGameData->m_i210, gpGameData->m_i214);
}

// cGameManager::SetUpPhotoDirectory() [inferred]  (OG 0x0040a760, 0x67 bytes; PC-only)
void cGameManager::SetUpPhotoDirectory()
{
    sDirectoryName directory;
    GetLR2DirectoryPath(directory, 1);
    strcat(directory.path, "\\Photos");
    SetScreenshotDirectory(directory);
}

// cGameManager::GetLR2DirectoryPath(sDirectoryName&, int)  (OG 0x0040a7d0, 0x91; LR2.MAP-named, PC-only body)
// -- "<My Documents>\Games\LEGO Racers 2", creating each level on the way when makeDirs is set.
void cGameManager::GetLR2DirectoryPath(sDirectoryName &dir, int makeDirs)
{
    if (PlatformHasDataFolder()) {
        strcpy(dir.path, DATA_FOLDER);
        return;
    }
    // What is added below and by the callers has to fit as well. The original wrote past the end.
    if (!PlatformDocumentsFolder(dir.path, sizeof(dir.path) - 64))
        strcpy(dir.path, ".");
    strcat(dir.path, "\\Games");
    if (makeDirs)
        PlatformCreateFolder(dir.path);
    strcat(dir.path, "\\LEGO Racers 2");
    if (makeDirs)
        PlatformCreateFolder(dir.path);
}


#include "LegoCheats.h"      // cLegoCheatDetector::activeCheats
#include "BattleManager.h"   // cBattleManager::m_state
#include "SecondaryEffectsManager.h"   // cSecondaryEffectsManager::m_effect
#include "ScreenFades.h"     // cEffectScreenFades::ScreenFade
#include "BonusGames.h"      // cBonusGameManager::Begin


inline float cCredits::GetLineBottom(cTextString *&line)
{
    if (line == 0)
        return -1.0f;
    return line->GetStringHeight() + line->props.position.y;
}

inline int cCredits::IsLineVisible(cTextString *line)
{
    if (line == 0)
        return 0;
    float top = line->props.position.y;
    if (line->GetStringHeight() + line->props.position.y > windowTop.y && top < windowBottom.y)
        return 1;
    return 0;
}

// One frame of the credits: move every line, show the ones inside the window, stop when the last one has left it.
inline void cCredits::Update()
{
    sCreditsString *p = lines;
    for (int i = 0; i < count; i++) {
        p->m_text->MovePosition(sPoint(0.0f, scrollSpeed));
        cTextString *line = p->m_text;
        line->SetVisibility(IsLineVisible(line));
        p++;
    }
    if (GetLineBottom(lines[count - 1].m_text) < windowTop.y)
        Stop();
}

#include "WeaponsManager.h"   // cWeaponsManager
#include "UniqueBlocks.h"   // cLegoUniqueBlocks, sInitUniqueBlocks
#include "CollisionSFXHolder.h"   // cCollisionSFXManager

// cGameManager::CreateInGameManagers(float, float)  (OG 0x00408bf0, 0x58a bytes; PS2 0x002b8960) -- make the managers a
// world needs: effects, weapons, the unique blocks of the racers' cars, the NPCs, the face textures of the human players, the
// bonus game and the collision sounds. The loading bar moves from `from` to `to` meanwhile.
void cGameManager::CreateInGameManagers(float from, float to)
{
    float range = to - from;

    sInitEffectsManager effectsInit(sInitCObject(2, String24("Effects Manager"), String24("")));
    m_effectsMgr = new cEffectsManager(&effectsInit);
    m_effectsMgr->m_State.SetFlag22(1);
    m_effectsMgr->InitialiseObject();
    m_loadingScreensMgr->SetLoadingProgress(range * 0.1f + from);
    m_loadingScreensMgr->Update(0);

    sInitWeaponsManager weaponsInit(sInitCObject(2, String24("Weapons Manager"), String24("")));
    m_weaponsMgr = new cWeaponsManager(&weaponsInit);
    m_weaponsMgr->m_State.SetFlag22(1);
    m_weaponsMgr->InitialiseObject();
    float blocksFrom = range * 0.2f + from;
    m_loadingScreensMgr->SetLoadingProgress(blocksFrom);
    m_loadingScreensMgr->Update(0);

    sBrickCreationWrapper *cars[MOST_RACERS];
    int i;
    for (i = 0; i < MOST_RACERS; i++)
        cars[i] = &gpRaceData->m_players[i].m_carData;
    sInitCObject object(2, String24("NoName"), String24(""));
    sInitUniqueBlocks blocksInit(object, UniqueBrickNamesFile, cars,
                                 gpRaceData->m_numRacers);
    blocksInit.progressFrom = blocksFrom;
    float blocksRange = range * 0.7f;
    blocksInit.progressTo = blocksRange + from;
    m_uniqueBlocks = new cLegoUniqueBlocks(&blocksInit);
    m_uniqueBlocks->InitialiseObject();
    m_npcTextMgr->LoadNPCs(gpRaceData->m_world);
    m_loadingScreensMgr->SetLoadingProgress(range * 0.75f + from);
    m_loadingScreensMgr->Update(0);

    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    for (i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_players[i].m_control == 1)
            textures->LoadPlayerFaceTextures(&gpRaceData->m_players[i].m_character);
    }
    m_loadingScreensMgr->SetLoadingProgress(range * 0.8f + from);
    m_loadingScreensMgr->Update(0);

    m_bonusGameMgr = cBonusGameManager::Build(gpRaceData->m_world);
    m_loadingScreensMgr->SetLoadingProgress(range * 0.9f + from);
    m_loadingScreensMgr->Update(0);

    sInitCObject collSFXInit(2, String24("CollSFX Manager"), String24(""));
    m_collisionSfxMgr = new cCollisionSFXManager(&collSFXInit);
    m_collisionSfxMgr->InitialiseObject();
    m_loadingScreensMgr->SetLoadingProgress(range + from);
    m_loadingScreensMgr->Update(0);
}

// cGameManager::LoadWorld()  (OG 0x00408710, 0x136 bytes; PS2 0x002b8580) -- put the loading screen up and make
// everything the world needs: the ever-present things, the cameras, the in-game managers and the world itself.
void cGameManager::LoadWorld()
{
    cTimed timed("Loading the world");
    gpRenderer->SetVideoRAMScheme((eVideoRAMScheme)gpGameData->m_i218);
    gpRenderer->SetLoadingState(0);
    cLoadingScreensManager *loading = gTheGameManager.m_loadingScreensMgr;
    loading->Begin(0);
    if (gpRenderer->SetLoadingState(2) == 0)
        cSecondaryManager::RequestExitGame();
    loading->Update(1);
    gpRenderer->SetLoadingState(1);
    LoadEverPresentThings(0);
    loading->SetLoadingProgress(0.05f);
    loading->Update(0);
    CreateCameras();
    loading->SetLoadingProgress(0.06f);
    loading->Update(0);
    CreateInGameManagers(0.06f, 0.2f);
    cCinematicDirector::Instance();
    cTriggerManager::Instance();
    loading->SetLoadingProgress(0.21f);
    loading->Update(0);
    Log("Loading the world %s", GetWorldName(gpRaceData->m_world));
    m_world = new cLegoWorld(*(sFileName *)GetWorldName(gpRaceData->m_world));
    m_world->InitialiseObject();
    loading->SetLoadingProgress(0.22f);
    loading->Update(0);
    m_worldIndex = gpRaceData->m_world;
    Log("The world is loaded.");
}

// cGameManager::UpdateObject(float)  (OG 0x004082a0, 0x3e1 bytes, then the jump table; PS2 0x002b8070) -- the game's
// state machine: front end, load the world, leave it, foyer, track, battle, bonus game. Each of the last four loads
// what it needs in its first frame.
int cGameManager::UpdateObject(float /*dt*/)
{
    switch (m_gameMode) {
    case 0:
        if (m_stateStarted == 0) {
            m_secondaryFxMgr->m_effect->ScreenFade(0, 0.0f);
            Log("The menu begins.");
            m_secondaryMgr->Begin();
            m_stateStarted = 1;
        }
        break;
    case 1: {
        if (m_secondaryMgr->m_frontEndLoaded != 0)
            m_secondaryMgr->FinishFrontEnd(1);
        m_secondaryMgr->SetRaceData();
        if (CmdLine_HasArg("/foyer")) {
            m_gameMode = 3;
        } else {
            if (CmdLine_HasArg("/track")) {
                gpRaceData->m_track = CmdLine_GetArgInt("/track");
                if (gpRaceData->m_world == 0 && gpRaceData->m_track == 5 && gpRaceData->m_gameMode != 3)
                    gpRaceData->m_track = 4;        // port: Sandy Bay has no fifth, and all its layers at once are too much
            }
            int mode;
            switch (gpRaceData->m_gameMode) {
            default:
                mode = 4;
                break;
            case 7:
                mode = 3;
                break;
            case 4:
                mode = 6;
                break;
            case 3:
                mode = 5;
                break;
            }
            m_gameMode = mode;
        }
        m_stateStarted = 0;
        LoadWorld();
        int mirrored = (m_secondaryMgr->m_cheatDetector->activeCheats & 0x800) != 0;
        gpRenderer->SetMirrored(mirrored);
        g_controlInterface->field68 = mirrored;
        break;
    }
    case 2:
        DestroyWorld();
        if (m_pendingWorld >= 0 && m_pendingWorld < 5) {
            gpRaceData->m_world = m_pendingWorld;
            m_pendingWorld = -1;
            m_gameMode = 1;
            m_stateStarted = 0;
        } else {
            m_gameMode = 0;
            m_stateStarted = 0;
            gpRenderer->SetMirrored(0);
            g_controlInterface->field68 = 0;
        }
        break;
    case 3:
        if (m_stateStarted == 0) {
            LoadFoyer();
            cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
            gTheGameManager.SetCamerasActive();
            m_foyerMgr->Begin();
            m_stateStarted = 1;
        }
        break;
    case 4:
        if (m_credits != 0 && m_credits->activeFlag != 0)
            m_credits->Update();
        if (m_stateStarted == 0) {
            LoadTrack();
            if (m_networkControl->m_netMode == 3)
                m_raceMgr->m_state = 0;
            m_stateStarted = 1;
        }
        break;
    case 5:
        if (m_stateStarted == 0) {
            LoadTrack();
            cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
            if (m_networkControl->m_netMode == 3)
                m_battleMgr->m_state = 0;
            m_stateStarted = 1;
        }
        break;
    case 6:
        if (m_stateStarted == 0) {
            LoadTrack();
            cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
            m_bonusGameMgr->Begin(gpRaceData->m_track - 1);
            m_stateStarted = 1;
        }
        break;
    }
    return 1;
}

#include "AISystem.h"         // cKillSphereSupervisor
#include "Application.h"      // cApplication::GetApp
#include "Bodyparts.h"        // cBodypartManager
#include "ControlInterface.h" // g_controlInterface
#include "DemoMode.h"         // cDemoManager
#include "Font.h"             // cLegoFontManager
#include "LegoSpecialChars.h" // cLegoSpecialCharManager
#include "ObjectControlWord.h"   // cObjectControl constructor
#include "PauseMode.h"        // cLegoPauseDetector, cLegoPauseController
#include "ReverbArea.h"       // cReverbAreaManager
#include "CollisionSystem.h"  // InitCollisionSystem

// cGameManager::InitialiseObject()  (OG 0x00407250, 0xcaf bytes; PS2 0x002b5ef0, vtable slot 4) -- make the managers that live
// as long as the game does. Stops at once when the game runs straight off the CD.
void cGameManager::InitialiseObject()
{
    if (!m_State.flag23) {
        SetUpPhotoDirectory();
        InitCollisionSystem();
        int i;
        for (i = 0; i < MOST_RACERS; i++) {
            g_controlInterface->AssignControls(this, i, 1, 0);
            m_controllers[i] = g_controlInterface->GetController(this, i, 0, 1);
        }
        InitialiseGameData();
        InitialiseRaceData();
        InitialiseInitRaceData();

        m_localisationMgr = new cLocalisationStringsManager;
        m_localisationMgr->Initialise(LocalisationFileRootName, LocalisationFileExtensions[0], 9);
        m_localisationMgr->LoadLocalisationFile(gpGameData->m_language, 0, 16);
        gOverlayManager.RegisterLocalisationManager(m_localisationMgr);
        SetDefaultPlayerNames();

        m_fontMgr = new cLegoFontManager;
        m_fontMgr->Initialise();

        sInitCObject pauseDetectorInit(cObjectControl(1, 1), String24("Pause Detector"), String24(""));
        m_pauseDetector = new cLegoPauseDetector(&pauseDetectorInit);
        m_pauseDetector->m_State.SetFlag22(1);
        m_pauseDetector->InitialiseObject();

        m_pauseController = new cLegoPauseController;
        m_pauseController->Initialise();

        cSoundInterface::GetSoundSystem(1)->SetFileRootPath("host0:..\\");

        sFileName headFile("game data\\characters\\heads\\heads.txt");
        sFileName torsoFile("game data\\characters\\bodies\\torsos.txt");
        sFileName legFile("game data\\characters\\bodies\\legs.txt");
        sFileName faceFile("game data\\characters\\heads\\faces.txt");
        sFileName alienHeadFile("game data\\Aliens\\alien heads\\heads.txt");
        sFileName alienTorsoFile("game data\\Aliens\\alien bodies\\torsos.txt");
        sFileName ramaHeadFile("game data\\Ramas\\rama heads\\heads.txt");
        sFileName ramaTorsoFile("game data\\Ramas\\Rama bodies\\torsos.txt");
        sInitBodypartManager bodypartInit(sInitCObject(cObjectControl(1), String24("Bodypart Manager")), headFile, torsoFile, legFile,
                                          faceFile, alienHeadFile, alienTorsoFile, ramaHeadFile, ramaTorsoFile);
        m_bodypartMgr = new cBodypartManager(&bodypartInit);
        m_bodypartMgr->m_State.SetFlag22(1);
        m_bodypartMgr->InitialiseObject();

        m_overlayTextureMgr = new cOverlayTextureManager;
        m_storyMgr = new cStoryManager;
        m_storyMgr->Initialise();

        sInitSecondaryManager secondaryMgrInit(sInitCObject(cObjectControl(1), String24("Secondary Manager"), String24("")));
        m_secondaryMgr = new cSecondaryManager(&secondaryMgrInit);
        m_secondaryMgr->m_State.SetFlag22(1);
        m_secondaryMgr->InitialiseObject();

        sInitCObject killSphereSupervisorInit(cObjectControl(1), String24("KillSphereSupervisor"), String24(""));
        m_killSphereSupervisor = new cKillSphereSupervisor(killSphereSupervisorInit);
        m_killSphereSupervisor->m_State.SetFlag22(1);
        m_killSphereSupervisor->InitialiseObject();

        sInitCObject reverbAreaMgrInit(cObjectControl(1, 1), String24("ReverbManager"), String24(""));
        m_reverbAreaMgr = new cReverbAreaManager(&reverbAreaMgrInit);
        m_reverbAreaMgr->m_State.SetFlag22(1);
        m_reverbAreaMgr->InitialiseObject();

        sInitBattleManager battleMgrInit(sInitCObject(cObjectControl(1), String24("Battle Manager"), String24("")));
        m_battleMgr = new cBattleManager(&battleMgrInit);
        m_battleMgr->m_State.SetFlag22(1);
        m_battleMgr->InitialiseObject();

        sInitFoyerManager foyerMgrInit(sInitCObject(cObjectControl(1), String24("Foyer Manager"), String24("")));
        m_foyerMgr = new cFoyerManager(&foyerMgrInit);
        m_foyerMgr->m_State.SetFlag22(1);
        m_foyerMgr->InitialiseObject();

        sInitTextBoxManager textBoxMgrInit(sInitCObject(cObjectControl(1), String24("Text Box Manager"), String24("")));
        m_textBoxMgr = new cTextBoxManager(&textBoxMgrInit);
        m_textBoxMgr->m_State.SetFlag22(1);
        m_textBoxMgr->InitialiseObject();

        sInitNPCTextManager npcTextMgrInit(sInitCObject(cObjectControl(1), String24("NPC Text Manager"), String24("")));
        m_npcTextMgr = new cNPCTextManager(&npcTextMgrInit);
        m_npcTextMgr->m_State.SetFlag22(1);
        m_npcTextMgr->InitialiseObject();

        sInitSecondaryEffectsManager secondaryFxMgrInit(sInitCObject(cObjectControl(1), String24("SecondaryFX Manager"), String24("")));
        m_secondaryFxMgr = new cSecondaryEffectsManager(&secondaryFxMgrInit);
        m_secondaryFxMgr->m_State.SetFlag22(1);
        m_secondaryFxMgr->InitialiseObject();

        sInitMenuManager menuMgrInit(sInitCObject(cObjectControl(1, 1), String24("Menu Manager"), String24("")));
        m_menuMgr = new cMenuManager(&menuMgrInit);
        m_menuMgr->m_State.SetFlag22(1);
        m_menuMgr->InitialiseObject();

        m_specialCharMgr = new cLegoSpecialCharManager;
        m_specialCharMgr->Initialise();

        sInitNetworkControl networkControlInit(sInitCObject(cObjectControl(1), String24("Network App Layer"), String24("")));
        m_networkControl = new cNetworkControl(&networkControlInit);
        m_networkControl->m_State.SetFlag22(1);
        m_networkControl->InitialiseObject();

        m_demoMgr = new cDemoManager;
        m_demoMgr->m_State.SetFlag22(1);
        m_demoMgr->InitialiseObject();

        for (i = 0; i < MOST_RACERS; i++)
            m_playerRecords[i] = new sInitLegoRacer(sInitCObject(cObjectControl(1), String24("EMPTY")), gpRaceData->m_players[i]);

        m_loadingScreensMgr = new cLoadingScreensManager;
        m_loadingScreensMgr->Initialise();

        sInitScreenPrint screenPrintInit(sInitCObject(cObjectControl(1), String24("ScreenPrinter"), String24("")));
        m_screenPrint = new cScreenPrint(screenPrintInit);
        m_screenPrint->m_State.SetFlag22(1);
        m_screenPrint->InitialiseObject();

        if (CmdLine_HasArg("/overdraw"))
            cApplication::GetApp()->m_drawOverdrawMap = 1;
        RegisterMaterialAnimators();
        m_credits = new cCredits;
    }
    cObject::InitialiseObject();
}
