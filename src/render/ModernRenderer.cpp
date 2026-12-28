// ModernRenderer.cpp -- the renderer with modern light and materials ("/renderer modern"), docs/renderers/RASTER.md. Port only.
// It draws each picture from its scene, when that is complete. So far it only shows the colour of the background.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "DebugHandling.h"
#include "PlatformTime.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
#include "ShaderRenderer.h"
#include "StateHash.h"
#include "Times.h"
#include "VulkanGraph.h"
#include "VulkanMemory.h"
#include "VulkanScreen.h"
#include <stdio.h>
#include <string.h>

struct cModernRenderer : cShaderRenderer {
    cModernRenderer()
        : m_window(m_device), m_graph(m_device), m_light(-1), m_depth(-1), m_shown(-1), m_width(0), m_height(0), m_clearColour(), m_drawn(0),
          m_restarts(0), m_goodPictures(0), m_restartTime(0)
    {
    }

    void Shutdown() override;
    int  DisplayBackSurface() override;

protected:
    int  OpenOutput() override;
    int  CanLoseTextures() const override { return 1; }
    int  ResizeOutput() override;
    void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const override { GetWindowScreen(width, height, roomWidth, roomHeight); }
    void ClearPicture(unsigned int what, const float (&colour)[4]) override;
    unsigned char *ReadPicture(unsigned char *pixels, int &pitch) override;
    int  MostTextureSize(int sides) const override;
    int  CanDrawScene() const override { return 1; }
    int  NeedsWholeScene() const override { return 1; }

    // Not there yet: see RASTER.md, B3 and B4.
    sMatrix4 ToCard(const sMatrix4 &toClipSpace) const override { return toClipSpace; }
    void MakeTexture(cCardTexture &) override {}
    void DeleteTexture(cCardTexture &) override {}
    void SendTexture(cCardTexture &, int, int, const unsigned char *) override {}
    void CopyTexture(cCardTexture &, int, const cCardTexture &, int) override {}
    void SendTerrainPoints(const sTerrainPoint *, int) override {}
    void DrawTerrainStrips(const unsigned int *, int, const sTerrainStrip *, int) override {}
    void DrawVolume(const void *, int, const sMatrix4 &) override {}
    void UseTexture(unsigned int, const cCardTexture *, int, int) override {}
    void DrawFlat(const sFlatVertex *, int, const sMatrix4 &) override {}
    void DrawModel(const sModelPoints &, const sModelDraw &) override {}

private:
    int  StartOutput();         // all but the window. 0 = failed
    void StopOutput();
    int  MakePicture(int width, int height);        // nothing may be in use by the graphics card any more. 0 = failed
    void DrawPicture(VkCommandBuffer commands);     // m_shown can be copied then
    void DrawWorld(VkCommandBuffer commands);
    void CopyWhole(VkCommandBuffer commands, int from, int to);
    void Restart();

    cVulkanDevice  m_device;
    cVulkanScreen  m_window;
    cVulkanGraph   m_graph;
    int            m_light, m_depth;    // its images: the light that reaches the camera, and how far away it comes from
    int            m_shown;             // the finished picture
    int            m_width, m_height;
    float          m_clearColour[4];
    int            m_drawn;             // it is in m_shown, and has not been shown
    int            m_restarts;          // so many times without 100 pictures in between
    int            m_goodPictures;      // since the last one
    unsigned int   m_restartTime;
};

int cModernRenderer::OpenOutput()
{
    if (!OpenPictureWindow(DRAWING_VULKAN) || !StartOutput())
        return 0;
    FitWindowToPicture();
    ResetStates();
    EraseBackSurface(7);
    return 1;
}

int cModernRenderer::StartOutput()
{
    if (!m_device.Start(VULKAN_MODERN) ||
        !m_window.Start(g_screenSize->vSync && !CmdLine_HasArg("/fast") && !CmdLine_HasArg("/between")))      // not for tests, they need not take as long
        return 0;
    if (!MakePicture(g_screenSize->w, g_screenSize->h)) {
        SetStartError("Vulkan cannot draw a picture with %d x %d pixels.", g_screenSize->w, g_screenSize->h);
        return 0;
    }
    return 1;
}

void cModernRenderer::StopOutput()
{
    m_window.Stop();                    // waits until the graphics card is done
    m_graph.Stop();
    m_width = m_height = m_drawn = 0;
    m_device.Stop();
}

void cModernRenderer::Shutdown()
{
    DeleteAllTextures();
    StopOutput();
    cShaderRenderer::Shutdown();
}

int cModernRenderer::ResizeOutput()
{
    FinishScene();
    FitWindowToPicture();
    if (g_screenSize->w == m_width && g_screenSize->h == m_height)
        return 1;
    return (m_window.Finish() && m_device.WaitIdle() && MakePicture(g_screenSize->w, g_screenSize->h)) || m_device.IsLost();      // Restart makes it as large
}

// The driver was restarted, the graphics card is gone or has no memory left: everything is made anew. The game goes on without a picture if that
// fails, and it is tried again a second later.
void cModernRenderer::Restart()
{
    if (m_goodPictures >= 100)
        m_restarts = 0;
    else if (m_restarts > 0 && PlatformMilliseconds() - m_restartTime < 1000)
        return;
    if (m_restarts == 10)
        Fatal("The graphics card does not work with Vulkan any more.");
    m_restarts++;
    m_goodPictures = 0;
    const VkPhysicalDeviceProperties properties = m_device.m_properties;
    StopOutput();
    if (StartOutput()) {
        SendTexturesAgain();
        fprintf(stderr, "Vulkan: started again\n");
    } else {
        StopOutput();
        m_device.m_properties = properties;     // MostTextureSize is asked all the same
        m_device.Check(VK_ERROR_DEVICE_LOST, "starting again");
    }
    m_restartTime = PlatformMilliseconds();
}

int cModernRenderer::MostTextureSize(int sides) const
{
    const VkPhysicalDeviceLimits &limits = m_device.m_properties.limits;
    return (int)(sides == 6 ? limits.maxImageDimensionCube : limits.maxImageDimension2D);
}

// ---- the picture

int cModernRenderer::MakePicture(int width, int height)
{
    m_graph.Stop();
    m_width = m_height = m_drawn = 0;
    const VkFormat light = VK_FORMAT_R16G16B16A16_SFLOAT;
    m_light = m_graph.AddImage("light", light, width, height);
    m_depth = m_graph.AddImage("depth", VK_FORMAT_D32_SFLOAT, width, height);
    m_shown = m_graph.AddLasting("shown", VK_FORMAT_R8G8B8A8_UNORM, width, height, GRAPH_COPY_FROM);
    m_graph.AddPass("World", { { m_light, GRAPH_COLOUR }, { m_depth, GRAPH_DEPTH } }, [this](VkCommandBuffer commands) { DrawWorld(commands); });
    int last = m_light;
    if (CmdLine_HasArg("/testgraph"))           // some more images, of which never more than two are needed at the same time
        for (const char *name : { "Test 1", "Test 2", "Test 3", "Test 4", "Test 5" }) {
            const int next = m_graph.AddImage("test", light, width, height), from = last;
            m_graph.AddPass(name, { { from, GRAPH_COPY_FROM }, { next, GRAPH_COPY_TO } }, [this, from, next](VkCommandBuffer commands) { CopyWhole(commands, from, next); });
            last = next;
        }
    m_graph.AddPass("Finish", { { last, GRAPH_COPY_FROM }, { m_shown, GRAPH_COPY_TO } }, [this, last](VkCommandBuffer commands) { CopyWhole(commands, last, m_shown); });
    if (!m_graph.Make())
        return 0;
    m_width = width;
    m_height = height;
    return 1;
}

// Everything is cleared for each picture anyway, so only the colour is worth knowing.
void cModernRenderer::ClearPicture(unsigned int what, const float (&colour)[4])
{
    if (what & 1)
        memcpy(m_clearColour, colour, sizeof(m_clearColour));
}

void cModernRenderer::DrawPicture(VkCommandBuffer commands)
{
    if (m_drawn)
        return;
    m_graph.Run(commands);
    m_drawn = 1;
}

void cModernRenderer::DrawWorld(VkCommandBuffer commands)
{
    VkRenderingAttachmentInfo light = {}, depth = {};
    light.sType = depth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    light.imageView = m_graph.GetView(m_light);
    depth.imageView = m_graph.GetView(m_depth);
    light.imageLayout = depth.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
    light.loadOp = depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    light.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    memcpy(light.clearValue.color.float32, m_clearColour, sizeof(m_clearColour));
    if (CmdLine_HasArg("/testgraph"))           // the background of a race is black, and so is an image in which nothing has arrived
        light.clearValue.color = { { 0.25f, 0.5f, 0.75f, 1.0f } };
    depth.clearValue.depthStencil = { 1.0f, 0 };
    VkRenderingInfo drawing = {};
    drawing.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    drawing.renderArea = { { 0, 0 }, { (uint32_t)m_width, (uint32_t)m_height } };
    drawing.layerCount = 1;
    drawing.colorAttachmentCount = 1;
    drawing.pColorAttachments = &light;
    drawing.pDepthAttachment = &depth;
    vk.CmdBeginRendering(commands, &drawing);
    vk.CmdEndRendering(commands);
}

void cModernRenderer::CopyWhole(VkCommandBuffer commands, int from, int to)
{
    VkImageBlit copy = {};
    copy.srcSubresource = copy.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    copy.srcOffsets[1] = copy.dstOffsets[1] = { m_width, m_height, 1 };
    vk.CmdBlitImage(commands, m_graph.GetImage(from), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, m_graph.GetImage(to), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy,
                    VK_FILTER_NEAREST);
}

unsigned char *cModernRenderer::ReadPicture(unsigned char *pixels, int &pitch)
{
    const VkCommandBuffer commands = m_window.Commands();
    const size_t size = (size_t)m_width * (size_t)m_height * 4;
    sVulkanMapped buffer;
    if (commands == VK_NULL_HANDLE || !m_graph.IsMade() || !buffer.Make(m_device, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_CACHED_BIT))
        return 0;
    DrawPicture(commands);
    VkBufferImageCopy copy = {};
    copy.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    copy.imageExtent = { (uint32_t)m_width, (uint32_t)m_height, 1 };
    vk.CmdCopyImageToBuffer(commands, m_graph.GetImage(m_shown), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer.buffer, 1, &copy);
    VkMemoryBarrier2 barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
    VkDependencyInfo order = {};
    order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    order.memoryBarrierCount = 1;
    order.pMemoryBarriers = &barrier;
    vk.CmdPipelineBarrier2(commands, &order);
    const int good = m_window.Finish();
    if (good)
        memcpy(pixels, buffer.data, size);
    buffer.Delete(m_device);
    pitch = m_width * 4;
    return good ? pixels : 0;
}

int cModernRenderer::DisplayBackSurface()
{
    CompleteScene();
    FinishScene();
    char name[32];
    if (StateHash_PictureDue(name)) {
        WriteScene(name);
        SavePicture(name);
    }
    const VkCommandBuffer commands = m_window.Commands();
    if (commands != VK_NULL_HANDLE && m_graph.IsMade()) {
        DrawPicture(commands);
        cRect area(0, 0, 0, 0);         // stays empty while the window is minimised
        PlacePicture(area);
        m_window.Show(m_graph.GetImage(m_shown), m_width, m_height, { area.x, area.y, area.w, area.h });
        m_drawn = 0;
        if (gTimesActive) {             // otherwise its time would be lost in whichever call has to wait for it
            cTimed timed("Waiting for the graphics chip");
            if (m_device.WaitIdle())
                m_graph.ReadTimes();
        }
    }
    if (m_device.IsLost())
        Restart();
    else if (m_goodPictures < 100)
        m_goodPictures++;
    return 1;
}

cRenderer *GetModernRenderer()
{
    static cModernRenderer renderer;
    return &renderer;
}
