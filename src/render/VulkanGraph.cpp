// VulkanGraph.cpp -- the passes of a picture and their images (VulkanGraph.h). Port only.
#include "VulkanGraph.h"
#include "CmdLine.h"
#include "Times.h"
#include <algorithm>
#include <limits.h>
#include <stdio.h>
#include <utility>

static const struct {
    VkPipelineStageFlags2 stages;
    VkAccessFlags2        reads, writes;
    VkImageLayout         layout;
    VkImageUsageFlags     usage;
} s_uses[NUM_GRAPH_USES] = {
    { VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
      VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT },
    { VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
      VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT },
    { VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT, 0,
      VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT },
    // Not ..._SHADER_SAMPLED_READ_BIT: with that a GeForce MX130 (driver 582.78) still shows what its cache holds of an image from before.
    { VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT, 0,
      VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL, VK_IMAGE_USAGE_SAMPLED_BIT },
    { VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_IMAGE_LAYOUT_GENERAL,
      VK_IMAGE_USAGE_STORAGE_BIT },
    { VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
      VK_IMAGE_USAGE_TRANSFER_SRC_BIT },
    { VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_BLIT_BIT, 0, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
      VK_IMAGE_USAGE_TRANSFER_DST_BIT },
};

static VkImageAspectFlags GetAspects(VkFormat format)
{
    if (format != VK_FORMAT_D32_SFLOAT_S8_UINT && format != VK_FORMAT_D32_SFLOAT && format != VK_FORMAT_D16_UNORM)
        return VK_IMAGE_ASPECT_COLOR_BIT;
    VkImageAspectFlags aspects = VK_IMAGE_ASPECT_DEPTH_BIT;
    if (format == VK_FORMAT_D32_SFLOAT_S8_UINT)
        aspects |= VK_IMAGE_ASPECT_STENCIL_BIT;
    return aspects;
}

// ---- memory

static bool SharesTime(const sGraphPlace &a, const sGraphPlace &b) { return a.first <= b.last && b.first <= a.last; }

static bool SharesMemory(const sGraphPlace &a, const sGraphPlace &b) { return a.offset < b.offset + b.size && b.offset < a.offset + a.size; }

// The largest first, each at the lowest place that is free for all of its time. With a dozen images that is as good as it gets.
uint64_t PlaceInMemory(std::vector<sGraphPlace> &places)
{
    std::vector<size_t> order(places.size());
    for (size_t i = 0; i < order.size(); i++)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&places](size_t a, size_t b) { return places[a].size > places[b].size; });
    uint64_t all = 0;
    for (size_t i = 0; i < order.size(); i++) {
        sGraphPlace &place = places[order[i]];
        const auto Align = [&place](uint64_t offset) { return (offset + place.alignment - 1) / place.alignment * place.alignment; };
        uint64_t best = UINT64_MAX;
        for (size_t after = 0; after <= i; after++) {       // at the beginning, or right after one that is there
            place.offset = after == i ? 0 : Align(places[order[after]].offset + places[order[after]].size);
            bool free = place.offset < best;
            for (size_t j = 0; j < i && free; j++)
                free = !SharesTime(place, places[order[j]]) || !SharesMemory(place, places[order[j]]);
            if (free)
                best = place.offset;
        }
        place.offset = best;            // after the one that ends last there is always room
        all = std::max(all, best + place.size);
    }
    return all;
}

// ---- putting it together

cVulkanGraph::cVulkanGraph(cVulkanDevice &device) : m_device(device), m_after(), m_memory(VK_NULL_HANDLE), m_size(0), m_new(1), m_queries(VK_NULL_HANDLE), m_timed(0) {}

void cVulkanGraph::Stop()
{
    if (m_device.m_device != VK_NULL_HANDLE) {
        for (const sImage &image : m_images) {
            vk.DestroyImageView(m_device.m_device, image.view, 0);
            vk.DestroyImageView(m_device.m_device, image.depthView, 0);
            vk.DestroyImage(m_device.m_device, image.image, 0);
        }
        vk.FreeMemory(m_device.m_device, m_memory, 0);
        if (m_queries != VK_NULL_HANDLE)
            vk.DestroyQueryPool(m_device.m_device, m_queries, 0);
    }
    m_images.clear();
    m_passes.clear();
    m_after = sWaits();
    m_memory = VK_NULL_HANDLE;
    m_queries = VK_NULL_HANDLE;
    m_new = 1;
    m_timed = 0;
}

int cVulkanGraph::AddImage(const char *name, VkFormat format, int width, int height)
{
    m_images.push_back({ name, format, width, height, 0, GRAPH_SAMPLED, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, -1 });
    return (int)m_images.size() - 1;
}

int cVulkanGraph::AddLasting(const char *name, VkFormat format, int width, int height, eGraphUse after)
{
    m_images.push_back({ name, format, width, height, 1, after, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, -1 });
    return (int)m_images.size() - 1;
}

void cVulkanGraph::AddPass(const char *name, const std::vector<sUse> &uses, std::function<void(VkCommandBuffer)> draw)
{
    m_passes.push_back({ name, uses, std::move(draw), sWaits() });
}

int cVulkanGraph::Make()
{
    if (MakeImages())
        return 1;
    Stop();
    return 0;
}

int cVulkanGraph::MakeImages()
{
    const VkDevice device = m_device.m_device;
    const uint32_t most = m_device.m_properties.limits.maxImageDimension2D;
    std::vector<sGraphPlace> places;
    std::vector<char> seen;                 // for more than copies: those get no view
    std::vector<char> sampled;
    VkMemoryRequirements all = { 0, 1, UINT32_MAX };
    uint64_t apart = 0;
    for (size_t i = 0; i < m_images.size(); i++) {
        sImage &image = m_images[i];
        VkImageCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = image.format;
        info.extent = { (uint32_t)image.width, (uint32_t)image.height, 1 };
        info.mipLevels = 1;
        info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.tiling = VK_IMAGE_TILING_OPTIMAL;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        sGraphPlace place = { 0, 1, INT_MAX, 0, 0 };
        for (size_t pass = 0; pass < m_passes.size(); pass++)
            for (const sUse &use : m_passes[pass].uses) {
                if (use.image == image.twin)
                    info.usage |= s_uses[use.use].usage;
                if (use.image == (int)i) {
                    info.usage |= s_uses[use.use].usage;
                    place.first = std::min(place.first, (int)pass);
                    place.last = (int)pass;
                }
            }
        if (image.lasting) {
            info.usage |= s_uses[image.after].usage;
            place.first = 0;
            place.last = INT_MAX;
        }
        if (info.usage == 0 || image.width <= 0 || image.height <= 0 || info.extent.width > most || info.extent.height > most ||
            vk.CreateImage(device, &info, 0, &image.image) != VK_SUCCESS) {
            image.image = VK_NULL_HANDLE;
            return 0;
        }
        VkMemoryRequirements needs;
        vk.GetImageMemoryRequirements(device, image.image, &needs);
        place.size = needs.size;
        place.alignment = needs.alignment;
        places.push_back(place);
        seen.push_back((info.usage & ~(VkImageUsageFlags)(VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)) != 0);
        sampled.push_back((info.usage & VK_IMAGE_USAGE_SAMPLED_BIT) != 0);
        all.alignment = std::max(all.alignment, needs.alignment);
        all.memoryTypeBits &= needs.memoryTypeBits;             // every card has a kind of memory for all images that only it uses
        apart += needs.size;
    }
    all.size = PlaceInMemory(places);
    if (all.size == 0 || !m_device.Allocate(all, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, m_memory)) {
        m_memory = VK_NULL_HANDLE;
        return 0;
    }
    m_size = all.size;
    for (size_t i = 0; i < m_images.size(); i++) {
        sImage &image = m_images[i];
        VkImageViewCreateInfo look = {};
        look.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        look.image = image.image;
        look.viewType = VK_IMAGE_VIEW_TYPE_2D;
        look.format = image.format;
        look.subresourceRange = { GetAspects(image.format), 0, 1, 0, 1 };
        if (vk.BindImageMemory(device, image.image, m_memory, places[i].offset) != VK_SUCCESS)
            return 0;
        if (seen[i] && vk.CreateImageView(device, &look, 0, &image.view) != VK_SUCCESS) {
            image.view = VK_NULL_HANDLE;
            return 0;
        }
        look.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;           // a shader sees only one of depth and stencil
        if (sampled[i] && GetAspects(image.format) != VK_IMAGE_ASPECT_COLOR_BIT && vk.CreateImageView(device, &look, 0, &image.depthView) != VK_SUCCESS) {
            image.depthView = VK_NULL_HANDLE;
            return 0;
        }
    }
    FindWaits(places);
    if (CmdLine_HasArg("/checkvulkan"))
        fprintf(stderr, "Vulkan graph: %u passes, %u images with %.1f MB in %.1f MB\n", (unsigned)m_passes.size(), (unsigned)m_images.size(),
                (double)apart / (1 << 20), (double)all.size / (1 << 20));
    return 1;
}

// A picture begins as the one before has ended, so everything is gone through twice, and what is found the second time counts.
void cVulkanGraph::FindWaits(const std::vector<sGraphPlace> &places)
{
    struct sState {
        VkImageLayout         layout;
        VkPipelineStageFlags2 writers, readers;     // since the last writing, which includes a change of the layout
        VkAccessFlags2        written, readable;    // what must be made visible, and for whom that is done
    };
    std::vector<sState> states(m_images.size(), { VK_IMAGE_LAYOUT_UNDEFINED, 0, 0, 0, 0 });
    std::vector<char> begun(m_images.size());

    const auto Use = [&](sWaits &waits, int number, eGraphUse as) {
        const size_t image = (size_t)number;
        sState &state = states[image];
        const VkAccessFlags2 access = s_uses[as].reads | s_uses[as].writes;
        const bool first = !begun[image];
        begun[image] = 1;
        VkImageMemoryBarrier2 barrier = {};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask = state.writers | state.readers;
        barrier.srcAccessMask = state.written;
        barrier.dstStageMask = s_uses[as].stages;
        barrier.dstAccessMask = access;
        barrier.oldLayout = state.layout;
        barrier.newLayout = s_uses[as].layout;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = m_images[image].image;
        barrier.subresourceRange = { GetAspects(m_images[image].format), 0, 1, 0, 1 };
        if (first && !m_images[image].lasting) {
            // Whoever had this memory before must be done with it. The change of the layout writes there too, so it comes after waits.memory.
            barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            for (size_t other = 0; other < m_images.size(); other++)
                if (other != image && SharesMemory(places[image], places[other]) && (states[other].writers | states[other].readers) != 0) {
                    waits.memory.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
                    waits.memory.srcStageMask |= states[other].writers | states[other].readers;
                    waits.memory.srcAccessMask |= states[other].written;
                    waits.memory.dstStageMask |= barrier.dstStageMask;
                    waits.memory.dstAccessMask |= access;
                    barrier.srcStageMask |= barrier.dstStageMask;
                }
        } else if (!first && !s_uses[as].writes && barrier.oldLayout == barrier.newLayout && (state.readers & s_uses[as].stages) == s_uses[as].stages &&
                   (state.readable & access) == access) {
            return;                     // it is ready for that already
        }
        if (first)
            waits.first.push_back((int)waits.images.size());
        waits.images.push_back(barrier);
        const bool changes = barrier.oldLayout != barrier.newLayout;
        if (s_uses[as].writes)
            state = { barrier.newLayout, s_uses[as].stages, 0, s_uses[as].writes, 0 };
        else if (changes)
            state = { barrier.newLayout, s_uses[as].stages, s_uses[as].stages, 0, access };
        else
            state = { barrier.newLayout, state.writers, state.readers | s_uses[as].stages, state.written, state.readable | access };
    };
    for (int round = 0; round < 2; round++) {
        std::fill(begun.begin(), begun.end(), (char)0);
        for (sPass &pass : m_passes) {
            pass.before = sWaits();
            for (const sUse &use : pass.uses)
                Use(pass.before, use.image, use.use);
        }
        m_after = sWaits();
        for (size_t i = 0; i < m_images.size(); i++)
            if (m_images[i].lasting)
                Use(m_after, (int)i, m_images[i].after);
    }
}

void cVulkanGraph::Swap(int a, int b)
{
    sImage &one = m_images[(size_t)a], &other = m_images[(size_t)b];
    const auto Exchange = [&one, &other](sWaits &waits) {
        for (VkImageMemoryBarrier2 &barrier : waits.images)
            barrier.image = barrier.image == one.image ? other.image : barrier.image == other.image ? one.image : barrier.image;
    };
    for (sPass &pass : m_passes)
        Exchange(pass.before);
    Exchange(m_after);
    std::swap(one.image, other.image);
    std::swap(one.view, other.view);
}

// ---- drawing

void cVulkanGraph::Wait(VkCommandBuffer commands, const sWaits &waits) const
{
    if (waits.images.empty())
        return;
    std::vector<VkImageMemoryBarrier2> begin;
    VkDependencyInfo order = {};
    order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    order.imageMemoryBarrierCount = (uint32_t)waits.images.size();
    order.pImageMemoryBarriers = waits.images.data();
    if (m_new) {
        begin = waits.images;
        for (const int first : waits.first)
            begin[(size_t)first].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        order.pImageMemoryBarriers = begin.data();
    }
    if (waits.memory.srcStageMask != 0) {
        VkDependencyInfo others = {};
        others.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        others.memoryBarrierCount = 1;
        others.pMemoryBarriers = &waits.memory;
        vk.CmdPipelineBarrier2(commands, &others);
    }
    vk.CmdPipelineBarrier2(commands, &order);
}

void cVulkanGraph::Run(VkCommandBuffer commands)
{
    if (m_memory == VK_NULL_HANDLE)
        return;
    if (gTimesActive && m_device.m_abilities.times && m_queries == VK_NULL_HANDLE) {        // not known yet when the images are made
        VkQueryPoolCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        info.queryType = VK_QUERY_TYPE_TIMESTAMP;
        info.queryCount = (uint32_t)m_passes.size() * 2;
        if (vk.CreateQueryPool(m_device.m_device, &info, 0, &m_queries) != VK_SUCCESS)
            m_queries = VK_NULL_HANDLE;         // then without
    }
    uint32_t query = 0;
    const auto WriteTime = [this, commands, &query]() {
        if (m_queries != VK_NULL_HANDLE)
            vk.CmdWriteTimestamp2(commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, m_queries, query++);
    };
    if (m_queries != VK_NULL_HANDLE)
        vk.CmdResetQueryPool(commands, m_queries, 0, (uint32_t)m_passes.size() * 2);
    for (const sPass &pass : m_passes) {
        Wait(commands, pass.before);
        WriteTime();
        pass.draw(commands);
        WriteTime();
    }
    Wait(commands, m_after);
    m_new = 0;
    m_timed = m_queries != VK_NULL_HANDLE;
}

void cVulkanGraph::ReadTimes()
{
    if (!m_timed)
        return;
    m_timed = 0;
    std::vector<uint64_t> times(m_passes.size() * 2);
    if (vk.GetQueryPoolResults(m_device.m_device, m_queries, 0, (uint32_t)times.size(), times.size() * sizeof(uint64_t), times.data(), sizeof(uint64_t),
                               VK_QUERY_RESULT_64_BIT) != VK_SUCCESS)
        return;
    const uint32_t bits = m_device.m_abilities.times;
    const uint64_t mask = bits >= 64 ? UINT64_MAX : ((uint64_t)1 << bits) - 1;         // the others are nothing, and it starts again at 0
    const double tick = (double)m_device.m_properties.limits.timestampPeriod / 1000000.0;
    for (size_t i = 0; i < m_passes.size(); i++)
        Times_Card(m_passes[i].name, (double)((times[i * 2 + 1] - times[i * 2]) & mask) * tick);
}
