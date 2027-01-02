#ifndef LR2_VULKANMEMORY_H
#define LR2_VULKANMEMORY_H

// Memory for Vulkan. A driver allows only some thousand pieces and is slow in giving them, so textures, points and indices lie side by side
// in few large blocks. Port only.
#include "CardMemory.h"
#include "SystemVector.h"
#include "VulkanDevice.h"
#include <stdint.h>
#include <vector>

typedef sCardPart sVulkanPart;          // of one of the blocks

// Pieces on the graphics card, either for textures or for points and indices: the two must not lie side by side.
struct cVulkanMemory {
    cVulkanMemory(cVulkanDevice &device, VkDeviceSize blockSize, VkBufferUsageFlags usage);     // usage 0 = for textures
    void Stop();
    void SetMoreUsage(VkBufferUsageFlags usage) { m_moreUsage = usage; }     // before anything is taken

    int      Take(const VkMemoryRequirements &needs, sVulkanPart &part);     // 0 = there is none left
    int      TakeForBuffer(VkDeviceSize size, sVulkanPart &part, VkDeviceSize alignment = 16);
    void     Free(sVulkanPart &part);          // the graphics card must not use it any more
    VkDeviceSize GetTaken() const;             // of all blocks
    VkDeviceSize GetUsed() const;              // without the gaps
    unsigned char *GetData(const sVulkanPart &part) const;       // of points and indices: where this program can write to it, 0 = it cannot
    VkDeviceMemory GetMemory(const sVulkanPart &part) const { return m_blocks[(size_t)part.block].memory; }
    VkBuffer       GetBuffer(const sVulkanPart &part) const { return m_blocks[(size_t)part.block].buffer; }
    // For shaders, if `usage` has VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT.
    VkDeviceAddress GetAddress(const sVulkanPart &part) const { return m_blocks[(size_t)part.block].address + part.offset; }

private:
    struct sGap { VkDeviceSize offset, size; };
    struct sBlock {
        VkDeviceMemory    memory;       // VK_NULL_HANDLE = the place in m_blocks is free
        VkBuffer          buffer;       // over all of it
        VkDeviceSize      size;
        uint32_t          type;
        unsigned char    *data;         // 0 = only the graphics card can reach it
        VkDeviceAddress   address;      // 0 = it has none
        cSystemVector<sGap> gaps;         // in order, never two that touch
    };
    int  TakeFrom(int block, const VkMemoryRequirements &needs, sVulkanPart &part);
    int  AddBlock(const VkMemoryRequirements &needs);

    cVulkanDevice           &m_device;
    const VkDeviceSize       m_blockSize;
    VkBufferUsageFlags       m_usage, m_moreUsage;
    cSystemVector<sBlock>    m_blocks;
};

// A buffer that this program can write to.
struct sVulkanMapped {
    VkBuffer       buffer;
    VkDeviceMemory memory;
    unsigned char *data;
    VkDeviceSize   size;
    VkDeviceAddress address;        // for shaders, if `usage` has VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, else 0

    sVulkanMapped() : buffer(VK_NULL_HANDLE), memory(VK_NULL_HANDLE), data(0), size(0), address(0) {}
    int  Make(const cVulkanDevice &device, VkDeviceSize bytes, VkBufferUsageFlags usage, VkMemoryPropertyFlags wished);     // 0 = failed
    void Delete(const cVulkanDevice &device);
};

// Sends textures, points and indices to the graphics card. What is sent is there for everything that is drawn after the next Send.
struct cVulkanSender {
    // `anywhere`: every kind of shader may read it, else it is only drawn. Needs VULKAN_MODERN.
    explicit cVulkanSender(cVulkanDevice &device, int anywhere = 0);
    int  Start();               // 0 = failed
    void Stop();

    // All in SHADER_READ_ONLY_OPTIMAL before and after.
    void NewImage(VkImage image, int levels, int sides);        // it is undefined
    void SendImage(VkImage image, int side, int level, int width, int height, const unsigned char *pixels);        // four bytes each
    struct sPart {
        int x, y;
        const unsigned char *pixels;            // the first of it. The next line comes `row` bytes later
    };
    void SendParts(VkImage image, int width, int height, const std::vector<sPart> &parts, size_t row);      // the same for parts of the largest, all of one size
    struct sSide { VkImage image; int side, level, width, height; };
    void CopyImage(const sSide &from, const sSide &to);         // to the nearest pixels
    void SendBuffer(const cVulkanMemory &memory, const sVulkanPart &part, const void *data, VkDeviceSize size);     // nothing uses the part yet
    void Send();

private:
    enum { TURNS = 2, SIZE = 4 << 20 };         // one is filled while the graphics card reads the other
    struct sTurn {
        VkCommandPool   pool;
        VkCommandBuffer commands;
        VkFence         done;
        sVulkanMapped   data;
    };
    VkCommandBuffer Commands();
    VkDeviceSize    Room(VkDeviceSize wanted, VkDeviceSize least);     // so much can be put at m_used, at least `least`
    void ChangeSide(const sSide &side, VkImageLayout from, VkImageLayout to);

    cVulkanDevice &m_device;
    const int      m_anywhere;
    sTurn          m_turns[TURNS];
    int            m_turn;
    int            m_open;              // it has commands
    VkDeviceSize   m_used;              // of its data
};

// What changes with every picture: it is written straight into memory that the graphics card reads, and is gone after that picture.
struct cVulkanStream {
    // It is for vertices, indices and values, and for `usage` as well.
    explicit cVulkanStream(cVulkanDevice &device, VkBufferUsageFlags usage = 0) : m_device(device), m_usage(usage), m_moreUsage(0), m_turn(0), m_buffer(0), m_used(0) {}
    void Stop();
    void SetMoreUsage(VkBufferUsageFlags usage) { m_moreUsage = usage; }     // before anything is taken
    void Begin(int turn);       // the graphics card is done with what was put there in this turn before

    struct sPlace { VkBuffer buffer; VkDeviceSize offset; VkDeviceAddress address; };       // the last as in sVulkanMapped
    VkDeviceSize GetTaken() const;      // of all buffers
    void *Take(VkDeviceSize size, VkDeviceSize alignment, sPlace &place);       // 0 = there is no memory left

private:
    enum { TURNS = 2, SIZE = 2 << 20 };

    cVulkanDevice             &m_device;
    VkBufferUsageFlags         m_usage, m_moreUsage;
    std::vector<sVulkanMapped> m_buffers[TURNS];
    int                        m_turn;
    size_t                     m_buffer;        // the one that is filled
    VkDeviceSize               m_used;
};

#endif // LR2_VULKANMEMORY_H
