// Reference.cpp -- many paths of light for each pixel (Reference.h). Port only.
#include "Reference.h"
#include "CmdLine.h"
#include "PlatformTime.h"
#include "VulkanRays.h"
#include "shaders/ReferenceShaders.h"
#include <algorithm>
#include <limits.h>
#include <stdio.h>
#include <string.h>

struct sPathValues {                    // paths.comp
    VkDeviceAddress sums, lamps;
    uint32_t        numLamps, number, isFirst, isKnown, isWhite, unused;
};
static_assert(sizeof(sPathValues) == 40 && sizeof(cReference::sLamp) == 56, "as in the shader");
struct sSumValues {                     // sums.frag
    VkDeviceAddress sums;
    uint32_t        width, unused;
};

cReference::cReference(cVulkanDevice &device)
    : m_device(device), m_paths(device), m_average(device), m_memory(device, 1 << 20, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT),
      m_stream(device, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT), m_pool(VK_NULL_HANDLE), m_commands(VK_NULL_HANDLE), m_done(VK_NULL_HANDLE), m_width(0), m_height(0), m_isOn(0), m_number(0), m_atOnce(1), m_scene(0), m_picture(0)
{
}

int cReference::Start(VkDescriptorSetLayout textures, VkFormat format)
{
    m_isOn = 1;
    m_number = 0;
    m_atOnce = 1;
    return m_paths.Start(sPathsComputeCode, sizeof(sPathsComputeCode), textures, sizeof(sRayValues)) &&
           m_average.Start(sSumsFragmentCode, sizeof(sSumsFragmentCode), textures, sizeof(sSumValues), format) &&
           m_values.Make(m_device, MOST_AT_ONCE * MOST_CAMERAS * sizeof(sPathValues) + MOST_LAMPS * sizeof(sLamp), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, 0) &&
           m_device.MakeCommands(m_pool, m_commands, m_done);
}

void cReference::Stop()
{
    m_paths.Stop();
    m_average.Stop();
    m_sums = sVulkanPart();
    m_memory.Stop();
    m_stream.Stop();
    m_values.Delete(m_device);
    vk.DestroyFence(m_device.m_device, m_done, 0);
    vk.DestroyCommandPool(m_device.m_device, m_pool, 0);
    m_done = VK_NULL_HANDLE;
    m_pool = VK_NULL_HANDLE;
    m_commands = VK_NULL_HANDLE;
    m_isOn = m_number = 0;
}

int cReference::Resize(int width, int height)
{
    m_memory.Free(m_sums);
    m_sums = sVulkanPart();
    m_width = width;
    m_height = height;
    m_number = 0;
    return m_memory.TakeForBuffer((VkDeviceSize)width * (VkDeviceSize)height * 4 * sizeof(float), m_sums);
}

static void Wait(VkCommandBuffer commands, VkPipelineStageFlags2 after, VkAccessFlags2 needed, VkPipelineStageFlags2 before = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT)
{
    VkMemoryBarrier2 barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = before;
    barrier.srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    barrier.dstStageMask = after;
    barrier.dstAccessMask = needed;
    VkDependencyInfo order = {};
    order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    order.memoryBarrierCount = 1;
    order.pMemoryBarriers = &barrier;
    vk.CmdPipelineBarrier2(commands, &order);
}

// One new path for each pixel, with the commands of the picture
int cReference::FollowOnce(VkCommandBuffer commands, VkDescriptorSet textures, const std::vector<sRayValues> &cameras, const std::vector<sLamp> &lamps)
{
    m_number = 0;
    if (cameras.empty() || cameras.size() > MOST_CAMERAS || m_sums.block < 0)
        return 0;
    const size_t numLamps = std::min(lamps.size(), (size_t)MOST_LAMPS);
    cVulkanStream::sPlace lampPlace = {};
    if (numLamps > 0) {
        void *const to = m_stream.Take(numLamps * sizeof(sLamp), 16, lampPlace);
        if (to == 0)
            return 0;
        memcpy(to, lamps.data(), numLamps * sizeof(sLamp));
    }
    Wait(commands, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT);        // for the picture before
    for (const sRayValues &camera : cameras) {
        const sPathValues values = { m_memory.GetAddress(m_sums), lampPlace.address, (uint32_t)numLamps, m_picture, 1, 0, 0, 0 };
        cVulkanStream::sPlace place;
        void *const to = m_stream.Take(sizeof(values), 16, place);
        if (to == 0)
            return 0;
        memcpy(to, &values, sizeof(values));
        sRayValues all = camera;
        all.more = place.address;
        m_paths.Run(commands, textures, &all, (all.size[0] + 7) / 8, (all.size[1] + 7) / 8);
    }
    Wait(commands, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    m_picture++;                        // or the noise would stand still
    return 1;
}

// `count` more paths for each pixel. `rays`: their structures have to be made first, else 0. 0 = failed
int cReference::Send(cVulkanRays *rays, VkDescriptorSet textures, const std::vector<sRayValues> &cameras, const std::vector<sLamp> &lamps, int count)
{
    if (!m_device.BeginCommands(m_pool, m_commands, m_done))
        return 0;
    if (rays)
        rays->Build(m_commands);
    const uint32_t isWhite = CmdLine_HasArg("/furnace") ? 1 : 0;
    const uint32_t isKnown = isWhite || CmdLine_HasArg("/answer") ? 1 : 0;
    const size_t lampsPlace = MOST_AT_ONCE * MOST_CAMERAS * sizeof(sPathValues), numLamps = std::min(lamps.size(), (size_t)MOST_LAMPS);
    if (numLamps > 0)
        memcpy(m_values.data + lampsPlace, lamps.data(), numLamps * sizeof(sLamp));
    size_t place = 0;
    for (int i = 0; i < count; i++) {
        Wait(m_commands, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
             VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT);        // each adds to the one before, and the last picture may still be read
        for (const sRayValues &camera : cameras) {
            const sPathValues values = { m_memory.GetAddress(m_sums), m_values.address + lampsPlace, (uint32_t)numLamps, (uint32_t)(m_number + i), m_number + i == 0 ? 1u : 0u, isKnown, isWhite, 0 };
            memcpy(m_values.data + place, &values, sizeof(values));
            sRayValues all = camera;
            all.more = m_values.address + place;
            m_paths.Run(m_commands, textures, &all, (all.size[0] + 7) / 8, (all.size[1] + 7) / 8);
            place += sizeof(values);
        }
    }
    Wait(m_commands, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    VkSubmitInfo submit = {};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &m_commands;
    return m_device.Submit(submit, m_done) && m_device.Check(vk.WaitForFences(m_device.m_device, 1, &m_done, VK_TRUE, UINT64_MAX), "vkWaitForFences");
}

void cReference::Follow(cVulkanRays &rays, VkDescriptorSet textures, const std::vector<sRayValues> &cameras, const std::vector<sLamp> &lamps, uint64_t scene, int samples)
{
    if (cameras.empty() || cameras.size() > MOST_CAMERAS || m_sums.block < 0)
        return;
    if (scene != m_scene || m_number > INT_MAX - samples)
        m_number = 0;
    m_scene = scene;
    const unsigned int longest = samples > 0 ? 200 : 30;        // milliseconds
    if (samples <= 0)
        samples = std::min(m_atOnce, ENOUGH - m_number);
    const int first = m_number;
    for (int left = samples; left > 0;) {
        const int count = std::min(m_atOnce, left);
        const unsigned int start = PlatformMilliseconds();
        if (!Send(left == samples ? &rays : 0, textures, cameras, lamps, count)) {
            m_number = 0;
            return;
        }
        // How many go at once changes nothing but the time.
        const unsigned int time = PlatformMilliseconds() - start;
        if (time < longest / 4 && count == m_atOnce)
            m_atOnce = std::min(m_atOnce * 2, (int)MOST_AT_ONCE);
        else if (time > longest)
            m_atOnce = std::max(m_atOnce / 2, 1);
        m_number += count;
        left -= count;
    }
    if (first > 0 && (first ^ m_number) > first)         // twice as many as when it said so last
        fprintf(stderr, "Reference: nothing moves, %d paths for each pixel\n", m_number);
}

int cReference::Write(const char *name)
{
    const VkDeviceSize size = (VkDeviceSize)m_width * (VkDeviceSize)m_height * 4 * sizeof(float);
    sVulkanMapped copy;
    if (m_number == 0 || !copy.Make(m_device, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_CACHED_BIT))
        return 0;
    int isWritten = 0;
    if (m_device.BeginCommands(m_pool, m_commands, m_done)) {
        Wait(m_commands, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        const VkBufferCopy part = { m_sums.offset, 0, size };
        vk.CmdCopyBuffer(m_commands, m_memory.GetBuffer(m_sums), copy.buffer, 1, &part);
        VkSubmitInfo submit = {};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &m_commands;
        FILE *const file = m_device.Submit(submit, m_done) && m_device.Check(vk.WaitForFences(m_device.m_device, 1, &m_done, VK_TRUE, UINT64_MAX), "vkWaitForFences") ? fopen(name, "wb") : 0;
        if (file) {
            const uint16_t one = 1;
            unsigned char first;
            memcpy(&first, &one, 1);
            isWritten = fprintf(file, "PF\n%d %d\n%s\n", m_width, m_height, first ? "-1.0" : "1.0") > 0;       // the sign says in what order the bytes of a number are
            for (int y = m_height - 1; y >= 0; y--)
                for (int x = 0; x < m_width; x++) {
                    float sum[4];
                    memcpy(sum, copy.data + ((size_t)y * (size_t)m_width + (size_t)x) * sizeof(sum), sizeof(sum));
                    for (int i = 0; i < 3; i++)
                        sum[i] /= std::max(sum[3], 1.0f);
                    isWritten &= fwrite(sum, sizeof(float), 3, file) == 3;
                }
            isWritten &= fclose(file) == 0;
        }
    }
    copy.Delete(m_device);
    return isWritten;
}

void cReference::Draw(VkCommandBuffer commands, VkImageView light, VkDescriptorSet textures, const std::vector<VkRect2D> &areas) const
{
    const sSumValues values = { m_memory.GetAddress(m_sums), (uint32_t)m_width, 0 };
    std::vector<cVulkanScreenPass::sPart> parts;
    for (const VkRect2D &area : areas)
        parts.push_back({ area, &values });
    m_average.Draw(commands, light, m_width, m_height, textures, parts, true);
}
