// VulkanRenderer.cpp -- the renderer with Vulkan 1.1 ("/renderer vulkan"). Port only. So far it clears, shows and saves the game's picture,
// and draws nothing in it; the steps to the whole picture are in docs/ROADMAP.md.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
#include "ShaderRenderer.h"
#include "StateHash.h"
#include "Times.h"
#include "VulkanMemory.h"
#include "VulkanPicture.h"
#include "VulkanScreen.h"
#include <string.h>
#include <vector>

struct sVulkanTexture {
    VkImage     image;
    VkImageView view;
    sVulkanPart memory;

    sVulkanTexture() : image(VK_NULL_HANDLE), view(VK_NULL_HANDLE) {}
};

// What the game does not need any more, but a picture that is still being drawn may.
struct sVulkanOld {
    uint64_t       picture;
    sVulkanTexture texture;
    sVulkanPart    points;
};

struct cVulkanRenderer : cShaderRenderer {
    cVulkanRenderer()
        : m_window(m_device), m_picture(m_device), m_imageMemory(m_device, 32 << 20, 0),
          m_pointMemory(m_device, 8 << 20, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT),
          m_sender(m_device), m_stream(m_device), m_begun(0) {}

    void Shutdown() override;
    int  DisplayBackSurface() override;
    int  ReadTexture(int texture, int side, int level, unsigned char *pixels) override;

protected:
    int  OpenOutput() override;
    int  ResizeOutput() override;
    void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const override { GetWindowScreen(width, height, roomWidth, roomHeight); }
    void ClearPicture(unsigned int what, const float (&colour)[4]) override;
    unsigned char *ReadPicture(unsigned char *pixels, int &pitch) override;
    int  MostTextureSize(int sides) const override;
    sMatrix4 ToCard(const sMatrix4 &toClipSpace) const override;

    void MakeTexture(cCardTexture &texture) override;
    void DeleteTexture(cCardTexture &texture) override;
    void SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels) override;
    void CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level) override;
    void SendTerrainPoints(const sTerrainPoint *points, int count) override;

    // Not yet.
    void UseTexture(unsigned int, const cCardTexture *, int, int) override {}
    void DrawFlat(const sFlatVertex *, int, const sMatrix4 &) override {}
    void DrawModel(cRenderGroup &, const sModelDraw &, const unsigned short *, int) override {}

private:
    VkCommandBuffer Commands();         // for the picture that is being drawn. VK_NULL_HANDLE if the graphics card is lost
    int  Finish();                      // sends all and waits until it is done. 0 = failed
    void DeleteOld(uint64_t done);
    // Copies an image in TRANSFER_SRC_OPTIMAL to `pixels`. The picture must not be open for drawing.
    int  ReadImage(VkImage image, int side, int level, int width, int height, unsigned char *pixels);

    cVulkanDevice  m_device;
    cVulkanScreen  m_window;
    cVulkanPicture m_picture;
    cVulkanMemory  m_imageMemory, m_pointMemory;
    cVulkanSender  m_sender;
    cVulkanStream  m_stream;
    uint64_t       m_begun;             // the number of the picture that Commands was last called for
    std::vector<sVulkanOld> m_old;
    sVulkanTexture m_images[MAX_TEXTURES];
    sVulkanPart    m_terrainPoints;
};

int cVulkanRenderer::OpenOutput()
{
    if (!OpenPictureWindow(DRAWING_VULKAN) || !m_device.Start() ||
        !m_window.Start(g_screenSize->vSync && !CmdLine_HasArg("/fast") && !CmdLine_HasArg("/between")))      // not for tests, they need not take as long
        return 0;
    if (!m_sender.Start()) {
        SetStartError("The graphics card has no memory left for Vulkan.");
        return 0;
    }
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
    return Finish() && m_device.WaitIdle() && m_picture.Resize(g_screenSize->w, g_screenSize->h);
}

void cVulkanRenderer::Shutdown()
{
    DeleteAllTextures();
    m_window.Stop();                    // waits until the graphics card is done
    m_picture.Stop();
    m_sender.Stop();
    m_stream.Stop();
    m_begun = 0;
    DeleteOld(UINT64_MAX);
    m_pointMemory.Free(m_terrainPoints);
    m_imageMemory.Stop();
    m_pointMemory.Stop();
    m_device.Stop();
    cShaderRenderer::Shutdown();
}

VkCommandBuffer cVulkanRenderer::Commands()
{
    const VkCommandBuffer commands = m_window.Commands();
    if (commands != VK_NULL_HANDLE && m_begun != m_window.Number()) {
        m_begun = m_window.Number();
        m_stream.Begin(m_window.Turn());
        DeleteOld(m_window.Done());
    }
    return commands;
}

int cVulkanRenderer::Finish()
{
    m_sender.Send();
    return Commands() != VK_NULL_HANDLE && m_window.Finish();
}

void cVulkanRenderer::DeleteOld(uint64_t done)
{
    size_t left = 0;
    for (sVulkanOld &old : m_old) {
        if (old.picture > done) {
            m_old[left++] = old;
            continue;
        }
        vk.DestroyImageView(m_device.m_device, old.texture.view, 0);
        vk.DestroyImage(m_device.m_device, old.texture.image, 0);
        m_imageMemory.Free(old.texture.memory);
        m_pointMemory.Free(old.points);
    }
    m_old.resize(left);
}

void cVulkanRenderer::ClearPicture(unsigned int what, const float (&colour)[4])
{
    const VkCommandBuffer commands = Commands();
    if (commands != VK_NULL_HANDLE)
        m_picture.Clear(commands, what, colour);
}

int cVulkanRenderer::DisplayBackSurface()
{
    char name[32];
    if (StateHash_PictureDue(name))
        SavePicture(name);
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return 1;
    m_picture.End(commands);
    cRect area(0, 0, 0, 0);         // stays empty while the window is minimised
    PlacePicture(area);
    m_sender.Send();
    m_window.Show(m_picture.m_colour, m_picture.m_width, m_picture.m_height, { area.x, area.y, area.w, area.h });
    if (gTimesActive) {             // otherwise its time would be lost in whichever call has to wait for it
        cTimed timed("Waiting for the graphics chip");
        m_device.WaitIdle();
    }
    return 1;
}

int cVulkanRenderer::ReadImage(VkImage image, int side, int level, int width, int height, unsigned char *pixels)
{
    const VkCommandBuffer commands = Commands();
    const size_t size = (size_t)width * (size_t)height * 4;
    sVulkanMapped buffer;
    if (commands == VK_NULL_HANDLE || !buffer.Make(m_device, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_CACHED_BIT))
        return 0;
    VkBufferImageCopy copy = {};
    copy.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)level, (uint32_t)side, 1 };
    copy.imageExtent = { (uint32_t)width, (uint32_t)height, 1 };
    VkMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vk.CmdCopyImageToBuffer(commands, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer.buffer, 1, &copy);
    vk.CmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0, 0, 0, 0);
    const int good = Finish();
    if (good)
        memcpy(pixels, buffer.data, size);
    buffer.Delete(m_device);
    return good;
}

unsigned char *cVulkanRenderer::ReadPicture(unsigned char *pixels, int &pitch)
{
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return 0;
    m_picture.End(commands);
    pitch = m_picture.m_width * 4;
    return ReadImage(m_picture.m_colour, 0, 0, m_picture.m_width, m_picture.m_height, pixels) ? pixels : 0;
}

// ---- textures

// Where there is no memory left, the texture stays without an image and is shown white.
void cVulkanRenderer::MakeTexture(cCardTexture &texture)
{
    const VkDevice device = m_device.m_device;
    sVulkanTexture made;
    VkImageCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.flags = texture.m_sides == 6 ? (VkImageCreateFlags)VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = VK_FORMAT_R8G8B8A8_UNORM;
    info.extent = { (uint32_t)texture.m_width, (uint32_t)texture.m_height, 1 };
    info.mipLevels = texture.m_mipLevels;
    info.arrayLayers = (uint32_t)texture.m_sides;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (m_device.m_device == VK_NULL_HANDLE || vk.CreateImage(device, &info, 0, &made.image) != VK_SUCCESS)
        return;
    VkMemoryRequirements needs;
    vk.GetImageMemoryRequirements(device, made.image, &needs);
    VkImageViewCreateInfo look = {};
    look.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    look.image = made.image;
    look.viewType = texture.m_sides == 6 ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D;
    look.format = info.format;
    look.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, info.mipLevels, 0, info.arrayLayers };
    if (!m_imageMemory.Take(needs, made.memory) ||
        vk.BindImageMemory(device, made.image, m_imageMemory.GetMemory(made.memory), made.memory.offset) != VK_SUCCESS ||
        vk.CreateImageView(device, &look, 0, &made.view) != VK_SUCCESS) {
        vk.DestroyImage(device, made.image, 0);
        m_imageMemory.Free(made.memory);
        return;
    }
    m_sender.NewImage(made.image, texture.m_mipLevels, texture.m_sides);
    m_images[texture.m_number] = made;
}

void cVulkanRenderer::DeleteTexture(cCardTexture &texture)
{
    sVulkanOld old = {};
    old.picture = m_window.Number();
    old.texture = m_images[texture.m_number];
    m_images[texture.m_number] = sVulkanTexture();
    if (old.texture.image != VK_NULL_HANDLE)
        m_old.push_back(old);
}

void cVulkanRenderer::SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels)
{
    const VkImage image = m_images[texture.m_number].image;
    if (image != VK_NULL_HANDLE)
        m_sender.SendImage(image, side, level, texture.m_width >> level, texture.m_height >> level, pixels);
}

void cVulkanRenderer::CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level)
{
    const VkImage from = m_images[source.m_number].image, to = m_images[texture.m_number].image;
    if (from == VK_NULL_HANDLE || to == VK_NULL_HANDLE)
        return;
    for (int i = 0; i < texture.m_mipLevels && level + i < source.m_mipLevels; i++)
        m_sender.CopyImage({ from, 0, level + i, source.m_width >> (level + i), source.m_height >> (level + i) },
                           { to, side, i, texture.m_width >> i, texture.m_height >> i });
}

int cVulkanRenderer::ReadTexture(int texture, int side, int level, unsigned char *pixels)
{
    const cCardTexture &source = m_textures[texture];
    const VkImage image = m_images[texture].image;
    if (image == VK_NULL_HANDLE || side >= source.m_sides || level >= source.m_mipLevels)
        return 0;
    m_sender.Send();
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return 0;
    m_picture.End(commands);
    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)level, 1, (uint32_t)side, 1 };
    vk.CmdPipelineBarrier(commands, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, 0, 0, 0, 1, &barrier);
    const int good = ReadImage(image, side, level, source.m_width >> level, source.m_height >> level, pixels);
    const VkCommandBuffer after = Commands();
    if (after == VK_NULL_HANDLE)
        return 0;
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    vk.CmdPipelineBarrier(after, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, 0, 0, 0, 1, &barrier);
    return good;
}

// ---- terrain

void cVulkanRenderer::SendTerrainPoints(const sTerrainPoint *points, int count)
{
    if (m_terrainPoints.block >= 0) {
        sVulkanOld old = {};
        old.picture = m_window.Number();
        old.points = m_terrainPoints;
        m_old.push_back(old);
        m_terrainPoints = sVulkanPart();
    }
    const VkDeviceSize size = (VkDeviceSize)count * sizeof(sTerrainPoint);
    if (size > 0 && m_pointMemory.TakeForBuffer(size, m_terrainPoints))
        m_sender.SendBuffer(m_pointMemory.GetBuffer(m_terrainPoints), m_terrainPoints.offset, points, size);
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
