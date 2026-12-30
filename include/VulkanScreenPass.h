#ifndef LR2_VULKANSCREENPASS_H
#define LR2_VULKANSCREENPASS_H

// A pass that works out every pixel of an image from others, which it finds in the table of textures. Port only, for a device with VULKAN_MODERN.
#include "VulkanDevice.h"
#include <vector>

struct cVulkanScreenPass {
    explicit cVulkanScreenPass(cVulkanDevice &device) : m_device(device), m_layout(VK_NULL_HANDLE), m_pipeline(VK_NULL_HANDLE), m_size(0) {}
    // `code`: of the fragment shader, `textures`: the layout of the table, `size`: of the values it gets, `format`: of the image. `constants`: what the shader is made for, from
    // constant_id 0 on. `adds`: to what is in the image already. 0 = failed
    int  Start(const uint32_t *code, size_t codeSize, VkDescriptorSetLayout textures, uint32_t size, VkFormat format,
               const std::vector<uint32_t> &constants = std::vector<uint32_t>(), bool adds = false);
    void Stop();
    // A part of the image, and what the shader gets there. All together must cover it, or `keep` leaves the rest as it was; where some overlap the last one counts.
    struct sPart { VkRect2D area; const void *values; };
    void Draw(VkCommandBuffer commands, VkImageView to, int width, int height, VkDescriptorSet textures, const std::vector<sPart> &parts,
              bool keep = false) const;

private:
    cVulkanDevice   &m_device;
    VkPipelineLayout m_layout;
    VkPipeline       m_pipeline;
    uint32_t         m_size;
};

#endif // LR2_VULKANSCREENPASS_H
