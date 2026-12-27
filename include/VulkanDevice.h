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
    int  WaitIdle() { return Check(vk.DeviceWaitIdle(m_device), "vkDeviceWaitIdle"); }       // until everything that was sent is done

    // Memory of its own for something. `wished`: it would be good to have this as well. 0 = there is none
    int  Allocate(const VkMemoryRequirements &needs, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags wished, VkDeviceMemory &memory,
                  uint32_t *type = 0) const;

    // A buffer for commands, with a fence that says when the graphics card has done them. 0 = failed
    int  MakeCommands(VkCommandPool &pool, VkCommandBuffer &commands, VkFence &done);
    int  BeginCommands(VkCommandPool pool, VkCommandBuffer commands, VkFence done);     // waits for those that were in it before
    int  Submit(const VkSubmitInfo &submit, VkFence done);                              // its one command buffer is finished here

    VkInstance       m_instance;
    VkSurfaceKHR     m_surface;         // the window
    VkPhysicalDevice m_card;
    VkPhysicalDeviceProperties m_properties;
    VkPhysicalDeviceMemoryProperties m_memory;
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
    int m_loseEvery;            // "/losecard N": each Nth Submit fails
};

#endif // LR2_VULKANDEVICE_H
