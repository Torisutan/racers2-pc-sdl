#ifndef LR2_GAMECONTROL_H
#define LR2_GAMECONTROL_H

#include "MostRacers.h"
#include "PrintfFormat.h"
#include "LayoutCheck.h"

#include "LegoSpecialChars.h"   // cLegoSpecialCharManager -- real Load/UnloadTextures (0x433680/0x433700)
#include "Font.h"               // cLegoFontManager -- real DestroyFonts/LoadFonts (0x42d020/0x42cef0)

#include "RaceData.h"   // sRaceData (embedded @+0x80ec) + gpRaceData
struct sDirectoryName;   // FileName.h (GetLR2DirectoryPath takes one by reference)
#include "Screenshot.h"   // SetScreenshotDirectory
#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// Game Control.cpp — cGameManager (the central game/world/session manager). PS2 oracle:
// Game Control.cpp / class cGameManager (LR2.MAP). PC anchor (Ghidra): hand-rolled global singleton
// gTheGameManager @0x005543F8 (methods called __thiscall directly, no vtable slot table). Method cluster
// ~0x00407f00-0x0040baf0 (+ tail 0x0040e360-0x0040edb0).
//
// Layout: see the member list on cGameManager below (27.11.2026). Per-player controller array
// m_controllers[8] @+0xf0 is indexed by cLegoRacer::m_playerSlot (+0x58, guarded < 8).

struct cLegoRacer;     // opaque here; player slot index @+0x58
struct cRenderObject;  // opaque here; only ever held as a pointer (shield-animator link table)
struct cMobilePhysics; // opaque here; only ever held as a pointer (tank-track animator link table)

// The music/sound interface singleton (OG accessor FUN_004af2f0). Modelled polymorphic only to reach
// the Stop slot at vtable offset +0x60 (slot 24) without laying out the whole interface (vtable-view
// lever): 24 pad slots then Stop. Names of the pads are irrelevant (declared-only).
#include "SoundInterface.h"   // cSoundInterface spine (Stop @ slot 24; getter cSoundInterface::GetSoundSystem)

// The control interface singleton (OG @0x0054a330). ReassignController reroutes a racer's controller
// object; Assign/Unassign call it with mirrored (obj-a, obj-b, c, d) argument order.

// (The former `cMenuManager2` view is gone: GameControl.cpp calls the real cMenuManager, MenuCtor.h.)

#include "OverlayTextures.h"   // cOverlayTextureManager + g_overlayTexMgr (0x00554488)
// (The former cSecondaryManagerView is gone: RemoveSounds / LoadSounds are cSecondaryManager members, Secondaries.h.)
struct cTextString;   // Overlay.h (only held as a pointer here)
// cScreenPrint : cObject (vtable 0x005325b8; GetObjectSize = 0x68). PS2 screenprint.cpp derives it from
// cObject too (InitialiseObject/ShutDownObject chain the cObject bodies). The non-virtual views below keep
// the qualified base calls direct; the retail slots stay the cObject objSlotN entries.
struct sInitScreenPrint : sInitCObject {   // [inferred] no field of its own is read
    sInitScreenPrint(const sInitCObject &base) : sInitCObject(base) {}
};
struct cScreenPrint : cObject { void FixUpFonts();                     // 0x0045f8d0
    // 0x0045f7a0 (slot 4; PS2 InitialiseObject__12cScreenPrintFv 0x278300) -- base init, then build the
    // four debug text strings @+0x58..+0x64 from one sTextStringProps whose p08.y steps by 0.04f per line.
    void InitialiseObject();     // 0x0045f7a0
    void ShutDownObject();       // 0x0045f870 (slot 7) free the 4 text strings @+0x58..+0x64 + base teardown
    cScreenPrint(sInitScreenPrint &init);          // 0x0045f770 (PS2 0x00278280)
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded; PS2 0x002786d0)
    int  GetObjectSize();                          // slot 20 (PS2 0x002786e0)
    void PrintSpec(int idx, const char *format, ...) LR2_PRINTF(3, 4);    // 0x0045f950 (PS2 0x002785a0)
    void ClearString(int idx);   // 0x0045f930 (PS2 0x278560) blank string[idx] via SetText(-1,0,0)
    // 0x0045f900 -- set string[idx] to an ASCII text, guarded on a current font existing. THE NAME IS A
    // REPO-LOCAL PLACEHOLDER, NOT ORACLE-ATTESTED: PS2 screenprint.cpp order puts nothing here (its
    // ClearString is already rowed at 0x0045f930) and none of the 5 unclaimed PS2 symbols fits a 35-byte
    // `ret 8` two-argument setter. Address kept IN the name so it cannot be mistaken for an oracle name.
    void SetStringText(unsigned char *text, int idx);       // 0x0045f900 (ORACLE-NAMED t1080)
    int  UpdateObject(float dt);  // 0x0045f8a0 (PS2 0x278480) if no font: clear all 4 + return 1, else 0

    cTextString *m_strings[4];   // +0x58..+0x64  the four debug lines (InitialiseObject creates, ShutDownObject frees)
    void Print(char *, ...);                                            // LR2.MAP, unused; return type [inferred]
};
LR2_CHECK((unsigned)&((cScreenPrint *)0)->m_strings == 0x58);
LR2_CHECK(sizeof(cScreenPrint) == 0x68);
#include "Bodyparts.h"   // cBodypartManager (canonical home; CacheFace 0x0044e190 used by CachePlayerExpressions)

#include "Camera.h"   // cCamera spine (SetCameraActive @0x004ba3b0)

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 -- the canonical getter
#include "FlameTrail.h"   // cEffectFlameTrails spine (owner: Flame Trail.cpp); Reset() @0x00476040

// ---- cGameManager member types -------------------------------------------------------------------
// Pointer members only need the class NAME here; each consumer TU includes the real header for the
// methods it calls. Class keys follow the owning headers (class vs struct) to keep MSVC quiet.
#include "GameData.h"   // sGameData -- EMBEDDED at +0x130 (complete type required)
struct cLegoPauseDetector;        // +0x6c  (PS2 InitialiseObject: new(0x58) + __vt__18cLegoPauseDetector)
struct cLegoPauseController;      // +0x70  (PS2: new(0x1c), vptr at +4; torn down by a RAW delete)
struct cLocalisationStringsManager;
struct cSecondaryManager;
struct cRaceManager;
class  cBattleManager;
struct cFoyerManager;
struct cHUDManager;
class  cStoryManager;
struct cOverlayTextureManager;
struct cTextBoxManager;
struct cNPCTextManager;
struct cBodypartManager;
class  cLegoUniqueBlocks;
struct cEffectsManager;
class  cSecondaryEffectsManager;
struct cWeaponsManager;
struct cMenuManager;
struct cLegoSpecialCharManager;
class  cNetworkControl;
struct cBonusGameManager;
struct cKillSphereSupervisor;
struct cReverbAreaManager;
struct cDemoManager;
struct cLegoFontManager;
struct cCollisionSFXManager;
struct cLoadingScreensManager;
struct cLegoWorld;
struct cCamera;
struct cController;
// The manager's spawn record (LR2.MAP __ct__12cGameManagerFP16sInitGameManager): the object record, nothing more
// (0x34 bytes copied to 0x005542c0 at start-up).
struct sInitGameManager : sInitCObject {
    sInitGameManager(const sInitCObject &init) : sInitCObject(init) {}
};

// The cCredits roll is allocated by cGameManager::InitialiseObject. InitText
// uses the floats after the line array and Stop clears count and activeFlag.
struct cTextString;
struct sTextStringProps;

// One line of the credits; the bodies are in Race Control.cpp. Init and GetBottom are [inferred] names: the PS2 build
// expands both.
struct sCreditsString {
    cTextString *m_text;            // +0x00

    void  FitToScreenWidth();       // 0x0040e450
    float GetBottom();              // 0x0040e430
    // 0x0040e360: below the line before this one (this[-1]), or at the record's own height when useGivenY is set
    void  Init(int slot, const sTextStringProps &props, float yGap, int useGivenY);
};

struct cCredits {
    int            count;           // +0x000
    sCreditsString lines[180];      // +0x004..+0x2d3, zeroed by cGameManager::InitialiseObject
    float          firstLineY;      // +0x2d4, InitText's base Y [inferred]
    sPoint         windowTop;       // +0x2d8, 0, 0: the part of the screen the lines show in [inferred]
    sPoint         windowBottom;    // +0x2e0, 1, 1 [inferred]
    float          scrollSpeed;     // +0x2e8, computed from the last line's height [inferred]
    int            activeFlag;      // +0x2ec

    cCredits() {                    // inline in cGameManager::InitialiseObject 0x00407250
        for (int i = 0; i < 180; i++)
            lines[i].m_text = 0;
        count = 0;
        activeFlag = 0;
    }
    void Stop();                    // 0x004086a0 (PS2 0x002b26f0)
    // [inferred], all three inlined in cGameManager::UpdateObject 0x004082a0
    float GetLineBottom(cTextString *&line);
    int   IsLineVisible(cTextString *line);
    void  Update();
    void InitText();                // 0x0040c460 (PS2 0x002ac060)
};
LR2_CHECK(sizeof(cCredits) == 0x2f0);

// The per-player record InitialiseObject news into +0x110[8] (PS2 +0xf8, new(0x5c): an sInitCObject-like
// head plus copies of the player's race record). Only ever freed with a raw operator delete here, so it
// stays an incomplete type. TYPE NAME IS REPO-LOCAL [inferred].
struct sInitLegoRacer;   // LegoRacer.h -- the per-player racer init descriptors (m_playerRecords)

// cGameManager is a cObject-derived polymorphic game object (name "Game Manager" @0x53e4b0, vtable
// 0x0052f528, ctor 0x00406fa0 builds the embedded game-data: sPlayerName arrays + cTrackLockData/
// cCarLockData/cBestTimes via 0x40b000/0x40b340). Its ??_G scalar-deleting-dtor is 0x004071d0 and the real
// ~cGameManager is 0x00407240.
//
// MEMBER LAYOUT (27.11.2026 raw cleanup). Every sub-manager slot +0x6c..+0xd4 is NAMED BY THE PS2 TWIN:
// cGameManager::InitialiseObject (PS2 0x002B5EF0) stores each `new`+ctor result into its slot with the
// class-qualified ctor symbol right there (__ct__27cLocalisationStringsManagerFv -> +0x74, ...), and
// CreateInGameManagers (docs/evidence/gamecontrol/evidence-00408bf0-...md) does the same for
// +0xa0/+0xa4/+0xac/+0xbc/+0xd0. These offsets carry NO PC/PS2 shift (the +0x18 shift starts above
// +0xd8: PS2 +0xf8 -> PC +0x110, PS2 +0x9bc4 -> PC +0x9bdc).
struct cGameManager : cObject {
    // +0x58..+0x63: the game-state machine PS2 cGameManager::UpdateObject switches on -- state (0 front
    // end, 1 load, 2 quit-to, 3 foyer, 4 track, 5 battle, 6 bonus), a "state entered" latch the state's
    // first frame sets to 1, and the world to go to after a quit (-1 = none). Other TUs used to reach this
    // block through a standalone `sQuitState` global at 0x00554450 (split-variable fix 2026-12-04).
    // Member names [inferred] -- LR2.MAP carries no member names.
    int  m_gameMode;                                   // +0x58  game state (see above) [name inferred]
    int  m_stateStarted;                               // +0x5c  1 once the current state's entry ran [name inferred]
    int  m_pendingWorld;                               // +0x60  world to load after a quit, -1 = none [name inferred]
    int  m_bootVideosPlayed;                           // +0x68  set by PlayBootVideos [name inferred]
    cLegoPauseDetector          *m_pauseDetector;      // +0x6c
    cLegoPauseController        *m_pauseController;    // +0x70
    cLocalisationStringsManager *m_localisationMgr;    // +0x74
    cSecondaryManager           *m_secondaryMgr;       // +0x78
    cRaceManager                *m_raceMgr;            // +0x7c  (LoadTrack)
    cBattleManager              *m_battleMgr;          // +0x80
    cFoyerManager               *m_foyerMgr;           // +0x84
    cHUDManager                 *m_hudMgr;             // +0x88  (LoadFoyer / LoadTrack)
    cStoryManager               *m_storyMgr;           // +0x8c
    cOverlayTextureManager      *m_overlayTextureMgr;  // +0x90
    cTextBoxManager             *m_textBoxMgr;         // +0x94
    cNPCTextManager             *m_npcTextMgr;         // +0x98
    cBodypartManager            *m_bodypartMgr;        // +0x9c
    cLegoUniqueBlocks           *m_uniqueBlocks;       // +0xa0  (CreateInGameManagers)
    cEffectsManager             *m_effectsMgr;         // +0xa4  (CreateInGameManagers)
    cStoryManager *GetStoryManager() { return m_storyMgr; }   // [inferred]
    cEffectsManager *GetEffectsManager() { return m_effectsMgr; }   // [inferred] 0x00496120
    // [inferred] Without it, or a local for one call, the registers are wrong in cMiniFigSelect::Begin 0x0042c510, both
    // SetUpLights (0x0042bcb0, 0x0042ca50) and cTextBox::CheckForButtonString 0x00438ac0.
    cSecondaryManager *GetSecondaryManager() { return m_secondaryMgr; }
    // [inferred, inlining evidence only] cHUD::UpdateObject 0x00430300 needs it for retail's registers, and
    // cLegoCar::CollisionCallBack 0x00444a00 for its call of Vector::DotProduct at 0x00444acc.
    int GetGameMode() const { return m_gameMode; }
    cSecondaryEffectsManager    *m_secondaryFxMgr;     // +0xa8
    cWeaponsManager             *m_weaponsMgr;         // +0xac  (CreateInGameManagers)
    cMenuManager                *m_menuMgr;            // +0xb0
    cLegoSpecialCharManager     *m_specialCharMgr;     // +0xb4
    cNetworkControl             *m_networkControl;     // +0xb8
    cBonusGameManager           *m_bonusGameMgr;       // +0xbc  (cBonusGameManager::Build result)
    cKillSphereSupervisor       *m_killSphereSupervisor; // +0xc0
    cReverbAreaManager          *m_reverbAreaMgr;      // +0xc4
    cDemoManager                *m_demoMgr;            // +0xc8
    cLegoFontManager            *m_fontMgr;            // +0xcc
    cCollisionSFXManager        *m_collisionSfxMgr;    // +0xd0  (CreateInGameManagers)
    cLoadingScreensManager      *m_loadingScreensMgr;  // +0xd4
    cCredits                    *m_credits;            // +0xd8  credits roll
    cLegoWorld                  *m_world;              // +0xdc  the loaded world object
    int                          m_worldIndex;         // +0xe0  -1 = no world [name inferred]
    cCamera                     *m_cameras[3];         // +0xe4  the viewport cameras
    cController                 *m_controllers[MOST_RACERS]; // +0xf0  per-player controller (by racer player slot)
    cController *GetController(int player) { return m_controllers[player]; }   // [inferred] 0x0042894f
    sInitLegoRacer              *m_playerRecords[MOST_RACERS]; // +0x110 (PS2 +0xf8) racer init descriptors; CreateARacer fills and passes one
    sGameData                    m_gameData;           // +0x130 the game-data block gpGameData points at
    // +0x80ec: the race/session block gpRaceData points at (PS2 +0x80d4: cGameManager::InitialiseRaceData
    // writes it in place, so it is EMBEDDED on both platforms). Type + PS2-attested layout: RaceData.h.
    sRaceData                    m_raceData;
    cScreenPrint                *m_screenPrint;        // +0x9bdc (PS2 +0x9bc4) cScreenPrint

    cGameManager(sInitGameManager *init);                          // 0x00406fa0 (PS2 0x002b5a50)

    virtual int  GetObjectSize() { return 0x9be0; }                                          // 0x004071c0 (vtable slot 20) -- return 0x9be0 (PS2 0x9bc8)
    void InitialiseObject();                                       // 0x00407250 (PS2 0x002b5ef0) [slot 4]
    void LoadWorld();                                              // 0x00408710 (PS2 0x2b8580)
    void CreateInGameManagers(float from, float to);               // 0x00408bf0 (PS2 0x002b8960); moves the loading bar between the two
    void LeaveWorld();                                             // port only
    void DestroyWorld();                                           // 0x00408850 (PS2 0x2b8750)
    int  UpdateObject(float dt);                                   // 0x004082a0 (PS2 0x2b8070) [slot 6]
    char *GetWorldName(int world);                                 // 0x00408910 (PS2 0x2b8880)
    void SetHumanInputRecorded(cLegoRacer *racer, int recorded);   // 0x0040a150
    void SetDefaultPlayerNames();                                  // 0x0040a3d0
    void InitialiseRaceData();                                     // 0x0040abc0 (PS2 0x00324a90)
    void SetUpLR2Path();                                           // LR2.MAP SetUpLR2Path__12cGameManagerFv; empty, unused; return type [inferred]
    void PlayBootVideos();                                         // 0x0040a440 (from the Secondaries.cpp view)
    // PC-only Win32 registry helper (no PS2 twin, no MAP symbol -> NAME [inferred]): opens/creates
    // HKCU "Software\LEGO media\games\LEGO Racers 2" and writes (write != 0, 0 <= *language < 9) or reads the
    // "Language" REG_DWORD. ret 8, `this` unused. Callers 0x0040a970, 0x00427a00, 0x00428270, 0x00429580.
    // Evidence: docs/ai/discovery/Secondaries.md s4.
    int  LanguageSetting(int write, int *language);                // 0x0040a540 [inferred name]
    static void CreateSettings();      // port: settings.ini with the defaults, if there is none
    static int ReadSetting(const char *section, const char *name, int *value);    // port: settings.ini; 0 = not there
    static int ReadSettingText(const char *section, const char *name, char *value, int size);     // 0 = not there, empty or too long
    static int WriteSetting(const char *section, const char *name, int value);    // 0 = failed
    static void GraphicsSettings(int write);     // port: the three sliders of the graphics page from settings.ini (or into it) and to the renderer
    // "<My Documents>\Games\LEGO Racers 2" into dir, creating both levels when makeDirs. NAME + SIGNATURE
    // ORACLE-ATTESTED: LR2.MAP:10478 GetLR2DirectoryPath__12cGameManagerFR14sDirectoryNamei (Game Control.cpp).
    // Static here: the application asks for it while the manager is still being constructed.
    static void GetLR2DirectoryPath(sDirectoryName &dir, int makeDirs);   // 0x0040a7d0
    void DestroyFoyer();                                           // 0x00409880
    void DestroyInGameManagers();                                  // 0x004091e0
    void DestroyTrack();                                           // 0x00409e50
    // vtable 0x0052f528 SLOT 7 -- the game object's own teardown (OG 0x00407f40, 0x35e; PS2 0x2b79d0).
    // ORACLE NAME IS ShutDownObject (ONE word, capital O) -- LR2.MAP 16810
    // `002B79D0 000004EC .text cGameManager::ShutDownObject()  (Game Control.cpp)`. Defined in
    // src/gamecontrol/GameControl.cpp. Non-virtual here (hides cObject's non-virtual base view, which
    // the body chains to as cObject::ShutDownObject()).
    void ShutDownObject();                                        // 0x00407f40 (PS2 0x2b79d0)
    void PlayMusic(int type, int track);                           // 0x0040a290 (PS2 0x002bb630)
    // 0x0040a600: PC-only install-path lookup (registry). A MEMBER: every caller loads ecx with the manager
    // (Secondaries.cpp passes &gTheGameManager). Returns 1 when the registry holds the path. Name [inferred].
    // PC-only: keep the screenshots in "<My Documents>\Games\LEGO Racers 2\Photos". Name [inferred].
    void SetUpPhotoDirectory();                                    // 0x0040a760
    static int IsAllUnlocked();        // port: in games with several players, settings.ini or "/unlockmultiplayer"
    static int HasRestoredContent();   // port: what the original left out, settings.ini or "/restored"
    static int HasSmartBosses();       // port: the bosses of Mars and the Arctic see obstacles, settings.ini or "/smartbosses"
    void StopMusic();                                              // 0x0040a3b0
    void AssignController(cLegoRacer *racer);                      // 0x00409fc0
    void UnassignController(cLegoRacer *racer);                    // 0x00409fe0
    void DestroyEverPresentThings(int keep);                       // 0x0040a1d0
    void LoadEverPresentThings(int keep);                          // 0x0040a170
    void FixUpFonts();                                             // 0x0040a230
    void SetCamerasActive();                                       // 0x004095b0
    void ResetInGameManagers();                                    // 0x004091a0
    void ReinitialiseObjectsAndManagers();                         // 0x004086e0
    void CreateCameras();                                          // 0x004092d0
    // 0x00408a10: PC-only, the part of CreateCameras the PS2 build repeats for each camera. Name [inferred].
    void CreateCamera(int index, const cRect &rect, int viewport, int withSound);
    void DestroyCameras();                                         // 0x00409550
    void CachePlayerExpressions(int expr);                         // 0x0040a250
    void ResetCameraViewports();                                   // 0x00409440 (PS2 ResetCameraViewports__12cGameManagerFv)
    void LoadFoyer();                                              // 0x004095e0 (PS2 0x2ba450)
    // 0x00409950. LR2.MAP:16831 claims size 0x770 (the PS2 size); the PC extent is 0x4FA -- PC WINS.
    void LoadTrack();                                                // 0x00409950 (PS2 0x2ba910)
    void SetDefaultControllerMappings(struct sLegoControllerMappings *map, int device, int player);  // 0x0040a000
    // NB: emitted into the *Game Data.cpp* .obj, not this one -- LR2.MAP owns
    // cGameManager::InitialiseInitRaceData by Game Data.cpp (PS2 0x00324b60). Defined in
    // src/gamedata/GameData.cpp; declared here because the class spine lives in this header.
    void InitialiseInitRaceData();                                 // 0x0040ac30
    void InitialiseGameData();                                     // 0x0040a970 (PS2 0x00324750), Game Data.cpp too
    // NB: emitted into the *Material Animators.cpp* .obj, not this one -- LR2.MAP owns the shield-animator
    // pair by Material Animators.cpp (PS2 0x00364ca0 / 0x00364d00). Defined in
    // src/materialanimators/MaterialAnimators.cpp; declared here because the class spine lives in this header.
    void AddToShieldAnimator(cRenderObject *obj, float rate);      // 0x0045e930 (PS2 0x00364ca0)
    void RemoveFromShieldAnimator(cRenderObject *obj);             // 0x0045e960 (declared-only for now)
    // A DEAD-THIS member: the body is a plain table scan that never touches `this`, so Ghidra types it
    // __cdecl(2 args) -- but the CALLER still loads ecx (`mov ecx, offset gTheGameManager`), which is
    // what proves it is __thiscall. Declaring it static costs exactly that one instruction.
    // Name attested: SetShieldAnimator__12cGameManagerFP13cRenderObjectf.
    void SetShieldAnimator(cRenderObject *obj, float t);           // 0x0045e9b0
    // The TANK-TRACK pair, the direct counterpart of the shield trio above and emitted into the same
    // *Material Animators.cpp* .obj. NAMED 2026-08-13 from cLegoCar::ManageTextureAnimation 0x00445a80,
    // its only caller found so far, on three independent signals: ARITY (`ret 0xc` = three stack args,
    // and a bare one-arg scan, matching the oracle's declared 3 and 1), LINK ORDER (the oracle runs
    // AddToShieldAnimator 0x00364ca0 -> RemoveFromShieldAnimator -> SetShieldAnimator -> two large
    // animator bodies -> AddToTankTrackAnimator 0x00365280 -> RemoveFromTankTrackAnimator 0x003652c0,
    // and the PC reproduces that spacing), and BODY (0x0045edf0 appends to a 16-entry stride-0x10 table
    // at 0x00570b18 whose count is 0x00570c2c; 0x0045ee30 scans that same table).
    // 0x0045edf0 is a DEAD-THIS member exactly like SetShieldAnimator above -- it never touches ecx as
    // `this` -- but the caller still loads ecx, which is what makes it __thiscall. [declared-only]
    void AddToTankTrackAnimator(cRenderObject *obj, cMobilePhysics *phys, int id);  // 0x0045edf0 (PS2 0x00365280)
    void RemoveFromTankTrackAnimator(cRenderObject *obj);          // 0x0045ee30 (PS2 0x003652c0)
    // NB: emitted into the *Material Animators.cpp* .obj, not this one -- LR2.MAP 5887 owns
    // UnregisterMaterialAnimators__12cGameManagerFv by Game Control.cpp's call-graph entry and the
    // row's owner field reads "cGameManager (Material Animators.cpp)" (state IDENTIFIED, own row at
    // 0x0045f6c0). Declared here because ShutDownObject calls it with `this` and the class spine
    // lives in this header.
    void RegisterMaterialAnimators();                              // 0x0045f610 (PS2 0x00365b10)
    void UnregisterMaterialAnimators();                            // 0x0045f6c0 (PS2 0x00365bd0)
    virtual ~cGameManager();                                      // 0x00407240; compiler ??_G at 0x004071d0
};

// The singleton itself. IT IS AN OBJECT AT 0x005543f8, NOT A POINTER -- the OG loads its address as
// an immediate (`mov ecx,0x5543f8`). Declared by VALUE so call sites emit that same shape.
//
// NAME IS ORACLE-ATTESTED: LR2.MAP carries `gTheGameManager (object,global) found in Game Control.cpp`
// and `004325F0 00009BC8 .bss gTheGameManager`. The 0x9BC8 size corroborates the model -- a 39 KB VALUE
// object, not a pointer. (An earlier comment here claimed "LR2.MAP has no data symbol" for it; that was
// the third false negative claim about the oracle in this phase, and re-querying is what disproved it.)
// RENAMED 2026-07-30 from the repo-local `gGameManager` across 19 files / 42 sites, on the user's call.
// Metric-neutral: same type and linkage, so identical mangling.
extern cGameManager gTheGameManager;   // 0x005543f8  [OBJECT, not a pointer]

// The language string files (LR2.MAP `(object,global) found in Game Control.cpp`, both): the root directory
// and the nine 3-letter extensions cSecondaryManager::LoadLanguageStrings 0x0042a550 walks (`edi` +4 per
// language up to 0x0053e3e8 = the array's end).
struct sDirectoryName;
extern sDirectoryName LocalisationFileRootName;    // 0x0055dfe0
extern char LocalisationFileExtensions[9][4];      // 0x0053e3c4 (PS2 0x37d9e0, 36 B)

// String literals this compiland names objects/layers with (.rdata; names [inferred]).

#endif // LR2_GAMECONTROL_H
