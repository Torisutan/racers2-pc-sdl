// VulkanRenderer.cpp -- the renderer with Vulkan 1.1 ("/renderer vulkan"). Port only. So far it clears, shows and saves the game's picture,
// and draws nothing in it; the steps to the whole picture are in docs/ROADMAP.md.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
#include "ShaderRenderer.h"
#include "StateHash.h"
#include "Times.h"
#include "VulkanPicture.h"
#include "VulkanScreen.h"
#include <string.h>

struct cVulkanRenderer : cShaderRenderer {
    cVulkanRenderer() : m_window(m_device), m_picture(m_device) {}

    void Shutdown() override;
    int  DisplayBackSurface() override;

protected:
    int  OpenOutput() override;
    int  ResizeOutput() override;
    void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const override { GetWindowScreen(width, height, roomWidth, roomHeight); }
    void ClearPicture(unsigned int what, const float (&colour)[4]) override;
    unsigned char *ReadPicture(unsigned char *pixels, int &pitch) override;
    int  MostTextureSize(int sides) const override;
    sMatrix4 ToCard(const sMatrix4 &toClipSpace) const override;

    // Not yet.
    void MakeTexture(cCardTexture &) override {}
    void DeleteTexture(cCardTexture &) override {}
    void SendTexture(cCardTexture &, int, int, const unsigned char *) override {}
    void CopyTexture(cCardTexture &, int, const cCardTexture &, int) override {}
    void UseTexture(unsigned int, const cCardTexture *, int, int) override {}
    void DrawFlat(const sFlatVertex *, int, const sMatrix4 &) override {}
    void DrawModel(cRenderGroup &, const sModelDraw &, const unsigned short *, int) override {}
    void SendTerrainPoints(const sTerrainPoint *, int) override {}

private:
    cVulkanDevice  m_device;
    cVulkanScreen  m_window;
    cVulkanPicture m_picture;
};

int cVulkanRenderer::OpenOutput()
{
    if (!OpenPictureWindow(DRAWING_VULKAN) || !m_device.Start() ||
        !m_window.Start(g_screenSize->vSync && !CmdLine_HasArg("/fast") && !CmdLine_HasArg("/between")))      // not for tests, they need not take as long
        return 0;
    if (!m_picture.Start() || !ResizeOutput()) {
        SetStartError("Vulkan cannot draw a picture with %d x %d pixels.", g_screenSize->w, g_screenSize->h);
        return 0;
    }
    ResetStates();
    EraseBackSurface(7);
    return 1;
}

int cVulkanRenderer::ResizeOutput()
{
    FitWindowToPicture();
    if (g_screenSize->w == m_picture.m_width && g_screenSize->h == m_picture.m_height)
        return 1;
    return m_window.Finish() && m_device.WaitIdle() && m_picture.Resize(g_screenSize->w, g_screenSize->h);
}

void cVulkanRenderer::Shutdown()
{
    DeleteAllTextures();
    m_window.Stop();
    m_picture.Stop();
    m_device.Stop();
    cShaderRenderer::Shutdown();
}

void cVulkanRenderer::ClearPicture(unsigned int what, const float (&colour)[4])
{
    const VkCommandBuffer commands = m_window.Commands();
    if (commands != VK_NULL_HANDLE)
        m_picture.Clear(commands, what, colour);
}

int cVulkanRenderer::DisplayBackSurface()
{
    char name[32];
    if (StateHash_PictureDue(name))
        SavePicture(name);
    const VkCommandBuffer commands = m_window.Commands();
    if (commands == VK_NULL_HANDLE)
        return 1;
    m_picture.End(commands);
    cRect area(0, 0, 0, 0);         // stays empty while the window is minimised
    PlacePicture(area);
    m_window.Show(m_picture.m_colour, m_picture.m_width, m_picture.m_height, { area.x, area.y, area.w, area.h });
    if (gTimesActive) {             // otherwise its time would be lost in whichever call has to wait for it
        cTimed timed("Waiting for the graphics chip");
        m_device.WaitIdle();
    }
    return 1;
}

unsigned char *cVulkanRenderer::ReadPicture(unsigned char *pixels, int &pitch)
{
    const VkDevice device = m_device.m_device;
    const VkCommandBuffer commands = m_window.Commands();
    if (commands == VK_NULL_HANDLE)
        return 0;
    const size_t size = (size_t)m_picture.m_width * (size_t)m_picture.m_height * 4;
    VkBufferCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = size;
    info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkMemoryRequirements needs = {};
    unsigned char *result = 0;
    if (vk.CreateBuffer(device, &info, 0, &buffer) != VK_SUCCESS)
        return 0;
    vk.GetBufferMemoryRequirements(device, buffer, &needs);
    if (m_device.Allocate(needs, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, VK_MEMORY_PROPERTY_HOST_CACHED_BIT, memory) &&
        vk.BindBufferMemory(device, buffer, memory, 0) == VK_SUCCESS) {
        VkBufferImageCopy copy = {};
        copy.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        copy.imageExtent = { (uint32_t)m_picture.m_width, (uint32_t)m_picture.m_height, 1 };
        VkMemoryBarrier barrier = {};
        barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        m_picture.End(commands);
        vk.CmdCopyImageToBuffer(commands, m_picture.m_colour, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &copy);
        vk.CmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0, 0, 0, 0);
        void *from = 0;
        if (m_window.Finish() && vk.MapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &from) == VK_SUCCESS) {
            memcpy(pixels, from, size);
            vk.UnmapMemory(device, memory);
            pitch = m_picture.m_width * 4;
            result = pixels;
        }
    }
    vk.DestroyBuffer(device, buffer, 0);
    vk.FreeMemory(device, memory, 0);
    return result;
}

int cVulkanRenderer::MostTextureSize(int sides) const
{
    const VkPhysicalDeviceLimits &limits = m_device.m_properties.limits;
    return (int)(sides == 6 ? limits.maxImageDimensionCube : limits.maxImageDimension2D);
}

// In the clip space of Vulkan the top is -1.
sMatrix4 cVulkanRenderer::ToCard(const sMatrix4 &toClipSpace) const
{
    sMatrix4 matrix = ShiftPixels(toClipSpace);
    for (float (&row)[4] : matrix.m)
        row[1] = -row[1];
    return matrix;
}

cRenderer *GetVulkanRenderer()
{
    static cVulkanRenderer renderer;
    return &renderer;
}
