// VulkanScreenPass.cpp -- passes over a whole image (VulkanScreenPass.h). Port only.
#include "VulkanScreenPass.h"
#include "shaders/ScreenShaders.h"

int cVulkanScreenPass::Start(const uint32_t *code, size_t codeSize, VkDescriptorSetLayout textures, uint32_t size, VkFormat format,
                             const std::vector<uint32_t> &constants, bool adds)
{
    const VkDevice device = m_device.m_device;
    const VkPushConstantRange pushed = { VK_SHADER_STAGE_FRAGMENT_BIT, 0, size };
    m_size = size;
    VkPipelineLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &textures;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &pushed;
    if (!m_device.Check(vk.CreatePipelineLayout(device, &layout, 0, &m_layout), "vkCreatePipelineLayout"))
        return 0;

    VkPipelineShaderStageCreateInfo stages[2] = {};
    const uint32_t *const codes[2] = { sScreenVertexCode, code };
    const size_t sizes[2] = { sizeof(sScreenVertexCode), codeSize };
    std::vector<VkSpecializationMapEntry> places;
    for (uint32_t i = 0; i < constants.size(); i++)
        places.push_back({ i, i * (uint32_t)sizeof(uint32_t), sizeof(uint32_t) });
    const VkSpecializationInfo made = { (uint32_t)places.size(), places.data(), constants.size() * sizeof(uint32_t), constants.data() };
    stages[1].pSpecializationInfo = &made;
    int good = 1;
    for (int i = 0; i < 2; i++) {
        VkShaderModuleCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.pCode = codes[i];
        info.codeSize = sizes[i];
        stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
        stages[i].pName = "main";
        good &= m_device.Check(vk.CreateShaderModule(device, &info, 0, &stages[i].module), "vkCreateShaderModule");
    }
    VkPipelineVertexInputStateCreateInfo vertices = {};
    vertices.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo shape = {};
    shape.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    shape.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport = {};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo sides = {};
    sides.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    sides.polygonMode = VK_POLYGON_MODE_FILL;
    sides.cullMode = VK_CULL_MODE_NONE;
    sides.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo samples = {};
    samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState mixing = {};
    mixing.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    if (adds) {
        mixing.blendEnable = VK_TRUE;
        mixing.srcColorBlendFactor = mixing.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        mixing.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
    }
    VkPipelineColorBlendStateCreateInfo blending = {};
    blending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blending.attachmentCount = 1;
    blending.pAttachments = &mixing;
    static const VkDynamicState later[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dynamic = {};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = later;
    VkPipelineRenderingCreateInfo picture = {};
    picture.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    picture.colorAttachmentCount = 1;
    picture.pColorAttachmentFormats = &format;
    VkGraphicsPipelineCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &picture;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vertices;
    info.pInputAssemblyState = &shape;
    info.pViewportState = &viewport;
    info.pRasterizationState = &sides;
    info.pMultisampleState = &samples;
    info.pColorBlendState = &blending;
    info.pDynamicState = &dynamic;
    info.layout = m_layout;
    good = good && m_device.Check(vk.CreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, 0, &m_pipeline), "vkCreateGraphicsPipelines");
    for (const VkPipelineShaderStageCreateInfo &stage : stages)
        vk.DestroyShaderModule(device, stage.module, 0);
    return good;
}

void cVulkanScreenPass::Stop()
{
    vk.DestroyPipeline(m_device.m_device, m_pipeline, 0);
    vk.DestroyPipelineLayout(m_device.m_device, m_layout, 0);
    m_pipeline = VK_NULL_HANDLE;
    m_layout = VK_NULL_HANDLE;
}

void cVulkanScreenPass::Draw(VkCommandBuffer commands, VkImageView to, int width, int height, VkDescriptorSet textures, const std::vector<sPart> &parts,
                             bool keep) const
{
    VkRenderingAttachmentInfo colour = {};
    colour.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    colour.imageView = to;
    colour.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
    // Everything is drawn over, and still a GeForce MX130 left squares of what the memory held before in the pictures of bloom.frag without this.
    colour.loadOp = keep ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
    colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    const VkRect2D whole = { { 0, 0 }, { (uint32_t)width, (uint32_t)height } };
    const VkViewport viewport = { 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f };
    VkRenderingInfo drawing = {};
    drawing.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    drawing.renderArea = whole;
    drawing.layerCount = 1;
    drawing.colorAttachmentCount = 1;
    drawing.pColorAttachments = &colour;
    vk.CmdBeginRendering(commands, &drawing);
    vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 1, &textures, 0, 0);
    vk.CmdSetViewport(commands, 0, 1, &viewport);
    for (const sPart &part : parts) {
        vk.CmdPushConstants(commands, m_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, m_size, part.values);
        vk.CmdSetScissor(commands, 0, 1, &part.area);
        vk.CmdDraw(commands, 3, 1, 0, 0);
    }
    vk.CmdEndRendering(commands);
}
