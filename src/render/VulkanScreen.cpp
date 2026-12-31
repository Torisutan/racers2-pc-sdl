// VulkanScreen.cpp -- sends commands to the graphics card and shows pictures in the window (VulkanScreen.h). Port only.
#include "VulkanScreen.h"
#include "Log.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"

// How long to wait for a picture of the window. Some systems give none while the window is hidden, and the game must go on.
static const uint64_t PATIENCE = 100000000;     // a tenth of a second, in nanoseconds

cVulkanScreen::cVulkanScreen(cVulkanDevice &device)
    : m_device(device), m_pictures(), m_current(0), m_drawing(0), m_number(1), m_done(0), m_vSync(0), m_canHdr(0), m_swapchain(VK_NULL_HANDLE), m_width(0), m_height(0), m_windowWidth(0),
      m_windowHeight(0), m_outdated(0), m_colours(COLOURS_PLAIN), m_peak(0.0f)
{
}

int cVulkanScreen::Start(int vSync)
{
    m_vSync = vSync;
    m_current = m_drawing = 0;
    m_number = 1;
    m_done = 0;
    const VkDevice device = m_device.m_device;
    for (sPicture &picture : m_pictures) {
        VkSemaphoreCreateInfo semaphore = {};
        semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        const int good = m_device.MakeCommands(picture.pool, picture.commands, picture.done) &&
                         m_device.Check(vk.CreateSemaphore(device, &semaphore, 0, &picture.available), "vkCreateSemaphore");
        if (!good) {
            SetStartError("The graphics card has no memory left for Vulkan.");
            return 0;
        }
    }
    Resize();
    if (m_device.IsLost()) {
        SetStartError("Vulkan cannot show pictures in the window.");
        return 0;
    }
    return 1;
}

void cVulkanScreen::Stop()
{
    if (m_device.m_device == VK_NULL_HANDLE)
        return;
    vk.DeviceWaitIdle(m_device.m_device);
    DeleteWindowPictures();
    for (sPicture &picture : m_pictures) {
        vk.DestroySemaphore(m_device.m_device, picture.available, 0);
        vk.DestroyFence(m_device.m_device, picture.done, 0);
        vk.DestroyCommandPool(m_device.m_device, picture.pool, 0);
        picture = sPicture();
    }
}

void cVulkanScreen::DeleteWindowPictures()
{
    for (VkSemaphore semaphore : m_drawn)
        vk.DestroySemaphore(m_device.m_device, semaphore, 0);
    m_drawn.clear();
    m_windowPictures.clear();
    if (m_swapchain != VK_NULL_HANDLE)      // Vulkan allows none, but programs that work inside the game may not expect it
        vk.DestroySwapchainKHR(m_device.m_device, m_swapchain, 0);
    m_swapchain = VK_NULL_HANDLE;
    m_width = m_height = 0;
}

// Colours are shown as they are, as with DirectX 8 and OpenGL: no format that calculates with them (SRGB).
static VkSurfaceFormatKHR ChooseFormat(const std::vector<VkSurfaceFormatKHR> &formats, bool hdr, cVulkanScreen::eColours &colours)
{
    for (const VkSurfaceFormatKHR &format : formats)
        if (hdr && format.colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT &&
            (format.format == VK_FORMAT_A2B10G10R10_UNORM_PACK32 || format.format == VK_FORMAT_A2R10G10B10_UNORM_PACK32)) {
            colours = cVulkanScreen::COLOURS_HDR10;
            return format;
        }
    colours = cVulkanScreen::COLOURS_PLAIN;
    for (const VkSurfaceFormatKHR &format : formats)
        if ((format.format == VK_FORMAT_B8G8R8A8_UNORM || format.format == VK_FORMAT_R8G8B8A8_UNORM || format.format == VK_FORMAT_A8B8G8R8_UNORM_PACK32) &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            return format;
    return formats[0];
}

static VkPresentModeKHR ChooseMode(const std::vector<VkPresentModeKHR> &modes, int vSync)
{
    if (!vSync) {
        for (const VkPresentModeKHR wanted : { VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR })
            for (const VkPresentModeKHR mode : modes)
                if (mode == wanted)
                    return mode;
    }
    return VK_PRESENT_MODE_FIFO_KHR;        // always there
}

int cVulkanScreen::Resize()
{
    const VkPhysicalDevice card = m_device.m_card;
    const VkDevice device = m_device.m_device;
    PlatformWindowSize(m_windowWidth, m_windowHeight);
    m_outdated = 1;                         // until all is done

    VkSurfaceCapabilitiesKHR limits;
    if (!m_device.Check(vk.GetPhysicalDeviceSurfaceCapabilitiesKHR(card, m_device.m_surface, &limits), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR"))
        return 0;
    VkExtent2D size = limits.currentExtent;
    if (size.width == UINT32_MAX) {         // the window gets the size of the pictures (Wayland)
        size.width = (uint32_t)(m_windowWidth > 0 ? m_windowWidth : 0);
        size.height = (uint32_t)(m_windowHeight > 0 ? m_windowHeight : 0);
        if (size.width > limits.maxImageExtent.width)
            size.width = limits.maxImageExtent.width;
        if (size.height > limits.maxImageExtent.height)
            size.height = limits.maxImageExtent.height;
    }
    if (size.width == 0 || size.height == 0)        // minimised
        return 0;

    uint32_t numFormats = 0, numModes = 0;
    if (!m_device.Check(vk.GetPhysicalDeviceSurfaceFormatsKHR(card, m_device.m_surface, &numFormats, 0), "vkGetPhysicalDeviceSurfaceFormatsKHR") ||
        !m_device.Check(vk.GetPhysicalDeviceSurfacePresentModesKHR(card, m_device.m_surface, &numModes, 0), "vkGetPhysicalDeviceSurfacePresentModesKHR"))
        return 0;
    std::vector<VkSurfaceFormatKHR> formats(numFormats);
    std::vector<VkPresentModeKHR> modes(numModes);
    if (!m_device.Check(numFormats ? VK_SUCCESS : VK_ERROR_FORMAT_NOT_SUPPORTED, "choosing the colours of the window") ||
        !m_device.Check(vk.GetPhysicalDeviceSurfaceFormatsKHR(card, m_device.m_surface, &numFormats, formats.data()), "vkGetPhysicalDeviceSurfaceFormatsKHR") ||
        !m_device.Check(vk.GetPhysicalDeviceSurfacePresentModesKHR(card, m_device.m_surface, &numModes, modes.data()), "vkGetPhysicalDeviceSurfacePresentModesKHR") ||
        !m_device.Check(limits.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT ? VK_SUCCESS : VK_ERROR_FEATURE_NOT_PRESENT, "copying to the window"))
        return 0;

    eColours colours;
    ChooseFormat(formats, true, colours);
    m_canHdr = colours == COLOURS_HDR10;
    const VkSurfaceFormatKHR format = ChooseFormat(formats, m_device.m_wantsHdr != 0, m_colours);
    VkSwapchainCreateInfoKHR info = {};
    info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    info.surface = m_device.m_surface;
    info.minImageCount = limits.minImageCount + 1;          // one more, so that there is always one to draw
    if (limits.maxImageCount != 0 && info.minImageCount > limits.maxImageCount)
        info.minImageCount = limits.maxImageCount;
    info.imageFormat = format.format;
    info.imageColorSpace = format.colorSpace;
    info.imageExtent = size;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = limits.currentTransform;
    info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if (!(limits.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR))      // then the first there is
        info.compositeAlpha = (VkCompositeAlphaFlagBitsKHR)(limits.supportedCompositeAlpha & (~limits.supportedCompositeAlpha + 1));
    info.presentMode = ChooseMode(modes, m_vSync);
    info.clipped = VK_TRUE;
    info.oldSwapchain = m_swapchain;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    const VkResult made = vk.CreateSwapchainKHR(device, &info, 0, &swapchain);
    vk.DeviceWaitIdle(device);              // the old ones may still be in use
    DeleteWindowPictures();
    if (made == VK_ERROR_OUT_OF_DATE_KHR)   // the window has changed since the first lines of this function
        return 0;
    if (!m_device.Check(made, "vkCreateSwapchainKHR"))
        return 0;
    m_swapchain = swapchain;
    m_width = (int)size.width;
    m_height = (int)size.height;

    uint32_t count = 0;
    if (!m_device.Check(vk.GetSwapchainImagesKHR(device, m_swapchain, &count, 0), "vkGetSwapchainImagesKHR"))
        return 0;
    m_windowPictures.resize(count);
    if (!m_device.Check(vk.GetSwapchainImagesKHR(device, m_swapchain, &count, m_windowPictures.data()), "vkGetSwapchainImagesKHR"))
        return 0;
    for (uint32_t i = 0; i < count; i++) {
        VkSemaphoreCreateInfo semaphore = {};
        semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        VkSemaphore drawn = VK_NULL_HANDLE;
        if (!m_device.Check(vk.CreateSemaphore(device, &semaphore, 0, &drawn), "vkCreateSemaphore"))
            return 0;
        m_drawn.push_back(drawn);
    }
    m_outdated = 0;
    m_peak = 0.0f;                          // the new ones have to be told
    Log("Vulkan shows %d x %d pixels in the window, with %u pictures, format %d, mode %d", m_width, m_height, count, (int)format.format, (int)info.presentMode);
    if (m_colours != COLOURS_PLAIN)
        Log("They are for HDR");
    return 1;
}

void cVulkanScreen::TellBrightness(float peak)
{
    if (m_colours != COLOURS_HDR10 || vk.SetHdrMetadataEXT == 0 || m_swapchain == VK_NULL_HANDLE || peak == m_peak)
        return;
    m_peak = peak;
    VkHdrMetadataEXT data = {};
    data.sType = VK_STRUCTURE_TYPE_HDR_METADATA_EXT;
    data.displayPrimaryRed = { 0.64f, 0.33f };          // no other colours than those of an ordinary screen
    data.displayPrimaryGreen = { 0.30f, 0.60f };
    data.displayPrimaryBlue = { 0.15f, 0.06f };
    data.whitePoint = { 0.3127f, 0.3290f };
    data.maxLuminance = data.maxContentLightLevel = peak;
    vk.SetHdrMetadataEXT(m_device.m_device, 1, &m_swapchain, &data);
}

VkCommandBuffer cVulkanScreen::Commands()
{
    if (m_device.IsLost())
        return VK_NULL_HANDLE;
    sPicture &picture = m_pictures[m_current];
    if (m_drawing)
        return picture.commands;
    if (!m_device.BeginCommands(picture.pool, picture.commands, picture.done))
        return VK_NULL_HANDLE;
    m_done = picture.number;            // the pictures are done in their order
    m_drawing = 1;
    return picture.commands;
}

int cVulkanScreen::NextWindowPicture(uint32_t &number)
{
    int width, height;
    PlatformWindowSize(width, height);
    if (width != m_windowWidth || height != m_windowHeight)     // not every system says so itself
        m_outdated = 1;
    for (int i = 0; i < 2; i++) {
        if (m_outdated && !Resize())
            return 0;
        const VkResult result = vk.AcquireNextImageKHR(m_device.m_device, m_swapchain, PATIENCE, m_pictures[m_current].available, VK_NULL_HANDLE, &number);
        if (result == VK_SUCCESS)
            return 1;
        m_outdated = result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR;
        if (result == VK_SUBOPTIMAL_KHR)    // it is ours and can be shown; new ones after it
            return 1;
        if (!m_outdated) {                  // no time left, or an error
            m_device.Check(result, "vkAcquireNextImageKHR");
            return 0;
        }
    }
    return 0;
}

int cVulkanScreen::Send(const VkSubmitInfo &submit)
{
    sPicture &picture = m_pictures[m_current];
    if (!m_device.Submit(submit, picture.done))
        return 0;
    picture.number = m_number++;
    m_drawing = 0;
    m_current = (m_current + 1) % PICTURES;
    return 1;
}

int cVulkanScreen::Finish()
{
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return 0;
    const VkFence done = m_pictures[m_current].done;
    VkSubmitInfo submit = {};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commands;
    if (!Send(submit) || !m_device.Check(vk.WaitForFences(m_device.m_device, 1, &done, VK_TRUE, UINT64_MAX), "vkWaitForFences"))
        return 0;
    m_done = m_number - 1;
    return 1;
}

void cVulkanScreen::Show(VkImage picture, int width, int height, const sPlace &place)
{
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return;
    const VkSemaphore available = m_pictures[m_current].available;
    uint32_t number = 0;
    const int shown = place.width > 0 && place.height > 0 && NextWindowPicture(number);
    if (m_device.IsLost())
        return;
    if (shown) {
        const VkImage image = m_windowPictures[number];
        const VkImageSubresourceRange whole = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
        const VkClearColorValue black = { { 0.0f, 0.0f, 0.0f, 1.0f } };
        // The window may have another size by now than when `place` was calculated.
        const int right = place.x + place.width < m_width ? place.x + place.width : m_width;
        const int bottom = place.y + place.height < m_height ? place.y + place.height : m_height;
        const bool same = right - place.x == width && bottom - place.y == height;
        VkImageMemoryBarrier barrier = {};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = image;
        barrier.subresourceRange = whole;
        const auto Wait = [commands, &barrier](VkPipelineStageFlags before) {
            vk.CmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, before, 0, 0, 0, 0, 0, 1, &barrier);
        };
        Wait(VK_PIPELINE_STAGE_TRANSFER_BIT);
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        if (place.x > 0 || place.y > 0 || right < m_width || bottom < m_height) {
            vk.CmdClearColorImage(commands, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &whole);
            Wait(VK_PIPELINE_STAGE_TRANSFER_BIT);
        }
        if (place.x < right && place.y < bottom) {
            VkImageBlit copy = {};
            copy.srcSubresource = copy.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
            copy.srcOffsets[1] = { width, height, 1 };
            copy.dstOffsets[0] = { place.x, place.y, 0 };
            copy.dstOffsets[1] = { right, bottom, 1 };
            vk.CmdBlitImage(commands, picture, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy,
                            same ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);
        }
        barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        barrier.dstAccessMask = 0;
        Wait(VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
    }

    const VkPipelineStageFlags stage = VK_PIPELINE_STAGE_TRANSFER_BIT;      // nothing before it needs the picture of the window
    VkSubmitInfo submit = {};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commands;
    if (shown) {
        submit.waitSemaphoreCount = submit.signalSemaphoreCount = 1;
        submit.pWaitSemaphores = &available;
        submit.pWaitDstStageMask = &stage;
        submit.pSignalSemaphores = &m_drawn[number];
    }
    if (!Send(submit) || !shown)
        return;

    VkPresentInfoKHR present = {};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &m_drawn[number];
    present.swapchainCount = 1;
    present.pSwapchains = &m_swapchain;
    present.pImageIndices = &number;
    const VkResult result = vk.QueuePresentKHR(m_device.m_queue, &present);
    if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR)
        m_outdated = 1;
    else
        m_device.Check(result, "vkQueuePresentKHR");
}
