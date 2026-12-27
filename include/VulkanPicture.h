#ifndef LR2_VULKANPICTURE_H
#define LR2_VULKANPICTURE_H

// The picture the game draws into, in the size it wants: colour, depth and stencil. Port only.
#include "VulkanDevice.h"

struct cVulkanPicture {
    explicit cVulkanPicture(cVulkanDevice &device);
    int  Start();                           // 0 = failed
    void Stop();                            // nothing may be in use by the graphics card any more
    int  Resize(int width, int height);     // the same; the picture is empty then. 0 = not possible, and there is none

    // What: 1 colour, 2 depth, 4 stencil. If nothing is drawn in `commands` yet, it costs nothing.
    void Clear(VkCommandBuffer commands, unsigned int what, const float (&colour)[4]);
    void Begin(VkCommandBuffer commands);   // before each drawing
    VkRenderPass GetPass() const { return m_passes[0]; }        // for pipelines
    void End(VkCommandBuffer commands);     // before anything else than drawing. The colour can be copied then (TRANSFER_SRC_OPTIMAL)

    VkImage m_colour;
    int     m_width, m_height;

private:
    enum { ALL = 7 };
    int  MakePass(unsigned int cleared);
    int  MakeImage(VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags parts, VkImage &image, VkDeviceMemory &memory, VkImageView &view);
    void DeleteImages();

    cVulkanDevice &m_device;
    VkFormat       m_depthFormat;
    VkImage        m_depth;
    VkDeviceMemory m_colourMemory, m_depthMemory;
    VkImageView    m_colourView, m_depthView;
    VkRenderPass   m_passes[ALL + 1];       // for each combination of what is cleared at the beginning. A pipeline goes with all of them
    VkFramebuffer  m_frame;
    VkClearValue   m_clearValues[2];        // colour, depth and stencil
    unsigned int   m_toClear;               // at the beginning of the next pass
    int            m_drawing;               // between Begin and End
    int            m_new;                   // the images have never been used
};

#endif // LR2_VULKANPICTURE_H
