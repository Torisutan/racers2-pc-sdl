#ifndef LR2_VULKANGRAPH_H
#define LR2_VULKANGRAPH_H

// The passes of which a picture consists, and the images they draw into. It is put together once for each size of the picture: then it is known
// what has to wait for what, and which images are never needed at the same time, so that they can lie in the same memory. Port only, for a device
// with VULKAN_MODERN.
#include "VulkanDevice.h"
#include <functional>
#include <stdint.h>
#include <vector>

// What a pass does with an image. The graph takes it into the layout next to it.
enum eGraphUse {
    GRAPH_COLOUR,               // draws into it                VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL
    GRAPH_DEPTH,                // draws with it as depth       VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL
    GRAPH_DEPTH_TEST,           // only compares with it        VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL
    GRAPH_SAMPLED,              // reads it in a shader         VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL
    GRAPH_STORAGE,              // a compute shader reads and writes it     VK_IMAGE_LAYOUT_GENERAL
    GRAPH_COPY_FROM,            //                              VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
    GRAPH_COPY_TO,              //                              VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
    NUM_GRAPH_USES
};

// Something that needs memory from one pass to another.
struct sGraphPlace {
    uint64_t size, alignment;
    int      first, last;       // passes
    uint64_t offset;            // is found out
};
// Finds places so that nothing overlaps that is needed at the same time. Returns how much memory that takes.
uint64_t PlaceInMemory(std::vector<sGraphPlace> &places);

struct cVulkanGraph {
    explicit cVulkanGraph(cVulkanDevice &device);
    void Stop();                // everything is gone, also the passes. The graphics card must not use it any more

    // ---- putting it together, after Stop
    // What is in it is only kept from the first to the last pass that uses it.
    int  AddImage(const char *name, VkFormat format, int width, int height);
    // It stays as it is until the next picture, and is ready for `after` when all passes are done.
    int  AddLasting(const char *name, VkFormat format, int width, int height, eGraphUse after);
    struct sUse { int image; eGraphUse use; };
    // In the order they are drawn. Each image once. `name` has to stay: it is not copied
    void AddPass(const char *name, const std::vector<sUse> &uses, std::function<void(VkCommandBuffer)> draw);
    // From now on each of two lasting images stands for the other, in all passes. What is in them goes along. Both must be ready for the same `after`.
    void Swap(int a, int b);
    void WillSwap(int a, int b) { m_images[(size_t)a].twin = b; m_images[(size_t)b].twin = a; }        // to be said before Make
    int  Make();                // 0 = failed, all is gone

    // ---- drawing
    void Run(VkCommandBuffer commands);
    void ReadTimes();           // for "/times": what the passes took. The graphics card must be done with them
    int  IsMade() const { return m_memory != VK_NULL_HANDLE; }
    VkDeviceSize GetTaken() const { return m_memory != VK_NULL_HANDLE ? m_size : 0; }      // bytes of all images
    VkImage     GetImage(int image) const { return m_images[(size_t)image].image; }
    VkImageView GetView(int image) const { return m_images[(size_t)image].view; }       // none if it is only copied
    VkImageView GetDepthView(int image) const { return m_images[(size_t)image].depthView; }     // to sample it, none if nobody does

private:
    struct sImage {
        const char *name;
        VkFormat    format;
        int         width, height;
        int         lasting;
        eGraphUse   after;
        VkImage     image;
        VkImageView view, depthView;
        int         twin;           // the one it swaps with, -1 = none
    };
    // What has to be done and seen before a pass, or after the last.
    struct sWaits {
        std::vector<VkImageMemoryBarrier2> images;
        std::vector<int>                   first;       // which of them are the first of their image in a picture
        VkMemoryBarrier2                   memory;      // first of all, for others that had the same memory before; no stage = none
    };
    struct sPass {
        const char       *name;
        std::vector<sUse> uses;
        std::function<void(VkCommandBuffer)> draw;
        sWaits            before;
    };
    int  MakeImages();
    void FindWaits(const std::vector<sGraphPlace> &places);
    void Wait(VkCommandBuffer commands, const sWaits &waits) const;

    cVulkanDevice      &m_device;
    std::vector<sImage> m_images;
    std::vector<sPass>  m_passes;
    sWaits              m_after;
    VkDeviceMemory      m_memory;       // of all images
    VkDeviceSize        m_size;
    int                 m_new;          // not drawn yet: there is nothing in the lasting images
    VkQueryPool         m_queries;      // only with "/times": before and after each pass
    int                 m_timed;        // there is something in it that was not read
};

#endif // LR2_VULKANGRAPH_H
