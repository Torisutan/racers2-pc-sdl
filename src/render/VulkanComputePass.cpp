// VulkanComputePass.cpp -- passes that are compute shaders (VulkanComputePass.h). Port only.
#include "VulkanComputePass.h"

int cVulkanComputePass::Start(const uint32_t *code, size_t codeSize, VkDescriptorSetLayout textures, uint32_t size)
{
    const VkDevice device = m_device.m_device;
    const VkPushConstantRange pushed = { VK_SHADER_STAGE_COMPUTE_BIT, 0, size };
    m_size = size;
    VkPipelineLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &textures;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &pushed;
    if (!m_device.Check(vk.CreatePipelineLayout(device, &layout, 0, &m_layout), "vkCreatePipelineLayout"))
        return 0;
    VkShaderModuleCreateInfo shader = {};
    shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    shader.pCode = code;
    shader.codeSize = codeSize;
    VkComputePipelineCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    info.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    info.stage.pName = "main";
    info.layout = m_layout;
    if (!m_device.Check(vk.CreateShaderModule(device, &shader, 0, &info.stage.module), "vkCreateShaderModule"))
        return 0;
    const int good = m_device.Check(vk.CreateComputePipelines(device, VK_NULL_HANDLE, 1, &info, 0, &m_pipeline), "vkCreateComputePipelines");
    vk.DestroyShaderModule(device, info.stage.module, 0);
    return good;
}

void cVulkanComputePass::Stop()
{
    vk.DestroyPipeline(m_device.m_device, m_pipeline, 0);
    vk.DestroyPipelineLayout(m_device.m_device, m_layout, 0);
    m_pipeline = VK_NULL_HANDLE;
    m_layout = VK_NULL_HANDLE;
}

void cVulkanComputePass::Bind(VkCommandBuffer commands, VkDescriptorSet textures, const void *values) const
{
    vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, m_pipeline);
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, m_layout, 0, 1, &textures, 0, 0);
    vk.CmdPushConstants(commands, m_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, m_size, values);
}

void cVulkanComputePass::Run(VkCommandBuffer commands, VkDescriptorSet textures, const void *values, int groupsX, int groupsY) const
{
    Bind(commands, textures, values);
    vk.CmdDispatch(commands, (uint32_t)groupsX, (uint32_t)groupsY, 1);
}

void cVulkanComputePass::RunIndirect(VkCommandBuffer commands, VkDescriptorSet textures, const void *values, VkBuffer buffer, VkDeviceSize offset) const
{
    Bind(commands, textures, values);
    vk.CmdDispatchIndirect(commands, buffer, offset);
}
