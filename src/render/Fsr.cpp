// Fsr.cpp -- AMD FidelityFX Super Resolution 3.1 (Fsr.h). Port only.
// The order of the passes, the formats of the images and the values are those of ffx_fsr3upscaler.cpp in AMD's SDK 1.1.4 (MIT, third_party/LICENSES.txt).
#include "Fsr.h"
#include "shaders/FsrShaders.h"
#include <algorithm>
#include <math.h>
#include <string.h>

// The numbers in fsr.comp. What a shader only reads comes first, what it writes from DRAWN on.
enum eFsrBinding { VALUES = 0, SPD_VALUES = 1, READ = 2, WRITTEN = 20, PYRAMID_LEVELS = 32, OUTPUT = 40, NEAREST_SAMPLER = 1000, SMOOTH_SAMPLER = 1001 };

enum { VALUES_SIZE = 512, SPD_PLACE = 256 };        // of each view in m_values. 256 is the largest step a card may ask for

struct sFsrValues {                     // cbFSR3UPSCALER_t
    int32_t size[2], sizeBefore[2], largeSize[2], largeSizeBefore[2], mostSize[2], mostLargeSize[2];
    float   toDistance[4];
    float   jitter[2], jitterBefore[2], movementScale[2], part[2], movementJitter[2];
    float   tanHalfWidth, places;
    float   seconds, exposureChange, toMetres, number;
    float   velocity, reactiveness, shadingChange, morePerPicture, leastAfterCover, unused[3];
};
static_assert(sizeof(sFsrValues) == 160, "as in the shader");
struct sSpdValues { uint32_t levels, groups, first[2], size[2]; };      // cbSPD_t
struct sFsrPushed {                     // fsr.comp
    VkDeviceAddress movements;
    int32_t         area[4], to[2], camera;
    uint32_t        light, depth, moved;
};
static_assert(sizeof(sFsrPushed) == 48, "as in the shader");

cFsr::cFsr(cVulkanDevice &device)
    : m_device(device), m_memory(device, 32 << 20, 0), m_samplers(), m_layout(VK_NULL_HANDLE), m_pool(VK_NULL_HANDLE), m_pipelineLayout(VK_NULL_HANDLE), m_pipelines(),
      m_large(VK_NULL_HANDLE), m_kept()
{
}

int cFsr::CanUse(const cVulkanDevice &device)
{
    return device.m_abilities.storageFormats && device.m_properties.limits.maxPerStageDescriptorStorageImages >= 21;
}

int cFsr::Start(VkDescriptorSetLayout textures)
{
    const VkDevice device = m_device.m_device;
    for (int i = 0; i < 2; i++) {
        VkSamplerCreateInfo sampler = {};
        sampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampler.magFilter = sampler.minFilter = i ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        sampler.mipmapMode = i ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sampler.maxLod = VK_LOD_CLAMP_NONE;
        if (!m_device.Check(vk.CreateSampler(device, &sampler, 0, &m_samplers[i]), "vkCreateSampler"))
            return 0;
    }
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    const auto Add = [&bindings](uint32_t number, VkDescriptorType type, const VkSampler *sampler) { bindings.push_back({ number, type, 1, VK_SHADER_STAGE_COMPUTE_BIT, sampler }); };
    Add(VALUES, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 0);
    Add(SPD_VALUES, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 0);
    for (uint32_t i = READ; i < READ + 14; i++)
        Add(i, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 0);
    for (uint32_t i = WRITTEN; i <= OUTPUT; i++)
        Add(i, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 0);
    Add(NEAREST_SAMPLER, VK_DESCRIPTOR_TYPE_SAMPLER, &m_samplers[0]);
    Add(SMOOTH_SAMPLER, VK_DESCRIPTOR_TYPE_SAMPLER, &m_samplers[1]);
    VkDescriptorSetLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layout.bindingCount = (uint32_t)bindings.size();
    layout.pBindings = bindings.data();
    const uint32_t sets = MAX_VIEWS * 2;
    const VkDescriptorPoolSize sizes[4] = { { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, sets * 2 }, { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, sets * 14 },
                                            { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, sets * (OUTPUT - WRITTEN + 1) }, { VK_DESCRIPTOR_TYPE_SAMPLER, sets * 2 } };
    VkDescriptorPoolCreateInfo pool = {};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.maxSets = sets;
    pool.poolSizeCount = 4;
    pool.pPoolSizes = sizes;
    if (!m_device.Check(vk.CreateDescriptorSetLayout(device, &layout, 0, &m_layout), "vkCreateDescriptorSetLayout") ||
        !m_device.Check(vk.CreateDescriptorPool(device, &pool, 0, &m_pool), "vkCreateDescriptorPool"))
        return 0;
    const VkDescriptorSetLayout same[2] = { m_layout, m_layout }, both[2] = { m_layout, textures };
    for (sKept &kept : m_kept) {
        VkDescriptorSetAllocateInfo wanted = {};
        wanted.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        wanted.descriptorPool = m_pool;
        wanted.descriptorSetCount = 2;
        wanted.pSetLayouts = same;
        if (!m_device.Check(vk.AllocateDescriptorSets(device, &wanted, kept.sets), "vkAllocateDescriptorSets"))
            return 0;
    }
    const VkPushConstantRange pushed = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(sFsrPushed) };
    VkPipelineLayoutCreateInfo pipelines = {};
    pipelines.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelines.setLayoutCount = 2;
    pipelines.pSetLayouts = both;
    pipelines.pushConstantRangeCount = 1;
    pipelines.pPushConstantRanges = &pushed;
    if (!m_device.Check(vk.CreatePipelineLayout(device, &pipelines, 0, &m_pipelineLayout), "vkCreatePipelineLayout") ||
        !m_values.Make(m_device, MAX_VIEWS * VALUES_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
        return 0;
    static const struct { const uint32_t *code; size_t size; } codes[PASSES] = {
        { sFsrComputeCode0, sizeof(sFsrComputeCode0) }, { sFsrComputeCode1, sizeof(sFsrComputeCode1) }, { sFsrComputeCode2, sizeof(sFsrComputeCode2) },
        { sFsrComputeCode3, sizeof(sFsrComputeCode3) }, { sFsrComputeCode4, sizeof(sFsrComputeCode4) }, { sFsrComputeCode5, sizeof(sFsrComputeCode5) },
        { sFsrComputeCode6, sizeof(sFsrComputeCode6) } };
    for (size_t i = 0; i < PASSES; i++) {
        VkShaderModuleCreateInfo shader = {};
        shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shader.pCode = codes[i].code;
        shader.codeSize = codes[i].size;
        VkComputePipelineCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        info.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        info.stage.pName = "main";
        info.layout = m_pipelineLayout;
        if (!m_device.Check(vk.CreateShaderModule(device, &shader, 0, &info.stage.module), "vkCreateShaderModule"))
            return 0;
        const int good = m_device.Check(vk.CreateComputePipelines(device, VK_NULL_HANDLE, 1, &info, 0, &m_pipelines[i]), "vkCreateComputePipelines");
        vk.DestroyShaderModule(device, info.stage.module, 0);
        if (!good)
            return 0;
    }
    return 1;
}

void cFsr::Stop()
{
    const VkDevice device = m_device.m_device;
    for (sKept &kept : m_kept) {
        DeleteImages(kept);
        kept = sKept();
    }
    m_memory.Stop();
    m_values.Delete(m_device);
    for (VkPipeline &pipeline : m_pipelines) {
        vk.DestroyPipeline(device, pipeline, 0);
        pipeline = VK_NULL_HANDLE;
    }
    vk.DestroyPipelineLayout(device, m_pipelineLayout, 0);
    vk.DestroyDescriptorPool(device, m_pool, 0);
    vk.DestroyDescriptorSetLayout(device, m_layout, 0);
    for (VkSampler &sampler : m_samplers) {
        vk.DestroySampler(device, sampler, 0);
        sampler = VK_NULL_HANDLE;
    }
    m_pipelineLayout = VK_NULL_HANDLE;
    m_pool = VK_NULL_HANDLE;
    m_layout = VK_NULL_HANDLE;
    m_large = VK_NULL_HANDLE;
}

void cFsr::SetOutput(VkImageView large)
{
    m_large = large;
    for (sKept &kept : m_kept)
        DeleteImages(kept);
}

// ---- images

int cFsr::MakeImage(VkFormat format, int width, int height, int levels, sImage &made)
{
    const VkDevice device = m_device.m_device;
    VkImageCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = { (uint32_t)width, (uint32_t)height, 1 };
    info.mipLevels = (uint32_t)levels;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vk.CreateImage(device, &info, 0, &made.image) != VK_SUCCESS) {
        made.image = VK_NULL_HANDLE;
        return 0;
    }
    VkMemoryRequirements needs;
    vk.GetImageMemoryRequirements(device, made.image, &needs);
    if (!m_memory.Take(needs, made.memory) || vk.BindImageMemory(device, made.image, m_memory.GetMemory(made.memory), made.memory.offset) != VK_SUCCESS)
        return 0;
    VkImageViewCreateInfo look = {};
    look.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    look.image = made.image;
    look.viewType = VK_IMAGE_VIEW_TYPE_2D;
    look.format = format;
    look.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, (uint32_t)levels, 0, 1 };
    if (vk.CreateImageView(device, &look, 0, &made.view) != VK_SUCCESS) {
        made.view = VK_NULL_HANDLE;
        return 0;
    }
    look.subresourceRange.levelCount = 1;
    for (int i = 0; i < MIPS && levels > 1; i++) {
        look.subresourceRange.baseMipLevel = (uint32_t)i;
        if (vk.CreateImageView(device, &look, 0, &made.levels[i]) != VK_SUCCESS) {
            made.levels[i] = VK_NULL_HANDLE;
            return 0;
        }
    }
    return 1;
}

void cFsr::DeleteImages(sKept &kept)
{
    for (sImage &image : kept.images) {
        vk.DestroyImageView(m_device.m_device, image.view, 0);
        for (const VkImageView level : image.levels)
            vk.DestroyImageView(m_device.m_device, level, 0);
        vk.DestroyImage(m_device.m_device, image.image, 0);
        m_memory.Free(image.memory);
        image = sImage();
    }
    kept.width = kept.height = kept.largeWidth = kept.largeHeight = 0;
}

int cFsr::MakeImages(sKept &kept, const sView &view)
{
    const int width = (int)view.from.extent.width, height = (int)view.from.extent.height, largeWidth = (int)view.to.extent.width, largeHeight = (int)view.to.extent.height;
    const int halfWidth = std::max(width / 2, 1 << (MIPS - 1)), halfHeight = std::max(height / 2, 1);       // there are always enough levels
    const struct { VkFormat format; int width, height, levels; } wanted[NUM_IMAGES] = {
        { VK_FORMAT_R8_UNORM, width, height, 1 }, { VK_FORMAT_R8_UNORM, width, height, 1 },                                     // ACCUMULATION
        { VK_FORMAT_R16_SFLOAT, width, height, 1 }, { VK_FORMAT_R16_SFLOAT, width, height, 1 },                                 // LUMA
        { VK_FORMAT_R16G16B16A16_SFLOAT, width, height, 1 }, { VK_FORMAT_R16G16B16A16_SFLOAT, width, height, 1 },               // HISTORY
        { VK_FORMAT_R16G16B16A16_SFLOAT, largeWidth, largeHeight, 1 }, { VK_FORMAT_R16G16B16A16_SFLOAT, largeWidth, largeHeight, 1 },       // UPSCALED
        { VK_FORMAT_R16_SFLOAT, width, height, 1 },             // BETWEEN: the farthest depth first, then what flickers
        { VK_FORMAT_R8_UNORM, halfWidth, halfHeight, 1 },       // CHANGE
        { VK_FORMAT_R8_UNORM, largeWidth, largeHeight, 1 },     // LOCKS
        { VK_FORMAT_R16G16_SFLOAT, halfWidth, halfHeight, MIPS },
        { VK_FORMAT_R16_SFLOAT, halfWidth, halfHeight, 1 },     // FARTHEST
        { VK_FORMAT_R32_UINT, 1, 1, 1 },                        // COUNTER
        { VK_FORMAT_R8G8B8A8_UNORM, width, height, 1 },         // REACTIVE
        { VK_FORMAT_R32G32B32A32_SFLOAT, 1, 1, 1 },             // INFO
        { VK_FORMAT_R16G16_SFLOAT, width, height, 1 },          // MOVED
        { VK_FORMAT_R32_SFLOAT, width, height, 1 },             // NEAREST
        { VK_FORMAT_R32_UINT, width, height, 1 },               // NEAREST_BEFORE
    };
    for (size_t i = 0; i < NUM_IMAGES; i++)
        if (!MakeImage(wanted[i].format, wanted[i].width, wanted[i].height, wanted[i].levels, kept.images[i])) {
            DeleteImages(kept);
            return 0;
        }
    kept.width = width;
    kept.height = height;
    kept.largeWidth = largeWidth;
    kept.largeHeight = largeHeight;
    kept.isNew = 1;
    kept.odd = 0;
    return 1;
}

void cFsr::FillSets(const sKept &kept, size_t number)
{
    for (int odd = 0; odd < 2; odd++) {
        const VkDescriptorBufferInfo values[2] = { { m_values.buffer, number * VALUES_SIZE, sizeof(sFsrValues) },
                                                   { m_values.buffer, number * VALUES_SIZE + SPD_PLACE, sizeof(sSpdValues) } };
        std::vector<VkDescriptorImageInfo> images;
        std::vector<VkWriteDescriptorSet> writes;
        images.reserve(64);                 // `writes` points into it
        const auto Write = [&](uint32_t binding, VkDescriptorType type) {
            VkWriteDescriptorSet write = {};
            write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet = kept.sets[odd];
            write.dstBinding = binding;
            write.descriptorCount = 1;
            write.descriptorType = type;
            writes.push_back(write);
        };
        const auto Put = [&](uint32_t binding, VkImageView view) {
            images.push_back({ VK_NULL_HANDLE, view, VK_IMAGE_LAYOUT_GENERAL });
            Write(binding, binding < WRITTEN ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
            writes.back().pImageInfo = &images.back();
        };
        for (uint32_t i = 0; i < 2; i++) {
            Write(VALUES + i, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
            writes.back().pBufferInfo = &values[i];
        }
        const int even = 1 - odd;
        const int read[14] = { MOVED, NEAREST, NEAREST_BEFORE, ACCUMULATION + odd, CHANGE, LUMA + odd, LUMA + even, BETWEEN, FARTHEST, HISTORY + odd, UPSCALED + odd, INFO, PYRAMID, REACTIVE };
        for (uint32_t i = 0; i < 14; i++)
            Put(READ + i, kept.images[read[i]].view);
        const int written[12] = { MOVED, NEAREST, NEAREST_BEFORE, ACCUMULATION + even, CHANGE, LUMA + odd, BETWEEN, FARTHEST, HISTORY + even, UPSCALED + even, INFO, COUNTER };
        for (uint32_t i = 0; i < 12; i++)
            Put(WRITTEN + i, kept.images[written[i]].view);
        for (uint32_t i = 0; i < MIPS; i++)
            Put(PYRAMID_LEVELS + i, kept.images[PYRAMID].levels[i]);
        Put(PYRAMID_LEVELS + MIPS, kept.images[REACTIVE].view);
        Put(PYRAMID_LEVELS + MIPS + 1, kept.images[LOCKS].view);
        Put(OUTPUT, m_large);
        vk.UpdateDescriptorSets(m_device.m_device, (uint32_t)writes.size(), writes.data(), 0, 0);
    }
}

int cFsr::Prepare(const std::vector<sView> &views)
{
    if (views.size() > MAX_VIEWS || m_large == VK_NULL_HANDLE)
        return 0;
    for (size_t i = 0; i < views.size(); i++) {
        sKept &kept = m_kept[i];
        const VkExtent2D from = views[i].from.extent, to = views[i].to.extent;
        if (kept.width == (int)from.width && kept.height == (int)from.height && kept.largeWidth == (int)to.width && kept.largeHeight == (int)to.height)
            continue;
        if (kept.width != 0 && !m_device.WaitIdle())            // hardly ever: another number of players
            return 0;
        DeleteImages(kept);
        if (!MakeImages(kept, views[i]))
            return 0;
        FillSets(kept, i);
    }
    return 1;
}

// ---- drawing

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

void cFsr::Clear(VkCommandBuffer commands, const sImage &image, const VkClearColorValue &colour) const
{
    const VkImageSubresourceRange all = { VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1 };
    vk.CmdClearColorImage(commands, image.image, VK_IMAGE_LAYOUT_GENERAL, &colour, 1, &all);
}

static float Length(const float (&v)[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// How far the middle of the picture is away, in the unit of sScreenRays, straight ahead.
static float GetAhead(const sScreenRays &rays)
{
    const float (&a)[3] = rays.right, (&b)[3] = rays.down;
    const float ahead[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    return fabsf(ahead[0] * rays.middle[0] + ahead[1] * rays.middle[1] + ahead[2] * rays.middle[2]) / Length(ahead);
}

void cFsr::Draw(VkCommandBuffer commands, VkDescriptorSet textures, const std::vector<sView> &views, const sLook &look)
{
    const VkPipelineStageFlags2 COMPUTE = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, CLEAR = VK_PIPELINE_STAGE_2_CLEAR_BIT | VK_PIPELINE_STAGE_2_COPY_BIT;
    const VkAccessFlags2 WRITE = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, READ_ALL = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_UNIFORM_READ_BIT;
    const VkClearColorValue nothing = {};
    // For what the picture before did
    Wait(commands, COMPUTE, WRITE, CLEAR | COMPUTE, VK_ACCESS_2_TRANSFER_WRITE_BIT | WRITE | READ_ALL);
    for (size_t i = 0; i < views.size(); i++) {
        const sView &view = views[i];
        sKept &kept = m_kept[i];
        const bool begins = kept.isNew || view.camera < 0;
        if (kept.isNew) {
            std::vector<VkImageMemoryBarrier2> barriers;
            for (const sImage &image : kept.images) {
                VkImageMemoryBarrier2 barrier = {};
                barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
                barrier.dstStageMask = CLEAR | COMPUTE;
                barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT | WRITE | READ_ALL;
                barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
                barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.image = image.image;
                barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1 };
                barriers.push_back(barrier);
            }
            VkDependencyInfo order = {};
            order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
            order.imageMemoryBarrierCount = (uint32_t)barriers.size();
            order.pImageMemoryBarriers = barriers.data();
            vk.CmdPipelineBarrier2(commands, &order);
        }
        if (begins)
            for (const eImage image : { ACCUMULATION, ACCUMULATION_2, LUMA, LUMA_2, HISTORY, HISTORY_2, UPSCALED, UPSCALED_2 })
                Clear(commands, kept.images[image], nothing);
        if (begins) {
            VkClearColorValue info = {};
            info.float32[0] = -1.0f;
            info.float32[1] = 1e5f;             // the first brightness counts at once. With AMD's 1 it takes seconds
            Clear(commands, kept.images[INFO], info);
        }
        VkClearColorValue far = {};             // 1.0 as a number of 32 bits: the shader looks for the least of them
        far.uint32[0] = 0x3f800000;
        Clear(commands, kept.images[NEAREST_BEFORE], far);
        Clear(commands, kept.images[COUNTER], nothing);
        Clear(commands, kept.images[PYRAMID], nothing);

        const float wantedPlaces = view.places;
        kept.number = begins ? 0.0f : kept.number + 1.0f;
        kept.places = begins ? wantedPlaces : kept.places + std::min(std::max(wantedPlaces - kept.places, -1.0f), 1.0f);
        sFsrValues values = {};
        const int32_t size[2] = { kept.width, kept.height }, large[2] = { kept.largeWidth, kept.largeHeight };
        const float ahead = GetAhead(view.rays), turned = view.rays.nearness[1] < 0.0f ? -1.0f : 1.0f;
        for (int j = 0; j < 2; j++) {
            values.size[j] = values.sizeBefore[j] = values.mostSize[j] = size[j];
            values.largeSize[j] = values.largeSizeBefore[j] = values.mostLargeSize[j] = large[j];
            values.jitter[j] = view.jitter[j];
            values.jitterBefore[j] = begins ? view.jitter[j] : kept.jitter[j];
            values.movementScale[j] = 1.0f;
            values.part[j] = (float)size[j] / (float)large[j];
            kept.jitter[j] = view.jitter[j];
        }
        // The distance is toDistance[1] / (depth - toDistance[0]).
        values.toDistance[0] = -view.rays.nearness[1] / view.rays.nearness[0];
        values.toDistance[1] = turned * ahead / view.rays.nearness[0];
        values.toDistance[2] = values.tanHalfWidth = Length(view.rays.right) / ahead;
        values.toDistance[3] = Length(view.rays.down) / ahead;
        values.places = kept.places;
        values.seconds = 1.0f / 60.0f;          // only for getting used to the light. Always the same, so that two runs give the same pictures
        values.exposureChange = values.toMetres = values.velocity = values.reactiveness = values.shadingChange = 1.0f;
        values.number = kept.number;
        values.morePerPicture = 1.0f / 3.0f;
        values.leastAfterCover = -1.0f / 3.0f;
        const uint32_t groupsX = (uint32_t)(size[0] + 63) / 64, groupsY = (uint32_t)(size[1] + 63) / 64;
        uint32_t levels = 0;
        while (levels < 12 && (std::max(size[0], size[1]) >> (levels + 1)) > 0)
            levels++;
        const sSpdValues spd = { levels, groupsX * groupsY, { 0, 0 }, { (uint32_t)size[0], (uint32_t)size[1] } };
        vk.CmdUpdateBuffer(commands, m_values.buffer, i * VALUES_SIZE, sizeof(values), &values);
        vk.CmdUpdateBuffer(commands, m_values.buffer, i * VALUES_SIZE + SPD_PLACE, sizeof(spd), &spd);

        const sFsrPushed pushed = { look.movements, { view.from.offset.x, view.from.offset.y, size[0], size[1] }, { view.to.offset.x, view.to.offset.y }, view.camera,
                                    (uint32_t)look.light, (uint32_t)look.depth, (uint32_t)look.moved };
        const VkDescriptorSet sets[2] = { kept.sets[kept.odd], textures };
        vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, m_pipelineLayout, 0, 2, sets, 0, 0);
        vk.CmdPushConstants(commands, m_pipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pushed), &pushed);
        const auto Eighths = [](int pixels) { return (uint32_t)(pixels + 7) / 8; };
        const uint32_t groups[PASSES][2] = { { Eighths(size[0]), Eighths(size[1]) }, { groupsX, groupsY }, { groupsX, groupsY }, { Eighths(size[0] / 2), Eighths(size[1] / 2) },
                                             { Eighths(size[0]), Eighths(size[1]) }, { Eighths(size[0]), Eighths(size[1]) }, { Eighths(large[0]), Eighths(large[1]) } };
        for (size_t pass = 0; pass < PASSES; pass++) {
            Wait(commands, pass == 0 ? CLEAR | COMPUTE : COMPUTE, pass == 0 ? VK_ACCESS_2_TRANSFER_WRITE_BIT | WRITE : WRITE, COMPUTE, WRITE | READ_ALL);
            vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, m_pipelines[pass]);
            vk.CmdDispatch(commands, groups[pass][0], groups[pass][1], 1);
        }
        kept.odd = 1 - kept.odd;
        kept.isNew = 0;
    }
}
