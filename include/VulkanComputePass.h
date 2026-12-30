#ifndef LR2_VULKANCOMPUTEPASS_H
#define LR2_VULKANCOMPUTEPASS_H

// A pass that is a compute shader. It finds images in the table of textures. Port only, for a device with VULKAN_MODERN.
#include "VulkanDevice.h"

struct cVulkanComputePass {
    explicit cVulkanComputePass(cVulkanDevice &device) : m_device(device), m_layout(VK_NULL_HANDLE), m_pipeline(VK_NULL_HANDLE), m_size(0) {}
    // `textures`: the layout of the table, `size`: of the values it gets. 0 = failed
    int  Start(const uint32_t *code, size_t codeSize, VkDescriptorSetLayout textures, uint32_t size);
    void Stop();
    void Run(VkCommandBuffer commands, VkDescriptorSet textures, const void *values, int groupsX, int groupsY) const;
    void RunIndirect(VkCommandBuffer commands, VkDescriptorSet textures, const void *values, VkBuffer buffer, VkDeviceSize offset) const;      // as many groups as stand there

private:
    void Bind(VkCommandBuffer commands, VkDescriptorSet textures, const void *values) const;

    cVulkanDevice   &m_device;
    VkPipelineLayout m_layout;
    VkPipeline       m_pipeline;
    uint32_t         m_size;
};

#endif // LR2_VULKANCOMPUTEPASS_H
