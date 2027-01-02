// VulkanObjects.cpp -- the objects of a scene on the graphics card (VulkanObjects.h). Port only.
#include "VulkanObjects.h"
#include "CmdLine.h"
#include "Lighting.h"
#include "ModernLooks.h"
#include "Log.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "Times.h"
#include "shaders/ModernShaders.h"
#include "VertexBuffer.h"
#include <algorithm>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static_assert(sizeof(sCardCommand) == sizeof(VkDrawIndexedIndirectCommand) && offsetof(sCardCommand, first) == offsetof(VkDrawIndexedIndirectCommand, firstIndex) &&
              offsetof(sCardCommand, object) == offsetof(VkDrawIndexedIndirectCommand, firstInstance), "Vulkan reads it");

cVulkanObjects::cVulkanObjects(cVulkanDevice &device, cVulkanSender &sender, const cVulkanTextures &textures)
    : m_device(device), m_sender(sender), m_textures(textures),
      m_memory(device, 16 << 20, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT),
      m_stream(device, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT), m_layout(VK_NULL_HANDLE), m_light(VK_FORMAT_UNDEFINED), m_depth(VK_FORMAT_UNDEFINED),
      m_seen(VK_FORMAT_UNDEFINED), m_softShadows(0), m_hasOcclusion(0), m_isSteady(0), m_hasBounces(0), m_shaders(), m_prepared(NUM_SHADOW_PIPELINES), m_nextPrepared(0), m_numPrepared(0),
      m_stopThreads(0), m_threads()
{
}

// ---- what cSceneObjects needs

// A handle is a pointer or a number of 64 bits, as the processor has it.
static uint64_t ToNumber(VkBuffer buffer) { return reinterpret_cast<uint64_t>(buffer); }
static VkBuffer ToBuffer(uint64_t number) { return reinterpret_cast<VkBuffer>(number); }

int cVulkanObjects::Keep(const void *data, uint64_t size, sCardPart &part)
{
    if (!m_memory.TakeForBuffer(size, part))
        return 0;
    m_sender.SendBuffer(m_memory, part, data, size);
    return 1;
}

uint64_t cVulkanObjects::GetBuffer(const sCardPart &part) const { return ToNumber(m_memory.GetBuffer(part)); }

void *cVulkanObjects::Take(uint64_t size, uint64_t alignment, sCardPlace &place)
{
    cVulkanStream::sPlace taken = {};
    void *const room = m_stream.Take(size, alignment, taken);
    place = { ToNumber(taken.buffer), taken.offset, taken.address };
    return room;
}

// ---- start and stop

int cVulkanObjects::Start(VkFormat light, VkFormat depth, VkFormat seen, int softShadows, int occlusion, int steady, int bounces, int mirrors, cRayScene *rays)
{
    const VkBufferUsageFlags forRays = m_device.m_hasRays ? VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR : 0;    // not so after every start
    m_memory.SetMoreUsage(forRays);
    m_stream.SetMoreUsage(forRays);
    m_softShadows = softShadows;
    m_hasOcclusion = occlusion;
    m_isSteady = steady;
    m_hasBounces = bounces;
    m_light = light;
    m_depth = depth;
    m_seen = seen;
    m_prepared = cSystemVector<sPrepared>(NUM_SHADOW_PIPELINES);
    for (int i = 0; i < NUM_SHADOW_PIPELINES; i++) {
        m_prepared[(size_t)i].isShadow = 1;
        m_prepared[(size_t)i].ground = i / 2;
        m_prepared[(size_t)i].holes = i % 2;
    }
    return MakePipelines() && StartTables(mirrors, rays, m_device.m_hasRays);
}

void cVulkanObjects::Stop()
{
    const VkDevice device = m_device.m_device;
    if (device == VK_NULL_HANDLE)
        return;
    StopTables();
    m_memory.Stop();
    m_stream.Stop();
    m_stopThreads = 1;
    for (cPlatformThread *&thread : m_threads) {
        PlatformJoinThread(thread);
        thread = 0;
    }
    for (const sPipeline &made : m_pipelines)
        vk.DestroyPipeline(device, made.pipeline, 0);
    m_pipelines.clear();
    for (const sPrepared &prepared : m_prepared)
        vk.DestroyPipeline(device, prepared.pipeline, 0);
    m_prepared.clear();
    for (VkShaderModule &shader : m_shaders) {
        vk.DestroyShaderModule(device, shader, 0);
        shader = VK_NULL_HANDLE;
    }
    vk.DestroyPipelineLayout(device, m_layout, 0);
    m_layout = VK_NULL_HANDLE;
}

int cVulkanObjects::MakePipelines()
{
    const VkPushConstantRange pushed = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(sTables) + sizeof(uint32_t) };
    static_assert(sizeof(sTables) == 64, "the number of the tile follows it at once");
    VkPipelineLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &m_textures.m_layout;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &pushed;
    if (!m_device.Check(vk.CreatePipelineLayout(m_device.m_device, &layout, 0, &m_layout), "vkCreatePipelineLayout"))
        return 0;
    static const struct { const uint32_t *code; size_t size; } codes[12] = { { sObjectVertexCode, sizeof(sObjectVertexCode) },
                                                                            { sObjectFragmentCode, sizeof(sObjectFragmentCode) },
                                                                            { sGroundVertexCode, sizeof(sGroundVertexCode) },
                                                                            { sGroundFragmentCode, sizeof(sGroundFragmentCode) },
                                                                            { sShadowVertexCode, sizeof(sShadowVertexCode) },
                                                                            { sShadowFragmentCode, sizeof(sShadowFragmentCode) },
                                                                            { sObjectDepthCode, sizeof(sObjectDepthCode) },
                                                                            { sGroundDepthCode, sizeof(sGroundDepthCode) },
                                                                            { sMovedVertexCode, sizeof(sMovedVertexCode) },
                                                                            { sMovedFragmentCode, sizeof(sMovedFragmentCode) },
                                                                            { sObjectRaysFragmentCode, sizeof(sObjectRaysFragmentCode) },
                                                                            { sGroundRaysFragmentCode, sizeof(sGroundRaysFragmentCode) } };
    for (int i = 0; i < (m_device.m_hasRays ? 12 : 10); i++) {      // the last two only work on a card that follows rays
        VkShaderModuleCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.pCode = codes[i].code;
        info.codeSize = codes[i].size;
        if (!m_device.Check(vk.CreateShaderModule(m_device.m_device, &info, 0, &m_shaders[i]), "vkCreateShaderModule"))
            return 0;
    }
    return 1;
}

void cVulkanObjects::Prepare(int level)
{
    static_assert(sizeof(sLook) == sizeof(sModernLook::look), "after a change of sLook: tools/modernlooks.py --new");
    if (m_only != EVERYTHING || m_shown != 0)
        return;
    size_t count = NUM_SHADOW_PIPELINES;
    for (const sModernLook &known : sModernLooks)
        count += (known.levels >> level) & 1;
    cSystemVector<sPrepared> all(count);
    for (size_t i = 0; i < NUM_SHADOW_PIPELINES; i++) {
        all[i].isShadow = 1;
        all[i].ground = m_prepared[i].ground;
        all[i].holes = m_prepared[i].holes;
    }
    size_t next = NUM_SHADOW_PIPELINES;
    for (const sModernLook &known : sModernLooks)
        if ((known.levels >> level) & 1) {
            sLook &look = all[next++].look;
            memcpy(&look, known.look, sizeof(look));
            look.small = !look.over && m_smallPart < 1.0f;
        }
    m_prepared.swap(all);                       // nothing is made before the first picture
    m_nextPrepared = m_numPrepared = 0;
    m_stopThreads = 0;
    for (cPlatformThread *&thread : m_threads)
        thread = PlatformStartThread(PrepareThread, this, "Pipelines", PRIORITY_NORMAL);    // without it each is made when it is needed
}

void cVulkanObjects::PrepareThread(void *objects)
{
    cVulkanObjects &self = *(cVulkanObjects *)objects;
    while (!self.m_stopThreads) {
        const size_t i = self.m_nextPrepared++;
        if (i >= self.m_prepared.size())
            return;
        self.MakePrepared(self.m_prepared[i]);
    }
}

int cVulkanObjects::MakePrepared(sPrepared &prepared)
{
    int state = NOT_MADE;
    if (!prepared.state.compare_exchange_strong(state, IN_WORK))
        return 0;
    prepared.result = prepared.isShadow ? MakeShadowPipeline(prepared.ground, prepared.holes, prepared.pipeline) : MakePipeline(prepared.look, prepared.pipeline);
    prepared.state = MADE;
    if (++m_numPrepared == m_prepared.size())
        Log("The %u known pipelines are ready", (unsigned)m_prepared.size());
    return 1;
}

VkPipeline cVulkanObjects::TakePrepared(sPrepared &prepared)
{
    if (prepared.state != MADE) {
        const unsigned long long start = PlatformTicks();
        const int made = MakePrepared(prepared);
        while (prepared.state != MADE)
            PlatformSleepUntil(PlatformTicks() + PlatformTicksPerSecond() / 5000);
        Times_Made(made ? "a known pipeline" : "a known pipeline, by a thread that was waited for,", start);
    }
    m_device.Check(prepared.result, "vkCreateGraphicsPipelines");
    return prepared.pipeline;
}

VkPipeline cVulkanObjects::GetPipeline(const sLook &look)
{
    for (size_t i = NUM_SHADOW_PIPELINES; i < m_prepared.size(); i++)
        if (memcmp(&m_prepared[i].look, &look, sizeof(look)) == 0)
            return TakePrepared(m_prepared[i]);
    for (const sPipeline &made : m_pipelines)
        if (memcmp(&made.look, &look, sizeof(look)) == 0)
            return made.pipeline;

    if (CmdLine_HasArg("/checkvulkan") || CmdLine_HasArg("/evenness")) {       // for tools/modernlooks.py
        int values[sizeof(look) / sizeof(int)];
        memcpy(values, &look, sizeof(look));
        fprintf(stderr, "Modern look:");
        for (const int value : values)
            fprintf(stderr, " %d", value);
        fprintf(stderr, "\n");
    }
    const unsigned long long start = PlatformTicks();
    sPipeline made = { look, VK_NULL_HANDLE };
    if (!m_device.Check(MakePipeline(look, made.pipeline), "vkCreateGraphicsPipelines"))
        return VK_NULL_HANDLE;
    m_pipelines.push_back(made);
    Times_Made("a pipeline of the world", start);
    return made.pipeline;
}

VkResult cVulkanObjects::MakePipeline(const sLook &look, VkPipeline &pipeline) const
{
    const VkBool32 values[17] = { look.holes ? VK_TRUE : VK_FALSE, look.over ? VK_TRUE : VK_FALSE, look.shines ? VK_TRUE : VK_FALSE, m_softShadows ? VK_TRUE : VK_FALSE,
                                 look.byLamp ? VK_TRUE : VK_FALSE, m_hasOcclusion ? VK_TRUE : VK_FALSE, m_hasBounces ? VK_TRUE : VK_FALSE, look.mirrors ? VK_TRUE : VK_FALSE,
                                 look.water ? VK_TRUE : VK_FALSE, look.ice ? m_softShadows ? 6u : 3u : 0u, look.bumps == 1 ? m_softShadows ? 2u : 1u : 0u, (uint32_t)look.effect, look.wet ? m_softShadows ? 2u : 1u : 0u, look.probed ? VK_TRUE : VK_FALSE, (uint32_t)look.halved, (CmdLine_HasArg("/oneprobelight") ? CmdLine_GetArgInt("/oneprobelight") != 0 : !m_softShadows) ? VK_TRUE : VK_FALSE,
                                 look.bumps > 1 ? (uint32_t)look.bumps - 1u : 0u };
    const float finer = m_isSteady && !look.over ? (look.small ? log2f(m_smallPart) : 0.0f) - 0.5f : 0.0f;
    const int32_t shown = look.over ? 0 : m_shown;
    unsigned char data[sizeof(values) + sizeof(finer) + sizeof(shown)];
    memcpy(data, values, sizeof(values));
    memcpy(data + sizeof(values), &finer, sizeof(finer));
    memcpy(data + sizeof(values) + sizeof(finer), &shown, sizeof(shown));
    const VkSpecializationMapEntry places[19] = { { 0, 0, sizeof(VkBool32) }, { 1, sizeof(VkBool32), sizeof(VkBool32) }, { 2, 2 * sizeof(VkBool32), sizeof(VkBool32) },
                                                { 3, 3 * sizeof(VkBool32), sizeof(VkBool32) }, { 4, 4 * sizeof(VkBool32), sizeof(VkBool32) },
                                                { 5, 5 * sizeof(VkBool32), sizeof(VkBool32) }, { 6, sizeof(values), sizeof(finer) },
                                                { 7, 6 * sizeof(VkBool32), sizeof(VkBool32) },
                                                { 8, sizeof(values) + sizeof(finer), sizeof(shown) },
                                                { 9, 7 * sizeof(VkBool32), sizeof(VkBool32) }, { 10, 8 * sizeof(VkBool32), sizeof(VkBool32) },
                                                { 11, 9 * sizeof(VkBool32), sizeof(VkBool32) }, { 12, 10 * sizeof(VkBool32), sizeof(VkBool32) },
                                                { 13, 11 * sizeof(VkBool32), sizeof(VkBool32) }, { 14, 12 * sizeof(VkBool32), sizeof(VkBool32) },
                                                { 15, 13 * sizeof(VkBool32), sizeof(VkBool32) }, { 16, 14 * sizeof(VkBool32), sizeof(VkBool32) }, { 17, 15 * sizeof(VkBool32), sizeof(VkBool32) },
                                                { 18, 16 * sizeof(VkBool32), sizeof(VkBool32) } };
    const VkSpecializationInfo constants = { 19, places, sizeof(data), data };
    VkPipelineShaderStageCreateInfo stages[2] = {};
    for (int i = 0; i < 2; i++) {
        stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
        stages[i].module = m_shaders[look.onlyDepth == MOVEMENT ? 8 + i : look.onlyDepth ? 6 + look.ground : i && look.rays ? 10 + look.ground : (look.ground ? 2 : 0) + i];
        stages[i].pName = "main";
    }
    stages[0].pSpecializationInfo = stages[1].pSpecializationInfo = &constants;
    VkPipelineVertexInputStateCreateInfo vertices = {};         // the shader fetches them
    vertices.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    static const VkPrimitiveTopology shapes[NUM_SHAPES] = { VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_PRIMITIVE_TOPOLOGY_LINE_LIST, VK_PRIMITIVE_TOPOLOGY_POINT_LIST,
                                                            VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP };
    VkPipelineInputAssemblyStateCreateInfo shape = {};
    shape.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    shape.topology = shapes[look.shape];
    VkPipelineViewportStateCreateInfo viewport = {};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo sides = {};
    sides.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    sides.polygonMode = VK_POLYGON_MODE_FILL;
    sides.frontFace = VK_FRONT_FACE_CLOCKWISE;
    sides.depthBiasEnable = VK_TRUE;
    sides.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo samples = {};
    samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo tested = {};          // all of it is set later
    tested.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    tested.front.compareMask = tested.front.writeMask = tested.back.compareMask = tested.back.writeMask = 0xff;
    static const VkBlendFactor factors[] = { VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
                                             VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA };
    VkPipelineColorBlendAttachmentState mixing = {};
    mixing.blendEnable = look.blend && look.onlyDepth != MOVEMENT ? VK_TRUE : VK_FALSE;
    mixing.srcColorBlendFactor = mixing.srcAlphaBlendFactor = factors[look.blendSource];
    mixing.dstColorBlendFactor = mixing.dstAlphaBlendFactor = factors[look.blendThere];
    mixing.colorBlendOp = mixing.alphaBlendOp = VK_BLEND_OP_ADD;
    const bool small = look.onlyDepth == SMALL_DEPTH, moves = look.onlyDepth == MOVEMENT;
    if (moves)
        mixing.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT;
    else if (look.colourWrite && !look.onlyDepth)
        mixing.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blending = {};
    blending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blending.attachmentCount = small ? 0u : 1u;
    blending.pAttachments = &mixing;
    static const VkDynamicState later[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS, VK_DYNAMIC_STATE_CULL_MODE,
                                            VK_DYNAMIC_STATE_DEPTH_COMPARE_OP, VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE, VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE,
                                            VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE, VK_DYNAMIC_STATE_STENCIL_OP, VK_DYNAMIC_STATE_STENCIL_REFERENCE };
    VkPipelineDynamicStateCreateInfo dynamic = {};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = sizeof(later) / sizeof(later[0]);
    dynamic.pDynamicStates = later;
    VkPipelineRenderingCreateInfo picture = {};
    picture.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    picture.colorAttachmentCount = small ? 0u : 1u;
    static const VkFormat movement = MOVEMENT_FORMAT;
    picture.pColorAttachmentFormats = moves ? &movement : look.over ? &m_seen : &m_light;
    picture.depthAttachmentFormat = small ? VK_FORMAT_D32_SFLOAT : m_depth;
    picture.stencilAttachmentFormat = small || moves ? VK_FORMAT_UNDEFINED : m_depth;
    VkGraphicsPipelineCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &picture;
    info.stageCount = moves || (!look.onlyDepth && (look.colourWrite || look.holes)) ? 2u : 1u;         // the volumes of shadows only count
    info.pStages = stages;
    info.pVertexInputState = &vertices;
    info.pInputAssemblyState = &shape;
    info.pViewportState = &viewport;
    info.pRasterizationState = &sides;
    info.pMultisampleState = &samples;
    info.pDepthStencilState = &tested;
    info.pColorBlendState = &blending;
    info.pDynamicState = &dynamic;
    info.layout = m_layout;
    return vk.CreateGraphicsPipelines(m_device.m_device, VK_NULL_HANDLE, 1, &info, 0, &pipeline);
}

VkPipeline cVulkanObjects::GetShadowPipeline(int ground, int holes)
{
    return TakePrepared(m_prepared[(size_t)(ground * 2 + holes)]);
}

// Only depth. Both sides of each triangle count, many models have only one.
VkResult cVulkanObjects::MakeShadowPipeline(int ground, int holes, VkPipeline &pipeline) const
{
    VkPipelineShaderStageCreateInfo stages[2] = {};
    for (int i = 0; i < 2; i++) {
        stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
        stages[i].module = m_shaders[4 + i];
        stages[i].pName = "main";
    }
    VkPipelineVertexInputStateCreateInfo vertices = {};
    vertices.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo shape = {};
    shape.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    shape.topology = ground ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport = {};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo sides = {};
    sides.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    sides.polygonMode = VK_POLYGON_MODE_FILL;
    sides.cullMode = VK_CULL_MODE_NONE;
    sides.depthBiasEnable = VK_TRUE;
    sides.depthBiasSlopeFactor = 2.0f;
    sides.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo samples = {};
    samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo tested = {};
    tested.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    tested.depthTestEnable = tested.depthWriteEnable = VK_TRUE;
    tested.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    static const VkDynamicState later[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dynamic = {};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = sizeof(later) / sizeof(later[0]);
    dynamic.pDynamicStates = later;
    VkPipelineRenderingCreateInfo picture = {};
    picture.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    picture.depthAttachmentFormat = VK_FORMAT_D32_SFLOAT;
    VkGraphicsPipelineCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &picture;
    info.stageCount = holes ? 2u : 1u;
    info.pStages = stages;
    info.pVertexInputState = &vertices;
    info.pInputAssemblyState = &shape;
    info.pViewportState = &viewport;
    info.pRasterizationState = &sides;
    info.pMultisampleState = &samples;
    info.pDepthStencilState = &tested;
    info.pDynamicState = &dynamic;
    info.layout = m_layout;
    return vk.CreateGraphicsPipelines(m_device.m_device, VK_NULL_HANDLE, 1, &info, 0, &pipeline);
}

// ---- drawing

static float ToLinear(float seen) { return seen <= 0.04045f ? seen / 12.92f : powf((seen + 0.055f) / 1.055f, 2.4f); }

static void Clear(VkCommandBuffer commands, unsigned what, const float (&colour)[4], int over, int width, int height)
{
    VkClearAttachment parts[2] = {};
    uint32_t count = 0;
    if (what & 1) {
        parts[count].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        for (int i = 0; i < 4; i++)
            parts[count].clearValue.color.float32[i] = over || i == 3 ? colour[i] : ToLinear(colour[i]);
        count++;
    }
    if (what & 6) {
        if (what & 2)
            parts[count].aspectMask |= VK_IMAGE_ASPECT_DEPTH_BIT;
        if (what & 4)
            parts[count].aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
        parts[count++].clearValue.depthStencil = { 1.0f, 0 };
    }
    const VkClearRect whole = { { { 0, 0 }, { (uint32_t)width, (uint32_t)height } }, 0, 1 };
    if (count > 0)
        vk.CmdClearAttachments(commands, count, parts, 1, &whole);
}

static void SetState(VkCommandBuffer commands, const sDrawState &state)
{
    static const VkCompareOp tests[8] = { VK_COMPARE_OP_NEVER, VK_COMPARE_OP_LESS, VK_COMPARE_OP_EQUAL, VK_COMPARE_OP_LESS_OR_EQUAL,
                                          VK_COMPARE_OP_GREATER, VK_COMPARE_OP_NOT_EQUAL, VK_COMPARE_OP_GREATER_OR_EQUAL, VK_COMPARE_OP_ALWAYS };
    static const VkStencilOp ops[8] = { VK_STENCIL_OP_KEEP, VK_STENCIL_OP_ZERO, VK_STENCIL_OP_REPLACE, VK_STENCIL_OP_INCREMENT_AND_CLAMP,
                                        VK_STENCIL_OP_DECREMENT_AND_CLAMP, VK_STENCIL_OP_INVERT, VK_STENCIL_OP_INCREMENT_AND_WRAP,
                                        VK_STENCIL_OP_DECREMENT_AND_WRAP };
    static const VkCullModeFlags sides[3] = { VK_CULL_MODE_NONE, VK_CULL_MODE_BACK_BIT, VK_CULL_MODE_FRONT_BIT };
    vk.CmdSetCullMode(commands, sides[!state.cull ? 0 : state.cullFront ? 2 : 1]);
    vk.CmdSetDepthTestEnable(commands, state.depthTest ? VK_TRUE : VK_FALSE);
    vk.CmdSetDepthWriteEnable(commands, state.depthWrite ? VK_TRUE : VK_FALSE);
    vk.CmdSetDepthCompareOp(commands, state.depthAlways ? VK_COMPARE_OP_ALWAYS : VK_COMPARE_OP_LESS_OR_EQUAL);
    vk.CmdSetDepthBias(commands, (float)state.depthBias * -256.0f, 0.0f, 0.0f);         // near 1 the depth has steps of 24 bits
    vk.CmdSetStencilTestEnable(commands, state.stencil ? VK_TRUE : VK_FALSE);
    vk.CmdSetStencilReference(commands, VK_STENCIL_FACE_FRONT_AND_BACK, (uint32_t)state.stencilValue & 0xff);
    for (int back = 0; back < 2; back++) {
        const int (&op)[3] = state.stencilOps[back];
        vk.CmdSetStencilOp(commands, back ? VK_STENCIL_FACE_BACK_BIT : VK_STENCIL_FACE_FRONT_BIT, ops[op[0]], ops[op[2]], ops[op[1]], tests[state.stencilTest]);
    }
}

void cVulkanObjects::DrawShadows(VkCommandBuffer commands)
{
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 1, &m_textures.m_set, 0, 0);
    for (const sShadowStep &step : m_shadowSteps) {
        const VkPipeline pipeline = GetShadowPipeline(step.ground, step.holes);
        if (pipeline == VK_NULL_HANDLE)
            continue;
        const sShadowTile &tile = step.tile;
        const VkViewport viewport = { tile.corner[0], tile.corner[1], tile.size, tile.size, 0.0f, 1.0f };
        const VkRect2D inside = { { (int32_t)tile.corner[0], (int32_t)tile.corner[1] }, { (uint32_t)tile.size, (uint32_t)tile.size } };
        const VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vk.CmdSetViewport(commands, 0, 1, &viewport);
        vk.CmdSetScissor(commands, 0, 1, &inside);
        vk.CmdPushConstants(commands, m_layout, stages, 0, sizeof(step.tables), &step.tables);
        vk.CmdPushConstants(commands, m_layout, stages, sizeof(step.tables), sizeof(step.number), &step.number);
        vk.CmdBindIndexBuffer(commands, ToBuffer(step.order), 0, step.ground ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
        vk.CmdDrawIndexedIndirect(commands, ToBuffer(step.commands.buffer), step.commands.offset, step.count, sizeof(sCardCommand));
    }
}

void cVulkanObjects::DrawStep(VkCommandBuffer commands, const sStep &step, int width, int height, eKind kind)
{
    const cRect area = step.way.look.over ? step.area : GetDrawnArea(step.area, m_part);
    const int size = kind == SMALL_DEPTH ? 2 : 1;        // so many pixels of the picture are one
    const int left = std::max(area.x, 0) / size, top = std::max(area.y, 0) / size;
    const int right = std::min((area.x + area.w + size - 1) / size, width), bottom = std::min((area.y + area.h + size - 1) / size, height);
    sLook look = step.way.look;
    if (kind != ALL) {
        look.onlyDepth = kind;
        look.shines = look.byLamp = look.mirrors = look.water = look.rays = look.ice = look.bumps = look.effect = look.wet = look.probed = 0;
    }
    const sCardCamera &camera = m_cameras[(size_t)step.way.camera];
    look.halved = !look.probed || (camera.probeLights[0] | camera.probeLights[1]) == 0 ? 0 : step.solid ? 2 : 1;
    if (kind == MOVEMENT)
        look.holes = 0;                             // the depth knows where they are
    const VkPipeline pipeline = left < right && top < bottom ? GetPipeline(look) : VK_NULL_HANDLE;
    if (pipeline == VK_NULL_HANDLE)
        return;
    const float scale = 1.0f / (float)size;
    const VkViewport viewport = { (float)area.x * scale, (float)area.y * scale, (float)area.w * scale, (float)area.h * scale, 0.0f, 1.0f };
    const VkRect2D visible = { { left, top }, { (uint32_t)(right - left), (uint32_t)(bottom - top) } };
    vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vk.CmdSetViewport(commands, 0, 1, &viewport);
    vk.CmdSetScissor(commands, 0, 1, &visible);
    SetState(commands, step.way.state);
    if (kind == MOVEMENT) {                         // exactly what is seen in the end
        vk.CmdSetDepthCompareOp(commands, VK_COMPARE_OP_EQUAL);
        vk.CmdSetDepthWriteEnable(commands, VK_FALSE);
    }
    vk.CmdPushConstants(commands, m_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(step.tables), &step.tables);
    vk.CmdBindIndexBuffer(commands, ToBuffer(step.order), 0, look.ground ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
    vk.CmdDrawIndexedIndirect(commands, ToBuffer(step.commands.buffer), step.commands.offset, step.count, sizeof(sCardCommand));
}

void cVulkanObjects::DrawSolid(VkCommandBuffer commands, int width, int height)
{
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 1, &m_textures.m_set, 0, 0);
    for (const sStep &step : m_steps)
        if (step.solid)
            DrawStep(commands, step, width, height, SMALL_DEPTH);
}

void cVulkanObjects::DrawMoved(VkCommandBuffer commands, int width, int height)
{
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 1, &m_textures.m_set, 0, 0);
    for (const sStep &step : m_steps)
        if (step.way.moves)
            DrawStep(commands, step, width, height, MOVEMENT);
}

// Of solid things that follow each other the depth is drawn first. Then no pixel gets light that something else hides in the end.
void cVulkanObjects::Draw(VkCommandBuffer commands, int width, int height, int over)
{
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 1, &m_textures.m_set, 0, 0);
    const bool depthFirst = !over && !CmdLine_HasArg("/nodepthfirst");
    size_t known = 0;                   // up to here the depth is there
    for (size_t i = 0; i < m_steps.size(); i++) {
        const sStep &step = m_steps[i];
        if (step.way.look.over != over)
            continue;
        if (step.clear) {
            ::Clear(commands, step.clear, step.colour, over, width, height);
            continue;
        }
        if (depthFirst && i >= known)
            for (known = i; known < m_steps.size() && IsSolid(m_steps[known]) && m_steps[known].way.look.over == over; known++) {
                const sLook &look = m_steps[known].way.look;
                if (!look.holes && (look.shape == TRIANGLES || look.shape == STRIP))
                    DrawStep(commands, m_steps[known], width, height, DEPTH);
            }
        DrawStep(commands, step, width, height, ALL);
    }
}

void cVulkanObjects::TellMemory() const
{
    Times_Memory("Models", m_memory.GetUsed(), m_memory.GetTaken());
    Times_Memory("Each picture", m_stream.GetTaken(), m_stream.GetTaken());
}
