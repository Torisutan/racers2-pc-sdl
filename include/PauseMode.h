#ifndef LR2_PAUSEMODE_H
#define LR2_PAUSEMODE_H
#include "LayoutCheck.h"

// Pause Mode.cpp -- the game's pause detector and pause controller (LR2.MAP). PC 0x0040b3e0..0x0040b8b9.
#include "Pause.h"
#include "EdgeControlData.h"

struct cOverlay;

// gTheGameManager.m_pauseDetector, vtable 0x0052f63c's derived table; no members of its own.
struct cLegoPauseDetector : cPauseModeDetector {
    cLegoPauseDetector(sInitCObject *init) : cPauseModeDetector(init) {}
    virtual int UpdateObject(float dt);         // 0x0040b4e0 (PS2 0x002db500)
    int UpdateNetworkRace();                    // port
};

// gTheGameManager.m_pauseController, 0x1c bytes.
struct cLegoPauseController : cPauseModeController {
    cLegoPauseController() : m_overlay(0) {}
    virtual void Initialise();                  // 0x0040b670 (PS2 0x002db770)
    virtual void ShutDown();                    // 0x0040b680 (PS2 0x002db780)
    virtual void BeginPauseMode(cObject *obj);  // 0x0040b6f0 (PS2 0x002db870) [declared-only]
    virtual void EndPauseMode();                // 0x0040b850 (PS2 0x002dba30)
    virtual void UpdatePauseMode(float dt);     // 0x0040b6a0 (PS2 0x002db7d0) [declared-only]

    sEdgeControlData m_controls;                // +0x08  cleared by BeginPauseMode [inferred]
    cOverlay *m_overlay;                        // +0x18  the dark layer over the paused game [inferred]
};
LR2_CHECK(sizeof(cLegoPauseController) == 0x1c);

#endif // LR2_PAUSEMODE_H
