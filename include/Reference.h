#ifndef LR2_REFERENCE_H
#define LR2_REFERENCE_H

// The picture as it would be with endless patience: many paths of light for each pixel, added up ("/reference N", paths.comp), or while the race
// stands still. As long as nothing moves, each picture adds to the ones before. Needs a graphics card that can follow rays. Port only.
#include "ScreenRays.h"
#include "VulkanComputePass.h"
#include "VulkanMemory.h"
#include "VulkanScreenPass.h"
#include <vector>

struct cVulkanRays;

struct sRayValues {                     // seen.glsl: for all that follows the rays of a camera
    VkDeviceAddress scene, things, hits, objects, materials;
    sScreenRays     rays;
    float           eye[3];
    int32_t         corner[2], size[2];
    uint32_t        width, flats;
    VkDeviceAddress more;               // only for paths.comp
};
static_assert(sizeof(sRayValues) == 128, "as in the shaders, and no more than that");

struct cReference {
    explicit cReference(cVulkanDevice &device);
    // `textures`: the layout of the table, `format`: of the light. 0 = failed
    int  Start(VkDescriptorSetLayout textures, VkFormat format);
    void Stop();
    int  IsOn() const { return m_isOn; }
    int  Resize(int width, int height);         // nothing may be in use by the graphics card any more. 0 = there is no memory
    struct sLamp {                              // paths.comp: a ball that shines, or the sun
        float place[3], radius, light[3], range, direction[3], cone[3];
    };
    // Follows `samples` more paths for each pixel of all cameras and waits for them; 0 = as many as leave time to answer keys, until there are ENOUGH. `scene`: another number for each scene that looks different. Before that all else has been sent.
    void Follow(cVulkanRays &rays, VkDescriptorSet textures, const std::vector<sRayValues> &cameras, const std::vector<sLamp> &lamps, uint64_t scene, int samples);
    void Draw(VkCommandBuffer commands, VkImageView light, VkDescriptorSet textures, const std::vector<VkRect2D> &areas) const;
    VkDeviceSize GetTaken() const { return m_memory.GetTaken(); }
    int  Write(const char *name);       // the light so far, as a picture of floats (PFM). 0 = failed
    int  GetNumber() const { return m_number; }         // of paths for each pixel so far
    void Forget() { m_number = 0; }
    enum { ENOUGH = 4096 };

private:
    enum { MOST_AT_ONCE = 64, MOST_CAMERAS = 4, MOST_LAMPS = 64 };
    int Send(cVulkanRays *rays, VkDescriptorSet textures, const std::vector<sRayValues> &cameras, const std::vector<sLamp> &lamps, int count);

    cVulkanDevice     &m_device;
    cVulkanComputePass m_paths;
    cVulkanScreenPass  m_average;
    cVulkanMemory      m_memory;
    sVulkanPart        m_sums;          // 16 bytes for each pixel
    sVulkanMapped      m_values;        // sPathValues for each path that is sent at once, and each camera; then the lamps
    VkCommandPool      m_pool;
    VkCommandBuffer    m_commands;
    VkFence            m_done;
    int                m_width, m_height;
    int                m_isOn;
    int                m_number;
    int                m_atOnce;        // so many take the graphics card about a tenth of a second. A driver gives up if it takes much longer
    uint64_t           m_scene;
};

#endif // LR2_REFERENCE_H
