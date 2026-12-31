#ifndef LR2_VULKANDEVICE_H
#define LR2_VULKANDEVICE_H

// The graphics card as Vulkan sees it. Port only.
#include "Vulkan.h"

// What a renderer needs from the graphics card.
enum eVulkanLevel {
    VULKAN_BASE,        // Vulkan 1.1
    VULKAN_MODERN       // Vulkan 1.3 and what s_needs in VulkanDevice.cpp lists
};

// What the card can do beyond that. Only found out with VULKAN_MODERN.
struct sVulkanAbilities {
    int rays;           // ray queries in every shader
    int meshShaders;
    int halfFloats;     // calculates with 16 bits
    int storageFormats; // compute shaders write images with one or two small numbers for each pixel
    unsigned times;     // so many bits has the clock for commands, in the queue that draws. 0 = none
    int presentWait;        // one can wait until a picture is on the screen
};

struct cVulkanDevice {
    cVulkanDevice();
    // With a window that has Vulkan. `rays`: to follow them, if the card can. 0 = failed, SetStartError has the reason
    int  Start(eVulkanLevel level = VULKAN_BASE, int rays = 0);
    void Stop();        // everything made with it must be gone

    // Whether a call worked. If not, it is printed, and nothing more must be drawn: IsLost.
    int  Check(VkResult result, const char *what);
    int  IsLost() const { return m_lost; }
    int  WaitIdle() { return Check(vk.DeviceWaitIdle(m_device), "vkDeviceWaitIdle"); }       // until everything that was sent is done

    // Memory of its own for something. `wished`: it would be good to have this as well. `addressed`: for a buffer whose address shaders get.
    // 0 = there is none
    int  Allocate(const VkMemoryRequirements &needs, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags wished, VkDeviceMemory &memory,
                  uint32_t *type = 0, int addressed = 0) const;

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
    sVulkanAbilities m_abilities;
    int              m_hasRays;         // it was made for them
    int              m_wantsHdr;        // "/hdr", and the system knows windows with other colours

private:
    int StartInstance();
    int ChooseCard();
    int StartDevice();
    int FindFamily(VkPhysicalDevice card, unsigned int &family) const;

    VkDebugUtilsMessengerEXT m_messenger;       // "/checkvulkan"
    void FindAbilities();
    void FindPresentWait();

    eVulkanLevel m_level;
    int m_lost;
    int m_loseEvery;            // "/losecard N": each Nth Submit fails
};

#endif // LR2_VULKANDEVICE_H
