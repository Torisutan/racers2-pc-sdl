// VulkanPipelines.cpp -- shaders and settings for Vulkan (VulkanPipelines.h). Port only.
#include "VulkanPipelines.h"
#include "PlatformTime.h"
#include "Times.h"
#include "CmdLine.h"
#include "PlatformThread.h"
#include "VulkanLooks.h"
#include "shaders/VulkanShaders.h"
#include <initializer_list>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static_assert(sizeof(sModelBlock) == 256 && sizeof(sShaderLight) == 96, "as in the shaders");

cVulkanPipelines::cVulkanPipelines(cVulkanDevice &device)
    : m_layout(VK_NULL_HANDLE), m_textureSet(VK_NULL_HANDLE), m_valuesSet(VK_NULL_HANDLE), m_device(device), m_pass(VK_NULL_HANDLE),
      m_flatVertex(VK_NULL_HANDLE), m_flatFragment(VK_NULL_HANDLE), m_modelVertex(), m_modelFragment(),
      m_terrainVertex(VK_NULL_HANDLE), m_terrainFragment(VK_NULL_HANDLE), m_volumeVertex(VK_NULL_HANDLE), m_bumpsVertex(), m_bumpsFragment(), m_known(NUM_KNOWN_LOOKS), m_stop(0), m_thread(0)
{
}

int cVulkanPipelines::Start(VkRenderPass pass)
{
    const VkDevice device = m_device.m_device;
    m_pass = pass;
    m_flatVertex = MakeShader(sFlatVertexCode, sizeof(sFlatVertexCode));
    m_flatFragment = MakeShader(sFlatFragmentCode, sizeof(sFlatFragmentCode));
    m_modelVertex[0] = MakeShader(sModelVertexCode0, sizeof(sModelVertexCode0));
    m_modelVertex[1] = MakeShader(sModelVertexCode1, sizeof(sModelVertexCode1));
    m_modelFragment[0] = MakeShader(sModelFragmentCode0, sizeof(sModelFragmentCode0));
    m_modelFragment[1] = MakeShader(sModelFragmentCode1, sizeof(sModelFragmentCode1));
    m_modelFragment[2] = MakeShader(sModelFragmentCode2, sizeof(sModelFragmentCode2));
    m_terrainVertex = MakeShader(sTerrainVertexCode, sizeof(sTerrainVertexCode));
    m_terrainFragment = MakeShader(sTerrainFragmentCode, sizeof(sTerrainFragmentCode));
    m_volumeVertex = MakeShader(sVolumeVertexCode, sizeof(sVolumeVertexCode));
    m_bumpsVertex[0] = MakeShader(sModelBumpsVertexCode, sizeof(sModelBumpsVertexCode));
    m_bumpsVertex[1] = MakeShader(sTerrainBumpsVertexCode, sizeof(sTerrainBumpsVertexCode));
    m_bumpsFragment[0] = MakeShader(sModelBumpsFragmentCode, sizeof(sModelBumpsFragmentCode));
    m_bumpsFragment[1] = MakeShader(sTerrainBumpsFragmentCode, sizeof(sTerrainBumpsFragmentCode));

    const VkDescriptorSetLayoutBinding texture = { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, 0 };
    const VkDescriptorSetLayoutBinding values[2] = {
        { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0 },
        { 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT, 0 }
    };
    VkDescriptorSetLayoutCreateInfo set = {};
    set.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    set.bindingCount = 1;
    set.pBindings = &texture;
    if (!m_device.Check(vk.CreateDescriptorSetLayout(device, &set, 0, &m_textureSet), "vkCreateDescriptorSetLayout"))
        return 0;
    set.bindingCount = 2;
    set.pBindings = values;
    if (!m_device.Check(vk.CreateDescriptorSetLayout(device, &set, 0, &m_valuesSet), "vkCreateDescriptorSetLayout"))
        return 0;

    const VkDescriptorSetLayout sets[NUM_SETS] = { m_textureSet, m_textureSet, m_valuesSet, m_textureSet, m_textureSet };
    const VkPushConstantRange pushed[2] = { { VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(sPushed::transform) },
                                            { VK_SHADER_STAGE_FRAGMENT_BIT, offsetof(sPushed, leastAlpha), sizeof(sPushed::leastAlpha) } };
    VkPipelineLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = NUM_SETS;
    layout.pSetLayouts = sets;
    layout.pushConstantRangeCount = 2;
    layout.pPushConstantRanges = pushed;
    if (!m_device.Check(vk.CreatePipelineLayout(device, &layout, 0, &m_layout), "vkCreatePipelineLayout") || m_device.IsLost())
        return 0;
    m_stop = 0;
    m_thread = PlatformStartThread(MakeKnown, this, "Pipelines", PRIORITY_NORMAL);      // without it each is made when it is needed
    return 1;
}

void cVulkanPipelines::Stop()
{
    const VkDevice device = m_device.m_device;
    if (device == VK_NULL_HANDLE)
        return;
    m_stop = 1;
    PlatformJoinThread(m_thread);
    m_thread = 0;
    for (std::atomic<VkPipeline> &known : m_known)
        vk.DestroyPipeline(device, known.exchange(VK_NULL_HANDLE), 0);
    for (const sPipeline &made : m_pipelines)
        vk.DestroyPipeline(device, made.pipeline, 0);
    m_pipelines.clear();
    vk.DestroyPipelineLayout(device, m_layout, 0);
    vk.DestroyDescriptorSetLayout(device, m_textureSet, 0);
    vk.DestroyDescriptorSetLayout(device, m_valuesSet, 0);
    m_layout = VK_NULL_HANDLE;
    m_textureSet = m_valuesSet = VK_NULL_HANDLE;
    for (VkShaderModule *const shader : { &m_flatVertex, &m_flatFragment, &m_modelVertex[0], &m_modelVertex[1], &m_modelFragment[0], &m_modelFragment[1],
                                          &m_modelFragment[2], &m_terrainVertex, &m_terrainFragment, &m_volumeVertex, &m_bumpsVertex[0],
                                          &m_bumpsVertex[1], &m_bumpsFragment[0], &m_bumpsFragment[1] }) {
        vk.DestroyShaderModule(device, *shader, 0);
        *shader = VK_NULL_HANDLE;
    }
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

void cVulkanPipelines::MakeKnown(void *pipelines)
{
    cVulkanPipelines &self = *(cVulkanPipelines *)pipelines;
    for (size_t i = 0; i < NUM_KNOWN_LOOKS && !self.m_stop; i++) {
        VkResult result;
        self.m_known[i] = self.Make(sKnownLooks[i], result);        // failed: it is tried again when it is needed, and reported then
    }
}

VkPipeline cVulkanPipelines::Get(const sVulkanLook &wanted)
{
    sVulkanLook look = wanted;              // without what makes no difference, so that there are fewer
    sDrawState &state = look.state;
    state.depthBias = state.stencilValue = 0;
    if (!state.depthTest)
        state.depthAlways = state.depthWrite = 0;
    if (!state.colourWrite)
        state.blend = 0;
    if (!state.blend)
        state.blendSource = state.blendThere = 0;
    if (!state.cull)
        state.cullFront = 0;
    if (!state.stencil) {
        state.stencilTest = 0;
        memset(state.stencilOps, 0, sizeof(state.stencilOps));
    }
    for (const sPipeline &made : m_pipelines)
        if (memcmp(&made.look, &look, sizeof(look)) == 0)
            return made.pipeline;
    int known = 0;
    for (size_t i = 0; i < NUM_KNOWN_LOOKS; i++)
        if (memcmp(&sKnownLooks[i], &look, sizeof(look)) == 0) {
            const VkPipeline ready = m_known[i];
            if (ready != VK_NULL_HANDLE)
                return ready;
            known = 1;
        }
    if (!known && CmdLine_HasArg("/checkvulkan")) {     // for tools/vulkanlooks.py
        int values[sizeof(look) / sizeof(int)];
        memcpy(values, &look, sizeof(look));
        fprintf(stderr, "Vulkan look:");
        for (const int value : values)
            fprintf(stderr, " %d", value);
        fprintf(stderr, "\n");
    }
    VkResult result;
    const sPipeline made = { look, Make(look, result) };
    m_device.Check(result, "vkCreateGraphicsPipelines");
    if (made.pipeline != VK_NULL_HANDLE)
        m_pipelines.push_back(made);
    return made.pipeline;
}

// Also called by the thread: only reads what Start has made.
VkPipeline cVulkanPipelines::Make(const sVulkanLook &look, VkResult &result) const
{
    const sDrawState &state = look.state;
    const bool model = look.shader != VULKAN_FLAT, terrain = look.shader == VULKAN_TERRAIN || look.shader == VULKAN_TERRAIN_BUMPS, volume = look.shader == VULKAN_VOLUME;
    const bool bumps = look.shader == VULKAN_MODEL_BUMPS || look.shader == VULKAN_TERRAIN_BUMPS;
    const uint32_t vertexValues[2] = { (uint32_t)look.lit, (uint32_t)look.secondFrom }, pixelValues[2] = { (uint32_t)look.holes, (uint32_t)look.combine };
    const VkSpecializationMapEntry constants[2] = { { 0, 0, sizeof(uint32_t) }, { 1, sizeof(uint32_t), sizeof(uint32_t) } };
    const VkSpecializationInfo vertexConstants = { 2, constants, sizeof(vertexValues), vertexValues };
    const VkSpecializationInfo pixelConstants = { 2, constants, sizeof(pixelValues), pixelValues };       // what a shader does not have is left out
    VkPipelineShaderStageCreateInfo stages[2] = {};
    for (VkPipelineShaderStageCreateInfo &stage : stages) {
        stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stage.pName = "main";
    }
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = bumps ? m_bumpsVertex[terrain] : volume ? m_volumeVertex : terrain ? m_terrainVertex : model ? m_modelVertex[look.second != 0] : m_flatVertex;
    stages[0].pSpecializationInfo = &vertexConstants;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = bumps ? m_bumpsFragment[terrain] : terrain ? m_terrainFragment : model ? m_modelFragment[look.second] : m_flatFragment;
    stages[1].pSpecializationInfo = &pixelConstants;

    // The second buffer has what stands for the parts that vertices do not have, the same for all of them (sVulkanMissing).
    const VkVertexInputBindingDescription buffers[2] = { { 0, model ? (uint32_t)look.size : (uint32_t)sizeof(sFlatVertex), VK_VERTEX_INPUT_RATE_VERTEX },
                                                         { 1, sizeof(sVulkanMissing), VK_VERTEX_INPUT_RATE_INSTANCE } };
    const auto Part = [](uint32_t location, VkFormat format, int offset, size_t missing) {
        return VkVertexInputAttributeDescription{ location, offset < 0 ? 1u : 0u, format, offset < 0 ? (uint32_t)missing : (uint32_t)offset };
    };
    const VkVertexInputAttributeDescription modelParts[4] = {
        Part(0, VK_FORMAT_R32G32B32_SFLOAT, look.position, 0),
        Part(1, VK_FORMAT_R32G32B32_SFLOAT, look.normal, offsetof(sVulkanMissing, normal)),
        Part(2, VK_FORMAT_R8G8B8A8_UNORM, look.colour, offsetof(sVulkanMissing, colour)),
        Part(3, VK_FORMAT_R32G32_SFLOAT, look.place, offsetof(sVulkanMissing, normal))
    };
    const VkVertexInputAttributeDescription flatParts[3] = { { 0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(sFlatVertex, x) },
                                                             { 1, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(sFlatVertex, colour) },
                                                             { 2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(sFlatVertex, uv) } };
    VkPipelineVertexInputStateCreateInfo vertices = {};
    vertices.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertices.vertexBindingDescriptionCount = model && !volume ? 2 : 1;
    vertices.pVertexBindingDescriptions = buffers;
    vertices.vertexAttributeDescriptionCount = volume ? 1u : model ? 4u : 3u;
    vertices.pVertexAttributeDescriptions = model ? modelParts : flatParts;
    VkPipelineInputAssemblyStateCreateInfo shape = {};
    shape.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    shape.topology = (VkPrimitiveTopology)look.shape;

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
    info.stageCount = volume ? 1u : 2u;            // nothing of a volume is seen
    info.pStages = stages;
    info.pVertexInputState = &vertices;
    info.pInputAssemblyState = &shape;
    info.pViewportState = &viewport;
    info.pRasterizationState = &sides;
    info.pMultisampleState = &samples;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &colour;
    info.pDynamicState = &dynamic;
    info.layout = m_layout;
    info.renderPass = m_pass;
    VkPipeline pipeline = VK_NULL_HANDLE;
    const unsigned long long start = PlatformTicks();
    result = vk.CreateGraphicsPipelines(m_device.m_device, VK_NULL_HANDLE, 1, &info, 0, &pipeline);
    Times_Made("a pipeline", start);
    return result == VK_SUCCESS ? pipeline : VK_NULL_HANDLE;
}
