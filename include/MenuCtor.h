// cMenuManager, OBJECT SIDE (Menu.cpp) — PC reconstruction. Byte-match target.
// PC primary vtable 0x005302fc. Object size 0x2b4.
//
// WHY THIS HEADER EXISTS, AND WHY IT IS NOT include/Menu.h (t1233)
// ----------------------------------------------------------------
// These five bodies were reconstructed as cBonusAIObject in include/BonusAIObject.h +
// src/bonusgame/BonusgameAI.cpp, and four of them were byte-DONE with green goldens. They are
// cMenuManager's. THREE INDEPENDENT ANCHORS, any one of which would settle it:
//
//   1. THE OTHER CLASS'S VTABLE DOES NOT POINT HERE. cBonusAIObject's vtable is 0x00531fd4 and its
//      slot 0 is 0x00454d40, slot 4 is 0x00455d60, slot 7 is 0x004a2fe0 (cObject::ShutDownObject —
//      it does not override it at all). Only 0x005302fc holds 0x0041c400 / 0x0041c430 / 0x0041c4d0
//      at those slots. The ONE body the two classes really share is GetObjectSize 0x0041c3f0, an
//      ICF fold: both objects are 0x2b4, so `mov eax,0x2b4; ret` folded — and it sits at SLOT 20 in
//      cMenuManager's layout and SLOT 21 in cBonusAIObject's.
//
//   2. AN EIGHT-LONG ORDER-PRESERVING RUN against LR2.MAP's Menu.cpp .text order:
//        PC  0x0041c310 ct / 0x0041c420 dt / 0x0041c430 Init / 0x0041c4d0 ShutDown /
//            0x0041c500 ModeInitialise / 0x0041c680 ModeShutDown / 0x0041c6d0 FixUpFonts /
//            0x0041c710 CreateMenuItems
//        PS2 0x296580     / 0x2966B0     / 0x296710      / 0x2967E0            /
//            0x296840                    / 0x296A40                / 0x296AB0            / 0x296B50
//      The last four are independently rowed and implemented in src/menu/Menu.cpp.
//
//   3. THE FIELD LAYOUT AGREES WITH THE MENU VIEW. src/menu/Menu.cpp's own TU-local view names
//      fields at +0x254 (five text lines), +0x268 (overlay), +0x278/+0x288/+0x28c (menu items) and
//      +0x2b0 — every one inside 0x2b4 — and InitialiseObject below fills FOURTEEN cTextString handles at
//      +0x230. A bonus-game AI chaser owning fourteen text strings never made sense.
//
// ⛔ HOW IT WENT WRONG: the class was located from "the unique GetObjectSize leaf `mov eax,0x2b4;
// ret` @0x0041c3f0". That leaf is not unique to a class — it is the ICF fold of two classes that
// happen to share an object size, and BonusAIObject.h's own header note said so ("a second
// size-0x2b4 sibling vtable 0x00531fd8 ICF-shares the slot-20 leaf") without drawing the
// conclusion. A FOLDED LEAF IS THE ONE ADDRESS THAT CANNOT NAME A CLASS.
//
// TWO TUs, ONE CLASS (raw cleanup 27.11.2026): src/menu/Menu.cpp used to carry its own flat,
// non-polymorphic TU-local `struct cMenuManager` addressed through an F(offset) macro. It now includes
// this header; the full layout below (cObject base + named members) is the only definition, and every
// Menu.cpp golden passed unchanged against it. The five object-side bodies stay in MenuCtor.cpp — the
// same split convention as FoyerCtor.cpp, NPCTextCtor.cpp, RaceControlCtor.cpp, WeaponsManagerCtor.cpp
// and LayerManagerCtor.cpp, and they are the HEAD of Menu.cpp's .obj.

#ifndef MENUCTOR_H
#define MENUCTOR_H
// LR2.MAP StartMenu__17cSecondaryManagerF9eMenuType. The values are not attested, so the methods still take int.
enum eMenuType { eMenuType_unreconstructed };
enum eMenuControllers { eMenuControllers_unreconstructed };

#include "PortOptionTexts.h"
const int MENU_RACE_OPTIONS = 0x31;      // port: a page after the last one of retail
const int MENU_PORT = 0x32;              // port: what it adds, see PortOptions.h; behind it one page for each ePortPage
const int MENU_PORT_PAGES = 0x33;
const int MENU_GARAGE = MENU_PORT_PAGES + PORT_PAGES;      // port: "Garage", from the lobby

// The front end's menu or the pause menu. Type from LR2.MAP (9eMenuMode), values from CreateMenuItems 0x0041c710; value names [inferred].
enum eMenuMode {
    eMenuModeFrontEnd,
    eMenuModePause
};

// The kinds of menu item, each with its first slot in cMenuManager::m_items. The type is LR2.MAP's (10eMenuItems), the values are the
// cases of GetMenuItem 0x00420c80; the value names are [inferred] from the class in the slot (sliders have four, lobby details three).
enum eMenuItems {
    eMenuItemDial = 0,
    eMenuItemYesNo = 1,
    eMenuItemPostRaceInfo = 2,
    eMenuItemSlider = 3,
    eMenuItemOnOff = 7,
    eMenuItemNumberSelect = 8,
    eMenuItemStringSelect = 9,
    eMenuItemMiniFigSelect = 10,
    eMenuItemCarSelect = 11,
    eMenuItemNameEntry = 12,
    eMenuItemControllerConfig = 13,
    eMenuItemLobbyDetails = 14,
    eMenuItemLeagueTracks = 17
};

#include "PortOptionTexts.h"
#include "LayoutCheck.h"

#include "Object.h"                          // cObject spine base (0x58, polymorphic)
#include "Point.h"                           // sPoint (value type in member signatures + m_menuPos)
#include "NetworkTexts.h"                    // eNetworkNotice

struct cTextString;        // Overlay.h
struct cOverlay;           // Overlay.h
struct cMenuItem;          // menu widget base (Menu Items.cpp) -- MenuItems.h
struct cYesNo;             // the yes/no sub-menu widget (Menu Items.cpp) -- MenuItems.h
struct sEdgeControlData;   // EdgeControlData.h
struct sBrickCreationWrapper;   // RaceData.h

// One menu-stack record (0x14 bytes). LAYOUT FROM THE BYTES: PushMenu 0x0041dbf0 writes the five dwords
// at this+0x58+depth*0x14 (+0 type, +4 controller, +8 root flag, +0xc = 0, +0x10 active players), and
// every other reader indexes the same records relative to depth: GetParentMenuType 0x004231d0 compares
// [depth-1].controller with [depth-2].controller, GetRootMenuType 0x00423230 walks down to the first
// record whose +8 is set, SelectMenuItem 0x00420d30 switches on [depth-1].type and [depth-1].item.
// Field NAMES are role-descriptive (the PS2 build carries no member names).
struct sMenuStackEntry {
    int type;            // +0x00 eMenuType
    int controller;      // +0x04 eMenuControllers (ctrl -1 on push inherits the parent's)
    int isRoot;          // +0x08 StartMenu pushes 1; ClearMenuStack pops until a root record
    int item;            // +0x0c the highlighted item of that menu (cleared on push)
    int activePlayers;   // +0x10 SetActivePlayers / PushMenu carry the player mask here
};

// cMenuManager. Size 0x2b4 (GetObjectSize 0x0041c3f0 `mov eax,2b4h`). ONE class definition for both
// TUs of the Menu.cpp compiland: src/menu/MenuCtor.cpp (ctor/dtor/InitialiseObject/ShutDownObject) and
// src/menu/Menu.cpp (the menu logic). Every member below is touched by at least one byte-matched body of
// those two TUs; the offset is the one the bytes use. The only fillers (pad210, pad220) are dwords no
// function of either TU reads or writes.
// The spawn record (PS2 __ct__12cMenuManagerFP16sInitMenuManager). Handed straight to the cObject base ctor,
// so it is (or begins with) an sInitCObject; the ctor reads no own field.
struct sInitMenuManager : sInitCObject {
    sInitMenuManager(const sInitCObject &base) : sInitCObject(base) {}
};

struct cMenuManager : cObject {
    sMenuStackEntry m_stack[16];             // +0x058..0x197  menu stack (16 * 0x14 ends exactly at depth)
    int        m_depth;                      // +0x198  number of live stack records
    int        m_currentMenu;                // +0x19c  menu type the page was built for (UpdateMenuFade)
    int        m_nextMenu;                   // +0x1a0  menu type to build next (-1 = none)
    int        m_selection;                  // +0x1a4  reset to 0 by StartMenu / RestartMenu
    int        m_fadePhase;                  // +0x1a8  0 idle, 1 fading out, 2 fading in
    float      m_fadeTime;                   // +0x1ac  fade accumulator (seconds)
    sPoint     m_menuPos;                    // +0x1b0  menu anchor (CreateMenu)
    sPoint     m_menuMin;                    // +0x1b8  menu bounds (LR2.MAP GetMenuBounds(sPoint&,sPoint&);
    sPoint     m_menuMax;                    // +0x1c0   UpdateMenuTab adds MenuTabOffset to them as floats)
    sPoint     m_tabMin;                     // +0x1c8  tab bounds (LR2.MAP GetMenuTabBounds(sPoint&,sPoint&);
    sPoint     m_tabMax;                     // +0x1d0   UpdateMenuTab grows them by the widest tab)
    int        m_pendingAction;              // +0x1d8  returned once by UpdateMenuFade, then cleared
    int        m_unk1dc;                     // +0x1dc  CreateMenu flag (role not attested)
    unsigned   m_controlFlags;               // +0x1e0  bit0 controls inactive, bit1 wait for key press
    int        m_yesNoDirty;                 // +0x1e4  latched by StartYesNoSubMenu
    int        m_canCancel;                  // +0x1e8  CanCancelMenu gate
    int        m_unk1ec;                     // +0x1ec  CreateMenu flag (role not attested)
    int        m_optionDisabled[5];          // +0x1f0  per-option disable (IsOptionValid, options 0..4)
    int        m_saveLoadState;              // +0x204  NotifyLoadSaveHasFinished dispatch
    int        m_yesNoActive;                // +0x208  a yes/no sub-menu is up
    cYesNo    *m_yesNo;                      // +0x20c  the owned cYesNo sub-menu widget
    int        m_lastYesNoResult;            // +0x210  [inferred] read by cSecondaryManager::GetLastYesNoSubMenuResult
    int        m_unk214;                     // +0x214  SelectMenuItem state (0/1/2; role not attested)
    int        m_activePlayers;              // +0x218
    int        m_nextActivePlayers;          // +0x21c  one-shot override for the next PushMenu
    sPoint     m_cursor;                     // +0x220  mouse cursor position at the last look [name inferred]
    int        m_highlight;                  // +0x228  CreateMenu resets to -1
    int        m_numMenuOptions;             // +0x22c  FindNumMenuOptions
    union {
        struct cTextString *handles[14];     // +0x230..0x267  text strings, view of MenuCtor.cpp [inferred]
        cTextString *m_text[14];             //  the same 14 owned cTextString* (InitialiseObject fills
                                             //  them from GetTextString); [9..13] are the five text lines
    };
    cOverlay  *m_overlay;                    // +0x268  scrolling menu overlay
    // Base +0x26c / stride 4 / 18 slots: GetMenuItem 0x00420c80 `lea edx,[ecx+eax*4+26Ch]`, jump table of
    // 18 entries; +0x26c + 18*4 = +0x2b4 closes the object. Slot 17 (+0x2b0) is the last widget.
    cMenuItem *m_items[18];                  // +0x26c..0x2b3
    // Port: a page has room for five lines and the way back. One with more takes the texts of the box beside the menu, which it must not have then:
    // the lines are the items 0 to 4, then 9 to 13, then 5.
    int        m_moreLines, m_moreDisabled[5];
    int        m_hasNewBounds;              // port: the same page again, but of another size
    cTextString *m_preparing = nullptr;     // port: how far the renderer is with its shaders, at the bottom right
    int        m_preparedPercent = 100;
    void       ShowPreparing();
    int       &Disabled(int line) { return line < 5 ? m_optionDisabled[line] : m_moreDisabled[line - 5]; }

    cMenuManager(sInitMenuManager *init);    // 0x0041c310 (PS2 __ct__12cMenuManagerFP16sInitMenuManager 0x296580)
    // --- virtual table, exact PC slot order (cObject supplies slots 0..3) ---
    virtual ~cMenuManager();                 // slot 0  (dtor 0x0041c420 = PS2 0x2966b0, ??_G 0x0041c400)
    // SLOT METHODS USE cObject's PLACEHOLDER NAMES: cObject owns slots 0..19, so these must OVERRIDE
    // InitialiseObject/ShutDownObject rather than declare new virtuals — otherwise they land at slot 20+ and every
    // vcall through the class shifts. The attested names are kept in the comments.
    virtual void InitialiseObject();                 // slot 4  = InitialiseObject 0x0041c430 (PS2 0x296710)
    virtual void ShutDownObject();                 // slot 7  = ShutDownObject   0x0041c4d0 (PS2 0x2967e0)
    virtual int  GetObjectSize() { return 0x2b4; }            // slot 20 (0x0041c3f0; ret 0x2b4) — ICF-FOLDED with
                                             //  cBonusAIObject's, which reaches it at ITS slot 21.

    // --- menu logic (src/menu/Menu.cpp; non-virtual) ---
    void HighlightItem(int index, int selected);   // 0x004235a0 (PS2 0x002a0750)
    void FindMenuBounds();                   // 0x00423260
    void UpdateMenuTab(int which);           // 0x0041d1e0 (PS2 0x00297af0)
    // 0x0041d360 (PS2 SetUpMenuTab__12cMenuManagerFi9eMenuTypeiRC6sPointR6sPoint); eMenuType carried as int
    void SetUpMenuTab(int selected, int menuType, int tab, const sPoint &pos, sPoint &size);
    void SetMenuClipWindow(const sPoint &mn, const sPoint &mx);  // 0x004236a0 (PS2 0x002a0900)
    cMenuItem *GetMenuItem(eMenuItems kind);  // 0x00420c80 (PS2 0x0029bd40) the first free item of a kind
    void SetActivePlayers(int v);            // 0x00422fd0
    void SetNextActivePlayers(int v);        // 0x00422ff0
    void FindNumMenuOptions();               // 0x00423060
    int  GetParentMenuType();                // 0x004231d0
    int  GetMenuBounds(sPoint &mn, sPoint &mx);      // 0x00423090 (LR2.MAP)
    void GetMenuTabBounds(sPoint &mn, sPoint &mx);   // 0x004230d0 (LR2.MAP)
    int  IsOptionValid(int i);               // 0x00423020
    int  GetGrannyMenuType();                // 0x00423200
    int  GetRootMenuType();                  // 0x00423230
    void ClearMenuStack();                   // 0x0041dd30 (PS2 0x298a80)
    float GetDialValue(int key);             // 0x00423770
    float GetSliderValue(int key);           // 0x004237a0
    int  CanCancelMenu();                    // 0x0041de40
    int  GetOnOffValue(int key);             // 0x004237e0 (PS2 0x2a0ae0)
    int  GetYesNoValue(int key);             // 0x00423810 (PS2 0x2a0b20)
    int  GetNumberValue(int key);            // 0x00423840 (PS2 0x2a0b60)
    int  GetStringValue(int key);            // 0x00423870 (PS2 0x2a0ba0)
    float FindMenuMaxStringWidth(float a, float b);  // 0x00423540
    // DEAD-THIS member: the caller at 0x00416c48 loads ecx = g_menuManager, which proves __thiscall.
    float GetMaxTrackNameWidth(int which, cTextString *text);   // 0x00423100 (PS2 0x2a0200)
    void SetTabClipWindow(const sPoint &mn, const sPoint &mx);  // 0x00423710
    void RemoveMenu(int p2);               // 0x00420be0
    void CreateMenu(int type, int arg);      // 0x0041dec0
    // 0x0041caf0 (PS2 0x00297210 UpdateMenu__12cMenuManagerFf16eMenuControllersP16sEdgeControlDataP18cSecondaryControls)
    int  UpdateMenu(float dt, int controllers, sEdgeControlData *control, struct cSecondaryControls *secondary);
    int  GetCurrentItem() { return m_depth == 0 ? -1 : m_stack[m_depth - 1].item; }   // [inferred], inline
    int  UpdateMenuFade(float dt);           // 0x0041d100 (PS2 0x002979d0)
    void SetControlsActive(int p2);          // 0x00422f50
    void SetUpNetworkSessionsMenu();         // 0x00422d60
    void LeaveNetworkPage();                 // port
    bool IsInLobby() const;                  // port: on its page, or on one that was opened from there
    bool CloseLobbyPages();                  // port: back to the lobby without a choice; also out of a builder
    void ChooseTrackInLobby();               // port
    void FinishTrackInLobby();               // port
    void ShowNetworkNotice(eNetworkNotice notice);   // port
    void ShowRaceOption(int item, int flags);     // port
    void ChangeRaceOption(int step);              // port
    void ShowGameLock(int isOpen);           // port
    int  GetPortPage() const { return m_currentMenu >= MENU_PORT_PAGES && m_currentMenu < MENU_PORT_PAGES + PORT_PAGES ? m_currentMenu - MENU_PORT_PAGES : -1; }     // port
    void CreatePortPage(int page);           // port
    void ChangePortOption(int step);              // port
    void UpdateDynamicMenuOptions(const sEdgeControlData &edge);  // 0x00422c60 (PS2 0x0029fb40)
    int  UpdateLeftRightMenuItems(const sEdgeControlData &edge, int &flagOut, int &valueOut);  // 0x00422b30
    void SetWaitForKeyPress(int p2);         // 0x00422fa0 (PS2 0x002A0000)
    void FinishMenu(int a);                  // 0x0041de70 (PS2 0x298bc0)
    void FixUpFonts();                       // 0x0041c6d0 (PS2 0x00296ab0)
    void ModeInitialise(eMenuMode mode);           // 0x0041c500 (PS2 0x00296840)
    void ModeShutDown(eMenuMode mode);             // 0x0041c680 (PS2 0x00296a40)
    int  SelectMenuItem();                   // 0x00420d30 (PS2 0x0029be40)
    void PushMenu(int type, int ctrl, int a);              // 0x0041dbf0
    void PlayMenuSound(int s);                             // 0x00423000
    void StartYesNoSubMenu(const sPoint &pos, int, int, int, int, int); // 0x00423640
    void PopMenu(int a, int b);                            // 0x0041dcc0
    void FinishMenuMode(int a);                            // 0x0041dd80
    void StartMenu(int type, int ctrl);                    // 0x0041dd50 (PS2 0x298ac0)
    void RestartMenu(int ctrl, int type);                  // 0x0041ddb0
    int  GetNameEntryString(int a, unsigned short **out);  // 0x00423940
    int  GetControllerConfigMapping(int a, struct sLegoControllerMappings &out);  // 0x00423980 (PS2 ...FiR23sLegoControllerMappings)
    // The one player whose menu this is: 0 if player 1 is among the active players, else 1. Name [inferred]; expanded in
    // cMenuBox::GetNextMenuType 0x00418fe4.
    int  GetActivePlayer() const { return ~m_activePlayers & 1; }
    int  GetMiniFigInfo(int key, struct sCharacterInfo &info);  // 0x004238a0 (PS2 ...FiR14sCharacterInfo)
    int  GetCCData(int key, sBrickCreationWrapper &out);               // 0x004238e0
    void SaveMenuData();                                   // 0x00422710
    void NotifyLoadSaveHasFinished(int result);            // 0x00422620
    void CreateMenuItems(eMenuMode mode);          // 0x0041c710 (PS2 0x00296b50)
    void DestroyMenuItems(eMenuMode mode);         // 0x0041c730 (PS2 0x00296b90)
    void CreateUbiquitousMenuItems();        // 0x0041c750 (PS2 0x00296bd0)
    void CreateSecondaryOnlyMenuItems();     // 0x0041c890 (PS2 0x00296df0)
    void DestroyUbiquitousMenuItems();       // 0x0041c810 (PS2 0x00296d40)
    void DestroySecondaryOnlyMenuItems();    // 0x0041cab0 (PS2 0x00297160)
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded; PS2 0x002a0e00)
    const sPoint &GetMenuPos();                                         // LR2.MAP, unused; return type [inferred]
    void StartNewRootMenu(int /*eMenuType*/);                           // LR2.MAP, unused; return type [inferred]
};

// Compile-time layout pins (no code emitted).
LR2_CHECK((unsigned)&((cMenuManager *)0)->m_moreLines == 0x2b4);     // the end in retail
LR2_CHECK(sizeof(sMenuStackEntry) == 0x14);

#endif // MENUCTOR_H
