#ifndef LR2_VULKANDEVICE_H
#define LR2_VULKANDEVICE_H

// The graphics card as Vulkan sees it. Port only.
#include "Vulkan.h"

struct cVulkanDevice {
    cVulkanDevice();
    int  Start();       // with a window that has Vulkan. 0 = failed, SetStartError has the reason
    void Stop();        // everything made with it must be gone

    // Whether a call worked. If not, it is printed, and nothing more must be drawn: IsLost.
    int  Check(VkResult result, const char *what);
    int  IsLost() const { return m_lost; }

    VkInstance       m_instance;
    VkSurfaceKHR     m_surface;         // the window
    VkPhysicalDevice m_card;
    VkPhysicalDeviceProperties m_properties;
    VkDevice         m_device;
    unsigned int     m_family;          // of the queue
    VkQueue          m_queue;           // draws and shows

private:
    int StartInstance();
    int ChooseCard();
    int StartDevice();
    int FindFamily(VkPhysicalDevice card, unsigned int &family) const;

    VkDebugUtilsMessengerEXT m_messenger;       // "/checkvulkan"
    int m_lost;
};

#endif // LR2_VULKANDEVICE_H
