// VulkanTextures.cpp -- all textures in one table (VulkanTextures.h). Port only.
#include "VulkanTextures.h"
#include "Times.h"

cVulkanTextures::cVulkanTextures(cVulkanDevice &device, cVulkanSender &sender)
    : m_layout(VK_NULL_HANDLE), m_set(VK_NULL_HANDLE), m_device(device), m_sender(sender), m_memory(device, 32 << 20, 0), m_samplers(), m_pool(VK_NULL_HANDLE)
{
}

int cVulkanTextures::Start(int textures)
{
    m_textures.resize((size_t)textures);
    for (int place = PLACES - 1; place >= 0; place--)
        m_free.push_back(place);
    if (!MakeSet())
        return 0;
    static const unsigned char white[4] = { 255, 255, 255, 255 };
    for (const int cube : { 0, 1 }) {           // these two get the first places
        const int sides = cube ? 6 : 1;
        if (!MakeOne(1, 1, 1, sides, 0, m_white[cube]))
            return 0;
        for (int side = 0; side < sides; side++)
            m_sender.SendImage(m_white[cube].image, side, 0, 1, 1, white);
    }
    return 1;
}

int cVulkanTextures::MakeSet()
{
    static const VkSamplerAddressMode edges[3] = { VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_REPEAT,
                                                   VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT };
    const VkDevice device = m_device.m_device;
    for (int i = 0; i < NUM_SAMPLERS; i++) {
        VkSamplerCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        info.magFilter = info.minFilter = VK_FILTER_LINEAR;
        info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        info.addressModeU = edges[i % 3];
        info.addressModeV = edges[i / 3];
        info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        info.maxLod = VK_LOD_CLAMP_NONE;
        if (!m_device.Check(vk.CreateSampler(device, &info, 0, &m_samplers[i]), "vkCreateSampler"))
            return 0;
    }

    const VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;
    const VkDescriptorSetLayoutBinding bindings[3] = { { 0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, PLACES, stages, 0 },
                                                       { 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, PLACES, stages, 0 },
                                                       { 2, VK_DESCRIPTOR_TYPE_SAMPLER, NUM_SAMPLERS, stages, m_samplers } };
    // Places change while pictures are drawn that use others, and most of them are empty.
    const VkDescriptorBindingFlags changing =
        VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT | VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;
    const VkDescriptorBindingFlags flags[3] = { changing, changing, 0 };
    VkDescriptorSetLayoutBindingFlagsCreateInfo more = {};
    more.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
    more.bindingCount = 3;
    more.pBindingFlags = flags;
    VkDescriptorSetLayoutCreateInfo layout = {};
    layout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layout.pNext = &more;
    layout.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
    layout.bindingCount = 3;
    layout.pBindings = bindings;
    const VkDescriptorPoolSize sizes[2] = { { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, PLACES * 2 }, { VK_DESCRIPTOR_TYPE_SAMPLER, NUM_SAMPLERS } };
    VkDescriptorPoolCreateInfo pool = {};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
    pool.maxSets = 1;
    pool.poolSizeCount = 2;
    pool.pPoolSizes = sizes;
    if (!m_device.Check(vk.CreateDescriptorSetLayout(device, &layout, 0, &m_layout), "vkCreateDescriptorSetLayout") ||
        !m_device.Check(vk.CreateDescriptorPool(device, &pool, 0, &m_pool), "vkCreateDescriptorPool"))
        return 0;
    VkDescriptorSetAllocateInfo wanted = {};
    wanted.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    wanted.descriptorPool = m_pool;
    wanted.descriptorSetCount = 1;
    wanted.pSetLayouts = &m_layout;
    return m_device.Check(vk.AllocateDescriptorSets(device, &wanted, &m_set), "vkAllocateDescriptorSets");
}

void cVulkanTextures::Stop()
{
    if (m_device.m_device == VK_NULL_HANDLE)
        return;
    DeleteOld(UINT64_MAX);
    for (sTexture &texture : m_textures)
        DeleteOne(texture);
    for (sTexture &texture : m_white)
        DeleteOne(texture);
    m_textures.clear();
    m_free.clear();
    vk.DestroyDescriptorPool(m_device.m_device, m_pool, 0);
    vk.DestroyDescriptorSetLayout(m_device.m_device, m_layout, 0);
    for (VkSampler &sampler : m_samplers) {
        vk.DestroySampler(m_device.m_device, sampler, 0);
        sampler = VK_NULL_HANDLE;
    }
    m_pool = VK_NULL_HANDLE;
    m_layout = VK_NULL_HANDLE;
    m_set = VK_NULL_HANDLE;
    m_memory.Stop();
}

void cVulkanTextures::PutView(int place, VkImageView view, int cube, VkImageLayout layout)
{
    const VkDescriptorImageInfo image = { VK_NULL_HANDLE, view, layout };
    VkWriteDescriptorSet write = {};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = m_set;
    write.dstBinding = cube ? 1 : 0;
    write.dstArrayElement = (uint32_t)place;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    write.pImageInfo = &image;
    vk.UpdateDescriptorSets(m_device.m_device, 1, &write, 0, 0);
}

int cVulkanTextures::AddView(VkImageView view)
{
    if (m_free.empty())
        return -1;
    const int place = m_free.back();
    m_free.pop_back();
    PutView(place, view, 0, VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL);
    return place;
}

int cVulkanTextures::MakeOne(int width, int height, int levels, int sides, int blueFirst, sTexture &made)
{
    const VkDevice device = m_device.m_device;
    if (device == VK_NULL_HANDLE || m_free.empty())
        return 0;
    // The bytes are copied and read back as they are, only the shaders see linear light. The list spares the card to expect anything else.
    const VkFormat formats[2] = { blueFirst ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM, blueFirst ? VK_FORMAT_B8G8R8A8_SRGB : VK_FORMAT_R8G8B8A8_SRGB };
    VkImageFormatListCreateInfo list = {};
    list.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO;
    list.viewFormatCount = 2;
    list.pViewFormats = formats;
    VkImageCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.pNext = &list;
    info.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    if (sides == 6)
        info.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = formats[0];
    info.extent = { (uint32_t)width, (uint32_t)height, 1 };
    info.mipLevels = (uint32_t)levels;
    info.arrayLayers = (uint32_t)sides;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    sTexture texture;
    texture.sides = sides;
    if (vk.CreateImage(device, &info, 0, &texture.image) != VK_SUCCESS)
        return 0;
    VkMemoryRequirements needs;
    vk.GetImageMemoryRequirements(device, texture.image, &needs);
    VkImageViewCreateInfo look = {};
    look.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    look.image = texture.image;
    look.viewType = sides == 6 ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D;
    look.format = formats[1];
    look.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, info.mipLevels, 0, info.arrayLayers };
    if (!m_memory.Take(needs, texture.memory) ||
        vk.BindImageMemory(device, texture.image, m_memory.GetMemory(texture.memory), texture.memory.offset) != VK_SUCCESS ||
        vk.CreateImageView(device, &look, 0, &texture.view) != VK_SUCCESS) {
        texture.view = VK_NULL_HANDLE;
        DeleteOne(texture);
        return 0;
    }
    texture.place = m_free.back();
    m_free.pop_back();
    PutView(texture.place, texture.view, sides == 6, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    m_sender.NewImage(texture.image, levels, sides);
    made = texture;
    return 1;
}

void cVulkanTextures::DeleteOne(sTexture &texture)
{
    vk.DestroyImageView(m_device.m_device, texture.view, 0);
    vk.DestroyImage(m_device.m_device, texture.image, 0);
    m_memory.Free(texture.memory);
    if (texture.place >= 0)
        m_free.push_back(texture.place);
    texture = sTexture();
}

void cVulkanTextures::Make(int number, int width, int height, int levels, int sides, uint64_t picture, int blueFirst)
{
    Delete(number, picture);
    if (!m_textures.empty())
        MakeOne(width, height, levels, sides, blueFirst, m_textures[(size_t)number]);
}

void cVulkanTextures::Delete(int number, uint64_t picture)
{
    if (m_textures.empty() || m_textures[(size_t)number].image == VK_NULL_HANDLE)
        return;
    m_old.push_back({ picture, m_textures[(size_t)number] });
    m_textures[(size_t)number] = sTexture();
}

void cVulkanTextures::DeleteOld(uint64_t done)
{
    size_t left = 0;
    for (sOld &old : m_old) {
        if (old.picture > done)
            m_old[left++] = old;
        else
            DeleteOne(old.texture);
    }
    m_old.resize(left);
}

int cVulkanTextures::GetPlace(int number, int cube) const
{
    if (number >= 0 && (size_t)number < m_textures.size()) {
        const sTexture &texture = m_textures[(size_t)number];
        if (texture.place >= 0 && (texture.sides == 6) == (cube != 0))
            return texture.place;
    }
    return cube ? WHITE_CUBE : WHITE;
}

void cVulkanTextures::TellMemory() const
{
    Times_Memory("Textures", m_memory.GetUsed(), m_memory.GetTaken());
}
