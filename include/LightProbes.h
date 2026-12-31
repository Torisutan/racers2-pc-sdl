#ifndef LR2_LIGHTPROBES_H
#define LR2_LIGHTPROBES_H

// Points of the world that know how much light comes from where (probes.glsl), so that light also comes from what is not on the picture. They stand in grids around
// each camera. In every picture some of them look around with rays. Needs a graphics card that can follow rays. Port only.
#include "Reference.h"
#include "VulkanObjects.h"

struct cLightProbes {
    enum { GRIDS = 4, WIDE = 24, HIGH = 12, SIZE = 72, MOST_CAMERAS = 2 };     // SIZE: numbers of four bytes for each probe

    explicit cLightProbes(cVulkanDevice &device);
    int  Start(VkDescriptorSetLayout textures, int softRays, int slower);
                                        // `softRays`: the scene is one of cSoftRays. `slower`: so many times fewer probes look around in each picture, at least 1. 0 = failed
    void Stop();
    void Begin(int turn);               // each picture first, as cVulkanStream::Begin
    // Where a camera is that shows a world, in the order of their numbers. Returns what the shaders need to know, 0 = this one has no probes.
    VkDeviceAddress AddCamera(const float (&eye)[3], const std::vector<cReference::sLamp> &lamps, const float (&skyFrom)[3], const float (&horizon)[3], int isNew);
    // After the structures for rays are built, and before the world is drawn
    void Follow(VkCommandBuffer commands, VkDescriptorSet textures, VkDeviceAddress scene, VkDeviceAddress things, VkDeviceAddress objects, VkDeviceAddress materials);
    // Room for the light of each pixel of the picture of half the size. 0 = there is no memory for it
    int  Resize(int halfWidth, int halfHeight);
    VkDeviceAddress GetLights() const { return m_lights.block < 0 ? 0 : m_memory.GetAddress(m_lights); }
    // around.comp, for the part of that picture which a camera has. `depths`: its depth, in the table of textures
    struct sView { sScreenRays rays; VkRect2D area; sPixelPlaces places; const float (&eye)[3]; };
    void Spread(VkCommandBuffer commands, VkDescriptorSet textures, int depths, const std::vector<sView> &views) const;
    VkDeviceSize GetTaken() const { return m_memory.GetTaken() + m_stream.GetTaken(); }

private:
    struct sProbeValues {               // probes.glsl
        VkDeviceAddress data, rays, lamps, list;
        uint32_t        numLamps, number;
        float           skyFrom[3], horizon[3];
        int32_t         forget;
        int32_t         corners[cLightProbes::GRIDS][3];
        float           steps[cLightProbes::GRIDS];
        uint32_t        slower;
    };

    cVulkanComputePass           m_choose, m_follow, m_mix, m_spread;
    cVulkanMemory                m_memory;
    sVulkanPart                  m_probes;          // of each camera, then room for what the rays of one picture find, and the lists of whose turn it is
    sVulkanPart                  m_lights;          // see Resize
    int                          m_halfWidth;
    cVulkanStream                m_stream;
    std::vector<VkDeviceAddress> m_places;          // what AddCamera has returned in this picture
    std::vector<sProbeValues>    m_values;          // what is there
    std::vector<sProbeValues>    m_before;          // the same of the picture before, if rays were followed for it. Its memory on the graphics card may be used again already
    int                          m_followed;        // rays were followed in this picture
    int                          m_known;           // so many cameras had probes in the picture before
    uint32_t                     m_number;
    uint32_t                     m_slower;
};

#endif // LR2_LIGHTPROBES_H
