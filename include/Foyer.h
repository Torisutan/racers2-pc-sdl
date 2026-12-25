#ifndef LR2_FOYER_H
#define LR2_FOYER_H

#include "FileName.h"   // sFileName (128B) — the jump-point script name buffer

// foyer.cpp — cFoyerManager: the front-end "foyer" hub controller (world/race/bonus jump points,
// hotspots, start positions, screen fades). PS2 oracle: foyer.cpp (0x294a70-0x296078). PC cluster
// ~0x0043aa60-0x0043b8e0, anchored via the "Game Data\scripts\%s" jump-point path string
// (GetJumpPointScriptFileName @0x43aec0) + "Foyer Manager" object name.
//
// cFoyerManager fields (PC == PS2 offsets, no +4 shift):
//   +0x58 int   m_state
//   +0x5c int   m_stateParam
//   +0x68 cFoyerHotSpot* m_hotSpots[]    (indexed by hotspot type)
//   +0x9c cFoyerStartPos* m_startPos[13]
//   +0xd0 Vector m_targetPos ; +0xdc int m_hasTarget ; +0xe0 int m_targetWorld
//
// The container-style Register/Unregister methods ARE present as standalone PC functions at
// 0x0043a410-0x0043a460 (the earlier "inlined away" note was wrong — they live just below the
// hub methods, keyed off the child object's own slot index @ hotSpot+0x68 / startPos+0x74).

#include "Maths.h"   // Vector - spine type (was a local POD copy; the OG Vector has ctors)
#include "Object.h"  // cObject spine base (0x58 bytes, polymorphic) -- the base of everything below
struct cLegoRacer;   // LegoRacer.h -- the foyer's driven racer (only held by pointer here)
struct cEventList;   // EventList.h -- the jump-point script slots (only held by pointer here)

// cPositionalObj — a positional cObject in foyer.cpp. GetObjectSize == 0x64 == cObject (0x58) + one
// Vector, and every positional object this TU reads (trigger objects, hotspots, challenge markers)
// carries its world position at +0x58 (SetFoyerTargetTrigger/SetFoyerTargetHotSpot copy it out whole).
struct sInitPositionalObj : sInitCObject {     // [inferred]
    Vector position;       // +0x34
};
struct sInitDirectionalObj : sInitPositionalObj {     // [inferred]
    Quaternion orientation;   // +0x40
};
struct cPositionalObj : cObject {
    Vector m_position;     // +0x58
    cPositionalObj(sInitPositionalObj *init) : cObject(9, init, 0), m_position(init->position) {}
    virtual int GetObjectSize() { return 0x64; }   // 0x0040ed40 (PS2 cPositionalObj::GetObjectSize) -- return 0x64
};

// cDirectionalObj — a directional cObject in foyer.cpp (derives from the positional base). Its
// GetObjectSize @0x0040ed50 sits directly below cPositionalObj's in the foyer.cpp .obj cluster.
// 0x74 == 0x64 + a second Vector (+0x64, the orientation SetChallengePositions hands to SetOrientation)
// + one dword (+0x70) no function in foyer.cpp touches.
struct cDirectionalObj : cPositionalObj {
    // 03.12.2026: a QUATERNION, not Vector + pad. Foyer.cpp hands &+0x64 to the node's SetOrientation
    // (cMobilePhysics slot 9, SetOrientation(const Quaternion&)), and PS2 cActorPositionEvent::Execute
    // passes the same +0x64 of its marker to SetOrientation__12cScriptActorFRC10Quaternion.
    Quaternion m_orientation;   // +0x64..+0x73
    cDirectionalObj(sInitDirectionalObj *init) : cPositionalObj(init), m_orientation(init->orientation) {}
    virtual int GetObjectSize() { return 0x74; }   // 0x0040ed50 (PS2 cDirectionalObj::GetObjectSize) -- return 0x74
};

// cFoyerHotSpot — a foyer hotspot trigger (owner TU src/foyer/Hotspots.cpp: position +0x58, squared
// radius +0x64). Its hotspot type -- the manager's m_hotSpots[] slot -- is @+0x68 (Register/Unregister).
// Base inferred from the layout (position @+0x58 == cPositionalObj). TODO: PS2 RTTI/vtable confirmation.
// Base CONFIRMED 18.12.2026: PS2 MakeGameObj__21cRegisterFoyerHotSpotFiPv 0x002964b0 stores __vt__14cPositionalObj
// then __vt__13cFoyerHotSpot (PC 0x0052f848 / 0x00530fc4). Record field names [inferred].
struct sInitFoyerHotSpot : sInitPositionalObj {
    float radius;          // +0x40  squared into m_radiusSq
    int   type;            // +0x44 -> m_type
};
// Types of the LR2.MAP signatures cFoyerManager::DoScreenFade(eFoyerStateType) and SetFoyerTargetHotSpot(eFoyerHotSpotType): the ten
// states of UpdateObject 0x0043a480 and the 13 slots of m_hotSpots. Enumerator spellings are [inferred].
enum eFoyerStateType {
    FOYER_STATE_0 = 0, FOYER_STATE_1, FOYER_STATE_2, FOYER_STATE_3, FOYER_STATE_4,
    FOYER_STATE_5, FOYER_STATE_6, FOYER_STATE_7, FOYER_STATE_8, FOYER_STATE_9
};
enum eFoyerHotSpotType {
    FOYER_HOT_SPOT_0 = 0, FOYER_HOT_SPOT_1, FOYER_HOT_SPOT_2, FOYER_HOT_SPOT_3, FOYER_HOT_SPOT_4,
    FOYER_HOT_SPOT_5, FOYER_HOT_SPOT_6, FOYER_HOT_SPOT_7, FOYER_HOT_SPOT_8, FOYER_HOT_SPOT_9,
    FOYER_HOT_SPOT_10, FOYER_HOT_SPOT_11, FOYER_HOT_SPOT_12
};

struct cFoyerHotSpot : cPositionalObj {
    float m_radiusSq;      // +0x64
    int   m_type;          // +0x68  slot in cFoyerManager::m_hotSpots[]
    // No PS2 ctor symbol: inline, expanded into cRegisterFoyerHotSpot::MakeGameObj on both platforms.
    cFoyerHotSpot(sInitFoyerHotSpot *init)
        : cPositionalObj(init), m_radiusSq(init->radius * init->radius), m_type(init->type) {}
    void InitialiseObject();                            // 0x0043c2f0 (body in Hotspots.cpp)
    void ShutDownObject();                              // 0x0043c310
    int  CheckObjectActivation(const Vector &p) const;  // 0x0043c330
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded; PS2 0x00296490)
    int  GetObjectSize();                          // PS2 0x002964a0
};

// cFoyerStartPos — a foyer start-position marker, 0x78. Chain ATTESTED (discovery docs/ai/discovery/Foyer.md):
// MakeGameObj stores the cPositionalObj (0x0052f848), cDirectionalObj (0x00530e00) and cFoyerStartPos (0x00530dac)
// vtables in turn, and the PS2 dtor unwinds cFoyerStartPos -> cDirectionalObj -> cPositionalObj -> cObject.
// No PS2 ctor symbol exists = inline header ctor. Record/field names [inferred].
struct sInitFoyerStartPos : sInitDirectionalObj {
    int slot;                                       // +0x50 -> m_slot
};
struct cFoyerStartPos : cDirectionalObj {
    int   m_slot;          // +0x74  slot in cFoyerManager::m_startPos[] (Register/UnregisterStartPos, [0,13))
    cFoyerStartPos(sInitFoyerStartPos *init) : cDirectionalObj(init), m_slot(init->slot) {}
    virtual int  GetObjectSize() { return 0x78; }   // 0x0043a2a0 -- MAP multidef => in-class
    virtual void InitialiseObject();                // 0x0043a2b0 (MAP global; body in foyer.cpp)
    virtual void ShutDownObject();                  // 0x0043a2d0 (MAP global; body in foyer.cpp)
};

// cRegisterFoyerStartPos — the object-registry factory (file-scope RegisterFoyerStartPos 0x0056cb90, defined in
// Foyer.cpp; ctor inlined into the dynamic initializer 0x0043a1e0). MakeGameObj is MAP multidef = in-class; same
// byte-identical shape as RaceStart.cpp's factories.
#include "ClassRegistration.h"
struct cRegisterFoyerStartPos : cClassRegistration {
    cRegisterFoyerStartPos() : cClassRegistration("cFoyerStartPos") {}
    void *MakeGameObj(int /*version*/, void *initData)  // 0x0043a200 (PS2 0x00296200)
    {
        sInitFoyerStartPos *init = (sInitFoyerStartPos *)initData;
        init->SetSleepingUpdate(1);
        return new cFoyerStartPos(init);
    }
};

// The screen fader is gTheGameManager.m_secondaryFxMgr->m_effect (cSecondaryEffectsManager +0x58 ->
// cEffectScreenFades::ScreenFade 0x00478dd0, LR2.MAP-attested). The old cFadeHost/cFader stand-ins and the
// transitional g_fadeHost extern were retired 2026-12-10.
// Foyer session / jump-point globals (both pointers).
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
// 0x00554484 is ONE object; the `((char *)g_storyMgr)` view is kept as a CAST (a cast-only view adds no symbol).
#include "RaceControl.h"   // g_storyMgr @0x00554484

// Layout (PC == PS2 offsets). Every field below is
// read or written by a method of this TU; names are behavioural (no oracle field names exist).
struct sInitFoyerManager : sInitCObject {
    sInitFoyerManager(const sInitCObject &base) : sInitCObject(base) {}
};

struct cFoyerManager : cObject {
    cFoyerManager(sInitFoyerManager *init);   // 0x0043a2f0 (PS2 0x00294a70)
    int         m_state;              // +0x58  eFoyerStateType (2 script, 3 fading, 4 race, 5 world, 9 exit)
    int         m_stateParam;         // +0x5c  state to enter once the fade completes
    int         m_exitPoint;          // +0x60  jump-point exit code (world + 8), set by ActivateJumpPointScript
    cLegoRacer *m_racer;              // +0x64  the foyer's driven racer
    const cFoyerHotSpot  *m_hotSpots[13];   // +0x68  indexed by hotspot type (registered by the child)
    const cFoyerStartPos *m_startPos[13];   // +0x9c  indexed by start-pos slot (registered by the child)
    Vector      m_targetPos;          // +0xd0
    int         m_hasTarget;          // +0xdc
    int         m_targetWorld;        // +0xe0
    int         m_committed;          // +0xe4  non-zero: a foyer target is committed (blocks SetTargetPos)
    int         m_pending;            // +0xe8  rolled into m_committed by Begin()
    cEventList *m_jumpScripts[25];    // +0xec  [world * 5 + jump type] script handles
    cEventList *m_activeScript;       // +0x150
    int         m_activeScriptId;     // +0x154
    float       m_textTime;           // +0x158  seconds left of the text state 7 shows [name inferred] (0x0043a93d)

public:
    virtual int UpdateObject(float dt);        // 0x0043a480 (PS2 0x00294d90)
    virtual ~cFoyerManager();                  // 0x0043a3b0 (PS2 0x00294c30)
    void InitialiseObject();                   // 0x0043a3c0 (PS2 0x00294c90)
    int  GetObjectSize();                      // 0x004954a0, folded (PS2 0x00296070) -- returns 0x15c
    void GoToWorld(int world);                 // 0x0043aac0
    void GoToRace(int race);                   // 0x0043aaf0
    void GoToBonus(int world, int bonus);      // 0x0043ab40
    void DoScreenFade(int state);              // 0x0043ab70
    void FreezePlayers(int freeze);            // 0x0043aba0 (PS2 0x295600)
    void QuitFoyer();                          // 0x0043aab0
    void EndFoyer();                           // 0x0043aa60 (PS2 0x295470)
    int  GetTargetPos(Vector& out);            // 0x0043abf0
    void SetTargetPos(int mode);               // 0x0043ac30 (dispatcher; def elsewhere in .obj)
    void SetFoyerTargetTrigger(int idx);       // 0x0043acb0
    void SetFoyerTargetHotSpot(int type);      // 0x0043ad10
    void NotifyScriptHasStarted(int idx);        // 0x0043afb0 (TODO PS2 name)
    void ActivateJumpPointScript(int world);     // 0x0043b000 (PS2 0x295b00)
    void DestroyJumpPointScripts(int world);     // 0x0043ae20 (PS2 0x00295940)
    void LoadJumpPointScripts(int world);        // 0x0043ad60 (PS2 0x00295830)
    // 0x0043aec0 — builds the script file name for grid cell (world,row,col).
    void GetJumpPointScriptFileName(sFileName &out, int world, int row, int col);

    // 0x0043b070 (PS2 0x00295bc0). Oracle-attested name; identity settled by THREE independent
    // signals (PS2->PC order across 16 consecutive rowed methods, the bare `ret` = no arguments, and
    // the "boss_barrier"/"boss_barrier2" strings it looks up). Additive non-virtual.
    void SetBossGate();
    // 0x0043b1f0 (PS2 0x00295e40, 0x22c) -- the SetBossGate neighbour; `ret 4` = one
    // argument, matching the oracle's SetChallengePositions(int). Not yet reconstructed.
    void SetChallengePositions(int mode);

    void Begin();                                     // 0x0043a3d0  PS2 cFoyerManager::Begin 0x294ca0
    void RegisterHotSpot(const cFoyerHotSpot* hs);    // 0x0043a410
    void UnregisterHotSpot(const cFoyerHotSpot* hs);  // 0x0043a420
    void RegisterStartPos(const cFoyerStartPos* sp);  // 0x0043a440
    void UnregisterStartPos(const cFoyerStartPos* sp);// 0x0043a460
    void FollowTheArrow();                                              // LR2.MAP, unused; return type [inferred]
};

// The foyer's script/challenge tables. NAMES ATTESTED (LR2.MAP foyer.cpp): ScriptNames/ScriptNamePrefixes/ScriptNameDirs (.data 20 B = 5 ptrs: 'jump short'.., 'sandy'.., 'sandy island'..), Triggers/Racers (.data 16 B: '*challenge' triggers / the 4 characters), Positions (.data 32 B = 8 markers). Matched by size + contents read from the image.
extern const char *ScriptNames[];     // 0x00541c0c
extern const char *ScriptNamePrefixes[];   // 0x00541c20
extern const char *ScriptNameDirs[];     // 0x00541c34
extern const char *Racers[];        // 0x00541c58 -- 4 character names ("policeman" @0x00541c68)
extern const char *Triggers[];         // 0x00541c48 -- 4 trigger names ("policemanchallenge" @0x0053eba8)
extern const char *Positions[];         // 0x00530c7c -- 8 marker names, two per character

#endif // LR2_FOYER_H
