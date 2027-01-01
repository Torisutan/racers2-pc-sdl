#ifndef LR2_KEYDELAY_H
#define LR2_KEYDELAY_H

// "/keydelay": how long it takes from reading the keys until the picture that is made with them is on the screen. A thread waits for each picture,
// and the log gets the result. Port only. Without sVulkanAbilities::presentWait only until the picture is handed over; with OpenGL
// and Metal the renderer says when the screen took it, if it waits for the screen.
#include "SystemVector.h"
#include "Vulkan.h"
#include <atomic>

struct cKeyDelay {
    cKeyDelay();
    void Start(VkDevice device, VkSwapchainKHR swapchain);      // nothing without the option
    void Stop();                        // before the swapchain is gone. Writes the result
    void ReadKeys();                    // now
    void Shown(uint64_t number);        // the picture with the last keys was sent to the screen
    void Seen(unsigned long long keys, unsigned long long when);        // without a swapchain: the screen took a picture, whose keys were read then. Any thread may call it

private:
    static void Write(cSystemVector<float> &delays, const char *until);
    static void Thread(void *delay);
    void Wait();

    enum { KEPT = 64 };
    VkDevice                         m_device;
    VkSwapchainKHR                   m_swapchain;
    unsigned long long               m_read;
    std::atomic<unsigned long long>  m_keys[KEPT];      // when the keys were read, by number
    std::atomic<uint64_t>            m_last;            // the last number sent
    std::atomic<int>                 m_stop;
    int                              m_isOn;
    cSystemVector<float>             m_delays;          // milliseconds. The thread's until it has ended
    cSystemVector<float>             m_sent;            // until the picture was sent to the screen
    struct cPlatformThread          *m_thread;
    struct cPlatformLock            *m_lock;            // for m_isOn and m_delays, as Seen comes from any thread
};

#endif // LR2_KEYDELAY_H
