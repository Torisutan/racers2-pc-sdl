// VulkanPicture.cpp -- the picture the game draws into (VulkanPicture.h). Port only.
#include "VulkanPicture.h"
#include <initializer_list>

cVulkanPicture::cVulkanPicture(cVulkanDevice &device)
    : m_colour(VK_NULL_HANDLE), m_width(0), m_height(0), m_device(device), m_depthFormat(VK_FORMAT_UNDEFINED), m_depth(VK_NULL_HANDLE),
      m_colourMemory(VK_NULL_HANDLE), m_depthMemory(VK_NULL_HANDLE), m_colourView(VK_NULL_HANDLE), m_depthView(VK_NULL_HANDLE), m_passes(),
      m_frame(VK_NULL_HANDLE), m_clearValues(), m_toClear(0), m_drawing(0), m_new(1)
{
}

int cVulkanPicture::Start()
{
    // Every graphics card has at least one of them.
    for (const VkFormat format : { VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT }) {
        VkFormatProperties properties;
        vk.GetPhysicalDeviceFormatProperties(m_device.m_card, format, &properties);
        if (m_depthFormat == VK_FORMAT_UNDEFINED && (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
            m_depthFormat = format;
    }
    for (unsigned int cleared = 0; cleared <= ALL; cleared++)
        if (!MakePass(cleared))
            return 0;
    return 1;
}

int cVulkanPicture::MakePass(unsigned int cleared)
{
    const auto Load = [cleared](unsigned int what) { return cleared & what ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD; };
    VkAttachmentDescription parts[2] = {};
    parts[0].format = VK_FORMAT_R8G8B8A8_UNORM;
    parts[0].samples = VK_SAMPLE_COUNT_1_BIT;
    parts[0].loadOp = Load(1);
    parts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    parts[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    parts[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    parts[0].initialLayout = cleared & 1 ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    parts[0].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    parts[1].format = m_depthFormat;
    parts[1].samples = VK_SAMPLE_COUNT_1_BIT;
    parts[1].loadOp = Load(2);
    parts[1].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    parts[1].stencilLoadOp = Load(4);
    parts[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
    parts[1].initialLayout = (cleared & 6) == 6 ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    parts[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    const VkAttachmentReference colour = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    const VkAttachmentReference depth = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkSubpassDescription drawing = {};
    drawing.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    drawing.colorAttachmentCount = 1;
    drawing.pColorAttachments = &colour;
    drawing.pDepthStencilAttachment = &depth;

    const VkPipelineStageFlags depthStages = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    VkSubpassDependency order[2] = {};
    order[0].srcSubpass = VK_SUBPASS_EXTERNAL;      // after the pass before and after the picture was copied
    order[0].dstSubpass = 0;
    order[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT | depthStages;
    order[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    order[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | depthStages;
    order[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                             VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    order[1].srcSubpass = 0;                        // before it is copied
    order[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    order[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    order[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    order[1].dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    order[1].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    VkRenderPassCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    info.attachmentCount = 2;
    info.pAttachments = parts;
    info.subpassCount = 1;
    info.pSubpasses = &drawing;
    info.dependencyCount = 2;
    info.pDependencies = order;
    return m_device.Check(vk.CreateRenderPass(m_device.m_device, &info, 0, &m_passes[cleared]), "vkCreateRenderPass");
}

void cVulkanPicture::Stop()
{
    if (m_device.m_device == VK_NULL_HANDLE)
        return;
    DeleteImages();
    for (VkRenderPass &pass : m_passes) {
        vk.DestroyRenderPass(m_device.m_device, pass, 0);
        pass = VK_NULL_HANDLE;
    }
    m_depthFormat = VK_FORMAT_UNDEFINED;
}

void cVulkanPicture::DeleteImages()
{
    const VkDevice device = m_device.m_device;
    vk.DestroyFramebuffer(device, m_frame, 0);
    vk.DestroyImageView(device, m_colourView, 0);
    vk.DestroyImageView(device, m_depthView, 0);
    vk.DestroyImage(device, m_colour, 0);
    vk.DestroyImage(device, m_depth, 0);
    vk.FreeMemory(device, m_colourMemory, 0);
    vk.FreeMemory(device, m_depthMemory, 0);
    m_frame = VK_NULL_HANDLE;
    m_colourView = m_depthView = VK_NULL_HANDLE;
    m_colour = m_depth = VK_NULL_HANDLE;
    m_colourMemory = m_depthMemory = VK_NULL_HANDLE;
    m_width = m_height = 0;
}

int cVulkanPicture::MakeImage(VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags parts, VkImage &image, VkDeviceMemory &memory, VkImageView &view)
{
    const VkDevice device = m_device.m_device;
    VkImageCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = { (uint32_t)m_width, (uint32_t)m_height, 1 };
    info.mipLevels = 1;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vk.CreateImage(device, &info, 0, &image) != VK_SUCCESS)
        return 0;
    VkMemoryRequirements needs;
    vk.GetImageMemoryRequirements(device, image, &needs);
    if (!m_device.Allocate(needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, memory) || vk.BindImageMemory(device, image, memory, 0) != VK_SUCCESS)
        return 0;
    VkImageViewCreateInfo look = {};
    look.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    look.image = image;
    look.viewType = VK_IMAGE_VIEW_TYPE_2D;
    look.format = format;
    look.subresourceRange = { parts, 0, 1, 0, 1 };
    return vk.CreateImageView(device, &look, 0, &view) == VK_SUCCESS;
}

int cVulkanPicture::Resize(int width, int height)
{
    DeleteImages();
    const VkPhysicalDeviceLimits &limits = m_device.m_properties.limits;
    const auto Fits = [](int size, uint32_t image, uint32_t frame) { return size > 0 && (uint32_t)size <= image && (uint32_t)size <= frame; };
    if (!Fits(width, limits.maxImageDimension2D, limits.maxFramebufferWidth) || !Fits(height, limits.maxImageDimension2D, limits.maxFramebufferHeight))
        return 0;
    m_width = width;
    m_height = height;
    m_toClear = 0;
    m_drawing = 0;
    m_new = 1;
    int good = MakeImage(VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT, m_colour,
                         m_colourMemory, m_colourView) &&
               MakeImage(m_depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, m_depth, m_depthMemory,
                         m_depthView);
    if (good) {
        const VkImageView views[2] = { m_colourView, m_depthView };
        VkFramebufferCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        info.renderPass = m_passes[0];
        info.attachmentCount = 2;
        info.pAttachments = views;
        info.width = (uint32_t)width;
        info.height = (uint32_t)height;
        info.layers = 1;
        good = vk.CreateFramebuffer(m_device.m_device, &info, 0, &m_frame) == VK_SUCCESS;
    }
    if (!good)
        DeleteImages();
    return good;
}

void cVulkanPicture::Clear(VkCommandBuffer commands, unsigned int what, const float (&colour)[4])
{
    VkClearValue values[2] = {};
    for (int i = 0; i < 4; i++)
        values[0].color.float32[i] = colour[i];
    values[1].depthStencil = { 1.0f, 0 };
    if (what & 1)
        m_clearValues[0] = values[0];
    if (what & 6)
        m_clearValues[1] = values[1];
    if (!m_drawing) {
        m_toClear |= what;
        return;
    }
    VkClearAttachment parts[2] = {};
    uint32_t count = 0;
    if (what & 1)
        parts[count++] = { VK_IMAGE_ASPECT_COLOR_BIT, 0, values[0] };
    VkImageAspectFlags depth = 0;
    if (what & 2)
        depth |= VK_IMAGE_ASPECT_DEPTH_BIT;
    if (what & 4)
        depth |= VK_IMAGE_ASPECT_STENCIL_BIT;
    if (depth)
        parts[count++] = { depth, 0, values[1] };
    const VkClearRect whole = { { { 0, 0 }, { (uint32_t)m_width, (uint32_t)m_height } }, 0, 1 };
    if (count > 0)
        vk.CmdClearAttachments(commands, count, parts, 1, &whole);
}

void cVulkanPicture::Begin(VkCommandBuffer commands)
{
    if (m_drawing || m_frame == VK_NULL_HANDLE)
        return;
    if (m_new) {                    // nothing in them that could be kept
        m_toClear = ALL;
        m_clearValues[1].depthStencil = { 1.0f, 0 };
        m_new = 0;
    }
    VkRenderPassBeginInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    info.renderPass = m_passes[m_toClear];
    info.framebuffer = m_frame;
    info.renderArea = { { 0, 0 }, { (uint32_t)m_width, (uint32_t)m_height } };
    info.clearValueCount = 2;
    info.pClearValues = m_clearValues;
    vk.CmdBeginRenderPass(commands, &info, VK_SUBPASS_CONTENTS_INLINE);
    m_toClear = 0;
    m_drawing = 1;
}

void cVulkanPicture::End(VkCommandBuffer commands)
{
    if (m_toClear || m_new)         // only cleared
        Begin(commands);
    if (m_drawing)
        vk.CmdEndRenderPass(commands);
    m_drawing = 0;
}
