// VulkanRenderer.cpp -- the renderer with Vulkan 1.1 ("/renderer vulkan"). Port only.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "PortOptions.h"
#include "Log.h"
#include "DebugHandling.h"
#include "MovieFile.h"
#include "PlatformTime.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
#include "RenderGroup.h"
#include "ShaderRenderer.h"
#include "StateHash.h"
#include "Terrain2.h"
#include "Times.h"
#include "VulkanMemory.h"
#include "VulkanPicture.h"
#include "VulkanPipelines.h"
#include "VulkanScreen.h"
#include <algorithm>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>

struct sVulkanTexture {
    VkImage     image;
    VkImageView view;
    sVulkanPart memory;
    VkDescriptorSet sets[9];        // with each of the samplers, made when it is first needed

    sVulkanTexture() : image(VK_NULL_HANDLE), view(VK_NULL_HANDLE), sets() {}
};

// The vertices or indices of a model for the graphics card.
struct sVulkanCopy {
    unsigned revision;                  // of what it holds
    sVulkanPart part;                   // it stays there, or:
    uint64_t picture;                   // it is only there for this picture, as it changes often
    cVulkanStream::sPlace place;

    sVulkanCopy() : revision(0), picture(0), place() {}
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
          m_sender(m_device), m_stream(m_device), m_pipelines(m_device), m_begun(0), m_samplers(), m_shown(), m_sent(), m_block(), m_blockPlace(), m_lightsPlace(), m_sentLights(0), m_restarts(0),
          m_goodPictures(0), m_restartTime(0)
    {
    }

    void Shutdown() override;
    int  SetLoadingState(int state) override;
    int  DisplayBackSurface() override;
    int  ReadTexture(int texture, int side, int level, unsigned char *pixels) override;

protected:
    int  OpenOutput() override;
    int  CanLoseTextures() const override { return 1; }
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
    void DrawTerrainStrips(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips) override;
    void DrawVolume(const void *vertices, int numVertices, const sMatrix4 &toClipSpace) override;
    int  CanDrawScene() const override { return 1; }
    int  BeginMovie(int width, int height) override;
    void ShowMoviePicture(const sMoviePicture &picture) override;
    void EndMovie() override;

    void UseTexture(unsigned int unit, const cCardTexture *shown, int right, int down) override;
    void DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace) override;
    void DrawModel(const sModelPoints &points, const sModelDraw &draw) override;

private:
    int  StartOutput();         // all but the window. 0 = failed
    void StopOutput();
    void ShowPicture();
    void Restart();
    int  CanUseOption(int option) const override { return option == OPTION_VSYNC; }
    void WaitForTurn() override { m_window.WaitForTurn(); }
    void UseOptions(unsigned) override
    {
        g_screenSize->vSync = PortOption_Get(OPTION_VSYNC);
        m_window.SetVSync(WaitsForScreen());
    }
    VkCommandBuffer Commands();         // for the picture that is being drawn. VK_NULL_HANDLE if the graphics card is lost
    int  Finish();                      // sends all and waits until it is done. 0 = failed
    void DeleteOld(uint64_t done);
    // Copies an image in TRANSFER_SRC_OPTIMAL to `pixels`. The picture must not be open for drawing.
    int  ReadImage(VkImage image, int side, int level, int width, int height, unsigned char *pixels);
    int  MakeWhite();
    int  MakeSamplers();
    VkDescriptorSet GetSet(sVulkanTexture &texture, int sampler);
    int  MakeSets(VkDescriptorSetLayout layout, VkDescriptorType type, uint32_t each, uint32_t many, std::vector<VkDescriptorSet> &sets);
    VkCommandBuffer PrepareDrawing(sVulkanLook &look);          // with m_state. VK_NULL_HANDLE = nothing can be drawn
    void BindSet(VkCommandBuffer commands, uint32_t number, VkDescriptorSet set);
    void PushValues(VkCommandBuffer commands, const sMatrix4 &transform);
    int  BindBlock(VkCommandBuffer commands, const sModelDraw &draw, const float *heights = 0);    // heights: of the bumps of four layers
    void Retire(sVulkanPart &part);     // free it when no picture uses it any more
    // `lasting`: to stay on the graphics card. The buffer is VK_NULL_HANDLE if there is no memory left
    cVulkanStream::sPlace GetCopy(sVulkanCopy &copy, unsigned revision, const void *data, size_t size, bool lasting);
    void ForgetUnusedCopies(int all);
    void SendEverything();

    enum { WHITE = MAX_TEXTURES, WHITE_CUBE, MOVIE, NUM_IMAGES, NUM_UNITS = 5 };
    // What the commands for this picture have set so far.
    struct sSent {
        VkPipeline      pipeline;
        VkDescriptorSet sets[cVulkanPipelines::NUM_SETS];
        uint32_t        offsets[2];     // of the values and lights
        VkViewport      viewport;
        int             depthBias, stencilValue;
    };

    cVulkanDevice  m_device;
    cVulkanScreen  m_window;
    cVulkanPicture m_picture;
    cVulkanMemory  m_imageMemory, m_pointMemory;
    cVulkanSender  m_sender;
    cVulkanStream  m_stream;
    cVulkanPipelines m_pipelines;
    uint64_t       m_begun;             // the number of the picture that Commands was last called for
    std::vector<sVulkanOld> m_old;
    sVulkanTexture m_images[NUM_IMAGES];
    VkSampler      m_samplers[9];               // for each way the texture goes on: down * 3 + right
    std::vector<VkDescriptorPool> m_setPools;
    std::vector<VkDescriptorSet>  m_freeSets;
    VkDescriptorSet m_shown[NUM_UNITS];         // the textures for what is drawn next
    sSent          m_sent;
    sVulkanCopy    m_vertexCopies[MAX_BUFFERS], m_indexCopies[MAX_BUFFERS];
    sVulkanPart    m_missing;                   // sVulkanMissing
    sModelBlock    m_block;                     // the last one of this picture
    cVulkanStream::sPlace m_blockPlace, m_lightsPlace;          // without a buffer: nothing in this picture yet
    unsigned       m_sentLights;                // m_lightsNumber of those
    struct sBlockSet { VkBuffer buffer; VkDescriptorSet set; };
    std::vector<sBlockSet> m_blockSets;         // for each buffer of m_stream
    std::vector<unsigned short> m_fan;
    sVulkanPart    m_terrainPoints;
    cCardTexture   m_movie;                     // its picture; no width = there is none
    std::vector<unsigned char> m_moviePixels;
    sVulkanPart    m_volumeIndices;             // for the rectangles of a shadow's volume
    int            m_restarts;                  // so many times without 100 pictures in between
    int            m_goodPictures;              // since the last one
    unsigned int   m_restartTime;
};

int cVulkanRenderer::OpenOutput()
{
    if (!OpenPictureWindow(DRAWING_VULKAN) || !StartOutput())
        return 0;
    FitWindowToPicture();
    ResetStates();
    EraseBackSurface(7);
    return 1;
}

int cVulkanRenderer::StartOutput()
{
    if (!m_device.Start() ||
        !m_window.Start(WaitsForScreen()))
        return 0;
    if (!m_sender.Start()) {
        SetStartError("The graphics card has no memory left for Vulkan.");
        return 0;
    }
    if (!m_picture.Start() || !m_picture.Resize(g_screenSize->w, g_screenSize->h)) {
        SetStartError("Vulkan cannot draw a picture with %d x %d pixels.", g_screenSize->w, g_screenSize->h);
        return 0;
    }
    if (!m_pipelines.Start(m_picture.GetPass()) || !MakeSamplers() || !MakeWhite()) {
        SetStartError("The graphics driver does not accept the shaders of the game.");
        return 0;
    }
    static const sVulkanMissing missing = { { 0.0f, 0.0f, 0.0f }, { 255, 255, 255, 255 } };
    if (!m_pointMemory.TakeForBuffer(sizeof(missing), m_missing) ||
        !m_pointMemory.TakeForBuffer(MAX_SHADOW_VERTICES / 4 * 6 * sizeof(unsigned short), m_volumeIndices)) {
        SetStartError("The graphics card has no memory left for Vulkan.");
        return 0;
    }
    m_sender.SendBuffer(m_pointMemory, m_missing, &missing, sizeof(missing));
    static const unsigned short corners[6] = { 0, 1, 2, 1, 3, 2 };
    static unsigned short indices[MAX_SHADOW_VERTICES / 4 * 6];
    for (int i = 0; i < MAX_SHADOW_VERTICES / 4 * 6; i++)
        indices[i] = (unsigned short)(i / 6 * 4 + corners[i % 6]);
    m_sender.SendBuffer(m_pointMemory, m_volumeIndices, indices, sizeof(indices));
    for (unsigned int unit = 0; unit < NUM_UNITS; unit++)
        UseTexture(unit, 0, 0, 0);
    return 1;
}

int cVulkanRenderer::ResizeOutput()
{
    FinishScene();
    FitWindowToPicture();
    if (g_screenSize->w == m_picture.m_width && g_screenSize->h == m_picture.m_height)
        return 1;
    return (Finish() && m_device.WaitIdle() && m_picture.Resize(g_screenSize->w, g_screenSize->h)) || m_device.IsLost();       // Restart makes it as large
}

void cVulkanRenderer::Shutdown()
{
    memset(m_shown, 0, sizeof(m_shown));        // nothing takes the place of a texture any more
    DeleteAllTextures();
    StopOutput();
    cShaderRenderer::Shutdown();
}

// The textures count as made still, so that Restart knows which there were.
void cVulkanRenderer::StopOutput()
{
    if (m_device.m_device == VK_NULL_HANDLE) {  // it did not get far
        m_device.Stop();
        return;
    }
    memset(m_shown, 0, sizeof(m_shown));
    ForgetUnusedCopies(1);
    for (int number = 0; number < NUM_IMAGES; number++) {
        cCardTexture made;
        made.m_number = number;
        DeleteTexture(made);
    }
    m_window.Stop();                    // waits until the graphics card is done
    m_picture.Stop();
    m_sender.Stop();
    m_stream.Stop();
    m_begun = 0;
    DeleteOld(UINT64_MAX);
    m_pipelines.Stop();
    for (const VkDescriptorPool pool : m_setPools)
        vk.DestroyDescriptorPool(m_device.m_device, pool, 0);
    m_setPools.clear();
    m_freeSets.clear();
    for (VkSampler &sampler : m_samplers) {
        vk.DestroySampler(m_device.m_device, sampler, 0);
        sampler = VK_NULL_HANDLE;
    }
    m_pointMemory.Free(m_terrainPoints);
    m_pointMemory.Free(m_missing);
    m_pointMemory.Free(m_volumeIndices);
    m_blockSets.clear();
    m_blockPlace = m_lightsPlace = cVulkanStream::sPlace();
    m_imageMemory.Stop();
    m_pointMemory.Stop();
    m_device.Stop();
}

// The driver was restarted, the graphics card is gone or has no memory left: everything is made anew. The game goes on without a picture if that
// fails, and it is tried again a second later.
void cVulkanRenderer::Restart()
{
    if (m_goodPictures >= 100)
        m_restarts = 0;
    else if (m_restarts > 0 && PlatformMilliseconds() - m_restartTime < 1000)
        return;
    if (m_restarts == 10)
        Fatal("The graphics card does not work with Vulkan any more.");
    m_restarts++;
    Log("The graphics card was lost. Starting Vulkan again, try %d", m_restarts);
    m_goodPictures = 0;
    const VkPhysicalDeviceProperties properties = m_device.m_properties;
    StopOutput();
    if (StartOutput()) {
        const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        ClearPicture(7, black);
        SendTexturesAgain();
        SendEverything();
        if (!m_moviePixels.empty())
            MakeTexture(m_movie);
        LogError("Vulkan: started again");
    } else {
        StopOutput();
        m_device.m_properties = properties;     // MostTextureSize is asked all the same
        m_device.Check(VK_ERROR_DEVICE_LOST, "starting again");
    }
    m_restartTime = PlatformMilliseconds();
}

VkCommandBuffer cVulkanRenderer::Commands()
{
    const VkCommandBuffer commands = m_window.Commands();
    if (commands != VK_NULL_HANDLE && m_begun != m_window.Number()) {
        m_begun = m_window.Number();
        m_sent = sSent();
        m_sent.depthBias = m_sent.stencilValue = -1;
        m_blockPlace = m_lightsPlace = cVulkanStream::sPlace();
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
        for (const VkDescriptorSet set : old.texture.sets)
            if (set != VK_NULL_HANDLE)
                m_freeSets.push_back(set);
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
    CompleteScene();
    FinishScene();
    char name[32];
    if (StateHash_PictureDue(name)) {
        WriteScene(name);
        SavePicture(name);
    }
    SaveWantedPhoto();
    ShowPicture();
    if (m_device.IsLost())
        Restart();
    else if (m_goodPictures < 100)
        m_goodPictures++;
    return 1;
}

void cVulkanRenderer::ShowPicture()
{
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return;
    m_picture.End(commands);
    cRect area(0, 0, 0, 0);         // stays empty while the window is minimised
    PlacePicture(area);
    m_sender.Send();
    m_window.Show(m_picture.m_colour, m_picture.m_width, m_picture.m_height, { area.x, area.y, area.w, area.h });
    if (gTimesActive) {             // otherwise its time would be lost in whichever call has to wait for it
        cTimed timed("Waiting for the graphics chip");
        m_device.WaitIdle();
    }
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

// ---- movies

int cVulkanRenderer::BeginMovie(int width, int height)
{
    EndMovie();
    const int most = (int)std::min<uint32_t>(m_device.m_properties.limits.maxImageDimension2D, INT16_MAX);      // a texture has its size as short
    if (width <= 0 || height <= 0 || width > most || height > most)
        return 0;
    m_movie.m_number = MOVIE;
    m_movie.m_width = (short)width;
    m_movie.m_height = (short)height;
    m_movie.m_mipLevels = 1;
    MakeTexture(m_movie);
    if (m_images[MOVIE].image == VK_NULL_HANDLE)
        return 0;
    m_moviePixels.resize((size_t)width * (size_t)height * 4);
    return 1;
}

void cVulkanRenderer::EndMovie()
{
    if (!m_moviePixels.empty())
        DeleteTexture(m_movie);
    std::vector<unsigned char>().swap(m_moviePixels);
    ResetStates();
}

void cVulkanRenderer::ShowMoviePicture(const sMoviePicture &picture)
{
    if (m_moviePixels.empty() || picture.width != m_movie.m_width || picture.height != m_movie.m_height)
        return;
    FinishScene();
    cMovieFile::ToPixels(picture, m_moviePixels.data(), picture.width * 4);
    SendTexture(m_movie, 0, 0, m_moviePixels.data());
    const cBGRA white(255, 255, 255, 255);
    const sFlatVertex vertices[4] = { { -1.0f, 1.0f, 0.0f, 1.0f, white, cTextureUV(0.0f, 0.0f) }, { 1.0f, 1.0f, 0.0f, 1.0f, white, cTextureUV(1.0f, 0.0f) },
                                      { -1.0f, -1.0f, 0.0f, 1.0f, white, cTextureUV(0.0f, 1.0f) }, { 1.0f, -1.0f, 0.0f, 1.0f, white, cTextureUV(1.0f, 1.0f) } };
    const sMatrix4 same = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };
    SetCurrentViewport(0);              // the whole picture
    m_state = sDrawState();
    m_state.colourWrite = 1;
    m_leastAlpha = 0.0f;
    UseTexture(0, &m_movie, 0, 0);
    DrawFlat(vertices, 4, same);
    DisplayBackSurface();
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
    info.format = texture.m_number == MOVIE ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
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
    if (old.texture.image == VK_NULL_HANDLE)
        return;
    m_old.push_back(old);
    for (const VkDescriptorSet set : old.texture.sets)      // it may still be set for what is drawn next
        for (unsigned int unit = 0; unit < NUM_UNITS; unit++)
            if (set != VK_NULL_HANDLE && m_shown[unit] == set)
                UseTexture(unit, 0, 0, 0);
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

// For what has no texture.
int cVulkanRenderer::MakeWhite()
{
    static const unsigned char white[4] = { 255, 255, 255, 255 };
    for (const int number : { WHITE, WHITE_CUBE }) {
        cCardTexture texture;
        texture.m_number = number;
        texture.m_width = texture.m_height = 1;
        texture.m_mipLevels = 1;
        texture.m_sides = number == WHITE_CUBE ? 6 : 1;
        MakeTexture(texture);
        for (int side = 0; side < texture.m_sides; side++)
            SendTexture(texture, side, 0, white);
        if (m_images[number].image == VK_NULL_HANDLE)
            return 0;
    }
    return 1;
}

int cVulkanRenderer::MakeSamplers()
{
    static const VkSamplerAddressMode edges[3] = { VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_REPEAT,
                                                   VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT };
    for (int i = 0; i < 9; i++) {
        VkSamplerCreateInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        info.magFilter = info.minFilter = VK_FILTER_LINEAR;
        info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        info.addressModeU = edges[i % 3];
        info.addressModeV = edges[i / 3];
        info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        info.maxLod = VK_LOD_CLAMP_NONE;
        if (!m_device.Check(vk.CreateSampler(m_device.m_device, &info, 0, &m_samplers[i]), "vkCreateSampler"))
            return 0;
    }
    return 1;
}

// Many sets from a pool of their own. Each has `each` parts of this type.
int cVulkanRenderer::MakeSets(VkDescriptorSetLayout layout, VkDescriptorType type, uint32_t each, uint32_t many, std::vector<VkDescriptorSet> &sets)
{
    const VkDescriptorPoolSize size = { type, each * many };
    VkDescriptorPoolCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    info.maxSets = many;
    info.poolSizeCount = 1;
    info.pPoolSizes = &size;
    VkDescriptorPool pool = VK_NULL_HANDLE;
    if (!m_device.Check(vk.CreateDescriptorPool(m_device.m_device, &info, 0, &pool), "vkCreateDescriptorPool"))
        return 0;
    m_setPools.push_back(pool);
    const std::vector<VkDescriptorSetLayout> layouts(many, layout);
    std::vector<VkDescriptorSet> made(many);
    VkDescriptorSetAllocateInfo wanted = {};
    wanted.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    wanted.descriptorPool = pool;
    wanted.descriptorSetCount = many;
    wanted.pSetLayouts = layouts.data();
    if (!m_device.Check(vk.AllocateDescriptorSets(m_device.m_device, &wanted, made.data()), "vkAllocateDescriptorSets"))
        return 0;
    sets.swap(made);
    return 1;
}

// VK_NULL_HANDLE = the graphics card is lost
VkDescriptorSet cVulkanRenderer::GetSet(sVulkanTexture &texture, int sampler)
{
    VkDescriptorSet &set = texture.sets[sampler];
    if (set != VK_NULL_HANDLE || m_device.IsLost())
        return set;
    if (m_freeSets.empty() && !MakeSets(m_pipelines.m_textureSet, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, 256, m_freeSets))
        return VK_NULL_HANDLE;
    set = m_freeSets.back();
    m_freeSets.pop_back();
    const VkDescriptorImageInfo image = { m_samplers[sampler], texture.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkWriteDescriptorSet write = {};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = set;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    vk.UpdateDescriptorSets(m_device.m_device, 1, &write, 0, 0);
    return set;
}

void cVulkanRenderer::UseTexture(unsigned int unit, const cCardTexture *shown, int right, int down)
{
    const int number = shown && m_images[shown->m_number].image != VK_NULL_HANDLE ? shown->m_number : unit == 2 ? (int)WHITE_CUBE : (int)WHITE;
    m_shown[unit] = GetSet(m_images[number], down * 3 + right);
}

// ---- drawing

VkCommandBuffer cVulkanRenderer::PrepareDrawing(sVulkanLook &look)
{
    const VkCommandBuffer commands = Commands();
    const cRect &area = m_viewports[m_currentViewport].area;
    if (commands == VK_NULL_HANDLE || area.w <= 0 || area.h <= 0)
        return VK_NULL_HANDLE;
    look.state = m_state;
    const VkPipeline pipeline = m_pipelines.Get(look);
    if (pipeline == VK_NULL_HANDLE)
        return VK_NULL_HANDLE;
    m_picture.Begin(commands);
    if (m_sent.viewport.width <= 0.0f) {            // the first one
        const VkRect2D whole = { { 0, 0 }, { (uint32_t)m_picture.m_width, (uint32_t)m_picture.m_height } };
        vk.CmdSetScissor(commands, 0, 1, &whole);
    }
    const VkViewport viewport = { (float)area.x, (float)area.y, (float)area.w, (float)area.h, 0.0f, 1.0f };
    if (memcmp(&viewport, &m_sent.viewport, sizeof(viewport)) != 0)
        vk.CmdSetViewport(commands, 0, 1, &viewport);
    if (m_state.depthBias != m_sent.depthBias)
        vk.CmdSetDepthBias(commands, (float)m_state.depthBias * -256.0f, 0.0f, 0.0f);     // the depth has 24 bits
    if (m_state.stencilValue != m_sent.stencilValue)
        vk.CmdSetStencilReference(commands, VK_STENCIL_FACE_FRONT_AND_BACK, (uint32_t)m_state.stencilValue & 0xff);
    if (pipeline != m_sent.pipeline)
        vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    m_sent.viewport = viewport;
    m_sent.depthBias = m_state.depthBias;
    m_sent.stencilValue = m_state.stencilValue;
    m_sent.pipeline = pipeline;
    return commands;
}

void cVulkanRenderer::BindSet(VkCommandBuffer commands, uint32_t number, VkDescriptorSet set)
{
    if (m_sent.sets[number] == set)
        return;
    vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelines.m_layout, number, 1, &set, 0, 0);
    m_sent.sets[number] = set;
}

void cVulkanRenderer::PushValues(VkCommandBuffer commands, const sMatrix4 &transform)
{
    vk.CmdPushConstants(commands, m_pipelines.m_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(transform.m), transform.m);
    if (m_leastAlpha > 0.0f)
        vk.CmdPushConstants(commands, m_pipelines.m_layout, VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(transform.m), sizeof(m_leastAlpha), &m_leastAlpha);
}

void cVulkanRenderer::DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace)
{
    sVulkanLook look = {};
    look.shader = VULKAN_FLAT;
    look.holes = m_leastAlpha > 0.0f;
    look.shape = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    const VkCommandBuffer commands = PrepareDrawing(look);
    if (commands == VK_NULL_HANDLE || m_shown[0] == VK_NULL_HANDLE)
        return;
    const size_t size = (size_t)count * sizeof(sFlatVertex);
    cVulkanStream::sPlace place;
    void *const room = m_stream.Take(size, 4, place);
    if (room == 0)
        return;
    memcpy(room, vertices, size);
    vk.CmdBindVertexBuffers(commands, 0, 1, &place.buffer, &place.offset);
    BindSet(commands, 0, m_shown[0]);
    PushValues(commands, ToCard(toClipSpace));
    vk.CmdDraw(commands, (uint32_t)count, 1, 0, 0);
}

// ---- models

void cVulkanRenderer::Retire(sVulkanPart &part)
{
    if (part.block < 0)
        return;
    sVulkanOld old = {};
    old.picture = m_window.Number();
    old.points = part;
    m_old.push_back(old);
    part = sVulkanPart();
}

cVulkanStream::sPlace cVulkanRenderer::GetCopy(sVulkanCopy &copy, unsigned revision, const void *data, size_t size, bool lasting)
{
    cVulkanStream::sPlace place = {};
    if (lasting) {
        if (copy.part.block < 0 || copy.revision != revision) {     // never into the old one, a picture may still use it
            cTimed timed("Sending points");
            Retire(copy.part);
            if (size == 0 || !m_pointMemory.TakeForBuffer(size, copy.part))
                return place;
            m_sender.SendBuffer(m_pointMemory, copy.part, data, size);
            copy.revision = revision;
        }
        place.buffer = m_pointMemory.GetBuffer(copy.part);
        place.offset = copy.part.offset;
        return place;
    }
    Retire(copy.part);
    if (copy.picture != m_begun || copy.revision != revision) {
        void *const room = size ? m_stream.Take(size, 4, copy.place) : 0;
        copy.picture = room ? m_begun : 0;
        if (room == 0)
            return place;
        memcpy(room, data, size);
        copy.revision = revision;
    }
    return copy.place;
}

// Copies of vertices and indices the game has given back, or all.
void cVulkanRenderer::ForgetUnusedCopies(int all)
{
    for (int i = 0; i < MAX_BUFFERS; i++) {
        if (all || !m_vertexBuffers[i].m_inUse) {
            Retire(m_vertexCopies[i].part);
            m_vertexCopies[i] = sVulkanCopy();
        }
        if (all || !m_primitiveBuffers[i].m_inUse) {
            Retire(m_indexCopies[i].part);
            m_indexCopies[i] = sVulkanCopy();
        }
    }
}

// Everything that is loaded and does not change, so that no picture of a race has to wait for it when it comes into sight.
void cVulkanRenderer::SendEverything()
{
    cTimed timed("Sending everything");
    for (int i = 0; i < MAX_BUFFERS; i++) {
        cMemoryVertexBuffer &vertices = m_vertexBuffers[i];
        const cMemoryPrimitiveBuffer &indices = m_primitiveBuffers[i];
        if (vertices.m_inUse && !vertices.m_modifiable)
            GetCopy(m_vertexCopies[i], vertices.m_revision, vertices.GetVertexOffset(0), (size_t)vertices.GetNumVertices() * (size_t)vertices.GetVertexSize(), true);
        if (indices.m_inUse)
            GetCopy(m_indexCopies[i], indices.m_revision, indices.GetIndices(), (size_t)indices.GetNumIndices() * sizeof(unsigned short), true);
    }
}

int cVulkanRenderer::SetLoadingState(int state)
{
    FinishScene();
    ForgetUnusedCopies(0);
    if (state == 2)
        SendEverything();
    return cShaderRenderer::SetLoadingState(state);
}

// Material, matrices and lights. 0 = no memory left
int cVulkanRenderer::BindBlock(VkCommandBuffer commands, const sModelDraw &draw, const float *heights)
{
    sModelBlock block = {};
    block.toCamera = m_model.toCamera;
    if (draw.secondFrom)
        block.secondTransform = draw.secondTransform;
    for (int i = 0; heights && i < 4; i++)
        block.secondTransform.m[0][i] = heights[i];
    if (draw.isMapped)
        block.secondTransform.m[1][0] = 1.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            block.turnNormal[i][j] = m_model.turnNormal[i][j];
    block.material = m_model.material;
    block.materialAlpha = m_model.materialAlpha;
    block.numLights = m_model.numLights;

    const VkDeviceSize alignment = m_device.m_properties.limits.minUniformBufferOffsetAlignment;
    const bool newBlock = m_blockPlace.buffer == VK_NULL_HANDLE || memcmp(&block, &m_block, sizeof(block)) != 0;
    const bool newLights = m_model.numLights > 0 && (m_lightsPlace.buffer == VK_NULL_HANDLE || m_sentLights != m_lightsNumber);
    if (newBlock || newLights) {
        // Both are in the same buffer, so that there is one set for each buffer.
        const VkDeviceSize blockRoom = (sizeof(sModelBlock) + alignment - 1) / alignment * alignment;
        cVulkanStream::sPlace place;
        unsigned char *room = (unsigned char *)m_stream.Take((newBlock ? blockRoom : 0) + (newLights ? sizeof(m_shaderLights) : 0), alignment, place);
        if (room == 0)
            return 0;
        const bool otherBuffer = (!newBlock && place.buffer != m_blockPlace.buffer) ||
                                 (!newLights && m_model.numLights > 0 && place.buffer != m_lightsPlace.buffer);
        if (otherBuffer) {
            m_blockPlace.buffer = m_lightsPlace.buffer = VK_NULL_HANDLE;
            return BindBlock(commands, draw, heights);
        }
        if (newBlock) {
            memcpy(room, &block, sizeof(block));
            m_block = block;
            m_blockPlace = place;
            room += blockRoom;
            place.offset += blockRoom;
        }
        if (newLights) {
            memcpy(room, m_shaderLights, sizeof(m_shaderLights));
            m_lightsPlace = place;
            m_sentLights = m_lightsNumber;
        }
    }

    size_t number = 0;
    while (number < m_blockSets.size() && m_blockSets[number].buffer != m_blockPlace.buffer)
        number++;
    if (number == m_blockSets.size()) {
        std::vector<VkDescriptorSet> made;
        if (!MakeSets(m_pipelines.m_valuesSet, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 2, 1, made))
            return 0;
        const VkDescriptorBufferInfo parts[2] = { { m_blockPlace.buffer, 0, sizeof(sModelBlock) }, { m_blockPlace.buffer, 0, sizeof(m_shaderLights) } };
        VkWriteDescriptorSet writes[2] = {};
        for (uint32_t i = 0; i < 2; i++) {
            writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet = made[0];
            writes[i].dstBinding = i;
            writes[i].descriptorCount = 1;
            writes[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
            writes[i].pBufferInfo = &parts[i];
        }
        vk.UpdateDescriptorSets(m_device.m_device, 2, writes, 0, 0);
        m_blockSets.push_back({ m_blockPlace.buffer, made[0] });
    }
    const VkDescriptorSet set = m_blockSets[number].set;
    const uint32_t offsets[2] = { (uint32_t)m_blockPlace.offset, m_lightsPlace.buffer == m_blockPlace.buffer ? (uint32_t)m_lightsPlace.offset : 0 };
    if (set != m_sent.sets[cVulkanPipelines::VALUES_SET] || memcmp(offsets, m_sent.offsets, sizeof(offsets)) != 0) {
        vk.CmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelines.m_layout, cVulkanPipelines::VALUES_SET, 1, &set, 2, offsets);
        m_sent.sets[cVulkanPipelines::VALUES_SET] = set;
        memcpy(m_sent.offsets, offsets, sizeof(offsets));
    }
    return 1;
}

void cVulkanRenderer::DrawModel(const sModelPoints &model, const sModelDraw &draw)
{
    static const VkPrimitiveTopology shapes[6] = { VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
                                                   VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
                                                   VK_PRIMITIVE_TOPOLOGY_LINE_STRIP, VK_PRIMITIVE_TOPOLOGY_POINT_LIST };
    cMemoryVertexBuffer &vertices = *model.vertices;
    const cMemoryPrimitiveBuffer &indices = *model.indices;
    const ePrimitiveType type = indices.GetType();
    const unsigned short *lines = model.lines;
    int count = model.count;
    if (count <= 0)
        return;
    if (!lines && type == PRIMITIVE_TYPE_2) {       // a fan; macOS has none
        const unsigned short *const from = model.order;
        m_fan.clear();
        for (int i = 2; i < count; i++)
            m_fan.insert(m_fan.end(), { from[0], from[i - 1], from[i] });
        lines = m_fan.data();
        count = (int)m_fan.size();
        if (count == 0)
            return;
    }

    const int flags = vertices.GetFlags(), numCoordinates = (flags & 8) ? vertices.GetNumTextureCoords() : 0;
    sVulkanLook look = {};
    const bool bumps = (draw.shader & MODEL_BUMPS) != 0;
    look.shader = bumps ? VULKAN_MODEL_BUMPS : VULKAN_MODEL;
    look.holes = (draw.shader & MODEL_HOLES) != 0;
    look.shape = model.lines ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST : shapes[type];
    look.second = !(draw.shader & MODEL_SECOND) ? 0 : draw.secondIsCube ? 2 : 1;
    look.secondFrom = look.second ? draw.secondFrom : 0;
    look.combine = draw.combine;                // which is COMBINE_PLAIN for bumps
    look.lit = m_model.numLights >= 0;
    look.size = vertices.GetVertexSize();
    look.position = vertices.GetVectorOffset();
    look.normal = (flags & 2) ? vertices.GetNormalOffset() : -1;
    look.colour = (flags & 0x14) ? vertices.GetColourOffset() : -1;
    look.place = draw.coordinates < numCoordinates ? vertices.GetTextureCoordsOffset() + draw.coordinates * (int)sizeof(cTextureUV) : -1;
    const VkCommandBuffer commands = PrepareDrawing(look);
    const VkDescriptorSet second = m_shown[draw.secondIsCube ? 2 : 1];
    if (commands == VK_NULL_HANDLE || m_shown[0] == VK_NULL_HANDLE || second == VK_NULL_HANDLE)
        return;

    const cVulkanStream::sPlace points = GetCopy(m_vertexCopies[&vertices - m_vertexBuffers], model.pointsRevision, model.points,
                                                 (size_t)vertices.GetNumVertices() * (size_t)look.size, model.lasting);
    cVulkanStream::sPlace order = {};
    if (lines) {
        void *const room = m_stream.Take((size_t)count * sizeof(unsigned short), 4, order);
        if (room == 0)
            return;
        memcpy(room, lines, (size_t)count * sizeof(unsigned short));
    } else {
        order = GetCopy(m_indexCopies[&indices - m_primitiveBuffers], model.orderRevision, model.order,
                        (size_t)indices.GetNumIndices() * sizeof(unsigned short), true);
    }
    const float heights[4] = { draw.bump, 0.0f, 0.0f, 0.0f };
    if (points.buffer == VK_NULL_HANDLE || order.buffer == VK_NULL_HANDLE || !BindBlock(commands, draw, bumps ? heights : 0))
        return;
    const VkBuffer buffers[2] = { points.buffer, m_pointMemory.GetBuffer(m_missing) };
    const VkDeviceSize offsets[2] = { points.offset, m_missing.offset };
    vk.CmdBindVertexBuffers(commands, 0, 2, buffers, offsets);
    vk.CmdBindIndexBuffer(commands, order.buffer, order.offset, VK_INDEX_TYPE_UINT16);
    BindSet(commands, 0, m_shown[0]);
    if (look.second || bumps)
        BindSet(commands, 1, second);
    for (const uint32_t set : { 3u, 4u })       // relief.frag has them for the terrain; there must be something, though it is not looked at
        if (bumps && m_sent.sets[set] == VK_NULL_HANDLE)
            BindSet(commands, set, m_shown[0]);
    PushValues(commands, m_model.transform);
    vk.CmdDrawIndexed(commands, (uint32_t)count, 1, 0, 0, 0);
}

// ---- terrain

void cVulkanRenderer::SendTerrainPoints(const sTerrainPoint *points, int count)
{
    Retire(m_terrainPoints);
    const VkDeviceSize size = (VkDeviceSize)count * sizeof(sTerrainPoint);
    if (size > 0 && m_pointMemory.TakeForBuffer(size, m_terrainPoints))
        m_sender.SendBuffer(m_pointMemory, m_terrainPoints, points, size);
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

void cVulkanRenderer::DrawTerrainStrips(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips)
{
    const size_t size = (size_t)numIndices * sizeof(unsigned int);
    if (m_terrainPoints.block < 0 || size == 0)
        return;
    sVulkanLook look = {};
    look.shader = VULKAN_TERRAIN;
    look.shape = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    look.size = (int)sizeof(sTerrainPoint);
    look.position = (int)offsetof(sTerrainPoint, position);
    look.normal = (int)offsetof(sTerrainPoint, normal);
    look.colour = (int)offsetof(sTerrainPoint, weights);
    look.place = (int)offsetof(sTerrainPoint, uv);
    const sModelDraw draw = {};
    cVulkanStream::sPlace order = {};
    bool isBound = false;                                   // the block; without bumps it is the same for all strips
    for (int i = 0; i < numStrips; i++) {
        const sTerrainStrip &strip = strips[i];
        if (strip.numIndices == 0 || strip.numLayers == 0)
            continue;
        look.combine = strip.numLayers;
        float heights[4];
        const int bumps = GetBumps(strip, heights);
        look.shader = bumps ? VULKAN_TERRAIN_BUMPS : VULKAN_TERRAIN;
        const VkCommandBuffer commands = PrepareDrawing(look);
        if (commands == VK_NULL_HANDLE)
            return;
        if (order.buffer == VK_NULL_HANDLE) {               // the first one
            void *const room = m_stream.Take(size, 4, order);
            if (room == 0 || (!bumps && !BindBlock(commands, draw)))
                return;
            isBound = !bumps;
            memcpy(room, indices, size);
            const VkBuffer buffers[2] = { m_pointMemory.GetBuffer(m_terrainPoints), m_pointMemory.GetBuffer(m_missing) };
            const VkDeviceSize offsets[2] = { m_terrainPoints.offset, m_missing.offset };
            vk.CmdBindVertexBuffers(commands, 0, 2, buffers, offsets);
            vk.CmdBindIndexBuffer(commands, order.buffer, order.offset, VK_INDEX_TYPE_UINT32);
            PushValues(commands, m_model.transform);
        }
        if ((bumps || !isBound) && !BindBlock(commands, draw, bumps ? heights : 0))
            return;
        isBound = !bumps;
        for (int layer = 0; layer < strip.numLayers; layer++) {
            const unsigned int unit = s_layerUnits[layer];
            UseSeenTexture(unit, { strip.textures[layer], 1, 1 });
            if (m_shown[unit] == VK_NULL_HANDLE)
                return;
            BindSet(commands, unit, m_shown[unit]);         // the units are numbered like the sets
        }
        for (int layer = strip.numLayers; layer < 4; layer++)       // there must be something, though it is not looked at
            if (m_sent.sets[s_layerUnits[layer]] == VK_NULL_HANDLE)
                BindSet(commands, s_layerUnits[layer], m_shown[s_layerUnits[0]]);
        vk.CmdDrawIndexed(commands, (uint32_t)strip.numIndices, 1, (uint32_t)strip.first, 0, 0);
    }
}

// The volume that lies in the shadow of an object.
void cVulkanRenderer::DrawVolume(const void *vertices, int numVertices, const sMatrix4 &toClipSpace)
{
    cVertexBuffer &buffer = *GetShadowBuffer();
    const size_t size = (size_t)numVertices * (size_t)buffer.GetVertexSize();
    sVulkanLook look = {};
    look.shader = VULKAN_VOLUME;
    look.shape = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    look.size = buffer.GetVertexSize();
    look.position = buffer.GetVectorOffset();
    const VkCommandBuffer commands = PrepareDrawing(look);
    cVulkanStream::sPlace place;
    void *const room = commands != VK_NULL_HANDLE ? m_stream.Take(size, 4, place) : 0;
    if (room == 0)
        return;
    memcpy(room, vertices, size);
    vk.CmdBindVertexBuffers(commands, 0, 1, &place.buffer, &place.offset);
    vk.CmdBindIndexBuffer(commands, m_pointMemory.GetBuffer(m_volumeIndices), m_volumeIndices.offset, VK_INDEX_TYPE_UINT16);
    PushValues(commands, ToCard(toClipSpace));
    vk.CmdDrawIndexed(commands, (uint32_t)(numVertices / 4 * 6), 1, 0, 0, 0);
}

cRenderer *GetVulkanRenderer()
{
    static cVulkanRenderer renderer;
    return &renderer;
}
