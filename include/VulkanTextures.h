#ifndef LR2_VULKANTEXTURES_H
#define LR2_VULKANTEXTURES_H

// All textures of the game in one table, so that a shader can take any of them by its place there and nothing has to be set between two
// drawings. Port only, for a device with VULKAN_MODERN.
//
// The set: binding 0 flat textures, binding 1 cubes, binding 2 the samplers, for each way a texture goes on: down * 3 + right
// (cShaderRenderer::UseTexture). A place is either a flat texture or a cube. The colours are read as linear light, alpha as it is.
#include "VulkanMemory.h"
#include <vector>

struct cVulkanTextures {
    enum { PLACES = 2048, WHITE = 0, WHITE_CUBE = 1, NUM_SAMPLERS = 9 };

    cVulkanTextures(cVulkanDevice &device, cVulkanSender &sender);
    int  Start(int textures);           // so many numbers. 0 = failed
    void Stop();                        // nothing may be in use by the graphics card any more

    // `picture`: the one that is being drawn. What it or one before uses is only deleted when it is done.
    // Without memory it stays white. `blueFirst`: its bytes are blue, green, red, alpha, else red, green, blue, alpha.
    void Make(int number, int width, int height, int levels, int sides, uint64_t picture, int blueFirst = 0);
    void Delete(int number, uint64_t picture);
    void DeleteOld(uint64_t done);      // so many pictures are done

    VkImage GetImage(int number) const { return m_textures[(size_t)number].image; }                 // VK_NULL_HANDLE = there is none
    // An image that a pass has drawn, for the shaders of later ones. -1 = there is no place left. Nothing may use it any more when it is removed.
    int  AddView(VkImageView view);
    void RemoveView(int place) { if (place >= 0) m_free.push_back(place); }

    int     GetPlace(int number, int cube) const;       // white if there is none, or it is of the other kind. number -1 = white

    VkDescriptorSetLayout m_layout;
    VkDescriptorSet       m_set;

    void TellMemory() const;                                    // for "/times"

private:
    struct sTexture {
        VkImage     image;
        VkImageView view;
        sVulkanPart memory;
        int         place, sides;

        sTexture() : image(VK_NULL_HANDLE), view(VK_NULL_HANDLE), place(-1), sides(1) {}
    };
    struct sOld { uint64_t picture; sTexture texture; };

    int  MakeSet();
    void PutView(int place, VkImageView view, int cube, VkImageLayout layout);
    int  MakeOne(int width, int height, int levels, int sides, int blueFirst, sTexture &made);
    void DeleteOne(sTexture &texture);

    cVulkanDevice        &m_device;
    cVulkanSender        &m_sender;
    cVulkanMemory         m_memory;
    VkSampler             m_samplers[NUM_SAMPLERS];
    VkDescriptorPool      m_pool;
    std::vector<sTexture> m_textures;
    sTexture              m_white[2];           // flat, cube
    std::vector<sOld>     m_old;
    std::vector<int>      m_free;               // places
};

#endif // LR2_VULKANTEXTURES_H
