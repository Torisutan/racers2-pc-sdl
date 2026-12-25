#ifndef LR2_BATTLEMANAGER_H
#define LR2_BATTLEMANAGER_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject::RealDtor 0x004a2ed0 (the real base destructor body)

// Battle Control.cpp — cBattleManager: controls a 2-player battle. Queries the game session (racer list)
// and holds per-racer fight positions. PS2 oracle: Battle Control.cpp. PC cluster 0x00406040-0x00406b20.
//
// CLASS ANCHOR (corrected 2026-07-12): cBattleManager = the "Battle Manager"-named cObject (name @0x53e570)
// built by ctor 0x00406040 (vtable 0x0052f444, size 0xc4, dtor 0x004060a0, ??_G scalar-deleting-dtor
// 0x00406080). The +0x68 fight-position array (stride 0xc, read by GetFightPosition) does NOT fit in the
// 0x6c-byte sibling built at 0x00406ab0 (vtable 0x0052f4c0) — that neighbor is a distinct battle sub-object,
// not this class. (Earlier notes anchored the ctor to 0x406ab0/vtable 0x52f4c0 by mistake.)
//
// Session global (0x53e3c0): +0x18 racer count, +0x28 racer* array (stride 4). Manager fields: +0x58,
// +0x68 fight-position array (stride 0xc).

struct cLegoRacer;

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 -- the canonical getter

#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
// 0x00554454 is that block's SECOND FIELD; this TU used to declare it as a separate int
// `g_battleQuitFlag2`, one more symbol overlapping g_quitState (alias collapse, 2026-07-30). Use .b.

// --- cBattleManager::EndBattle callees. Every name is from the PS2 twin (0x002db300); every receiver
// --- address is read off the OG listing, not guessed.
#include "Secondaries.h"   // cSecondaryManager + g_secondaryManager @0x00554470
#include "Hud.h"   // cHUDManager (ClearAllHUDs 0x00433090, PS2-attested) + g_hudManager @0x00554480
#include "WeaponsManager.h"   // cWeaponsManager + g_weaponsManager @0x005544a4
// cGameManager is an OBJECT AT 0x005543f8 (the OG does `mov ecx,0x5543f8`, the immediate itself).
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (OBJECT, not a pointer)

// The placeholder-virtual view for the racer slot EndBattle vcalls. PS2 reaches both at slot+8
// (0x8c -> 0x84, 0x78 -> 0x70), the documented PS2 = PC + 8.
// (Former cBattleView: its slot 33 is cNetworkManager::SetBroadcastingControlData(int) on gpNetworkManager @0x00549fbc
// -- PS2 EndBattle vcalls +0x8c = PS2 slot 33 of __vt__15cNetworkManager; retired 2026-12-11.)
struct cBattleRacer {   // each session racer; slot 28 (+0x70)
    virtual void r00();virtual void r01();virtual void r02();virtual void r03();virtual void r04();
    virtual void r05();virtual void r06();virtual void r07();virtual void r08();virtual void r09();
    virtual void r10();virtual void r11();virtual void r12();virtual void r13();virtual void r14();
    virtual void r15();virtual void r16();virtual void r17();virtual void r18();virtual void r19();
    virtual void r20();virtual void r21();virtual void r22();virtual void r23();virtual void r24();
    virtual void r25();virtual void r26();virtual void r27();
    virtual void EndBattleNotify();       // slot 28 -> +0x70
    // Non-virtual, on the same object: cLegoRacer::FreezePlayer (also in LegoRacer.h, but
    // cLegoRacer is only forward-declared here).
    void FreezePlayer(int freeze);        // 0x004496a0
};


// One racer's battle scoreboard entry (cBattleManager +0x60, stride 0xc, one per session racer slot).
// Fields from UpdateBattleInfo (PS2 0x2db0e0). Names [inferred].
struct sBattleRecord {
    float m_score;     // +0x00  ratio of the racer's +0x1e8 sub-object fields +0x2bc / +0x2b0
    int   m_frozen;    // +0x04  non-zero = score no longer recomputed
    int   m_place;     // +0x08  awarded place 1..n, -1 = not yet placed (also the "fight position")
};

struct sInitBattleManager : sInitCObject {
    sInitBattleManager(const sInitCObject &base) : sInitCObject(base) {}
};

class cBattleManager : public cObject {
public:
    int           m_state;        // +0x58  battle phase: 0 after RestartBattle, 8 after EndBattle (HUD/pause read it)
    float         m_stateTime;    // +0x5c  time in the current phase (UpdateObject) [inferred name]
    sBattleRecord m_records[8];   // +0x60  indexed like gpRaceData->m_racers[8]
    float         m_loserScore;   // +0xc0  score of the next racer to drop out, -1000 upwards [inferred name]

    cBattleManager(sInitBattleManager *init);   // 0x00406040 (PS2 0x002da850)
    virtual int UpdateObject(float dt);        // 0x004060b0 (slot 6; PS2 0x002da940)
    void UpdateBattleInfo();                   // 0x00406710 (PS2 0x2db0e0)
    cLegoRacer *GetOpponent(cLegoRacer *racer);   // 0x004067e0 (returns an m_racers[] entry)
    void QuitBattle();                          // 0x00406960
    int  GetFightPosition(cLegoRacer* racer);   // 0x00406980
    int  CheckHumanRacersForButtonPress(int button);  // 0x00406810 (PS2 0x2db240)
    void RestartBattle();                       // 0x00406930
    void EndBattle(int destroyTrack);            // 0x00406880 (PS2 0x002db300)
    virtual ~cBattleManager();                  // 0x004060a0 (+ compiler-generated ??_G 0x00406080; vtable 0x0052f444)
    virtual int GetObjectSize() { return 0xc4; }                // 0x00406070 (slot 20, after cObject's 0..19)
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    void InitialiseObject();                       // PS2 0x002da930
    cLegoRacer *GetLoser(cLegoRacer *);                                 // LR2.MAP, unused; return type [inferred]
};
LR2_CHECK((unsigned)&((cBattleManager *)0)->m_state == 0x58);
LR2_CHECK(sizeof(cBattleManager) == 0xc4);

// The cBattleManager SINGLETON POINTER at 0x00554478. [name repo-local -- LR2.MAP has no .bss row for
// Battle Control.cpp; the PS2 keeps the manager inside gTheGameManager, the PC hoisted it to a global.]
// The TYPE is attested by the retail image, not by a name: 0x00554478 is loaded into ECX as `this` and
// passed to a DIRECT call of four ledger-attested cBattleManager methods -- RestartBattle 0x00406930
// (load 0x00427ff3), QuitBattle 0x00406960 (0x0042818c, 0x00493fd5), GetFightPosition 0x00406980
// (0x00430efb), GetOpponent 0x004067e0 (0x004312cd). RestartBattle writes `this`+0x58 at 0x0040693c, so
// the [slot]+0x58 reads in cHUD::UpdateObject / cLegoPauseDetector / cLegoRacer::ProcessNormalRacerCamera
// (battle mode 5) are THIS field. The sibling slot 0x00554474 (g_raceMgr) has its OWN numeric +0x58
// (race mode 4) -- two classes, two same-named fields, NOT one object under two names. HUD.h used to
// spell this slot a second cHUDManager (`g_bgHudManager`); renamed 2026-10-16.
// g_battleMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

#endif // LR2_BATTLEMANAGER_H
