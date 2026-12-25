// Secondaries.cpp — cSecondaryManager (save / menu / meta-game manager).
// PS2 twin: Secondaries.cpp / cSecondaryManager (LR2.MAP). Anchored HIGH: object-name string
// "Secondary Manager"@0x53e5a8 -> game-object factory FUN_00407240 -> new(0x4f8) -> ctor FUN_00426f20.
// Accessed through the global singleton g_secondaryManager @0x00554470. The cheap accessors read/write
// singleton fields and are compiled __cdecl (no `this`) -> modeled as static members.
// Field offsets + names derived from LR2.MAP method inventory + behavior. Backend: TBD (sweep).

struct cAmbientLight;
struct cDirectionalLight;
#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "ControlData.h"
#include "Lighting.h"   // cLight spine (SwitchLight 0x004bed30, PS2-attested)
#include "Skeleton.h"   // cSkeleton spine (HeadOverride)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "Point.h"

// The sounds of the menus, in the order of cSecondaryManager::m_sounds, and the place of the save-game messages.
static String24 SecSoundNames[10] = {   // 0x00561a40
    String24("SecSoundSelect"), String24("SecSoundCancel"), String24("SecSoundInvalid"),
    String24("SecSoundLeftRight"), String24("SecSoundCheatActivated"), String24("SecSoundUpDown"),
    String24("SecSoundRotate"), String24("SecSoundNewBrick"), String24("SecSoundDelete"), String24("SecSoundCycle")
};
static const sPoint MemCardMessageBoxPos(0.5f, 0.5f);   // 0x00561b30
#include "Random.h"   // cRandomWrapper::GetRandomWrapper() @0x004b99b0 -- the canonical static getter
#include "Minifigs.h"   // cLegoMiniFig spine (skeleton@+0x64, ChangeMiniFigMode)
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys/FreeMemory (DestroyLanguageStrings)
#include "Localisation.h"   // cLocalisationStringsManager::LoadLocalisationFile (SetNewLanguage)
// The localisation-strings manager SetNewLanguage loads (`mov ecx,[0x679b70]`) is gOverlayManager.locMgr
// (+0x24948 of LR2.MAP gOverlayManager @0x00655228, 0x24950 B).
#include "Overlay.h"
// gTheGameManager singleton OBJECT @0x5543f8. Consumers cast it to whatever slice they need (LoadWorld.cpp
// reads it as cSavePathBuilder; here it is a minimal names view). SetDefaultPlayerNames = 0x0040a3d0.
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (OBJECT, not a pointer)
#include "Renderer.h"   // gpRenderer->SetOptions (SetUpStuffAfterLoadingGameData)
#include "GameData.h"      // gpGameData @0x0053e3bc -- holds the stored sound settings at +0x98/+0x9c

#include "Secondaries.h"   // cSecondaryManager spine (this TU owns most methods + the hand-managed dtor)

static int LoadSaveDataBuffer[0x9df0 / 4];   // 0x00561b60
static cNVRInterface::sResource *pNVRResource;   // 0x0056b950

// The files of the ten front-end sounds, in the order of cSecondaryManager::m_sounds.
static const char *SecSoundFileNames[10] = {   // 0x0053ed54
    "Game Data\\sounds\\front end\\Select.vag",
    "Game Data\\sounds\\front end\\Cancel.vag",
    "Game Data\\sounds\\front end\\Invalid.vag",
    "Game Data\\sounds\\front end\\Horizont.vag",
    "Game Data\\sounds\\voices\\special\\1LAUGH1.vag",
    "Game Data\\sounds\\front end\\Updown.vag",
    "Game Data\\sounds\\front end\\Rotate.vag",
    "Game Data\\sounds\\front end\\Newbrick.vag",
    "Game Data\\sounds\\front end\\Delete.vag",
    "Game Data\\sounds\\front end\\Cycle.vag"
};

const char *DefaultCarNames[46] = {   // 0x0053ed7c
    "Game Data\\Car Builder\\Sandy\\Police car.ccd",
    "Game Data\\Car Builder\\Sandy\\Beach Buggy.ccd",
    "Game Data\\Car Builder\\Sandy\\CG4x4.ccd",
    "Game Data\\Car Builder\\Sandy\\Dump Truck.ccd",
    "Game Data\\Car Builder\\Sandy\\Fire Truck.ccd",
    "Game Data\\Car Builder\\Sandy\\Post Van.ccd",
    "Game Data\\Car Builder\\Sandy\\Digger.ccd",
    "Game Data\\Car Builder\\Arctic\\Snow buggy.ccd",
    "Game Data\\Car Builder\\Arctic\\Polar Scout.ccd",
    "Game Data\\Car Builder\\Arctic\\Small skidoo.ccd",
    "Game Data\\Car Builder\\Arctic\\Mid skidoo.ccd",
    "Game Data\\Car Builder\\Arctic\\Outpost Vehicle.ccd",
    "Game Data\\Car Builder\\Arctic\\Snow Plough.ccd",
    "Game Data\\Car Builder\\Arctic\\Arm Vehicle.ccd",
    "Game Data\\Car Builder\\Arctic\\Arctic surfer.ccd",
    "Game Data\\Car Builder\\Adventure\\Bugatti.ccd",
    "Game Data\\Car Builder\\Adventure\\Brown Pickup.ccd",
    "Game Data\\Car Builder\\Adventure\\Dino Catcher.ccd",
    "Game Data\\Car Builder\\Adventure\\Jeep.ccd",
    "Game Data\\Car Builder\\Adventure\\Cat Truck.ccd",
    "Game Data\\Car Builder\\Adventure\\Dino Chase Car.ccd",
    "Game Data\\Car Builder\\Adventure\\Truck.ccd",
    "Game Data\\Car Builder\\Adventure\\TriTruck.ccd",
    "Game Data\\Car Builder\\Mars\\ATV.ccd",
    "Game Data\\Car Builder\\Mars\\Buggy1.ccd",
    "Game Data\\Car Builder\\Mars\\Buggy2.ccd",
    "Game Data\\Car Builder\\Mars\\Hover1.ccd",
    "Game Data\\Car Builder\\Mars\\Hover2.ccd",
    "Game Data\\Car Builder\\Mars\\Hover3.ccd",
    "Game Data\\Car Builder\\Mars\\Moon Rover.ccd",
    "Game Data\\Car Builder\\Mars\\Moon Rover2.ccd",
    "Game Data\\Car Builder\\CarCraze\\Xalax1.ccd",
    "Game Data\\Car Builder\\CarCraze\\Xalax2.ccd",
    "Game Data\\Car Builder\\CarCraze\\Xalax3.ccd",
    "Game Data\\Car Builder\\CarCraze\\Xalax4.ccd",
    "Game Data\\Car Builder\\CarCraze\\Xalax5.ccd",
    "Game Data\\Car Builder\\CarCraze\\Xalax6.ccd",
    "Game Data\\Car Builder\\CarCraze\\Rocket Racer.ccd",
    "Game Data\\Car Builder\\CarCraze\\Chill.ccd",
    "Game Data\\Car Builder\\CarCraze\\Duster.ccd",
    "Game Data\\Car Builder\\CarCraze\\Freeze.ccd",
    "Game Data\\Car Builder\\CarCraze\\Ghost.ccd",
    "Game Data\\Car Builder\\CarCraze\\Lightor.ccd",
    "Game Data\\Car Builder\\CarCraze\\Snake.ccd",
    "Game Data\\Car Builder\\CarCraze\\Warrior.ccd",
    "Game Data\\Car Builder\\Sandy\\Bonus Car.ccd"
};

// THE PER-WORLD CAR COUNT TABLES, ORACLE-NAMED. LR2.MAP attests both as objects of THIS compiland:
//   0037D650 20 .data  NumCarsPerWorld   (Secondaries.cpp)
//   0037D670 20 .data  FirstCarsPerWorld (Secondaries.cpp)
// 20 bytes = 5 ints = one row per world. The VALUES are read out of the PC image at 0x0053ee34 and
// 0x0053ee48; neither has a WRITE xref, so both are statically initialised. cCarBuilderManager::
// LoadPreBuiltCars (0x00467eb0) indexes them by the world at +0x04 and slices the secondary manager's
// car list at +0x180 with first = First[w], last = first + Num[w] - 1.
// OBSERVED, NOT CORRECTED: that formula over these two tables yields the ranges 0..6, 7..14, 16..22,
// 23..30, 31..36 -- slot 15 is never taken and slot 36 is one past the 36 cars the counts add up to. So
// the OG's own tables are not a clean cumulative split. The values are recorded exactly as read.
int NumCarsPerWorld[5]   = { 7, 8, 7, 8, 6 };      // 0x0053ee34
int FirstCarsPerWorld[5] = { 0, 7, 16, 23, 31 };   // 0x0053ee48
int UnlockableCars[2]    = { 15, 37 };             // 0x0053ee5c  (PS2 .sdata; values read from the PC image)
int NumUnlockableCars    = 2;                      // 0x0053ee64
int DefaultNumberOfLapsPerTrack[5][5] = {          // 0x0053ee68  (values read from the PC image)
    { 2, 3, 3, 3, 0 },
    { 2, 3, 3, 3, 2 },
    { 3, 2, 2, 2, 2 },
    { 3, 3, 3, 3, 3 },
    { 3, 4, 3, 4, 3 },
};
const char *SaveGameFileDirName = "Saved Games";
const char *SaveGameFileName = "GameSave";
#include "SecondaryControls.h"   // cSecondaryControls sub-object @this+0x78 (cross-TU input aggregator)
#include "MouseControl.h"        // cMouseControl @this+0x7c (inline ctor + Initialise in B7)
#include "EdgeControlData.h"     // sEdgeControlData -- what GetEdgeControlData(n) points at (16 B, 4 masks)
#include "SecondariesBackground.h"  // cSecondaryBackGroundManager sub-object @this+0x80 (SetMode)
#include "MenuBox.h"               // cMenuBoxManager     sub-object @this+0x84 (SwitchOnOff)
#include "CircularThing.h"         // cCircularThing      sub-object @this+0x88 (SwitchOnOff)
#include "CharacterBuilder.h"      // cCharacterBuilderManager @this+0x70 (Begin)
#include "CarBuilderManager.h"     // cCarBuilderManager       @this+0x6c (Begin)

// cLegoCheatDetector — the cheat-code sequence watcher held @cSecondaryManager+0x17c. Only Clear() is used
// here; canonical definition (Lego Cheats.cpp owner) lives in LegoCheats.h.
#include "LegoCheats.h"

// sizeof check: the member layout in include/Secondaries.h must close at exactly GetObjectSize() = 0x4f8.
LR2_CHECK(sizeof(cSecondaryManager) == 0x4f8);

// ---- TU-LOCAL MEMBER VIEWS of foreign classes (raw-cleanup 27.11.2026) -------------------------------
// The owning headers model these classes method-only (or with a conflicting layout), and growing them
// would re-gate every includer, so the members THIS TU touches are named on a cast-only view. Padding
// covers only bytes no function of this TU touches.
#include "Camera.h"
// cCamera::m_active (+0x1c0) / m_affectsWorld (+0x1cc) are real members of include/Camera.h since 02.12.2026.
// cObjectControl -- the packed state dword every cObject carries at +0x08 (canonical model:
// src/object/ObjectControl.cpp, TU-local there too). bit4 = editor-sleep-all.
// (The former TU-local cObjHeadView is gone: include/Object.h names cObject::m_State.m_flags @+0x08 since
// the 27.11.2026 spine run, so the control word is reached through the real base.)

// The object at 0x005544a8 is the cMENU manager (`g_menuManager`), NOT the secondary manager -- that one is
// `g_secondaryManager` @0x00554470 (see CarBuilderManager.h / StoryControl.h / Menu.cpp). This TU previously
// reached the menu manager under a THIRD spelling, `gMenuMgr`, whose only address marker was the Ghidra form
// `// DAT_005544a8` -- which is why link_gaps.py --aliases could not see it (fixed 2026-07-30; the report now
// accepts DAT_ markers too). PROVED 2026-07-21:
// cSecondaryManager::StartMenu (0x00427d90, below) has its own `this` in ecx (writes +0x58/+0x80/+0x84/
// +0x88/+0x17c) and separately loads [0x5544a8] into ecx as the receiver of 0x0041dd50, whose +0x19c/+0x1a4
// stores + PushMenu tail identify it as the PS2 StartMenu__12cMenuManagerF9eMenuType16eMenuControllers
// twin @0x00298ac0. So the two yes/no-submenu accessors below are forwarders reading the MENU manager's
// +0x208/+0x210 — exactly as their PS2 twins read the same global (iRam004326a0).
// g_menuManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
void operator delete(void *p);                  // 0x004a41b0

// cSecondaryManager::~cSecondaryManager() [scalar deleting destructor]  (??_G, OG 0x00427070, 0x1e bytes)
// Compiler-emitted from the virtual dtor below since 2026-12-04 (label ??_GcSecondaryManager@@UAEPAXI@Z):
// run ~cSecondaryManager (0x00427090), then operator delete iff the deleting flag (bit0) is set.

// cSecondaryManager::~cSecondaryManager()  (OG 0x00427090, 0x0b bytes) — the compiler restores the vtable
// (0x005304e0) @+0 then tail-jumps the cObject base dtor 0x004a2ed0. It stays out of line, so
// ??_G makes a real CALL to it.
cSecondaryManager::~cSecondaryManager()
{
}
#include "Application.h"   // cApplication::GetApp() 0x0049a760 (the slot-31 receiver in B2)
#include "Maths.h"         // Vector / Quaternion -- fields of the cCamera init block
#include "FileName.h"      // sFileName -- the per-CCD path local in B12
#include "MessageBox.h"  // cMessageBox -- the 8-byte object at this+0x8c

// ============================================================================
// cSecondaryManager::InitialiseObject()   (OG 0x004270a0, 0x3cf = 975 bytes, 270 instructions)
// NAME + COMPILAND: LR2.MAP:16621 `002A1160 0000056C .text cSecondaryManager::InitialiseObject()
// (Secondaries.cpp)`. The PS2 size 0x56C is NOT a PC size (PC 0x3cf, measured to the `ret` at
// 0x0042746e; the extent was tiled by a linear decode, 271 lengths summing to 976 incl. the pad).
// Vtable slot 4 of 0x005304e0. ZERO direct callers -- the vtable is the only entry point.
// IAT census in the extent = 0 (no FF 15 / FF 25 / FF 24), so no import can block byte identity.
// Evidence: docs/evidence/secondaries/evidence-004270a0-cSecondaryManager-InitialiseObject-2026-10-20-maclintock-ix.md
//   (block map, call arities read off each callee terminator, vtable resolution, field census, TODOs T1..T11).
//
// SHAPE OF THE OG (EBX = this; 0x14c frame; callee-saved pushes INTERLEAVED lazily --
// push ebx/esi in the prologue, push edi at 0x0042713d, push ebp at 0x0042719e, pop ebp at 0x004272cd,
// pop edi at 0x00427369):
//   B1  base InitialiseObject 0x004a2f10 (ECX still = this -- NO `mov ecx,ebx` before it), then
//       FindKeyboardLayoutType 0x0042ab00 and FindAndStoreAvailableScreenReses 0x0042a870.
//   B2..B5 the product-serial stamp. cApplication vtable slot 31 (0x00486a70 = `mov eax,1; ret`) is
//       CONSTANT 1, so the BASLUS arm is live and the BESLES arm at 0x00427106 is DEAD IN RETAIL yet
//       still occupies bytes that must be emitted. Both arms funnel pNVRResource through the same
//       ret-0x18 stub 0x004c1d00, so the global is provably 0 after this body.
//   B6/B7 two new()+zero objects (this+0x78 size 0x48 with a 4-byte sub-object at +0x44 built by
//       0x00427470; this+0x7c size 0x10, 4 dwords) then the ICF-folded empty stub 0x00479030.
//   B8..B11 build the 0x68-byte cCamera init block on the stack and new(0x350) the camera.
//   B12 46-iteration CCD loop (do-while, ESI = path cursor, EDI = this+0x180 cursor).
//   B13..B17 the sub-manager new-chain into this+0x70/+0x6c/+0x80/+0x84/+0x88/+0x8c/+0x17c.
//   B18 0x004175d0 (cLegoCheatDetector::Initialise, ECX already live so MSVC omits the `mov`) then
//       BeginLoadGame 0x00429400 on `this`.
// ============================================================================
void *operator new(unsigned int n);   // 0x004a4190 (the OG's only allocator; 10 call sites here)

#include "NPC.h"            // NPCInfo @0x00543728 -- the NPC records (name +0xc, car +0x10)
#include "CharacterInfo.h"  // sCharacterInfo -- the minifig a racer wears
#include "Bodyparts.h"      // cBodypartManager::GetCharacterInfo 0x0044df70
#include "RaceData.h"       // gpRaceData @0x0053e3c0 -- world, game mode, track, racers
#include "StoryControl.h"   // sStoryData::GetCharacter / GetCarCreationData (gTheGameManager.m_storyMgr)

#include "BonusGames.h"     // cBonusGameManager::GetNumberOfRacers 0x00498270
#include "Foyer.h"          // cFoyerManager (gTheGameManager.m_foyerMgr)
#include "CmdLine.h"
#include "StoryControl.h"   // cStoryManager (gTheGameManager.m_storyMgr @0x00554484, +0x8c)
#include "LegoRacer.h"
#include "CheckPoint.h"
#include <windows.h>   // GetDriveTypeA (KERNEL32), GetKeyboardLayoutNameA (USER32) -- the real SDK declarations
#include "Camera.h"

// CD-check manager singletons (declared-only cross-TU views; masked relocs). UnloadTextures =
// cLegoSpecialCharManager (0x00433700), DestroyFonts = cLegoFontManager (0x0042d020); both live in the
// 0x5544xx manager-singleton block (uniquely named here to keep this TU self-contained).
#include "LegoSpecialChars.h"
#include "Font.h"   // cLegoFontManager -- the real class behind the cCDFontMgr view
#include "UniqueBlocks.h"   // cLegoUniqueBlocks @this+0x74
#include "NPCText.h"        // cNPCTextManager::DestroyNPCs
#include "OverlayTextures.h"   // cOverlayTextureManager::RemovePlayerFaceTextures / RemoveMouseCursorTextures
#include "DemoMode.h"       // cDemoManager::Sleep
#include "SoundInterface.h" // cSoundInterface::GetSoundSystem


#include "InitSoundEffect.h"
#include <stdio.h>
#include "StoryControl.h"

// The save-data staging buffer, ORACLE-NAMED by LR2.MAP:
//   00428450 00009DF0 .bss  LoadSaveDataBuffer  (Secondaries.cpp)   -> PC 0x00561b60, size 0x9df0
// Verified 2026-10-20 to be the ONLY .bss object whose span covers the blob-2 address (PS2
// 0x00428450 + 0x7fbc = 0x0043040c), so the second blob is an INTERIOR address of this one object
// and must be spelled as `LoadSaveDataBuffer + 0x1fef`, never as a second invented symbol.
//
// g_storyMgr @0x00554484 (include/StoryControl.h:193) and cStoryManager::SetLoadedStoryData
// (0x00411700, include/StoryControl.h:184) both come off the existing spine -- no header was edited.
// TU-LOCAL VIEWS -- see cSecondaryManagerVideoView above for why the include/ spine is not edited.
// Both names are LR2.MAP's (L16642 / L16645):
//   002A3930 0000044C .text cSecondaryManager::CopyDataToSaveToBuffer()   (Secondaries.cpp)
//   002A3F10 000002F0 .text cSecondaryManager::CopyLoadedDataFromBuffer() (Secondaries.cpp)
// CalculateCheckSum is deliberately NOT re-declared here: it is a real cSecondaryManager member
// (include/Secondaries.h:37, defined in THIS TU at 0x00428620), so both calls below go through the
// spine type and resolve to the one definition this compiland already owns.


#include <string.h>   // strcat
#include "File.h"


#include "Pause.h"          // g_pauseMode
#include "MenuCtor.h"       // cMenuManager::NotifyLoadSaveHasFinished

#include "RaceControl.h"      // cRaceManager
#include "BattleManager.h"    // cBattleManager
#include "NetworkControl.h"   // cNetworkControl
#include "BonusGames.h"       // cBonusGameManager
#include "Foyer.h"            // cFoyerManager

#include "Patches.h"            // DefaultState
#include "BrickBuilder.h"       // the lists of unique bricks
#include "LoadingScreens.h"
#include "ReverbArea.h"

#include "PlayMovie.h"   // cVideoInterface
#include "WindowsInfo.h"

// cSecondaryManager::cSecondaryManager(sInitSecondaryManager*)  (OG 0x00426f20, 0x13d bytes; PS2 0x002a0e20) -- the
// front-end manager starts in state 9 with every pool handle free (-1), every pointer and table cleared, the
// memory-card slot 1 and the UK keyboard column (2).
cSecondaryManager::cSecondaryManager(sInitSecondaryManager *init)
    : cObject(9, init, 0),
      m_state(9),
      m_stateStarted(0),
      m_pendingMenu(-1),
      m_frontEndLoaded(0),
      m_uniqueBlocks(0),
      m_controls(0),
      m_mouse(0),
      m_miniFig(0),
      m_miniFigId(-1),
      m_ambientLight(0),
      m_ambientLightId(-1),
      m_cheatDetector(0),
      m_i23c(0),
      m_memoryCardSlot(1),
      m_i244(0),
      m_i248(0),
      m_i24c(0),
      m_memCardResult(0),
      m_numScreenReses(0),
      m_cdMessageShown(0),
      m_keyboardLayout(2),
      m_languageBlock(0)
{
    int i;
    for (i = 0; i < 46; i++)
        m_carCreationData[i] = 0;
    for (i = 0; i < 3; i++) {
        m_cameras3D[i] = 0;
        m_camera3DIds[i] = -1;
    }
    for (i = 0; i < 3; i++) {
        m_dirLights[i] = 0;
        m_dirLightIds[i] = -1;
    }
    for (i = 0; i < 10; i++)
        m_sounds[i] = 0;
    m_videoToPlay.name[0] = 0;
    for (i = 0; i < 3; i++)
        m_loadSaveText[i] = 0;
    for (i = 0; i < 2; i++)
        m_cdText[i] = 0;
    for (i = 0; i < 9; i++)
        m_languageStrings[i] = 0;
}

// --- TU-LOCAL EXTERNS (values read from the retail image; names are REPO-LOCAL unless noted) -------
// DAT_553888 (0x00553888) is declared further down this file; re-declared here because this
// body needs it and the existing declaration sits below. Identical type, so it is ONE symbol.

// --- TU-LOCAL VIEWS -----------------------------------------------------------------------------
// Idiom: cUbiqItemA / cInlA in src/menu/Menu.cpp. The
// include/ spine models most of these classes as METHOD-ONLY views, so their sizeof there is not the
// object size; a sized view is what makes `new <view>` push the OG allocation size. The mangled ctor
// name a view mints is therefore view-specific (a masked reloc in the skeleton) -- the OG ctor ADDRESS
// is on every line. TODO: the real sizes belong in the spine headers; moving them there re-gates every
// includer of those headers, which is out of scope for this row.


// The product-serial stamp goes through cNVRInterface (include/NVRsystem.h; discovery Secondaries.md s6):
// 0x004c1d30 = cNVRInterface::GetNVRSystem() (its local static 0x0067a3e0 = PS2 NVRInterface$2128) and
// vtable slot 2 = CreateResource (PC impl 0x004c1d00 `xor eax,eax; ret 0x18`). The six strings are
// literals (PS2 holds them as compiler literal symbols @2020/@2023/@2024), not globals.

// The 0x10 object at this+0x7c is the cMouseControl (include/MouseControl.h, 2026-12-04): its inline ctor
// zeroes the four dwords; MenuItems.cpp reads it as g_secondaryManager->m_mouse.

void cSecondaryManager::InitialiseObject()
{
    // B1 -- the base first. 0x004a2f10 uses the INCOMING ECX, so no `mov ecx,ebx` may precede it.
    cObject::InitialiseObject();
    FindKeyboardLayoutType();                 // 0x0042ab00
    FindAndStoreAvailableScreenReses();       // 0x0042a870

    // B2..B5 -- product-serial stamp. IsNTSCBuild (slot 31) returns a constant 1 on PC, so the else-arm below never runs in
    // retail; the OG nevertheless emits it (0x00427106..0x0042713b). The two arms differ ONLY in the
    // first two strings: BASLUS-/20042 (live) vs BESLES-/50443 (dead).
    if (cApplication::GetApp()->IsNTSCBuild()) {
        if (pNVRResource == 0)
            pNVRResource = cNVRInterface::GetNVRSystem()->CreateResource((signed char *)"BASLUS-",
                (signed char *)"20042", (signed char *)"LEGO_RC2", 0x9df0, 0xc, (signed char *)"LEGO RACERS 2");
    } else {
        if (pNVRResource == 0)
            pNVRResource = cNVRInterface::GetNVRSystem()->CreateResource((signed char *)"BESLES-",
                (signed char *)"50443", (signed char *)"LEGO_RC2", 0x9df0, 0xc, (signed char *)"LEGO RACERS 2");
    }

    // B6 -- new(0x48) at this+0x78, then cSecondaryControls::Initialise 0x0042af70 on the stored value.
    m_controls = new cSecondaryControls;
    m_controls->Initialise();

    m_mouse = new cMouseControl;
    m_mouse->Initialise();

    sInitCObject object(0, String24("NoName"), String24(""));
    sInitCamera init(object, cRect(0, 0, 0, 0), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
                     Vector(0.0f, 0.0f, 0.0f), 0, 0, 0, 0, 1, 0.01f);
    m_camera = new cCamera(&init);
    m_camera->InitialiseObject();
    m_camera->m_State.SetFlag22(1);
    m_camera->m_affectsWorld = 0;

    for (int i = 0; i < 46; i++) {
        m_carCreationData[i] = (sBrickCreationWrapper *)cMemorySystem::GetMemorySys()->GetMemoryHigh(
            sizeof(sBrickCreationWrapper), "Secondaries CCD Store");
        cBrickManager::LoadInCarCreationData(sFileName(DefaultCarNames[i]), m_carCreationData[i]);
    }

    m_charBuilder = new cCharacterBuilderManager;
    m_carBuilder = new cCarBuilderManager;
    m_background = new cSecondaryBackGroundManager;
    m_background->Initialise();
    m_menuBox = new cMenuBoxManager;
    m_menuBox->Initialise();
    m_circularThing = new cCircularThing;
    m_circularThing->Initialise();
    m_messageBox = new cMessageBox;
    m_messageBox->Initialise();
    m_cheatDetector = new cLegoCheatDetector;
    m_cheatDetector->Initialise();

    BeginLoadGame();                        // 0x00429400
}

// cSecondaryManager::ShutDownObject()  (OG 0x00427480, 0x253 bytes; PS2 0x002a16d0) -- destroy everything
// InitialiseObject made, last things first, then the base teardown.
void cSecondaryManager::ShutDownObject()
{
    int i;
    if (m_uniqueBlocks != 0) {
        m_uniqueBlocks->ShutDownObject();
        delete m_uniqueBlocks;
        m_uniqueBlocks = 0;
    }
    for (i = 2; i >= 0; i--) {
        if (m_dirLights[i] != 0) {
            m_dirLights[i]->ShutDownObject();
            delete m_dirLights[i];
            m_dirLights[i] = 0;
        }
    }
    if (m_ambientLight != 0) {
        m_ambientLight->ShutDownObject();
        delete m_ambientLight;
        m_ambientLight = 0;
    }
    if (m_miniFig != 0) {
        m_miniFig->ShutDownObject();
        delete m_miniFig;
        m_miniFig = 0;
    }
    for (i = 2; i >= 0; i--) {
        if (m_cameras3D[i] != 0) {
            m_cameras3D[i]->ShutDownObject();
            delete m_cameras3D[i];
            m_cameras3D[i] = 0;
        }
    }
    if (m_cheatDetector != 0) {
        delete m_cheatDetector;
        m_cheatDetector = 0;
    }
    m_messageBox->ShutDown();
    delete m_messageBox;
    m_messageBox = 0;
    m_circularThing->ShutDown();
    delete m_circularThing;
    m_circularThing = 0;
    m_menuBox->ShutDown();
    delete m_menuBox;
    m_menuBox = 0;
    m_background->ShutDown();
    delete m_background;
    m_background = 0;
    delete m_carBuilder;
    delete m_charBuilder;
    for (i = 45; i >= 0; i--) {
        if (m_carCreationData[i] != 0) {
            cMemorySystem *ms = cMemorySystem::GetMemorySys();
            ms->FreeMemory(m_carCreationData[i]);
            m_carCreationData[i] = 0;
        }
    }
    m_camera->ShutDownObject();
    delete m_camera;
    if (m_mouse != 0) {
        m_mouse->ShutDown();
        delete m_mouse;
        m_mouse = 0;
    }
    if (m_controls != 0) {
        m_controls->ShutDown();
        delete m_controls;
        m_controls = 0;
    }
    if (pNVRResource != 0) {
        cNVRInterface::GetNVRSystem()->DestroyResource(pNVRResource);
        pNVRResource = 0;
    }
    cObject::ShutDownObject();
}

// cSecondaryManager::LoadSounds(int)  (OG 0x004276e0, 0x1ef bytes; PS2 0x002a1b60) -- load the ten front-end sounds;
// with mode 0 the ones only the builders use stay out.
void cSecondaryManager::LoadSounds(int mode)
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    for (int i = 0; i < 10; i++) {
        int load = 1;
        if (mode == 0 && i >= 5 && i <= 9)
            load = 0;
        if (load == 0) {
            m_sounds[i] = 0;
        } else {
            sFileName file(SecSoundFileNames[i]);
            sInitSoundEffect init(SecSoundNames[i], file, m_objName);
            init.m_flags114 = 1;
            ss->SfxAddSound(&init, this, 0);
            m_sounds[i] = ss->SfxGetSound(this, &SecSoundNames[i]);
        }
    }
}

// ---------------------------------------------------------------------------------------------------
// cSecondaryManager::RemoveSounds()  (OG 0x004278d0)  -- on the real class since 10.12.2026 (was cSecondaryManagerView).
//
// MOVED HERE FROM src/gamecontrol/GameControl.cpp AT t1245. LR2.MAP attests
// RemoveSounds__17cSecondaryManagerFv in Secondaries.cpp, PS2 .text 0x002A1DC0 immediately after
// LoadSounds 0x002A1B60; the PC holds the same pair in the same order (0x004276e0 / 0x004278d0),
// and include/Secondaries.h's own comment already brackets this address the same way.
//
// THE CLASS IS NOT RENAMED. cSecondaryManager is declared in include/Secondaries.h, which TEN
// TUs include; declaring RemoveSounds on it would re-gate all ten for a cosmetic change. The
// TU-local view below travels with the body instead, and the rename is OWED.
//
// ⚠ ITS GOLDEN CARRIES A HAND-VERIFIED SLICE EXEMPTION (t1176: the v2 golden's 25
// instructions concatenate to exactly 0x3a bytes and are byte-for-byte equal to the raw PE at
// [0x004278d0, +0x3a)). strict_exempt.json is keyed by golden PATH, so the key was moved with
// the file -- t1244 learned that the hard way by not doing it.
//
// (No local cSecondaryManagerView declaration is needed: this TU already sees the one in
//  include/GameControl.h. The first attempt redeclared it and hit C2011 -- compile the
//  RECIPIENT, not only the donor.)

// cSecondaryManager::RemoveSounds()  (OG 0x004278d0, 0x3a bytes) -- stop and clear the 10 cached sound handles
// at +0x178 (walked back-to-front). Each non-null handle is stopped through the sound system (slot 15,
// StopSound) and then nulled. Called by cGameManager::DestroyEverPresentThings.
void cSecondaryManager::RemoveSounds()
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    for (int i = 9; i >= 0; i--) {
        if (m_sounds[i] != 0) {
            ss->SfxRemoveSound(m_sounds[i]);
            m_sounds[i] = 0;
        }
    }
}

// The cSecondaryManager singleton pointer @0x00554470. This TU is LR2.MAP's owner of the class
// (Secondaries.cpp), so the ONE definition belongs here. NAME is repo-local (see Secondaries.h).
// g_secondaryManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)


// cSecondaryManager::SetSoundSettings()  (OG 0x00427910, 0x51 bytes; PS2 0x002A1E40) -- push the two
// stored sound settings from the game-data singleton into the sound system. Each is fetched through its
// OWN cSoundInterface::GetSoundSystem(1) call -- the OG really does call the getter twice -- and each is
// passed TWICE to its slot, which is why the OG shows a doubled `push ecx`.
void cSecondaryManager::SetSoundSettings()
{
    // BYTE-IDENTICAL (tick 22m, 27v27). TWO things are load-bearing:
    //  (1) ORDER: the OG calls the getter FIRST and only then reads the game-data field into the local.
    //      Reading the field first folds the local away.
    //  (2) THE LOCAL IS A `float`, NOT AN `int`, AND SO ARE THE TWO SLOT PARAMETERS. That is what forces
    //      VC6 to give it a real 4-byte stack slot -- `push ecx` reserves it, `mov [esp],edx` fills it,
    //      `mov ecx,[esp]` re-reads it for both pushes, `pop ecx` releases it. As `int` the value stayed
    //      in a register and SIX instructions went missing (21 vs 27). The old comment here, and the row,
    //      called that gap a "REGISTER-ALLOCATION floor, flat across all 5 backends"; it was neither --
    //      it was a mistyped local. No FPU op appears because the value is only ever copied, never
    //      arithmetic'd, so the float moves as raw bits through integer registers.
    cSoundInterface *snd;
    float v;                                     // 22m: FLOAT, not int -- see below
    snd = cSoundInterface::GetSoundSystem(1);
    v = gpGameData->m_soundSetting9c;
    snd->MasterSetVolume(v, v);
    snd = cSoundInterface::GetSoundSystem(1);
    v = gpGameData->m_soundSetting98;
    snd->CdSetVol(v, v);
}

// 0x004b4a60 (__cdecl) -- "is this string present on the process command line?". The tree already reuses
// this one function under two local names (GameControl.cpp's IsLevelNameOverridden, LegoCheats.cpp's
// cheat-switch probe); it is PC-only with no PS2 oracle, so the name stays descriptive.
// cSecondaryManager::SetSoundQuality()  (OG 0x00427970, 0x36 bytes; PS2 0x002A1EB0) -- push the stored
// sound quality into the sound system, unless a command-line switch forces it to 3.
//
// The default comes from gpGameData+0xa0 and is loaded into esi BEFORE the switch test, so the override
// is a plain `if` that overwrites it rather than an if/else -- `test eax,eax; jz` skips only the
// `mov esi,3`.
void cSecondaryManager::SetSoundQuality()
{
    int q = gpGameData->m_soundQuality;
    if (CmdLine_HasArg("/nosfx"))
        q = 3;
    cSoundInterface::GetSoundSystem(1)->SetQuality((cSoundInterface::SoundQuality)q);
}

// cSecondaryManager::Begin()  (OG 0x004279b0, 0x49 bytes; PS2 0x2a1ef0) — the manager's first-frame entry: if
// the CD check hasn't run (global @0x554460 == 0), run it (DoCDCheck(0)); on failure enter the CD-check state
// (@+0x58 = 1) and load its resources, otherwise play the boot videos. Settle to idle state 0 and clear the
// pending-menu field (@+0x60) if it was -1. Body-confirmed == PS2 Begin.
void cSecondaryManager::Begin()
{
    if (gTheGameManager.m_bootVideosPlayed == 0) {
        if (DoCDCheck(0) != 0)
            (&gTheGameManager)->PlayBootVideos();
        else {
            m_state = 1;
            LoadStuffNeededForCDCheck();
            return;
        }
    }
    m_state = 0;
    if (m_pendingMenu == -1)
        m_pendingMenu = 0;
}

// cSecondaryManager::UpdateObject(float)  (OG 0x00427a00, 0x368 bytes; PS2 0x002a1f70, slot 6) -- read the controls and run
// whichever part of the front end is up: the start, the CD check, the menus, loading and saving, the character builder, the
// car builder or a video. Returns 0 when there is nothing to do.
int cSecondaryManager::UpdateObject(float dt)
{
    if (m_state == 9)
        return 0;

    int active = 1;
    m_controls->ReadSecondaryControllerData(-1);
    m_mouse->Update(m_controls->m_ctrl3Raw);
    if (m_controls->AnyControllerActivity())
        gTheGameManager.m_demoMgr->ResetTimer();

    switch (m_state) {
    case 0:
        if (m_videoToPlay.name[0] != 0) {
            m_state = 8;
        } else {
            StartFrontEnd(-1);
            if (gTheGameManager.m_networkControl->m_netMode != 3) {
                RestartMenu();
            } else {
                int menu = 1;
                if (m_pendingMenu == 0) {
                    if (!cApplication::GetApp()->IsNTSCBuild()) {
                        int language;
                        if (!gTheGameManager.RegistryLanguage(0, &language))
                            menu = 0xb;
                    }
                    m_pendingMenu = 1;
                }
                StartMenu(menu);
                if (menu == 0x2c)
                    CheckMemCardSpace();
            }
        }
        break;
    case 1:
        if (DoCDCheck(1)) {
            gTheGameManager.PlayBootVideos();
            DestroyStuffNeededForCDCheck();
            m_state = 9;
            Begin();
        }
        break;
    case 2:
        UpdateMenu(0, dt);
        break;
    case 3:
    case 4:
    case 5:
        UpdateLoadSave(dt);
        break;
    case 6: {
        int result = m_charBuilder->Update(dt, m_controls);
        if (result != 0) {
            m_charBuilder->End();
            if (gpRaceData->m_storyActive != 0) {
                if (result == -1)
                    RestartMenu();
                else
                    StartCarBuilder(gTheGameManager.m_menuMgr->GetActivePlayer(), gpRaceData->m_world);
            } else {
                RestartMenu();
            }
        }
        break;
    }
    case 7: {
        int result = m_carBuilder->Update(dt, m_controls);
        if (result == 1) {
            m_carBuilder->End();
            if (gpRaceData->m_storyActive != 0) {
                cMenuManager *menuMgr = gTheGameManager.m_menuMgr;
                if (gpRaceData->m_mode == 1 && menuMgr->GetActivePlayer() == 0) {
                    if (gpRaceData->m_world == 0) {
                        menuMgr->SetNextActivePlayers(2);
                        StartMenu(0x1f);
                    } else {
                        StartCarBuilder(1, gpRaceData->m_world);
                    }
                } else {
                    gTheGameManager.m_storyMgr->NotifySecondariesHaveFinished();
                    menuMgr->ClearMenuStack();
                    FinishFrontEnd(1);
                    m_state = 9;
                }
            } else {
                RestartMenu();
            }
        } else if (result == 2) {
            m_carBuilder->End();
            if (gpRaceData->m_storyActive != 0)
                StartCharacterBuilder(gTheGameManager.m_menuMgr->GetActivePlayer());
            else
                RestartMenu();
        }
        break;
    }
    case 8: {
        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
        if (!sound->IsSuspended())
            sound->Suspend();
        cVideoInterface::GetVideoPlayer()->PlayVideo(m_videoToPlay, 1);
        sound->Restore();
        cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
        if (gpRaceData->m_storyActive != 0) {
            m_videoToPlay.name[0] = 0;
            int world = gpRaceData->m_world;
            if (gTheGameManager.m_storyMgr->m_current.GetCarCreationData(0, world)->m_lead == 0) {
                StartFrontEnd(gpRaceData->m_world);
                StartCarBuilder(0, gpRaceData->m_world);
            } else {
                gTheGameManager.m_storyMgr->NotifySecondariesHaveFinished();
                m_state = 9;
            }
        }
        break;
    }
    case 9:
        active = 0;
        break;
    default:
        active = 0;
        break;
    }
    m_background->Update(dt);
    return active;
}

// cSecondaryManager::ReturnDirectionalLight(cDirectionalLight*&, int) — OG FUN_00429320. Find the pool slot whose
// id (@+0x148[i]) matches `slot`, mark it free (-1), null the caller's handle, and switch the light off
// (cLight subobject @ dirLight+0x58). Parallel arrays: dirLight ptrs @+0x13c[3], slot ids @+0x148[3].
// cSecondaryManager::StartMenu(eMenuType)  (OG 0x00427d90, 0x52 bytes; PS2 0x002a24b0) - enter the
// front-end menu state: state(+0x58) = 2, push the requested menu on the menu manager (controllers = 0),
// put the background manager (+0x80) in mode 2, switch the menu-box bank (+0x84) and the circular icon
// selector (+0x88) on, and reset the cheat detector (+0x17c). Body-confirmed vs PS2 0x2a24b0: identical
// call order, identical field offsets.
void cSecondaryManager::StartMenu(int menuType)
{
    m_state = 2;
    gTheGameManager.m_menuMgr->StartMenu(menuType, 0);
    m_background->SetMode(2);
    m_menuBox->SwitchOnOff(1);
    m_circularThing->SwitchOnOff(1);
    m_cheatDetector->Clear();
}

// cSecondaryManager::RestartMenu()  (OG 0x00427df0, 0x42 bytes; PS2 0x2a2520) — return to the front-end menu:
// state(+0x58) = 2, restart the menu manager (controllers = 0, menu = -1), put the background (+0x80) in mode 2
// and switch the menu-box (+0x84) and circular selector (+0x88) on. Twin of StartMenu without the cheat-detector
// reset. Body-confirmed == PS2 RestartMenu.
void cSecondaryManager::RestartMenu()
{
    m_state = 2;
    gTheGameManager.m_menuMgr->RestartMenu(0, -1);
    m_background->SetMode(2);
    m_menuBox->SwitchOnOff(1);
    m_circularThing->SwitchOnOff(1);
}

// cSecondaryManager::StartYesNoSubMenu(sPoint const&, int,int,int,int,int)  (OG 0x00427e40, 0x44 bytes;
// PS2 0x2a2580) — enter the yes/no sub-menu state: state(+0x58)=2, forward all six args to the menu manager's
// StartYesNoSubMenu, then switch the menu-box bank (+0x84) on. Body-confirmed == PS2 (same order/offsets).
void cSecondaryManager::StartYesNoSubMenu(const sPoint &pt, int a, int b, int c, int d, int e)
{
    m_state = 2;
    gTheGameManager.m_menuMgr->StartYesNoSubMenu(pt, a, b, c, d, e);
    m_menuBox->SwitchOnOff(1);
}

// cSecondaryManager::GetObjectSize() — OG FUN_00427060 (vtable slot 20, not 16). PS2 twin 0x2A7A90.
// Now the header inline (LR2.MAP multidef, vtable slot 20; discovery Secondaries.md s1): emitted here as the
// COMDAT of the vtable this TU instantiates.

// cSecondaryManager::IsYesNoSubMenuActive() — OG FUN_00427e90.
int cSecondaryManager::IsYesNoSubMenuActive() { return gTheGameManager.m_menuMgr->m_yesNoActive; }

// cSecondaryManager::GetLastYesNoSubMenuResult() — OG FUN_00427ea0.
int cSecondaryManager::GetLastYesNoSubMenuResult() { return gTheGameManager.m_menuMgr->m_lastYesNoResult; }

// cSecondaryManager::UpdateMenu(sEdgeControlData *, float)  (OG 0x00427eb0, 0x382 bytes; PS2 0x002a25e0) -- update the
// menus and do what the chosen item asks for: start or restart the race, open a builder, leave the game.
void cSecondaryManager::UpdateMenu(sEdgeControlData *control, float dt)
{
    int gameMode;
    cSecondaryControls *controls = 0;
    if (control == 0) {
        if (g_pauseMode.m_active)
            m_controls->ReadSecondaryControllerData(-1);
        controls = m_controls;
    }
    if (controls != 0)
        m_cheatDetector->Update(controls);

    cMenuManager *menus = gTheGameManager.m_menuMgr;
    switch (menus->UpdateMenu(dt, 0, control, controls)) {
    case 1:
        StartTheRace(0);
        break;
    case 2:
        StartCharacterBuilder(!(gTheGameManager.m_menuMgr->m_activePlayers & 1));
        break;
    case 3:
        StartCarBuilder(!(gTheGameManager.m_menuMgr->m_activePlayers & 1), gpRaceData->m_world);
        break;
    case 4:
        if (m_frontEndLoaded)
            FinishFrontEnd(1);
        m_state = 9;
        gTheGameManager.m_storyMgr->NotifySecondariesHaveFinished();
        break;
    case 5:
        RequestExitGame();
        break;
    case 6:
        CheckMemCardSpace();
        break;
    case 7:
        if (g_pauseMode.m_active)
            g_pauseMode.UnpauseGame(1);
        m_state = 9;
        break;
    case 8:
        if (g_pauseMode.m_active)
            g_pauseMode.UnpauseGame(0);
        if (gTheGameManager.m_networkControl->m_netMode != 3)
            gTheGameManager.m_networkControl->IQuiteEnjoyedThatSoLetsDoItAgain();
        else if (gpRaceData->m_gameMode == 3)
            gTheGameManager.m_battleMgr->RestartBattle();
        else if (gpRaceData->m_gameMode == 4)
            gTheGameManager.m_bonusGameMgr->Restart();
        else
            gTheGameManager.m_raceMgr->RestartRace(0);
        m_state = 9;
        break;
    case 9:
        if (g_pauseMode.m_active)
            g_pauseMode.UnpauseGame(0);
        if (gpRaceData->m_storyActive) {
            if (gTheGameManager.m_gameMode == 4)
                gTheGameManager.m_raceMgr->QuitRace(0);
            else if (gTheGameManager.m_gameMode == 6)
                gTheGameManager.m_bonusGameMgr->QuitBonus(0);
        } else if (gpRaceData->m_gameMode == 2) {
            if (gTheGameManager.m_networkControl->m_netMode != 3)
                gTheGameManager.m_networkControl->LetsGoNextRaceDriverTypePeople();
            else
                gTheGameManager.m_raceMgr->NextRace(gpRaceData->m_leagueKind[gpRaceData->m_leagueRace],
                                                    gpRaceData->m_leagueTrack[gpRaceData->m_leagueRace],
                                                    gpRaceData->m_leagueLaps[gpRaceData->m_leagueRace]);
        }
        m_state = 9;
        break;
    case 10:
        gTheGameManager.m_foyerMgr->m_pending = 1;
        if (gTheGameManager.m_gameMode == 3)
            gTheGameManager.m_foyerMgr->QuitFoyer();
        else if (gTheGameManager.m_gameMode == 4)
            gTheGameManager.m_raceMgr->QuitRace(0);
        else if (gTheGameManager.m_gameMode == 6)
            gTheGameManager.m_bonusGameMgr->QuitBonus(0);
        m_state = 9;
        break;
    case 11:
        gTheGameManager.m_bonusGameMgr->NotifyBonusHasBeenAwarded();
        m_state = 9;
        break;
    case 12:
        if (g_pauseMode.m_active)
            g_pauseMode.UnpauseGame(0);
        gTheGameManager.m_raceMgr->RestartRace(1);
        m_state = 9;
        break;
    case 13:
        if (g_pauseMode.m_active)
            g_pauseMode.UnpauseGame(0);
        gameMode = gTheGameManager.m_gameMode;
        if (gTheGameManager.m_networkControl->m_netMode != 3)
            gTheGameManager.m_networkControl->ThatsItManGameOverManGameOver();
        else if (gameMode == 5)
            gTheGameManager.m_battleMgr->QuitBattle();
        else if (gameMode == 4)
            gTheGameManager.m_raceMgr->QuitRace(1);
        else if (gameMode == 3)
            gTheGameManager.m_foyerMgr->QuitFoyer();
        else if (gameMode == 6)
            gTheGameManager.m_bonusGameMgr->QuitBonus(1);
        m_state = 9;
        break;
    case 14:
        m_state = 9;
        break;
    }

    if (m_state != 2 && m_state != 3 && m_state != 4 && m_state != 5) {
        m_background->SetMode(0);
        m_menuBox->SwitchOnOff(0);
        m_circularThing->SwitchOnOff(0);
    }
    m_menuBox->Update(dt);
    m_circularThing->Update(dt);
}

// cSecondaryManager::UpdateLoadSave(float)  (OG 0x00428270, 0x2c4 bytes; PS2 0x002a2b30) -- load or save the game, say
// how it went, and wait for a button.
void cSecondaryManager::UpdateLoadSave(float dt)
{
    int i;
    switch (m_stateStarted) {
    case 10:
        for (i = 0; i < 3; i++) {
            if (m_loadSaveText[i] != 0) {
                m_loadSaveText[i]->Free();
                m_loadSaveText[i] = 0;
            }
        }
        if (m_state == 5) {
            m_messageBox->ShutDown();
            StartMenu(1);
        } else {
            if (g_pauseMode.m_active)
                m_controls->ReadSecondaryControllerData(-1);
            if (m_i23c != 0 || m_controls->AnyControllerActivity()) {
                if (m_loadSaveResult != 0) {
                    if (m_state == 3) {
                        if (gpRaceData->m_storyActive != 0)
                            gTheGameManager.m_storyMgr->StartLoadedAdventure();
                        else
                            SetUpStuffAfterLoadingGameData();
                    } else {
                        int language = gpGameData->m_language;
                        gTheGameManager.RegistryLanguage(1, &language);
                    }
                }
                gTheGameManager.m_menuMgr->NotifyLoadSaveHasFinished(m_loadSaveResult);
                m_messageBox->ShutDown();
                m_state = 2;
            }
        }
        break;
    case 1: {
        int message;
        if (m_state == 3) {
            m_loadSaveResult = BeginLoadGame();
            m_stateStarted = 10;
            message = m_loadSaveResult ? 0x115 : 0x116;
        } else {
            CopyDataToSaveToBuffer();
            sDirectoryName path;
            gTheGameManager.GetLR2DirectoryPath(path, 0);
            strcat(path.path, "\\");
            strcat(path.path, SaveGameFileDirName);
            CreateDirectoryA(path.path, 0);
            strcat(path.path, "\\");
            strcat(path.path, SaveGameFileName);
            cFile file(path.path, kFileWrite, 0);
            m_loadSaveResult = file.Write(LoadSaveDataBuffer, 0x9df0);
            file.CloseFile();
            cApplication::GetApp()->SetGraphicsSettings(cApplication::GetApp()->GetGraphicsSettings(), 1);
            m_stateStarted = 10;
            message = m_loadSaveResult ? 0x118 : 0x119;
        }
        m_messageBox->Begin(message, MemCardMessageBoxPos, 0.8f);
        break;
    }
    }
    m_menuBox->Update(dt);
}

// cSecondaryManager::CopyDataToSaveToBuffer()  (OG 0x00428540, 0x5e bytes; PS2 0x2a3930)
// Hand the two live blobs to the staging buffer, then stamp the two checksum trailers. The two copies
// TILE the buffer with no gap and no header: 0x7fbc + 0x1e34 = 0x9df0 = sizeof LoadSaveDataBuffer.
// On each region the COPY is 4 bytes LONGER than the HASH, because the checksum dword it produces is
// written INTO the last dword of the range that was just copied:
//   buffer + 0x0000  game-data payload   (0x7fbc B from *gpGameData)
//   buffer + 0x7fb4  magic 0xF00CF00C  = sGameData+0x7fb4  (the LAST HASHED dword of blob 1)
//   buffer + 0x7fb8  CHECKSUM 1 = CalculateCheckSum(buffer, 0x7fb8)
//   buffer + 0x7fbc  story payload      (0x1e34 B from the loaded sStoryData)
//   buffer + 0x9dec  CHECKSUM 2 = CalculateCheckSum(buffer+0x7fbc, 0x1e30)
// `this` is used ONLY to re-supply ECX for the two CalculateCheckSum calls (the callee ignores it);
// it has to be spilled because ECX is the rep-movsd dword counter -- that is the MOV EBX,ECX.
//
// BYTE-CRITICAL ORDER (re-measured from the retail image 2026-10-20, not taken from the packet):
//   00428540 a1 84445500   mov  eax,[554484h]   <- the story-manager base is the FIRST instruction,
//                                                   before any register is pushed, and it stays in
//                                                   EAX until the second copy's LEA at 00428561.
//   00428545 53 56         push ebx / push esi  <- both pushes precede the gpGameData load
//   00428547 8b35 bce35300 mov  esi,[53E3BCh]
//   0042854d 8bd9          mov  ebx,ecx         <- `this` is spilled BEFORE the edi push
//   0042854f 57            push edi
//   copy 1: ecx=1FEFh (0x7fbc B)  esi=*gpGameData  edi=561B60h
//   copy 2: ecx=78Dh  (0x1e34 B)  esi=EAX+1E34h    edi=569B1Ch  (= buffer + 0x7fbc)
//   0042856c 68 b87f0000   push 7FB8h           <- checksum-1 arg2 is hoisted ABOVE the second rep
//   00428571 f3a5          rep movsd               movsd; arg1 (PUSH 561B60h) comes AFTER it.
//   0042858b a3 189b5600   mov  [569B18h],eax   <- the SUM1 store sits BETWEEN checksum 2's two arg
//                                                   pushes and its CALL, not next to call #1.
//   00428595 5f 5e         pop edi / pop esi    <- BEFORE the SUM2 store; pop ebx follows it.
// PS2 (PC wins): the PS2 twin is 0x44c bytes and walks sGameData field by field; the PC build
// block-copies the whole object. The names, the buffer identity and the size agree on BOTH sides.
void cSecondaryManager::CopyDataToSaveToBuffer()
{
    *(sGameData *)LoadSaveDataBuffer = *(const sGameData *)gpGameData;
    *(sStoryData *)(LoadSaveDataBuffer + 0x1fef) = gTheGameManager.m_storyMgr->m_loaded;
    LoadSaveDataBuffer[0x1fee] =                    // buffer + 0x7fb8
        ((cSecondaryManager *)this)->CalculateCheckSum(LoadSaveDataBuffer, 0x7fb8);
    LoadSaveDataBuffer[0x277b] =                    // buffer + 0x9dec
        ((cSecondaryManager *)this)->CalculateCheckSum(LoadSaveDataBuffer + 0x1fef, 0x1e30);
}

// cSecondaryManager::CopyLoadedDataFromBuffer()  (OG 0x004285a0, 0x77 bytes; PS2 0x2a3f10)
// The reverse direction plus the three validation gates. The buffer is the copy SOURCE here, which is
// what settles the direction of the pair: 0x00428540 has EDI = buffer, 0x004285a0 has ESI = buffer
// (rep movsd writes [EDI] <- [ESI]).
//
// COMPARISON ORDER IS BYTE-CRITICAL: writing `CalculateCheckSum(...) != stored` makes MSVC emit
// `cmp eax,[mem]` (opcode 3B) where the OG has `cmp [mem],eax` (opcode 39). Both gates are therefore
// spelled stored-on-the-LEFT with the computed value in a named temporary.
//
// BYTE-CRITICAL ORDER (re-measured from the retail image 2026-10-20):
//   004285a0 a1 149b5600   mov  eax,[569B14h]   <- GATE 1 magic (buffer+0x7fb4), before the prologue
//   004285ab 8bd9          mov  ebx,ecx         <- AFTER the CMP, so `this` is spilled late
//   004285e2 68 301e0000   push 1E30h           <- checksum-2 arg2 hoisted above the rep movsd;
//   004285e7 f3a5          rep movsd               arg1 (PUSH 569B1Ch) comes AFTER it
//   004285f5 8b0d 4cb95600 mov  ecx,[56B94Ch]   <- GATE 3 loads the stored SUM2 BEFORE pop edi
//   004285fe 5e            pop esi              <- and pops esi AFTER the CMP ECX,EAX
// OG QUIRK, reproduced deliberately: blob 1 is copied back over *gpGameData at 004285e7 BEFORE
// checksum 2 is validated at 004285fc, so a save file with a corrupt blob 2 still clobbers the live
// game data. Do NOT "fix" this -- the ordering IS the retail behaviour.
//
// RETURN CONTRACT: the success path returns whatever 0x00411700 leaves in EAX (there is no MOV EAX,1).
// UNATTESTED: the caller 0x00429400 has no ledger row (queue hk-missing-row-00429400), so nothing
// proves whether the value is read -- recorded as an open item, not assumed.
// PS2 (PC wins): the PS2 twin loads from a memory card, not from this buffer; only the name and the
// role are shared.
int cSecondaryManager::CopyLoadedDataFromBuffer()
{
    if (LoadSaveDataBuffer[0x1fed] != 0xf00cf00c)       // buffer + 0x7fb4 -- GATE 1 (magic)
        return 0;
    int sum1 = ((cSecondaryManager *)this)->CalculateCheckSum(LoadSaveDataBuffer, 0x7fb8);
    if (LoadSaveDataBuffer[0x1fee] != sum1)             // buffer + 0x7fb8 -- GATE 2 (checksum 1)
        return 0;

    *(sGameData *)gpGameData = *(const sGameData *)LoadSaveDataBuffer;

    int sum2 = ((cSecondaryManager *)this)->CalculateCheckSum(LoadSaveDataBuffer + 0x1fef, 0x1e30);
    if (LoadSaveDataBuffer[0x277b] != sum2)             // buffer + 0x9dec -- GATE 3 (checksum 2)
        return 0;

    return gTheGameManager.m_storyMgr->SetLoadedStoryData((sStoryData *)(LoadSaveDataBuffer + 0x1fef));
}

// cSecondaryManager::CalculateCheckSum(const void*, int)  (OG 0x00428620; PS2 CalculateCheckSum__17cSecondaryManagerFPCvi
// @0x2a4200) -- rolling checksum: the sum of adjacent byte products over the buffer (len-1 pairs). Counted
// loop + walking pointer per the PS2 twin; 	his is unused.
int cSecondaryManager::CalculateCheckSum(const void *data, int len)
{
    int sum = 0;
    const unsigned char *bytes = (const unsigned char *)data;
    for (int i = 0; i < len - 1; i++) {
        int product = bytes[0] * bytes[1];
        sum += product;
        bytes++;
    }
    return sum;
}

// cSecondaryManager::SetRaceData()  (OG 0x00428650, 0x552; PS2 0x002a4240) -- turn the menus' choices into the race
// data: racers and laps of the game mode, catch-up, who drives (human, AI, bonus-game or boss racer), controllers,
// cars, wheels, upgrades and start numbers. Mode 2 keeps the counts and drivers it was given.
void cSecondaryManager::SetRaceData()
{
    if (CmdLine_HasArg("/foyer")) {
        gpRaceData->m_gameMode = 7;
        gTheGameManager.m_foyerMgr->m_pending = 0;
    }
    if (CmdLine_HasArg("/explore")) {
        gpRaceData->m_gameMode = 7;
        gTheGameManager.m_foyerMgr->m_pending = 1;
    }

    int numHumans;
    if (gpRaceData->m_mode == 1) {
        gpRaceData->m_numRacers = 2;
        numHumans = 2;
    } else {
        switch (gpRaceData->m_gameMode) {
        case 4:
            numHumans = 1;
            gpRaceData->m_numRacers = cBonusGameManager::GetNumberOfRacers(gpRaceData->m_world);
            break;
        case 7:
            gpRaceData->m_numRacers = 1;
            numHumans = 1;
            break;
        case 6:
            if (gpRaceData->m_world != 0 && gpRaceData->m_track != 5) {
                gpRaceData->m_numRacers = GetNumberOfRacersForANormalRace();
                numHumans = 1;
                break;
            }
        case 5:
            gpRaceData->m_numRacers = 2;
            numHumans = 1;
            break;
        case 8:
            gpRaceData->m_numRacers = 8;
            numHumans = 0;
            break;
        default:
            if (gpRaceData->m_mode != 2)
                gpRaceData->m_numRacers = GetNumberOfRacersForANormalRace();
            numHumans = 1;
            if (CmdLine_HasArg("/racers"))
                gpRaceData->m_numRacers = CmdLine_GetArgInt("/racers");
            break;
        }
    }

    if (gpRaceData->m_mode != 2) {
        switch (gpRaceData->m_gameMode) {
        case 5:
            gpRaceData->m_numLaps = 999;
            break;
        case 8:
            gpRaceData->m_numLaps = 1;
            break;
        case 6:
            gpRaceData->m_numLaps = DefaultNumberOfLapsPerTrack[gpRaceData->m_world][gpRaceData->m_track - 1];
            break;
        case 0:
        case 1:
            gpRaceData->m_numLaps = gpGameData->m_laps[gpRaceData->m_world][gpRaceData->m_track - 1];
            break;
        case 2:
            gpRaceData->m_numLaps = gpRaceData->m_leagueLaps[gpRaceData->m_leagueRace];
            break;
        }
    }

    if (gpRaceData->m_mode != 2) {
        switch (gpRaceData->m_gameMode) {
        case 5:
        case 3:
        case 4:
        case 7:
            gpRaceData->m_catchUp = 0;
            break;
        default:
            gpRaceData->m_catchUp = gpGameData->m_iA4;
            break;
        }
    }

    int i;
    if (gpRaceData->m_mode != 2) {
        for (i = 0; i < numHumans; i++) {
            gpRaceData->m_players[i].m_control = 1;
            gpRaceData->m_players[i].m_racerKind = 1;
            gpRaceData->m_players[i].m_unk18 = 0;
            if (gpRaceData->m_gameMode == 5)
                gpRaceData->m_players[i].m_unk18 = 9;
        }
        for (; i < gpRaceData->m_numRacers; i++) {
            if (gpRaceData->m_gameMode == 5) {
                gpRaceData->m_players[i].m_control = 4;
                gpRaceData->m_players[i].m_unk18 = 0x10;
            } else {
                gpRaceData->m_players[i].m_control = 2;
                gpRaceData->m_players[i].m_unk18 = 0;
            }
            switch (gpRaceData->m_gameMode) {
            default:
                gpRaceData->m_players[i].m_racerKind = 1;
                break;
            case 6: {
                int kind = 1;
                if (gpRaceData->m_track == 5) {
                    switch (gpRaceData->m_world) {
                    case 1: kind = 4; break;
                    case 2: kind = 5; break;
                    case 3: kind = 2; break;
                    case 4: kind = 6; break;
                    }
                }
                gpRaceData->m_players[i].m_racerKind = kind;
                break;
            }
            case 4:
                gpRaceData->m_players[i].m_racerKind = 3;
                break;
            }
        }
    }

    numHumans = 0;
    for (i = 0; i < gpRaceData->m_numRacers; i++) {
        sRacePlayerRecord &player = gpRaceData->m_players[i];
        if (player.m_control == 1 && numHumans < 2) {
            player.m_playerFlag = gpGameData->m_playerFlagA8[numHumans];
            gpGameData->m_mappings[numHumans].MapController(gTheGameManager.GetController(i));
            numHumans++;
        } else {
            player.m_playerFlag = 0;
        }
    }

    if (gpRaceData->m_mode == 1)
        gpRaceData->m_viewportLayout = gpGameData->m_option94;
    else
        gpRaceData->m_viewportLayout = 0;

    ChooseCars();

    for (i = 0; i < gpRaceData->m_numRacers; i++) {
        sRacePlayerRecord &player = gpRaceData->m_players[i];
        int wheels = player.m_carData.m_f08;
        if (player.m_carData.m_f04 < 3)
            wheels = 0;
        player.m_wheelData = &WheelData[wheels];
    }

    for (i = 0; i < gpRaceData->m_numRacers; i++) {
        sRacePlayerRecord &player = gpRaceData->m_players[i];
        if (player.m_control == 1) {
            if (gpRaceData->m_storyActive) {
                cCarUpgradeAwards &awards = gTheGameManager.m_storyMgr->m_current.m_carUpgrades;
                player.m_upgrades[0] = awards.GetUpgradeValue(0);
                player.m_upgrades[1] = awards.GetUpgradeValue(1);
                player.m_upgrades[2] = awards.GetUpgradeValue(2);
            } else if (gpRaceData->m_gameMode == 5) {
                player.m_upgrades[0] = 0.4f;
                player.m_upgrades[1] = 0.0f;
                player.m_upgrades[2] = 0.4f;
            } else {
                player.m_upgrades[0] = 0.0f;
                player.m_upgrades[1] = 0.0f;
                player.m_upgrades[2] = 0.0f;
            }
            if (m_cheatDetector->IsCheatActive(eCheatSuperSpeed)) {
                player.m_upgrades[2] = 1.0f;
                player.m_upgrades[0] = 1.0f;
            }
        } else {
            switch (player.m_racerKind) {
            default:
                player.m_upgrades[0] = 0.0f;
                player.m_upgrades[1] = 0.0f;
                player.m_upgrades[2] = 0.0f;
                break;
            case 6:
                player.m_upgrades[0] = 1.0f;
                player.m_upgrades[1] = 0.5f;
                player.m_upgrades[2] = 0.6f;
                break;
            case 5:
                player.m_upgrades[0] = 1.0f;
                player.m_upgrades[1] = 0.0f;
                player.m_upgrades[2] = 0.1f;
                break;
            }
        }
    }

    for (i = 0; i < gpRaceData->m_numRacers; i++) {
        sRacePlayerRecord &player = gpRaceData->m_players[i];
        if (player.m_racerKind == 2 && player.m_control != 1)
            player.m_racerNumber = 6;
        else
            player.m_racerNumber = i + 1;
    }
}

// ---------------------------------------------------------------------------------------------------
// cSecondaryManager::GetNumberOfRacersForANormalRace()  (OG 0x00428bf0, 0x58 bytes; PS2 0x2a4a40)
// TU-LOCAL VIEW -- see cSecondaryManagerVideoView above for why the spine is not edited.

// Pick the field racer count: gpGameData+0x20c selects 4 (<=2), 6 (<=4) or 8 (otherwise), and a
// `/cars <n>` command line overrides it -- but ONLY with one of those same three values, otherwise the
// field default stands. `this` is DEAD (ECX is read by none of the 24 instructions); the __thiscall
// comes from the two call sites, both inside SetRaceData 0x00428650, each doing `mov ecx,esi` first
// (0x00428710 and 0x0042873a) -- the convention is read off the callers, never off the callee.
//
// BYTE-CRITICAL (re-measured from the retail image):
//   00428bf0 a1 bc e3 53 00  mov  eax,[53E3BCh]      <- the gpGameData POINTER alone, before the prologue
//   00428bf5 56              push esi                   push
//   00428bf6 be 08 00 00 00  mov  esi,8               <- the default materialises after the push
//   00428bfb 8b 80 0c 02 00 00 mov eax,[eax+20Ch]     <- and only NOW the +0x20c field load
//   The ladder is cmp 2 / jg / mov esi,4 / jmp, then cmp 4 / jg / mov esi,6 -- so the <=2 arm is the
//   fallthrough and 8 is the initialiser; a ternary chain would invert the JG and reorder the arms.
//   The membership test is three cmp/je pairs sharing ONE exit (0x00428c46), not a range check.
// PS2 (PC wins): the twin is literally `jr ra / li v0,6` -- it returns the constant 6. The 4/6/8 ladder
//   and the /cars override have no PS2 counterpart; the port keeps the source NAME regardless.
int cSecondaryManager::GetNumberOfRacersForANormalRace()
{
    sGameData *g = gpGameData;
    int n = 8;
    int setting = g->m_numRacersSetting;
    if (setting <= 2)
        n = 4;
    else if (setting <= 4)
        n = 6;
    if (CmdLine_HasArg("/cars")) {
        int v = CmdLine_GetArgInt("/cars");
        if (v == 4 || v == 6 || v == 8)
            return v;
    }
    return n;
}

// cSecondaryManager::ChooseCars()  (OG 0x00428c50, 0x1e8; PS2 0x002a4a50) -- give every racer of the race
// data its car and minifig: computer racers (control 2), and humans when ChooseAIPlayers dressed them too
// (its cheat result), take the chosen default car and character; otherwise an adventure human takes the
// story's character and that world's car (the +0x234 build in the world-0 mode-4 race); a control-4 racer
// copies the player its +0x18 index (low two bits) names. Branch order is the PS2 twin's.
void cSecondaryManager::ChooseCars()
{
    sCharacterInfo characters[8];
    int cars[8];
    int aiDressedHumans = ChooseAIPlayers(characters, cars);
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        sRacePlayerRecord &player = gpRaceData->m_players[i];
        if (player.m_control == 1) {
            if (aiDressedHumans) {
                player.m_carData = *m_carCreationData[cars[i]];
                player.m_character = characters[i];
            } else if (gpRaceData->m_storyActive) {
                int human = i ? 1 : 0;
                player.m_character = *gTheGameManager.GetStoryManager()->m_current.GetCharacter(human, player.m_characterId);
                if (gpRaceData->m_gameMode == 4 && gpRaceData->m_world == 0)
                    player.m_carData = *m_carCreationData[45];
                else
                    player.m_carData = *gTheGameManager.GetStoryManager()->m_current.GetCarCreationData(human, gpRaceData->m_world);
            }
        } else if (player.m_control == 2) {
            player.m_carData = *m_carCreationData[cars[i]];
            player.m_character = characters[i];
        } else if (player.m_control == 4) {
            int source = player.m_unk18 & 3; // retail reads gpRaceData again for the second copy
            player.m_carData = gpRaceData->m_players[source].m_carData;
            player.m_character = gpRaceData->m_players[source].m_character;
        }
    }
}

// cSecondaryManager::ChooseAIPlayers(sCharacterInfo*,int*)  (OG 0x00428e40, 0x20c; PS2 0x002a4fa0) -- dress
// the computer racers: each AI slot i takes an NPC by world -- the generic line-up in order, Xalax's racers on
// world 4, and in adventure races the world's boss (0x1f / 0x35 on track 5) or the track's rival (8..11) --
// and gets that NPC's minifig and car; an NPC with no car (-2) takes one of the world's cars in turn. Then,
// on world 3 with cheat bit 9 on, every human racer is dressed as NPC 5 in car 0x1a and 1 is returned
// (0 otherwise). The cheat / npc / car numbers starting at -1 are the PS2 body; `car` is a reference because retail
// walks the slot and the tables off one pointer [inferred]; `character` is known only from the bytes (owner OK 24.12.2026). Both static tables are LR2.MAP function statics
// (GenericRacerNPCs$3393 / XalaxRacerNPCs$3394).
int cSecondaryManager::ChooseAIPlayers(sCharacterInfo *characters, int *cars)
{
    static int GenericRacerNPCs[8] = { 0, 5, 2, 1, 3, 7, 6, 4 };
    static int XalaxRacerNPCs[8] = { 53, 54, 55, 56, 57, 58, 59, 60 };
    cBodypartManager *bodyparts = gTheGameManager.m_bodypartMgr;
    int firstCar = FirstCarsPerWorld[gpRaceData->m_world];
    int numCars = NumCarsPerWorld[gpRaceData->m_world];
    int i;

    for (i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_players[i].m_control != 2)
            continue;
        int &car = cars[i];
        sCharacterInfo &character = characters[i];
        int npc;
        switch (gpRaceData->m_world) {
        case 2:
            if (gpRaceData->m_gameMode == 6 && gpRaceData->m_track == 5)
                npc = 0x1f;
            else
                npc = GenericRacerNPCs[i];
            break;
        case 4:
            if (gpRaceData->m_gameMode == 6 && gpRaceData->m_track == 5)
                npc = 0x35;
            else
                npc = XalaxRacerNPCs[i];
            break;
        default:
            if (gpRaceData->m_gameMode == 6) {
                switch (gpRaceData->m_track) {
                case 4:  npc = 11; break;
                case 3:  npc = 10; break;
                case 2:  npc = 9;  break;
                default: npc = 8;  break;
                }
            } else {
                npc = GenericRacerNPCs[i];
            }
            break;
        case 1:
        case 3:
            npc = GenericRacerNPCs[i];
            break;
        }
        bodyparts->GetCharacterInfo(NPCInfo[npc].name, character);
        car = NPCInfo[npc].field_10;
        if (car == -2)
            car = firstCar + i % numCars;
    }

    int cheat = -1;
    if (gpRaceData->m_world == 3 && m_cheatDetector->IsCheatActive(eCheatBeMartian))
        cheat = 9;
    int cheatNpc = -1;
    int cheatCar = -1;
    if (cheat == 9) {
        cheatNpc = 5;
        cheatCar = 0x1a;
    }
    if (cheatNpc != -1 && cheatCar != -1) {
        sCharacterInfo info;
        bodyparts->GetCharacterInfo(NPCInfo[cheatNpc].name, info);
        for (i = 0; i < gpRaceData->m_numRacers; i++) {
            if (gpRaceData->m_players[i].m_control == 1) {
                characters[i] = info;
                cars[i] = cheatCar;
            }
        }
        return 1;
    }
    return 0;
}

// cSecondaryManager::GetButtonPressed(unsigned int)  (OG 0x00429060, 0x49 bytes; PS2 0x2a5340) — poll all 3
// secondary controllers via the cSecondaryControls sub-object (@this+0x78): refresh their edge data, then
// return 1 as soon as an active controller's edge-button field (@+4) intersects `mask`, else 0. Body-confirmed
// == PS2 GetButtonPressed.
int cSecondaryManager::GetButtonPressed(unsigned int mask)
{
    m_controls->ReadSecondaryControllerData(0xffffffff);
    int i = 0;
    while (m_controls->IsControllerActive(i) == 0 ||
           (((sEdgeControlData *)m_controls->GetEdgeControlData(i))->buttonEdge & mask) == 0) {
        i = i + 1;
        if (i > 2)
            return 0;
    }
    return 1;
}

// cSecondaryManager::GetCamera3D(cCamera*&)  (OG 0x004290b0, 0x76 bytes; PS2 GetCamera3D__17cSecondary
// ManagerFRP7cCamera 0x2a53d0) -- claim the first free 3D-camera slot (ids @+0x120, 3 of them; id -1 = free):
// stamp it with a fresh id from the second integer random stream (never -1), hand the caller the slot's camera object
// (@+0x114) and return the id. Returns -1 when all 3 slots are busy. Objects @+0x114, ids @+0x120 (as ReturnCamera3D).
int cSecondaryManager::GetCamera3D(cCamera *&out)
{
    int i;
    for (i = 0; i < 3; i++)
        if (m_camera3DIds[i] == -1)
            break;
    if (i >= 3)
        return -1;
    m_camera3DIds[i] = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandInt();
    if (m_camera3DIds[i] == -1)
        m_camera3DIds[i] = 0;
    out = m_cameras3D[i];
    return m_camera3DIds[i];
}

// cSecondaryManager::ReturnCamera3D(cCamera*&, int)  (OG 0x00429130, 0x4d bytes) — find the 3D-camera slot
// (ids @+0x120, 3 of them) holding `slot`; free it (id = -1), null the caller's handle, and clear the camera
// object's active flag (@+0x1c0). Objects live @+0x114.
void cSecondaryManager::ReturnCamera3D(cCamera *&out, int slot)
{
    int i;
    for (i = 0; i < 3; i++)
        if (m_camera3DIds[i] == slot)
            break;
    if (i >= 3)
        return;
    m_camera3DIds[i] = -1;
    out = 0;
    m_cameras3D[i]->m_active = 0;
}

// cSecondaryManager::GetMiniFig(cLegoMiniFig*&)  (OG 0x00429180, 0x55 bytes; PS2 0x002a5500) — twin of
// GetAmbientLight for the minifig slot (id @+0x130, object @+0x12c).
int cSecondaryManager::GetMiniFig(cLegoMiniFig *&out)
{
    if (m_miniFigId != -1)
        return -1;
    m_miniFigId = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandInt();
    if (m_miniFigId == -1)
        m_miniFigId = 0;
    out = m_miniFig;
    return m_miniFigId;
}

// cSecondaryManager::ReturnMiniFig(cLegoMiniFig*&, int) — OG FUN_004291e0. Release the cached minifig (slot
// @+0x130 = free), null the caller's handle, then put the minifig back to its idle pose: ChangeMiniFigMode(5)
// and skeleton HeadOverride(0). The minifig ptr @+0x12c is re-read for each call (not cached). `i` unused.
void cSecondaryManager::ReturnMiniFig(cLegoMiniFig *&out, int i)
{
    (void)i;
    m_miniFigId = -1;
    out = 0;
    m_miniFig->ChangeMiniFigMode(5);
    m_miniFig->skeleton->HeadOverride(0);
}

// cSecondaryManager::GetAmbientLight(cAmbientLight*&) — OG FUN_00429220. If the ambient-light slot (@+0x138) is
// free (-1), claim a random id, avoiding the -1 sentinel, hand back the ambient-light ptr (@+0x134) and return the id;
// else return -1 (already in use).
int cSecondaryManager::GetAmbientLight(cAmbientLight *&out)
{
    if (m_ambientLightId != -1)
        return -1;
    m_ambientLightId = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandInt();
    if (m_ambientLightId == -1)
        m_ambientLightId = 0;
    out = m_ambientLight;
    return m_ambientLightId;
}

// cSecondaryManager::ReturnAmbientLight(cAmbientLight*&, int) — OG FUN_00429280. Release the current ambient light
// (mark slot @+0x138 free = -1) and null the caller's handle.
void cSecondaryManager::ReturnAmbientLight(cAmbientLight *&out, int flag)
{
    m_ambientLightId = -1;
    out = 0;
}

// cSecondaryManager::GetDirectionalLight(cDirectionalLight*&)  (OG 0x004292a0, 0x76 bytes; PS2 0x2a5680) --
// twin of GetCamera3D with the directional-light slot arrays (ids @+0x148, objects @+0x13c).
int cSecondaryManager::GetDirectionalLight(cDirectionalLight *&out)
{
    int i;
    for (i = 0; i < 3; i++)
        if (m_dirLightIds[i] == -1)
            break;
    if (i >= 3)
        return -1;
    m_dirLightIds[i] = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandInt();
    if (m_dirLightIds[i] == -1)
        m_dirLightIds[i] = 0;
    out = m_dirLights[i];
    return m_dirLightIds[i];
}

void cSecondaryManager::ReturnDirectionalLight(cDirectionalLight *&out, int slot)
{
    int i;
    for (i = 0; i < 3; i++)
        if (m_dirLightIds[i] == slot)
            break;
    if (i >= 3)
        return;
    m_dirLightIds[i] = -1;
    out = 0;
    m_dirLights[i]->SwitchLight(0);
}

// cSecondaryManager::SaveGame()  (OG 0x00429370, 0x36 bytes; PS2 0x2a57c0) — enter the save-game state
// (state@+0x58 = 4, flag@+0x5c = 1); if a story session is active (*(0x53e3c0)->+4 != 0) hand off to
// cStoryManager::SaveStoryData; then zero the save-data staging buffer (0x277c dwords, rep stosd). PS2 twin
// continues with the memory-card UI; the PC build (no memory card) stops after the buffer clear. == PS2 head.
void cSecondaryManager::SaveGame()
{
    m_state = 4;
    m_stateStarted = 1;
    if (gpRaceData->m_storyActive != 0)
        gTheGameManager.m_storyMgr->SaveStoryData();
    int *p = LoadSaveDataBuffer;
    int i = 0x277c;
    do { *p++ = 0; } while (--i != 0);
}

// cSecondaryManager::LoadGame()  (OG 0x004293b0, 0x1f bytes; PS2 0x2a5ac0) — enter the load-game state
// (state@+0x58 = 3, flag@+0x5c = 1) and zero the save-data staging buffer (0x277c dwords, rep stosd). The PS2
// twin then builds a memory-card message-box UI; the PC build has no memory card, so LoadGame stops here.
void cSecondaryManager::LoadGame()
{
    m_state = 3;
    m_stateStarted = 1;
    int *p = LoadSaveDataBuffer;
    int i = 0x277c;
    do { *p++ = 0; } while (--i != 0);
}

// cSecondaryManager::CheckMemCardSpace()  (OG 0x004293d0, 0x19 bytes; PS2 0x2a5b20) — enter the mem-card-check
// state (state@+0x58 = 5, flag@+0x5c = 1) and clear the result field (@+0x250). The PS2 twin then queries the
// application and pops a cMessageBox if no card; the PC build (no memory card) stops here. == PS2 head.
void cSecondaryManager::CheckMemCardSpace()
{
    m_state = 5;
    m_stateStarted = 1;
    m_memCardResult = 0;
}

// cSecondaryManager::SetMemoryCardSlot(int) — OG FUN_004293f0. Store the memory-card slot @+0x240. This one is a
// real __thiscall member (this in ecx), unlike the singleton-static getters above.
void cSecondaryManager::SetMemoryCardSlot(int slot) { m_memoryCardSlot = slot; }

// cSecondaryManager::BeginLoadGame()  (OG 0x00429400, 0x176 bytes; LR2.MAP name) -- read the saved game file if it is
// there and has the right size, and take its data over. 1 on success.
int cSecondaryManager::BeginLoadGame()
{
    int loaded = 0;
    cFileCat::GetFileCat()->SetFlags(1, 1);
    sDirectoryName path;
    gTheGameManager.GetLR2DirectoryPath(path, 0);
    strcat(path.path, "\\");
    strcat(path.path, SaveGameFileDirName);
    strcat(path.path, "\\");
    strcat(path.path, SaveGameFileName);
    if (FileExists(path.path)) {
        cFile file(path.path, kFileRead, 0);
        int size = file.Size();
        if (size == 0x9df0) {
            loaded = file.Read(LoadSaveDataBuffer, size, 1);
            file.CloseFile();
            if (loaded)
                loaded = CopyLoadedDataFromBuffer();
        }
    }
    cFileCat::GetFileCat()->SetFlags(1, 0);
    if (loaded)
        SetUpStuffAfterLoadingGameData();
    return loaded;
}

// cSecondaryManager::SetUpStuffAfterLoadingGameData()  (OG 0x00429580, 0x94 bytes; PS2 0x002a5ba0) -- push the
// freshly loaded game data out to the systems that mirror it: re-register both player names, the sound
// settings and quality, the renderer options, and the language (the registry's choice wins when it has one).
void cSecondaryManager::SetUpStuffAfterLoadingGameData()
{
    for (int i = 0; i < 2; i++)
        gpGameData->SetPlayerName(gpGameData->m_names[i], i);
    SetSoundSettings();
    SetSoundQuality();
    gpRenderer->SetOptions(gpGameData->m_numRacersSetting, gpGameData->m_i210, gpGameData->m_i214);
    int language;
    if (gTheGameManager.RegistryLanguage(0, &language))
        gpGameData->m_language = language;
    SetNewLanguage(gpGameData->m_language);
}

// cSecondaryManager::SetScreenResolution(const sScreenResStore &)  (OG 0x00429620, 0x104 bytes; LR2.MAP, unused on PS2) -- full screen only:
// change the display mode, or go back to the old one when that fails; the game ends when even that is refused. The
// picture shown meanwhile is the "Loading" word, once the menus are loaded. Nonzero when the new mode is set.
int cSecondaryManager::SetScreenResolution(const sScreenResStore &res)
{
    if (g_screenSize->fullScreen == 0)
        return 0;
    int picture = -1;
    if (m_frontEndLoaded)
        picture = gTheGameManager.m_overlayTextureMgr->m_tex[0xb2].m_handle;
    gpRenderer->SetLoadingTexture(picture);
    sAppGraphicsSettings settings = cApplication::GetApp()->GetGraphicsSettings();
    sAppGraphicsSettings old(settings.width, settings.height, settings.bpp);
    int changed = gpRenderer->SetScreenResolution(res.width, res.height, res.depth, 0);
    if (changed == 0 && gpRenderer->SetScreenResolution(old.width, old.height, old.bpp, 0) == 0) {
        RequestExitGame();
    } else {
        ResetCameraViewport();
        if (changed) {
            settings.width = res.width;
            settings.height = res.height;
            settings.bpp = res.depth;
            cApplication::GetApp()->SetGraphicsSettings(settings, 0);
        }
    }
    return changed;
}

// cSecondaryManager::StartCharacterBuilder(int)  (OG 0x00429730, 0x19 bytes; PS2 0x002a5c70) - hand off to
// the character builder (+0x70) and move to state 6. Body-confirmed vs PS2 0x2a5c70.
void cSecondaryManager::StartCharacterBuilder(int a)
{
    m_charBuilder->Begin(a);
    m_state = 6;
}

// cSecondaryManager::StartCarBuilder(int,int)  (OG 0x00429750, 0x39 bytes; PS2 0x002a5ca0) - hand off to
// the car builder (+0x6c) and move to state 7. Begin()'s third argument is 1 unless BOTH the menu-run /
// story session block (gpRaceData) has a non-zero +0x4 AND `b` is set. Body-confirmed vs PS2
// 0x2a5ca0: same global +4 test, same argument order.
void cSecondaryManager::StartCarBuilder(int a, int b)
{
    int fresh = 1;
    if (gpRaceData->m_storyActive != 0 && b != 0)
        fresh = 0;
    m_carBuilder->Begin(a, b, fresh);
    m_state = 7;
}

// ---------------------------------------------------------------------------------------------------
// Per-TU scaffolding for SetVideoToPlay (0x00429790).
// 0x0040a600 -- reads the install path out of the registry. **UNATTESTED: LR2.MAP names nothing at this
// address, so it keeps the ADDRESS-BASED PLACEHOLDER the tree already carries in
// src/gamecontrol/GameControl.cpp rather than an invented name.** The callee cleans two stack args
// (`ret 8`). This call site spells it as a member of a cGameManager view because the OG materialises
// `mov ecx,0x5543f8` immediately before the call -- the same dead-this shape include/GameControl.h
// documents for SetShieldAnimator 0x0045e9b0. GameControl.cpp, where ECX is already live as `this`,
// keeps its own free-__stdcall declaration; neither declaration is oracle-attested (TODO).
// 17.12.2026: now the real member cGameManager::GetInstallPath (include/GameControl.h) -- the view is gone, and
// GameControl.cpp's free-__stdcall declaration with it (both callers there also set ecx = this).

// TU-LOCAL VIEW, NOT A NEW CLASS. cSecondaryManager is owned by this compiland (LR2.MAP) but declared on
// the include/Secondaries.h spine, which 39 directories transitively include; adding one member there
// would re-gate all of them. The idiom is this file's own (cAmbLightInitView,
// sSndSettingsView). The METHOD name is LR2.MAP's, at L16667:
//   002A5CF0 00000054 .text cSecondaryManager::SetVideoToPlay(const char*) (Secondaries.cpp)
// Do NOT name this cSecondaryManagerView -- include/GameControl.h already declares that name (C2011).

// cSecondaryManager::SetVideoToPlay(const char *)  (OG 0x00429790, 0x40 bytes; PS2 0x2a5cf0) -- prefix the
// registry MOVIES path onto a teleport video name and cache the result in the manager's name buffer at
// +0x90. Its single caller is cStoryManager::TeleportToWorld (0x00411de9), on both platforms.
//
// BYTE-CRITICAL ORDER (re-measured from the retail image, not taken from the packet):
//   00429790 51              push ecx                       <- 4-byte local, ECX value dead on arrival
//   00429794 8d 44 24 04     lea  eax,[esp+4]               <- the arg ADDRESS is taken first,
//   00429798 6a 00           push 0                            before the local gets its default
//   0042979a 50              push eax
//   0042979b b9 f8 43 55 00  mov  ecx,5543F8h               <- the cGameManager `this`
//   004297a0 c7 44 24 0c ..  mov  [esp+0Ch],553888h         <- the default lands AFTER the pushes
//   004297a8 e8 ..           call 0040A600                  <- callee cleans (ret 8)
//   004297b7 81 c6 90 00 00 00 add esi,90h                  <- destination formed AFTER the two string
//                                                               args are pushed, BEFORE the format ptr
// PS2 (PC wins): the twin builds an sFileName temp and block-copies 0x80 bytes into +0x90 with no path
// prefix (no registry on PS2). What is attested on BOTH sides: destination offset +0x90 and 1 caller.
void cSecondaryManager::SetVideoToPlay(const char *video)
{
    const char *path;
    path = "";
    gTheGameManager.GetInstallPath(&path, 0);
    sprintf(m_videoToPlay.name, "%s%s", path, video);
}

// cSecondaryManager::StartFrontEnd(int)  (OG 0x004297d0, 0xb05 bytes; PS2 0x002a5f20) -- load everything the menus and the
// two builders show, behind a loading screen. world = -1: the whole front end; 0 to 4: only the car builder of that world.
void cSecondaryManager::StartFrontEnd(int world)
{
    m_frontEndLoaded = 1;
    m_i68 = world;
    gpRenderer->SetVideoRAMScheme((eVideoRAMScheme)gpGameData->_unk21c);
    gpRenderer->SetLoadingState(0);
    gOverlayManager.SetNumLayersOnTop(2);

    cLoadingScreensManager *loading = gTheGameManager.m_loadingScreensMgr;
    loading->Begin(1);
    if (!gpRenderer->SetLoadingState(2))
        RequestExitGame();
    loading->Update(1);
    gpRenderer->SetLoadingState(1);

    m_camera->SetCameraActive();
    cSoundInterface::GetSoundSystem(1)->ListenerAdd(&m_camera->m_objName, m_camera);
    cSoundInterface::GetSoundSystem(1)->MasterSetReverb(0.0f, 0.0f);
    if (gTheGameManager.m_reverbAreaMgr != 0)
        gTheGameManager.m_reverbAreaMgr->Reset();
    cMobilePhysics::ChangeGravity(0.0f);

    gTheGameManager.LoadEverPresentThings(1);
    loading->SetLoadingProgress(0.05f);
    loading->Update(0);
    gTheGameManager.m_overlayTextureMgr->LoadMouseCursorTextures();
    loading->SetLoadingProgress(0.1f);
    loading->Update(0);
    gTheGameManager.m_bodypartMgr->CacheAllTheThingsThatNeedCaching();
    loading->SetLoadingProgress(0.2f);
    loading->Update(0);
    gTheGameManager.m_npcTextMgr->LoadNPCs(-1);
    loading->SetLoadingProgress(0.3f);
    loading->Update(0);

    int i;
    sInitCObject object(0, String24("NoName"), String24(""));
    sInitCamera cameraInit(object, cRect(0, 0, 0, 0), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
                           Vector(0.0f, 0.0f, 0.0f), 0, 0, 0, 0, 1, 0.01f);
    for (i = 0; i < 3; i++) {
        m_cameras3D[i] = new cCamera(&cameraInit);
        m_cameras3D[i]->InitialiseObject();
        m_cameras3D[i]->m_State.SetFlag22(1);
        m_cameras3D[i]->_unk1c8 = -1;
        m_cameras3D[i]->m_active = 0;
        m_cameras3D[i]->_unk318 = 0;
        m_cameras3D[i]->_unk1ac = 128.0f;
    }
    loading->SetLoadingProgress(0.32f);
    loading->Update(0);

    sInitLegoMiniFig figInit(0, 5, 0, 0, 0, NoName);
    m_miniFig = new cLegoMiniFig(figInit);
    m_miniFig->InitialiseObject();
    loading->SetLoadingProgress(0.33f);
    loading->Update(0);

    sInitAmbientLight ambientInit(cRGBA(0x96, 0x96, 0x96, 0xff));
    m_ambientLight = new cAmbientLight(&ambientInit);
    m_ambientLight->InitialiseObject();

    sInitDirectionalLight lightInit(sColour(0.5f, 0.5f, 0.5f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
                                    sColour(0.5f, 0.5f, 0.5f, 1.0f), Vector(0.0f, -1.0f, 0.0f), DefaultState);
    for (i = 0; i < 3; i++) {
        m_dirLights[i] = new cDirectionalLight(&lightInit);
        m_dirLights[i]->InitialiseObject();
        m_dirLights[i]->SwitchLight(0);
    }
    loading->SetLoadingProgress(0.34f);
    loading->Update(0);

    sFileName noFile("");
    const sFileName *mask1;
    const sFileName *mask2 = &noFile;
    if (world < 0) {
        mask1 = &UniqueBrickNamesFile;
    } else {
        mask1 = &UniqueBrickNamesGeneric;
        mask2 = &UniqueBrickNamesWorldSpecific[world];
    }

    sCarCreationData *savedCars[5 * 8];
    int numSavedCars = 0;
    for (i = 0; i < 5; i++) {
        if (i == world || world == -1) {
            for (int j = 0; j < 8; j++)
                savedCars[numSavedCars++] = &gpGameData->m_savedCars[i][j];
        }
    }
    sInitCObject blocksObject(2, String24("NoName"), String24(""));
    sInitUniqueBlocks blocksInit(blocksObject, UniqueBrickNamesFile,
                                 m_carCreationData, 46, *mask1, *mask2, savedCars, numSavedCars, 1, 1);
    blocksInit.progressFrom = 0.34f;
    blocksInit.progressTo = 0.7f;
    m_uniqueBlocks = new cLegoUniqueBlocks(&blocksInit);
    m_uniqueBlocks->InitialiseObject();

    m_carBuilder->Initialise(gTheGameManager.m_fontMgr->m_fonts[1], world);
    loading->SetLoadingProgress(0.8f);
    loading->Update(0);
    if (world == -1) {
        m_charBuilder->Initialise(gTheGameManager.m_fontMgr->m_fonts[1]);
        loading->SetLoadingProgress(0.9f);
        loading->Update(0);
        gTheGameManager.m_overlayTextureMgr->LoadPlayerFaceTextures(0);
        loading->SetLoadingProgress(0.95f);
        loading->Update(0);
        m_background->Begin();
        m_circularThing->Begin();
        LoadLanguageStrings();
    }
    cSoundInterface::GetSoundSystem(1)->UpLoadAllSounds();
    loading->SetLoadingProgress(1.0f);
    loading->Update(0);
    gTheGameManager.m_loadingScreensMgr->End();

    if (!gpRenderer->SetLoadingState(2))
        RequestExitGame();
    ResetCameraViewport();
    gpGameData->_unk21c = gpRenderer->GetVideoRAMScheme();
    m_mouse->Begin();
    cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
    gTheGameManager.PlayMusic(0, 1);
    cGameLoopTimeController::GetLoopTimeController().ResetTimer(0);
}

// cSecondaryManager::FinishFrontEnd(int)  (OG 0x0042a380, 0x1c9 bytes; PS2 0x002a6f50) -- close the front end
// once the CD check passes: optionally build the race data, stop the menu music and mouse, destroy the
// builders, shut down and delete the pooled lights, minifig and 3D cameras, unload the NPCs, body parts and
// cursor textures, and hand the sound system back. Statement order and the 2-down-to-0 pool loops are the
// PS2 twin's.
void cSecondaryManager::FinishFrontEnd(int a)
{
    if (DoCDCheck(1)) {
        m_frontEndLoaded = 0;
        if (a)
            SetRaceData();
        gOverlayManager.SetNumLayersOnTop(0);
        gTheGameManager.StopMusic();
        m_mouse->End();
        if (m_i68 == -1) {
            DestroyLanguageStrings();
            m_circularThing->End();
            m_background->End();
            gTheGameManager.m_overlayTextureMgr->RemovePlayerFaceTextures(0);
            m_charBuilder->Destroy();
        }
        m_carBuilder->Destroy();
        if (m_uniqueBlocks) {
            m_uniqueBlocks->ShutDownObject();
            delete m_uniqueBlocks;
            m_uniqueBlocks = 0;
        }
        int i;
        for (i = 2; i >= 0; i--) {
            if (m_dirLights[i]) {
                m_dirLights[i]->ShutDownObject();
                delete m_dirLights[i];
                m_dirLights[i] = 0;
            }
        }
        if (m_ambientLight) {
            m_ambientLight->ShutDownObject();
            delete m_ambientLight;
            m_ambientLight = 0;
        }
        if (m_miniFig) {
            m_miniFig->ShutDownObject();
            delete m_miniFig;
            m_miniFig = 0;
        }
        for (i = 2; i >= 0; i--) {
            if (m_cameras3D[i]) {
                m_cameras3D[i]->ShutDownObject();
                delete m_cameras3D[i];
                m_cameras3D[i] = 0;
            }
        }
        gTheGameManager.m_npcTextMgr->DestroyNPCs(-1);
        gTheGameManager.m_bodypartMgr->TrashAllTheThingsThatNeedTrashing();
        gTheGameManager.m_overlayTextureMgr->RemoveMouseCursorTextures();
        gTheGameManager.DestroyEverPresentThings(1);
        cSoundInterface::GetSoundSystem(1)->ListenerRemove(m_camera);
        m_camera->m_active = 0;
        gTheGameManager.m_demoMgr->Sleep();
        cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem(-1);
        cSoundInterface::GetSoundSystem(1)->FlushCache(0);
    }
}

// cSecondaryManager::LoadLanguageStrings()  (OG 0x0042a550, 0x103 bytes; PS2 0x002a7220) -- once, read every
// localisation file this build ships into one 0xea600-byte block, each language in its own 0x1d4c0-byte slot;
// a language left out keeps a null handle. Only language 3 is loaded on an NTSC build, all others otherwise.
void cSecondaryManager::LoadLanguageStrings()
{
    if (m_languageBlock == 0) {
        sFileName fileName;
        m_languageBlock = cMemorySystem::GetMemorySys()->GetMemoryHigh(0xea600, "Language strings store");
        int languages = 8;
        if (!cApplication::GetApp()->IsNTSCBuild())
            languages = ~8;
        char *block = (char *)m_languageBlock;
        for (int i = 0; i < 9; i++) {
            if (!(languages & (1 << i))) {
                m_languageStrings[i] = 0;
            } else {
                sprintf(fileName.name, "%s.%s", LocalisationFileRootName.path, LocalisationFileExtensions[i]);
                cFile file(fileName.name, kFileRead, 0);
                int size = file.Size();
                file.Read(block, size, 1);
                file.CloseFile();
                m_languageStrings[i] = (int)block;
                block += 0x1d4c0;
            }
        }
    }
}

// cSecondaryManager::DestroyLanguageStrings()  (OG 0x0042a660, 0x4d bytes; PS2 0x002a7370) — if a language
// block is allocated (@+0x4d0 != 0), clear its 9-entry string-handle table (@+0x4d4..+0x4f4, walked DOWN),
// then free the block via the memory system. Body-confirmed vs PS2 0x2a7370.
void cSecondaryManager::DestroyLanguageStrings()
{
    if (m_languageBlock != 0) {
        int *p = &m_languageStrings[8];
        int i = 9;
        do {
            *p = 0;
            p = p - 1;
            i = i - 1;
        } while (i != 0);
        if (m_languageBlock != 0) {
            cMemorySystem *m = cMemorySystem::GetMemorySys();   // receiver first (OG re-loads the ptr after)
            m->FreeMemory(m_languageBlock);
            m_languageBlock = 0;
        }
    }
}

// cSecondaryManager::SetNewLanguage(int)  (OG 0x0042a6b0, 0x34 bytes; PS2 0x002a73e0) — if the language table
// is uninitialised (@+0x64 == 0) OR this language's string handle (@+0x4d4[lang]) is non-null, (re)load its
// localisation file and reset the default player names. `||` short-circuit with a side-effect assignment in
// the RHS (handle = table[lang]). Body-confirmed vs PS2 0x2a73e0.
void cSecondaryManager::SetNewLanguage(int lang)
{
    int handle = 0;
    if (m_frontEndLoaded == 0 || (handle = m_languageStrings[lang]) != 0) {
        gOverlayManager.locMgr->LoadLocalisationFile(lang, (void *)handle, 0x10);
        (&gTheGameManager)->SetDefaultPlayerNames();
    }
}

// 0x004ba3b0 is cCamera::SetCameraActive() -- UNIQUE in LR2.MAP (Camera.cpp). The old cCDViewportPrep
// view named it `PrepForCDCheck`, a name LR2.MAP does not carry at all. Collapsed 2026-07-30.   // 0x004ba3b0 (on cSecondaryManager+0x110)

// cSecondaryManager::LoadStuffNeededForCDCheck()  (OG 0x0042a6f0, 0x4b bytes; PS2 0x2a7430) — load the CD-check
// screen resources: put the renderer in display-mode 0, load the fonts (mode 2) + special-char textures, prep
// the +0x110 viewport, then re-check the display mode (2); if it comes back 0, request exit. == PS2 twin.
void cSecondaryManager::LoadStuffNeededForCDCheck()
{
    gpRenderer->SetLoadingState(0);
    gTheGameManager.m_fontMgr->LoadFonts(2);
    gTheGameManager.m_specialCharMgr->LoadTextures();
    m_camera->SetCameraActive();
    if (gpRenderer->SetLoadingState(2) == 0)
        RequestExitGame();
}

// g_cdCharMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)


// cSecondaryManager::DestroyStuffNeededForCDCheck()  (OG 0x0042a740, 0x29 bytes; PS2 0x2a74b0) — tear down the
// resources loaded for the CD-check screen: clear a flag on the +0x110 object (@+0x1c0), unload the special-
// character textures, and destroy the fonts (mode 2). Body-confirmed == PS2.
void cSecondaryManager::DestroyStuffNeededForCDCheck()
{
    m_camera->m_active = 0;
    gTheGameManager.m_specialCharMgr->UnloadTextures();
    gTheGameManager.m_fontMgr->DestroyFonts(2);
}

// This TU used to carry `extern int g_raceStartFlag2;  // 0x00554454` -- a DEAD declaration (never
// referenced, because StartTheRace below reached the block through raw address literals instead) that was
// still an alias of g_quitState's second field. Removed in the alias collapse, 2026-07-30.

// cSecondaryManager::StartTheRace(int)  (OG 0x0042a770, 0x68 bytes; PS2 0x2a74f0) — begin the race: if no race
// data was pre-set (@+0x64 == 0) build it (SetRaceData) else close the front-end (FinishFrontEnd(1)); raise the
// race-start flags; move to state 9; and, when `a`, switch the front-end overlays (background @+0x80, menu-box
// @+0x84, circular selector @+0x88) off. Body-confirmed == PS2 StartTheRace.
void cSecondaryManager::StartTheRace(int a)
{
    if (m_frontEndLoaded != 0)
        FinishFrontEnd(1);
    else
        SetRaceData();
    // Was `*(int *)0x00554450 = 1; *(int *)0x00554454 = 0;`. A raw absolute VA is not just a hygiene
    // problem: in the standalone build nothing is mapped there, so those two stores would corrupt memory.
    // Same instruction encoding either way (`mov dword ptr [addr],imm`) -- the symbol form just adds a
    // relocation for the operand the literal hard-coded.
    gTheGameManager.m_gameMode = 1;
    gTheGameManager.m_stateStarted = 0;
    m_state = 9;
    if (a != 0) {
        m_background->SetMode(0);
        m_menuBox->SwitchOnOff(0);
        m_circularThing->SwitchOnOff(0);
    }
}

// cStoryManager::InformRaceResult(cLegoRacer*)  (0x00411b10) — declared-only cross-TU view (masked reloc);
// the story manager is gTheGameManager.m_storyMgr (the OG loads [0x00554484] into ecx).
// cSecondaryManager::InformRaceHasFinished()  (OG 0x0042a7e0, 0x7c bytes; PS2 0x2a7580) — scan the race's
// racer array (story session @0x53e3c0: count@+0x18, racers@+0x28) for the one whose finished-flag
// (*(racer+0x120)+0x3c == 1); in normal-race mode (+8==2) bump the lap/finish counters (+0x1a74/+0x1a70,
// only counting once for a non-host win), in adventure mode (+8==6) report the winner to the story manager.
// Returns the finishing racer (0 if none). `this` unused; body-identical to the PS2 twin.
cLegoRacer *cSecondaryManager::InformRaceHasFinished()
{
    cLegoRacer *racer = 0;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        cLegoRacer *cur = gpRaceData->m_racers[i];
        if (cur->m_checkPointInfo->m_i3c == 1) {
            racer = cur;
            break;
        }
    }
    switch (gpRaceData->m_gameMode) {
    case 2:
        if (gpRaceData->m_mode != 2 && racer == gpRaceData->m_racers[0])
            gpRaceData->m_hostWins++;
        gpRaceData->m_leagueRace++;
        break;
    case 6:
        gTheGameManager.m_storyMgr->InformRaceResult(racer);
        break;
    }
    return racer;
}

// cSecondaryManager::RequestExitGame() — OG FUN_0042a860 [MEDIUM: bare exit-flag setter, read by
// the app/main-loop; map's only matching method].
void cSecondaryManager::RequestExitGame() { gWindowsInfo.exitRequested = 1; }

// cSecondaryManager::FindAndStoreAvailableScreenReses()  (OG 0x0042a870, 0x245; PS2 0x002a7670) -- build the
// options menu's screen-resolution table (+0x264, 50 entries, count +0x4bc): every 16/32-bit display mode the
// renderer reports that is 640x480 or smaller, or one of 800x600 / 1024x768, or -- with more than 24MB of
// texture memory (or an unknown amount) -- 1280x1024 / 1600x1200. Kept sorted by width, height, then depth,
// without duplicates; when the table is full and starts below 640 wide, the smallest entry drops out instead.
void cSecondaryManager::FindAndStoreAvailableScreenReses()
{
    m_numScreenReses = 0;
    int numModes = gpRenderer->GetNumScreenResolutions();
    for (int i = 0; i < numModes; i++) {
        sScreenResStore res;
        int refresh;
        gpRenderer->GetScreenResolution(i, res.width, res.height, res.depth, refresh);
        if (res.depth != 16 && res.depth != 32)
            continue;

        int lowMemory = 0;
        int memory = gpRenderer->GetTextureMemory();
        if (memory != 0 && memory <= 24)
            lowMemory = 1;

        if ((res.width <= 640 && res.height <= 480) ||
            (res.width == 800 && res.height == 600) ||
            (res.width == 1024 && res.height == 768) ||
            (!lowMemory && res.width == 1280 && res.height == 1024) ||
            (!lowMemory && res.width == 1600 && res.height == 1200)) {
            int grow = 1;
            if (m_numScreenReses >= 50 && m_screenReses[0].width < 640)
                grow = 0;

            int add = 1;
            int j;
            for (j = 0; j < m_numScreenReses; j++) {
                sScreenResStore &r = m_screenReses[j];
                if (res.width == r.width && res.height == r.height && res.depth == r.depth) {
                    add = 0;
                    break;
                }
                if (res.width < r.width ||
                    (res.width == r.width && (res.height < r.height ||
                                              (res.height == r.height && res.depth < r.depth))))
                    break;
            }
            if (!add)
                continue;
            if (!grow)
                j--;
            if (j < 0 || j >= 50)
                continue;

            sScreenResStore *dst, *src;
            int n, step;
            if (grow) {
                int last = m_numScreenReses;
                if (last >= 50)
                    last = 49;
                n = last - j;
                dst = &m_screenReses[last];
                src = dst - 1;
                step = -1;
            } else {
                dst = &m_screenReses[0];
                src = dst + 1;
                n = j;
                step = 1;
            }
            for (int k = 0; k < n; k++) {
                *dst = *src;
                dst += step;
                src += step;
            }
            m_screenReses[j] = res;
            m_numScreenReses++;
            if (m_numScreenReses > 50)
                m_numScreenReses = 50;
        }
    }
}

// The object reached via cSecondaryManager+0x110 is a cCamera; SetDimensions takes a screen rect by value.
// cRect / sScreenSize / g_screenSize live in include/Camera.h — Camera.cpp owns them, and
// cCamera::InitialiseObject builds the same rect from the same global. Do not re-declare them here; that
// trips the dup ratchet.
// 2026-08-01: this call used to go through a LOCAL invention, `cViewportSetter::SetViewport`. LR2.MAP has
// zero occurrences of that class and attests `SetDimensions__7cCameraF5cRect` (Camera.cpp) for 0x004ba810,
// so the call is a cCamera method and the rect type is cRect. Corrected here and in Camera.h.
// cSecondaryManager::ResetCameraViewport()  (OG 0x0042aac0, 0x31 bytes) — reset the camera viewport (@+0x110)
// to the full screen: SetViewport({0, 0, screenW, screenH}) with the dimensions read from the screen-size
// global. Body-confirmed vs PS2.
void cSecondaryManager::ResetCameraViewport()
{
    cRect r;
    r.x = 0;
    r.y = 0;
    r.w = g_screenSize->w;
    r.h = g_screenSize->h;
    m_camera->SetDimensions(r);
}

// ===== cSecondaryManager::FindKeyboardLayoutType ======================================================

// cSecondaryManager::FindKeyboardLayoutType()  (OG 0x0042ab00, 0x132 bytes; PS2 0x002a7a50 is a stub) -- pick the
// column of the key-label table from the active Windows keyboard layout: parse its 8-hex-digit name and map the
// primary language; anything unparsable or unknown keeps the default (2, UK English).
void cSecondaryManager::FindKeyboardLayoutType()
{
    char name[KL_NAMELENGTH];
    m_keyboardLayout = 2;
    if (!GetKeyboardLayoutName(name))
        return;
    int id = 0;
    char *p = name;
    for (int i = 0; i < 8; i++, p++) {
        char c = *p;
        int digit;
        if (c >= '0' && c <= '9')
            digit = c - '0';
        else if (c >= 'a' && c <= 'f')
            digit = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            digit = c - 'A' + 10;
        else
            return;
        id = id * 16 + digit;
    }
    switch (id & 0x3ff) {
    case LANG_ENGLISH:
        m_keyboardLayout = ((id & 0xfc00) == (SUBLANG_ENGLISH_US << 10)) ? 3 : 2;
        return;
    case LANG_DANISH:
        m_keyboardLayout = 0;
        return;
    case LANG_DUTCH:
        m_keyboardLayout = 1;
        return;
    case LANG_FRENCH:
        m_keyboardLayout = 4;
        return;
    case LANG_GERMAN:
    case LANG_GREEK:
        m_keyboardLayout = 5;
        return;
    case LANG_ITALIAN:
        m_keyboardLayout = 6;
        return;
    case LANG_CATALAN:
    case LANG_SPANISH:
    case LANG_BASQUE:
        m_keyboardLayout = 7;
        return;
    case LANG_SWEDISH:
        m_keyboardLayout = 8;
        return;
    default:
        m_keyboardLayout = 2;
        return;
    }
}

// cSecondaryManager::DoCDCheck(int)  (OG 0x0042ac90, 0x295 bytes; PS2 0x002a7a60 only returns 1) -- 1 if the disc is in
// the drive. With showMessage set the two "insert the disc" lines go up until it is; while they are up the disc is
// looked for again only when a button is pressed.
int cSecondaryManager::DoCDCheck(int showMessage)
{
    if (cFile::UserFunc_GetFileSysMode() != 3)
        return 1;
    if (m_cdMessageShown) {
        if (m_state == 9)
            m_controls->ReadSecondaryControllerData(-1);
        if (!m_controls->AnyControllerActivity())
            return 0;
    }
    int present = gTheGameManager.IsCDPresent();
    if (showMessage) {
        if (present) {
            for (int i = 0; i < 2; i++) {
                if (m_cdText[i] != 0) {
                    m_cdText[i]->Free();
                    m_cdText[i] = 0;
                }
            }
            m_cdMessageShown = 0;
        } else {
            if (m_cdText[0] == 0) {
                sTextStringProps props;
                props.font = (cFont *)gTheGameManager.m_fontMgr->m_fonts[1];
                props.layer = 15;
                m_cdText[0] = gOverlayManager.GetTextString(props, -1);
                m_cdText[1] = gOverlayManager.GetTextString(props, -1);

                float scale = 0.5f;
                m_cdText[0]->SetScale(scale);
                m_cdText[0]->SetText(0x39f, 9, 0.0f);
                float width = m_cdText[0]->cachedWidth;
                if (width > 0.8f)
                    scale = 0.8f / width * 0.5f;
                m_cdText[0]->SetScale(scale);
                m_cdText[0]->SetPosition(sPoint(0.5f, 0.45f), -1);
                m_cdText[0]->SetText(0x39f, 9, 0.0f);

                scale = 0.5f;
                m_cdText[1]->SetScale(scale);
                m_cdText[1]->SetText(0x2b, 9, 0.0f);
                width = m_cdText[1]->cachedWidth;
                if (width > 0.8f)
                    scale = 0.8f / width * 0.5f;
                m_cdText[1]->SetScale(scale);
                m_cdText[1]->SetPosition(sPoint(0.5f, 0.52f), -1);
                m_cdText[1]->SetText(0x2b, 9, 0.0f);
            }
            m_cdMessageShown = 1;
        }
    }
    return present;
}

// cSecondaryManager::CheckGameIsNotRunningStraightOffCDCosThatWouldBeVeryNaughtyAccordingToLego()
// (OG 0x0042af30, 0x1b bytes; PS2 0x2a7ff0, an 8-byte stub -- the PC build carries the real check.)
// GetDriveTypeA(NULL) reports the type of the CURRENT drive; 5 is DRIVE_CDROM. If the game was started
// straight off the disc, ask for an exit and report 1; otherwise 0.
//
// The name is the ORACLE'S, verbatim, from LR2.MAP's Secondaries.cpp roster -- it sits immediately after
// DoCDCheck(int) there, and 0x0042ac90 (already rowed as DoCDCheck) sits immediately before this on PC.
// Static, like the other cheap members here: the body never touches `this` and ends in a bare `ret`.
int cSecondaryManager::CheckGameIsNotRunningStraightOffCDCosThatWouldBeVeryNaughtyAccordingToLego()
{
    if (GetDriveTypeA(0) == 5) {
        RequestExitGame();
        return 1;
    }
    return 0;
}
