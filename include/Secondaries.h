#ifndef LR2_SECONDARIES_H
#define LR2_SECONDARIES_H

struct sPoint;
#include "Object.h"   // cObject::RealDtor 0x004a2ed0 (the real base destructor body)
#include "FileName.h"  // sFileName m_videoToPlay @+0x90 (PS2 ctor __ct__9sFileNameFv(this+0x90))
#include "NVRsystem.h" // cNVRInterface::sResource (pNVRResource)

// cSecondaryManager — the cObject-derived "secondary objects" manager singleton (g_menuManager
// @0x00554470, size 0x4f8). PS2 oracle: Secondaries.cpp (ctor/dtor/InitialiseObject/ShutDownObject/
// LoadSounds + the accessors below). `: cObject` since 2026-12-04 (was FLAT with a hand vtable store in a
// RealDtor stand-in): the OG dtor 0x00427090 is exactly `mov [ecx],0x5304e0; jmp ~cObject 0x004a2ed0`, the
// compiler's output for an empty ~cSecondaryManager() on a real cObject base, and ??_G 0x00427070 is the
// compiler-emitted scalar deleting dtor (vtable slot 0).
//
// SPINE HEADER: previously defined 3x — the owner method view (Secondaries.cpp), a partial view with
// m_state@+0x58 (events/ScriptedEventList.cpp), and a thin StartMenu view (BonusGames.h). Unified as
// the union. Names/addresses LR2.MAP-attested.
struct cAmbientLight;
struct cLegoMiniFig;
struct cDirectionalLight;
struct cCamera;
class  cCarBuilderManager;          // CarBuilderManager.h (declared `class` there)
struct cCharacterBuilderManager;
struct cSecondaryControls;
struct cMouseControl;      // MouseControl.h (@+0x7c)
struct cSecondaryBackGroundManager;
struct cMenuBoxManager;
struct cCircularThing;
struct cMessageBox;
struct cLegoCheatDetector;
struct sBrickCreationWrapper;
struct cLegoRacer;
struct cSoundEffect;   // SoundEffect.h

// The spawn record (LR2.MAP __ct__17cSecondaryManagerFP21sInitSecondaryManager). Only the sInitCObject part
// exists: the PS2 caller cGameManager::InitialiseObject 0x002b5ef0 copies 13 dwords and the ctor hands the
// record straight to cObject (discovery docs/ai/discovery/Secondaries.md s1). Converting ctor [inferred],
// same form as sInitRaceManager.
struct sInitSecondaryManager : sInitCObject {
    sInitSecondaryManager(const sInitCObject &base) : sInitCObject(base) {}
};

// [inferred] one entry of the screen-resolution table at +0x264 (PS2 FindAndStoreAvailableScreenReses
// 0x2a7670: stride 0xc, cap 0x32, depth 16/32). Type name from cSecondaryManager::SetScreenResolution(const sScreenResStore &).
struct sScreenResStore {
    int width;
    int height;
    int depth;

    // Name [inferred]: cMenuManager::CreateMenu looks for the current mode in the sorted table (0x0041e84f).
    int operator<(const sScreenResStore &other) const
    {
        return width < other.width
            || (width == other.width && (height < other.height || (height == other.height && depth < other.depth)));
    }
};

struct cSecondaryManager : cObject {
    cSecondaryManager(sInitSecondaryManager *init);   // 0x00426f20 (PS2 0x002a0e20): cObject(9, init, 0) + 7 mem-inits
    ~cSecondaryManager();      // 0x00427090 (virtual via ~cObject; ??_G 0x00427070 compiler-emitted)
    // Virtual overrides (vtable 0x005304e0 = PS2 0x0039c7f0, 21 slots; discovery Secondaries.md "Class model").
    // ReInitialisable / GetObjectSize are LR2.MAP (func,multidef) = header inlines.
    virtual int  ReInitialisable() { return 0; }      // slot 5  (ICF stub 0x00403910; PS2 0x2a7a80)
    int  UpdateObject(float dt);                      // slot 6  0x00427a00 (PS2 0x2a1f70)
    void ShutDownObject();                            // slot 7  0x00427480 (PS2 0x2a16d0) [declared-only]
    virtual int  GetObjectSize() { return 0x4f8; }    // slot 20 0x00427060 (PS2 0x2a7a90) -- the first new slot
    // 0x00427910 (0x51) and 0x00427970 (0x36), both zero-arg, both attested only in LR2.MAP's
    // MANGLED section (SetSoundSettings__17cSecondaryManagerFv line 4542,
    // SetSoundQuality__17cSecondaryManagerFv line 5988). Their identity is pinned by a both-ends
    // anchored order correspondence: PS2 runs RemoveSounds -> SetSoundSettings -> SetSoundQuality
    // -> Begin, and on PC the already-rowed RemoveSounds 0x004278d0 and Begin 0x004279b0 bracket
    // exactly these two.
    void SetSoundSettings();   // 0x00427910
    void SetSoundQuality();    // 0x00427970
    // ---- LAYOUT (raw-cleanup 27.11.2026). Every offset below is one the PC bodies in
    // src/secondaries/Secondaries.cpp read or write (byte-verified by their goldens); PS2 twins agree on
    // the same offsets minus the ABI delta. FIELD NAMES ARE REPO-LOCAL (the PS2 ELF carries no member
    // names) -- they describe the observed use. `_padNN` = a gap NO function of this TU touches.
    // +0x00..+0x57 = the cObject base (vptr 0x005304e0 @+0)
    int  m_state;               // +0x58 manager state (0 idle,1 CD check,2 menu,3 load,4 save,5 memcard,6 charbld,7 carbld,9 race)
    int  m_stateStarted;         // +0x5c =1 on entering load/save/memcard state
    int  m_pendingMenu;          // +0x60 Begin() clears it when it is -1
    int  m_frontEndLoaded;       // +0x64 !=0: front end up (StartTheRace -> FinishFrontEnd), 0: SetNewLanguage always reloads
    int  m_i68;                  // +0x68 FinishFrontEnd: -1 => also drop the language strings, circular thing,
                                 //        background, face textures and character builder [meaning unidentified]
    cCarBuilderManager       *m_carBuilder;       // +0x6c new(0x27e4)
    cCharacterBuilderManager *m_charBuilder;      // +0x70 new(0x27b4)
    class cLegoUniqueBlocks *m_uniqueBlocks;   // +0x74  handed to every cCarDisplay ctor (its +0x04) [inferred]
    cSecondaryControls       *m_controls;         // +0x78 new(0x48)
    cMouseControl            *m_mouse;            // +0x7c new(0x10) cMouseControl (MouseControl.h) [name inferred]
    cSecondaryBackGroundManager *m_background;    // +0x80 new(0x3c)
    cMenuBoxManager          *m_menuBox;          // +0x84 new(0x28)
    cCircularThing           *m_circularThing;    // +0x88 new(0xac)
    cMessageBox              *m_messageBox;       // +0x8c new(0x8)
    sFileName m_videoToPlay;     // +0x90 SetVideoToPlay sprintf target (PS2 twin block-copies 0x80 bytes)
    cCamera           *m_camera;            // +0x110 the front-end camera, new(0x350)
    cCamera           *m_cameras3D[3];      // +0x114 3D-camera pool objects
    int                m_camera3DIds[3];    // +0x120 3D-camera pool handles (-1 = free)
    cLegoMiniFig      *m_miniFig;           // +0x12c
    int                m_miniFigId;         // +0x130 (-1 = free)
    cAmbientLight     *m_ambientLight;      // +0x134
    int                m_ambientLightId;    // +0x138 (-1 = free)
    cDirectionalLight *m_dirLights[3];      // +0x13c directional-light pool objects
    int                m_dirLightIds[3];    // +0x148 directional-light pool handles (-1 = free)
    cSoundEffect      *m_sounds[10];       // +0x154 front-end sound effects (RemoveSounds walks +0x178 down;
                                            // PlayMenuSound StartSound()s one, ActivateCheat Stop+Starts [4])
    cLegoCheatDetector *m_cheatDetector;    // +0x17c new(0x17c)
    sBrickCreationWrapper *m_carCreationData[46];  // +0x180 one 756-byte CCD block per default car
    int  m_loadSaveResult;       // +0x238 BeginLoadGame's / cFile::Write's result (UpdateLoadSave) [inferred name]
    int  m_i23c;                 // +0x23c ctor 0 [meaning unidentified]
    int  m_memoryCardSlot;       // +0x240
    int  m_i244;                 // +0x244 ctor 0 [meaning unidentified]
    int  m_i248;                 // +0x248 ctor 0
    int  m_i24c;                 // +0x24c ctor 0
    int  m_memCardResult;        // +0x250 cleared by CheckMemCardSpace
    char _pad254[0x258 - 0x254]; // +0x254 untouched by every body
    struct cTextString *m_loadSaveText[3];   // +0x258 freed by UpdateLoadSave once the message is done [inferred name]
    sScreenResStore m_screenReses[50];   // +0x264 FindAndStoreAvailableScreenReses table
    int  m_numScreenReses;       // +0x4bc its count (cap 50); cMenuManager::CreateMenu case 0x0a reads it
                                 //        as the slider's entry count (<= 1 skips the slider)
    int  m_cdMessageShown;       // +0x4c0 set while DoCDCheck asks for the disc [inferred name]
    struct cTextString *m_cdText[2];   // +0x4c4 the two lines it shows (0x0042add6, 0x0042adec) [inferred name]
    int  m_keyboardLayout;       // +0x4cc column of the key label table, set by FindKeyboardLayoutType [name inferred]
    void *m_languageBlock;       // +0x4d0 allocated localisation block
    int   m_languageStrings[9];  // +0x4d4 per-language string handles (end = 0x4f8 = GetObjectSize)

    void StartMenu(int menuType);                              // 0x00427d90
    void StartCharacterBuilder(int a);                         // 0x00429730 (state 6)
    void StartCarBuilder(int a, int b);                        // 0x00429750 (state 7)
    int  GetButtonPressed(unsigned int mask);                  // 0x00429060 (any of 3 controllers hits mask?)
    int  CalculateCheckSum(const void *data, int len);         // 0x00428620 (dead-this)
    void LoadSounds(int mode);                                // 0x004276e0 (PS2 0x2a1b60) [declared-only]
    void RemoveSounds();                                      // 0x004278d0 (PS2 0x2a1dc0)
    // LR2.MAP-named members defined in Secondaries.cpp (were TU-local views until 10.12.2026):
    void SetVideoToPlay(const char *video);                   // 0x00429790 (PS2 0x2a5cf0)
    int  GetNumberOfRacersForANormalRace();                   // 0x00428bf0 (PS2 0x2a4a40; dead-this)
    void CopyDataToSaveToBuffer();                            // 0x00428540 (PS2 0x2a3930)
    int  CopyLoadedDataFromBuffer();                          // PS2 0x2a3f10
    int  GetAmbientLight(cAmbientLight *&out);                 // 0x00429220
    int  GetDirectionalLight(cDirectionalLight *&out);         // 0x004292a0 (PS2 0x2a5680)
    int  GetCamera3D(cCamera *&out);                           // 0x004290b0 (PS2
                                                               // GetCamera3D__17cSecondaryManagerFRP7cCamera)
    void ReturnMiniFig(cLegoMiniFig *&out, int i);             // 0x004291e0
    int  GetMiniFig(cLegoMiniFig *&out);                       // 0x00429180 (RNG-pick a minifig id @+0x130)
    void SetNewLanguage(int lang);                             // 0x0042a6b0 (load loc file + default names)
    void SetUpStuffAfterLoadingGameData();                     // 0x00429580 (PS2 0x002a5ba0)
    void LoadLanguageStrings();                                // 0x0042a550 (PS2 0x002a7220)
    void DestroyLanguageStrings();                             // 0x0042a660 (clear the +0x4d4 table, free +0x4d0)
    void LoadStuffNeededForCDCheck();                          // 0x0042a6f0 (PS2 0x2a7430)
    void Begin();                                              // 0x004279b0 (PS2 0x2a1ef0)
    int  DoCDCheck(int showMessage);                           // 0x0042ac90 (PS2 0x2a7a60)
    // 0x0042af30 -- the oracle name is verbatim, not a joke of ours. PS2 stubs it at 8 bytes; the PC
    // build carries the real check (GetDriveTypeA == DRIVE_CDROM -> RequestExitGame). Static: the body
    // never touches `this` and ends in a bare `ret`.
    static int CheckGameIsNotRunningStraightOffCDCosThatWouldBeVeryNaughtyAccordingToLego();
    void RestartMenu();                                         // 0x00427df0 (PS2 0x2a2520)
    void StartTheRace(int a);                                  // 0x0042a770 (PS2 0x2a74f0)
    void StartFrontEnd(int world);                             // 0x004297d0 (PS2 0x2a5f20) world -1 = the menus
    // NB: SaveGame / LoadGame / SetMemoryCardSlot are already declared below -- Menu.cpp's former
    // `cSecMgrV` view was redundant with this spine, not additive.
    void SetRaceData();                                        // 0x00428650 [declared-only]
    void FinishFrontEnd(int a);                                // 0x0042a380 [declared-only]
    void DestroyStuffNeededForCDCheck();                       // 0x0042a740 (PS2 0x2a74b0)
    void ReturnCamera3D(cCamera *&out, int slot);             // 0x00429130
    void ReturnDirectionalLight(cDirectionalLight *&out, int slot);  // 0x00429320
    void ReturnAmbientLight(cAmbientLight *&out, int flag);    // 0x00429280
    void SetMemoryCardSlot(int slot);                          // 0x004293f0
    void SaveGame();                                           // 0x00429370 (PS2 0x2a57c0)
    void LoadGame();                                           // 0x004293b0 (PS2 0x2a5ac0)
    void CheckMemCardSpace();                                  // 0x004293d0 (PS2 0x2a5b20)
    void UpdateMenu(struct sEdgeControlData *controls, float dt);   // 0x00427eb0 [declared-only]
    void UpdateLoadSave(float dt);                             // 0x00428270 (PS2 0x2a2b30)
    int  ChooseAIPlayers(struct sCharacterInfo *characters, int *cars);   // 0x00428e40 (PS2 0x2a4fa0; param names [inferred])
    void ChooseCars();                                         // 0x00428c50 (PS2 0x2a4a50)
    void ResetCameraViewport();                                // 0x0042aac0
    cLegoRacer *InformRaceHasFinished();                        // 0x0042a7e0
    // thiscall (dead-this): ScriptedEventList's ProcessStateYesNo golden passes the singleton in ecx to
    // both (the OG caches it in a callee-saved reg across the pair). Secondaries.cpp mislabelled these
    // `static` — the byte-match evidence says non-static. NOTE: both read the object behind the global
    // @0x005544a8, which is the cMENU manager (proved 2026-07-21: cSecondaryManager::StartMenu 0x427d90
    // loads it into ecx for cMenuManager::StartMenu 0x41dd50, whose +0x19c/+0x1a4 stores are the PS2
    // StartMenu__12cMenuManager... twin @0x298ac0) — i.e. these two are forwarders to the menu manager's
    // yes/no-submenu state (+0x208/+0x210), matching the PS2 twins reading the same global.
    void StartYesNoSubMenu(const sPoint &pt, int a, int b, int c, int d, int e);  // 0x00427e40 (PS2 0x2a2580)
    int  IsYesNoSubMenuActive();                               // 0x00427e90
    int  GetLastYesNoSubMenuResult();                          // 0x00427ea0
    static void RequestExitGame();                             // 0x0042a860 [MEDIUM]
    // ---- 0x004270a0 + the three methods it calls (added for impl-004270a0, 2026-10-20) ----
    // LR2.MAP:16621 gives BOTH the name and the compiland: `002A1160 0000056C .text
    // cSecondaryManager::InitialiseObject() (Secondaries.cpp)`. THE PS2 SIZE 0x56C IS NOT THE PC SIZE --
    // the PC body measures 0x3cf (prologue 0x004270a0 .. the `ret` at 0x0042746e). Vtable slot 4 of
    // 0x005304e0; ZERO direct callers (it is reached only through the table).
    void InitialiseObject();                         // 0x004270a0 (PS2 0x2a1160; vtable slot 4)
    // The three callees above, all LR2.MAP-attested to THIS compiland:
    //   MAP:6835  FindKeyboardLayoutType__17cSecondaryManagerFv ("found in"), .text MAP:16682 PS2 0x2a7a50
    //   MAP:6836  FindAndStoreAvailableScreenReses__17cSecondaryManagerFv, .text MAP:16680 PS2 0x2a7670
    //   MAP:10381 BeginLoadGame__17cSecondaryManagerFv  (PC 0x00429400; no PC ledger row yet --
    //             queue hk-missing-row-00429400, which is why Secondaries.cpp calls it "the caller
    //             0x00429400 has no ledger row")
    // Declared-only: no body of the three is reconstructed, so InitialiseObject can name them without
    // inventing one. Non-virtual members -- cannot change layout or any other TU's codegen.
    unsigned short *GetButtonString(const struct sLegoControllerMappings &mappings, int button);   // 0x00415570 (PS2 0x003295b0)
    void FindKeyboardLayoutType();                   // 0x0042ab00
    void FindAndStoreAvailableScreenReses();         // 0x0042a870 (defined in Secondaries.cpp)
    int  SetScreenResolution(const sScreenResStore &res);  // 0x00429620 (LR2.MAP) nonzero = the mode changed
    int  BeginLoadGame();                            // 0x00429400
};

// The secondary-manager pointer @0x00554470. THE STORAGE IS A MEMBER, NOT A STANDALONE GLOBAL:
// 0x00554470 == (&gTheGameManager) + 0x78 -- the static cGameManager's own PC base is 0x005543F8
// (status.json row 0x00406f50). PS2: 0x00432668 is covered by exactly one LR2.MAP row, MAP:23894
// `.bss 0x004325F0 size 0x9BC8 gTheGameManager (Game Control.cpp)`, and MAP:16846
// cGameManager::GetObjectSize() returns 0x9bc8. So the oracle DOES identify the STORAGE (a
// cGameManager member, resolved 2026-10-17) -- what it carries no symbol for is the MEMBER NAME,
// so `g_secondaryManager` is still a REPO-LOCAL name (TODO: attest). POINTee TYPE ATTESTED:
// MAP:16619 ctor + MAP:16686 GetObjectSize == 0x4f8 == the new(0x4F8) whose result MAP:16808 stores
// with `sw v0,0x78(s8)` @0x002B6884; PC twin `mov [ebx+0x78],eax` @0x00407766 (row 0x00407250).
// NEVER ASSIGN TO g_secondaryManager: the OG writes it ONLY inside cGameManager::InitialiseObject,
// through this+0x78 (measured: 144 absolute .text references to 0x00554470, ZERO absolute stores).
// An assignment here both diverges from the OG bytes and risks stomping the live manager object.
// It replaced ~16 declarations spread
// over ~10 different per-TU names. THOSE OLD NAMES ARE DELIBERATELY NOT LISTED HERE: a global rename pass
// rewrites them inside this very comment and destroys the explanation (it has happened twice -- see the
// same note in include/QuitState.h).
// g_secondaryManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// The bonus cars the car-select menu offers once unlocked. NAMES ATTESTED: PS2 .sdata UnlockableCars (8 B)
// and NumUnlockableCars (4 B), Secondaries.cpp. PC packs .sdata into .data right after FirstCarsPerWorld:
// raw 0x0053ee5c = {15, 37}, 0x0053ee64 = 2. Reader cMenuManager::CreateMenu case 0x21 (`mov [esp+0x24],
// 0x0053ee5c` table base; loop bound re-read from 0x0053ee64 each pass).
extern int UnlockableCars[2];    // 0x0053ee5c
extern int NumUnlockableCars;    // 0x0053ee64

// Per-league-kind default lap counts, indexed [kind][track-1] (track is 1-based). NAME ATTESTED: PS2
// DefaultNumberOfLapsPerTrack (.data 0x0037d690, 100 bytes = int[5][5], Secondaries.cpp). ADDRESS CORRECTED
// 10.12.2026 from 0x0053ee64 (that dword is NumUnlockableCars): the raw image holds exactly 25 lap counts at
// 0x0053ee68..0x0053eecb with pointer data right after. The readers' `mov edx,[edx*4+0053EE64h]` with index
// kind*5+track is laps[kind][track-1] folded into the displacement (SelectMenuItem 0x00421974, 0x004287a2).
extern int DefaultNumberOfLapsPerTrack[5][5];   // 0x0053ee68

extern const char *DefaultCarNames[46];   // 0x0053ed7c  one car per chassis (LR2.MAP name)

// The saved game's folder and file below "<My Documents>\Games\LEGO Racers 2" (LR2.MAP names).
extern const char *SaveGameFileDirName;   // 0x0053eecc
extern const char *SaveGameFileName;      // 0x0053eed0

// Secondaries.cpp globals. LoadSaveDataBuffer NAME ATTESTED (LR2.MAP .bss 40432 B = 0x277c dwords); the rest [inferred].

#endif // LR2_SECONDARIES_H
