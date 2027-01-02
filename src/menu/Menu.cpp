// Menu.cpp — cMenuManager (front-end menu system). PS2 twin: Menu.cpp / cMenuManager (LR2.MAP).
// PC cluster anchored by FUN_0041dec0 = cMenuManager::CreateMenu(eMenuType,int) (PS2 @0x00298c60, 12220B):
// body-confirmed 2026-07-10 by (a) caller FUN_0041caf0 = cMenuManager::UpdateMenu(float,eMenuControllers,
// sEdgeControlData*,cSecondaryControls*) [PS2 0x2971d0], via cSecondaryControls::IsControllerActive/
// GetEdgeControlData; (b) the switch(eMenuType) 0x00..0x30 page-builder shape with the "Session" menu case
// matching PS2 CreateMenu; (c) this-field layout (depth +0x198, tab phase +0x1a8, highlight +0x228, 5-slot
// column array +0x230). NOTE: the earlier "= CreateMenuItems(eMenuMode)" label was WRONG — CreateMenuItems is
// the 64B PS2 fn @0x00296b50; corrected here. CreateMenu itself (~11KB switch) is NOT reconstructed and its floor claim is UNPROVEN -- the row was never compiled nor alignment-checked (status 0x0041dec0, ledger-fix 2026-10-16).
// LAYOUT: cMenuManager is defined ONCE in include/MenuCtor.h with named members (raw cleanup 27.11.2026).
// The byte-DONE bodies use members only; the F(offset) macro below survives solely for the still-floored
// CreateMenu / SelectMenuItem bodies. Member names are role-descriptive (PS2 carries none). Backend sp5/O2.

#include "MenuCtor.h"   // cMenuManager -- the ONE class definition (layout + every member), shared with MenuCtor.cpp
#include "RaceData.h"
#include "Random.h"       // cRandomWrapper::GetRandomWrapper / cRandqUINT32 (league draw in SelectMenuItem)
#include "DemoMode.h"   // cDemoManager::Sleep 0x00406d60 (gTheGameManager.m_demoMgr)
#include "StoryControl.h"   // cStoryManager::m_loaded (CreateMenu / SelectMenuItem)
#include "Foyer.h"   // foyer manager m_committed (CreateMenu / SelectMenuItem)
#include "GameData.h"     // gpGameData (0x0053e3bc): run-time lock data, settings, saved cars
#include "CarLockData.h"  // cTrackLockData / cCarLockData unlock queries
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "Point.h"
#include "Menu.h"       // NiceRedColour / NiceBlueColour

// Where the menus stand on the screen.
static const sPoint StandardMenuPos(0.7f, 0.5f);             // 0x00561750
static const sPoint PauseMenuPos(0.5f, 0.45f);               // 0x00561708
// Height of one option, height of the title, and the distance from the middle of a menu up to its title.
// Names [inferred].
static const float MenuOptionHeight = 0.06f;                 // 0x00530294
static const float MenuTitleHeight = 0.06f;                  // 0x00530298
static const float MenuTitleOffset = -(MenuTitleHeight * 0.5f + MenuOptionHeight * 2.5f);   // 0x0056123c
static const sPoint DefaultHelpTextOutMenuPos(0.5f, 0.95f);  // 0x00561728
const sPoint MenuTabOffset(0.04f, 0.02f);             // 0x00561758
const cBGRA NiceRedColour(0x62, 0x6a, 0xff, 0xff);           // 0x00561714
const cBGRA NiceBlueColour(0xc8, 0x6a, 0x62, 0xff);          // 0x00561238
static const cBGRA GreyedOutColour(0xff, 0xff, 0xff, 0x80);  // 0x00561700
static const cBGRA MenuTitleColours[2] = {                   // 0x00561748
    cBGRA(0xff, 0xff, 0xff, 0xff), cBGRA(0xd2, 0x78, 0x14, 0xff)
};
static const sPoint SparkyFoyerMenuPos(0.3f, 0.5f);          // 0x00561720

// cTextString (Overlay.cpp) — on-screen text widget; only SetFont is referenced here. Spine owner.
#include "Overlay.h"   // SetFont(cFont&); cFont stays incomplete here (only a pointer ref is formed)
#include "PlayerName.h" // sPlayerName value type (SelectMenuItem case 0x1f name entry) — registered spine home
#include "Point.h"      // sPoint value type (StartYesNoSubMenu forwards it to cYesNo::Begin)
#include "LegoRacer.h"   // cLegoRacer::PlaySound 0x0044abd0 (case 0x30)
#include "Pause.h"      // cPauseMode g_pauseMode @0x679f88 (FinishMenu tail-calls CleanupPossiblePauseLock)
#include "MenuBox.h"   // cMenuBoxManager::Begin 0x004194c0 (plan row 0: was sMenuSecSub::Begin)

// cOverlay (Overlay.cpp) — the scrolling menu overlay held @cMenuManager+0x268. Spine def in Overlay.h.

#include "EdgeControlData.h"   // sEdgeControlData spine (16 bytes: 4 dword masks) -- needed COMPLETE
                                  // here: UpdateLeftRightMenuItems copies / zeroes a local one by value.

// The menu widgets: the REAL classes (2026-12-04; was a TU-local cMenuItem view + per-use pad views and the
// cInlA/B/C hand-vtable-store stand-ins). cMenuManager::m_items[] holds them as cMenuItem*; which class sits
// in which slot is fixed by the PS2 cMenuManager::CreateUbiquitousMenuItems 0x00296bd0 /
// CreateSecondaryOnlyMenuItems 0x00296df0 constructor calls:
//   [0] cDial  [1] cYesNo  [2] cPostRaceInfo  [3..6] cSlider  [7] cOnOff  [8] cNumberSelect
//   [9] cStringSelect  [10] cMiniFigSelect  [11] cCarSelect  [12] cNameEntry  [13] cControllerConfig
//   [14..16] cLobbyDetailsDisplay  [17] cLeagueTracks;  m_yesNo (+0x20c) is a second cYesNo.
#include "MenuItems.h"         // cMenuItem (vt 0x00530200) + cDial/cSlider/cYesNo/cOnOff/cNumberSelect/cStringSelect
#include "PostRace.h"          // cPostRaceInfo (ctor 0x00426430)
#include "SelectRacer.h"       // cMiniFigSelect (ctor 0x0042c410)
#include "SelectCar.h"         // cCarSelect (ctor 0x0042b690)
#include "NameEntry.h"         // cNameEntry (ctor 0x004243b0)
#include "ControllerConfig.h"  // cControllerConfig (ctor 0x00415760)
#include "CmdLine.h"
#include "PortOptionTexts.h"
#include "NetworkManager.h"
#include "NetworkMenu.h"       // cLobbyDetailsDisplay (ctor 0x004258d0)
#include "NetworkGarage.h"
#include "NetMessages.h"       // CleanNetLetter
#include "LeagueTracks.h"      // cLeagueTracks (ctor 0x00416b20)
#include "SecondaryControls.h"  // cSecondaryControls::AreControllersPresent
#include <algorithm>
#include <iterator>      // std::size


// (The old sMenuSecSub view of g_secondaryManager->m_menuBox is gone: 0x004194f0 is cMenuBoxManager::End and
//  0x004194c0 cMenuBoxManager::Begin -- include/MenuBox.h -- both called on the typed member now.)

// cOverlayTextureManager (g_overlayTexMgr @0x554488). PS2-CONFIRMED (2026-07-19, by body: flag 0x10 guard +
// two UnloadTexture free-loops): FUN_00436070 = cOverlayTextureManager::RemoveMenuTextures(int) — real home
// include/OverlayTextures.h, defined in src/overlaytextures/OverlayTextures.cpp (byte-DONE). Local view kept
// (declared-only) per the cross-TU convention; link-symbol reconciliation to the home type is a phase0 task.
// The local cOverlayTexMgr view is retired: both calls go through the typed g_overlayTexMgr now.

// Menu font-manager pointer (cGameManager font slot @gTheGameManager+0xcc; +4/+8 hold two cFont*).
#include "CarBuilderManager.h"   // NumCarsPerWorld / FirstCarsPerWorld (car-select arm)
#include "Secondaries.h"   // g_secondaryManager @0x00554470 (this TU also includes it lower down, after
                          // the first use -- header guard makes the earlier include a no-op there)
#include "Font.h"   // g_legoFontMgr @0x005544c4
#include "OverlayTextures.h"   // g_overlayTexMgr @0x00554488
#include "GameControl.h"
#include "NPC.h"
#include "ControlInterface.h"   // cControlInterface::ReplayAllowed 0x004b9280
#include "SoundEffect.h"   // cSoundEffect::StopSound/StartSound (cSecondaryManager::m_sounds entries)   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)


// Menu fade half-period threshold (fade advances one phase each g_pt5_530284*g_half52f408 seconds).

// --- CreateMenu (0x0041dec0) support views/externs (2026-10-20 impl run) -------------------
// Unnamed-but-live pointer globals CreateMenu reads (planck9 TODO-3: writers unknown).
// String24 default-name table = function-local static of case 0x0a (guard byte 0x00561248).
// 0x00519f5e = atexit-registration thunk inside the CRT band (declared-only, caller-cleanup).
// 0x00519f9f = 0x00519f70+0x2f, a 5-arg cdecl helper in the VENDORED blob (declared-only).
#include "Application.h"   // cApplication::GetApp()->IsNTSCBuild() (slot 31)
// Widget Begin views (ledger ps2_name signatures; declared-only, cross-TU convention):
struct sSliderV   { void Begin(int,const sPoint&,float,float,String24*,int,int,float); };   // 0x0041a340
struct sDialV     { void Begin(int,const sPoint&,float,int,float); };                        // 0x00419cb0
struct sOnOffV    { void Begin(int,const sPoint&,int,int,int); };                            // 0x0041acd0
struct sNumSelV   { void Begin(int,const sPoint&,int,int,int,int); };                        // 0x0041b8a0
struct sStrSelV   { void Begin(int,const sPoint&,int*,int,int,int*,int,float,float,int); };  // 0x0041bc20
struct sCtlCfgV   { void Begin(int,const sPoint&,int,const void*,const void*,int); };        // 0x00415930
struct sLobbyV    { void Begin(int,const sPoint&,int); };                                    // 0x00425900
struct sLeagueV   { void Begin(int,const sPoint&,int); };                                    // 0x00416b90
struct sNameEntV  { void Begin(int,const sPoint&,unsigned short*,int); };                    // 0x00424430
struct sPostRaceV { void Begin(int,const sPoint&); };                                        // 0x00426460
struct sCarSelV   { void Begin(int,const sPoint&,float,int,int,int); int  AddCar(void *cc); void SetCurrCar(int); }; // 0x0042b7c0/.2b900/.2b920
struct sFigSelV   { void Begin(int,const sPoint&,float,int,int,int); void AddMiniFig(const void *charInfo); void SetCurrMiniFig(int); }; // 0x0042c510/.2c670/.2c6b0

// (cMenuManager itself is defined in include/MenuCtor.h -- one definition for both TUs of this compiland.)

// ⛔⛔ CORRECTED AT t1233. This note used to read: "cMenuManager::ShutDownObject (PS2 0x002967e0, vtable
// slot 7) exists on PS2 but on PC it ICF-FOLDS to 0x0041c4d0, which is already reconstructed as
// cBonusAIObject::ShutDownObject in src/bonusgame/BonusgameAI.cpp ... Both this class's vtable slot 7
// and cBonusAIObject's point at the one folded function — do not reconstruct a second copy."
//
// **THERE IS NOTHING TO FOLD WITH.** cBonusAIObject's vtable is 0x00531fd4 and its slot 7 is 0x004a2fe0,
// i.e. cObject::ShutDownObject — it does not override slot 7 at all. 0x0041c4d0 is cMenuManager's outright,
// and so are the ctor 0x0041c310, the dtor 0x0041c420 + its ??_G 0x0041c400, and InitialiseObject
// 0x0041c430. All five were reconstructed under the wrong class and now live, correctly named, in
// **src/menu/MenuCtor.cpp** (view: include/MenuCtor.h), which carries the full evidence.
//
// The one body that IS genuinely ICF-folded between the two classes is GetObjectSize 0x0041c3f0 — both
// objects measure 0x2b4 — and even that is reached at SLOT 20 here and at SLOT 21 there. ⭐ A FOLDED LEAF
// IS THE ONE ADDRESS THAT CANNOT NAME A CLASS; locating a class from one is how this went wrong.

// cMenuManager::CreateSecondaryOnlyMenuItems()  (OG FUN_0041c890, 0x214; PS2 @0x00296df0, 880B) -- build the
// secondary-player-only menu items with the primary font (font manager slot 2).
// DEV-SOURCE SHAPE (2026-12-04, from PS2 0x00296df0): ONE counted loop PER ITEM CLASS over its m_items[]
// index range -- `m_items[i] = new T; m_items[i]->Initialise(font);` -- the PS2 keeps even the one-iteration
// loops (index ranges [7,8), [8,9), ...); VC6 unrolls those, leaving only the cSlider and
// cLobbyDetailsDisplay loops visible on PC. cOnOff/cNumberSelect/cStringSelect have INLINE ctors.
// Previous reconstruction (hand-unrolled, TU-local cSecItem/cInlA-C stand-ins): FLOOR 84.4% `this` reg swap.
void cMenuManager::CreateSecondaryOnlyMenuItems()
{
    cFont *font = gTheGameManager.m_fontMgr->m_fonts[2];
    int i;
    for (i = 3; i < 7; i++)   { m_items[i] = new cSlider;              m_items[i]->Initialise(font); }
    for (i = 7; i < 8; i++)   { m_items[i] = new cOnOff;               m_items[i]->Initialise(font); }
    for (i = 8; i < 9; i++)   { m_items[i] = new cNumberSelect;        m_items[i]->Initialise(font); }
    for (i = 9; i < 10; i++)  { m_items[i] = new cStringSelect;        m_items[i]->Initialise(font); }
    for (i = 10; i < 11; i++) { m_items[i] = new cMiniFigSelect;       m_items[i]->Initialise(font); }
    for (i = 11; i < 12; i++) { m_items[i] = new cCarSelect;           m_items[i]->Initialise(font); }
    for (i = 12; i < 13; i++) { m_items[i] = new cNameEntry;           m_items[i]->Initialise(font); }
    for (i = 13; i < 14; i++) { m_items[i] = new cControllerConfig;    m_items[i]->Initialise(font); }
    for (i = 14; i < 17; i++) { m_items[i] = new cLobbyDetailsDisplay; m_items[i]->Initialise(font); }
    for (i = 17; i < 18; i++) { m_items[i] = new cLeagueTracks;        m_items[i]->Initialise(font); }
}

// cMenuManager::CreateUbiquitousMenuItems()  (OG FUN_0041c750, 0xba; PS2 @0x00296bd0, 340B) -- allocate and
// initialise the always-present menu items (m_items[0..2] + the m_yesNo sub-menu) with the primary font.
// Same per-class loop shape as CreateSecondaryOnlyMenuItems (PS2 0x00296bd0), then m_yesNo outright.
void cMenuManager::CreateUbiquitousMenuItems()
{
    cFont *font = (cFont *)gTheGameManager.m_fontMgr->m_fonts[2];
    int i;
    for (i = 0; i < 1; i++) { m_items[i] = new cDial;         m_items[i]->Initialise(font); }
    for (i = 1; i < 2; i++) { m_items[i] = new cYesNo;        m_items[i]->Initialise(font); }
    for (i = 2; i < 3; i++) { m_items[i] = new cPostRaceInfo; m_items[i]->Initialise(font); }
    m_yesNo = new cYesNo;
    m_yesNo->Initialise(font);
}

// cMenuManager::DestroyUbiquitousMenuItems()  (OG FUN_0041c810, 0x74; PS2 @0x00296d40, 152B) -- tear down
// the single always-present item @+0x20c (subclass dtor), then the 3 shared items @+0x274 (down-counted):
// each gets its virtual teardown (vtable slot 2), then delete + null.
void cMenuManager::DestroyUbiquitousMenuItems()
{
    if (m_yesNo != 0) {
        m_yesNo->ShutDown();
        delete m_yesNo;
        m_yesNo = 0;
    }
    for (int i = 2; i >= 0; i--) {
        if (m_items[i] != 0) {
            m_items[i]->ShutDown();
            delete m_items[i];
            m_items[i] = 0;
        }
    }
}

// cMenuManager::DestroySecondaryOnlyMenuItems()  (OG FUN_0041cab0, 0x3f; PS2 @0x00297160, 108B) -- tear
// down the 15 secondary-player-only menu items @+0x2b0 (down-counted): run each item's virtual teardown
// (vtable slot 2), then delete it and null the slot.
void cMenuManager::DestroySecondaryOnlyMenuItems()
{
    for (int i = 17; i >= 3; i--) {
        if (m_items[i] != 0) {
            m_items[i]->ShutDown();
            delete m_items[i];
            m_items[i] = 0;
        }
    }
}

// Was `extern "C" float gFloat_52f2f0;`. Same SPELLING as LegoCar.cpp's, but C linkage made it a genuinely
// different symbol (`_gFloat_52f2f0` vs `?gFloat_52f2f0@@3MB`) -- ONE ADDRESS, ONE NAME, TWO SYMBOLS, which
// is exactly why this phase counts symbols and not names. Collapsed 2026-07-30.


// cMenuManager::GetMaxTrackNameWidth(int, cTextString*)  (OG 0x00423100, 0xb6; PS2
// GetMaxTrackNameWidth__12cMenuManagerFiP11cTextString 0x2a0200) -- body-confirmed.
// Measure the widest track name: for each of the five worlds (or just `which`, when it is not -1), push
// each of that world's track-name string ids through the supplied cTextString and keep the largest
// rendered width (+0x250). World 0 has FOUR names starting at id 0x92; the others have five, based at
// 0x8d / 0x97 / 0x9c / 0xa1. `this` is deliberately unused -- see the declaration.
float cMenuManager::GetMaxTrackNameWidth(int which, cTextString *text)
{
    float widest = 0.0f;
    for (int world = 0; world < 5; world++) {
        if (which == -1 || which == world) {
            int count = 5;
            int base;
            switch (world) {
            case 1:  base = 0x8d; break;
            case 2:  base = 0x97; break;
            case 3:  base = 0x9c; break;
            case 4:  base = 0xa1; break;
            default: base = 0x92; count = 4;
            }
            for (int i = 0; i < count; i++) {
                text->SetText(base + i, 0, 0.0f);
                float w = text->cachedWidth;
                if (w > widest)
                    widest = w;
            }
        }
    }
    return widest;
}

// cMenuManager::GetMenuItem(eMenuItems)  (OG 0x00420c80, 0x5f; PS2 0x0029bd40) -- the first free item of a kind, or 0. One case
// per kind, as in the PS2 twin's 18-entry table: stacked labels would give VC6 a two-level table.
cMenuItem *cMenuManager::GetMenuItem(eMenuItems kind)
{
    int count;
    switch (kind) {
    case eMenuItemDial: count = 1; break;
    case eMenuItemYesNo: count = 1; break;
    case eMenuItemPostRaceInfo: count = 1; break;
    case eMenuItemSlider: count = 4; break;
    case eMenuItemOnOff: count = 1; break;
    case eMenuItemNumberSelect: count = 1; break;
    case eMenuItemStringSelect: count = 1; break;
    case eMenuItemMiniFigSelect: count = 1; break;
    case eMenuItemCarSelect: count = 1; break;
    case eMenuItemNameEntry: count = 1; break;
    case eMenuItemControllerConfig: count = 1; break;
    case eMenuItemLobbyDetails: count = 3; break;
    case eMenuItemLeagueTracks: count = 1; break;
    default: return 0;
    }
    int last = kind + count - 1;
    int i;
    for (i = kind; i <= last; i++) {
        if (m_items[i]->enabled == 0)
            break;
    }
    if (i > last)
        return 0;
    return m_items[i];
}

// cMenuManager::SetActivePlayers(int)  (OG FUN_00422fd0, 26B; [inferred])
// Store v into the current per-page slot (array@0x54 stride 0x14 indexed by field_198) and field_218.
void cMenuManager::SetActivePlayers(int v)
{
    m_stack[m_depth - 1].activePlayers = v;
    m_activePlayers = v;
}

// cMenuManager::SetNextActivePlayers(int)  (OG FUN_00422ff0, 13B; [inferred])
void cMenuManager::SetNextActivePlayers(int v)
{
    m_nextActivePlayers = v;
}

// cMenuManager::FindNumMenuOptions()  (OG FUN_00423060, 45B; [inferred])
// Count how many of the 6 tab entries (@0x230, each a ptr) have a non-zero short at +4.
void cMenuManager::FindNumMenuOptions()
{
    m_numMenuOptions = m_moreLines;
    for (int i = 0; i < 6; i++)
        if (m_text[i]->text[0] != 0)
            m_numMenuOptions = m_numMenuOptions + 1;
}

// Port: see cMenuManager::m_moreLines.
enum { LINES_OF_RETAIL = 5, MOST_LINES = 10, LINE_BACK = MOST_LINES, FIRST_MORE_ITEM = 9 };
static int GetLine(int item) { return item == 5 ? LINE_BACK : item < LINES_OF_RETAIL ? item : item - FIRST_MORE_ITEM + LINES_OF_RETAIL; }
static int GetItem(int line) { return line == LINE_BACK ? 5 : line < LINES_OF_RETAIL ? line : line - LINES_OF_RETAIL + FIRST_MORE_ITEM; }

// Port: the pages behind "Port".
static const struct sPortPage {
    int         lines;
    ePortOption options[MOST_LINES];
} PortPages[PORT_PAGES] = {
    { 10, { OPTION_RENDERER, OPTION_QUALITY, OPTION_UPSCALING, OPTION_FSR, OPTION_HDR, OPTION_MOTION_BLUR, OPTION_DEPTH_OF_FIELD, OPTION_RAY_REFLECTIONS,
            OPTION_SURFACE_DEPTH, OPTION_TRACES } },
    { 4, { OPTION_FULL_SCREEN, OPTION_VSYNC, OPTION_FRAME_RATE, OPTION_LESS_LAG } },
    { 5, { OPTION_RESTORED, OPTION_SMART_BOSSES, OPTION_UNLOCK_MULTIPLAYER, OPTION_CAR_BRICKS, OPTION_SKIP_INTRO } },
};

// cMenuManager::GetParentMenuType()  (OG FUN_004231d0, 40B; [inferred])
// Return the parent menu's type when the parent shares the current menu's controller, else -1.
int cMenuManager::GetParentMenuType()
{
    int i = m_depth;
    if (i < 2)
        return -1;
    if (m_stack[i - 1].controller != m_stack[i - 2].controller)
        return -1;
    return m_stack[i - 2].type;
}

// cMenuManager::GetMenuBounds(sPoint&,sPoint&)  (OG FUN_00423090, 64B; [inferred, LR2.MAP])
int cMenuManager::GetMenuBounds(sPoint &mn, sPoint &mx)
{
    if (m_fadePhase == 1)
        return 0;
    mn = m_menuMin;
    mx = m_menuMax;
    return 1;
}

// cMenuManager::GetMenuTabBounds(sPoint&,sPoint&)  (OG FUN_004230d0, 45B; [inferred, LR2.MAP])
void cMenuManager::GetMenuTabBounds(sPoint &mn, sPoint &mx)
{
    mn = m_tabMin;
    mx = m_tabMax;
}

// cMenuManager::PlayMenuSound(int)  (OG 0x00423000, 0x19; PS2 0x002A00B0 size 0x24 [LR2.MAP L16594]) --
// DEAD-`this` forwarder: index the object table at g_secondaryManager+0x154 by the sound id and make the
// one virtual call.  BOTH platforms overwrite their own receiver with the fetched table entry (PC
// `mov ecx,[ecx+eax*4+0x154]`, PS2 `lw a0,[v0+0x154]`), which is why the body never touches a member and
// why the row once looked ownerless.  PS2 slot +0x3c = PC +0x34 plus the gcc two-word vtable header.
void cMenuManager::PlayMenuSound(int s)
{
    gTheGameManager.m_secondaryMgr->m_sounds[s]->StartSound();
}

// cMenuManager::IsOptionValid(int)  (OG FUN_00423020, 56B; [inferred])
int cMenuManager::IsOptionValid(int i)
{
    if (i >= FIRST_MORE_ITEM && i < FIRST_MORE_ITEM + m_moreLines)      // port
        return Disabled(GetLine(i)) == 0;
    if (i >= 0 && i <= 5 &&
        m_text[i]->text[0] != 0 &&
        (i > 4 || m_optionDisabled[i] == 0))
        return 1;
    return 0;
}

// cMenuManager::GetGrannyMenuType()  (OG FUN_00423200, 40B; [inferred])
int cMenuManager::GetGrannyMenuType()
{
    int i = m_depth;
    if (i < 3)
        return -1;
    if (m_stack[i - 2].controller != m_stack[i - 3].controller)
        return -1;
    return m_stack[i - 3].type;
}

// cMenuManager::GetRootMenuType()  (OG FUN_00423230, 47B; [inferred])
// Walk the menu stack top-down; return the type of the first root record, else -1.
int cMenuManager::GetRootMenuType()
{
    int i = m_depth;
    while (i > 0) {
        i--;
        if (m_stack[i].isRoot != 0)
            return m_stack[i].type;
    }
    return -1;
}

// cMenuManager::ClearMenuStack()  (OG FUN_0041dd30, 30B; PS2 ClearMenuStack @0x298a80 -- body-identical).
// Pop menu-stack entries while the current top's field@0x60 is 0. (Was mislabeled [inferred]
// "PopEmptyStackEntries" / "no standalone symbol" -- corrected: ClearMenuStack IS a standalone PS2 symbol.)
void cMenuManager::ClearMenuStack()
{
    do {
        if (m_depth < 1)
            return;
        m_depth = m_depth - 1;
    } while (m_stack[m_depth].isRoot == 0);
}

// cMenuManager::PushMenu(eMenuType,eMenuControllers,int)  (OG FUN_0041dbf0, 208B; PS2 0x00298890, 324B) --
// push a new record onto the menu stack. Body-confirmed 1:1 against the PS2 twin, which also NAMES the
// callee: SaveMenuData__12cMenuManagerFv == PC 0x00422710 (was [inferred] here).
// The stack is an array of 5-dword (0x14) records based at this+0x58: +0x00 type, +0x04 controller,
// +0x08 the `a` flag, +0x0c cleared, +0x10 the carried focus. The `ctrl == -1` default reads +0x04 of the
// PARENT record -- that is the +0x48 base (0x58 - 0x14 + 0x04), i.e. inherit the caller's controller.
// Depth lives at +0x198 and is RELOADED on every use in the OG, so it is never cached in a local here.
// cMenuManager::PopMenu(int a, int b)  (OG 0x0041dcc0, 0x70 bytes, ends 0x0041dd2f; PS2 0x002989e0, 0x9c)
// — pop `b` levels off the menu stack. Refuses when the stack is shallower than `b`; when `a` is set the
// current menu's data is saved first. After popping, the "menu changed" pair is stamped (+0x1a8 = 1,
// +0x1ac = 0) exactly as PushMenu does, and the active-menu id (+0x1a0) is refreshed from the newly
// exposed stack entry — but only when that entry's +0x60 slot is clear; otherwise it is invalidated to -1.
//
// The depth at +0x198 is RE-READ after the SaveMenuData call rather than cached across it (the OG loads it
// at 0x0041dcc8 and again at 0x0041dcdd), because the call may change it.
void cMenuManager::PopMenu(int a, int b)
{
    if (m_depth < b)
        return;
    if (a != 0)
        SaveMenuData();
    m_depth = m_depth - b;
    m_fadePhase = 1;
    m_fadeTime = 0;
    if (m_depth > 0 && m_stack[m_depth].isRoot == 0)
        m_nextMenu = m_stack[m_depth - 1].type;
    else
        m_nextMenu = -1;
}

void cMenuManager::PushMenu(int type, int ctrl, int a)
{
    if (m_depth > 0)
        SaveMenuData();
    if (ctrl == -1 && m_depth > 0)
        ctrl = m_stack[m_depth - 1].controller;
    m_stack[m_depth].type = type;
    m_stack[m_depth].controller = ctrl;
    m_stack[m_depth].isRoot = a;
    m_stack[m_depth].item = 0;
    if (m_nextActivePlayers != 0)
        m_stack[m_depth].activePlayers = m_nextActivePlayers;
    else
        m_stack[m_depth].activePlayers = m_activePlayers;
    m_depth = m_depth + 1;
    m_fadePhase = 1;
    m_fadeTime = 0;
    m_nextMenu = type;
    m_nextActivePlayers = 0;
}

// cMenuManager::StartMenu(eMenuType,eMenuControllers)  (OG FUN_0041dd50, 40B; PS2 0x298ac0) -- reset the
// pending-cancel field(+0x19c=-1) and highlight(+0x1a4=0), then push the requested menu. On PS2 the whole
// stack-push is inlined; the PC build outlines it into PushMenu (0x41dbf0) and forwards (type,ctrl,1).
void cMenuManager::StartMenu(int type, int ctrl)
{
    m_currentMenu = -1;
    m_selection = 0;
    PushMenu(type, ctrl, 1);
}

// cMenuManager::FinishMenuMode(eMenuType)  (OG FUN_0041dd80, 0x23 bytes, ends 0x0041dda3 then THIRTEEN `90`)
// -- tear the current menu right down and open `type` from a clean stack: remove the live menu, empty the
// stack, then start the requested one with controller 0.
//
// `ret 4` = one argument, and both live call sites in this file already pass a menu type (`FinishMenuMode(1)`).
//
// ALL THREE CALLEES ARE ALREADY WRITTEN AND BANKED IN THIS TU (RemoveMenu 0x00420be0, ClearMenuStack
// 0x0041dd30, StartMenu 0x0041dd50), so nothing new is declared here.
//
// THE FIRST CALL LEAVES ecx ALONE: `push esi` / `mov esi,ecx` / `push 1` / `call` -- ecx is still the entry
// `this`, so RemoveMenu needs no reload, and only the two LATER calls re-load it with `mov ecx,esi`. That is
// the ordinary consequence of the first statement being a plain member call on `this`.
//
// StartMenu's arguments are pushed right-to-left (`push 0` then `push eax`), so the forwarded `type` is
// argument ONE and the literal 0 is the controller.
void cMenuManager::FinishMenuMode(int a)
{
    RemoveMenu(1);
    ClearMenuStack();
    StartMenu(a, 0);
}

// cMenuManager::RestartMenu(eMenuControllers,eMenuType)  (OG FUN_0041ddb0, 0x8c bytes; PS2 0x298ae0) -- unwind
// the menu stack back to the entry of the requested `type` (when type != -1, walking records of 0x14 stride
// down from depth@+0x198, bailing if a record's field@+8 is set), then re-arm the tab phase (+0x1a8=1,+0x1ac=0)
// and refresh the current-menu-type (+0x1a0)/highlight(+0x1a4). `ctrl` is unused. Body-confirmed == PS2.
void cMenuManager::RestartMenu(int /*ctrl*/, int type)
{
    if (type != -1) {
        int depth = m_depth;
        sMenuStackEntry *rec = &m_stack[depth - 1];
        int cur = rec->type;
        while (cur != type) {
            depth--;
            rec--;
            if (depth <= 0)
                return;
            if (rec[1].isRoot != 0)
                return;
            cur = rec->type;
        }
        m_depth = depth;
    }
    m_fadePhase = 1;
    m_fadeTime = 0;
    if (m_depth > 0) {
        m_nextMenu = m_stack[m_depth - 1].type;
    } else {
        m_nextMenu = -1;
    }
    m_selection = 0;
}

// cMenuManager::GetDialValue(int)  (OG FUN_00423770, 46B; ORACLE-NAMED t1076)
// cMenuManager::NotifyLoadSaveHasFinished(int)  (OG 0x00422620, 0xd5; PS2 0x0029F280 size 0x380
// [LR2.MAP L16585]) -- the yes/no answer to a save/load prompt has come back. Pick the record the menu
// stack is on, t = *[this + 0x44 + this[0x198]*0x14], and finish that menu.  Every arm ends with
// this+0x204 = 0; +0x1d8 = 4 belongs to the 0x2e path only.
//   t == 0x2e -> FinishMenu(1); [0x1d8] = 4; [0x204] = 0
//   t == 0x2b -> FinishMenuMode(1); [0x204] = 0
//   t == 0x2a -> switch ([0x204]): cases 1/3/4 -> granny(0x2e)&&res ? the 0x2e path
//                                        : root(0x2b)&&res ? FinishMenuMode(1) : PopMenu(1,1); [0x204] = 0
//                          case  2       -> res ? the 0x2e path : RestartMenu(0,0x19); [0x204] = 0
//   else      -> [0x204] = 0
// PC BEATS PS2: the PS2 twin INLINES RemoveMenu + the pop loop + the +0x19c..+0x1a8 stores in every arm
// (hence the 0x238 ratio, below this compiland band) and its 0x2a/else leg ends in an inlined SaveMenuData
// where PC factors a PopMenu(1,1) call -- PC's factoring into the byte-DONE FinishMenu/FinishMenuMode/
// PopMenu is what the bytes show, so PC wins (TODO in the packet).
// BYTE-IDENTICAL 2026-12-04 (base) as TWO switches, as on PS2 0x0029f280 (which also carries a no-op case 6):
// (a) the OUTER chain `sub eax,2ah/jz`, `dec/jz`, `sub eax,3/jnz` is VC6's lowering of a 3-case SWITCH on the
// menu type with the 0x2a body FIRST in source (the old if/else-if chain floored at 86.8%), and the one shared
// `m_saveLoadState = 0` after it is what the tail-shared default labels below are; (b) the INNER arm must be a real
// `switch` over cases 1..4 with 1/3/4 SHARING one body, so c2 builds the dense 4-entry jump table at
// 0x004226f8 (relocated operands) with the `dec/cmp 3/ja` guard pair, not a compare chain; (c) the
// argument is loaded TWICE -- once into EDI in the 1/3/4 arm (after the GetGrannyMenuType call) and once
// into EAX in the case-2 arm -- never hoisted above the switch, while `push edi` stays unconditional at
// entry (register reservation); (d) [0x1d8] = 4 sits BETWEEN the FinishMenu call and the [0x204] store.
// MSVC tail-shares three labels here: the 0x2b outer arm jumps INTO the root(0x2b) block, the 0x2e outer
// arm jumps INTO the granny block's body, and BOTH defaults land on the [0x204] store that follows
// RestartMenu.  Do not "clarify" that with extra temporaries -- it is the measured layout.
void cMenuManager::NotifyLoadSaveHasFinished(int result)
{
    switch (m_stack[m_depth - 1].type) {
    case 0x2a:
        switch (m_saveLoadState) {
        case 1:
        case 3:
        case 4:
            if (GetGrannyMenuType() == 0x2e && result != 0) {
                FinishMenu(1);
                m_pendingAction = 4;
            } else if (GetRootMenuType() == 0x2b && result != 0) {
                FinishMenuMode(1);
            } else {
                PopMenu(1, 1);
            }
            break;
        case 2:
            if (result != 0) {
                FinishMenu(1);
                m_pendingAction = 4;
            } else {
                RestartMenu(0, 0x19);
            }
            break;
        }
        break;
    case 0x2b:
        FinishMenuMode(1);
        break;
    case 0x2e:
        FinishMenu(1);
        m_pendingAction = 4;
        break;
    }
    m_saveLoadState = 0;
}// Scan items[0..0] for one whose field@0x10 == key; return its field@0x48 (float), else default.
float cMenuManager::GetDialValue(int key)
{
    int i = 0;
    cMenuItem **p = &m_items[0];
    do {
        cDial *item = (cDial *)*p;
        if (item->selection == key)
            return item->m_value;
        i++;
        p++;
    } while (i < 1);
    return 0.0f;
}

// cMenuManager::GetSliderValue(int)  (OG FUN_004237a0, 49B; ORACLE-NAMED t1076, by elimination)
// Scan items[3..6] for one whose field@0x10 == key; return its field@0x54 (float), else default.
float cMenuManager::GetSliderValue(int key)
{
    int i = 3;
    cMenuItem **p = &m_items[3];
    do {
        cSlider *item = (cSlider *)*p;
        if (item->selection == key)
            return item->f54;
        i++;
        p++;
    } while (i < 7);
    return 0.0f;
}

// cMenuManager::CanCancelMenu()  (OG FUN_0041de40, 41B; [inferred])
int cMenuManager::CanCancelMenu()
{
    if (m_canCancel != 0 && m_depth >= 2 && m_stack[m_depth - 1].isRoot == 0)
        return 1;
    return 0;
}

// Get*Value family — each scans one item category (a single-slot "loop") for field@0x10 == key and returns a
// stored value field, else 0. PS2-confirmed by body-compare (category start index + returned field offset).
// FLOOR: register-role swap — the OG hoists `key` into the callee-saved esi and keeps the item ptr in volatile
// ecx; MSVC/VC6 does the opposite here (item ptr -> esi) and rotates the loop. Not source- or backend-fixable
// (base/sp5/pack/pack5/rtm all ~41-46% skeleton). Functionally equivalent; recorded REIMPLEMENTED.
int cMenuManager::GetOnOffValue(int key)   // FUN_004237e0 (PS2 GetOnOffValue @0x2a0ae0; category idx 7, +0x48)
{
    int i = 7;
    cMenuItem **p = &m_items[7];
    do {
        cOnOff *item = (cOnOff *)*p;
        if (item->selection == key) return item->m_state;      // id +0x10, value +0x48
        i++; p++;
    } while (i < 8);
    return 0;
}
int cMenuManager::GetYesNoValue(int key)   // FUN_00423810 (PS2 GetYesNoValue @0x2a0b20; category idx 1, +0x48)
{
    int i = 1;
    cMenuItem **p = &m_items[1];
    do {
        cYesNo *item = (cYesNo *)*p;
        if (item->selection == key) return item->m_value;      // id +0x10, value +0x48
        i++; p++;
    } while (i < 2);
    return 0;
}
int cMenuManager::GetNumberValue(int key)  // FUN_00423840 (PS2 GetNumberValue @0x2a0b60; category idx 8, +0x50)
{
    int i = 8;
    cMenuItem **p = &m_items[8];
    do {
        cNumberSelect *item = (cNumberSelect *)*p;
        if (item->selection == key) return item->m_value;      // id +0x10, value +0x50
        i++; p++;
    } while (i < 9);
    return 0;
}
int cMenuManager::GetStringValue(int key)  // FUN_00423870 (PS2 GetStringValue @0x2a0ba0; category idx 9, +0x9c)
{
    int i = 9;
    cMenuItem **p = &m_items[9];
    do {
        cStringSelect *item = (cStringSelect *)*p;
        if (item->selection == key) return item->m_selected;   // id +0x10, value +0x9c
        i++; p++;
    } while (i < 10);
    return 0;
}

// cMenuManager::GetMiniFigInfo(int,sCharacterInfo&)  (OG 0x004238a0, 0x38, 22 insns; PS2
// GetMiniFigInfo__12cMenuManagerFiR14sCharacterInfo 0x2a0be0 size 0x4c [LR2.MAP L16613]) -- the
// single-slot (i = 0xa, bound 0xb) form of the +0x26c item-scan family: find the items[10] slot
// (this+0x294) whose id (+0x10) matches `key` and ask the item for its character record; the value this
// returns is WHAT THE CALLEE returns (EAX survives the call), -1 when nothing matched.  PC reads the id
// at +0x10, the PS2 twin at +0xc -- the same 4-byte delta the GetNameEntryString packet attests; PC wins.
// BYTE-CRITICAL 1 -- the sentinel is LOOP-CARRIED, not a trailing `return -1;`.  Writing the found arm as
// `return item->GetMiniFigInfo(info);` lets MSVC constant-propagate `result` away and sink its 3-byte
// `or eax,0xffffffff` (0x004238a6, BEFORE the loop) into the not-found block: 39.0% skeleton / 39.0%
// register-normalized / 100% control flow, INVARIANT across pack, sp5, base, pack5, rtm and the
// sp5fe-pack diagnostic, across /O1 /O1s /O2s /O2i /Oy- /Og- /G6 /Og /Ot, and across every loop shape
// tried (do/while, for, index vs pointer, inline vs named temp, declaration order).  Sinking it also
// rotates the WHOLE allocation, because EAX then becomes free for the scan cursor: ours was
// ESI=key/EDX=i/EAX=p against the OG's EDI=key/ESI=i/EDX=p/EAX=result.  Assigning the call result to
// `result` inside the loop makes EAX loop-carried, which forces the cursor into EDX and reproduces the
// OG register roles and the OR-before-loop position exactly.
// BYTE-CRITICAL 2 -- the two epilogues (POP EDI/POP ESI/RET 8 at 0x004238c4 and 0x004238d3) are the
// loop-exhaustion exit and the tail-duplicated `break` exit; both are the same 5 bytes, so the shape
// above keeps them, and the pops only land right because the callee cleans its single argument (RET 4).
// BYTE-CRITICAL 3 -- the -1 is LOAD-BEARING: the only caller, cMenuManager::SaveMenuData at 0x00422a07,
// stores the returned int (including -1) into gpGameData[EDI*4 + 0x7f8c], so it must not be simplified.
int cMenuManager::GetMiniFigInfo(int key, sCharacterInfo &info)
{
    int result = -1;
    int i = 0xa;
    cMenuItem **p = &m_items[10];
    do {
        cMenuItem *item = *p;
        if (item->selection == key) {
            result = ((cMiniFigSelect *)item)->GetMiniFigInfo(info);
            break;
        }
        i++; p++;
    } while (i < 0xb);
    return result;
}


// cMenuManager::GetCCData(int,sBrickCreationWrapper&)  (OG 0x004238e0, 0x52; PS2 0x002A0C30 size 0xf4
// [LR2.MAP L16614]) -- the single-slot (i = 0xb, bound 0xc) form of the +0x26c item-scan family: find the
// items[11] slot (this+0x298) whose id (+0x10) matches `key`, ask the item for its brick-creation wrapper,
// and -- only if the callee handed one back -- copy all 756 bytes into `out`.  Returns the CALLEE's int on
// the found path (EAX survives the call; the found-but-null path re-joins the epilogue at 0x00423903 and
// returns it too) and 0, NOT -1, when nothing matched -- contrast the byte-DONE sibling GetMiniFigInfo,
// which returns -1.  PS2 unrolls the 93-dword copy where PC emits one rep movsd; explained, not hidden.
// BYTE-CRITICAL: the wrapper temp MUST be placed by the compiler in the DEAD ARGUMENT SLOT [esp+0xc] (the
// key is dead after the comparison) -- OG `lea eax,[esp+0xc]` + `mov [esp+0xc],0` + `mov esi,[esp+0xc]`.
// A separately-allocated local forces `sub esp,4` and moves three accesses plus the frame length.  Keep the
// temp inside the if-arm.  ONE `return r;` only: two of them tail-duplicate instead of merging.
int cMenuManager::GetCCData(int key, sBrickCreationWrapper &out)
{
    int i = 0xb;
    cMenuItem **p = &m_items[11];
    do {
        cMenuItem *item = *p;
        if (item->selection == key) {
            sBrickCreationWrapper *w = 0;
            int r = ((cCarSelect *)item)->GetCCData(w);
            if (w != 0)
                out = *w;                       // 0xbd dwords = 756 B, rep movsd
            return r;
        }
        i++; p++;
    } while (i < 0xc);
    return 0;
}


// cMenuManager::GetControllerConfigMapping(int, sLegoControllerMappings&)  (OG FUN_00423980, 0x4b; PS2
// GetControllerConfigMapping__12cMenuManagerFiR23sLegoControllerMappings 0x2a0d90) -- find the +0x2a0 item
// whose id (+0x10) matches `key`; if it is a controller-config item (type +0x148 == 0xe) fill the mapping
// out-struct via GetMapping and return 1, else 0. Returns 1 when nothing matched.
int cMenuManager::GetControllerConfigMapping(int key, sLegoControllerMappings &out)
{
    int i = 0xd;
    cMenuItem **p = &m_items[13];
    do {
        cControllerConfig *item = (cControllerConfig *)*p;
        if (item->selection == key) {
            if (item->m_f148 == 0xe) {
                item->GetMapping(out);
                return 1;
            }
            return 0;
        }
        i++; p++;
    } while (i < 0xe);
    return 1;
}

// cMenuManager::GetNameEntryString(int, unsigned short*&)  (OG FUN_00423940, 0x3e; PS2
// GetNameEntryString__12cMenuManagerFiRPUs 0x2a0d30) -- scan the items[12] slot (this+0x29c) for the item
// whose id (+0x10) matches `key`; store its GetName() string through the out-reference and return
// (string != 0), else 0.  NOTE: the declaration spells the 2nd param `unsigned short **out`; the oracle
// spells it `unsigned short *&`.  MSVC 6.0 mangles T** and T*& identically and both emit the same
// `MOV [ECX],EAX` -- leaving ** here is intentional, do NOT "fix" it to &*.
// BYTE-CRITICAL: PC computes the bool from the LOCAL string pointer (XOR/TEST/SETNZ DL fire BEFORE the
// out-store at 0x00423976); the PS2 twin RE-READS *out instead -- PC wins, so `return *out != 0` diverges.
int cMenuManager::GetNameEntryString(int key, unsigned short **out)
{
    int i = 0xc;
    cMenuItem **p = &m_items[12];
    do {
        cMenuItem *item = *p;
        if (item->selection == key) {
            unsigned short *s = ((cNameEntry *)item)->GetName();
            *out = s;
            return s != 0;
        }
        i++; p++;
    } while (i < 0xd);
    return 0;
}

// cMenuManager::StartYesNoSubMenu(const sPoint&, int, int, int, int, int)  (OG FUN_00423640, 0x59; PS2
// StartYesNoSubMenu__12cMenuManagerFRC6sPointiiiii 0x2a0880) -- unless a yes/no sub-menu is already up
// (+0x208), open the owned cYesNo (+0x20c) at `pt` (id -1, scale 0.8, flags 1,1) and latch the active
// (+0x208) and dirty (+0x1e4) flags.
void cMenuManager::StartYesNoSubMenu(const sPoint &pt, int a, int b, int c, int d, int e)
{
    if (m_yesNoActive == 0) {
        m_yesNo->Begin(-1, pt, a, b, c, d, e, 0.8f, 1, 1);
        m_yesNoActive = 1;
        m_yesNoDirty = 1;
    }
}

// cMenuManager::FindMenuMaxStringWidth(float,float)  (OG FUN_00423540, 84B; [inferred, LR2.MAP])
// Max over the 8 tabs of the (active) tab's width@0x250, tab 6 scaled by a, tab 7 by b.
// BYTE-IDENTICAL 2026-12-04 (sp5): `w > mx` (OG `fcom [mx]` + `test ah,41h`) and the `i <= 7` bound (OG `jle`).
// No PS2 body exists for this function.
float cMenuManager::FindMenuMaxStringWidth(float a, float b)
{
    float mx = 0.0f;
    int i = 0;
    do {
        cTextString *tab = m_text[i];
        if (tab->text[0] != 0) {
            float w = tab->cachedWidth;
            if (i == 6)
                w = w * a;
            else if (i == 7)
                w = w * b;
            if (w > mx)
                mx = w;
        }
        i++;
    } while (i <= 7);
    return mx;
}

// cMenuManager::SetControlsActive(int)  (OG 0x00422f50, 68B) -- NAME ATTESTED 2026-07-29: was the
// invented placeholder `SetFlag1e0_0`. The PS2 twin of cMenuManager::UpdateDynamicMenuOptions
// (0x0029fb40) calls SetControlsActive__12cMenuManagerFi at exactly this call site.
// BYTE-IDENTICAL 2026-12-04 in the PS2 0x0029ffa0 shape: ONE HighlightItem call whose index argument is the
// ternary `depth == 0 ? -1 : top item` -- that is what yields the OG's `or eax,-1` + `push eax` (two calls
// gave the 2-byte `push -1` residual). Keep the `!= 0` arm first (the OG branches `jz` to the SET arm).
void cMenuManager::SetControlsActive(int p2)
{
    if (p2 != 0)
        m_controlFlags &= ~1u;
    else
        m_controlFlags |= 1;
    HighlightItem(m_depth == 0 ? -1 : m_stack[m_depth - 1].item, 1);
}

// cMenuManager::SetWaitForKeyPress(int)  (OG FUN_00422fa0, 44B; PS2 0x002A0000, 128B)
// NAME ATTESTED t647: was the invented placeholder `SetFlag1e0_1`. The PS2 body sets/clears BIT 1 of
// member 0x1e0 from the parameter (`ori 2` / `addiu -3`) and is then followed by an INLINED copy of the
// attested SetControlsActive (PS2 0x0029FFA0) whose leading branch is `bne` where the standalone is
// `beq` -- i.e. the inverted condition, exactly our `SetControlsActive(p2 == 0)`. That inlining is also
// why the raw ratio 0x2c/0x80 = 0.344 sits under the band: subtracting the inlined 0x58 leaves 0x28 of
// its own code against our 0x2c, a ratio of 1.10. The pair is adjacent in the same order on both
// platforms (PS2 0x0029FFA0 then 0x002A0000; PC 0x00422f50 then 0x00422fa0).
// **ARM ORDER IS LOAD-BEARING — DO NOT NORMALISE TO `if (p2 == 0)` FIRST.** The OG falls through to the
// SET arm (`test eax,eax` / `jz` / `or edx,2`), so the `!= 0` arm must be written first; the `== 0`-first
// form scores 21.4/CF 75.0 against 28.6/CF 100.0 for this one (measured 24g, sp5).
// BYTE-IDENTICAL 2026-12-04 (sp5) with plain `|=` / `&=` on the member: the old `u = ...; m = u;` temp form
// produced the eax/edx role swap that was recorded here as a non-steerable floor. (pack tail-jumps instead.)
void cMenuManager::SetWaitForKeyPress(int p2)
{
    if (p2 != 0)
        m_controlFlags |= 2;
    else
        m_controlFlags &= ~2u;
    SetControlsActive(p2 == 0);
}

// cMenuManager::FixUpFonts()  (OG FUN_0041c6d0, 56B; PS2 cMenuManager::FixUpFonts() @0x00296ab0, 148B)
// Re-apply the menu fonts to each of the 14 tab-text-string widgets @+0x230: tab 6 gets the font
// manager's secondary font (+4), every other tab gets the primary font (+8). Skip empty tab slots.
void cMenuManager::FixUpFonts()
{
    cFont *fontA = gTheGameManager.m_fontMgr->m_fonts[2];   // +8 (primary)
    cFont *fontB = gTheGameManager.m_fontMgr->m_fonts[1];   // +4 (tab 6)
    int i = 0;
    do {
        cFont *font = (i == 6) ? fontB : fontA;
        cTextString *tab = m_text[i];
        if (tab != 0)
            tab->SetFont(*font);
        i++;
    } while (i < 0xe);
    if (m_preparing) {                                      // port: the next page of a menu shows it again
        m_preparing->SetFont(*fontA);
        m_preparing->SetText((const unsigned short *)u"", m_preparing->props.styleFlags, 0.0f);
        m_preparedPercent = 100;
    }
}

// cMenuManager::ModeShutDown(eMenuMode)  (OG FUN_0041c680, 74B; PS2 cMenuManager::ModeShutDown(eMenuMode)
// @0x00296a40, 108B) -- tear down the active menu mode: free the scrolling overlay @+0x268, shut down the
// secondary-manager sub-object (@*(0x554470)+0x84), run the per-mode teardown dispatch, then drop the
// mode's overlay-texture fonts on g_overlayTexMgr (@0x554488).
void cMenuManager::ModeShutDown(eMenuMode mode)
{
    cOverlay *ov = m_overlay;
    if (ov != 0) {
        ov->Free();
        m_overlay = 0;
    }
    gTheGameManager.m_secondaryMgr->m_menuBox->End();
    DestroyMenuItems(mode);
    gTheGameManager.m_overlayTextureMgr->RemoveMenuTextures(mode);
}

// cMenuManager::CreateMenuItems(eMenuMode)  (OG FUN_0041c710, 0x1b + pad; PS2 @0x00296b50, 64B) -- build
// the always-present (ubiquitous) menu items, plus the secondary-player-only items in mode 0.
void cMenuManager::CreateMenuItems(eMenuMode mode)
{
    CreateUbiquitousMenuItems();
    if (mode == eMenuModeFrontEnd)
        CreateSecondaryOnlyMenuItems();
}

// cMenuManager::DestroyMenuItems(eMenuMode)  (OG FUN_0041c730, 0x1b + pad; PS2 @0x00296b90, 52B) -- mirror
// of CreateMenuItems: destroy the secondary-only items first (mode 0), then the ubiquitous items.
void cMenuManager::DestroyMenuItems(eMenuMode mode)
{
    if (mode == eMenuModeFrontEnd)
        DestroySecondaryOnlyMenuItems();
    DestroyUbiquitousMenuItems();
}

// cMenuManager::RemoveMenu(int)  (OG 0x00420be0, 156B; PS2 0x0029bc20) -- on p2==0 run the state-conditional
// teardown for menu states {0xd,0xe,0x27,0x26}, else save menu data; then reset the 14 update slots, clear the
// 14 text lines, hide the scrolling overlay (+0x268), and teardown (slot 3) each of the 18 item widgets (+0x26c).
void cMenuManager::RemoveMenu(int p2)
{
    if (p2 != 0) {
        SaveMenuData();
    } else {
        int st = m_currentMenu;
        if (st == 0xd || st == 0xe || st == 0x27 || st == 0x26)
            gTheGameManager.m_secondaryMgr->SetSoundSettings();   // 0x00427910 (was the [inferred] view sSecMgr427910::RemoveSecondaryMenu)
    }
    if (GetPortPage() >= 0)             // port: however it is left, as the lines are already in settings.ini
        PortOptions_Use();
    int i;
    for (i = 0; i < 0xe; i++)
        HighlightItem(i, 0);
    cTextString **t = &m_text[0];
    for (i = 0xe; i != 0; i--) {
        (*t)->SetText(-1, 0, 0.0f);
        t++;
    }
    cOverlay *ov = m_overlay;
    if (ov != 0)
        ov->SetVisibility(0);
    cMenuItem **p = &m_items[0];
    for (i = 0x12; i != 0; i--) {
        if (*p != 0)
            (*p)->End();
        p++;
    }
}

// cMenuManager::FinishMenu(int)  (OG FUN_0041de70, 69B; PS2 0x298bc0) -- remove the current menu, optionally
// clear the whole stack, reset the tab phase(+0x1a8=1,+0x1ac=0)/current-menu-type(+0x1a0=-1), then release any
// pause lock. On PS2 the stack-clear is inlined as a pop-loop; the PC build outlines it into ClearMenuStack.
// (Was mislabelled [inferred] "Reset" -- confirmed FinishMenu via the CleanupPossiblePauseLock tail-call.)
void cMenuManager::FinishMenu(int p2)
{
    RemoveMenu(1);
    if (p2 != 0)
        ClearMenuStack();
    m_fadePhase = 1;
    m_fadeTime = 0;
    m_nextMenu = -1;
    g_pauseMode.CleanupPossiblePauseLock();
}

// ===========================================================================
// cMenuManager::SelectMenuItem()  (OG FUN_00420d30, 0x16f5=5877B; PS2 SelectMenuItem @0x0029be40, 13348B).
// The front-end menu-action state machine. Given the current menu page (outer switch on the tab type stored
// @this + depth*0x14 + 0x44, values 0x00..0x30 -> a DIRECT jmp[eax*4] table) and the highlighted item value
// (inner switch @this + depth*0x14 + 0x50, values 0..5), dispatch the menu transition: PushMenu / PopMenu /
// RestartMenu / Reset, the story/adventure hooks, network host/join start-stop, save-game, player-name entry,
// and the car-colour (CC) picker. Body-confirmed vs PS2 SelectMenuItem (identical nested switch, PushMenu /
// PlayMenuSound / gMenuData writes). depth = this+0x198.
//
// Callees into other subsystems are thiscall-on-a-global-singleton on the OG (Ghidra hides the ecx load);
// modeled here as `gX->M(args)` view calls -- the loaded-global address + call target are masked in the
// instruction skeleton, so the exact singleton/name is immaterial for the byte-match. Names below are
// [inferred] from role + the PS2 SelectMenuItem callee inventory; home/convention reconciliation is a
// phase-0 task. Transcribed near-verbatim from the OG (goto tails preserved) to reproduce the code folding.
//
// gMenuRunData (*(char**)0x53e3c0) and gGameData (*(char**)0x53e3bc) are POINTERS (indirect); confirmed by
// disasm `mov reg,[0x53e3c0]; mov ...,[reg+disp]`. gGM5544b0/gGM554474 likewise hold object pointers.

// These three macros used to dereference RAW VAs, which in the standalone build read unmapped memory
// instead of a global -- a latent crash, invisible to the unresolved-symbol count. All three addresses now
// have canonical symbols, so they are re-based onto them; each macro keeps its existing `char **` view, so
// no use site below changes. Declared locally by name+type rather than pulling three owner headers into
// this 31-golden TU: the mangling is identical (?gpGameData@@3PAUsGameData@@A,
// ?g_raceMgr@@3PAUcRaceManager@@A, ?g_menuStateObj@@3PADA) so this costs NO extra symbol, and all three are
// already referenced by other TUs. Same technique as the vt_* externs earlier in this file. (2026-07-30)
struct sGameData;
struct cRaceManager;
// g_raceMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
// g_menuStateObj: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
#define GDp     (*(char **)&gpGameData)                   // gGameData object pointer
#define GM554474 ((char *)gTheGameManager.m_raceMgr)                   // cRaceManager singleton pointer

// CALLEE ATTRIBUTION (2026-07-19, FINAL -- by PS2 BODY-CORRELATION, the correct method). Names/homes come from
// the PS2 function whose BODY matches each PC callee (NOT caller-case-position, which mismapped several; and NOT
// runtime semantics -- a ported fn keeps its source name/home even where the PC BODY diverges). Confirmed:
//   0x4293f0 = cSecondaryManager::SetMemoryCardSlot  -- PC body BYTE-IDENTICAL to PS2 0x2a5b90 (store this+0x240).
//              (PC retains the name though it has no physical card; the slot index lives at +0x240 either way.)
//   0x429370 = cSecondaryManager::SaveGame  -- PC body = PS2 0x2a57c0 PREFIX (+0x58=4,+0x5c=1, cond SaveStoryData
//              via 0x411740, clear 0x277c buffer); PC OMITS the trailing PS2 memory-card message-box UI.
//   0x4293b0 = cSecondaryManager::LoadGame  -- PC body = PS2 0x2a5ac0 PREFIX (+0x58=3, clear buffer); UI dropped.
//   0x406d60 = cDemoManager::Sleep  -- PC body BYTE-IDENTICAL to PS2 0x351250 (+0x60=const; if+0x64 Free()+null; +0x58=0).
//   0x416fe0 = cLeagueTracks::SetControlsActive -- PC body BYTE-IDENTICAL to PS2 0x335540 (this+0x48=n; if n {..}).
//   0x4114f0/0x411e90/0x411670 = cStoryManager AwardCarBonus/SetTargetJumpPoint/StartAdventure (body-consistent).
// STILL [inferred] (no confirmed PS2 body-twin located yet): the 0x493xxx race-lobby cluster (0x4939c0/0x493930/
// 0x4943b0/0x4938b0/0x4937f0) -- League Tracks/cNetworkControl lobby helpers, exact names TODO.
// Addresses written "og 0x......" (NOT "// FUN_") so the dup-checker does not read them as Menu.cpp def-marks.
// Singleton calls use LOCAL NON-SPINE VIEWS via a global pointer (the `mov ecx,[global]; call` skeleton is
// address-masked) -- the convention StoryControl.h uses for cross-TU singletons; spine_audit stays green. Only
// the VALUE type sPlayerName uses its spine home (PlayerName.h).
#include "Secondaries.h"   // cSecondaryManager spine (SaveGame/LoadGame/SetMemoryCardSlot are
                          // attested + already DONE in src/secondaries/Secondaries.cpp)
// Was a cTextString view of the same cTextString::SetText id-overload; its `int` return was discarded at both
// call sites, so the real void-returning method is an exact fit.// og 0x004b3b10 (cTextString::SetText(int,int,float); Ghidra-named)
// [inferred] 0x493xxx race-lobby cluster -- body-twin not yet located:
#include "NetworkControl.h"   // cNetworkControl -- the 0x493xxx cluster this TU used to model as an
                              // all-[inferred] `cNetworkControl` view. status.json ps2_name attests every address:
                              // 0x004937f0 StartServer, 0x004938b0 StopServer, 0x00493930 StopClient,
                              // 0x004939c0 ConnectToServer(int), 0x004943b0 ServerStartingPreRace.

// cMenuManager::SetTabClipWindow(const sPoint&, const sPoint&)  (OG 0x00423710; PS2 0x002a09e0, 0x5c bytes, ends 0x0042376c
// then FOUR `90`) -- push one clip rectangle into every widget the menu draws through.
//
// BOTH CALLEES ARE ALREADY BYTE-MATCHED IN src/overlay/Overlay.cpp AND BOTH ARE LITERALLY NAMED
// SetClipWindow: cTextString::SetClipWindow (0x004b3ee0) for the five text lines at +0x254, and
// cOverlay::SetClipWindow (0x004b3090) for the scrolling overlay at +0x268.
//
// THE FIVE TEXT LINES ARE A COUNTED do/while OVER A WALKING POINTER (`lea esi,[ecx+0x254]`, `mov ebp,5`,
// `add esi,4` / `dec ebp` / `jnz`) -- MSVC builds that from the plain loop. `this` is spilled to the
// `push ecx` slot before the loop because esi is the cursor, and reloaded from it afterwards.
//
// THE THIRD TARGET IS DOUBLE-GUARDED: the @+0x2b0 widget must be non-null AND its own +0xc must be
// non-zero before slot 5 (+0x14) is dispatched. Both guards jump to the SAME epilogue, so the arms fall
// through in source order.
void cMenuManager::SetTabClipWindow(const sPoint &mn, const sPoint &mx)
{
    for (int i = 0; i < 5; i++)
        m_text[i + 9]->SetClipWindow(mn, mx);

    m_overlay->SetClipWindow(mn, mx);

    cMenuItem *w = m_items[17];
    if (w != 0 && w->enabled != 0)
        w->SetClipWindow(mn, mx);
}


int cMenuManager::SelectMenuItem()
{
    if (m_depth == 0)
        return 0;

    int item = m_stack[m_depth - 1].item;
    int ret = 1;
    cSecondaryControls *controls = gTheGameManager.m_secondaryMgr->m_controls;

    switch (m_stack[m_depth - 1].type) {
    case 0:
        switch (item) {
        case 0:
            break;
        case 1:
            break;
        case 2:
            break;
        case 3:
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 1:
        switch (item) {
        case 0:
            if (controls->AreControllersPresent(1)) {
                PushMenu(2, -1, 0);
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 1:
            if (controls->AreControllersPresent(3)) {
                PushMenu(3, -1, 0);         // port: retail goes to 0x13 at once, so nobody gets to the network
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 2:
            PushMenu(0x18, -1, 0);
            break;
        case 3:
            PushMenu(5, -1, 0);
            break;
        case 4:
            PushMenu(6, -1, 0);
            break;
        case 5:
            m_unk214 = 0;
            StartYesNoSubMenu(sPoint(0.5f, 0.5f), 0, -1, -1, 0x348, 0x1b);
            break;
        default:
            ret = 0;
            break;
        }
        gTheGameManager.m_demoMgr->Sleep();
        break;
    case 2:
        switch (item) {
        case 0:
            gpRaceData->m_storyActive = 1;
            PushMenu(0x19, -1, 0);
            break;
        case 1:
            gpRaceData->m_gameMode = 0;
            PushMenu(0x1b, -1, 0);
            break;
        case 2:
            gpRaceData->m_gameMode = -1;
            PushMenu(0x1b, -1, 0);
            break;
        case 3:
            gpRaceData->m_gameMode = 5;
            PushMenu(0x1b, -1, 0);
            break;
        case 4:
            gpRaceData->m_gameMode = 4;
            PushMenu(0x1b, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 3:
        switch (item) {
        case 0:
            PushMenu(0x13, -1, 0);
            break;
        case 1:             // port: "Internet"
            if (!gTheGameManager.m_networkControl->ReadServer()) {
                ShowNetworkNotice(NETWORK_NOTICE_NO_SERVER);
                ret = 0;
                PlayMenuSound(2);
                break;
            }
            [[fallthrough]];
        case 2:
            // A code for friends is only on the command line, and there it is for a game in the local network as well.
            gpNetworkManager->SetGames(item == 1 ? NET_GAMES_PUBLIC : CmdLine_HasArg("/server") || CmdLine_HasArg("/codefile") ? NET_GAMES_BY_CODE : NET_GAMES_LOCAL);
            PushMenu(0x14, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 4:
        switch (item) {
        case 0:
            FinishMenu(0);
            m_pendingAction = 2;
            break;
        case 1:
            PushMenu(0x1b, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 5:
        switch (item) {
        case 0:
            PushMenu(8, -1, 0);
            break;
        case 1:
            PushMenu(9, -1, 0);
            break;
        case 2:
            PushMenu(0xa, -1, 0);
            break;
        case 3:
            PushMenu(0xb, -1, 0);
            break;
        case 4:
            PushMenu(0xc, -1, 0);
            break;
        case FIRST_MORE_ITEM:           // port
            PushMenu(MENU_PORT, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 6:
        switch (item) {
        case 0:
            m_saveLoadState = 1;
            PushMenu(0x2a, -1, 0);
            break;
        case 1:
            m_saveLoadState = 3;
            PushMenu(0x2a, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 7:
        switch (item) {
        case 0:
        case 1:
            gTheGameManager.m_secondaryMgr->SetMemoryCardSlot(item + 1);
            PushMenu(0x2a, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 8:
        switch (item) {
        case 0:
            PushMenu(0xd, -1, 0);
            break;
        case 1:
            PushMenu(0xe, -1, 0);
            break;
        case 2:
            PushMenu(0xf, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 9:
        switch (item) {
        case 0:
        case 1:
            if (controls->AreControllersPresent(item + 1)) {
                m_nextActivePlayers = item + 1;
                PushMenu(0x11, -1, 0);
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0xa:
        switch (item) {
        case 0:
        case 1:
        case 2:
        case 3:
            ret = 0;
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0xb:
        switch (item) {
        case 0:
            if (GetRootMenuType() == 0xb)
                FinishMenuMode(1);
            else
                PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0xc:
        switch (item) {
        case 0:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0xd:
        switch (item) {
        case 0:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0xe:
        switch (item) {
        case 0:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0xf:
        switch (item) {
        case 0:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x10:
        switch (item) {
        case 0:
            PushMenu(0x11, -1, 0);
            break;
        case 1:
            PushMenu(0x12, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x11:
        switch (item) {
        case 0:
            if (GetControllerConfigMapping(0, gpGameData->m_mappings[!(m_activePlayers & 1)]))
                PopMenu(1, 1);
            else
                ret = 0;
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x12:
        switch (item) {
        case 0:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x13:
        switch (item) {
        case 3:
            gpRaceData->m_storyActive = 1;
            PushMenu(0x19, -1, 0);
            break;
        case 0:
            gpRaceData->m_gameMode = 0;
            PushMenu(0x1b, -1, 0);
            break;
        case 1:
            if (controls->AreControllersPresent(1)) {
                gpRaceData->m_gameMode = 2;
                m_nextActivePlayers = 1;
                PushMenu(0x1f, -1, 0);
                gpRaceData->m_numLeagueRaces = 0;
                gpRaceData->m_leagueRace = 0;
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 4:
            gpRaceData->m_gameMode = 4;
            PushMenu(0x1b, -1, 0);
            break;
        case 2:
            gpRaceData->m_gameMode = 3;
            PushMenu(0x1b, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x14:
        switch (item) {
        case 0: {
            PushMenu(0x15, -1, 0);
            cNetworkControl *network = gTheGameManager.m_networkControl;
            network->m_netMode = 1;
            network->m_serverState = 0;
            break;
        }
        case 1: {
            PushMenu(0x1f, -1, 0);
            cNetworkControl *network = gTheGameManager.m_networkControl;
            network->m_netMode = 2;
            network->m_clientState = 0;
            break;
        }
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x15:
        switch (item) {
        case 0:
            gpRaceData->m_gameMode = 0;
            PushMenu(0x1b, -1, 0);
            break;
        case 1:
            gpRaceData->m_gameMode = 2;
            m_nextActivePlayers = 1;
            PushMenu(0x1f, -1, 0);
            gpRaceData->m_numLeagueRaces = 0;       // port: as in 0x13; retail keeps the races of the last league
            gpRaceData->m_leagueRace = 0;
            break;
        case 2:
            gpRaceData->m_gameMode = 3;
            PushMenu(0x1b, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x16:
        switch (item) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
            if (gTheGameManager.m_networkControl->ConnectToServer(item))
                PushMenu(0x17, -1, 0);
            break;
        case FIRST_MORE_ITEM:       // port
            gTheGameManager.m_networkControl->RefreshServerList();
            break;
        case 5:
            LeaveNetworkPage();
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case MENU_PORT:
        if (item == 5)
            PopMenu(1, 1);
        else
            PushMenu(MENU_PORT_PAGES + item, -1, 0);
        break;
    case MENU_PORT_PAGES + PORT_PAGE_PICTURE:
    case MENU_PORT_PAGES + PORT_PAGE_SCREEN:
    case MENU_PORT_PAGES + PORT_PAGE_GAME:
        if (item == 5)
            PopMenu(1, 1);
        else
            ChangePortOption(1);
        break;
    case MENU_GARAGE:
        switch (item) {
        case 0:
            PushMenu(0x20, -1, 0);
            break;
        case 1:
            PushMenu(0x21, -1, 0);
            break;
        case 2:
            FinishMenu(0);
            m_pendingAction = 2;
            break;
        case 3:
            PushMenu(0x1b, -1, 0);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case MENU_RACE_OPTIONS:
        if (item == 5)
            PopMenu(1, 1);
        else if (item >= 0 && item < RACE_OPTIONS)
            ChangeRaceOption(1);
        else
            ret = 0;
        break;
    case 0x18:
        switch (item) {
        case 0:
        case 1:
            if (controls->AreControllersPresent(item + 1)) {
                m_nextActivePlayers = item + 1;
                PushMenu(4, -1, 0);
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x17:
        if (gTheGameManager.m_networkControl->ChatIsOpen())
            break;
        switch (item) {
        case 0:
            gTheGameManager.m_networkControl->ServerStartingPreRace();
            break;
        case 1: {
            int ready = !gpNetworkManager->IsServerReady();
            gpNetworkManager->ServerIsReady(ready);
            ShowGameLock(ready);
            break;
        }
        case 2:
            gTheGameManager.m_networkControl->m_unk2a84 = 1;
            SetControlsActive(0);
            break;
        case 3:
            PushMenu(MENU_RACE_OPTIONS, -1, 0);
            break;
        case 4:                     // port
        case FIRST_MORE_ITEM:
            if (!gTheGameManager.m_networkControl->CanChangeChoices()) {
                ret = 0;
                PlayMenuSound(2);
            } else if (item == 4) {
                ChooseTrackInLobby();
            } else {
                PushMenu(MENU_GARAGE, -1, 0);
            }
            break;
        case 5:
            LeaveNetworkPage();
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x19:
        switch (item) {
        case 0:
            gTheGameManager.m_storyMgr->StartAdventureWrapper0411670();
            PushMenu(0x1f, -1, 0);
            break;
        case 1:
            m_unk214 = 1;
            StartYesNoSubMenu(sPoint(0.5f, 0.55f), 0, -1, -1, 0x1b, -1);
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x1a:
        switch (item) {
        case 0:
            if (controls->AreControllersPresent(3)) {
                m_unk214 = 2;
                StartYesNoSubMenu(sPoint(0.5f, 0.5f), 1, -1, -1, 0x1b, -1);
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 1:
            if (gpRaceData->m_numLeagueRaces < 10) {
                gpRaceData->m_leagueRace = gpRaceData->m_numLeagueRaces;
                PushMenu(0x1b, 0, 0);
            }
            break;
        case 2:
            if (gpRaceData->m_numLeagueRaces > 0) {
                cLeagueTracks *tracks = (cLeagueTracks *)m_items[17];
                if (m_controlFlags & 1) {
                    int race = tracks->selected;
                    for (gpRaceData->m_numLeagueRaces--; race < gpRaceData->m_numLeagueRaces; race++) {
                        gpRaceData->m_leagueKind[race] = gpRaceData->m_leagueKind[race + 1];
                        gpRaceData->m_leagueTrack[race] = gpRaceData->m_leagueTrack[race + 1];
                        gpRaceData->m_leagueLaps[race] = gpRaceData->m_leagueLaps[race + 1];
                    }
                    int value;
                    m_items[17]->Update(value, sEdgeControlData());
                } else {
                    tracks->SetControlsActive(1);
                    SetControlsActive(0);
                }
            }
            if (gpRaceData->m_numLeagueRaces == 0) {
                m_stack[m_depth - 1].item = 1;
                HighlightItem(2, 0);
                HighlightItem(1, 1);
                m_optionDisabled[0] = 1;
                m_text[0]->SetColour(GreyedOutColour);
                m_optionDisabled[2] = 1;
                m_text[2]->SetColour(GreyedOutColour);
                m_optionDisabled[3] = 1;
                m_text[3]->SetColour(GreyedOutColour);
            } else {
                m_optionDisabled[1] = 0;
                m_text[1]->SetColour(cBGRA(0xffffffff));
                m_optionDisabled[4] = 0;
                m_text[4]->SetColour(cBGRA(0xffffffff));
            }
            break;
        case 3:
            if (gpRaceData->m_numLeagueRaces > 0) {
                cLeagueTracks *tracks = (cLeagueTracks *)m_items[17];
                if (m_controlFlags & 1) {
                    gpRaceData->m_leagueRace = tracks->selected;
                    PushMenu(0x1b, 0, 0);
                } else {
                    tracks->SetControlsActive(1);
                    SetControlsActive(0);
                }
                break;
            }
            // no race chosen yet: draw one
            [[fallthrough]];
        case 4:
            if (gpRaceData->m_numLeagueRaces < 10) {
                int choice[2] = { 0, 0 };             // [0] index into worlds, [1] track of that world
                int worlds[5] = { 0, 0, 0, 0, 0 };
                for (int i = 0; i < 2; i++) {
                    int num;
                    if (i == 0) {
                        int unlocked = 0;
                        for (int world = 0; world < 5; world++) {
                            if (gpGameData->m_runtimeTrackLock.IsWorldUnlocked(world) || cGameManager::IsAllUnlocked())
                                worlds[unlocked++] = world;
                        }
                        num = unlocked;
                    } else if (choice[0] == 0) {
                        num = 4;
                    } else {
                        num = 5;
                    }
                    cRandqUINT32 &rand = cRandomWrapper::GetRandomWrapper()->b1;
                    rand.m_state = rand.m_state * rand.m_mult + rand.m_inc;
                    choice[i] = (int)rand.m_state;
                    choice[i] >>= 8;
                    choice[i] &= 0xffffff;
                    choice[i] *= num;
                    choice[i] >>= 24;
                }
                gpRaceData->m_leagueKind[gpRaceData->m_numLeagueRaces] = worlds[choice[0]];
                gpRaceData->m_leagueTrack[gpRaceData->m_numLeagueRaces] = choice[1] + 1;
                gpRaceData->m_leagueLaps[gpRaceData->m_numLeagueRaces] =
                    DefaultNumberOfLapsPerTrack[gpRaceData->m_leagueKind[gpRaceData->m_numLeagueRaces]]
                                               [gpRaceData->m_leagueTrack[gpRaceData->m_numLeagueRaces] - 1];
                gpRaceData->m_numLeagueRaces++;
                int value;
                m_items[17]->Update(value, sEdgeControlData());
            }
            if (gpRaceData->m_numLeagueRaces >= 10) {
                m_stack[m_depth - 1].item = 0;
                HighlightItem(4, 0);
                HighlightItem(0, 1);
                m_optionDisabled[4] = 1;
                m_text[4]->SetColour(GreyedOutColour);
                m_optionDisabled[1] = 1;
                m_text[1]->SetColour(GreyedOutColour);
            } else {
                m_optionDisabled[0] = 0;
                m_text[0]->SetColour(cBGRA(0xffffffff));
                m_optionDisabled[2] = 0;
                m_text[2]->SetColour(cBGRA(0xffffffff));
                m_optionDisabled[3] = 0;
                m_text[3]->SetColour(cBGRA(0xffffffff));
            }
            break;
        case 5:
            if (gpRaceData->m_mode == 2)
                RestartMenu(0, 0x15);
            else
                RestartMenu(0, 0x13);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x1b:
        switch (item) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4: {
            int world;
            switch (item) {
            case 1:
                world = 2;
                break;
            case 2:
                world = 3;
                break;
            case 3:
                world = 1;
                break;
            case 4:
                world = 4;
                break;
            default:
                world = 0;
                break;
            }
            if (gpRaceData->m_gameMode == 2 && GetParentMenuType() != MENU_GARAGE)
                gpRaceData->m_leagueKind[gpRaceData->m_leagueRace] = world;
            else
                gpRaceData->m_world = world;
            gpGameData->m_lastWorld = world;
            if (GetParentMenuType() == MENU_GARAGE) {       // port
                FinishMenu(0);
                m_depth--;                                      // behind the builder is the page before this one
                m_pendingAction = 3;
            } else if (IsInLobby() && gpRaceData->m_gameMode == 3) {
                FinishTrackInLobby();
            } else if (gpRaceData->m_gameMode == 3) {
                if (controls->AreControllersPresent(1)) {
                    m_nextActivePlayers = 1;
                    PushMenu(0x1f, -1, 0);
                } else {
                    ret = 0;
                    PlayMenuSound(2);
                }
            } else if (gpRaceData->m_gameMode == 4) {
                PushMenu(0x1e, -1, 0);
            } else if (GetParentMenuType() == 4) {
                FinishMenu(0);
                m_pendingAction = 3;
            } else {
                PushMenu(0x1c, -1, 0);
            }
            break;
        }
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x1c:
        switch (item) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4: {
            if (gpRaceData->m_gameMode == -1)
                break;
            int track = item + 1;
            int world;
            if (gpRaceData->m_gameMode == 2) {
                world = gpRaceData->m_leagueKind[gpRaceData->m_leagueRace];
                gpRaceData->m_leagueTrack[gpRaceData->m_leagueRace] = track;
            } else {
                world = gpRaceData->m_world;
                gpRaceData->m_track = track;
            }
            gpGameData->m_lastTrack[world] = track;
            if (gpRaceData->m_gameMode == 5)
                PushMenu(0x1f, -1, 0);
            else
                PushMenu(0x1d, -1, 0);
            break;
        }
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x1d:
        switch (item) {
        case 0:
            if (gpRaceData->m_gameMode == 2) {
                SaveMenuData();
                gpRaceData->m_leagueRace++;
                if (gpRaceData->m_leagueRace > gpRaceData->m_numLeagueRaces)
                    gpRaceData->m_numLeagueRaces = gpRaceData->m_leagueRace;
                RestartMenu(0, 0x1a);
            } else if (IsInLobby()) {       // port
                FinishTrackInLobby();
            } else if (controls->AreControllersPresent(1)) {
                m_nextActivePlayers = 1;
                PushMenu(0x1f, -1, 0);
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x1e:
        switch (item) {
        case 0:
        case 1:
            gpRaceData->m_track = item + 1;
            if (controls->AreControllersPresent(1)) {
                m_nextActivePlayers = 1;
                PushMenu(0x1f, -1, 0);
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 5:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x1f:
        switch (item) {
        case 0: {
            unsigned short *name;
            ret = 0;
            if (GetNameEntryString(0, &name)) {
                gpGameData->SetPlayerName(sPlayerName(name), !(m_activePlayers & 1));
                if (gpRaceData->m_storyActive) {
                    FinishMenu(0);
                    m_pendingAction = 2;
                } else {
                    PushMenu(0x20, -1, 0);
                }
            }
            break;
        }
        default:
            ret = 0;
            break;
        }
        break;
    case 0x20:
        switch (item) {
        case 0:
            if (IsInLobby()) {      // port
                PopMenu(1, 1);
                gTheGameManager.m_networkControl->ShareMyself();
                NetworkGarage_Save();
            } else if (gpRaceData->m_gameMode == 4 && gpRaceData->m_world == 0) {
                gpRaceData->m_players[!(m_activePlayers & 1)].m_carData =
                    *gTheGameManager.m_secondaryMgr->m_carCreationData[45];
                PushMenu(0x22, -1, 0);
            } else {
                PushMenu(0x21, -1, 0);
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x21:
        switch (item) {
        case 0:
            if (IsInLobby()) {      // port
                PopMenu(1, 1);
                gTheGameManager.m_networkControl->ShareMyself();
                NetworkGarage_Save();
            } else if (gpRaceData->m_gameMode == 2) {
                if (gpRaceData->m_mode == 1 && m_activePlayers == 1) {
                    if (controls->AreControllersPresent(2)) {
                        m_nextActivePlayers = 2;
                        PushMenu(0x1f, -1, 0);
                    } else {
                        ret = 0;
                        PlayMenuSound(2);
                    }
                } else {
                    m_nextActivePlayers = m_activePlayers | 1;
                    PushMenu(0x1a, -1, 0);
                }
            } else {
                PushMenu(0x22, -1, 0);
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x22:
        switch (item) {
        case 0:
            if (GetYesNoValue(0)) {
                int start = 1;
                if (gpRaceData->m_mode == 1 && m_activePlayers == 1) {
                    start = 0;
                    if (controls->AreControllersPresent(2)) {
                        m_nextActivePlayers = 2;
                        PushMenu(0x1f, -1, 0);
                    } else {
                        ret = 0;
                        PlayMenuSound(2);
                    }
                }
                if (gpRaceData->m_mode == 2) {
                    start = 0;
                    if (gTheGameManager.m_networkControl->m_netMode == 1) {
                        if (gTheGameManager.m_networkControl->StartServer())
                            PushMenu(0x17, -1, 0);
                    } else {
                        PushMenu(0x16, -1, 0);
                    }
                }
                if (start) {
                    if (controls->AreControllersPresent(m_activePlayers | 1)) {
                        m_activePlayers |= 1;
                        FinishMenu(1);
                        m_pendingAction = 1;
                    } else {
                        ret = 0;
                        PlayMenuSound(2);
                    }
                }
            } else {
                if (gpRaceData->m_gameMode == 2 ||
                    (gpRaceData->m_mode == 2 && gTheGameManager.m_networkControl->m_netMode == 2))
                    RestartMenu(0, 0x1f);
                else
                    RestartMenu(0, 0x1b);
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x23:
        switch (item) {
        case 0:
            if (controls->AreControllersPresent(m_activePlayers)) {
                PopMenu(1, 1);
                m_pendingAction = 7;
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 1:
            PushMenu(0x25, -1, 0);
            break;
        case 2:
            PushMenu(0x26, -1, 0);
            break;
        case 3:
            PushMenu(0x27, -1, 0);
            break;
        case 4:
            if (gpRaceData->m_storyActive)
                m_saveLoadState = 4;
            else
                m_saveLoadState = 3;
            PushMenu(0x2a, -1, 0);
            break;
        case 5:
            PushMenu(0x28, -1, 0);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x24:
        switch (item) {
        case 0:
            if (controls->AreControllersPresent(m_activePlayers)) {
                PopMenu(1, 1);
                m_pendingAction = 7;
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 1:
            PushMenu(0x26, -1, 0);
            break;
        case 2:
            PushMenu(0x27, -1, 0);
            break;
        case 3:
            if (gpRaceData->m_storyActive)
                m_saveLoadState = 4;
            else
                m_saveLoadState = 3;
            PushMenu(0x2a, -1, 0);
            break;
        case 5:
            PushMenu(0x28, -1, 0);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x25:
        switch (item) {
        case 0:
            if (GetYesNoValue(0)) {
                if (controls->AreControllersPresent(m_activePlayers)) {
                    FinishMenu(1);
                    m_pendingAction = 8;
                } else {
                    ret = 0;
                    PlayMenuSound(2);
                }
            } else {
                PopMenu(1, 1);
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x26:
        switch (item) {
        case 0:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x27:
        switch (item) {
        case 0:
            PopMenu(1, 1);
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x28:
        switch (item) {
        case 0:
            if (GetYesNoValue(0)) {
                FinishMenu(1);
                m_pendingAction = 0xd;
            } else {
                PopMenu(1, 1);
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x2a:
        switch (item) {
        case 0:
            if (GetYesNoValue(0)) {
                if (m_saveLoadState == 1 || m_saveLoadState == 2)
                    gTheGameManager.m_secondaryMgr->LoadGame();
                else
                    gTheGameManager.m_secondaryMgr->SaveGame();
            } else {
                PopMenu(1, 1);
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x2b:
        switch (item) {
        case 0:
            if (GetYesNoValue(0)) {
                m_saveLoadState = 1;
                gTheGameManager.m_secondaryMgr->LoadGame();
            } else {
                FinishMenuMode(1);
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x2c:
        ret = 0;
        break;
    case 0x29:
        switch (item) {
        case 1:
            if (controls->AreControllersPresent(m_activePlayers)) {
                PopMenu(1, 1);
                m_pendingAction = 8;
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 0:
            if (controls->AreControllersPresent(m_activePlayers)) {
                PopMenu(1, 1);
                m_pendingAction = 9;
            } else {
                ret = 0;
                PlayMenuSound(2);
            }
            break;
        case 2:
            PopMenu(1, 1);
            m_pendingAction = 0xc;
            break;
        case 3:
            PopMenu(1, 1);
            m_pendingAction = 0xa;
            break;
        case 5:
            if (gpRaceData->m_storyActive) {
                PushMenu(0x28, -1, 0);
            } else {
                FinishMenu(1);
                m_pendingAction = 0xd;
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x2d:
        switch (item) {
        case 0:
            PopMenu(1, 1);
            m_pendingAction = 7;
            break;
        case 1:
            m_saveLoadState = 4;
            PushMenu(0x2a, -1, 0);
            break;
        case 2:
            PopMenu(1, 1);
            m_pendingAction = 0xa;
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x2e:
        switch (item) {
        case 0:
            if (GetYesNoValue(0)) {
                m_saveLoadState = 4;
                gTheGameManager.m_secondaryMgr->SaveGame();
            } else {
                FinishMenu(1);
                m_pendingAction = 4;
            }
            break;
        default:
            ret = 0;
            break;
        }
        break;
    case 0x2f:
        switch (item) {
        case 0:
        case 1:
        case 2:
        case 3: {
            int jumpPoint;
            switch (item) {
            case 1:
                jumpPoint = 0xb;
                break;
            case 2:
                jumpPoint = 9;
                break;
            case 3:
                jumpPoint = 0xc;
                break;
            default:
                jumpPoint = 0xa;
                break;
            }
            gTheGameManager.m_storyMgr->SetTargetJumpPoint(jumpPoint);
            FinishMenu(1);
            m_pendingAction = 4;
            break;
        }
        default:
            ret = 0;
            break;
        }
        break;
    case 0x30:
        switch (item) {
        case 0:
        case 1:
        case 2:
            gTheGameManager.m_storyMgr->AwardCarBonus(item);
            if (gpRaceData->m_racers[0])
                gpRaceData->m_racers[0]->PlaySound(cLegoRacer::RacerSoundCarBonus);
            ret = 0;
            FinishMenu(1);
            m_pendingAction = 0xb;
            break;
        default:
            ret = 0;
            break;
        }
        break;
    }
    return ret;
}

// cMenuManager::HighlightItem(int, int)  (OG 0x004235a0, 0x91 bytes; PS2 0x002a0750) — recolour menu item
// `index` (cTextString* array @+0x230) and set or clear its highlight bit 0x40 @item+0x228. Unselected
// items go opaque white; selected items take NiceRedColour when the red-theme flag @+0x218 bit 0 is set,
// NiceBlueColour otherwise, and additionally get the highlight bit when the menu has more than one option
// (@+0x22c) and the no-highlight flag @+0x1e0 bit 0 is clear. Body-confirmed vs PS2 0x2a0750 (flag word
// PS2 +0x224 / PC +0x228 — the same shift as cLeagueTracks::HighlightString, whose shape this mirrors).
// BYTE-IDENTICAL 2026-12-04 (base) in the PS2 shape: a `highlight` flag set inside the selected arm and ONE
// set/clear at the end; selected arm FIRST (OG `jz` to the white path); and the colour test spelled with the
// complement `(~flags & 1) == 0` -- the OG executes a literal `not ecx` before `test cl,1`, and only that
// spelling reproduces it (`& 1` if/else and both ternaries: 71-74%).
void cMenuManager::HighlightItem(int index, int selected)
{
    cTextString *item = m_text[index];
    int highlight = 0;
    cBGRA colour;
    if (selected != 0) {
        if ((~m_activePlayers & 1) == 0)
            colour = NiceRedColour;
        else
            colour = NiceBlueColour;
        item->SetColour(colour);
        if (m_numMenuOptions > 1 && (m_controlFlags & 1) == 0)
            highlight = 1;
    } else {
        colour = cBGRA(0xffffffffu);   // opaque white
        item->SetColour(colour);
    }
    if (highlight)
        item->props.styleFlags |= 0x40;
    else
        item->props.styleFlags &= ~0x40;
}// cMenuManager::SetMenuClipWindow(const sPoint&, const sPoint&)  (OG 0x004236a0, 109B; PS2 0x002a0900) --
// clip the whole menu to [mn,mx]: apply cTextString::SetClipWindow to the first 8 tab-text widgets (@+0x230),
// then to every eligible item widget (@+0x26c array, 18 slots) via its virtual slot 5. An item is eligible
// when it exists, its +0xc field is set, and its +0x24/+0x1c/+0x20 fields are all clear.
void cMenuManager::SetMenuClipWindow(const sPoint &mn, const sPoint &mx)
{
    for (int i = 0; i < 8; i++)
        m_text[i]->SetClipWindow(mn, mx);
    for (int i = 0; i < m_moreLines; i++)
        m_text[FIRST_MORE_ITEM + i]->SetClipWindow(mn, mx);

    for (int i = 0; i < 0x12; i++) {
        cMenuItem *it = m_items[i];
        if (it != 0 &&
            it->enabled != 0 &&
            it->f24 == 0 &&
            it->f1c == 0 &&
            it->f20 == 0)
            it->SetClipWindow(mn, mx);
    }
}

#include "MouseControl.h"
#include "SecondaryControls.h"
#include "MessageBox.h"

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt5_530284 = 0.5f;   // 0x00530284

// Port. The word is the same in all languages of the game.
void cMenuManager::ShowPreparing()
{
    cFont *const font = gTheGameManager.m_fontMgr ? gTheGameManager.m_fontMgr->m_fonts[2] : 0;
    if (!m_preparing || !font)
        return;
    const bool hasRoom = m_moreLines < MOST_LINES - LINES_OF_RETAIL;        // the frame of a full page lies there
    const int percent = m_depth > 0 && hasRoom ? (int)(gpRenderer->GetPreparedPart() * 100.0f) : 100;
    if (percent == m_preparedPercent)
        return;
    m_preparedPercent = percent;
    std::u16string text = u"Shader ";
    for (const char digit : std::to_string(percent))
        text += (char16_t)digit;
    text += u"/100";            // the fonts have no percent sign
    m_preparing->SetFont(*font);
    m_preparing->SetText((const unsigned short *)(percent < 100 ? text.c_str() : u""), m_preparing->props.styleFlags, 0.0f);
}

// cMenuManager::UpdateMenu(float, eMenuControllers, sEdgeControlData *, cSecondaryControls *)  (OG 0x0041caf0, 0x605;
// PS2 0x00297210) -- one frame of the menu for the controllers it belongs to: the yes/no question if there is one, else
// moving, changing, choosing and cancelling with the pad or the mouse. Returns the action the menu asks for, 0 = none.
int cMenuManager::UpdateMenu(float dt, int controllers, sEdgeControlData *control, cSecondaryControls *secondary)
{
    ShowPreparing();
    if (m_depth > 0 && controllers != m_stack[m_depth - 1].controller)
        return 0;

    m_selection = 1;
    int active = 1;
    if (m_depth == 0 && m_yesNoActive == 0)
        active = 0;
    if (m_controlFlags & 1)
        active = 0;
    if (m_fadePhase != 0)
        active = 0;

    sEdgeControlData edge;
    edge.buttons = edge.buttonEdge = edge.analog = edge.analogEdge = 0;
    int i;
    if (secondary != 0) {
        for (i = 0; i <= 2; i++) {
            if (secondary->IsControllerActive(i))
                edge.MergeControlData(*secondary->GetEdgeControlData(i));
        }
    }
    if (control != 0)
        edge.MergeControlData(*control);

    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    if (mouse != 0)
        mouse->SetCursorActive(0);
    m_highlight = -1;

    if ((m_controlFlags & 2) &&
        (edge.buttonEdge != 0 || (mouse != 0 && mouse->m_active != 0 && mouse->m_buttonsPressed != 0))) {
        SetWaitForKeyPress(0);
        gTheGameManager.m_secondaryMgr->m_messageBox->ShutDown();
        return 0;
    }
    if (m_yesNoDirty != 0) {
        if (edge.buttonEdge == 0)
            m_yesNoDirty = 0;
        else
            active = 0;
    }

    int result;
    if (m_yesNoActive != 0 && active != 0) {
        int sound = -1;
        result = 0;
        int state = m_yesNo->Update(sound, edge);
        int answer = -1;
        if ((edge.buttonEdge & 1) || state == 2)
            answer = 1;
        else if (edge.buttonEdge & 0x202)
            answer = 0;
        if (answer != -1) {
            if (answer != 0) {
                m_lastYesNoResult = m_yesNo->m_value;
                sound = 0;
            } else {
                m_lastYesNoResult = 0;
                sound = 1;
            }
            m_yesNo->End();
            m_yesNoActive = 0;
            int question = m_unk214;
            m_unk214 = -1;
            switch (question) {
            case 2:
                if (m_lastYesNoResult != 0) {
                    gpRaceData->m_leagueRace = 0;
                    gpRaceData->m_hostWins = 0;
                    gpRaceData->m_world = gpRaceData->m_leagueKind[0];
                    gpRaceData->m_track = gpRaceData->m_leagueTrack[0];
                    gpRaceData->m_numLaps = gpRaceData->m_leagueLaps[0];
                    if (IsInLobby()) {                  // port
                        FinishTrackInLobby();
                        break;
                    }
                    if (gpRaceData->m_mode == 2) {      // port: retail begins a league on this computer alone
                        if (gTheGameManager.m_networkControl->StartServer())
                            PushMenu(0x17, -1, 0);
                        break;
                    }
                    FinishMenu(1);
                    m_pendingAction = 1;
                } else {
                    result = 0;
                }
                break;
            case 1:
                if (m_lastYesNoResult != 0) {
                    gTheGameManager.m_storyMgr->StartLoadedAdventure();
                    FinishMenu(1);
                    m_pendingAction = 4;
                } else {
                    result = 0;
                }
                break;
            case 0:
                result = m_lastYesNoResult != 0 ? 5 : 0;
                break;
            default:
                result = 14;
                break;
            }
        }
        if (sound != -1)
            PlayMenuSound(sound);
        return result;
    }

    if (m_numMenuOptions == 0 && m_fadePhase == 0)
        return 0;

    if (active != 0) {
        int item = GetCurrentItem();
        int newItem = item;
        int step = 0;
        if (edge.analogEdge & 8)
            step = 1;
        else if (edge.analogEdge & 4)
            step = -1;

        int leftClick = 0;
        int rightClick = 0;
        if (mouse->m_active == 0) {
            mouse = 0;
        } else {
            if (mouse->m_buttonsPressed & 1)
                leftClick = 1;
            if (mouse->m_buttonsPressed & 2)
                rightClick = 1;
            for (int line = 0; line <= LINE_BACK; line++) {
                i = GetItem(line);
                if (IsOptionValid(i) && mouse->IsCursorWithinStringBounds(m_text[i])) {
                    m_highlight = i;
                    break;
                }
            }
            sPoint position;
            mouse->GetCursorPosition(position);
            if (!(m_cursor == position)) {
                if (m_highlight != -1)
                    step = GetLine(m_highlight) - GetLine(item);
                m_cursor = position;
            }
            if (leftClick && m_highlight != -1)
                step = GetLine(m_highlight) - GetLine(item);
        }

        int changed = 0;
        if (step != 0) {
            int line = GetLine(item);
            do {
                line += step;
                if (line < 0)
                    line = LINE_BACK;
                else if (line > LINE_BACK)
                    line = 0;
                newItem = GetItem(line);
            } while (!IsOptionValid(newItem));
            if (newItem != item) {
                HighlightItem(item, 0);
                HighlightItem(newItem, 1);
                m_stack[m_depth - 1].item = newItem;
                PlayMenuSound(3);
                UpdateMenuTab(0);
                changed = 1;
            }
        }
        int handled = 0;
        if (!changed) {
            int playSound;
            int sound;
            handled = UpdateLeftRightMenuItems(edge, playSound, sound);
            if (m_currentMenu == MENU_RACE_OPTIONS && newItem < RACE_OPTIONS && (edge.analogEdge & 3)) {     // left, right
                ChangeRaceOption(edge.analogEdge & 1 ? -1 : 1);
                playSound = handled = 1;
                sound = 3;
            }
            if (GetPortPage() >= 0 && newItem != 5 && (edge.analogEdge & 3)) {
                ChangePortOption(edge.analogEdge & 1 ? -1 : 1);
                playSound = handled = 1;
                sound = 3;
            }
            if (playSound != 0 && sound != -1)
                PlayMenuSound(sound);
        }
        if (!handled) {
            if (((edge.buttonEdge & 1) || (leftClick && m_highlight == newItem)) && SelectMenuItem()) {
                PlayMenuSound(0);
            } else if (((edge.buttonEdge & 0x202) || rightClick) && (m_currentMenu == 0x16 || m_currentMenu == 0x17)) {
                LeaveNetworkPage();         // port: retail does nothing in the lobby, and goes on searching behind the page before the list of games
                PlayMenuSound(1);
            } else if (((edge.buttonEdge & 0x202) || rightClick) && CanCancelMenu()) {
                PopMenu(0, 1);
                PlayMenuSound(1);
            } else if (m_currentMenu != 0x23 && m_currentMenu != 0x24) {
                if (m_currentMenu == 1 && (edge.buttonEdge & 0x42)) {
                    HighlightItem(GetCurrentItem(), 0);
                    HighlightItem(5, 1);
                    m_stack[m_depth - 1].item = 5;
                    if (SelectMenuItem())
                        PlayMenuSound(0);
                }
            } else if (edge.buttonEdge & 0x42) {
                PopMenu(0, 1);
                PlayMenuSound(1);
                m_pendingAction = 7;
            }
        }
    }

    UpdateDynamicMenuOptions(edge);
    result = 0;
    if (m_fadePhase != 0)
        result = UpdateMenuFade(dt);
    else if (mouse != 0 && m_highlight != -1)
        mouse->SetCursorActive(1);
    return result;
}

// cMenuManager::UpdateMenuFade(float)  (OG 0x0041d100, 211B; PS2 0x002979d0) -- advance the between-menu fade
// timer (accumulator @+0x1ac, phase @+0x1a8). Each call adds dt to the accumulator; once a half-period
// (g_half52f408*g_pt5_530284 -- that operand ORDER is pinned by reloc_target_check: OG loads 0x530284 first)
// elapses in phase 1, tear the old menu down (RemoveMenu(0)) and, if a
// menu is stacked (+0x198>0) with a real type (+0x1a0!=-1), create the next one, then enter phase 2. When a
// second half-period elapses in phase 2, reset the fade and return the pending action (+0x1d8); else return 0.
//
// BYTE-IDENTICAL 2026-12-04 (base) in the PS2 0x002979d0 shape: one `int ret = 0` local returned at the end and
// both phase tests as `phase == N && time-compare` conditions. That local IS the zero the OG keeps in EDI (it
// also feeds the RemoveMenu(0) arg, the depth test and the resets); the old early-`return ret` form had no
// such value and floored at 84.1% as a 'register-zero-materialisation floor'.
int cMenuManager::UpdateMenuFade(float dt)
{
    int ret = 0;
    float accum = dt + m_fadeTime;
    m_fadeTime = accum;
    if (m_fadePhase == 1 && accum >= 0.5f * g_pt5_530284) {
        RemoveMenu(0);
        if (m_depth > 0) {
            int mt = m_nextMenu;
            m_currentMenu = mt;
            if (mt != -1)
                CreateMenu(mt, m_stack[m_depth - 1].item);
        }
        m_fadePhase = 2;
        m_fadeTime = m_fadeTime - 0.5f * g_pt5_530284;
    }
    if (m_fadePhase == 2 && 0.5f * g_pt5_530284 <= m_fadeTime) {
        m_fadePhase = 0;
        m_fadeTime = 0;
        ret = m_pendingAction;
        m_pendingAction = 0;
    }
    return ret;
}

// cMenuManager::FindMenuBounds()  (OG 0x00423260, 0x2d1; PS2 FindMenuBounds__12cMenuManagerFv 0x002a0460) --
// grow an inverted box over the first eight non-empty text strings and every enabled menu item that is not
// hidden (+0x24), then pin the left/right edges: the 0x16 menu is a fixed half-unit band round its anchor,
// and the 0x17 menu (when serving) also covers its longest label (text 267) before restoring 243.
void cMenuManager::FindMenuBounds()
{
    m_menuMin = sPoint(1.0f, 1.0f);
    m_menuMax = sPoint(0.0f, 0.0f);
    int i;
    for (i = 0; i < FIRST_MORE_ITEM + m_moreLines; i++) {
        if (i != 8 && m_text[i]->text[0] != 0) {
            sPoint mn, mx;
            m_text[i]->GetStringBounds(mn, mx);
            if (mn.x < m_menuMin.x)
                m_menuMin.x = mn.x;
            if (mn.y < m_menuMin.y)
                m_menuMin.y = mn.y;
            if (mx.x > m_menuMax.x)
                m_menuMax.x = mx.x;
            if (mx.y > m_menuMax.y)
                m_menuMax.y = mx.y;
        }
    }
    for (i = 0; i < 18; i++) {
        cMenuItem *item = m_items[i];
        if (item != 0 && item->enabled != 0 && item->f24 == 0) {
            sPoint mn = item->boundsMin;
            sPoint mx = item->boundsMax;
            if (mn.x < m_menuMin.x)
                m_menuMin.x = mn.x;
            if (mn.y < m_menuMin.y)
                m_menuMin.y = mn.y;
            if (mx.x > m_menuMax.x)
                m_menuMax.x = mx.x;
            if (mx.y > m_menuMax.y)
                m_menuMax.y = mx.y;
        }
    }
    sPoint low(-1.0f, -1.0f);
    sPoint high(-1.0f, -1.0f);
    switch (m_currentMenu) {
    case 0x16:
        low.x = m_menuPos.x - 0.25f;
        high.x = m_menuPos.x + 0.25f;
        break;
    case 0x17:
        if (gTheGameManager.m_networkControl->m_netMode == 1) {
            m_text[1]->SetText(267, 1, 0.0f);
            sPoint mn, mx;
            m_text[1]->GetStringBounds(mn, mx);
            if (mn.x < m_menuMin.x)
                m_menuMin.x = mn.x;
            if (mn.y < m_menuMin.y)
                m_menuMin.y = mn.y;
            if (mx.x > m_menuMax.x)
                m_menuMax.x = mx.x;
            if (mx.y > m_menuMax.y)
                m_menuMax.y = mx.y;
            m_text[1]->SetText(243, 1, 0.0f);
        }
        break;
    }
    if (GetPortPage() >= 0) {           // port: room for the longest value of each line
        const sPortPage &page = PortPages[GetPortPage()];
        for (int line = 0; line < page.lines; line++) {
            const ePortOption option = page.options[line];
            cTextString *const text = m_text[GetItem(line)];
            int least, most;
            PortOption_GetRange(option, least, most);
            for (int value = least; value <= most && value <= least + 4; value++) {     // a number behind these is not longer
                text->SetText((const unsigned short *)GetPortOptionText(option, value).c_str(), 1, 0.0f);
                sPoint mn, mx;
                text->GetStringBounds(mn, mx);
                m_menuMin.x = std::min(m_menuMin.x, mn.x);
                m_menuMax.x = std::max(m_menuMax.x, mx.x);
            }
            text->SetText((const unsigned short *)GetPortOptionText(option, PortOption_GetChosen(option)).c_str(), 1, 0.0f);
        }
    }
    if (low.x >= 0.0f)
        m_menuMin.x = low.x;
    if (high.x >= 0.0f)
        m_menuMax.x = high.x;
}

// cMenuManager::UpdateMenuTab(int)  (OG 0x0041d1e0, 0x176; PS2 UpdateMenuTab__12cMenuManagerFi 0x00297af0) --
// place the tab strip just past the menu's right edge. With `which` set, lay out every tab whose label is
// not empty to measure the widest and tallest one and grow the tab bounds by that; otherwise reuse the
// stored bounds. Then draw the selected tab of the current stack record. Statement order is the PS2 twin's.
void cMenuManager::UpdateMenuTab(int which)
{
    if (m_unk1dc != 0) {
        sPoint pos;
        pos.x = m_menuMax.x;
        pos.y = m_menuMin.y;
        pos += MenuTabOffset;
        sPoint size;
        if (which != 0) {
            sPoint biggest(0.0f, 0.0f);
            for (int tab = 0; tab <= 5; tab++) {
                if (m_text[tab]->text[0] != 0) {
                    SetUpMenuTab(0, m_currentMenu, tab, pos, size);
                    if (size.x > biggest.x)
                        biggest.x = size.x;
                    if (size.y > biggest.y)
                        biggest.y = size.y;
                }
            }
            size = biggest;
            m_tabMin = pos;
            m_tabMax = pos;
            m_tabMax += biggest;
        } else {
            size = m_tabMax;
            size -= m_tabMin;
        }
        SetUpMenuTab(1, m_currentMenu, m_stack[m_depth - 1].item, pos, size);
    }
}

#include "LapTimer.h"   // cTimerText

const float MenuTabTextScale = 0.5f;   // 0x005302ac  [inferred]

// cMenuManager::SetUpMenuTab(int, eMenuType, int, const sPoint &, sPoint &)  (OG 0x0041d360, 0x80f bytes + tables; PS2
// 0x00298400) -- the box beside the menu: what the highlighted entry stands for (world picture, game mode, track, best
// time, league list). `size` grows to the space the texts need; the picture itself is placed for the selected tab only.
// The locals halfWidth are [inferred, known only from the bytes (owner OK 24.12.2026)].
void cMenuManager::SetUpMenuTab(int selected, int /*menuType*/, int tab, const sPoint &pos, sPoint &size)
{
    if (m_unk1dc == 0)
        return;

    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    if (selected == 0)
        size = sPoint(0.0f, 0.0f);
    float bottom = 0.0f;
    sPoint pictureSize(0.0f, 0.0f);
    int numTexts = 9;
    float drop = 0.0f;
    cTextureRect texture;
    int id;
    texture.m_handle = -1;
    switch (m_currentMenu) {
    case 0x1c: {
        sPoint position = pos;
        float halfWidth = size.x * 0.5f;
        position.x += halfWidth;
        cTextString *text = m_text[numTexts++];
        switch (gpRaceData->m_gameMode) {
        case -1: id = 0x69; break;
        case 0:  id = 0x68; break;
        case 2:  id = 0x78; break;
        case 5:  id = 0x6a; break;
        default: id = -1; break;
        }
        text->SetText(id, 9, 0.0f);
        text->SetScale(MenuTabTextScale);
        text->SetPosition(position, -1);

        int world = gpRaceData->m_world;
        if (gpRaceData->m_gameMode == 2)
            world = gpRaceData->m_leagueKind[gpRaceData->m_leagueRace];
        texture = textures->m_tex[0x106 + world];
        pictureSize = sPoint(0.125f, 0.16666667f);
        drop = 0.02f;
        if ((gpRaceData->m_gameMode == 5 || gpRaceData->m_gameMode == -1) && tab >= 0 && tab <= 4) {
            position = pos;
            halfWidth = size.x * 0.5f;
            position.x += halfWidth;
            position.y += pictureSize.y + drop;
            text = m_text[numTexts++];
            text->SetText(0xa6, 5, 0.0f);
            text->SetScale(MenuTabTextScale);
            text->SetPosition(position, -1);

            position.y += 0.02f;
            sBestTime best = *gpGameData->m_bestTimes.GetBestLapTime(gpRaceData->m_world, tab + 1);
            cTimerText time(best.time, ':');
            text = m_text[numTexts++];
            text->SetText((const unsigned char *)time.m_text, 5, 0.0f);
            text->SetScale(MenuTabTextScale);
            text->SetPosition(position, -1);

            position.y += 0.03f;
            text = m_text[numTexts++];
            text->SetText(best.holderName.name, 1, 0.0f);
            text->SetScale(MenuTabTextScale);
            text->SetPosition(position, -1);
            position.y += 0.03f;
        } else {
            m_text[10]->SetText(-1, 0, 0.0f);
            m_text[11]->SetText(-1, 0, 0.0f);
            m_text[12]->SetText(-1, 0, 0.0f);
            m_text[13]->SetText(-1, 0, 0.0f);
        }
        break;
    }
    case 0x1e:
        texture = textures->m_tex[0x106 + gpRaceData->m_world];
        pictureSize = sPoint(0.125f, 0.16666667f);
        drop = 0.0f;
        if (tab >= 0 && tab <= 4) {
            sPoint position = pos;
            float halfWidth = size.x * 0.5f;
            position.x += halfWidth;
            position.y += pictureSize.y + drop;
            sBestTime best = *gpGameData->m_bestTimes.GetBestBonusTime(gpRaceData->m_world, tab);
            cTimerText time(best.time, ':');
            cTextString *text = m_text[numTexts++];
            text->SetText(0xaf, 5, 0.0f);
            text->CatText((const unsigned char *)time.m_text, 1);
            text->SetScale(MenuTabTextScale);
            text->SetPosition(position, -1);
            position.y += 0.02f;
        } else {
            m_text[9]->SetText(-1, 0, 0.0f);
        }
        break;
    case 0x1a: {
        cLeagueTracks *tracks = (cLeagueTracks *)m_items[17];
        sPoint low = tracks->boundsMin;
        sPoint high = tracks->boundsMax;
        size = high;
        size -= low;
        bottom = pos.y + size.y;
        sPoint position = pos;
        float halfWidth = size.x * 0.5f;
        position.x += halfWidth;
        tracks->SetNewPosition(position);
        break;
    }
    case 0x22: {
        sPoint position = pos;
        float halfWidth = size.x * 0.5f;
        position.x += halfWidth;
        cTextString *text = m_text[numTexts++];
        switch (gpRaceData->m_gameMode) {
        case -1: id = 0x69; break;
        case 0:  id = 0x68; break;
        case 2:  id = 0x78; break;
        case 5:  id = 0x6a; break;
        case 4:  id = 0x141; break;
        case 3:  id = 0x79; break;
        default: id = -1; break;
        }
        text->SetText(id, 9, 0.0f);
        text->SetScale(MenuTabTextScale);
        text->SetPosition(position, -1);

        texture = textures->m_tex[0x106 + gpRaceData->m_world];
        pictureSize = sPoint(0.125f, 0.16666667f);
        drop = 0.02f;
        position = pos;
        halfWidth = size.x * 0.5f;
        position.x += halfWidth;
        position.y += pictureSize.y + drop;
        if (gpRaceData->m_gameMode != 3) {
            char laps[3];
            laps[0] = 0;
            if (gpRaceData->m_gameMode == 4) {
                id = gpRaceData->m_track == 1 ? 0xad : 0xae;
            } else {
                switch (gpRaceData->m_world) {
                case 1:  id = 0x8d; break;
                case 2:  id = 0x97; break;
                case 3:  id = 0x9c; break;
                case 4:  id = 0xa1; break;
                default: id = 0x92; break;
                }
                id += gpRaceData->m_track - 1;
                if (gpRaceData->m_gameMode != 5) {
                    int numLaps = gpGameData->m_laps[gpRaceData->m_world][gpRaceData->m_track - 1];
                    laps[0] = (char)('0' + numLaps / 10 % 10);
                    laps[1] = (char)('0' + numLaps % 10);
                    laps[2] = 0;
                }
            }
            text = m_text[numTexts++];
            text->SetText(id, 5, 0.0f);
            if (laps[0] != 0)
                text->CatText((const unsigned char *)laps, 1);
            text->SetScale(MenuTabTextScale);
            text->SetPosition(position, -1);
            position.y += 0.02f;
        }
        break;
    }
    case 0xd:
    case 0xe:
        texture = textures->m_tex[0xaa];
        pictureSize = sPoint(0.125f, 0.16666667f);
        drop = 0.0f;
        break;
    default:
        return;
    }

    if (texture.m_handle != -1) {
        sPoint position = pos;
        position.y += drop;
        if (selected != 0) {
            float halfWidth = size.x * 0.5f;
            position.x += halfWidth;
            position.y += pictureSize.y * 0.5f;
            m_overlay->SetPosition(position);
            m_overlay->SetSize(pictureSize);
            m_overlay->props.texture = texture;
            m_overlay->SetVisibility(1);
        } else {
            if (pictureSize.x > size.x)
                size.x = pictureSize.x;
            float low = position.y + pictureSize.y;
            if (low > bottom)
                bottom = low;
        }
    }

    for (int i = 9; i < numTexts; i++) {
        if (m_text[i]->text[0] != 0) {
            sPoint low;
            sPoint high;
            m_text[i]->GetStringBounds(low, high);
            float width = high.x - low.x;
            if (width > size.x)
                size.x = width;
            if (high.y > bottom)
                bottom = high.y;
        }
    }
    size.y = bottom - pos.y;
}

// cMenuManager::UpdateLeftRightMenuItems(const sEdgeControlData &, int &, int &)
// (OG 0x00422b30, 0x129 bytes; PS2 UpdateLeftRightMenuItems__12cMenuManagerFRK16sEdgeControlDataRiS3_
//  0x0029f8f0, 0x244 -- the PS2 inlines both callees, PC wins) -- body-confirmed.
//
// Walk the 18 item widgets @+0x26c and drive each one that exists and whose +0xc "enabled" field is set,
// by calling its virtual slot 4 with a per-iteration sEdgeControlData. The widget that carries the
// CURRENT item id (item+0x10 == the id below) gets the real edge data; every other widget is driven with a
// zeroed frame. So the left/right arrows only move the one widget the cursor is on.
//
// The id comes out of the menu-stack record family (5-dword / 0x14-stride records, the same family the
// PushMenu/PopMenu comments document): this + (depth + 4) * 0x14 -- which is the same address as the
// +0x50 base other members of this TU spell, but the OG materialises it as (depth+4)*5 with the *4 folded
// into the SIB scale, so it is spelled that way here. The PopMenu gate reads +0x4c + depth * 0x14, i.e.
// the sibling field of the SAME record.
//
// Slot 4 return codes: 1 = "the widget wants out" (pop the menu unless the record gate is set, in which
// case the value reported back is 2), 2 = "selected" (run SelectMenuItem). Any other code just falls
// through. The `flagOut` reference is stamped 1 on every iteration that reached a widget, and `valueOut`
// only when the widget reported a value (it is re-initialised to -1 EVERY iteration, not once).
// Both guard targets land on the loop-tail increment: a missing/disabled widget SKIPS the iteration (the
// counter still ticks, the walk continues, and the epilogue is single) -- see the guard note in the body.
int cMenuManager::UpdateLeftRightMenuItems(const sEdgeControlData &edge, int &flagOut, int &valueOut)
{
    int ret = 0;
    int result;
    int id = m_stack[m_depth - 1].item;
    int i;

    flagOut = 0;
    sEdgeControlData data;
    valueOut = -1;

    for (i = 0; i < 18; i++) {
        cMenuItem *item = m_items[i];
        if (item != 0 && item->enabled != 0) {
            // The OG skips a missing/disabled widget to the loop-tail increment (p++/i--), i.e. it SKIPS the item and
            // keeps walking: both guards are a continue, NOT a break/return (measured 2026-10-18 -- the old reak
            // spelled the jump to the epilogue, +18 on both displacements, i.e. it stopped the whole walk early).
            if (item->selection == id)
                data = edge;
            else
                data.Clear();
            result = -1;
            int r = item->Update(result, data);
            // A REAL `switch`, not if/else-if: the OG lowers codes 1 and 2 as the DEC/JZ -- DEC/JNZ chain
            // (`dec eax; jz; dec eax; jnz`), MSVC's switch form for a small case set (same tell as
            // UpdateDynamicMenuOptions' subtract chain). An if/else-if emits `cmp eax,1` and diverges.
            switch (r) {
            case 1:
                if (m_stack[m_depth - 1].isRoot == 0) {
                    PopMenu(1, 1);
                    ret = 1;
                } else {
                    result = 2;
                }
                break;
            case 2:
                SelectMenuItem();
                ret = 1;
                break;
            }
            flagOut = 1;
            if (result != -1)
                valueOut = result;
        }
    }
    return ret;
}

// The object the 0x1a arm drives (@this+0x2b0): same slot-4 update, plus two fields read by offset.
// 0x005544b0 is the session/state object the 0x17 arm consults before re-enabling the controls.
// g_menuStateObj: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
// cMenuManager::UpdateDynamicMenuOptions(const sEdgeControlData&)  (OG 0x00422c60, 0xf9 bytes; PS2
// 0x0029fb40) -- per-frame update for the menu types that own live widgets. Runs only while a menu is up
// (+0x198) and not suspended (+0x1a8), then dispatches on the menu type (+0x19c):
//   0x16 -> rebuild the network-sessions list
//   0x17 -> update the three widgets @+0x2a4, then re-enable the controls unless the state object says a
//           network session is mid-flight
//   0x1a -> update the single widget @+0x2b0; select on result 2, play the sound it reports, and
//           re-enable the controls once the widget reports idle (+0x48 == 0)
// The three cases are SPARSE (0x16/0x17/0x1a) so MSVC emits a compare CHAIN, not a jump table.
// NOTE the sound out-parameter is a plain LOCAL; MSVC places it in the dead `edge` parameter's home slot,
// which is why Ghidra renders the read-back as a sourceless `unaff_ESI`.
void cMenuManager::UpdateDynamicMenuOptions(const sEdgeControlData &edge)
{
    if (m_depth != 0 && m_fadePhase == 0) {
        // A REAL `switch`, not an if/else-if chain: the OG lowers the sparse cases with a SUBTRACT chain
        // (`sub eax,22; jz; dec eax; jz; sub eax,3; jnz`), which is MSVC's switch form. An if/else-if
        // emits `cmp eax,22` per arm instead and diverges from instruction 10 onward.
        switch (m_currentMenu) {
        case 0x16:
            SetUpNetworkSessionsMenu();
            if (gpNetworkManager->TellServerSilent())
                ShowNetworkNotice(NETWORK_NOTICE_SERVER_SILENT);
            break;
        case 0x17: {
            int sound;
            for (int i = 0; i < 3; i++)
                if (m_items[i + 14]->enabled != 0)
                    m_items[i + 14]->Update(sound, edge);
            if ((m_controlFlags & 1) != 0 && !gTheGameManager.m_networkControl->ChatIsOpen()) {
                SetControlsActive(1);
                m_yesNoDirty = 1;           // port: the key that has ended the typing does no more than that
            }
            if (gTheGameManager.m_networkControl->m_netMode == 1 && !gTheGameManager.m_networkControl->ChatIsOpen() && gpNetworkManager->TellServerSilent())
                ShowNetworkNotice(NETWORK_NOTICE_SERVER_SILENT);
            break;
        }
        case 0x1a: {
            int sound;
            cLeagueTracks *w = (cLeagueTracks *)m_items[17];
            if (w->Update(sound, edge) == 2)
                SelectMenuItem();
            if (sound != -1)
                PlayMenuSound(sound);
            if ((m_controlFlags & 1) != 0 &&
                w->active == 0) {
                SetControlsActive(1);
            }
            break;
        }
        }
    }
}

// Port: in the middle of the page until a key is pressed.
void cMenuManager::ShowNetworkNotice(eNetworkNotice notice)
{
    gTheGameManager.m_secondaryMgr->m_messageBox->BeginText(GetNetworkNotice(notice), sPoint(0.5f, 0.5f), 0.8f);
    SetWaitForKeyPress(1);
}

// Port: from the list of games or the lobby to the page before.
bool cMenuManager::IsInLobby() const
{
    for (int i = m_depth - 1; i >= 0; i--) {
        if (m_stack[i].type == 0x17)
            return true;
    }
    return false;
}

bool cMenuManager::CloseLobbyPages()
{
    if (!IsInLobby() || m_stack[m_depth - 1].type == 0x17)
        return false;
    while (m_stack[m_depth - 1].type != 0x17)
        m_depth--;
    if (m_yesNoActive != 0) {
        m_yesNo->End();
        m_yesNoActive = 0;
        m_unk214 = -1;
    }
    if (m_pendingAction == 2 || m_pendingAction == 3)       // a builder is about to open
        m_pendingAction = 0;
    if (gTheGameManager.m_networkControl->HasMyData())
        gTheGameManager.m_networkControl->TakeOwnPlace();
    if (!gTheGameManager.m_secondaryMgr->CloseBuilders())
        RestartMenu(0, -1);
    return true;
}

// The pages are those with which the race was chosen first.
void cMenuManager::ChooseTrackInLobby()
{
    gTheGameManager.m_networkControl->ShowChosenRace();
    PushMenu(gpRaceData->m_gameMode == 2 ? 0x1a : 0x1b, -1, 0);
}

void cMenuManager::FinishTrackInLobby()
{
    SaveMenuData();
    RestartMenu(0, 0x17);
    gTheGameManager.m_networkControl->ShareRace();
}

void cMenuManager::LeaveNetworkPage()
{
    if (gTheGameManager.m_networkControl->m_netMode == 1)
        gTheGameManager.m_networkControl->StopServer();
    else
        gTheGameManager.m_networkControl->StopClient();
    PopMenu(1, 1);
}

// Port: the page "Race options" of the host. A line has the name and the value; left and right change it, or the key that chooses.
void cMenuManager::ShowRaceOption(int item, int flags)
{
    const eRaceOption option = (eRaceOption)item;
    m_text[item]->SetText((const unsigned short *)GetRaceOptionText(option, gTheGameManager.m_networkControl->GetRaceOption(option)).c_str(), flags, 0.0f);
}

void cMenuManager::ChangeRaceOption(int step)
{
    const int item = GetCurrentItem();
    gTheGameManager.m_networkControl->ChangeRaceOption((eRaceOption)item, step);
    ShowRaceOption(item, 1);
    HighlightItem(item, 1);
}

// Port: the pages behind "Port", with lines as above.
void cMenuManager::CreatePortPage(int page)
{
    m_text[6]->SetText((const unsigned short *)GetPortPageTitle((ePortPage)page), 0, 0.0f);
    const int lines = PortPages[page].lines;
    m_moreLines = lines > LINES_OF_RETAIL ? lines - LINES_OF_RETAIL : 0;
    bool waits = false;
    for (int line = 0; line < lines; line++) {
        const ePortOption option = PortPages[page].options[line];
        m_text[GetItem(line)]->SetText((const unsigned short *)GetPortOptionText(option, PortOption_GetChosen(option)).c_str(), 0, 0.0f);
        Disabled(line) = !PortOption_IsOpen(option);
        waits = waits || PortOption_WaitsForStart(option);
    }
    m_text[5]->SetText(6, 0, 0.0f);
    if (waits)
        m_text[7]->SetText((const unsigned short *)GetPortStartNote(), 0, 0.0f);
    m_text[8]->SetText(0xa8, 0, 0.0f);
}

void cMenuManager::ChangePortOption(int step)
{
    const int item = GetCurrentItem();
    const ePortOption option = PortPages[GetPortPage()].options[GetLine(item)];
    PortOption_Change(option, step);
    m_text[item]->SetText((const unsigned short *)GetPortOptionText(option, PortOption_GetChosen(option)).c_str(), 1, 0.0f);
    HighlightItem(item, 1);
}

// "Lock Game" or "Unlock Game" in the lobby of the host.
void cMenuManager::ShowGameLock(int isOpen)
{
    m_text[1]->SetText(isOpen ? 0xf3 : 0x10b, 1, 0.0f);
    if (GetCurrentItem() == 1)
        HighlightItem(1, 1);
}

// cMenuManager::SetUpNetworkSessionsMenu()  (OG 0x00422d60, 0x1ed; PS2 0x0029fcf0) -- refill the five
// session lines from the network control's server list: an empty slot shows NoSessionName ("----------"),
// greyed and disabled. The highlighted line's text is remembered first, so the highlight follows that session
// to its new line; failing that it goes to the first valid option. A line keeps its text only when it is the
// remembered session on its old line. NoSessionName is an LR2.MAP function static (NoSessionName$5664).
void cMenuManager::SetUpNetworkSessionsMenu()
{
    static char NoSessionName[] = "----------";
    unsigned short oldName[sizeof(((cTextString *)0)->text) / sizeof(unsigned short)];
    unsigned short name[sizeof(((cNetworkSessionDescription *)0)->name)];       // port: retail has 24, and the name comes from somebody else
    int oldItem;
    int newItem;
    int found;
    int i;

    if (m_depth == 0)
        oldItem = -1;
    else
        oldItem = m_stack[m_depth - 1].item;
    newItem = -1;
    if (oldItem >= 0 && oldItem <= 4) {
        unsigned short *src = m_text[oldItem]->text;
        unsigned short *dst = oldName;
        unsigned short c;
        do {
            c = *src;
            *dst = c;
            src++;
            dst++;
        } while (c);
    } else {
        oldName[0] = 0;
        newItem = oldItem;
    }

    cNetworkControl *network = gTheGameManager.m_networkControl;
    found = 0;
    for (i = 0; i < 5; i++) {
        char *session = i < network->m_numServers ? network->m_serverList[i].name : 0;
        if (!session)
            session = NoSessionName;
        CleanNetName(session, name, (int)(sizeof(name) / sizeof(name[0])));

        int same = 1;
        if (!found && session != NoSessionName) {
            unsigned short *a = name;
            unsigned short *b = oldName;
            for (;;) {
                if (*a++ != *b) {
                    same = 0;
                    break;
                }
                if (*b++ == 0) {
                    newItem = i;
                    found = 1;
                    break;
                }
            }
        }

        cBGRA colour;
        if (session != NoSessionName) {
            m_optionDisabled[i] = 0;
            colour = cBGRA(0xff, 0xff, 0xff, 0xff);
        } else {
            m_optionDisabled[i] = 1;
            colour = GreyedOutColour;
        }
        if (!same || oldItem != i) {
            m_text[i]->SetText(name, 1, 0.0f);
            m_text[i]->SetColour(colour);
        }
    }

    if (newItem == -1) {
        newItem = FIRST_MORE_ITEM;      // port: retail goes to the way back
        for (i = 0; i < 5; i++) {
            if (IsOptionValid(i)) {
                newItem = i;
                break;
            }
        }
    }
    m_stack[m_depth - 1].item = newItem;
    HighlightItem(oldItem, 0);
    HighlightItem(newItem, 1);
}

// cMenuManager::ModeInitialise(eMenuMode)  (OG 0x0041c500, 0x172 bytes) -- bring up a menu mode: load the
// mode's overlay textures, build its items, start the menu box, then create the scrolling overlay @+0x268
// from a local sOverlayProps and hide it.
void cMenuManager::ModeInitialise(eMenuMode mode)
{
    gTheGameManager.m_overlayTextureMgr->LoadMenuTextures(mode);
    CreateMenuItems(mode);
    gTheGameManager.m_secondaryMgr->m_menuBox->Begin(mode == eMenuModeFrontEnd ? eMBMModeFrontEnd : eMBMModePause);

    sOverlayProps props;
    props.corner[0] = sPoint(0.0f, 0.0f);
    props.corner[1] = sPoint(0.0f, 0.0f);
    props.texture = cTextureRect(-1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    props.flags = 1;
    props.layer = 8;

    m_overlay = gOverlayManager.GetOverlay(props);
    m_overlay->SetVisibility(0);
}

#include <stdio.h>    // sprintf
#include "Camera.h"   // g_screenSize

// The scale of the title and of the two help texts, and the gap above the one inside the menu. Names [inferred].
static const float HelpTextInMenuGap = 0.1f;                 // 0x0053029c
static const float MenuTitleScale = 0.5f;                    // 0x005302a0
static const float HelpTextInMenuScale = 0.7f;               // 0x005302a4
static const float HelpTextOutMenuScale = 0.7f;              // 0x005302a8

// The languages of the option page: {sGameData::m_language, text id} in list order, one table per build. Both are local
// to this file (LR2.MAP: .rodata, local).
static const int LanguageTablePAL[8][2] = {                  // 0x005302b0
    { 0, 0x240 }, { 1, 0x242 }, { 2, 0x23e }, { 4, 0x243 }, { 5, 0x245 }, { 6, 0x244 }, { 7, 0x246 }, { 8, 0x241 }
};
static const int LanguageTableNTSC[1][2] = { { 3, 0x23e } };   // 0x005302f0

// cMenuManager::CreateMenu(eMenuType, int)  (OG 0x0041dec0, 0x2c0c bytes, then the four jump tables; PS2 0x00298c60) --
// build the page of a menu: where it stands, its texts and widgets, which options are open, and the option that starts
// highlighted. m_text[0..4] are the options, [5] the way back, [6] the title, [7] and [8] the help text inside and
// outside the menu.
void cMenuManager::CreateMenu(int type, int option)
{
    int titleColour = -1;
    m_activePlayers = m_stack[m_depth - 1].activePlayers;
    m_menuPos = StandardMenuPos;
    if (type >= 0x23 && type <= 0x28)
        m_menuPos = PauseMenuPos;

    float titleOffset = MenuTitleOffset;
    float titleScale = MenuTitleScale;
    float titleHeight = MenuTitleHeight;
    float optionHeight = MenuOptionHeight;
    float helpTextGap = HelpTextInMenuGap;
    float helpTextInScale = HelpTextInMenuScale;
    float helpTextOutScale = HelpTextOutMenuScale;
    sPoint helpTextOutPos = DefaultHelpTextOutMenuPos;

    m_unk1dc = 0;
    m_canCancel = 1;
    m_unk1ec = 0;
    m_controlFlags = 0;
    m_highlight = -1;
    int i;
    for (i = 0; i < MOST_LINES; i++)
        Disabled(i) = 0;
    m_moreLines = 0;
    m_yesNoDirty = 1;
    if (type >= 1 && type <= 3)         // port: the pages before those of the network
        NetworkGarage_Use(false);
    else if (type == 0x14)
        NetworkGarage_Use(true);

    switch (type) {
    case 0x00:
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[0]->SetText(0x1de, 0, 0.0f);
        m_text[1]->SetText(0x1df, 0, 0.0f);
        m_text[2]->SetText(5, 0, 0.0f);
        m_text[3]->SetText(0x1e0, 0, 0.0f);
        gpRaceData->m_storyActive = 0;
        gpRaceData->m_mode = -1;
        gpRaceData->m_gameMode = -1;
        SetActivePlayers(3);
        break;
    case 0x01:
        m_unk1ec = 1;
        titleColour = 0;
        m_text[6]->SetText(0x8c, 0, 0.0f);
        m_text[0]->SetText((const unsigned short *)GetPlayersText(false), 0, 0.0f);      // port: retail has 1 Player (0x64) and 2 Player (0x65)
        m_text[1]->SetText((const unsigned short *)GetPlayersText(true), 0, 0.0f);
        m_text[2]->SetText(0x11, 0, 0.0f);
        m_text[3]->SetText(0xf, 0, 0.0f);
        m_text[4]->SetText(0x66, 0, 0.0f);
        m_text[5]->SetText(0x34b, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        gpRaceData->m_storyActive = 0;
        gpRaceData->m_mode = -1;
        gpRaceData->m_gameMode = -1;
        SetActivePlayers(3);
        gTheGameManager.m_demoMgr->StartTimer();
        break;
    case 0x02:
        m_unk1ec = 1;
        titleColour = 0;
        m_text[6]->SetText((const unsigned short *)GetPlayersText(false), 0, 0.0f);      // port
        m_text[0]->SetText(0x67, 0, 0.0f);
        m_text[1]->SetText(0x68, 0, 0.0f);
        m_text[2]->SetText(0x69, 0, 0.0f);
        m_text[3]->SetText(0x6a, 0, 0.0f);
        m_text[4]->SetText(0x141, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        gpRaceData->m_storyActive = 0;
        gpRaceData->m_mode = 0;
        gpRaceData->m_gameMode = -1;
        SetActivePlayers(1);
        break;
    case 0x03:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText((const unsigned short *)GetPlayersText(true), 0, 0.0f);       // port
        m_text[0]->SetText(0x75, 0, 0.0f);
        m_text[1]->SetText(0x76, 0, 0.0f);          // port: "Internet"; retail has the text, but not the line
        if (gTheGameManager.m_networkControl->m_initialised != 7)
            m_optionDisabled[1] = 1;
        m_text[2]->SetText(0x77, 0, 0.0f);
        if (gTheGameManager.m_networkControl->m_initialised != 7)
            m_optionDisabled[2] = 1;
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        gpRaceData->m_mode = -1;
        gpRaceData->m_gameMode = -1;
        SetActivePlayers(3);
        break;
    case 0x04:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(0x11, 0, 0.0f);
        m_text[0]->SetText(0x12, 0, 0.0f);
        m_text[1]->SetText(0x13, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        break;
    case 0x05:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(0xf, 0, 0.0f);
        m_text[0]->SetText(0x7b, 0, 0.0f);
        m_text[1]->SetText(0x7c, 0, 0.0f);
        m_text[2]->SetText(0x7a, 0, 0.0f);
        if (!cApplication::GetApp()->IsNTSCBuild())
            m_text[3]->SetText(0x23d, 0, 0.0f);
        m_text[4]->SetText(0xa, 0, 0.0f);
        m_text[FIRST_MORE_ITEM]->SetText((const unsigned short *)GetPortTitle(), 0, 0.0f);     // port
        m_moreLines = 1;
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        break;
    case 0x06:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(0x66, 0, 0.0f);
        m_text[0]->SetText(0x83, 0, 0.0f);
        m_text[1]->SetText(0x19, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        break;
    case 0x07:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(m_saveLoadState == 1 || m_saveLoadState == 2 ? 0x83 : 0x19, 0, 0.0f);
        m_text[0]->SetText(0x31e, 0, 0.0f);
        m_text[0]->CatText((const unsigned char *)"1", 1);
        m_text[1]->SetText(0x31e, 0, 0.0f);
        m_text[1]->CatText((const unsigned char *)"2", 1);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[GetParentMenuType() == 6 || GetParentMenuType() == 0x19 ? 8 : 7]->SetText(0xa8, 0, 0.0f);
        if (gTheGameManager.m_secondaryMgr->m_memoryCardSlot == 2)
            option = 1;
        else
            option = 0;
        break;
    case 0x08:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(0x7b, 0, 0.0f);
        m_text[0]->SetText(9, 0, 0.0f);
        m_text[1]->SetText(8, 0, 0.0f);
        m_text[2]->SetText(0x20c, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        break;
    case 0x09:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(0x7c, 0, 0.0f);
        m_text[0]->SetText(0xa9, 0, 0.0f);
        m_text[0]->CatText((const unsigned char *)"1", 1);
        m_text[1]->SetText(0xa9, 0, 0.0f);
        m_text[1]->CatText((const unsigned char *)"2", 1);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        SetActivePlayers(3);
        break;
    case 0x0a: {
        m_menuPos = sPoint(0.375f, 0.4f);
        optionHeight = 0.12f;
        titleColour = 0;
        m_text[6]->SetText(0x7a, 0, 0.0f);
        m_text[0]->SetText(0x32c, 0, 0.0f);
        m_text[1]->SetText(0x32d, 0, 0.0f);
        m_text[2]->SetText(0x33f, 0, 0.0f);
        m_text[3]->SetText(0x80, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        sPoint position = m_menuPos;
        position.x += FindMenuMaxStringWidth(titleScale, 1.0f) * 0.5f - 0.08f;
        position.y = position.y + titleHeight + titleOffset + 0.06f;
        cSlider *slider = (cSlider *)GetMenuItem(eMenuItemSlider);
        if (slider != 0)
            slider->Begin(0, position, (float)(gpGameData->m_numRacersSetting - 1) * (1.0f / 9.0f), 1.0f / 9.0f, 0, 0x398, 0x399, 0.3f);
        position.y += 0.12f;
        slider = (cSlider *)GetMenuItem(eMenuItemSlider);
        if (slider != 0)
            slider->Begin(1, position, (float)(gpGameData->m_i210 - 1) * (1.0f / 9.0f), 1.0f / 9.0f, 0, 0x20d, 0x20f, 0.3f);
        position.y += 0.12f;
        slider = (cSlider *)GetMenuItem(eMenuItemSlider);
        if (slider != 0)
            slider->Begin(2, position, (float)(gpGameData->m_i214 - 1) * 0.25f, 0.25f, 0, 0x20d, 0x20f, 0.3f);
        position.y += 0.12f;
        slider = (cSlider *)GetMenuItem(eMenuItemSlider);
        if (slider != 0) {
            static String24 names[50];   // 0x00561250
            cSecondaryManager *secondary = gTheGameManager.m_secondaryMgr;
            int numReses = secondary->m_numScreenReses;
            if (numReses > 1) {
                for (i = 0; i < numReses; i++)
                    snprintf(names[i].d, std::size(names[i].d), "%d x %d x %d", secondary->m_screenReses[i].width, secondary->m_screenReses[i].height,
                            secondary->m_screenReses[i].depth);
                sScreenResStore current;
                current.width = g_screenSize->w;
                current.height = g_screenSize->h;
                current.depth = g_screenSize->depth;
                for (i = 0; i < numReses; i++)
                    if (!(secondary->m_screenReses[i] < current))
                        break;
                int notch = i;
                if (notch >= numReses)
                    notch = numReses - 1;
                float step = 1.0f / (float)(numReses - 1);
                slider->Begin(3, position, (float)notch * step, step, names, 0x20d, 0x20f, 0.3f);
            } else {
                m_text[3]->SetText(-1, 0, 0.0f);
            }
        }
        break;
    }
    case 0x0b: {
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[0]->SetText(0x23d, 0, 0.0f);
        int text = GetRootMenuType() == 0xb ? 0xb7 : 0xb2;
        m_text[8]->SetText(text, 0, 0.0f);
        cStringSelect *select = (cStringSelect *)GetMenuItem(eMenuItemStringSelect);
        if (select != 0) {
            const int (*languages)[2] = cApplication::GetApp()->IsNTSCBuild() ? LanguageTableNTSC : LanguageTablePAL;
            int numLanguages = cApplication::GetApp()->IsNTSCBuild() ? 1 : 8;
            for (i = 0; i < numLanguages; i++)
                if (languages[i][0] == gpGameData->m_language)
                    break;
            if (i == numLanguages)
                i = 0;
            int texts[9];
            for (int j = 0; j < numLanguages; j++)
                texts[j] = languages[j][1];
            select->Begin(0, sPoint(0.5f, 0.44f), texts, numLanguages, i, 0, 1, 1.0f, -1.0f, 1);
        }
        break;
    }
    case 0x0c: {
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[0]->SetText(0xa, 0, 0.0f);
        m_text[8]->SetText(0xb2, 0, 0.0f);
        cOnOff *onOff = (cOnOff *)GetMenuItem(eMenuItemOnOff);
        if (onOff != 0)
            onOff->Begin(0, sPoint(0.5f, 0.44f), gpGameData->m_iA4, 1, 1);
        break;
    }
    case 0x0d: {
        m_menuPos = sPoint(0.5f, 0.44f);
        m_unk1dc = 1;
        m_text[0]->SetText(9, 0, 0.0f);
        m_text[8]->SetText(0x1c, 0, 0.0f);
        cDial *dial = (cDial *)GetMenuItem(eMenuItemDial);
        if (dial != 0) {
            sPoint position = m_menuPos;
            position.y += optionHeight + titleHeight + titleOffset;
            dial->Begin(0, position, gpGameData->m_soundSetting9c, 2, 0.0f);
        }
        break;
    }
    case 0x0e: {
        m_menuPos = sPoint(0.5f, 0.44f);
        m_unk1dc = 1;
        m_text[0]->SetText(8, 0, 0.0f);
        m_text[8]->SetText(0x1c, 0, 0.0f);
        cDial *dial = (cDial *)GetMenuItem(eMenuItemDial);
        if (dial != 0) {
            sPoint position = m_menuPos;
            position.y += optionHeight + titleHeight + titleOffset;
            dial->Begin(0, position, gpGameData->m_soundSetting98, 1, 0.0f);
        }
        break;
    }
    case 0x0f: {
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[0]->SetText(0x20c, 0, 0.0f);
        m_text[8]->SetText(0xb2, 0, 0.0f);
        cStringSelect *select = (cStringSelect *)GetMenuItem(eMenuItemStringSelect);
        if (select != 0) {
            int texts[3] = { 0x20d, 0x20e, 0x20f };
            select->Begin(0, sPoint(0.5f, 0.44f), texts, 3, gpGameData->m_soundQuality, 0, 1, 1.0f, -1.0f, 1);
        }
        break;
    }
    case 0x10:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(0xaa, 0, 0.0f);
        m_text[0]->SetText(0x7d, 0, 0.0f);
        m_text[1]->SetText(0xab, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        break;
    case 0x11: {
        m_canCancel = 0;
        m_menuPos = sPoint(0.5f, 0.37f);
        m_text[0]->SetText(0x7d, 0, 0.0f);
        cControllerConfig *config = (cControllerConfig *)GetMenuItem(eMenuItemControllerConfig);
        if (config != 0) {
            sPoint position = m_menuPos;
            position.y -= 0.11f;
            int player = (m_activePlayers & 1) == 0;
            config->Begin(0, position, player, gpGameData->m_mappings[player], &gpGameData->m_mappings[1 - player], 1);
        }
        break;
    }
    case 0x12: {
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[0]->SetText(0xab, 0, 0.0f);
        m_text[8]->SetText(0xb2, 0, 0.0f);
        cOnOff *onOff = (cOnOff *)GetMenuItem(eMenuItemOnOff);
        if (onOff != 0) {
            int player = (m_activePlayers & 1) == 0;
            onOff->Begin(0, sPoint(0.5f, 0.44f), gpGameData->m_playerFlagA8[player], 1, 1);
        }
        break;
    }
    case 0x13:
        m_unk1ec = 1;
        titleColour = 0;
        m_text[6]->SetText(0x75, 0, 0.0f);
        m_text[0]->SetText(0x68, 0, 0.0f);
        m_text[1]->SetText(0x78, 0, 0.0f);
        m_text[2]->SetText(0x79, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        gpRaceData->m_storyActive = 0;
        gpRaceData->m_mode = 1;
        gpRaceData->m_gameMode = -1;
        SetActivePlayers(3);
        break;
    case 0x14:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(gpNetworkManager->GetGames() == NET_GAMES_PUBLIC ? 0x76 : 0x77, 0, 0.0f);     // port: "Internet"
        m_text[0]->SetText(0xb4, 0, 0.0f);
        m_text[1]->SetText(0xb3, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        gpRaceData->m_mode = 2;
        gpRaceData->m_gameMode = -1;
        SetActivePlayers(1);
        gTheGameManager.m_networkControl->NeitherServerNorClient();
        break;
    case 0x15:
        m_unk1ec = 1;
        titleColour = 0;
        m_text[6]->SetText(0xb4, 0, 0.0f);
        m_text[0]->SetText(0x68, 0, 0.0f);
        m_text[1]->SetText(0x78, 0, 0.0f);
        m_text[2]->SetText(0x79, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        gpRaceData->m_mode = 2;
        gpRaceData->m_gameMode = -1;
        break;
    case 0x16:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(0xf0, 0, 0.0f);
        m_text[0]->SetText((const unsigned char *)"SESSION1", 0, 0.0f);
        m_text[1]->SetText((const unsigned char *)"SESSION2", 0, 0.0f);
        m_text[2]->SetText((const unsigned char *)"SESSION3", 0, 0.0f);
        m_text[3]->SetText((const unsigned char *)"SESSION4", 0, 0.0f);
        m_text[4]->SetText((const unsigned char *)"SESSION5", 0, 0.0f);
        m_text[FIRST_MORE_ITEM]->SetText((const unsigned short *)GetRefreshText(), 0, 0.0f);      // port
        m_moreLines = 1;
        m_moreDisabled[0] = 0;
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        SetUpNetworkSessionsMenu();
        option = m_stack[m_depth - 1].item;     // port: not the way back if there is no game yet
        gTheGameManager.m_networkControl->StartClient();
        break;
    case 0x17: {
        m_menuPos = sPoint(0.8f, 0.78f);
        m_canCancel = 0;
        gTheGameManager.m_networkControl->m_unk2a84 = 0;        // port: a race may have begun while somebody was typing
        titleColour = 0;
        m_text[6]->SetText(0xf1, 0, 0.0f);
        if (gTheGameManager.m_networkControl->m_netMode == 1) {
            m_text[0]->SetText(0xf2, 0, 0.0f);
            m_text[1]->SetText(0xf3, 0, 0.0f);
            m_menuPos.y -= 0.05f;           // port: more lines than in retail
            optionHeight = 0.048f;
            m_text[4]->SetText((const unsigned short *)GetTrackText(), 0, 0.0f);
            m_text[3]->SetText((const unsigned short *)GetRaceOptionsTitle(), 0, 0.0f);
            m_optionDisabled[3] = !gTheGameManager.m_networkControl->HasRaceOption(RACE_OPTION_COMPUTERS);
        }
        m_text[2]->SetText(0xf4, 0, 0.0f);
        m_text[FIRST_MORE_ITEM]->SetText((const unsigned short *)GetGarageText(GARAGE_TITLE), 0, 0.0f);      // port
        m_moreLines = 1;
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        cLobbyDetailsDisplay *lobby = (cLobbyDetailsDisplay *)GetMenuItem(eMenuItemLobbyDetails);
        if (lobby != 0) {
            lobby->Begin(-1, sPoint(0.68f, 0.07f), LOBBYDETAILS_RACE);
            lobby->f1c = 1;
            lobby->f20 = 1;
            lobby->f24 = 1;
        }
        lobby = (cLobbyDetailsDisplay *)GetMenuItem(eMenuItemLobbyDetails);
        if (lobby != 0) {
            lobby->Begin(-1, sPoint(0.07f, 0.84f), LOBBYDETAILS_SERVER);
            lobby->f1c = 1;
            lobby->f24 = 1;
        }
        lobby = (cLobbyDetailsDisplay *)GetMenuItem(eMenuItemLobbyDetails);
        if (lobby != 0) {
            lobby->Begin(-1, sPoint(0.07f, 0.22f), LOBBYDETAILS_PLAYERS);
            lobby->f1c = 1;
            lobby->f24 = 1;
        }
        break;
    }
    case 0x18:
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[6]->SetText(0x11, 0, 0.0f);
        m_text[0]->SetText(0xa9, 0, 0.0f);
        m_text[0]->CatText((const unsigned char *)"1", 1);
        m_text[1]->SetText(0xa9, 0, 0.0f);
        m_text[1]->CatText((const unsigned char *)"2", 1);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        SetActivePlayers(3);
        break;
    case 0x19:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText(0x67, 0, 0.0f);
        m_text[0]->SetText(0xac, 0, 0.0f);
        m_text[1]->SetText(0x340, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        if (gTheGameManager.m_storyMgr->m_loaded.m_field0 != 1)
            m_optionDisabled[1] = 1;
        break;
    case 0x1a: {
        m_menuPos = sPoint(0.32f, 0.5f);
        m_unk1dc = 1;
        titleColour = 0;
        m_text[6]->SetText(0x78, 0, 0.0f);
        m_text[0]->SetText(0xf2, 0, 0.0f);
        m_text[1]->SetText(0x11a, 0, 0.0f);
        m_text[2]->SetText(0x11b, 0, 0.0f);
        m_text[3]->SetText(0x72, 0, 0.0f);
        m_text[4]->SetText(0x11c, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        if (gpRaceData->m_numLeagueRaces == 0) {
            m_optionDisabled[0] = 1;
            m_optionDisabled[2] = 1;
            m_optionDisabled[3] = 1;
            option = 1;
        } else if (gpRaceData->m_numLeagueRaces >= 10) {
            m_optionDisabled[1] = 1;
            m_optionDisabled[4] = 1;
            option = 0;
        }
        cLeagueTracks *tracks = (cLeagueTracks *)GetMenuItem(eMenuItemLeagueTracks);
        if (tracks != 0) {
            tracks->Begin(-1, sPoint(0.73f, 0.35f), 1);
            tracks->f24 = 1;
        }
        break;
    }
    case 0x1b: {
        m_unk1ec = 1;
        titleColour = 0;
        m_text[6]->SetText(0x6b, 0, 0.0f);
        m_text[0]->SetText(0x84, 0, 0.0f);
        m_text[1]->SetText(0x86, 0, 0.0f);
        m_text[2]->SetText(0x87, 0, 0.0f);
        m_text[3]->SetText(0x85, 0, 0.0f);
        m_text[4]->SetText(0x88, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        int item;
        for (int world = 0; world < 5; world++) {
            if (!gpGameData->m_runtimeTrackLock.IsWorldUnlocked(world) && !cGameManager::IsAllUnlocked()) {
                switch (world) {
                case 1:
                    item = 3;
                    break;
                case 2:
                    item = 1;
                    break;
                case 3:
                    item = 2;
                    break;
                default:
                    item = world;
                    break;
                }
                m_optionDisabled[item] = 1;
            }
        }
        switch (gpGameData->m_lastWorld) {
        case 1:
            item = 3;
            break;
        case 2:
            item = 1;
            break;
        case 3:
            item = 2;
            break;
        case 4:
            item = 4;
            break;
        default:
            item = 0;
            break;
        }
        if (m_optionDisabled[item] == 0)
            option = item;
        break;
    }
    case 0x1c: {
        m_menuPos = sPoint(0.42f, 0.5f);
        m_unk1dc = 1;
        int world = gpRaceData->m_world;
        if (gpRaceData->m_gameMode == 2)
            world = gpRaceData->m_leagueKind[gpRaceData->m_leagueRace];
        int numTracks = 5;
        int firstText;
        switch (world) {
        case 1:
            firstText = 0x8d;
            break;
        case 2:
            firstText = 0x97;
            break;
        case 3:
            firstText = 0x9c;
            break;
        case 4:
            firstText = 0xa1;
            break;
        default:
            firstText = 0x92;
            numTracks = 4;
            break;
        }
        int titleText = 0x6c;
        if (gpRaceData->m_gameMode == -1)
            titleText = 0x69;
        titleColour = 0;
        m_text[6]->SetText(titleText, 0, 0.0f);
        for (i = 0; i < numTracks; i++)
            m_text[i]->SetText(firstText + i, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        for (i = 0; i < numTracks; i++)
            if (!gpGameData->m_runtimeTrackLock.IsTrackUnlocked(world, i + 1) && !cGameManager::IsAllUnlocked())
                m_optionDisabled[i] = 1;
        int track = gpGameData->m_lastTrack[world] - 1;
        if (m_optionDisabled[track] == 0)
            option = track;
        break;
    }
    case 0x1d: {
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[0]->SetText(0xb, 0, 0.0f);
        m_text[8]->SetText(0xb2, 0, 0.0f);
        cNumberSelect *laps = (cNumberSelect *)GetMenuItem(eMenuItemNumberSelect);
        if (laps != 0) {
            int world, track;
            if (gpRaceData->m_gameMode == 2) {
                world = gpRaceData->m_leagueKind[gpRaceData->m_leagueRace];
                track = gpRaceData->m_leagueTrack[gpRaceData->m_leagueRace];
            } else {
                world = gpRaceData->m_world;
                track = gpRaceData->m_track;
            }
            int numLaps = gpGameData->m_laps[world][track - 1];
            laps->Begin(0, sPoint(0.5f, 0.44f), numLaps, 1, 5, 1);
        }
        break;
    }
    case 0x1e: {
        m_menuPos = sPoint(0.5f, 0.5f);
        m_unk1dc = 1;
        titleColour = 0;
        m_text[6]->SetText(0xb0, 0, 0.0f);
        m_text[0]->SetText(0xad, 0, 0.0f);
        m_text[1]->SetText(0xae, 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        for (i = 0; i < 2; i++)
            if (!gpGameData->m_runtimeTrackLock.IsBonusUnlocked(gpRaceData->m_world, i) && !cGameManager::IsAllUnlocked())
                m_optionDisabled[i] = 1;
        break;
    }
    case 0x1f: {
        m_canCancel = 0;
        m_menuPos = sPoint(0.5f, 0.36f);
        m_text[0]->SetText(0xb6, 0, 0.0f);
        m_text[8]->SetText(0xb1, 0, 0.0f);
        cNameEntry *entry = (cNameEntry *)GetMenuItem(eMenuItemNameEntry);
        if (entry != 0) {
            int player = (m_activePlayers & 1) == 0;
            entry->Begin(0, sPoint(0.5f, 0.25f), gpGameData->m_names[player].name, 1);
        }
        break;
    }
    case 0x20: {
        m_menuPos = sPoint(0.5f, 0.36f);
        m_text[0]->SetText(0x6e, 0, 0.0f);
        m_text[8]->SetText(0xb2, 0, 0.0f);
        cMiniFigSelect *select = (cMiniFigSelect *)GetMenuItem(eMenuItemMiniFigSelect);
        if (select != 0) {
            select->Begin(0, sPoint(0.5f, 0.3f), 1.0f, 0, 1, 1);
            select->f1c = 1;
            // The last eight heads, faces, torsos and legs belong to the figures of the menu.
            int head = gTheGameManager.m_bodypartMgr->m_numHeads - 8;
            int face = gTheGameManager.m_bodypartMgr->m_numFaceRows - 8;
            int torso = gTheGameManager.m_bodypartMgr->m_numTorsos - 8;
            int legs = gTheGameManager.m_bodypartMgr->m_numLegs - 8;
            for (i = 0; i < 8; i++)
                select->AddMiniFig(sCharacterInfo(head + i, face + i, torso + i, legs + i));
            for (i = 0; i < 2; i++)
                select->AddMiniFig(gpGameData->m_characters[i]);
            int numFigures = 8 + 2;
            if (cGameManager::HasRestoredContent()) {       // port: the people of the story, except the aliens, whose parts are of another kind
                for (const sNPCInfo &person : NPCInfo) {
                    sCharacterInfo info;
                    if (person.name[0] != 0)
                        gTheGameManager.m_bodypartMgr->GetCharacterInfo(person.name, info);
                    if (person.name[0] != 0 && info.head >= 0 && info.face >= 0 && info.torso >= 0 && info.legs >= 0) {
                        select->AddMiniFig(info);
                        numFigures++;
                    }
                }
            }
            int player = (m_activePlayers & 1) == 0;
            int current = gpGameData->m_curMiniFig[player];
            select->SetCurrMiniFig(current < numFigures ? current : 0);
        }
        break;
    }
    case 0x21: {
        m_menuPos = sPoint(0.5f, 0.36f);
        m_text[0]->SetText(0x6d, 0, 0.0f);
        m_text[8]->SetText(0xb2, 0, 0.0f);
        cCarSelect *select = (cCarSelect *)GetMenuItem(eMenuItemCarSelect);
        if (select != 0) {
            int numCars = 0;
            int savedCars = 1;
            int isSubItem = 0;
            int firstCar[5] = { 0, 0, 0, 0, 0 };
            int numWorldCars[5] = { 0, 0, 0, 0, 0 };
            if (gpRaceData->m_gameMode == 4 && gpRaceData->m_world == 0) {
                firstCar[0] = 0x2d;
                numWorldCars[0] = 1;
                savedCars = 0;
                isSubItem = 1;
            } else {
                firstCar[0] = FirstCarsPerWorld[0];
                numWorldCars[0] = NumCarsPerWorld[0];
                firstCar[1] = FirstCarsPerWorld[2];
                numWorldCars[1] = NumCarsPerWorld[2];
                firstCar[2] = FirstCarsPerWorld[3];
                numWorldCars[2] = NumCarsPerWorld[3];
                firstCar[3] = FirstCarsPerWorld[1];
                numWorldCars[3] = NumCarsPerWorld[1];
                firstCar[4] = FirstCarsPerWorld[4];
                numWorldCars[4] = NumCarsPerWorld[4];
            }
            select->Begin(0, sPoint(0.5f, 0.3f), 1.0f, isSubItem, 1, 1);
            select->f1c = 1;
            int j;
            for (i = 0; i < 5; i++) {
                sBrickCreationWrapper **cars = &gTheGameManager.m_secondaryMgr->m_carCreationData[firstCar[i]];
                for (j = 0; j < numWorldCars[i]; j++) {
                    select->AddCar(cars[j]);
                    numCars++;
                }
            }
            if (savedCars) {
                sCarCreationData *car = gpGameData->m_savedCars[0];
                for (i = 0; i < 5 * 8; i++) {
                    select->AddCar(car);
                    car++;
                    numCars++;
                }
                cCarLockData &carLock = gpGameData->m_runtimeCarLock;
                sBrickCreationWrapper **cars = gTheGameManager.m_secondaryMgr->m_carCreationData;
                for (i = 0; i < NumUnlockableCars; i++) {
                    int unlockable = UnlockableCars[i];
                    if (carLock.IsCarUnlocked(unlockable) || cGameManager::IsAllUnlocked()) {
                        select->AddCar(cars[unlockable]);
                        numCars++;
                    }
                }
                if (cGameManager::HasRestoredContent()) {   // port: the seven racers of Xalax and the car of Sandy Bay's bonus game
                    for (i = 38; i < 46; i++) {
                        select->AddCar(cars[i]);
                        numCars++;
                    }
                }
            }
            int player = (m_activePlayers & 1) == 0;
            int current = gpGameData->m_curCar[player];
            if (current >= numCars)
                current = 0;
            select->SetCurrCar(current);
        }
        break;
    }
    case 0x22: {
        m_menuPos = sPoint(0.4f, 0.36f);
        if (gpRaceData->m_mode != 2 || gTheGameManager.m_networkControl->m_netMode != 2)
            m_unk1dc = 1;
        int player = (m_activePlayers & 1) == 0;
        m_text[0]->SetText(gpGameData->m_names[player].name, 0, 0.0f);
        m_text[8]->SetText(0xb7, 0, 0.0f);
        sRacePlayerRecord *record = &gpRaceData->m_players[player];
        cMiniFigSelect *miniFig = (cMiniFigSelect *)GetMenuItem(eMenuItemMiniFigSelect);
        if (miniFig != 0) {
            sPoint position = m_menuPos;
            position.x += 0.125f;
            position.y += 0.09f;
            miniFig->Begin(-1, position, 0.5f, 1, 0, 1);
            miniFig->AddMiniFig(record->m_character);
            miniFig->SetCurrMiniFig(0);
            miniFig->f1c = 1;
        }
        cCarSelect *car = (cCarSelect *)GetMenuItem(eMenuItemCarSelect);
        if (car != 0) {
            sPoint position = m_menuPos;
            position.x -= 0.1f;
            position.y -= 0.06f;
            car->Begin(-1, position, 0.5f, 1, 1, 1);
            car->AddCar(&record->m_carData);
            car->SetCurrCar(0);
            car->f1c = 1;
        }
        cYesNo *yesNo = (cYesNo *)GetMenuItem(eMenuItemYesNo);
        if (yesNo != 0) {
            sPoint position(0.5f, m_menuPos.y + 0.44f);
            yesNo->Begin(0, position, 1, -1, -1, 0xb8, -1, 0.8f, 0, 1);
            yesNo->f1c = 1;
            yesNo->f24 = 1;
        }
        break;
    }
    case 0x23: {
        titleColour = 1;
        m_text[6]->SetText(0x16, 0, 0.0f);
        m_text[0]->SetText(0x17, 0, 0.0f);
        if (gpRaceData->m_mode != 2)        // port: nobody begins the race of the others again
            m_text[1]->SetText(0x18, 0, 0.0f);
        m_text[2]->SetText(8, 0, 0.0f);
        m_text[3]->SetText(9, 0, 0.0f);
        if (gpRaceData->m_storyActive != 0 && gpRaceData->m_gameMode == 7)
            m_text[4]->SetText(0x19, 0, 0.0f);
        int text = 0x239;
        if (gpRaceData->m_gameMode == 3)
            text = 0x33c;
        else if (gpRaceData->m_gameMode == 4)
            text = 0x33b;
        else if (gpRaceData->m_gameMode == 2)
            text = 0x3a3;
        m_text[5]->SetText(text, 0, 0.0f);
        break;
    }
    case 0x24: {
        titleColour = 1;
        m_text[6]->SetText(0x16, 0, 0.0f);
        m_text[0]->SetText(0x17, 0, 0.0f);
        m_text[1]->SetText(8, 0, 0.0f);
        m_text[2]->SetText(9, 0, 0.0f);
        m_text[3]->SetText(0x19, 0, 0.0f);
        int text;
        if (gTheGameManager.m_foyerMgr->m_committed)
            text = 0x247;
        else
            text = 0x23a;
        m_text[5]->SetText(text, 0, 0.0f);
        break;
    }
    case 0x25: {
        titleColour = 1;
        m_text[6]->SetText(0x16, 0, 0.0f);
        m_text[0]->SetText(0x18, 0, 0.0f);
        m_text[7]->SetText(0x1c, 0, 0.0f);
        cYesNo *yesNo = (cYesNo *)GetMenuItem(eMenuItemYesNo);
        if (yesNo != 0) {
            sPoint position = m_menuPos;
            position.y += optionHeight + titleHeight + titleOffset;
            position.y += 0.04f;
            yesNo->Begin(0, position, 0, -1, -1, 0x1b, -1, 0.8f, 0, 1);
            sPoint boundsMin, boundsMax;
            yesNo->GetMenuItemBounds(boundsMin, boundsMax);
            helpTextGap = boundsMax.y - boundsMin.y + 0.08f;
        }
        break;
    }
    case 0x26: {
        titleColour = 1;
        m_text[6]->SetText(0x16, 0, 0.0f);
        m_text[0]->SetText(8, 0, 0.0f);
        m_text[7]->SetText(0x1c, 0, 0.0f);
        cDial *dial = (cDial *)GetMenuItem(eMenuItemDial);
        if (dial != 0) {
            sPoint position = m_menuPos;
            position.y += optionHeight + titleHeight + titleOffset;
            dial->Begin(0, position, gpGameData->m_soundSetting98, 1, 0.0f);
            sPoint boundsMin, boundsMax;
            dial->GetMenuItemBounds(boundsMin, boundsMax);
            helpTextGap = boundsMax.y - boundsMin.y + 0.03f;
        }
        break;
    }
    case 0x27: {
        titleColour = 1;
        m_text[6]->SetText(0x16, 0, 0.0f);
        m_text[0]->SetText(9, 0, 0.0f);
        m_text[7]->SetText(0x1c, 0, 0.0f);
        cDial *dial = (cDial *)GetMenuItem(eMenuItemDial);
        if (dial != 0) {
            sPoint position = m_menuPos;
            position.y += optionHeight + titleHeight + titleOffset;
            dial->Begin(0, position, gpGameData->m_soundSetting9c, 2, 0.0f);
            sPoint boundsMin, boundsMax;
            dial->GetMenuItemBounds(boundsMin, boundsMax);
            helpTextGap = boundsMax.y - boundsMin.y + 0.03f;
        }
        break;
    }
    case 0x28: {
        int text = 0x239;
        if (g_pauseMode.m_active || gTheGameManager.m_secondaryMgr->IsRaceMenuOpen()) {
            titleColour = 1;
            m_text[6]->SetText(0x16, 0, 0.0f);
            switch (gpRaceData->m_gameMode) {
            case 7:
                text = gTheGameManager.m_foyerMgr->m_committed ? 0x247 : 0x23a;
                break;
            case 3:
                text = 0x33c;
                break;
            case 4:
                text = 0x33b;
                break;
            case 2:
                text = 0x3a3;
                break;
            }
        } else if (gpRaceData->m_storyActive != 0) {
            text = 0x23a;
        }
        m_text[0]->SetText(text, 0, 0.0f);
        m_text[7]->SetText(0x1c, 0, 0.0f);
        cYesNo *yesNo = (cYesNo *)GetMenuItem(eMenuItemYesNo);
        if (yesNo != 0) {
            sPoint position = m_menuPos;
            position.y += optionHeight + titleHeight + titleOffset;
            position.y += 0.04f;
            int text1, text2;
            if (text == 0x23a) {
                text1 = 0x348;
                text2 = 0x1b;
            } else {
                text1 = 0x1b;
                text2 = -1;
            }
            yesNo->Begin(0, position, 0, -1, -1, text1, text2, 0.8f, 0, 1);
            sPoint boundsMin, boundsMax;
            yesNo->GetMenuItemBounds(boundsMin, boundsMax);
            helpTextGap = boundsMax.y - boundsMin.y + 0.08f;
        }
        break;
    }
    case 0x2a: {
        if (GetRootMenuType() == 0x2d)
            m_menuPos = SparkyFoyerMenuPos;
        else
            m_menuPos = sPoint(0.5f, 0.45f);
        int text;
        if (m_saveLoadState == 2)
            text = 0x340;
        else if (m_saveLoadState == 1)
            text = 0x83;
        else
            text = 0x19;
        m_text[0]->SetText(text, 0, 0.0f);
        int item;
        if (gTheGameManager.m_gameMode)
            item = 7;
        else
            item = 8;
        m_text[item]->SetText(0x1c, 0, 0.0f);
        cYesNo *yesNo = (cYesNo *)GetMenuItem(eMenuItemYesNo);
        if (yesNo != 0) {
            sPoint position = m_menuPos;
            position.y += optionHeight + titleHeight + titleOffset;
            position.y += 0.06f;
            yesNo->Begin(0, position, 0, -1, -1, 0x1b, -1, 0.8f, 0, 1);
            sPoint boundsMin, boundsMax;
            yesNo->GetMenuItemBounds(boundsMin, boundsMax);
            helpTextGap = boundsMax.y - boundsMin.y + 0.08f;
        }
        break;
    }
    case 0x2b: {
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[0]->SetText(0x83, 0, 0.0f);
        cYesNo *yesNo = (cYesNo *)GetMenuItem(eMenuItemYesNo);
        if (yesNo != 0) {
            sPoint position = m_menuPos;
            position.y += titleHeight + titleOffset;
            position.y += 0.08f;
            yesNo->Begin(0, position, 0, -1, -1, -1, -1, 0.8f, 0, 1);
        }
        break;
    }
    case 0x29: {
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 1;
        int text = 0x63;
        if (gpRaceData->m_gameMode == 4)
            text = 0x39a;
        else if (gpRaceData->m_gameMode == 3)
            text = 0x39b;
        m_text[6]->SetText(text, 0, 0.0f);
        if (gpRaceData->m_storyActive != 0) {
            m_text[0]->SetText(0x14c, 0, 0.0f);
            if (gpRaceData->m_world != 0)
                m_text[3]->SetText(0x23b, 0, 0.0f);
        }
        if (gpRaceData->m_gameMode == 2) {
            if (gpRaceData->m_leagueRace < gpRaceData->m_numLeagueRaces)
                m_text[0]->SetText(0x13f, 0, 0.0f);
            cPostRaceInfo *info = (cPostRaceInfo *)GetMenuItem(eMenuItemPostRaceInfo);
            if (info != 0) {
                sPoint position = m_menuPos;
                position.y += optionHeight * 3.0f + titleHeight + titleOffset;
                position.y += 0.1f;
                info->Begin(-1, position);
                info->f1c = 1;
                info->f24 = 1;
            }
        } else {
            // The three modes have the same text.
            switch (gpRaceData->m_gameMode) {
            case 3:
                text = 0x238;
                break;
            case 4:
                text = 0x238;
                break;
            default:
                text = 0x238;
                break;
            }
            m_text[1]->SetText(text, 0, 0.0f);
        }
        if (gpRaceData->m_gameMode != 3 && gpRaceData->m_gameMode != 4 && gpRaceData->m_mode != 2)
            if (g_controlInterface->ReplayAllowed())
                m_text[2]->SetText(0x62, 0, 0.0f);
        text = 7;
        if (gpRaceData->m_storyActive != 0)
            text = 0x23a;
        else if (gpRaceData->m_gameMode == 4)
            text = 0x33b;
        m_text[5]->SetText(text, 0, 0.0f);
        break;
    }
    case 0x2d:
        m_menuPos = SparkyFoyerMenuPos;
        m_text[0]->SetText(0x17, 0, 0.0f);
        m_text[1]->SetText(0x19, 0, 0.0f);
        m_text[2]->SetText(0x23b, 0, 0.0f);
        break;
    case 0x2e: {
        m_menuPos = sPoint(0.5f, 0.5f);
        m_text[0]->SetText(0x19, 0, 0.0f);
        cYesNo *yesNo = (cYesNo *)GetMenuItem(eMenuItemYesNo);
        if (yesNo != 0) {
            sPoint position = m_menuPos;
            position.y += titleHeight + titleOffset;
            position.y += 0.06f;
            yesNo->Begin(0, position, 0, -1, -1, -1, -1, 0.8f, 0, 1);
        }
        break;
    }
    case 0x2f:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 1;
        m_text[6]->SetText(0x14e, 0, 0.0f);
        m_text[0]->SetText(0x86, 0, 0.0f);
        m_text[1]->SetText(0x87, 0, 0.0f);
        m_text[2]->SetText(0x85, 0, 0.0f);
        m_text[3]->SetText(0x88, 0, 0.0f);
        break;
    case MENU_PORT:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText((const unsigned short *)GetPortTitle(), 0, 0.0f);
        for (i = 0; i < PORT_PAGES; i++)
            m_text[i]->SetText((const unsigned short *)GetPortPageTitle((ePortPage)i), 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        break;
    case MENU_PORT_PAGES + PORT_PAGE_PICTURE:
    case MENU_PORT_PAGES + PORT_PAGE_SCREEN:
    case MENU_PORT_PAGES + PORT_PAGE_GAME:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        CreatePortPage(type - MENU_PORT_PAGES);
        break;
    case MENU_GARAGE:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText((const unsigned short *)GetGarageText(GARAGE_TITLE), 0, 0.0f);
        m_text[0]->SetText(0x6e, 0, 0.0f);
        m_text[1]->SetText(0x6d, 0, 0.0f);
        m_text[2]->SetText((const unsigned short *)GetGarageText(GARAGE_BUILD_RACER), 0, 0.0f);
        m_text[3]->SetText((const unsigned short *)GetGarageText(GARAGE_BUILD_CAR), 0, 0.0f);
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        break;
    case MENU_RACE_OPTIONS:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 0;
        m_text[6]->SetText((const unsigned short *)GetRaceOptionsTitle(), 0, 0.0f);
        for (i = 0; i < RACE_OPTIONS; i++) {
            ShowRaceOption(i, 0);
            m_optionDisabled[i] = !gTheGameManager.m_networkControl->HasRaceOption((eRaceOption)i);
        }
        m_text[5]->SetText(6, 0, 0.0f);
        m_text[8]->SetText(0xa8, 0, 0.0f);
        break;
    case 0x30:
        m_menuPos = sPoint(0.5f, 0.5f);
        titleColour = 1;
        m_text[6]->SetText(0x1da, 0, 0.0f);
        m_text[0]->SetText(0x1db, 0, 0.0f);
        m_text[1]->SetText(0x1dc, 0, 0.0f);
        m_text[2]->SetText(0x1dd, 0, 0.0f);
        break;
    }

    FindNumMenuOptions();
    for (i = 0; i < 5; i++) {
        if (m_optionDisabled[i])
            m_text[i]->SetColour(GreyedOutColour);
        else
            m_text[i]->SetColour(cBGRA(0xffffffff));
    }
    for (i = 0; i < m_moreLines; i++) {         // port
        m_text[FIRST_MORE_ITEM + i]->SetColour(m_moreDisabled[i] ? GreyedOutColour : cBGRA(0xffffffff));
        m_text[FIRST_MORE_ITEM + i]->SetScale(1.0f);
    }
    titleOffset -= (float)m_moreLines * optionHeight * 0.5f;
    // Port: with all lines in use the frame would lie on the logo and on the help at the bottom.
    const bool isFull = m_moreLines == MOST_LINES - LINES_OF_RETAIL;
    const float lineHeight = isFull ? optionHeight * 0.84f : optionHeight;
    if (isFull)
        titleOffset += optionHeight * 0.3f;

    // Start on the wanted option, or on the next one that is open.
    if (m_numMenuOptions != 0) {
        int item = option;
        if (!IsOptionValid(item)) {
            do {
                item++;
                if (item > 5)
                    item = 0;
            } while (item != option && !IsOptionValid(item));
        }
        option = item;
    }
    m_stack[m_depth - 1].item = option;
    HighlightItem(m_stack[m_depth - 1].item, 1);

    if (gTheGameManager.m_secondaryMgr->IsRaceMenuOpen() && m_text[6]->text[0] != 0)     // port: nothing is paused
        m_text[6]->SetText((const unsigned short *)GetRaceMenuTitle(), 0, 0.0f);
    sPoint position = m_menuPos;
    position.y += titleOffset;
    m_text[6]->SetScale(titleScale);
    m_text[6]->SetPosition(position, 1);
    if (titleColour >= 0)
        m_text[6]->SetColour(MenuTitleColours[titleColour]);
    position.y += titleHeight;
    for (i = 0; i < 5; i++) {
        if (m_text[i]->text[0] != 0) {
            m_text[i]->SetPosition(position, 1);
            position.y += lineHeight;
        }
    }
    for (i = 0; i < m_moreLines; i++) {         // port
        m_text[FIRST_MORE_ITEM + i]->SetPosition(position, 1);
        position.y += lineHeight;
    }
    m_text[5]->SetPosition(position, 1);
    position.y += helpTextGap;
    m_text[7]->SetScale(helpTextInScale);
    m_text[7]->SetPosition(position, 1);
    m_text[8]->SetScale(helpTextOutScale);
    m_text[8]->SetPosition(helpTextOutPos, 1);
    FindMenuBounds();
    UpdateMenuTab(1);
}


#include "FloatToInt.h"
#include "Camera.h"   // g_screenSize

// cMenuManager::SaveMenuData()  (OG 0x00422710, 0x3c1 bytes, then the two jump tables; PS2 0x0029f600) -- store what
// the widgets of the current page say: options into the game data, selections into the race data as well.
void cMenuManager::SaveMenuData()
{
    switch (m_stack[m_depth - 1].type) {
    case 0x0b: {
        const int (*languages)[2] = cApplication::GetApp()->IsNTSCBuild() ? LanguageTableNTSC : LanguageTablePAL;
        int language = languages[GetStringValue(0)][0];
        if (language != gpGameData->m_language) {
            gpGameData->m_language = language;
            gTheGameManager.m_secondaryMgr->SetNewLanguage(language);
        }
        break;
    }
    case 0x0c:
        gpGameData->m_iA4 = GetOnOffValue(0);
        break;
    case 0x0a: {
        int racers = FloatToInt(GetSliderValue(0) * 9.0f) + 1;
        int option210 = FloatToInt(GetSliderValue(1) * 9.0f) + 1;
        int option214 = FloatToInt(GetSliderValue(2) * 4.0f) + 1;
        int changed = 0;
        if (racers != gpGameData->m_numRacersSetting || option210 != gpGameData->m_i210 || option214 != gpGameData->m_i214) {
            gpGameData->m_numRacersSetting = racers;
            changed = 1;
            gpGameData->m_i210 = option210;
            gpGameData->m_i214 = option214;
            cGameManager::GraphicsSettings(1);
        }
        int numReses = gTheGameManager.m_secondaryMgr->m_numScreenReses;
        if (numReses > 1) {
            int index = FloatToInt(GetSliderValue(3) * (float)(numReses - 1));
            sScreenResStore *res = &gTheGameManager.m_secondaryMgr->m_screenReses[index];
            sScreenResStore current;
            current.width = g_screenSize->w;
            current.height = g_screenSize->h;
            current.depth = g_screenSize->depth;
            if (res->width != current.width || res->height != current.height || res->depth != current.depth) {
                if (gTheGameManager.m_secondaryMgr->SetScreenResolution(*res) != 0)
                    changed = 1;
            }
        }
        if (changed != 0) {
            gpGameData->m_i218 = 0;
            gpGameData->_unk21c = 0;
        }
        break;
    }
    case 0x0d:
        gpGameData->m_soundSetting9c = GetDialValue(0);
        break;
    case 0x0e:
        gpGameData->m_soundSetting98 = GetDialValue(0);
        break;
    case 0x0f: {
        int quality = GetStringValue(0);
        if (quality != gpGameData->m_soundQuality) {
            gpGameData->m_soundQuality = quality;
            gTheGameManager.m_secondaryMgr->SetSoundQuality();
            gTheGameManager.PlayMusic(0, 1);
        }
        break;
    }
    case 0x12: {
        int player = (m_activePlayers & 1) == 0;
        gpGameData->m_playerFlagA8[player] = GetOnOffValue(0);
        break;
    }
    case 0x1d: {
        int laps = GetNumberValue(0);
        if (gpRaceData->m_gameMode == 2)
            gpRaceData->m_leagueLaps[gpRaceData->m_leagueRace] = laps;
        else
            gpGameData->m_laps[gpRaceData->m_world][gpRaceData->m_track - 1] = laps;
        break;
    }
    case 0x20: {
        int player = (m_activePlayers & 1) == 0;
        sRacePlayerRecord *record = &gpRaceData->m_players[player];
        gpGameData->m_curMiniFig[player] = GetMiniFigInfo(0, record->m_character);
        if (record->m_character.face < 5)
            record->m_characterId = 1;
        else
            record->m_characterId = 0;
        break;
    }
    case 0x21: {
        int player = (m_activePlayers & 1) == 0;
        sRacePlayerRecord *record = &gpRaceData->m_players[player];
        int car = GetCCData(0, (sBrickCreationWrapper &)record->m_carData);
        if (gpRaceData->m_gameMode != 4 || gpRaceData->m_world != 0)
            gpGameData->m_curCar[player] = car;
        break;
    }
    case 0x26:
        gpGameData->m_soundSetting98 = GetDialValue(0);
        break;
    case 0x27:
        gpGameData->m_soundSetting9c = GetDialValue(0);
        break;
    }
}
