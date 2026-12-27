// VulkanRenderer.cpp -- the renderer with Vulkan 1.1 ("/renderer vulkan"). Port only. So far it opens the window and shows the colour of the
// background; the steps to the whole picture are in docs/ROADMAP.md.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "NoRenderer.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
#include "VulkanScreen.h"

struct cVulkanRenderer : cNoRenderer {
    cVulkanRenderer() : m_window(m_device), m_background(0, 0, 0, 255) {}

    void Shutdown() override;
    void SetBackgroundColour(cRGBA colour) override { m_background = colour; }
    int  DisplayBackSurface() override;

protected:
    int  OpenOutput() override;
    int  ResizeOutput() override;
    void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const override { GetWindowScreen(width, height, roomWidth, roomHeight); }

private:
    cVulkanDevice m_device;
    cVulkanScreen m_window;
    cRGBA         m_background;
};

int cVulkanRenderer::OpenOutput()
{
    return OpenPictureWindow(DRAWING_VULKAN) && m_device.Start() &&
           m_window.Start(g_screenSize->vSync && !CmdLine_HasArg("/fast") && !CmdLine_HasArg("/between")) &&     // not for tests, they need not take as long
           ResizeOutput();
}

int cVulkanRenderer::ResizeOutput()
{
    FitWindowToPicture();
    return 1;
}

void cVulkanRenderer::Shutdown()
{
    m_window.Stop();
    m_device.Stop();
    cNoRenderer::Shutdown();
}

int cVulkanRenderer::DisplayBackSurface()
{
    cNoRenderer::DisplayBackSurface();
    cRect area;
    PlacePicture(area);
    const float part = 1.0f / 255.0f;
    m_window.Show({ { (float)m_background.r * part, (float)m_background.g * part, (float)m_background.b * part, 1.0f } });
    return 1;
}

cRenderer *GetVulkanRenderer()
{
    static cVulkanRenderer renderer;
    return &renderer;
}
