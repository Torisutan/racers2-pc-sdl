// VulkanPipelines.cpp -- shaders and settings for Vulkan (VulkanPipelines.h). Port only.
#include "VulkanPipelines.h"
#include "shaders/VulkanShaders.h"
#include <stddef.h>
#include <string.h>

cVulkanPipelines::cVulkanPipelines(cVulkanDevice &device)
    : m_textureSet(VK_NULL_HANDLE), m_flatLayout(VK_NULL_HANDLE), m_device(device), m_pass(VK_NULL_HANDLE), m_flatVertex(VK_NULL_HANDLE),
      m_flatFragment(VK_NULL_HANDLE)
{
}

int cVulkanPipelines::Start(VkRenderPass pass)
{
    m_pass = pass;
    m_flatVertex = MakeShader(sFlatVertexCode, sizeof(sFlatVertexCode));
    m_flatFragment = MakeShader(sFlatFragmentCode, sizeof(sFlatFragmentCode));

    VkDescriptorSetLayoutBinding texture = {};
    texture.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    texture.descriptorCount = 1;
    texture.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo set = {};
    set.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    set.bindingCount = 1;
    set.pBindings = &texture;
    if (!m_device.Check(vk.CreateDescriptorSetLayout(m_device.m_device, &set, 0, &m_textureSet), "vkCreateDescriptorSetLayout"))
        return 0;

    const VkPushConstantRange values[2] = { { VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(sFlatValues::transform) },
                                            { VK_SHADER_STAGE_FRAGMENT_BIT, offsetof(sFlatValues, leastAlpha), sizeof(sFlatValues::leastAlpha) } };
    VkPipelineLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &m_textureSet;
    layout.pushConstantRangeCount = 2;
    layout.pPushConstantRanges = values;
    return m_device.Check(vk.CreatePipelineLayout(m_device.m_device, &layout, 0, &m_flatLayout), "vkCreatePipelineLayout") && !m_device.IsLost();
}

void cVulkanPipelines::Stop()
{
    const VkDevice device = m_device.m_device;
    if (device == VK_NULL_HANDLE)
        return;
    for (const sPipeline &made : m_pipelines)
        vk.DestroyPipeline(device, made.pipeline, 0);
    m_pipelines.clear();
    vk.DestroyPipelineLayout(device, m_flatLayout, 0);
    vk.DestroyDescriptorSetLayout(device, m_textureSet, 0);
    vk.DestroyShaderModule(device, m_flatVertex, 0);
    vk.DestroyShaderModule(device, m_flatFragment, 0);
    m_flatLayout = VK_NULL_HANDLE;
    m_textureSet = VK_NULL_HANDLE;
    m_flatVertex = m_flatFragment = VK_NULL_HANDLE;
}

VkShaderModule cVulkanPipelines::MakeShader(const uint32_t *code, size_t size)
{
    VkShaderModule shader = VK_NULL_HANDLE;
    VkShaderModuleCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = size;
    info.pCode = code;
    m_device.Check(vk.CreateShaderModule(m_device.m_device, &info, 0, &shader), "vkCreateShaderModule");
    return shader;
}

VkPipeline cVulkanPipelines::Get(eVulkanShader shader, const sDrawState &wanted)
{
    sDrawState state = wanted;              // without what makes no difference, so that there are fewer
    state.depthBias = state.stencilValue = 0;
    if (!state.depthTest)
        state.depthAlways = state.depthWrite = 0;
    if (!state.blend)
        state.blendSource = state.blendThere = 0;
    if (!state.cull)
        state.cullFront = 0;
    if (!state.stencil) {
        state.stencilTest = 0;
        memset(state.stencilOps, 0, sizeof(state.stencilOps));
    }
    for (const sPipeline &made : m_pipelines)
        if (made.shader == shader && memcmp(&made.state, &state, sizeof(state)) == 0)
            return made.pipeline;
    const sPipeline made = { shader, state, Make(shader, state) };
    if (made.pipeline != VK_NULL_HANDLE)
        m_pipelines.push_back(made);
    return made.pipeline;
}

VkPipeline cVulkanPipelines::Make(eVulkanShader shader, const sDrawState &state)
{
    const VkBool32 holes = shader == VULKAN_FLAT_HOLES;
    const VkSpecializationMapEntry constant = { 0, 0, sizeof(holes) };
    const VkSpecializationInfo constants = { 1, &constant, sizeof(holes), &holes };
    VkPipelineShaderStageCreateInfo stages[2] = {};
    for (VkPipelineShaderStageCreateInfo &stage : stages) {
        stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stage.pName = "main";
    }
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = m_flatVertex;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = m_flatFragment;
    stages[1].pSpecializationInfo = &constants;

    const VkVertexInputBindingDescription vertex = { 0, sizeof(sFlatVertex), VK_VERTEX_INPUT_RATE_VERTEX };
    const VkVertexInputAttributeDescription parts[3] = { { 0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(sFlatVertex, x) },
                                                         { 1, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(sFlatVertex, colour) },
                                                         { 2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(sFlatVertex, uv) } };
    VkPipelineVertexInputStateCreateInfo vertices = {};
    vertices.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertices.vertexBindingDescriptionCount = 1;
    vertices.pVertexBindingDescriptions = &vertex;
    vertices.vertexAttributeDescriptionCount = 3;
    vertices.pVertexAttributeDescriptions = parts;
    VkPipelineInputAssemblyStateCreateInfo shape = {};
    shape.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    shape.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;

    VkPipelineViewportStateCreateInfo viewport = {};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo sides = {};
    sides.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    sides.polygonMode = VK_POLYGON_MODE_FILL;
    sides.cullMode = !state.cull ? VK_CULL_MODE_NONE : state.cullFront ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_BACK_BIT;
    sides.frontFace = VK_FRONT_FACE_CLOCKWISE;
    sides.depthBiasEnable = VK_TRUE;
    sides.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo samples = {};
    samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    static const VkCompareOp tests[8] = { VK_COMPARE_OP_NEVER, VK_COMPARE_OP_LESS, VK_COMPARE_OP_EQUAL, VK_COMPARE_OP_LESS_OR_EQUAL,
                                          VK_COMPARE_OP_GREATER, VK_COMPARE_OP_NOT_EQUAL, VK_COMPARE_OP_GREATER_OR_EQUAL, VK_COMPARE_OP_ALWAYS };
    static const VkStencilOp ops[8] = { VK_STENCIL_OP_KEEP, VK_STENCIL_OP_ZERO, VK_STENCIL_OP_REPLACE, VK_STENCIL_OP_INCREMENT_AND_CLAMP,
                                        VK_STENCIL_OP_DECREMENT_AND_CLAMP, VK_STENCIL_OP_INVERT, VK_STENCIL_OP_INCREMENT_AND_WRAP,
                                        VK_STENCIL_OP_DECREMENT_AND_WRAP };
    VkPipelineDepthStencilStateCreateInfo depth = {};
    depth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth.depthTestEnable = state.depthTest ? VK_TRUE : VK_FALSE;
    depth.depthWriteEnable = state.depthWrite ? VK_TRUE : VK_FALSE;
    depth.depthCompareOp = state.depthAlways ? VK_COMPARE_OP_ALWAYS : VK_COMPARE_OP_LESS_OR_EQUAL;
    depth.stencilTestEnable = state.stencil ? VK_TRUE : VK_FALSE;
    for (int back = 0; back < 2; back++) {
        const int (&op)[3] = state.stencilOps[back];
        (back ? depth.back : depth.front) = { ops[op[0]], ops[op[2]], ops[op[1]], tests[state.stencilTest], 0xff, 0xff, 0 };
    }

    static const VkBlendFactor factors[] = { VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
                                             VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA };
    VkPipelineColorBlendAttachmentState mixing = {};
    mixing.blendEnable = state.blend ? VK_TRUE : VK_FALSE;
    mixing.srcColorBlendFactor = mixing.srcAlphaBlendFactor = factors[state.blendSource];
    mixing.dstColorBlendFactor = mixing.dstAlphaBlendFactor = factors[state.blendThere];
    mixing.colorBlendOp = mixing.alphaBlendOp = VK_BLEND_OP_ADD;
    if (state.colourWrite)
        mixing.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo colour = {};
    colour.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colour.attachmentCount = 1;
    colour.pAttachments = &mixing;

    static const VkDynamicState later[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS,
                                            VK_DYNAMIC_STATE_STENCIL_REFERENCE };
    VkPipelineDynamicStateCreateInfo dynamic = {};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = 4;
    dynamic.pDynamicStates = later;

    VkGraphicsPipelineCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vertices;
    info.pInputAssemblyState = &shape;
    info.pViewportState = &viewport;
    info.pRasterizationState = &sides;
    info.pMultisampleState = &samples;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &colour;
    info.pDynamicState = &dynamic;
    info.layout = m_flatLayout;
    info.renderPass = m_pass;
    VkPipeline pipeline = VK_NULL_HANDLE;
    m_device.Check(vk.CreateGraphicsPipelines(m_device.m_device, VK_NULL_HANDLE, 1, &info, 0, &pipeline), "vkCreateGraphicsPipelines");
    return pipeline;
}
