// Light probes, see LightProbes.h.
#include "LightProbes.h"
#include "shaders/ProbeShaders.h"
#include <algorithm>
#include <cmath>
#include <cstring>

struct sProbeValues {               // probes.glsl
    VkDeviceAddress data, rays, lamps, list;
    uint32_t        numLamps, number;
    float           skyFrom[3], horizon[3];
    int32_t         forget;
    int32_t         corners[cLightProbes::GRIDS][3];
    float           steps[cLightProbes::GRIDS];
    uint32_t        slower;
};
struct sAroundValues { sScreenRays rays; int32_t area[4]; sPixelPlaces places; uint32_t depths, wide, probes[2], lights[2]; float eye[3]; };        // around.comp, rays.glsl
static_assert(sizeof(sAroundValues) == 112, "as in the shader");
struct sProbePlaces { VkDeviceAddress scene, things, objects, materials, more; };        // probes.comp
static const VkDeviceSize ALL = (VkDeviceSize)cLightProbes::GRIDS * cLightProbes::WIDE * cLightProbes::HIGH * cLightProbes::WIDE, BYTES = ALL * cLightProbes::SIZE * 4,
                          LIST = (8 + 6144) * 4, RAYS = 6144 * 32 * 32, TAKEN = (BYTES + RAYS + LIST) * cLightProbes::MOST_CAMERAS;        // ProbeList and ProbeRays in probes.comp
static const float FIRST_STEP = 2.0f, WIDER = 3.0f;         // from one probe to the next in the finest grid, and so many times as far in the next

cLightProbes::cLightProbes(cVulkanDevice &device)
    : m_choose(device), m_follow(device), m_mix(device), m_spread(device), m_memory(device, TAKEN, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT),
      m_halfWidth(0), m_stream(device, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT), m_followed(0), m_known(0), m_number(0), m_slower(1)
{
}

int cLightProbes::Start(VkDescriptorSetLayout textures, int softRays, int slower)
{
    m_slower = (uint32_t)std::max(slower, 1);
    m_known = 0;
    m_number = 0;
    return m_choose.Start(sProbeListComputeCode, sizeof(sProbeListComputeCode), textures, sizeof(sProbePlaces)) &&
           m_follow.Start(softRays ? sSoftProbeRaysComputeCode : sProbeRaysComputeCode, softRays ? sizeof(sSoftProbeRaysComputeCode) : sizeof(sProbeRaysComputeCode), textures, sizeof(sProbePlaces)) &&
           m_mix.Start(sProbeMixComputeCode, sizeof(sProbeMixComputeCode), textures, sizeof(sProbePlaces)) &&
           m_spread.Start(sAroundComputeCode, sizeof(sAroundComputeCode), textures, sizeof(sAroundValues)) && m_memory.TakeForBuffer(TAKEN, m_probes);
}

void cLightProbes::Stop()
{
    m_choose.Stop();
    m_follow.Stop();
    m_mix.Stop();
    m_spread.Stop();
    m_memory.Stop();
    m_probes = m_lights = sVulkanPart();
    m_stream.Stop();
    m_places.clear();
    m_before.clear();
    m_followed = 0;
}

void cLightProbes::Begin(int turn)
{
    m_stream.Begin(turn);
    m_known = (int)m_places.size();
    m_before.clear();
    if (m_followed)
        m_before.swap(m_places);        // cVulkanStream keeps what they point to for one more picture
    m_places.clear();
    m_followed = 0;
}

VkDeviceAddress cLightProbes::AddCamera(const float (&eye)[3], const std::vector<cReference::sLamp> &lamps, const float (&skyFrom)[3], const float (&horizon)[3], int isNew)
{
    const size_t camera = m_places.size();
    if (camera >= MOST_CAMERAS || m_probes.block < 0)
        return 0;
    if (camera == 0)
        m_number++;
    cVulkanStream::sPlace lampPlace = {}, place;
    if (!lamps.empty()) {
        void *const to = m_stream.Take(lamps.size() * sizeof(lamps[0]), 16, lampPlace);
        if (to == 0)
            return 0;
        memcpy(to, lamps.data(), lamps.size() * sizeof(lamps[0]));
    }
    sProbeValues values = {};
    values.data = m_memory.GetAddress(m_probes) + BYTES * camera;
    values.rays = m_memory.GetAddress(m_probes) + BYTES * MOST_CAMERAS + RAYS * camera;
    values.lamps = lampPlace.address;
    values.list = m_memory.GetAddress(m_probes) + (BYTES + RAYS) * MOST_CAMERAS + LIST * camera;
    values.numLamps = (uint32_t)lamps.size();
    values.number = m_number;
    memcpy(values.skyFrom, skyFrom, sizeof(skyFrom));
    memcpy(values.horizon, horizon, sizeof(horizon));
    values.forget = isNew || (int)camera >= m_known;
    values.slower = m_slower;
    float step = FIRST_STEP;
    for (int grid = 0; grid < GRIDS; grid++, step *= WIDER) {
        const int half[3] = { WIDE / 2, HIGH / 2, WIDE / 2 };
        for (int i = 0; i < 3; i++)
            values.corners[grid][i] = (int32_t)floorf(eye[i] / step + 0.5f) - half[i];
        values.steps[grid] = step;
    }
    void *const to = m_stream.Take(sizeof(values), 16, place);
    if (to == 0)
        return 0;
    memcpy(to, &values, sizeof(values));
    m_places.push_back(place.address);
    return place.address;
}

static void Wait(VkCommandBuffer commands, VkPipelineStageFlags2 before, VkAccessFlags2 written, VkPipelineStageFlags2 after, VkAccessFlags2 needed)
{
    VkMemoryBarrier2 barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = before;
    barrier.srcAccessMask = written;
    barrier.dstStageMask = after;
    barrier.dstAccessMask = needed;
    VkDependencyInfo order = {};
    order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    order.memoryBarrierCount = 1;
    order.pMemoryBarriers = &barrier;
    vk.CmdPipelineBarrier2(commands, &order);
}

// The slowest of some thousand rays takes far longer than most, and small chips waited for it with nothing else to do. So the probes learn in the next picture what the rays of this one have found,
// and these run beside all that is drawn.
void cLightProbes::Follow(VkCommandBuffer commands, VkDescriptorSet textures, VkDeviceAddress scene, VkDeviceAddress things, VkDeviceAddress objects, VkDeviceAddress materials)
{
    if (m_places.empty() || scene == 0)
        return;
    const VkPipelineStageFlags2 COMPUTE = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, DRAW = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, COPY = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                INDIRECT = VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT;
    const VkAccessFlags2 READ = VK_ACCESS_2_SHADER_STORAGE_READ_BIT, WRITE = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    const VkBuffer buffer = m_memory.GetBuffer(m_probes);
    const VkDeviceSize lists = m_probes.offset + (BYTES + RAYS) * MOST_CAMERAS;
    Wait(commands, COMPUTE | DRAW | INDIRECT, WRITE, COMPUTE | INDIRECT, READ | WRITE | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT);       // for the picture before
    const auto Run = [&](int step, VkDeviceAddress place, size_t camera) {
        const sProbePlaces values = { scene, things, objects, materials, place };
        if (step == 0)
            m_choose.Run(commands, textures, &values, (int)((ALL + 63) / 64), 1);
        else
            (step == 1 ? m_follow : m_mix).RunIndirect(commands, textures, &values, buffer, lists + LIST * camera + (step == 1 ? 0 : 16));
    };
    for (size_t i = 0; i < m_before.size(); i++)
        Run(2, m_before[i], i);
    Wait(commands, COMPUTE | INDIRECT, WRITE, COMPUTE | COPY, READ | WRITE | VK_ACCESS_2_TRANSFER_WRITE_BIT);
    const uint32_t empty[8] = { 0, 1, 1, 0, 0, 1, 1, 0 };
    for (size_t i = 0; i < m_places.size(); i++)
        vk.CmdUpdateBuffer(commands, buffer, lists + LIST * i, sizeof(empty), empty);
    Wait(commands, COPY, VK_ACCESS_2_TRANSFER_WRITE_BIT, COMPUTE, READ | WRITE);
    for (size_t i = 0; i < m_places.size(); i++)
        Run(0, m_places[i], i);
    Wait(commands, COMPUTE, WRITE, COMPUTE | DRAW | INDIRECT, READ | WRITE | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT);
    for (size_t i = 0; i < m_places.size(); i++)
        Run(1, m_places[i], i);
    m_followed = 1;
}

int cLightProbes::Resize(int halfWidth, int halfHeight)
{
    m_memory.Free(m_lights);
    m_lights = sVulkanPart();
    m_halfWidth = halfWidth;
    return m_memory.TakeForBuffer((VkDeviceSize)halfWidth * (VkDeviceSize)halfHeight * 24, m_lights);       // sPackedLight in probes.glsl
}

void cLightProbes::Spread(VkCommandBuffer commands, VkDescriptorSet textures, int depths, const std::vector<sView> &views) const
{
    const VkDeviceAddress lights = GetLights();
    const VkPipelineStageFlags2 COMPUTE = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, DRAW = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    Wait(commands, DRAW, 0, COMPUTE, 0);            // for the picture before
    for (size_t i = 0; i < views.size() && i < m_places.size(); i++) {
        if (m_places[i] == 0)
            continue;
        const sView &view = views[i];
        const sAroundValues values = { view.rays, { view.area.offset.x, view.area.offset.y, (int32_t)view.area.extent.width, (int32_t)view.area.extent.height }, view.places, (uint32_t)depths,
                                       (uint32_t)m_halfWidth, { (uint32_t)m_places[i], (uint32_t)(m_places[i] >> 32) }, { (uint32_t)lights, (uint32_t)(lights >> 32) },
                                       { view.eye[0], view.eye[1], view.eye[2] } };
        m_spread.Run(commands, textures, &values, (values.area[2] + 7) / 8, (values.area[3] + 7) / 8);
    }
    Wait(commands, COMPUTE, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, DRAW, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
}
