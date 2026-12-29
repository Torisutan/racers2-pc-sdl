#ifndef LR2_FSR_H
#define LR2_FSR_H

// AMD FidelityFX Super Resolution 3.1: smooth edges from many pictures, and from few drawn pixels to all of the screen (fsr.comp). The shaders are AMD's
// (third_party/fidelityfx), what surrounds them is ours. Port only, for a device with VULKAN_MODERN.
#include "ScreenRays.h"
#include "VulkanMemory.h"
#include <vector>

struct cFsr {
    explicit cFsr(cVulkanDevice &device);
    static int CanUse(const cVulkanDevice &device);     // whether the card has what the shaders need
    int  Start(VkDescriptorSetLayout textures);         // the table of textures. 0 = failed
    void Stop();                                        // nothing may be in use by the graphics card any more
    // The image all is drawn to, in the size of the screen. The same goes for this. What was seen before is forgotten.
    void SetOutput(VkImageView large);

    // What one camera sees.
    struct sView {
        VkRect2D    from, to;           // in the images of the world, and on the screen
        sScreenRays rays;
        float       jitter[2];          // so many pixels of the world this picture is moved right and down
        float       places;             // so many different jitters there are
        int         camera;             // in sLook::movements, -1 = there is nothing before it
    };
    struct sLook { VkDeviceAddress movements; int light, depth, moved; };       // the last three are places in the table of textures
    // Images for these views, before Draw. 0 = there is no memory for them
    int  Prepare(const std::vector<sView> &views);
    void Draw(VkCommandBuffer commands, VkDescriptorSet textures, const std::vector<sView> &views, const sLook &look);
    VkDeviceSize GetTaken() const { return m_memory.GetTaken(); }

private:
    enum { PASSES = 7, MAX_VIEWS = 4, MIPS = 6 };
    enum eImage {                       // two of the same are of this picture and of the one before, in turn
        ACCUMULATION, ACCUMULATION_2, LUMA, LUMA_2, HISTORY, HISTORY_2, UPSCALED, UPSCALED_2, BETWEEN, CHANGE, LOCKS, PYRAMID, FARTHEST, COUNTER, REACTIVE, INFO,
        MOVED, NEAREST, NEAREST_BEFORE, NUM_IMAGES
    };
    struct sImage {
        VkImage     image;
        VkImageView view, levels[MIPS];     // of all, and of each level of PYRAMID
        sVulkanPart memory;

        sImage() : image(VK_NULL_HANDLE), view(VK_NULL_HANDLE), levels() {}
    };
    struct sKept {                          // for each view
        int             width, height, largeWidth, largeHeight;     // 0 = there are no images
        sImage          images[NUM_IMAGES];
        VkDescriptorSet sets[2];
        int             isNew;              // nothing was ever written into the images
        int             odd;                // which of two is read
        float           number, places, jitter[2];          // so many pictures since something new began, and the last sView::places and jitter
    };
    int  MakeImages(sKept &kept, const sView &view);
    int  MakeImage(VkFormat format, int width, int height, int levels, sImage &made);
    void DeleteImages(sKept &kept);
    void FillSets(const sKept &kept, size_t number);
    void Clear(VkCommandBuffer commands, const sImage &image, const VkClearColorValue &colour) const;

    cVulkanDevice        &m_device;
    cVulkanMemory         m_memory;
    sVulkanMapped         m_values;         // for each view what the shaders get, only written by commands
    VkSampler             m_samplers[2];    // the nearest pixel, between four
    VkDescriptorSetLayout m_layout;
    VkDescriptorPool      m_pool;
    VkPipelineLayout      m_pipelineLayout;
    VkPipeline            m_pipelines[PASSES];
    VkImageView           m_large;
    sKept                 m_kept[MAX_VIEWS];
};

#endif // LR2_FSR_H
