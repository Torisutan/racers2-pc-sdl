#ifndef LR2_VULKANSCREEN_H
#define LR2_VULKANSCREEN_H

// The commands of each picture, and the pictures of the window that the system takes turns in showing (the "swapchain"). Port only.
#include "VulkanDevice.h"
#include <vector>

struct cVulkanScreen {
    explicit cVulkanScreen(cVulkanDevice &device);
    int  Start(int vSync);      // 0 = failed, SetStartError has the reason
    void Stop();                // waits until the graphics card is done

    VkCommandBuffer Commands(); // for the picture that is being drawn. VK_NULL_HANDLE if the graphics card is lost
    void Show(const VkClearColorValue &colour);     // sends the commands and shows the window in this colour

private:
    enum { PICTURES = 2 };      // so many are worked on at once: one by the graphics card, one here
    struct sPicture {
        VkCommandPool   pool;
        VkCommandBuffer commands;
        VkFence         done;           // by the graphics card
        VkSemaphore     available;      // the picture of the window
    };

    int  Resize();              // 0 = nothing can be shown now
    void DeleteWindowPictures();
    int  NextWindowPicture(uint32_t &number);

    cVulkanDevice &m_device;
    sPicture       m_pictures[PICTURES];
    int            m_current;
    int            m_drawing;           // Commands has been called for the current picture
    int            m_vSync;

    VkSwapchainKHR           m_swapchain;
    int                      m_width, m_height;         // of its pictures
    int                      m_windowWidth, m_windowHeight;     // of the window when they were made
    int                      m_outdated;
    std::vector<VkImage>     m_windowPictures;
    std::vector<VkSemaphore> m_drawn;           // one for each of them: the screen may show it
};

#endif // LR2_VULKANSCREEN_H
