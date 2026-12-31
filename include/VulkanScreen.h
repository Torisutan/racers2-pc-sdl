#ifndef LR2_VULKANSCREEN_H
#define LR2_VULKANSCREEN_H

// The commands of each picture, and the pictures of the window that the system takes turns in showing (the "swapchain"). Port only.
#include "VulkanDevice.h"
#include <vector>

struct cVulkanScreen {
    explicit cVulkanScreen(cVulkanDevice &device);
    int  Start(int vSync);      // 0 = failed, SetStartError has the reason
    void SetVSync(int vSync) { m_vSync = vSync; m_outdated = 1; }
    void Stop();                // waits until the graphics card is done

    VkCommandBuffer Commands(); // for the picture that is being drawn. VK_NULL_HANDLE if the graphics card is lost
    // The pictures are counted, from 1: the one that is being drawn, the last one the graphics card is done with, and whose turn it is.
    uint64_t Number() const { return m_number; }
    uint64_t Done() const { return m_done; }
    int      Turn() const { return m_current; }
    // Sends the commands and shows a picture (in TRANSFER_SRC_OPTIMAL) at x, y in the window, enlarged or reduced. What is beside it is black.
    struct sPlace { int x, y, width, height; };
    void Show(VkImage picture, int width, int height, const sPlace &place);
    enum eColours { COLOURS_PLAIN, COLOURS_HDR10 };      // output.frag knows the numbers
    eColours Colours() const { return m_colours; }      // what the window takes. Others than PLAIN only with cVulkanDevice::m_wantsHdr
    int  CanHdr() const { return m_canHdr; }            // could it have been HDR10?
    void TellBrightness(float peak);    // the most in the pictures, in candela per square metre. Only for HDR10
    int  Finish();              // sends the commands and waits until they are done. 0 = failed

private:
    enum { PICTURES = 2 };      // so many are worked on at once: one by the graphics card, one here
    struct sPicture {
        VkCommandPool   pool;
        VkCommandBuffer commands;
        VkFence         done;           // by the graphics card
        VkSemaphore     available;      // the picture of the window
        uint64_t        number;
    };

    int  Resize();              // 0 = nothing can be shown now
    void DeleteWindowPictures();
    int  NextWindowPicture(uint32_t &number);
    int  Send(const VkSubmitInfo &submit);

    cVulkanDevice &m_device;
    sPicture       m_pictures[PICTURES];
    int            m_current;
    int            m_drawing;           // Commands has been called for the current picture
    uint64_t       m_number, m_done;
    int            m_vSync, m_canHdr;

    VkSwapchainKHR           m_swapchain;
    int                      m_width, m_height;         // of its pictures
    int                      m_windowWidth, m_windowHeight;     // of the window when they were made
    int                      m_outdated;
    eColours                 m_colours;
    float                    m_peak;            // the system knows it. 0 = it does not yet
    std::vector<VkImage>     m_windowPictures;
    std::vector<VkSemaphore> m_drawn;           // one for each of them: the screen may show it
};

#endif // LR2_VULKANSCREEN_H
