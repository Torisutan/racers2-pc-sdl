// VulkanObjects.cpp -- the objects of a scene on the graphics card (VulkanObjects.h). Port only.
#include "VulkanObjects.h"
#include "Lighting.h"
#include "Times.h"
#include "shaders/ModernShaders.h"
#include "VertexBuffer.h"
#include <algorithm>
#include <math.h>
#include <stddef.h>
#include <string.h>

enum { MOST_STRIP = 512 * 6, STRIP_INDICES = (MOST_STRIP - 2) * 3, RECTANGLE_INDICES = cBasicRenderer::MAX_SHADOW_VERTICES / 4 * 6 };

cVulkanObjects::cVulkanObjects(cVulkanDevice &device, cVulkanSender &sender, const cVulkanTextures &textures)
    : m_numDrawn(0), m_numCommands(0), m_device(device), m_sender(sender), m_textures(textures),
      m_memory(device, 16 << 20, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT),
      m_stream(device, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT), m_layout(VK_NULL_HANDLE), m_light(VK_FORMAT_UNDEFINED),
      m_depth(VK_FORMAT_UNDEFINED), m_seen(VK_FORMAT_UNDEFINED), m_shaders(), m_picture(0), m_firstUnsorted(0), m_surfaces(0)
{
    static_assert(sizeof(sCardCamera) == 124 && sizeof(sCardObject) == 92 && sizeof(sCardMaterial) == 192 && sizeof(sShaderLight) == 96, "as in scene.glsl");
}

int cVulkanObjects::Start(VkFormat light, VkFormat depth, VkFormat seen)
{
    m_light = light;
    m_depth = depth;
    m_seen = seen;
    m_keptPoints.resize(cBasicRenderer::MAX_BUFFERS);
    m_keptOrders.resize(cBasicRenderer::MAX_BUFFERS);
    return MakePipelines() && MakeOrders();
}

void cVulkanObjects::Stop()
{
    const VkDevice device = m_device.m_device;
    if (device == VK_NULL_HANDLE)
        return;
    Clear();
    m_old.clear();
    m_keptPoints.clear();
    m_keptOrders.clear();
    m_memory.Stop();
    m_stream.Stop();
    m_strip = m_rectangles = m_terrain = sVulkanPart();
    for (const sPipeline &made : m_pipelines)
        vk.DestroyPipeline(device, made.pipeline, 0);
    m_pipelines.clear();
    for (VkShaderModule &shader : m_shaders) {
        vk.DestroyShaderModule(device, shader, 0);
        shader = VK_NULL_HANDLE;
    }
    vk.DestroyPipelineLayout(device, m_layout, 0);
    m_layout = VK_NULL_HANDLE;
}

int cVulkanObjects::MakePipelines()
{
    const VkPushConstantRange pushed = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(sTables) };
    VkPipelineLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &m_textures.m_layout;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &pushed;
    if (!m_device.Check(vk.CreatePipelineLayout(m_device.m_device, &layout, 0, &m_layout), "vkCreatePipelineLayout"))
        return 0;
    static const struct { const uint32_t *code; size_t size; } codes[4] = { { sObjectVertexCode, sizeof(sObjectVertexCode) },
                                                                            { sObjectFragmentCode, sizeof(sObjectFragmentCode) },
                                                                            { sGroundVertexCode, sizeof(sGroundVertexCode) },
                                                                            { sGroundFragmentCode, sizeof(sGroundFragmentCode) } };
    for (int i = 0; i < 4; i++) {
        VkShaderModuleCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.pCode = codes[i].code;
        info.codeSize = codes[i].size;
        if (!m_device.Check(vk.CreateShaderModule(m_device.m_device, &info, 0, &m_shaders[i]), "vkCreateShaderModule"))
            return 0;
    }
    return 1;
}

VkPipeline cVulkanObjects::GetPipeline(const sLook &look)
{
    for (const sPipeline &made : m_pipelines)
        if (memcmp(&made.look, &look, sizeof(look)) == 0)
            return made.pipeline;

    const VkBool32 values[3] = { look.holes ? VK_TRUE : VK_FALSE, look.over ? VK_TRUE : VK_FALSE, look.shines ? VK_TRUE : VK_FALSE };
    const VkSpecializationMapEntry places[3] = { { 0, 0, sizeof(VkBool32) }, { 1, sizeof(VkBool32), sizeof(VkBool32) }, { 2, 2 * sizeof(VkBool32), sizeof(VkBool32) } };
    const VkSpecializationInfo constants = { 3, places, sizeof(values), values };
    VkPipelineShaderStageCreateInfo stages[2] = {};
    for (int i = 0; i < 2; i++) {
        stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
        stages[i].module = m_shaders[(look.ground ? 2 : 0) + i];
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
    mixing.blendEnable = look.blend ? VK_TRUE : VK_FALSE;
    mixing.srcColorBlendFactor = mixing.srcAlphaBlendFactor = factors[look.blendSource];
    mixing.dstColorBlendFactor = mixing.dstAlphaBlendFactor = factors[look.blendThere];
    mixing.colorBlendOp = mixing.alphaBlendOp = VK_BLEND_OP_ADD;
    if (look.colourWrite)
        mixing.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blending = {};
    blending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blending.attachmentCount = 1;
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
    picture.colorAttachmentCount = 1;
    picture.pColorAttachmentFormats = look.over ? &m_seen : &m_light;
    picture.depthAttachmentFormat = picture.stencilAttachmentFormat = m_depth;
    VkGraphicsPipelineCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &picture;
    info.stageCount = look.colourWrite || look.holes ? 2u : 1u;         // the volumes of shadows only count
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
    sPipeline made = { look, VK_NULL_HANDLE };
    if (!m_device.Check(vk.CreateGraphicsPipelines(m_device.m_device, VK_NULL_HANDLE, 1, &info, 0, &made.pipeline), "vkCreateGraphicsPipelines"))
        return VK_NULL_HANDLE;
    m_pipelines.push_back(made);
    return made.pipeline;
}

int cVulkanObjects::MakeOrders()
{
    cSystemVector<unsigned short> order(MOST_STRIP);
    for (size_t i = 0; i < order.size(); i++)
        order[i] = (unsigned short)i;
    MakeList(PRIMITIVE_TYPE_1, order.data(), order.size());
    if (!m_memory.TakeForBuffer(STRIP_INDICES * sizeof(unsigned short), m_strip) ||
        !m_memory.TakeForBuffer(RECTANGLE_INDICES * sizeof(unsigned short), m_rectangles))
        return 0;
    m_sender.SendBuffer(m_memory, m_strip, m_list.data(), STRIP_INDICES * sizeof(unsigned short));
    static const int corners[6] = { 0, 1, 2, 1, 3, 2 };
    m_list.clear();
    for (int i = 0; i < RECTANGLE_INDICES; i++)
        m_list.push_back((unsigned short)(i / 6 * 4 + corners[i % 6]));
    m_sender.SendBuffer(m_memory, m_rectangles, m_list.data(), RECTANGLE_INDICES * sizeof(unsigned short));
    return 1;
}

// ---- vertices and indices

void cVulkanObjects::Begin(uint64_t picture, int turn, uint64_t done)
{
    m_picture = picture;
    m_stream.Begin(turn);
    size_t left = 0;
    for (sOld &old : m_old) {
        if (old.picture > done)
            m_old[left++] = old;
        else
            m_memory.Free(old.part);
    }
    m_old.resize(left);
}

void cVulkanObjects::Retire(sVulkanPart &part)
{
    if (part.block < 0)
        return;
    m_old.push_back({ m_picture, part });
    part = sVulkanPart();
}

// Never into the old place, a picture may still use that.
const sVulkanPart &cVulkanObjects::Keep(sKept &kept, unsigned revision, const void *data, size_t size)
{
    cTimed timed("Sending points");
    Retire(kept.part);
    if (size > 0 && m_memory.TakeForBuffer(size, kept.part)) {
        m_sender.SendBuffer(m_memory, kept.part, data, size);
        kept.revision = revision;
    }
    return kept.part;
}

// Strips and fans become lists: then everything can be drawn at once, and rays need lists as well. The first triangles stay the first.
void cVulkanObjects::MakeList(ePrimitiveType type, const unsigned short *indices, size_t count)
{
    m_list.clear();
    const auto Put = [this, indices](size_t a, size_t b, size_t c) {
        m_list.push_back(indices[a]);
        m_list.push_back(indices[b]);
        m_list.push_back(indices[c]);
    };
    switch (type) {
    case PRIMITIVE_TYPE_1:
        for (size_t i = 0; i + 2 < count; i++)
            Put(i, i + 1 + i % 2, i + 2 - i % 2);
        break;
    case PRIMITIVE_TYPE_2:
        for (size_t i = 2; i < count; i++)
            Put(0, i - 1, i);
        break;
    case PRIMITIVE_TYPE_4:
        for (size_t i = 1; i < count; i++) {
            m_list.push_back(indices[i - 1]);
            m_list.push_back(indices[i]);
        }
        break;
    case PRIMITIVE_TYPE_0:
    case PRIMITIVE_TYPE_3:
    case PRIMITIVE_TYPE_5:
        m_list.insert(m_list.end(), indices, indices + count);
        break;
    }
}

// So many indices the list has for the first `count` of the original.
static uint32_t GetListCount(ePrimitiveType type, int count)
{
    if (type == PRIMITIVE_TYPE_1 || type == PRIMITIVE_TYPE_2)
        return count > 2 ? (uint32_t)(count - 2) * 3 : 0;
    if (type == PRIMITIVE_TYPE_4)
        return count > 1 ? (uint32_t)(count - 1) * 2 : 0;
    return (uint32_t)count;
}

static size_t GetSize(cMemoryVertexBuffer &buffer)
{
    return (size_t)buffer.GetNumVertices() * (size_t)buffer.GetVertexSize();
}

void cVulkanObjects::KeepPoints(size_t number, cMemoryVertexBuffer &buffer)
{
    sKept &kept = m_keptPoints[number];
    if (kept.part.block < 0 || kept.revision != buffer.m_revision)
        Keep(kept, buffer.m_revision, buffer.GetVertexOffset(0), GetSize(buffer));
}

void cVulkanObjects::KeepOrder(size_t number, const cMemoryPrimitiveBuffer &buffer)
{
    sKept &kept = m_keptOrders[number];
    if (kept.part.block >= 0 && kept.revision == buffer.m_revision)
        return;
    MakeList(buffer.GetType(), buffer.GetIndices(), (size_t)buffer.GetNumIndices());
    Keep(kept, buffer.m_revision, m_list.data(), m_list.size() * sizeof(m_list[0]));
}

void cVulkanObjects::SetTerrain(const sTerrainPoint *points, int count)
{
    Retire(m_terrain);
    const size_t size = (size_t)count * sizeof(sTerrainPoint);
    if (size > 0 && m_memory.TakeForBuffer(size, m_terrain))
        m_sender.SendBuffer(m_memory, m_terrain, points, size);
}

VkDeviceAddress cVulkanObjects::PlacePoints(const cScene &scene, const sSceneVertices &vertices)
{
    cMemoryVertexBuffer &buffer = *vertices.buffer;
    const void *const data = vertices.isCopy ? &scene.m_bytes[vertices.first] : buffer.GetVertexOffset(0);
    const size_t size = GetSize(buffer);
    if (size == 0)
        return 0;
    if (!buffer.m_modifiable) {
        sKept &kept = m_keptPoints[vertices.number];
        if (kept.part.block < 0 || kept.revision != vertices.revision)
            Keep(kept, vertices.revision, data, size);
        return kept.part.block < 0 ? 0 : m_memory.GetAddress(kept.part);
    }
    Retire(m_keptPoints[vertices.number].part);
    cVulkanStream::sPlace place = {};
    void *const room = m_stream.Take(size, 16, place);
    if (room == 0)
        return 0;
    memcpy(room, data, size);
    return place.address;
}

cVulkanObjects::sOrder cVulkanObjects::PlaceOrder(const cScene &scene, const sSceneIndices &indices)
{
    const cMemoryPrimitiveBuffer &buffer = *indices.buffer;
    sKept &kept = m_keptOrders[indices.number];
    if (kept.part.block < 0 || kept.revision != indices.revision) {
        MakeList(buffer.GetType(), indices.isCopy ? &scene.m_order[indices.first] : buffer.GetIndices(), (size_t)buffer.GetNumIndices());
        Keep(kept, indices.revision, m_list.data(), m_list.size() * sizeof(m_list[0]));
    }
    if (kept.part.block < 0)
        return { VK_NULL_HANDLE, 0 };
    return { m_memory.GetBuffer(kept.part), (uint32_t)(kept.part.offset / sizeof(unsigned short)) };
}

// ---- a scene

template <class T> VkDeviceAddress cVulkanObjects::Send(const cSystemVector<T> &table)
{
    cVulkanStream::sPlace place = {};
    if (table.empty())
        return 0;
    void *const room = m_stream.Take(table.size() * sizeof(T), 16, place);
    if (room == 0)
        return 0;
    memcpy(room, table.data(), table.size() * sizeof(T));
    return place.address;
}

static void CopyRows(float (&to)[4][3], const sMatrix4 &from)
{
    for (int row = 0; row < 4; row++)
        for (int i = 0; i < 3; i++)
            to[row][i] = from.m[row][i];
}

// Where the camera is: the place that `view` moves to 0, 0, 0.
static void FindEye(const sMatrix4 &view, float (&eye)[3])
{
    const float (&m)[4][4] = view.m;
    float across[3][3], size = 0.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            const int i1 = (i + 1) % 3, i2 = (i + 2) % 3, j1 = (j + 1) % 3, j2 = (j + 2) % 3;
            across[i][j] = m[i1][j1] * m[i2][j2] - m[i1][j2] * m[i2][j1];
        }
    for (int j = 0; j < 3; j++)
        size += m[0][j] * across[0][j];
    for (int i = 0; i < 3; i++)
        eye[i] = size == 0.0f ? 0.0f : -(m[3][0] * across[i][0] + m[3][1] * across[i][1] + m[3][2] * across[i][2]) / size;
}

uint32_t cVulkanObjects::AddMaterial(const sCardMaterial &material)
{
    if (m_materials.empty() || memcmp(&m_materials.back(), &material, sizeof(material)) != 0)
        m_materials.push_back(material);
    return (uint32_t)m_materials.size() - 1;
}

static uint32_t GetSampler(const sSceneTexture &texture) { return (uint32_t)(texture.down * 3 + texture.right); }

// See sMaterial::darkens in scene.glsl.
static uint32_t Darkens(const sDrawState &state)
{
    return !state.blend || state.blendThere != BLEND_NOT_SOURCE_ALPHA ? 0u : state.blendSource == BLEND_ZERO ? 2u : state.blendSource == BLEND_SOURCE_ALPHA ? 1u : 0u;
}

// What is added to the picture is light, like a flame, and has no surface.
static bool Adds(const sDrawState &state) { return state.blend && state.blendThere == BLEND_ONE; }

// Matt things have a shorter shader. The sky has no surface either.
static bool Shines(const sSceneItem &item, const sSceneModel &model)
{
    const sVector4 &shine = model.material.specular;
    return shine.w > 0.0f && shine.x + shine.y + shine.z > 0.1f && !Adds(item.state) && item.layer != SCENE_SKY;
}

uint32_t cVulkanObjects::AddModelMaterial(const sSceneItem &item, const sSceneModel &model)
{
    const sModelDraw &draw = model.draw;
    sCardMaterial material = {};
    const sSceneTexture &first = item.textures[0], &second = item.textures[draw.secondIsCube ? 2 : 1];
    material.material = model.material;
    if (draw.secondFrom)
        CopyRows(material.secondTransform, draw.secondTransform);
    material.alpha = model.materialAlpha;
    material.leastAlpha = item.leastAlpha;
    material.combine = (uint32_t)draw.combine;
    material.picture = (uint32_t)m_textures.GetPlace(first.number, 0);
    material.pictureSampler = GetSampler(first);
    if (draw.shader & MODEL_SECOND) {
        material.secondFrom = (uint32_t)draw.secondFrom;
        material.secondIsCube = draw.secondIsCube ? 1 : 0;
        material.second = (uint32_t)m_textures.GetPlace(second.number, draw.secondIsCube);
        material.secondSampler = GetSampler(second);
    }
    material.darkens = Darkens(item.state);
    const sSurface surface = first.number >= 0 ? (*m_surfaces)[(size_t)first.number] : sSurface{ -1.0f, 0.0f, 0.0f };
    sVector4 &diffuse = material.material.diffuse;
    if (model.material.glow.w != 0.0f && model.lights >= 0) {       // somebody painted light into the vertices
        material.sun = 1;
        if (model.material.ambient.w == 0.0f && diffuse.x == 0.0f && diffuse.y == 0.0f && diffuse.z == 0.0f) {
            material.sun = 2;                                       // all of it. Lamps still shine on it
            diffuse.x = diffuse.y = diffuse.z = 1.0f;
        }
    }
    material.isClear = item.state.blend && item.state.blendSource == BLEND_SOURCE_ALPHA;
    material.roughness = surface.roughness >= 0.0f ? surface.roughness : GetRoughness(model.material.specular.w);
    material.metal = surface.metal;
    material.shines = Adds(item.state) ? -surface.glow : surface.glow;
    return AddMaterial(material);
}

// Without what makes no difference, so that more can be drawn at once.
static sDrawState Simplify(sDrawState state)
{
    if (!state.depthTest)
        state.depthAlways = state.depthWrite = state.depthBias = 0;
    if (!state.colourWrite)
        state.blend = 0;
    if (!state.blend)
        state.blendSource = state.blendThere = 0;
    if (!state.cull)
        state.cullFront = 0;
    if (!state.stencil) {
        state.stencilTest = state.stencilValue = 0;
        memset(state.stencilOps, 0, sizeof(state.stencilOps));
    }
    return state;
}

// `object` still needs its world and camera. Of `look` only ground, shape and holes count.
void cVulkanObjects::AddDraw(const sSceneItem &item, int over, const sCardObject &object, sLook look, VkBuffer indices, uint32_t first, uint32_t count)
{
    size_t buffer = 0;
    while (buffer < m_buffers.size() && m_buffers[buffer] != indices)
        buffer++;
    if (buffer == m_buffers.size())
        m_buffers.push_back(indices);
    sWay way = {};
    way.state = Simplify(item.state);
    way.camera = item.camera;
    way.buffer = (int)buffer;
    way.look = look;
    way.look.over = over;
    way.look.colourWrite = way.state.colourWrite;
    way.look.blend = way.state.blend;
    way.look.blendSource = way.state.blendSource;
    way.look.blendThere = way.state.blendThere;
    size_t number = m_ways.size();
    while (number > 0 && memcmp(&m_ways[number - 1], &way, sizeof(way)) != 0)
        number--;
    if (number == 0) {
        m_ways.push_back(way);
        number = m_ways.size();
    }

    const sDrawState &state = way.state;
    const bool stays = over || !state.depthWrite || state.depthAlways || state.blend || !state.colourWrite || state.stencil;
    if (stays)
        SortDraws();
    m_draws.push_back({ (int)number - 1, (uint32_t)m_objects.size(), first, count });
    if (stays)
        m_firstUnsorted++;
    m_objects.push_back(object);
}

void cVulkanObjects::SortDraws()
{
    std::sort(m_draws.begin() + (ptrdiff_t)m_firstUnsorted, m_draws.end());
    m_firstUnsorted = m_draws.size();
}

static uint32_t At(int offset) { return (uint32_t)offset / 4; }

static void PutAddress(uint32_t (&to)[2], VkDeviceAddress address)
{
    to[0] = (uint32_t)address;
    to[1] = (uint32_t)(address >> 32);
}

static const uint32_t NOTHING = 0xffffffffu;
static const sMatrix4 s_same = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };

void cVulkanObjects::AddModel(const cScene &scene, const sSceneItem &item, int over)
{
    const sSceneModel &model = scene.m_models[(size_t)item.number];
    cMemoryVertexBuffer &buffer = *scene.m_vertices[model.points].buffer;
    const VkDeviceAddress points = m_points[model.points];
    sOrder order = m_orders[model.order];
    const ePrimitiveType type = scene.m_indices[model.order].buffer->GetType();
    const int flags = buffer.GetFlags(), numCoordinates = (flags & 8) ? buffer.GetNumTextureCoords() : 0;
    sLook look = {};
    look.holes = (model.draw.shader & MODEL_HOLES) != 0;
    look.shape = type == PRIMITIVE_TYPE_5 ? POINTS : type == PRIMITIVE_TYPE_3 || type == PRIMITIVE_TYPE_4 ? LINES : TRIANGLES;
    uint32_t count = GetListCount(type, model.count);
    if (model.lines >= 0) {
        const size_t size = (size_t)model.count * sizeof(unsigned short);
        cVulkanStream::sPlace place = {};
        void *const room = m_stream.Take(size, 16, place);
        if (room == 0)
            return;
        memcpy(room, &scene.m_lines[(size_t)model.lines], size);
        order = { place.buffer, (uint32_t)(place.offset / sizeof(unsigned short)) };
        count = (uint32_t)model.count;
        look.shape = LINES;
    }
    if (points == 0 || order.buffer == VK_NULL_HANDLE || count == 0)
        return;
    sCardObject object = {};
    CopyRows(object.world, scene.m_worlds[(size_t)item.world]);
    PutAddress(object.points, points);
    object.size = At(buffer.GetVertexSize());
    object.position = At(buffer.GetVectorOffset());
    object.normal = (flags & 2) ? At(buffer.GetNormalOffset()) : NOTHING;
    object.colour = (flags & 0x14) ? At(buffer.GetColourOffset()) : NOTHING;
    object.place = model.draw.coordinates < numCoordinates ? At(buffer.GetTextureCoordsOffset()) + 2 * (uint32_t)model.draw.coordinates : NOTHING;
    object.material = AddModelMaterial(item, model);
    object.camera = (uint32_t)item.camera;
    object.firstLight = model.lights < 0 ? 0 : m_firstLights[(size_t)model.lights];
    object.numLights = model.lights < 0 ? -1 : scene.m_lights[(size_t)model.lights].count;
    look.shines = !over && object.numLights >= 0 && Shines(item, model);
    AddDraw(item, over, object, look, order.buffer, order.first, count);
}

void cVulkanObjects::AddTerrain(const cScene &scene, const sSceneItem &item, int over)
{
    const sSceneTerrain &terrain = scene.m_terrains[(size_t)item.number];
    const size_t size = (size_t)terrain.numIndices * sizeof(unsigned int);
    cVulkanStream::sPlace place = {};
    void *const room = m_terrain.block >= 0 && size > 0 ? m_stream.Take(size, 16, place) : 0;
    if (room == 0)
        return;
    memcpy(room, &scene.m_terrainIndices[terrain.firstIndex], size);
    sCardObject object = {};
    CopyRows(object.world, scene.m_worlds[(size_t)item.world]);
    PutAddress(object.points, m_memory.GetAddress(m_terrain));
    object.size = sizeof(sTerrainPoint) / 4;
    object.position = offsetof(sTerrainPoint, position) / 4;
    object.normal = offsetof(sTerrainPoint, normal) / 4;
    object.colour = offsetof(sTerrainPoint, weights) / 4;
    object.place = offsetof(sTerrainPoint, uv) / 4;
    object.camera = (uint32_t)item.camera;
    object.firstLight = terrain.lights < 0 ? 0 : m_firstLights[(size_t)terrain.lights];
    object.numLights = terrain.lights < 0 ? 0 : scene.m_lights[(size_t)terrain.lights].count;
    sCardMaterial material = {};
    material.material = terrain.material;
    material.roughness = 1.0f;
    sLook look = {};
    look.ground = 1;
    look.shape = STRIP;
    for (int i = 0; i < terrain.numStrips; i++) {
        const sTerrainStrip &strip = scene.m_strips[terrain.firstStrip + (size_t)i];
        if (strip.numIndices == 0 || strip.numLayers == 0)
            continue;
        material.numLayers = (uint32_t)strip.numLayers;
        for (int layer = 0; layer < 4; layer++)
            material.layers[layer] = (uint32_t)m_textures.GetPlace(layer < strip.numLayers ? strip.textures[layer] : -1, 0);
        object.material = AddMaterial(material);
        AddDraw(item, over, object, look, place.buffer, (uint32_t)(place.offset / sizeof(unsigned int)) + (uint32_t)strip.first, (uint32_t)strip.numIndices);
    }
}

// `vertices`: where cScene::m_flatVertices is.
void cVulkanObjects::AddFlat(const cScene &scene, const sSceneItem &item, int over, VkDeviceAddress vertices)
{
    const sSceneFlat &flat = scene.m_flats[(size_t)item.number];
    if (vertices == 0 || flat.count < 3 || flat.count > MOST_STRIP)
        return;
    sCardMaterial material = {};
    material.leastAlpha = item.leastAlpha;
    material.picture = (uint32_t)m_textures.GetPlace(item.textures[0].number, 0);
    material.pictureSampler = GetSampler(item.textures[0]);
    material.darkens = Darkens(item.state);
    sCardObject object = {};
    CopyRows(object.world, item.world < 0 ? s_same : scene.m_worlds[(size_t)item.world]);
    PutAddress(object.points, vertices + flat.first * sizeof(sFlatVertex));
    object.size = sizeof(sFlatVertex) / 4;
    object.position = offsetof(sFlatVertex, x) / 4;
    object.normal = NOTHING;
    object.colour = offsetof(sFlatVertex, colour) / 4;
    object.place = offsetof(sFlatVertex, uv) / 4;
    object.material = AddMaterial(material);
    object.camera = (uint32_t)(item.world < 0 ? (size_t)item.camera + scene.m_cameras.size() : (size_t)item.camera);
    object.numLights = -1;
    sLook look = {};
    look.holes = item.leastAlpha > 0.0f;
    AddDraw(item, over, object, look, m_memory.GetBuffer(m_strip), (uint32_t)(m_strip.offset / sizeof(unsigned short)), (uint32_t)(flat.count - 2) * 3);
}

void cVulkanObjects::AddVolume(const cScene &scene, const sSceneItem &item, int over, cVertexBuffer &buffer)
{
    const sSceneFlat &flat = scene.m_flats[(size_t)item.number];
    const size_t size = (size_t)flat.count * (size_t)buffer.GetVertexSize();
    cVulkanStream::sPlace place = {};
    void *const room = size > 0 && flat.count <= cBasicRenderer::MAX_SHADOW_VERTICES ? m_stream.Take(size, 16, place) : 0;
    if (room == 0)
        return;
    memcpy(room, &scene.m_bytes[flat.first], size);
    sCardObject object = {};
    CopyRows(object.world, scene.m_worlds[(size_t)item.world]);
    PutAddress(object.points, place.address);
    object.size = At(buffer.GetVertexSize());
    object.position = At(buffer.GetVectorOffset());
    object.normal = object.colour = object.place = NOTHING;
    object.material = AddMaterial(sCardMaterial());
    object.camera = (uint32_t)item.camera;
    object.numLights = -1;
    AddDraw(item, over, object, sLook(), m_memory.GetBuffer(m_rectangles), (uint32_t)(m_rectangles.offset / sizeof(unsigned short)),
            (uint32_t)(flat.count / 4 * 6));
}

// Overlays lie over the finished picture, unless something else is drawn in the same area after them, like the car in front of a menu's background.
void cVulkanObjects::FindOver(const cScene &scene)
{
    m_over.assign(scene.m_items.size(), 0);
    m_areas.clear();
    for (size_t i = scene.m_items.size(); i-- > 0;) {
        const sSceneItem &item = scene.m_items[i];
        if (item.kind == SCENE_CLEAR && (scene.m_clears[(size_t)item.number].what & 1))
            break;
        if (item.layer == SCENE_UNSEEN)
            continue;
        const cRect &area = scene.m_cameras[(size_t)item.camera].area;
        bool covered = false;
        for (const cRect &other : m_areas)
            covered = covered || (area.x < other.x + other.w && other.x < area.x + area.w && area.y < other.y + other.h && other.y < area.y + area.h);
        if (item.kind == SCENE_CLEAR) {
            m_over[i] = m_areas.empty();
            if (!m_areas.empty())
                break;
        } else if (item.layer == SCENE_OVERLAYS && !covered) {
            m_over[i] = 1;
        } else if (m_areas.empty() || memcmp(&m_areas.back(), &area, sizeof(area)) != 0) {
            m_areas.push_back(area);
        }
    }
}

void cVulkanObjects::AddSteps(const cScene &scene)
{
    SortDraws();
    if (m_steps.empty())
        m_numDrawn = m_numCommands = 0;
    const sTables tables = { Send(m_cameras), Send(m_objects), Send(m_materials), Send(m_lights) };
    cVulkanStream::sPlace place = {};
    unsigned char *const room = m_draws.empty() ? 0 : (unsigned char *)m_stream.Take(m_draws.size() * sizeof(VkDrawIndexedIndirectCommand), 16, place);
    const bool good = room && tables.cameras && tables.objects && tables.materials && (tables.lights || m_lights.empty());
    int last = -1;
    for (size_t i = 0; i < m_draws.size(); i++) {
        const sDraw &draw = m_draws[i];
        if (draw.way < 0) {
            const sSceneItem &item = scene.m_items[draw.object];
            const sSceneClear &clear = scene.m_clears[(size_t)item.number];
            sStep step = {};
            step.clear = clear.what;
            step.way.look.over = m_over[draw.object];
            memcpy(step.colour, clear.colour, sizeof(step.colour));
            step.area = cRect(0, 0, 0, 0);
            m_steps.push_back(step);
        } else if (good) {
            const VkDrawIndexedIndirectCommand command = { draw.count, 1, draw.first, 0, draw.object };
            memcpy(room + i * sizeof(command), &command, sizeof(command));
            if (draw.way != last) {
                sStep step = {};
                step.way = m_ways[(size_t)draw.way];
                step.order = m_buffers[(size_t)step.way.buffer];
                step.commands = place;
                step.commands.offset += i * sizeof(command);
                step.tables = tables;
                step.area = scene.m_cameras[(size_t)step.way.camera].area;
                m_steps.push_back(step);
                m_numCommands++;
            }
            m_steps.back().count++;
            m_numDrawn++;
        }
        last = draw.way;
    }
}

void cVulkanObjects::Add(const cScene &scene, const cSystemVector<sMatrix4> &toPicture, cVertexBuffer &volumes, const cSystemVector<sSurface> &surfaces)
{
    cTimed timed("Tables for the graphics card");
    m_cameras.clear();
    m_objects.clear();
    m_materials.clear();
    m_lights.clear();
    m_firstLights.clear();
    m_points.clear();
    m_orders.clear();
    m_buffers.clear();
    m_ways.clear();
    m_draws.clear();
    m_firstUnsorted = 0;
    m_surfaces = &surfaces;
    const size_t numCameras = scene.m_cameras.size();
    for (size_t i = 0; i < toPicture.size(); i++) {
        sCardCamera camera = {};
        const sMatrix4 &view = i < numCameras ? scene.m_cameras[i].view : s_same;
        memcpy(camera.toPicture, toPicture[i].m, sizeof(camera.toPicture));
        CopyRows(camera.view, view);
        FindEye(view, camera.eye);
        m_cameras.push_back(camera);
    }
    for (const sSceneLights &lights : scene.m_lights) {
        m_firstLights.push_back((uint32_t)m_lights.size());
        for (int i = 0; i < lights.count; i++)
            m_lights.push_back(GetShaderLight(lights.lights[i], s_same));
    }
    for (const sSceneVertices &vertices : scene.m_vertices)
        m_points.push_back(PlacePoints(scene, vertices));
    for (const sSceneIndices &indices : scene.m_indices)
        m_orders.push_back(PlaceOrder(scene, indices));
    const VkDeviceAddress flat = Send(scene.m_flatVertices);
    FindOver(scene);
    for (size_t i = 0; i < scene.m_items.size(); i++) {
        const sSceneItem &item = scene.m_items[i];
        if (item.layer == SCENE_UNSEEN)
            continue;
        switch (item.kind) {
        case SCENE_CLEAR:
            SortDraws();
            m_draws.push_back({ -1, (uint32_t)i, 0, 0 });
            m_firstUnsorted++;
            break;
        case SCENE_MODEL:
            AddModel(scene, item, m_over[i]);
            break;
        case SCENE_TERRAIN:
            AddTerrain(scene, item, m_over[i]);
            break;
        case SCENE_FLAT:
            AddFlat(scene, item, m_over[i], flat);
            break;
        case SCENE_VOLUME:
            AddVolume(scene, item, m_over[i], volumes);
            break;
        }
    }
    AddSteps(scene);
    m_surfaces = 0;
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

void cVulkanObjects::Draw(VkCommandBuffer commands, int width, int height, int over)
{
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 1, &m_textures.m_set, 0, 0);
    for (const sStep &step : m_steps) {
        if (step.way.look.over != over)
            continue;
        if (step.clear) {
            ::Clear(commands, step.clear, step.colour, over, width, height);
            continue;
        }
        const cRect &area = step.area;
        const int left = std::max(area.x, 0), top = std::max(area.y, 0), right = std::min(area.x + area.w, width), bottom = std::min(area.y + area.h, height);
        const VkPipeline pipeline = left < right && top < bottom ? GetPipeline(step.way.look) : VK_NULL_HANDLE;
        if (pipeline == VK_NULL_HANDLE)
            continue;
        const VkViewport viewport = { (float)area.x, (float)area.y, (float)area.w, (float)area.h, 0.0f, 1.0f };
        const VkRect2D visible = { { left, top }, { (uint32_t)(right - left), (uint32_t)(bottom - top) } };
        vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vk.CmdSetViewport(commands, 0, 1, &viewport);
        vk.CmdSetScissor(commands, 0, 1, &visible);
        SetState(commands, step.way.state);
        vk.CmdPushConstants(commands, m_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(step.tables), &step.tables);
        vk.CmdBindIndexBuffer(commands, step.order, 0, step.way.look.ground ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
        vk.CmdDrawIndexedIndirect(commands, step.commands.buffer, step.commands.offset, step.count, sizeof(VkDrawIndexedIndirectCommand));
    }
}
