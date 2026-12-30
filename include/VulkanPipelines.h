#ifndef LR2_VULKANPIPELINES_H
#define LR2_VULKANPIPELINES_H

// How something is drawn with Vulkan: a pipeline holds the shaders and most of sDrawState, and each combination that is used gets its own.
// Port only.
#include "ShaderRenderer.h"
#include "VulkanDevice.h"
#include <atomic>
#include <vector>

enum eVulkanShader { VULKAN_FLAT, VULKAN_MODEL, VULKAN_TERRAIN, VULKAN_VOLUME,
                     VULKAN_MODEL_BUMPS, VULKAN_TERRAIN_BUMPS };      // last, as VulkanLooks.h has numbers

// What a pipeline is made for. Only of type int, so that two can be compared as memory.
struct sVulkanLook {
    int shader;             // eVulkanShader
    int holes;              // what is more transparent than the least alpha is left out
    int shape;              // VkPrimitiveTopology
    // For models and terrain; volumes of shadows only have the size and the position:
    int second;             // the second texture: 0 none, 1 flat, 2 a cube
    int secondFrom;         // see sModelDraw
    int combine;            // eTextureCombine; for terrain the number of its textures
    int lit;                // else the vertices have their final colour
    int size;               // of a vertex
    int position, normal, colour, place;    // where they are in it, -1 = nowhere
    sDrawState state;
};

// What stands for the parts that the vertices of a model do not have: no normal, no place on the texture, white.
struct sVulkanMissing {
    float         normal[3];
    unsigned char colour[4];
};

// The block "Values" of the shaders for models.
struct sModelBlock {
    sMatrix4       toCamera;
    sMatrix4       secondTransform;     // for bumps, which have no second texture: the heights of the layers, then 1 if there is a normal map
    float          turnNormal[3][4];
    sModelMaterial material;
    float          materialAlpha;
    int            numLights;
    float          unused[2];
};

// Making a pipeline can take longer than a picture may (75 ms on a Raspberry Pi 4). So a thread makes all that the game is known to use
// (VulkanLooks.h) from the start on. One that is not known, or not made yet when it is needed, is made while drawing.
struct cVulkanPipelines {
    explicit cVulkanPipelines(cVulkanDevice &device);
    int  Start(VkRenderPass pass);          // 0 = failed
    void Stop();                            // nothing may be in use by the graphics card any more

    // Everything in its state but the depth bias and the stencil value: those are set while drawing. VK_NULL_HANDLE = failed
    VkPipeline Get(const sVulkanLook &wanted);

    struct sPushed {                        // the push constants
        float transform[4][4];
        float leastAlpha;
    };
    // The same for all shaders, so that nothing has to be set again after another pipeline. Sets: 0 texture, 1 second texture,
    // 2 values and lights, 3 and 4 more textures of the terrain
    enum { NUM_SETS = 5, VALUES_SET = 2 };
    VkPipelineLayout      m_layout;
    VkDescriptorSetLayout m_textureSet;     // one texture with its sampler
    VkDescriptorSetLayout m_valuesSet;      // sModelBlock and the lights, each with an offset

private:
    struct sPipeline {
        sVulkanLook look;
        VkPipeline  pipeline;
    };
    VkPipeline     Make(const sVulkanLook &look, VkResult &result) const;
    static void    MakeKnown(void *pipelines);      // the thread
    VkShaderModule MakeShader(const uint32_t *code, size_t size);

    cVulkanDevice         &m_device;
    VkRenderPass           m_pass;
    VkShaderModule         m_flatVertex, m_flatFragment, m_modelVertex[2], m_modelFragment[3];     // by sVulkanLook::second
    VkShaderModule         m_terrainVertex, m_terrainFragment, m_volumeVertex, m_bumpsVertex[2], m_bumpsFragment[2];     // the last two: model, terrain
    std::vector<sPipeline> m_pipelines;             // made while drawing

    std::vector<std::atomic<VkPipeline>> m_known;   // like the list in VulkanLooks.h; VK_NULL_HANDLE = not made yet
    std::atomic<int>        m_stop;                 // the thread shall end
    struct cPlatformThread *m_thread;
};

#endif // LR2_VULKANPIPELINES_H
