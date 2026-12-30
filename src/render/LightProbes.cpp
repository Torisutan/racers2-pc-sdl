// Light probes, see LightProbes.h.
#include "LightProbes.h"
#include "shaders/ProbeShaders.h"
#include <algorithm>
#include <cmath>
#include <cstring>

struct sProbeValues {               // probes.glsl
    VkDeviceAddress data, fresh, lamps;
    uint32_t        numLamps, number, skyCube;
    float           horizon[3];
    int32_t         forget;
    int32_t         corners[cLightProbes::GRIDS][3];
    float           steps[cLightProbes::GRIDS];
};
struct sProbePlaces { VkDeviceAddress scene, things, objects, materials, more; };        // probes.comp
static const VkDeviceSize ALL = (VkDeviceSize)cLightProbes::GRIDS * cLightProbes::WIDE * cLightProbes::HIGH * cLightProbes::WIDE, BYTES = ALL * cLightProbes::SIZE * 4;
static const float FIRST_STEP = 2.0f, WIDER = 3.0f;         // from one probe to the next in the finest grid, and so many times as far in the next

cLightProbes::cLightProbes(cVulkanDevice &device)
    : m_follow(device), m_mix(device), m_memory(device, BYTES * (MOST_CAMERAS * 2), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT),
      m_stream(device, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT), m_known(0), m_number(0)
{
}

int cLightProbes::Start(VkDescriptorSetLayout textures)
{
    m_known = 0;
    m_number = 0;
    return m_follow.Start(sProbeRaysComputeCode, sizeof(sProbeRaysComputeCode), textures, sizeof(sProbePlaces)) &&
           m_mix.Start(sProbeMixComputeCode, sizeof(sProbeMixComputeCode), textures, sizeof(sProbePlaces)) && m_memory.TakeForBuffer(BYTES * (MOST_CAMERAS * 2), m_probes);
}

void cLightProbes::Stop()
{
    m_follow.Stop();
    m_mix.Stop();
    m_memory.Stop();
    m_probes = sVulkanPart();
    m_stream.Stop();
    m_places.clear();
}

VkDeviceAddress cLightProbes::AddCamera(const float (&eye)[3], const std::vector<cReference::sLamp> &lamps, int skyCube, const float (&horizon)[3], int isNew)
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
    values.fresh = m_memory.GetAddress(m_probes) + BYTES * (MOST_CAMERAS + camera);
    values.lamps = lampPlace.address;
    values.numLamps = (uint32_t)lamps.size();
    values.number = m_number;
    values.skyCube = skyCube < 0 ? ~0u : (uint32_t)skyCube;
    memcpy(values.horizon, horizon, sizeof(horizon));
    values.forget = isNew || (int)camera >= m_known;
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

void cLightProbes::Follow(VkCommandBuffer commands, VkDescriptorSet textures, VkDeviceAddress scene, VkDeviceAddress things, VkDeviceAddress objects, VkDeviceAddress materials) const
{
    if (m_places.empty() || scene == 0)
        return;
    const VkPipelineStageFlags2 COMPUTE = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, DRAW = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    const VkAccessFlags2 READ = VK_ACCESS_2_SHADER_STORAGE_READ_BIT, WRITE = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    Wait(commands, COMPUTE | DRAW, WRITE, COMPUTE, READ | WRITE);               // for the picture before
    for (int step = 0; step < 2; step++) {
        for (const VkDeviceAddress place : m_places) {
            const sProbePlaces values = { scene, things, objects, materials, place };
            (step ? m_mix : m_follow).Run(commands, textures, &values, (int)((ALL + 63) / 64), 1);
        }
        Wait(commands, COMPUTE, WRITE, step ? COMPUTE | DRAW : COMPUTE, READ | WRITE);
    }
}
