// VulkanObjects.cpp -- the objects of a scene on the graphics card (VulkanObjects.h). Port only.
#include "VulkanObjects.h"
#include "Lighting.h"
#include "Times.h"
#include "shaders/ModernShaders.h"
#include <algorithm>
#include <string.h>

// sDraw::way, from the most expensive change to the cheapest.
enum { WAY_BUFFER = 0, WAY_BIAS = 8, WAY_ALWAYS = 13, WAY_CULL = 14, WAY_HOLES = 16, WAY_SHAPE = 17, WAY_CAMERA = 19 };
enum { MOST_BUFFERS = 1 << (WAY_BIAS - WAY_BUFFER), MOST_CAMERAS = 1 << (32 - WAY_CAMERA) };

static uint32_t GetWay(uint32_t way, int from, int to)
{
    return way >> from & ((1u << (to - from)) - 1);
}

cVulkanObjects::cVulkanObjects(cVulkanDevice &device, cVulkanSender &sender, const cVulkanTextures &textures)
    : m_numDrawn(0), m_numCommands(0), m_device(device), m_sender(sender), m_textures(textures),
      m_memory(device, 16 << 20, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT),
      m_stream(device, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT), m_layout(VK_NULL_HANDLE), m_pipelines(), m_picture(0)
{
    static_assert(sizeof(sCardCamera) == 124 && sizeof(sCardObject) == 92 && sizeof(sCardMaterial) == 148 && sizeof(sShaderLight) == 96, "as in scene.glsl");
}

int cVulkanObjects::Start(VkFormat colour, VkFormat depth)
{
    m_keptPoints.resize(cBasicRenderer::MAX_BUFFERS);
    m_keptOrders.resize(cBasicRenderer::MAX_BUFFERS);
    return MakePipelines(colour, depth);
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
    for (VkPipeline (&both)[2] : m_pipelines)
        for (VkPipeline &pipeline : both) {
            vk.DestroyPipeline(device, pipeline, 0);
            pipeline = VK_NULL_HANDLE;
        }
    vk.DestroyPipelineLayout(device, m_layout, 0);
    m_layout = VK_NULL_HANDLE;
}

int cVulkanObjects::MakePipelines(VkFormat colour, VkFormat depth)
{
    const VkDevice device = m_device.m_device;
    const VkPushConstantRange pushed = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(sTables) };
    VkPipelineLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &m_textures.m_layout;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &pushed;
    if (!m_device.Check(vk.CreatePipelineLayout(device, &layout, 0, &m_layout), "vkCreatePipelineLayout"))
        return 0;

    VkPipelineShaderStageCreateInfo stages[2] = {};
    VkShaderModuleCreateInfo code[2] = {};
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    code[0].pCode = sObjectVertexCode;
    code[0].codeSize = sizeof(sObjectVertexCode);
    code[1].pCode = sObjectFragmentCode;
    code[1].codeSize = sizeof(sObjectFragmentCode);
    int good = 1;
    for (int i = 0; i < 2; i++) {
        code[i].sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].pName = "main";
        good &= m_device.Check(vk.CreateShaderModule(device, &code[i], 0, &stages[i].module), "vkCreateShaderModule");
    }

    VkPipelineVertexInputStateCreateInfo vertices = {};         // the shader fetches them
    vertices.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo shape = {};
    shape.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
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
    VkPipelineDepthStencilStateCreateInfo tested = {};
    tested.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    tested.depthTestEnable = tested.depthWriteEnable = VK_TRUE;
    VkPipelineColorBlendAttachmentState mixing = {};
    mixing.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blending = {};
    blending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blending.attachmentCount = 1;
    blending.pAttachments = &mixing;
    static const VkDynamicState later[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS, VK_DYNAMIC_STATE_CULL_MODE,
                                            VK_DYNAMIC_STATE_DEPTH_COMPARE_OP };
    VkPipelineDynamicStateCreateInfo dynamic = {};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = 5;
    dynamic.pDynamicStates = later;
    VkPipelineRenderingCreateInfo picture = {};
    picture.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    picture.colorAttachmentCount = 1;
    picture.pColorAttachmentFormats = &colour;
    picture.depthAttachmentFormat = depth;

    static const VkPrimitiveTopology shapes[NUM_SHAPES] = { VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_PRIMITIVE_TOPOLOGY_LINE_LIST, VK_PRIMITIVE_TOPOLOGY_POINT_LIST };
    for (int i = 0; i < NUM_SHAPES && good; i++)
        for (int holes = 0; holes < 2 && good; holes++) {
            const VkBool32 value = holes ? VK_TRUE : VK_FALSE;
            const VkSpecializationMapEntry constant = { 0, 0, sizeof(value) };
            const VkSpecializationInfo constants = { 1, &constant, sizeof(value), &value };
            stages[1].pSpecializationInfo = &constants;
            shape.topology = shapes[i];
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
            info.pDepthStencilState = &tested;
            info.pColorBlendState = &blending;
            info.pDynamicState = &dynamic;
            info.layout = m_layout;
            good = m_device.Check(vk.CreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, 0, &m_pipelines[i][holes]), "vkCreateGraphicsPipelines");
        }
    for (const VkPipelineShaderStageCreateInfo &stage : stages)
        vk.DestroyShaderModule(device, stage.module, 0);
    return good;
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

uint32_t cVulkanObjects::AddMaterial(const sSceneItem &item, const sSceneModel &model)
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
    material.pictureSampler = (uint32_t)(first.down * 3 + first.right);
    if (draw.shader & MODEL_SECOND) {
        material.secondFrom = (uint32_t)draw.secondFrom;
        material.secondIsCube = draw.secondIsCube ? 1 : 0;
        material.second = (uint32_t)m_textures.GetPlace(second.number, draw.secondIsCube);
        material.secondSampler = (uint32_t)(second.down * 3 + second.right);
    }
    if (m_materials.empty() || memcmp(&m_materials.back(), &material, sizeof(material)) != 0)
        m_materials.push_back(material);
    return (uint32_t)m_materials.size() - 1;
}

void cVulkanObjects::AddModel(const cScene &scene, const sSceneItem &item, const sSceneModel &model)
{
    const sDrawState &state = item.state;
    cMemoryVertexBuffer &buffer = *scene.m_vertices[model.points].buffer;
    const VkDeviceAddress points = m_points[model.points];
    const sOrder &order = m_orders[model.order];
    const ePrimitiveType type = scene.m_indices[model.order].buffer->GetType();
    const int flags = buffer.GetFlags(), numCoordinates = (flags & 8) ? buffer.GetNumTextureCoords() : 0;
    sDraw draw = {};
    VkBuffer indices = order.buffer;
    eShape shape = type == PRIMITIVE_TYPE_5 ? POINTS : type == PRIMITIVE_TYPE_3 || type == PRIMITIVE_TYPE_4 ? LINES : TRIANGLES;
    if (model.lines >= 0) {
        const size_t size = (size_t)model.count * sizeof(unsigned short);
        cVulkanStream::sPlace place = {};
        void *const room = m_stream.Take(size, 16, place);
        if (room == 0)
            return;
        memcpy(room, &scene.m_lines[(size_t)model.lines], size);
        indices = place.buffer;
        draw.first = (uint32_t)(place.offset / sizeof(unsigned short));
        draw.count = (uint32_t)model.count;
        shape = LINES;
    } else {
        draw.first = order.first;
        draw.count = GetListCount(type, model.count);
    }
    if (points == 0 || indices == VK_NULL_HANDLE || draw.count == 0 || item.camera >= MOST_CAMERAS)
        return;
    size_t number = 0;
    while (number < m_buffers.size() && m_buffers[number] != indices)
        number++;
    if (number == MOST_BUFFERS)
        return;
    if (number == m_buffers.size())
        m_buffers.push_back(indices);

    const auto At = [](int offset) { return (uint32_t)offset / 4; };
    const uint32_t nothing = 0xffffffffu;
    sCardObject object = {};
    CopyRows(object.world, scene.m_worlds[(size_t)item.world]);
    object.points[0] = (uint32_t)points;
    object.points[1] = (uint32_t)(points >> 32);
    object.size = At(buffer.GetVertexSize());
    object.position = At(buffer.GetVectorOffset());
    object.normal = (flags & 2) ? At(buffer.GetNormalOffset()) : nothing;
    object.colour = (flags & 0x14) ? At(buffer.GetColourOffset()) : nothing;
    object.place = model.draw.coordinates < numCoordinates ? At(buffer.GetTextureCoordsOffset()) + 2 * (uint32_t)model.draw.coordinates : nothing;
    object.material = AddMaterial(item, model);
    object.camera = (uint32_t)item.camera;
    object.firstLight = model.lights < 0 ? 0 : m_firstLights[(size_t)model.lights];
    object.numLights = model.lights < 0 ? -1 : scene.m_lights[(size_t)model.lights].count;
    draw.object = (uint32_t)m_objects.size();
    m_objects.push_back(object);

    const uint32_t cull = !state.cull ? 0u : state.cullFront ? 1u : 2u;
    draw.way = (uint32_t)number << WAY_BUFFER | (uint32_t)state.depthBias << WAY_BIAS | (state.depthAlways ? 1u : 0u) << WAY_ALWAYS | cull << WAY_CULL |
               ((model.draw.shader & MODEL_HOLES) ? 1u : 0u) << WAY_HOLES | (uint32_t)shape << WAY_SHAPE | (uint32_t)item.camera << WAY_CAMERA;
    m_draws.push_back(draw);
}

void cVulkanObjects::AddSteps(const cScene &scene, const sTables &tables)
{
    if (m_draws.empty())
        return;
    std::sort(m_draws.begin(), m_draws.end());
    cVulkanStream::sPlace place = {};
    unsigned char *const room = (unsigned char *)m_stream.Take(m_draws.size() * sizeof(VkDrawIndexedIndirectCommand), 16, place);
    if (room != 0)
        for (size_t i = 0; i < m_draws.size(); i++) {
            const sDraw &draw = m_draws[i];
            const VkDrawIndexedIndirectCommand command = { draw.count, 1, draw.first, 0, draw.object };
            memcpy(room + i * sizeof(command), &command, sizeof(command));
            if (i == 0 || draw.way != m_draws[i - 1].way) {
                sStep step = {};
                step.way = draw.way;
                step.order = m_buffers[GetWay(draw.way, WAY_BUFFER, WAY_BIAS)];
                step.commands = place;
                step.commands.offset += i * sizeof(command);
                step.tables = tables;
                step.area = scene.m_cameras[draw.way >> WAY_CAMERA].area;
                m_steps.push_back(step);
                m_numCommands++;
            }
            m_steps.back().count++;
        }
    m_numDrawn += (int)m_draws.size();
    m_draws.clear();
}

void cVulkanObjects::Add(const cScene &scene, const cSystemVector<sMatrix4> &toPicture)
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
    m_draws.clear();
    for (size_t i = 0; i < scene.m_cameras.size(); i++) {
        sCardCamera camera = {};
        memcpy(camera.toPicture, toPicture[i].m, sizeof(camera.toPicture));
        CopyRows(camera.view, scene.m_cameras[i].view);
        FindEye(scene.m_cameras[i].view, camera.eye);
        m_cameras.push_back(camera);
    }
    static const sMatrix4 inWorld = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };
    for (const sSceneLights &lights : scene.m_lights) {
        m_firstLights.push_back((uint32_t)m_lights.size());
        for (int i = 0; i < lights.count; i++)
            m_lights.push_back(GetShaderLight(lights.lights[i], inWorld));
    }
    for (const sSceneVertices &vertices : scene.m_vertices)
        m_points.push_back(PlacePoints(scene, vertices));
    for (const sSceneIndices &indices : scene.m_indices)
        m_orders.push_back(PlaceOrder(scene, indices));

    if (m_steps.empty())
        m_numDrawn = m_numCommands = 0;
    // The tables are only complete after the last object, so the steps get them at the end.
    const size_t firstStep = m_steps.size();
    for (const sSceneItem &item : scene.m_items) {
        const sDrawState &state = item.state;
        if (item.kind == SCENE_CLEAR) {
            const sSceneClear &clear = scene.m_clears[(size_t)item.number];
            AddSteps(scene, sTables());
            sStep step = {};
            step.clear = clear.what;
            memcpy(step.colour, clear.colour, sizeof(step.colour));
            step.area = cRect(0, 0, 0, 0);
            m_steps.push_back(step);
        } else if (item.kind == SCENE_MODEL && item.layer != SCENE_UNSEEN && state.depthTest && state.depthWrite && state.colourWrite && !state.blend &&
                   !state.stencil) {            // the others: RASTER.md, B4
            AddModel(scene, item, scene.m_models[(size_t)item.number]);
        }
    }
    AddSteps(scene, sTables());
    const sTables tables = { Send(m_cameras), Send(m_objects), Send(m_materials), Send(m_lights) };
    const bool good = tables.cameras && tables.objects && tables.materials && (tables.lights || m_lights.empty());
    for (size_t i = firstStep; i < m_steps.size(); i++) {
        m_steps[i].tables = tables;
        if (!good)
            m_steps[i].count = 0;
    }
}

void cVulkanObjects::Draw(VkCommandBuffer commands, int width, int height) const
{
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 1, &m_textures.m_set, 0, 0);
    for (const sStep &step : m_steps) {
        if (step.clear) {
            VkClearAttachment parts[2] = {};
            uint32_t count = 0;
            if (step.clear & 1) {
                parts[count].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                memcpy(parts[count++].clearValue.color.float32, step.colour, sizeof(step.colour));
            }
            if (step.clear & 2) {
                parts[count].aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
                parts[count++].clearValue.depthStencil = { 1.0f, 0 };
            }
            const VkClearRect whole = { { { 0, 0 }, { (uint32_t)width, (uint32_t)height } }, 0, 1 };
            if (count > 0)
                vk.CmdClearAttachments(commands, count, parts, 1, &whole);
            continue;
        }
        const cRect &area = step.area;
        const int left = std::max(area.x, 0), top = std::max(area.y, 0), right = std::min(area.x + area.w, width), bottom = std::min(area.y + area.h, height);
        if (step.count == 0 || left >= right || top >= bottom)
            continue;
        const VkViewport viewport = { (float)area.x, (float)area.y, (float)area.w, (float)area.h, 0.0f, 1.0f };
        const VkRect2D visible = { { left, top }, { (uint32_t)(right - left), (uint32_t)(bottom - top) } };
        static const VkCullModeFlags sides[3] = { VK_CULL_MODE_NONE, VK_CULL_MODE_FRONT_BIT, VK_CULL_MODE_BACK_BIT };
        vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelines[GetWay(step.way, WAY_SHAPE, WAY_CAMERA)][GetWay(step.way, WAY_HOLES, WAY_SHAPE)]);
        vk.CmdSetViewport(commands, 0, 1, &viewport);
        vk.CmdSetScissor(commands, 0, 1, &visible);
        vk.CmdSetCullMode(commands, sides[GetWay(step.way, WAY_CULL, WAY_HOLES)]);
        vk.CmdSetDepthCompareOp(commands, GetWay(step.way, WAY_ALWAYS, WAY_CULL) ? VK_COMPARE_OP_ALWAYS : VK_COMPARE_OP_LESS_OR_EQUAL);
        vk.CmdSetDepthBias(commands, (float)GetWay(step.way, WAY_BIAS, WAY_ALWAYS) * -256.0f, 0.0f, 0.0f);     // near 1 the depth has steps of 24 bits
        vk.CmdPushConstants(commands, m_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(step.tables), &step.tables);
        vk.CmdBindIndexBuffer(commands, step.order, 0, VK_INDEX_TYPE_UINT16);
        vk.CmdDrawIndexedIndirect(commands, step.commands.buffer, step.commands.offset, step.count, sizeof(VkDrawIndexedIndirectCommand));
    }
}
