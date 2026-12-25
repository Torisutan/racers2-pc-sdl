// Control Interface.cpp -- the control interface instance and its thread hooks. PC 0x004b93b0-0x004b95bf. Backend: sp5.
#include "MathsConstants.h"      // TWOPI: this compiland's copy is 0x00679e28
#include "MultimediaTimer.h"     // gpMultimediaTimer
#include "ControlInterface.h"

cPS2ControlInterface ControlInterface;                          // start-up code 0x004b93e0
cControlInterface *g_controlInterface = &ControlInterface;
static char PollMutexName[] = "ATDControlInterfacePollMutex";   // 0x0054a334, in .data [inferred name]

// cPS2ControlInterface::LockControlInterface()  (OG 0x004b94c0, 0x13 bytes; PS2 0x002024f0) -- 0 while the poll runs.
unsigned int cPS2ControlInterface::LockControlInterface()
{
    return (unsigned int)gpMultimediaTimer->LockNamedMutex(PollMutexName, 0);
}

// cPS2ControlInterface::UnlockControlInterface(unsigned int)  (OG 0x004b94e0, 0x13 bytes; PS2 0x00202500)
void cPS2ControlInterface::UnlockControlInterface(unsigned int lock)
{
    gpMultimediaTimer->UnlockNamedMutex((HANDLE *)&lock);
}

// [inferred name]  (OG 0x004b95b0, 0xf bytes) -- the timer event.
static void CALLBACK PollControlInterface(UINT id, UINT msg, DWORD user, DWORD dw1, DWORD dw2)
{
    ControlInterface.PollInputDevices(1);
}

// cPS2ControlInterface::InitialiseThread()  (OG 0x004b9500, 0x5e bytes; PS2 0x00202510) -- poll once per input frame.
int cPS2ControlInterface::InitialiseThread()
{
    InitialiseMultimediaTimer();
    gpMultimediaTimer->CreateNamedMutex(PollMutexName, &m_pollMutex);
    gpMultimediaTimer->StartEvent(&m_pollEvent, PollControlInterface, fieldC * 1000 / field8 - 5);
    PollInputDevices(1);
    return 1;
}

// cPS2ControlInterface::ShutdownThread()  (OG 0x004b9560, 0x50 bytes; PS2 0x00202520)
void cPS2ControlInterface::ShutdownThread()
{
    unsigned int lock = LockControlInterface();
    while (lock == 0)
        lock = LockControlInterface();
    gpMultimediaTimer->StopEvent(&m_pollEvent);
    UnlockControlInterface(lock);
    gpMultimediaTimer->CloseNamedMutex(&m_pollMutex);
    ShutdownMultimediaTimer();
}
