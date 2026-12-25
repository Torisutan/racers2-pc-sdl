// Control Interface.cpp -- the control interface instance and its thread hooks. PC 0x004b93b0-0x004b95bf. Backend: sp5.
#include "MathsConstants.h"      // TWOPI: this compiland's copy is 0x00679e28
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "ControlInterface.h"
#include "KeyScript.h"

cPS2ControlInterface ControlInterface;                          // start-up code 0x004b93e0
cControlInterface *g_controlInterface = &ControlInterface;
// The original locked a named mutex, "ATDControlInterfacePollMutex", which all running copies of the game shared.

// cPS2ControlInterface::LockControlInterface()  (OG 0x004b94c0, 0x13 bytes; PS2 0x002024f0) -- 0 while the poll runs.
unsigned int cPS2ControlInterface::LockControlInterface()
{
    return m_pollMutex != 0 && PlatformTryLock(m_pollMutex);
}

// cPS2ControlInterface::UnlockControlInterface(unsigned int)  (OG 0x004b94e0, 0x13 bytes; PS2 0x00202500)
void cPS2ControlInterface::UnlockControlInterface(unsigned int lock)
{
    if (lock)
        PlatformUnlock(m_pollMutex);
}

// [inferred name]  (OG 0x004b95b0, 0xf bytes) -- the timer event.
static void PollControlInterface()
{
    if (KeyScript_Active())     // port: only the main thread reads then, so that the time has no influence
        return;
    ControlInterface.PollInputDevices(1);
}

// cPS2ControlInterface::InitialiseThread()  (OG 0x004b9500, 0x5e bytes; PS2 0x00202510) -- poll once per input frame.
int cPS2ControlInterface::InitialiseThread()
{
    m_pollMutex = PlatformCreateLock();
    m_pollEvent = PlatformStartTimer(PollControlInterface, fieldC * 1000 / field8 - 5);
    PollInputDevices(1);
    return 1;
}

// cPS2ControlInterface::ShutdownThread()  (OG 0x004b9560, 0x50 bytes; PS2 0x00202520)
void cPS2ControlInterface::ShutdownThread()
{
    unsigned int lock = LockControlInterface();
    while (lock == 0)
        lock = LockControlInterface();
    PlatformStopTimer(m_pollEvent);
    m_pollEvent = 0;
    UnlockControlInterface(lock);
    PlatformDestroyLock(m_pollMutex);
    m_pollMutex = 0;
}
