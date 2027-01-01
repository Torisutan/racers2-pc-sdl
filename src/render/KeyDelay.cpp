// KeyDelay.cpp -- see KeyDelay.h. Port only.
#include "KeyDelay.h"
#include "CmdLine.h"
#include "Log.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "Times.h"
#include <algorithm>

cKeyDelay::cKeyDelay() : m_device(VK_NULL_HANDLE), m_swapchain(VK_NULL_HANDLE), m_read(0), m_keys(), m_last(0), m_stop(0), m_isOn(0), m_thread(0), m_lock(0)
{
}

void cKeyDelay::Start(VkDevice device, VkSwapchainKHR swapchain)
{
    static const int isWanted = CmdLine_HasArg("/keydelay");
    if (!isWanted)
        return;
    if (m_lock == 0)
        m_lock = PlatformCreateLock();          // stays, as another thread may still call Seen
    m_isOn = 1;
    Times_AtEnd([](void *delay) { static_cast<cKeyDelay *>(delay)->Stop(); }, this);
    if (vk.WaitForPresentKHR == 0)
        return;
    m_device = device;
    m_swapchain = swapchain;
    m_last = 0;
    m_stop = 0;
    m_thread = PlatformStartThread(Thread, this, "Key delay", PRIORITY_HIGH);
}

void cKeyDelay::Stop()
{
    if (!m_isOn)
        return;
    PlatformLock(m_lock);
    m_isOn = 0;
    PlatformUnlock(m_lock);
    Times_AtEnd(0, 0);
    m_stop = 1;
    PlatformJoinThread(m_thread);
    m_thread = 0;
    Write(m_sent, "handing over the picture");
    Write(m_delays, "the screen");
}

void cKeyDelay::Write(cSystemVector<float> &delays, const char *until)
{
    if (!delays.empty()) {
        std::sort(delays.begin(), delays.end());
        const size_t count = delays.size();
        Log("From the keys to %s: %.1f ms, of 100 pictures one more than %.1f ms (%u pictures)", until, (double)delays[count / 2], (double)delays[count * 99 / 100],
            (unsigned)count);
    }
    delays.clear();
}

static float MillisecondsSince(unsigned long long start)
{
    return (float)((double)(PlatformTicks() - start) * 1000.0 / (double)PlatformTicksPerSecond());
}

void cKeyDelay::ReadKeys()
{
    m_read = PlatformTicks();
}

void cKeyDelay::Shown(uint64_t number)
{
    if (!m_isOn)
        return;
    m_sent.push_back(MillisecondsSince(m_read));
    m_keys[number % KEPT] = m_read;
    m_last = number;
}

void cKeyDelay::Seen(unsigned long long keys, unsigned long long when)
{
    if (m_lock == 0)
        return;
    PlatformLock(m_lock);
    if (m_isOn && m_thread == 0 && keys != 0 && when > keys)
        m_delays.push_back((float)((double)(when - keys) * 1000.0 / (double)PlatformTicksPerSecond()));
    PlatformUnlock(m_lock);
}

void cKeyDelay::Thread(void *delay)
{
    static_cast<cKeyDelay *>(delay)->Wait();
}

void cKeyDelay::Wait()
{
    const uint64_t PATIENCE = 50000000;         // nanoseconds
    for (uint64_t number = 1; !m_stop;) {
        if (number > m_last) {
            PlatformSleepUntil(PlatformTicks() + PlatformTicksPerSecond() / 5000);
            continue;
        }
        const VkResult result = vk.WaitForPresentKHR(m_device, m_swapchain, number, PATIENCE);
        if (result == VK_TIMEOUT)
            continue;
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
            return;
        m_delays.push_back(MillisecondsSince(m_keys[number % KEPT]));
        number++;
    }
}
