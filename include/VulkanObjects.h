#ifndef LR2_VULKANOBJECTS_H
#define LR2_VULKANOBJECTS_H

// Draws everything of a scene (SceneObjects.h) with Vulkan: the tables are reached by their address, and one command draws many objects at once.
// Port only, for a device with VULKAN_MODERN.
#include "SceneObjects.h"
#include "VulkanRays.h"
#include "VulkanTextures.h"
#include <atomic>

const VkFormat MOVEMENT_FORMAT = VK_FORMAT_R16G16_SFLOAT;       // of the image with what moves, moved.glsl

struct cVulkanObjects : cSceneObjects {
    cVulkanObjects(cVulkanDevice &device, cVulkanSender &sender, const cVulkanTextures &textures);
    // The formats of light, of depth and stencil, and of the finished picture. 0 = failed
    // `softShadows`: their edges get wider with the distance, which costs a small graphics chip too much.
    // `mirrors`: what is smooth mirrors its surroundings (reflect.glsl)
    // `rays`: gets the whole world of each scene, started before this. 0 = nobody follows rays
    int  Start(VkFormat light, VkFormat depth, VkFormat seen, int softShadows, int occlusion, int steady, int bounces, int mirrors, cRayScene *rays);
    void Stop();                        // nothing may be in use by the graphics card any more

    // What has moved itself since `before`, into the image of movement (moved.glsl)
    void DrawMoved(VkCommandBuffer commands, int width, int height);
    // The depth of what is solid in views with sWorldViews::solid, into a picture of half the size
    void DrawSolid(VkCommandBuffer commands, int width, int height);
    // Making a pipeline takes up to 0.5 s if the driver has not kept it from an earlier start. So threads make those the game is known to use
    // (ModernLooks.h) from now on; what is needed earlier is made or waited for. `level`: of the picture, 1 to 4. After Start and SetPart
    void Prepare(int level);
    float GetPreparedPart() const { return m_threads[0] ? (float)m_numPrepared / (float)m_prepared.size() : 1.0f; }
    void Draw(VkCommandBuffer commands, int width, int height, int over);       // while it is drawn into. `over`: only what lies over it
    void DrawShadows(VkCommandBuffer commands);         // while the image with the tiles is drawn into, all of them

    void TellMemory() const;                                    // for "/times"

private:
    int      Keep(const void *data, uint64_t size, sCardPart &part) override;
    void     Free(sCardPart &part) override { m_memory.Free(part); }
    uint64_t GetBuffer(const sCardPart &part) const override;
    uint64_t GetAddress(const sCardPart &part) const override { return m_memory.GetAddress(part); }
    void     BeginPicture(int turn) override { m_stream.Begin(turn); }
    void    *Take(uint64_t size, uint64_t alignment, sCardPlace &place) override;
    int      GetPicture(int number, int cube) const override { return m_textures.GetPlace(number, cube); }
    int      GetWhite() const override { return cVulkanTextures::WHITE; }
    uint64_t FinishRays(cRayScene &rays) override { return rays.Finish(m_stream); }

    struct sPipeline { sLook look; VkPipeline pipeline; };

    int   MakePipelines();
    enum ePrepared { NOT_MADE, IN_WORK, MADE };
    // A pipeline that a thread or the first who needs it makes.
    struct sPrepared {
        std::atomic<int> state{NOT_MADE};
        int              isShadow = 0, ground = 0, holes = 0;       // for the shadows, else `look`
        sLook            look = {};
        VkPipeline       pipeline = VK_NULL_HANDLE;
        VkResult         result = VK_SUCCESS;
    };
    VkPipeline GetPipeline(const sLook &look);         // VK_NULL_HANDLE = failed
    VkResult   MakePipeline(const sLook &look, VkPipeline &pipeline) const;
    int        MakePrepared(sPrepared &prepared);     // 0 = somebody else does or did
    VkPipeline TakePrepared(sPrepared &prepared);           // waits for it, or makes it
    static void PrepareThread(void *objects);
    // `kind`: what is drawn of it, all or for one of the passes below
    void  DrawStep(VkCommandBuffer commands, const sStep &step, int width, int height, eKind kind);
    VkPipeline GetShadowPipeline(int ground, int holes);        // the same
    VkResult MakeShadowPipeline(int ground, int holes, VkPipeline &pipeline) const;

    cVulkanDevice         &m_device;
    cVulkanSender         &m_sender;
    const cVulkanTextures &m_textures;
    cVulkanMemory          m_memory;            // for what stays
    cVulkanStream          m_stream;            // for what changes with every picture
    VkPipelineLayout       m_layout;
    VkFormat               m_light, m_depth, m_seen;
    int                    m_softShadows, m_hasOcclusion, m_isSteady, m_hasBounces;       // what the shaders are made for, with m_mirrors
    VkShaderModule         m_shaders[12];       // vertices and pixels of objects, of the ground, of shadows; vertices for depth: objects, ground; what has moved; objects, ground with rays
    enum { NUM_SHADOW_PIPELINES = 4, NUM_THREADS = 2 };
    cSystemVector<sPrepared> m_prepared;                // first those of the shadows: ground * 2 + holes
    std::atomic<size_t>    m_nextPrepared, m_numPrepared;   // the next one for a thread; how many are made
    std::atomic<int>       m_stopThreads;
    struct cPlatformThread *m_threads[NUM_THREADS];
    cSystemVector<sPipeline> m_pipelines;               // all others, made while drawing
};

#endif // LR2_VULKANOBJECTS_H
