#ifndef LR2_PAUSE_H
#define LR2_PAUSE_H

// cPauseMode — the "Global Pause Mode" game-mode singleton (g_pauseMode @0x00679f88). PS2 oracle:
// Pause.cpp (SetTimeBlock/IsPauseTimeBlockOn/PauseGame/UnpauseGame/UpdatePauseMode/...). A cGameMode-
// derived object modelled FLAT (base game-mode occupies +0x00..+0x57, vtable ptr @+0x00).
//
// SPINE HEADER: was defined 2x — the full owner model (Pause.cpp) and a thin UpdatePauseMode view
// (AppMainLoop.cpp). Unified here.
// Offsets and slots are PC facts; member names [inferred].
#include "Object.h"   // cObject -- the 0x58-byte base
// cPauseMode : cObject -- PROVEN 2026-12-10 from the PC bytes: the static teardown 0x004bb6e0 is
// `mov ecx,0x00679f88 / jmp 0x004a2ed0` (cObject::~cObject), and the ctor 0x004bb6f0 calls the cObject
// ctor 0x004a2e20 with eObjType(9) before zeroing +0x58..+0x74 and storing its own vptr 0x005360d0.
struct cPauseModeController;

struct cPauseMode : cObject {
    int      m_active;          // +0x58  the game is paused
    int      m_pauseRequest;    // +0x5c  PauseGame was called
    int      m_unpauseRequest;  // +0x60  UnpauseGame was called
    cObject *m_pausingObj;      // +0x64  PauseGame's object, handed to BeginPauseMode
    int      m_restoreSounds;   // +0x68  UnpauseGame's flag: restore the sound and input too
    float    m_lastTime;        // +0x6c  time of the latest pause-mode update
    float    m_timeBlock;       // +0x70  no new pause before this time (-1.0 = off)
    cPauseModeController *m_controller;   // +0x74

    cPauseMode(sInitCObject init);                            // 0x004bb6f0
    void RegisterPMController(cPauseModeController *c);        // 0x004bb740
    void UnregisterPMController(cPauseModeController *c);      // 0x004bb750
    void PauseGame(cObject *obj);       // 0x004bb760 (PS2 0x002da3c0)
    void UnpauseGame(int restoreSounds); // 0x004bb780 (PS2 0x002da3d0)
    void CleanupPossiblePauseLock();    // 0x004bb970
    void SetTimeBlock(float dt);        // 0x004bb8f0
    int  IsPauseTimeBlockOn();          // 0x004bb910
    void UpdatePauseMode();             // 0x004bb850
    // The two one-shot dispatchers UpdatePauseMode fires (PS2 inlines both, so no name is attested;
    // ADDRESS-NAMED on purpose). Nullary thiscalls on this object.
    void Fn4bb7a0();                    // 0x004bb7a0  pause-apply
    void Fn4bb7f0();                    // 0x004bb7f0  pause-release
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    float GetCurrentTimeInSeconds();               // PS2 0x002da580
    void ProcessPause();                                                // LR2.MAP, unused; return type [inferred]
    void ProcessUnpause();                                              // LR2.MAP, unused; return type [inferred]
};

extern cPauseMode g_pauseMode;   // 0x00679f88

// cPauseModeDetector -- the game object that decides when to pause.
struct cPauseModeDetector : cObject {
    cPauseModeDetector(sInitCObject *init) : cObject(9, init, 0) {}   // emitted at 0x00407f00
};

// cPauseModeController -- what runs while the game is paused. The game registers one with cPauseMode.
struct cPauseModeController {
    cPauseModeController() : m_pausedObj(0) {}
    virtual void Initialise();                  // slot 0  0x004bb980 (PS2 0x2da7a0)
    virtual void ShutDown();                    // slot 1  0x004bb990 (PS2 0x2da7b0)
    virtual void BeginPauseMode(cObject *obj);  // slot 2  0x004bb9a0 (PS2 0x2da7c0)
    virtual void EndPauseMode();                // slot 3  folded onto 0x005075d0
    virtual void UpdatePauseMode(float dt);     // slot 4  0x004bb9b0 (PS2 0x2da7e0)
    virtual ~cPauseModeController() = default;

    cObject *m_pausedObj;                       // +0x04
};

#endif // LR2_PAUSE_H
