// TimeController.cpp -- cGameLoopTimeController::ResetTimer, the fixed-timestep frame pacer reset.
// PS2 twin: Object Control.cpp -> cGameLoopTimeController::ResetTimer(int) @ PS2 0x00216f00.
// PC OG: FUN_004a3810 (0x2f bytes). Called from AppMainLoop's function-static init of the loop-time
// controller @0x6ff520 (with mode 0). Zeroes the 5 timing accumulators, resets the global timer
// (gpTimer()->ResetTimers(), vtable slot 5), and restarts the control interface for the mode. TU-split of Object Control.cpp
// (PC addr sits in the same 0x4a2xxx-0x4a3xxx cluster as ObjectControl.cpp). Backend base.

#include "Timing.h"   // gpTimer() / cMDTimer::ResetTimers (virtual slot 5)

// cControlInterface::Restart(int)  (FUN_004b7c70) -- non-virtual __thiscall on the singleton @0x54a330.
#include "ControlInterface.h"   // cControlInterface spine (this TU calls Restart)

#include "GameLoopTimeController.h"   // cGameLoopTimeController spine (this TU owns the ResetTimer body)
#include "GameControl.h"
#include "Application.h"     // cApplication::GetApp / IsEditor
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsFPS
#include "CmdLine.h"
#include "Pause.h"           // g_pauseMode

// cGameLoopTimeController::UpdateNewFrame(float&)  (OG 0x004a3840, 0x1d4; PS2 0x00216f60) -- 1 while another physics step is
// due, else 0 with `delta` = how far real time is into the next step. m_f0/m_f1 are the seconds and microseconds of the
// step count m_f4, m_f2/m_f3 those of the last frame; after a gap of more than a second no steps are caught up.
// FirstTime and FlipFlop are the PS2's names for the two statics.
int cGameLoopTimeController::UpdateNewFrame(float &delta)
{
    int newFrame = 0;
    if (g_pauseMode.m_active) {
        delta = 0.0f;
        return 0;
    }
    unsigned int sec, usec, ticks;
    g_controlInterface->GetRealTimePhysicsFrame(sec, usec, ticks);
    if (cApplication::GetApp()->IsEditor()) {
        static int FlipFlop = 0;
        FlipFlop ^= 1;
        delta = 0.0f;
        return FlipFlop;
    }
    static int FirstTime = 1;
    if (FirstTime) {
        FirstTime = 0;
        delta = 0.0f;
        return 1;
    }
    static int fast = CmdLine_HasArg("/fast") ? CmdLine_GetArgInt("/fast") : 0;   // port: steps per picture, whatever the time
    if (fast > 0) {
        static int steps = 0;
        delta = 0.0f;
        steps = steps < fast ? steps + 1 : 0;
        return steps != 0;
    }
    static int between = CmdLine_HasArg("/between") ? CmdLine_GetArgInt("/between") : 0;   // port: pictures per step, evenly spread, whatever the time
    if (between > 0) {
        static int pictures = 0;
        if (pictures == 0) {
            pictures = between;
            return 1;
        }
        pictures--;
        delta = (float)pictures / (float)between;      // the last one shows the step itself
        return 0;
    }
    m_f0 = m_f4 / (unsigned int)cAtomPhysics::PhysicsFPS;
    m_f1 = m_f4 % (unsigned int)cAtomPhysics::PhysicsFPS * 1000000 / (unsigned int)cAtomPhysics::PhysicsFPS;
    if (m_f0 < sec)
        newFrame = 1;
    if (m_f0 == sec && m_f1 < usec)
        newFrame = 1;
    if ((sec - m_f2) * 1000000 - m_f3 + usec <= 1000000 && newFrame)   // more than a second late: go on from now
        return 1;
    delta = (float)(((m_f0 - sec) * 1000000 + (m_f1 - usec)) * (unsigned int)cAtomPhysics::PhysicsFPS) / 1e6f;
    if (delta < 0.0f || delta > 1.001f)
        delta = 0.0f;
    m_f2 = sec;
    m_f3 = usec;
    return 0;
}

// cGameLoopTimeController::ResetTimer(int)  (OG FUN_004a3810)
void cGameLoopTimeController::ResetTimer(int mode)
{
    m_f4 = 0;
    m_f1 = 0;
    m_f0 = 0;
    m_f3 = 0;
    m_f2 = 0;
    const cControlLock lock(g_controlInterface);    // port: the input thread reads this timer
    gpTimer()->ResetTimers();
    g_controlInterface->Restart(mode);
}
