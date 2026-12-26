#ifndef LR2_HUD_H
#define LR2_HUD_H
#include "MostRacers.h"
#include "LayoutCheck.h"

#include "GenMobile.h"   // cGeneralMobile spine -- the real base teardown (PC 0x004bcef0, PS2 0x00303760)

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

#include "Renderer.h"          // cRenderer::UnloadMaterial (0x4c1050)
#include "SoundInterface.h"    // cSoundInterface::GetSoundSystem + StopSound (slot 15) — cHUD::ShutDownObject

// cHUD::ShutDownObject free-loop targets: the overlay array (null-checked Free) and the text-string array
// (unconditional Free). These were per-TU view classes cHUDOverlay/cHUDTextStr; each minted a duplicate
// mangled name for one function, so both now use the real classes (alias collapse 2026-07-30).
#include "Overlay.h"   // cOverlay (Free 0x004b2e00) + cTextString (Free 0x004b3920) -- spine owner

// hud.cpp — cHUD (the in-race heads-up display; one per player, named "HUD %d"). PS2 oracle: hud.cpp /
// cHUD (LR2.MAP). PC anchor (Ghidra): cObject-derived game object, ctor 0x0042dfa0 = cHUD::cHUD(sInitHUD*)
// (installs vtable 0x00530788, size 0x208, created per-racer by cHUDManager setup 0x00432f80 via the
// "HUD %d" name-format). ??_G scalar-deleting-dtor 0x0042e040; real ~cHUD 0x0042e060.

// cHUDPositions — the HUD layout table embedded at cHUDManager+0x64. GetHUDPosition(type) returns a
// pointer to the record for one HUD element. Method-view (no fields), so embedding it by value is a
// zero-storage anchor: &cHUDManager::hudPositions == this+0x64.
//
// NAME ATTESTED 2026-07-31 (was the invented `cHUDItemSet::Get`). LR2.MAP carries a whole TU for this
// class -- "HUD Positions.cpp" with cHUDPositions::{InitialiseHUDPositions, GetHUDPosFileName,
// ReadHUDPositionsFromFile, ConvertStringToFloat, GetHUDPosition} -- and the PS2 twin of
// cHUD::UpdateBonusTimer (0x00430b80) renders this exact call as
// `GetHUDPosition__13cHUDPositionsF16eHUDPositionType`. src/npctext/NPCText.cpp independently declared
// the SAME function as `sTagTable::GetTag`; both invented names are collapsed into this one.
// One table record, 8 bytes. The PS2 GetHUDPosition (0x336f30) reads it as two floats and scales BOTH by
// the 0.925 safe-area factor -- a screen position. Names [inferred]. (Some PC consumers still cast it.)
typedef sPoint sHUDPosition;
// The table is 73 records + one flag per record: PS2 GetHUDPosition tests the flag at +0x248 + type*4
// (0x248 = 73*8), and cHUDManager's embedded storage (+0x64..+0x3d0 = 0x36c = 73*8 + 73*4) closes exactly.
#define NUM_HUD_POSITIONS 73   // [inferred] name
// Type of the LR2.MAP signature cHUDPositions::GetHUDPosition(eHUDPositionType). Enumerator spellings are [inferred].
enum eHUDPositionType {
    HUD_POSITION_0 = 0, HUD_POSITION_1, HUD_POSITION_2, HUD_POSITION_3, HUD_POSITION_4, HUD_POSITION_5,
    HUD_POSITION_6, HUD_POSITION_7, HUD_POSITION_8, HUD_POSITION_9, HUD_POSITION_10, HUD_POSITION_11,
    HUD_POSITION_12, HUD_POSITION_13, HUD_POSITION_14, HUD_POSITION_15, HUD_POSITION_16, HUD_POSITION_17,
    HUD_POSITION_18, HUD_POSITION_19, HUD_POSITION_20, HUD_POSITION_21, HUD_POSITION_22, HUD_POSITION_23,
    HUD_POSITION_24, HUD_POSITION_25, HUD_POSITION_26, HUD_POSITION_27, HUD_POSITION_28, HUD_POSITION_29,
    HUD_POSITION_30, HUD_POSITION_31, HUD_POSITION_32, HUD_POSITION_33, HUD_POSITION_34, HUD_POSITION_35,
    HUD_POSITION_36, HUD_POSITION_37, HUD_POSITION_38, HUD_POSITION_39, HUD_POSITION_40, HUD_POSITION_41,
    HUD_POSITION_42, HUD_POSITION_43, HUD_POSITION_44, HUD_POSITION_45, HUD_POSITION_46, HUD_POSITION_47,
    HUD_POSITION_48, HUD_POSITION_49, HUD_POSITION_50, HUD_POSITION_51, HUD_POSITION_52, HUD_POSITION_53,
    HUD_POSITION_54, HUD_POSITION_55, HUD_POSITION_56, HUD_POSITION_57, HUD_POSITION_58, HUD_POSITION_59,
    HUD_POSITION_60, HUD_POSITION_61, HUD_POSITION_62, HUD_POSITION_63, HUD_POSITION_64, HUD_POSITION_65,
    HUD_POSITION_66, HUD_POSITION_67, HUD_POSITION_68, HUD_POSITION_69, HUD_POSITION_70, HUD_POSITION_71,
    HUD_POSITION_72
};
struct cHUDPositions {
    sHUDPosition m_positions[NUM_HUD_POSITIONS];   // +0x000
    int          m_overscan[NUM_HUD_POSITIONS];    // +0x248  PS2: add PS2_SCREEN_OFFSET when set [inferred name]

    sHUDPosition *GetHUDPosition(int type); // 0x0042dd40 (thiscall) [PS2 param is eHUDPositionType]
    // ADDED 2026-08-13 (tick 13u). Declared-only; the call site is a masked reloc. NAME ATTESTED: LR2.MAP
    // lists InitialiseHUDPositions__13cHUDPositionsFv in HUD Positions.cpp, and the twin of
    // cHUDManager::InitialiseObject calls it on `this + 0x64` -- i.e. on this embedded table.
    void InitialiseHUDPositions();          // 0x0042d9c0
    void GetHUDPosFileName(struct sFileName &name);                // 0x0042da00 (PS2 0x00336b20)
    void ReadHUDPositionsFromFile(const struct sFileName &name);   // 0x0042db40 (PS2 0x00336c90)
    float ConvertStringToFloat(const char *text);                  // 0x0042dcb0 (PS2 0x00336e60)
};

// cHUD — modelled flat (the real object is cObject-derived; its vtable sits inside pad00 @+0, installed by
// the ctor). The dtor/GetObjectSize bodies (Hud.cpp) read fields by raw offset, so the named members added
// 2026-07-19 for the BonusGames consumer (SetUpCarUpgrades) are inert here. Unified spine.
struct cHUDManager;                         // forward -- cHUD holds a back-pointer to its manager @+0x60

// sInitHUD -- the spawn descriptor cHUD's constructor takes. **NAME AND SIGNATURE BOTH ORACLE-ATTESTED**:
// LR2.MAP carries `__ct__4cHUDFP8sInitHUD` (hud.cpp). It is an sInitCObject (0x34) plus ONE more dword --
// a back-pointer to the creating cHUDManager, which is what ends up in cHUD::manager @+0x60.
// Total 0x38, and cHUDManager::InitialiseObject's `sub esp,0xa0` frame says so independently:
// 4 (spilled `this`) + 24 + 24 + 0x34 (init) + 0x38 (arg) = 160, exactly, with no slack.
// Same derived-descriptor shape as sInitLapTimer (13s); see include/LapTimer.h for the family note.
struct sInitHUD : sInitCObject {
    cHUDManager *manager;   // +0x34  -> cHUD+0x60
    // The manager builds a plain sInitCObject first and copies it in, then stores the back-pointer; that
    // copy-then-member-init order is the OG's.
    sInitHUD(const sInitCObject &base, cHUDManager *m) : sInitCObject(base), manager(m) {}
};

struct cLegoRacer;   // forward (only its identity is compared) -- hoisted above cHUD in 15x, which needs
                     // it for the attested cHUD::StartHUD(cLegoRacer*); it was previously declared below.
// 30.11.2026: REAL cObject base (was pad00[0x60]), so ~cHUD() is the compiler's -- vptr restore + jmp to
// ~cObject, byte-identical to 0x0042e060 (prototyped on cAIQuad first).
struct cHUD : cObject {
    // ADDED 2026-08-13 (tick 13u). Declared-only; the call site is a masked reloc. Signature attested.
    cHUD(sInitHUD *init);                   // 0x0042dfa0
    int          m_mode;                    // +0x58  HUD mode word (EndHUD sets 7; StartHUDOfMode7 scans for 7)
    float        m_stateTime;               // +0x5c  seconds in the current mode (UpdateObject adds dt) [name inferred]
    cHUDManager *manager;                    // +0x60  back-pointer; its +0x64 is the cHUDPositions table
    struct cLegoRacer *ownerRacer;           // +0x64  this HUD's own racer (highlighted on the map)
    // +0x68 RETYPED 03.12.2026: it is the racer's cCheckPointObjectInfo -- UpdateRaceTimes/UpdateLap read its
    // +0x40 lap timer and +0x2c lap, and HUD Map compares it against the supervisor's info array entries.
    struct cCheckPointObjectInfo *trackedEntity;   // +0x68
    struct cCamera *m_camera;                // +0x6c  the HUD's viewport camera (CalcScreenPosOfObject Use()s it) [name inferred]
    // 02.12.2026 (Hud.cpp raw cleanup): the two widget arrays ClearHUD / SetOverlayCameraType / ShutDownObject
    // walk (17 text strings, 59 overlays; both sparse, null-checked). Fixed slot roles are read off the bodies:
    // text 1..3 car upgrades, 5 bonus timer, 5/7/9 race times, 10 lap, 11 position, 12/13 record holder/time,
    // 14 new-record banner, 15 target, 16 golden bricks; overlay 12.. speedo digits, 13 position icon,
    // 16 target, 18.. one map blip per session racer (HUD Map.cpp). Names [inferred].
    // Port: where the overlays of racer i are, the point on the map and the sign over the car. Those of racers beyond the 8th are at the end.
    static const int PLACE_TENS = 59 + MORE_RACERS * 2;     // the first digit of a place from the 10th on
    static const int OVERLAYS = PLACE_TENS + 1;
    static int GetMapPoint(int i) { return i < 8 ? 18 + i : 59 + (i - 8) * 2; }
    static int GetCarSign(int i) { return i < 8 ? 26 + i : 60 + (i - 8) * 2; }
    static bool IsCarSign(int overlay) { return (overlay >= 26 && overlay <= 33) || (overlay >= 59 && overlay < PLACE_TENS && overlay % 2 == 0); }
    cTextString *m_texts[17];                // +0x70
    cOverlay    *m_overlays[OVERLAYS];       // +0xb4
    struct cGreenHudArrowThing *m_arrow;     // +0x1a0 the green HUD arrow; ClearHUD hides it, StartHUD aims its fade camera
    // The checkpoint arrow, all read and written by UpdateCPArrow 0x004310a0. Names [inferred].
    float        m_arrowTime;                // +0x1a4 time left to fly while moving, else the phase of the bobbing
    int          m_arrowMode;                // +0x1a8 0 in front of the camera, 1 flying to the checkpoint, 2 over it, 3 flying back
    Vector       m_arrowVelocity;            // +0x1ac
    int          m_arrowCheckPoint;          // +0x1b8 the checkpoint it points at
    float        m_rage;                     // +0x1bc the racer's rage level, copied by StartHUD [name inferred]
    float        m_bestLap;                  // +0x1c0 best lap this race (<0 = none yet)  (UpdateRecordLapDisplay)
    float        m_recordTimer;              // +0x1c4 "new record" banner countdown (<0 = banner down)
    // The weapon icon, all read and written by UpdateWeaponIcon 0x00432310. Names from the class record in
    // the PS2 (USA) executable's debug data.
    float        WeaponTimer;               // +0x1c8 time in the current state / since the last icon
    float        WeaponCountDownTimer;      // +0x1cc until the next block of the running-out display
    int          WeaponMode;                // +0x1d0 -1 none, 0 drawing the icons, 1 held, 2 running out, 3 fading in again
    int          LastWeaponID;              // +0x1d4 the icon shown, 0..6
    int          NumWeaponsCycled;          // +0x1d8 icons shown so far while drawing
    float        WeaponsCycleChangeTime;    // +0x1dc time each icon stays while drawing
    float        CountDownTime;             // +0x1e0 CalcCountDownTimeForWeapon
    int          WeaponTimerCount;          // +0x1e4 blocks gone, 0..7
    float        PulseTime;                 // +0x1e8 CalcPulseTimeForWeapon
    float        InvPulseTime;              // +0x1ec 1 / PulseTime
    int          PulseCount;                // +0x1f0 flashes since the last block
    float        m_shownSpeed;               // +0x1f4 the speed the speedo displays (hysteresis)  (UpdateSpeedo)
    float        m_speedHold;                // +0x1f8 time the real speed has differed from m_shownSpeed
    cSoundEffect *m_sound;                   // +0x1fc the HUD's looping sound (ShutDownObject stops it)
    float        m_screenScaleX;             // +0x200 projected x scale (CalcScreenPosOfObject) [name inferred]
    float        m_screenScaleY;             // +0x204 projected y scale (GetObjectSize = 0x208)

    // 0x0042f490 (PS2 StartHUD__4cHUDFP10cLegoRacer) -- ORACLE-ATTESTED name and signature. Declared-only
    // here; the call site in cHUDManager::StartHUDOfMode7 0x00433050 is a masked reloc.
    void  InitialiseObject();               // 0x0042e070 (slot 4)
    void  StartHUD(cLegoRacer *racer);
    void  ClearHUD();                       // 0x00432d90 -- blank the 17 text slots, hide the 59 overlays
    // 0x004302c0 (PS2 SetOverlayCameraType__4cHUDFi @0x0033a4b0, 88 B) -- ORACLE-ATTESTED name and
    // signature. Stamps the camera-type word onto every widget the HUD owns: the 59 overlays @+0xb4 get
    // it at cOverlay+0x50, the 17 text strings @+0x70 at cTextString+0x238. Same two arrays ClearHUD
    // walks, in the opposite order. Called from cHUD::StartHUD 0x0042f490 (@0x0042f505).
    void  SetOverlayCameraType(int type);
    void  EndHUD();                         // 0x0042f600 -- ClearHUD(), then mark the mode word @+0x58 = 7
    // 0x00430090 (PS2 SetUpCarUpgrades__4cHUDFv @0x0033a190, 788 B) -- ORACLE-ATTESTED, renamed from
    // `Helper430090` on 2026-09-02 (tick 157). The prior comment here refused this name on the grounds
    // that it was "an INVENTED name ... re-attributed away in 2026-08-01" and that this address had
    // "no oracle symbol". BOTH CLAIMS ARE FALSE ABOUT THE ORACLE: LR2.MAP carries an ADDRESSED
    // cHUD::SetUpCarUpgrades() in hud.cpp, and it was unassigned. What 2026-08-01 actually removed was
    // the name sitting on the WRONG address; the name itself is the oracle's. Evidence for THIS address:
    // its callees are cCarUpgradeAwards::HasCarUpgrade(eCarUpgradeType) 0x00410e70 and
    // cCarUpgradeAwards::GetNumCarBonuses(eCarUpgradeType) 0x00410f50 -- it queries car upgrades and
    // bonuses and nothing else does; bare `ret` = zero args, matching (); and it is the SECOND of the
    // three unassigned hud.cpp symbols between StartHUD and UpdateObject, matching its PC position.
    // Non-virtual (direct call), so it belongs here, not on a view. Called from cHUD::SetUpHUD
    // 0x0042f620 (@0x0042f9ca) and from cHUDManager::NotifyBonusHasBeenAwarded 0x00433130 (@0x00433149)
    // -- both are exactly when a car-upgrade/bonus readout would need rebuilding.
    void  SetUpCarUpgrades();
    // 0x0042f620 (PS2 SetUpHUD__4cHUDFv @0x003394e0, 3236 B) -- ORACLE-ATTESTED. Builds the whole HUD:
    // 31 GetHUDPosition lookups, 19 each of cTextString SetPosition/SetLayer/SetFont/SetScale, then
    // primes every sub-display (UpdateMap/UpdateLap/UpdateRaceTimes/UpdateBonusTimer/SetRecordText/
    // UpdateRacePosition/UpdateSpeedo/UpdateRageGauge/UpdateGoldenBrick) and calls SetUpCarUpgrades.
    void  SetScreenHolds();                       // port
    void  SetUpHUD();
    void  UpdateMap();                      // 0x0042d6e0 (PS2 UpdateMap__4cHUDFv) -- owner is HUD Map.cpp
    void  SetRecordText();                  // 0x00430d20 (PS2 SetRecordText__4cHUDFv) -- best-lap name/time display
    // 0x004321f0 (PS2 UpdateGoldenBrick__4cHUDFv 0x33cd70) -- refresh the "collected/total" golden-brick
    // counter. NAME CORROBORATED BY ITS CALLEES, not by the body alone: it calls 0x00410cb0 =
    // cGoldenBrickAwards::GetNumGoldenBricks (byte-DONE) and 0x004b3b70 = cTextString::SetText (byte-DONE).
    void  UpdateGoldenBrick();
    // The two timings UpdateWeaponIcon 0x00432310 takes for the icon of the weapon in use. The PS2 has no
    // such functions; names [inferred].
    float CalcCountDownTimeForWeapon(struct cLegoWeapon *weapon);       // 0x00432260
    float CalcPulseTimeForWeapon(struct cLegoWeapon *weapon);  // 0x004322a0
    // 0x00430ad0 (PS2 UpdateRaceTimes__4cHUDFv 0x33b040) -- refresh the three race-time readouts.
    // Name corroborated by callees, all byte-matched: cTimerText::cTimerText 0x004c1650,
    // cTimerText::ConvertTimeToText 0x004c16a0, cHUDPositions::GetHUDPosition 0x0042dd40,
    // cTextString::SetText 0x004b3b70.
    void  UpdateRaceTimes();
    // 0x00430b80 (PS2 UpdateBonusTimer__4cHUDFv 0x33b150) -- refresh the bonus-game countdown readout.
    // Name corroborated by callees, all byte-matched: cTimerText::cTimerText 0x004c1650,
    // cTimerText::ConvertTimeToText 0x004c16a0, cTextString::SetText 0x004b3b70,
    // cHUDPositions::GetHUDPosition 0x0042dd40, cTextString::SetScale 0x004b3e50.
    // This is the function whose PS2 twin pinned cHUDPositions and the manager-at-+0x60 chain (see above).
    void  UpdateBonusTimer();
    // 0x004309c0 (PS2 UpdateLap__4cHUDFv 0x33aec0) -- rebuild the lap counter text ("cur" or "cur/total").
    // Returns the current lap. Name corroborated by cTextString::SetText 0x004b3b70 (byte-matched) and by
    // the gpRaceData+8 == 5 record-attack test this TU already documents.
    int   UpdateLap();
    // 0x00430bf0 (PS2 UpdateRecordLapDisplay__4cHUDFf 0x33b1d0) -- tick the "new record" banner: count its
    // display timer down and clear it when it expires, or raise it when a fresh best lap is set.
    // Name corroborated by callees, all rowed: cTextString SetFont/SetLayer/SetScale/SetPosition/SetText,
    // cHUDPositions::GetHUDPosition and cHUD::SetRecordText.
    void  UpdateRecordLapDisplay(float dt);
    // 0x00430f60 (PS2 UpdateSpeedo__4cHUDFv 0x33b650) -- drive the three speedometer digit overlays.
    // Name corroborated by cOverlay::SetVisibility 0x004b2e20 (byte-matched, one call per digit) and by the
    // 0x14-byte texture-UV blocks it copies out of g_overlayTexMgr.
    void  UpdateSpeedo();
    void  UpdateRacePosition();             // 0x00430ee0 (PS2 UpdateRacePosition__4cHUDFv) -- position icon + text
    // 0x00432ae0 (PS2 UpdateTarget__4cHUDFv @0x33d930 -- LR2.MAP:4876 symbol row + LR2.MAP:18622
    // .text row, size 0x198, owner hud.cpp). It asks the weapon singleton for the racer's weapon
    // (`8b 0d a4 44 55 00` mov ecx,[0x005544a4] @0x00432aeb, then cWeaponsManager::DoesRacerHaveAWeapon
    // 0x00490130 via `e8 2cd60500` @0x00432aff) and vcalls the answer. ONE epilogue
    // (`5f 5e 5d 5b 83 c4 1c` + BARE `c3` @0x00432c26) and it writes no EAX: thiscall, no stack args,
    // void.
    virtual int UpdateObject(float dt);     // slot 6  0x00430300 (PS2 0x0033a510)
    void  UpdateCPArrow(float dt);          // 0x004310a0 (PS2 UpdateCPArrow__4cHUDFf)
    void  UpdateStealWeaponIcons();         // 0x004328d0 (PS2 0x0033d680)
    void  UpdateWeaponIcon(float dt);       // 0x00432310 (PS2 0x33ce00)
    void  UpdateTarget();
    void  UpdateNetworkRaceResultsText();   // 0x004307a0 (PS2 0x33ac20)
    void  UpdateRageGauge(float dt);        // 0x00431f10 (PS2 0x33c920)
    // 0x00432c30 (PS2 CalcScreenPosOfObject__4cHUDFP7cObjectR6sPointRf @0x33dad0 -- LR2.MAP:4875 symbol
    // row + LR2.MAP:18623 .text row, size 0x20c, owner hud.cpp). DECLARED-ONLY: the tree needs the call
    // reloc from UpdateTarget (`e8 e3000000` @0x00432b48), whose result is tested (`85 c0` test eax,eax
    // @0x00432b4d) -> int. BOTH of its epilogues are `83 c4 3c` + `c2 0c 00` RET 0xc (@0x00432d7c and
    // @0x00432d86) = THREE stack args, and the mangling fixes their types exactly:
    // (cObject*, sPoint&, float&). Same `struct sPoint` idiom as cHUDManager::CalcMapPosition below.
    int   CalcScreenPosOfObject(cObject *obj, struct sPoint &pt, float &dist);
    void  ShutDownObject();                 // 0x0042f3f0 (slot 7) stop sound + free overlay/text arrays + sub-obj + base
    int   GetSTNDTHTextID(int place);       // 0x00432e00 (place 1..3 -> st/nd/rd string id, else 4th)
    virtual int   GetObjectSize() { return 0x208; }                  // 0x004472f0
    virtual ~cHUD();                        // ??_G 0x0042e040 compiler-generated; 0x0042e060 (virtual via cObject)
};

// cHUDManager — owns/creates the per-racer cHUDs (name "HUD Manager" @0x53e7c8, ctor 0x00432e40 =
// cHUDManager(sInitHUDManager*), vtable 0x00530940, size 0x3f4; made in the cRaceManager game-mode setup).
// ??_G scalar-deleting-dtor 0x00432e90; real ~cHUDManager 0x00432eb0. PS2 hud.cpp.
struct cLegoRacer;   // forward (only its identity is compared)

// cHUDManager::ShutDownObject walks m_huds (+0x58, count +0x60): virtual ShutDownObject + delete per cHUD.
// NOTE (28z): EndHUD 0x0042f600 was briefly declared on the (since removed) cHUDSub view in 28x. It belongs on cHUD -- the
// real class the +0x58 array holds -- because the OG calls it NON-virtually, so a view declaration
// would have minted `?EndHUD@cHUDSub@@QAEXXZ` as a SECOND symbol for one OG function. The virtual
// slots above still need the view (cHUD does not declare them); only the direct call moved.
// The overlay-texture-manager singleton @0x00554488 is g_overlayTexMgr (OverlayTextures.h). This header
// used to carry its own `struct cHUDOverlayTexMgr { void RemoveHUDTextures(int); }` + `gHUDOverlayTexMgr`
// pair for the same object -- two extra symbols, since C++ mangles the type into both the data symbol and
// the method. ATTESTED: LR2.MAP has `RemoveHUDTextures__22cOverlayTextureManagerFi` in Overlay Textures.cpp,
// and cOverlayTextureManager::RemoveHUDTextures (0x00434b20) is already declared AND defined in this tree.
// Collapsed 2026-07-30 (alias closure).
#include "OverlayTextures.h"   // cOverlayTextureManager + g_overlayTexMgr @0x00554488
#include "Point.h"             // sPoint (cHUDManager::m_mapOrigin)

// cHUDManager's spawn descriptor (LR2.MAP __ct__11cHUDManagerFP15sInitHUDManager). The 13 dwords of the base are copied in
// one piece in cGameManager::LoadFoyer 0x004096a7 and LoadTrack; the constructor is [inferred].
struct sInitHUDManager : sInitCObject {
    int mapMode;   // +0x34  -> cHUDManager::m_mapMode [name inferred]
    sInitHUDManager(const sInitCObject &object, int mode) : sInitCObject(object), mapMode(mode) {}
};

struct cHUDManager : cObject {
    // RE-ATTRIBUTED 2026-08-01. This was declared as `cHUD::SetUpCarUpgrades` -- wrong CLASS and an
    // invented NAME. LR2.MAP attests TWO distinct methods of this name:
    //   NotifyBonusHasBeenAwarded__11cHUDManagerFv     PS2 0x33e420  <- this one, PC 0x00433130
    //   NotifyBonusHasBeenAwarded__17cBonusGameManagerFv PS2 0x3144e0 <- the BonusGames caller
    // The twin of cStoryManager::ActivateCheat calls the cHUDManager one at exactly this position, and the
    // PC receiver is g_hudManager @0x00554480 -- which the comment below already established is the
    // MANAGER, not a cHUD. That mismatch is why src/bonusgame/BonusGamesCommon.cpp had to cast
    // `((cHUD *)g_hudManager)`; with the method on the right class the cast is gone.
    void NotifyBonusHasBeenAwarded();       // 0x00433130 (re-scan racers for upgrade icons)

    // 30.11.2026: REAL cObject base (was pad00[0x64]) -- see cHUD. The HUD array @+0x58 holds 1 or 2 HUDs
    // (one per screen) with the count @+0x60 (InitialiseObject / ShutDownObject / ClearAllHUDs).
    cHUD         *m_huds[2];                // +0x58
    int           m_numHUDs;                // +0x60
    cHUDPositions hudPositions;             // +0x64  the HUD layout table (0x36c bytes)
    int           m_mapMode;               // +0x3d0 0 = race map (CalcMapParameters + HUD texture set index) [inferred]
    // The mini-map transform: sole writer CalcMapParameters 0x0042d270, reader CalcMapPosition 0x0042d5f0
    // (PS2 reads the same offsets). Names [inferred] from the CalcMapParameters arithmetic (discovery
    // docs/ai/discovery/HudMap.md); corner1/corner3 = the "cMapMarker" corner objects.
    float         m_mapRotA;               // +0x3d4 (dX*diag2 - dZ*diag1) / (dX^2 + dZ^2)
    float         m_mapRotB;               // +0x3d8 (dZ*diag2 + dX*diag1) / (dX^2 + dZ^2)
    sPoint        m_mapOrigin;             // +0x3dc corner1 position x, z
    sPoint        MapSize;                 // +0x3e4 HUD position 0x42 or 0xf, aspect-fitted; cHUD::SetUpHUD passes it to SetSize
    float         m_mapScaleX;             // +0x3ec MapSize.x / diag2
    float         m_mapScaleY;             // +0x3f0 MapSize.y / diag1
    // [inferred] name. Every lookup made by cHUD::SetUpHUD loads the manager first and then adds 0x64 to it (0x0042f6cc).
    const sPoint &GetHUDPosition(int type) { return *hudPositions.GetHUDPosition(type); }
    // 0x0042d5f0 (PS2 CalcMapPosition__11cHUDManagerFR6VectorR6sPoint) -- world position -> map point.
    void CalcMapPosition(Vector &world, struct sPoint &out);

    // 0x00432ec0 (vtable slot 4) -- init the embedded cHUDPositions table, load the HUD texture set, build
    // one cHUD per screen (1, or 2 in split-screen) into the +0x58 array, and flag each with 0x400000.
    void  InitialiseObject();               // 0x00432ec0
    // 0x0042d270 (PS2 CalcMapParameters__11cHUDManagerFv 0x336fd0, HUD Map.cpp) -- declared-only; the call
    // site is a masked reloc. Looks the four map-corner objects up by name to derive the map transform.
    void  CalcMapParameters();              // 0x0042d270
    void  ShutDownObject();                 // 0x00433000 (slot 7) shut down/delete sub-objs + remove HUD textures + base
    void  SetHUDArrowEnabled(cLegoRacer *racer, int enabled);  // 0x004330c0
    // 0x00433050 (0x36). **NAME IS A PLACEHOLDER, NOT ORACLE-ATTESTED** -- the tempting bracket against
    // its neighbour ClearAllHUDs' PS2 predecessor GetHUDForRacer(cLegoRacer*) is REJECTED: that one
    // RETURNS a cHUD*, this one is a void scan. The placeholder does at least describe the body exactly:
    // find the HUD in the +0x58 array whose mode word @+0x58 is 7 and call the ATTESTED
    // cHUD::StartHUD(racer) 0x0042f490 on it. Caller: cBonusGameManager::Restart 0x00497090.
    void  StartHUDOfMode7(cLegoRacer *racer);                  // 0x00433050 [PLACEHOLDER NAME]
    // NAME ATTESTED: LR2.MAP has ClearAllHUDs__11cHUDManagerFv (hud.cpp, PS2 0x0033E2C0). Four TUs used to
    // declare this one function on four invented classes (cBGHudMgr, cBattleHUDMgr, cFoyerHudMgr, and a
    // BonusGames cHUD view) -- four mangled names for it. Collapsed here 2026-07-30.
    void  ClearAllHUDs();                   // 0x00433090  [PS2-attested cHUDManager::ClearAllHUDs]
    virtual int   GetObjectSize() { return 0x3f4; }                  // 0x00432e80
    cHUDManager(struct sInitHUDManager *init);          // 0x00432e40 (PS2 __ct__11cHUDManagerFP15sInitHUDManager)
    virtual ~cHUDManager();                 // ??_G 0x00432e90 compiler-generated; 0x00432eb0 (virtual via cObject)
    struct cHUD *GetHUDForRacer(cLegoRacer *);                          // LR2.MAP, no PC body identified; return type [inferred]
};
LR2_CHECK(sizeof(cHUDManager) == 0x3f4);   // GetObjectSize 0x00432e80 = 0x3f4

// The HUD-manager singleton POINTER. The name is REPO-LOCAL (LR2.MAP carries no data symbol for it --
// Game Control.cpp's .sdata holds only gpGameData/gpRaceData, so the PS2 build likely kept it inside
// gTheGameManager and the PC build hoisted it to a global). The TYPE is attested via ClearAllHUDs above.
//
// RESOLVED 2026-07-31 (this was an explicit open TODO here; both halves of it are now answered).
// The question was: three TUs call the attested cHUDManager::ClearAllHUDs on 0x00554480, yet BonusGames.h
// read the same pointer as a `cHUD *` with a set at +0x64, whose accessor (0x0042dd40) NPCText.cpp called
// sTagTable::GetTag. Either cHUDManager also carried a +0x64 set, or a consumer had the wrong pointer.
// The PS2 twin of cHUD::UpdateBonusTimer (PC 0x00430b80) settles it -- it calls
//   GetHUDPosition__13cHUDPositionsF16eHUDPositionType( *(int *)(cHUD + 0x60) + 100, 0x3e )
// i.e. a cHUD reaches the table through a POINTER at its own +0x60, then +0x64 of THAT object. So:
//   * the +0x64 set is a cHUDPositions (attested class, own TU "HUD Positions.cpp"), NOT an item set and
//     NOT a tag table -- BOTH in-tree names were invented, and the answer was a THIRD name;
//   * 0x00554480 is the cHUDManager (as ClearAllHUDs already implied) and carries cHUDPositions at +0x64;
//   * the `cHUD *` cast in BonusGames.h was the WRONG READING -- it is the manager, not a HUD.
// STILL OPEN (narrower, and deliberately not guessed): what the returned record actually holds. Callers
// disagree -- UpdateBonusTimer takes the first dword as a float scale, NPCText reads 8 bytes as a colour
// pair. Hence sHUDPosition is left opaque and consumers cast at the call site.
// 0x00554480 is gTheGameManager.m_hudMgr (+0x88): the stand-alone g_hudManager extern is gone
// (split-variable debt closed 2026-12-16).
// NO SECOND cHUDManager EXISTS. The line this replaces declared 0x00554478 as a second cHUDManager
// (`g_bgHudManager`, "a DIFFERENT object of the same class (bonus-game HUDs)") -- that identity was
// INVENTED and it is WRONG. Measured in the retail image: every one of the 8 callers of the attested
// cHUDManager::ClearAllHUDs (0x00433090) does `mov ecx,[0x00554480]` (loads at 0x00406691, 0x00406894,
// 0x0040c2eb, 0x0040c36f, 0x0040e783, 0x0043aa83, 0x0049709e, 0x004971dd) and NONE loads 0x00554478.
// 0x00554478 is the cBattleManager singleton -- four of its 9 absolute reads pass the value as `this` to
// ledger-attested cBattleManager methods: RestartBattle 0x00406930 (load 0x00427ff3), QuitBattle
// 0x00406960 (0x0042818c, 0x00493fd5), GetFightPosition 0x00406980 (0x00430efb), GetOpponent 0x004067e0
// (0x004312cd); RestartBattle's own body writes `this`+0x58 (0x0040693c), which is the [slot]+0x58 that
// cHUD::UpdateObject and cLegoRacer::ProcessNormalRacerCamera read in battle mode. It is declared as
// `g_battleMgr` in BattleManager.h (the class owner). Packet:
// docs/evidence/hud/evidence-00554478-singleton-2026-10-16.md

// cGreenHudArrowThing — a small cGeneralMobile-derived HUD arrow (hud.cpp). Carries a material handle
// @+0x18c. Modelled flat; only the teardown is reconstructed. PS2 hud.cpp (0x33e540..).
// Base: the ctor 0x0042f140 sets cGeneralMobileFadable's three fields, and slot 0 of its vtable 0x00530830 is that
// class's deleting destructor 0x0042f3a0.
struct cGreenHudArrowThing : cGeneralMobileFadable {
    cGreenHudArrowThing(eObjType type, sInitGeneralMobile *init);   // 0x0042f140 (param typed 16.12.2026, was void *)

    int  m_material;             // +0x18c  renderer material handle (InitialiseObject loads, ShutDownObject frees)
    int  m_cameraRelative;       // +0x190  [inferred] Render 0x004332d0: 1 = draw at an offset from the camera
    void InitialiseObject();     // 0x00433160 (slot 4): base init + build/register the material @+0x18c
    void Render();               // 0x004332d0 (PS2 0x0033e580)
    void SetZTesting(int enabled);  // 0x00433400: toggle the z-test flag + z value on every mesh vertex
    void ShutDownObject();       // 0x004332b0 (slot 7): free material @+0x18c then base teardown
};

LR2_CHECK(sizeof(cGreenHudArrowThing) == 0x194);
LR2_CHECK(offsetof(cHUD, manager) == 0x60);
LR2_CHECK(offsetof(cHUD, m_texts) == 0x70);
LR2_CHECK(offsetof(cHUD, m_arrow) == 0x1a0 + MORE_RACERS * 8 + 4);
LR2_CHECK(sizeof(cHUD) == 0x208 + MORE_RACERS * 8 + 4);
LR2_CHECK(offsetof(cHUDManager, hudPositions) == 0x64);

// Compiler-emitted vtables: address claims only (reloc_target_check).
extern int cHUD_vtable;                          // 0x00530788 (cHUD::__vt); reloc-masked in the match
extern int cHUDManager_vtable;                  // 0x00530940 (cHUDManager::__vt)

extern const char *BonusMapTexture;   // 0x0053fc4c

#endif // LR2_HUD_H
