// VulkanMemory.cpp -- memory on the graphics card and the ways to it (VulkanMemory.h). Port only.
#include "VulkanMemory.h"
#include <algorithm>
#include <string.h>

static VkDeviceAddress FindAddress(const cVulkanDevice &device, VkBuffer buffer, VkBufferUsageFlags usage)
{
    VkBufferDeviceAddressInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
    info.buffer = buffer;
    return (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) ? vk.GetBufferDeviceAddress(device.m_device, &info) : 0;
}

// ---- blocks

cVulkanMemory::cVulkanMemory(cVulkanDevice &device, VkDeviceSize blockSize, VkBufferUsageFlags usage)
    : m_device(device), m_blockSize(blockSize), m_usage(usage), m_moreUsage(0)
{
}

void cVulkanMemory::Stop()
{
    for (const sBlock &block : m_blocks) {
        vk.DestroyBuffer(m_device.m_device, block.buffer, 0);
        vk.FreeMemory(m_device.m_device, block.memory, 0);
    }
    m_blocks.clear();
}

int cVulkanMemory::TakeFrom(int number, const VkMemoryRequirements &needs, sVulkanPart &part)
{
    sBlock &block = m_blocks[(size_t)number];
    for (size_t i = 0; i < block.gaps.size(); i++) {
        const sGap gap = block.gaps[i];
        const VkDeviceSize offset = (gap.offset + needs.alignment - 1) / needs.alignment * needs.alignment, before = offset - gap.offset;
        if (gap.size < before || gap.size - before < needs.size)
            continue;
        const sGap after = { offset + needs.size, gap.size - before - needs.size };
        if (before > 0) {
            block.gaps[i].size = before;
            if (after.size > 0)
                block.gaps.insert(block.gaps.begin() + (ptrdiff_t)i + 1, after);
        } else if (after.size > 0) {
            block.gaps[i] = after;
        } else {
            block.gaps.erase(block.gaps.begin() + (ptrdiff_t)i);
        }
        part.block = number;
        part.offset = offset;
        part.size = needs.size;
        return 1;
    }
    return 0;
}

// A block that has room for `needs`. Returns its number, -1 = there is no memory left.
int cVulkanMemory::AddBlock(const VkMemoryRequirements &needs)
{
    sBlock block = {};
    VkMemoryRequirements whole = needs;
    if (m_device.IsLost())
        return -1;
    for (const VkDeviceSize size : { m_blockSize, needs.size }) {       // the second if there is not that much, or if it needs more
        if (size < needs.size)
            continue;
        whole.size = size;
        if (m_usage) {
            VkBufferCreateInfo info = {};
            info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            info.size = size;
            info.usage = m_usage | m_moreUsage;
            info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            if (vk.CreateBuffer(m_device.m_device, &info, 0, &block.buffer) != VK_SUCCESS)
                return -1;
            vk.GetBufferMemoryRequirements(m_device.m_device, block.buffer, &whole);
        }
        const VkMemoryPropertyFlags writable = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if (m_device.Allocate(whole, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, m_usage ? writable : 0, block.memory, &block.type,
                              (m_usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) != 0) &&
            (!m_usage || vk.BindBufferMemory(m_device.m_device, block.buffer, block.memory, 0) == VK_SUCCESS)) {
            block.size = size;
            block.address = FindAddress(m_device, block.buffer, m_usage);
            void *place = 0;
            if (m_usage && (m_device.m_memory.memoryTypes[block.type].propertyFlags & writable) == writable &&
                vk.MapMemory(m_device.m_device, block.memory, 0, VK_WHOLE_SIZE, 0, &place) == VK_SUCCESS)
                block.data = (unsigned char *)place;        // until the memory is freed
            break;
        }
        vk.DestroyBuffer(m_device.m_device, block.buffer, 0);
        vk.FreeMemory(m_device.m_device, block.memory, 0);
        block.buffer = VK_NULL_HANDLE;
        block.memory = VK_NULL_HANDLE;
    }
    if (block.memory == VK_NULL_HANDLE)
        return -1;
    block.gaps.push_back({ 0, block.size });
    for (size_t i = 0; i < m_blocks.size(); i++)
        if (m_blocks[i].memory == VK_NULL_HANDLE) {
            m_blocks[i] = block;
            return (int)i;
        }
    m_blocks.push_back(block);
    return (int)m_blocks.size() - 1;
}

int cVulkanMemory::Take(const VkMemoryRequirements &needs, sVulkanPart &part)
{
    for (size_t i = 0; i < m_blocks.size(); i++)
        if (m_blocks[i].memory != VK_NULL_HANDLE && (needs.memoryTypeBits >> m_blocks[i].type & 1) && TakeFrom((int)i, needs, part))
            return 1;
    const int added = AddBlock(needs);
    return added >= 0 && TakeFrom(added, needs, part);
}

int cVulkanMemory::TakeForBuffer(VkDeviceSize size, sVulkanPart &part, VkDeviceSize alignment)
{
    VkMemoryRequirements needs = {};
    needs.size = (size + 15) & ~(VkDeviceSize)15;
    needs.alignment = alignment;
    needs.memoryTypeBits = ~0u;
    return Take(needs, part);
}

unsigned char *cVulkanMemory::GetData(const sVulkanPart &part) const
{
    unsigned char *const data = m_blocks[(size_t)part.block].data;
    return data ? data + part.offset : 0;
}

VkDeviceSize cVulkanMemory::GetTaken() const
{
    VkDeviceSize all = 0;
    for (const sBlock &block : m_blocks)
        all += block.size;
    return all;
}

VkDeviceSize cVulkanMemory::GetUsed() const
{
    VkDeviceSize all = GetTaken();
    for (const sBlock &block : m_blocks)
        for (const sGap &gap : block.gaps)
            all -= gap.size;
    return all;
}

void cVulkanMemory::Free(sVulkanPart &part)
{
    if (part.block < 0)
        return;
    sBlock &block = m_blocks[(size_t)part.block];
    size_t i = 0;
    while (i < block.gaps.size() && block.gaps[i].offset < part.offset)
        i++;
    block.gaps.insert(block.gaps.begin() + (ptrdiff_t)i, { part.offset, part.size });
    if (i + 1 < block.gaps.size() && block.gaps[i].offset + block.gaps[i].size == block.gaps[i + 1].offset) {
        block.gaps[i].size += block.gaps[i + 1].size;
        block.gaps.erase(block.gaps.begin() + (ptrdiff_t)i + 1);
    }
    if (i > 0 && block.gaps[i - 1].offset + block.gaps[i - 1].size == block.gaps[i].offset) {
        block.gaps[i - 1].size += block.gaps[i].size;
        block.gaps.erase(block.gaps.begin() + (ptrdiff_t)i);
    }
    part = sVulkanPart();
    if (block.gaps.size() == 1 && block.gaps[0].size == block.size) {       // nothing in it
        vk.DestroyBuffer(m_device.m_device, block.buffer, 0);
        vk.FreeMemory(m_device.m_device, block.memory, 0);
        block = sBlock();
    }
}

// ---- memory for both

int sVulkanMapped::Make(const cVulkanDevice &device, VkDeviceSize bytes, VkBufferUsageFlags usage, VkMemoryPropertyFlags wished)
{
    VkBufferCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = bytes;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkMemoryRequirements needs = {};
    void *place = 0;
    if (device.IsLost())
        return 0;
    if (vk.CreateBuffer(device.m_device, &info, 0, &buffer) != VK_SUCCESS) {
        buffer = VK_NULL_HANDLE;
        return 0;
    }
    vk.GetBufferMemoryRequirements(device.m_device, buffer, &needs);
    if (!device.Allocate(needs, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, wished, memory, 0,
                         (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) != 0) ||
        vk.BindBufferMemory(device.m_device, buffer, memory, 0) != VK_SUCCESS ||
        vk.MapMemory(device.m_device, memory, 0, VK_WHOLE_SIZE, 0, &place) != VK_SUCCESS) {
        Delete(device);
        return 0;
    }
    data = (unsigned char *)place;
    size = bytes;
    address = FindAddress(device, buffer, usage);
    return 1;
}

void sVulkanMapped::Delete(const cVulkanDevice &device)
{
    vk.DestroyBuffer(device.m_device, buffer, 0);
    vk.FreeMemory(device.m_device, memory, 0);      // that unmaps it as well
    *this = sVulkanMapped();
}

// ---- sending

cVulkanSender::cVulkanSender(cVulkanDevice &device, int anywhere) : m_device(device), m_anywhere(anywhere), m_turns(), m_turn(0), m_open(0), m_used(0)
{
}

int cVulkanSender::Start()
{
    for (sTurn &turn : m_turns)
        if (!m_device.MakeCommands(turn.pool, turn.commands, turn.done) || !turn.data.Make(m_device, SIZE, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 0))
            return 0;
    return 1;
}

void cVulkanSender::Stop()
{
    for (sTurn &turn : m_turns) {
        vk.DestroyFence(m_device.m_device, turn.done, 0);
        vk.DestroyCommandPool(m_device.m_device, turn.pool, 0);
        turn.data.Delete(m_device);
        turn = sTurn();
    }
    m_turn = m_open = 0;
    m_used = 0;
}

VkCommandBuffer cVulkanSender::Commands()
{
    const sTurn &turn = m_turns[m_turn];
    if (m_open || m_device.IsLost())
        return m_device.IsLost() ? VK_NULL_HANDLE : turn.commands;
    if (!m_device.BeginCommands(turn.pool, turn.commands, turn.done))
        return VK_NULL_HANDLE;
    m_open = 1;
    m_used = 0;
    return turn.commands;
}

void cVulkanSender::Send()
{
    if (!m_open)
        return;
    const sTurn &turn = m_turns[m_turn];
    VkMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
    VkPipelineStageFlags users = VK_PIPELINE_STAGE_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    if (m_anywhere) {
        barrier.dstAccessMask |= VK_ACCESS_SHADER_READ_BIT;
        users |= VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    }
    vk.CmdPipelineBarrier(turn.commands, VK_PIPELINE_STAGE_TRANSFER_BIT, users, 0, 1, &barrier, 0, 0, 0, 0);
    VkSubmitInfo submit = {};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &turn.commands;
    m_device.Submit(submit, turn.done);
    m_open = 0;
    m_turn = (m_turn + 1) % TURNS;
}

VkDeviceSize cVulkanSender::Room(VkDeviceSize wanted, VkDeviceSize least)
{
    if (Commands() == VK_NULL_HANDLE)
        return 0;
    const VkDeviceSize alignment = 256;         // more than any graphics card wishes for copying textures
    m_used = (m_used + alignment - 1) / alignment * alignment;
    if (m_used + least > SIZE) {
        Send();
        if (Commands() == VK_NULL_HANDLE)
            return 0;
    }
    return wanted < SIZE - m_used ? wanted : SIZE - m_used;
}

void cVulkanSender::ChangeSide(const sSide &side, VkImageLayout from, VkImageLayout to)
{
    const bool read = from == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    const VkAccessFlags copying = (read ? to : from) == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL ? VK_ACCESS_TRANSFER_READ_BIT : VK_ACCESS_TRANSFER_WRITE_BIT;
    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcAccessMask = read ? 0 : copying & VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = read ? copying : (VkAccessFlags)VK_ACCESS_SHADER_READ_BIT;
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = side.image;
    barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)side.level, 1, (uint32_t)side.side, 1 };
    vk.CmdPipelineBarrier(Commands(), read ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT,
                          read ? VK_PIPELINE_STAGE_TRANSFER_BIT : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, 0, 0, 0, 1, &barrier);
}

void cVulkanSender::NewImage(VkImage image, int levels, int sides)
{
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return;
    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, (uint32_t)levels, 0, (uint32_t)sides };
    vk.CmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, 0, 0, 0, 1, &barrier);
}

void cVulkanSender::SendImage(VkImage image, int side, int level, int width, int height, const unsigned char *pixels)
{
    const VkDeviceSize row = (VkDeviceSize)width * 4;
    const sSide whole = { image, side, level, width, height };
    if (row > SIZE || Commands() == VK_NULL_HANDLE)
        return;
    ChangeSide(whole, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    for (int y = 0; y < height;) {              // in several parts if there is not enough room
        const int rows = (int)(Room(row * (VkDeviceSize)(height - y), row) / row);
        if (rows == 0)
            return;
        const VkDeviceSize size = row * (VkDeviceSize)rows;
        memcpy(m_turns[m_turn].data.data + m_used, pixels, (size_t)size);
        VkBufferImageCopy copy = {};
        copy.bufferOffset = m_used;
        copy.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)level, (uint32_t)side, 1 };
        copy.imageOffset = { 0, y, 0 };
        copy.imageExtent = { (uint32_t)width, (uint32_t)rows, 1 };
        vk.CmdCopyBufferToImage(m_turns[m_turn].commands, m_turns[m_turn].data.buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        m_used += size;
        pixels += size;
        y += rows;
    }
    ChangeSide(whole, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void cVulkanSender::SendParts(VkImage image, int width, int height, const std::vector<sPart> &parts, size_t row)
{
    const size_t line = (size_t)width * 4, size = line * (size_t)height, most = std::max<size_t>(SIZE / 4 / size, 1);
    const sSide whole = { image, 0, 0, width, height };
    std::vector<VkBufferImageCopy> copies;
    for (size_t first = 0; first < parts.size(); first += most) {
        const size_t count = std::min(parts.size() - first, most);
        if (Room(size * count, size * count) < size * count)
            return;
        copies.assign(count, {});
        for (size_t i = 0; i < count; i++) {
            const sPart &part = parts[first + i];
            for (size_t y = 0; y < (size_t)height; y++)
                memcpy(m_turns[m_turn].data.data + m_used + y * line, part.pixels + y * row, line);
            copies[i].bufferOffset = m_used;
            copies[i].imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
            copies[i].imageOffset = { part.x, part.y, 0 };
            copies[i].imageExtent = { (uint32_t)width, (uint32_t)height, 1 };
            m_used += size;
        }
        ChangeSide(whole, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        vk.CmdCopyBufferToImage(Commands(), m_turns[m_turn].data.buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, (uint32_t)count, copies.data());
        ChangeSide(whole, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
}

void cVulkanSender::CopyImage(const sSide &from, const sSide &to)
{
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return;
    VkImageBlit copy = {};
    copy.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)from.level, (uint32_t)from.side, 1 };
    copy.srcOffsets[1] = { from.width, from.height, 1 };
    copy.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)to.level, (uint32_t)to.side, 1 };
    copy.dstOffsets[1] = { to.width, to.height, 1 };
    ChangeSide(from, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    ChangeSide(to, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vk.CmdBlitImage(commands, from.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy, VK_FILTER_NEAREST);
    ChangeSide(from, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    ChangeSide(to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

// Straight into the memory if possible. Thousands of small copies cost the driver of the Raspberry Pi 4 0.1 s when it tidies up after them, seconds later in a race.
void cVulkanSender::SendBuffer(const cVulkanMemory &memory, const sVulkanPart &part, const void *data, VkDeviceSize size)
{
    if (unsigned char *const direct = memory.GetData(part)) {
        memcpy(direct, data, (size_t)size);
        return;
    }
    const VkBuffer buffer = memory.GetBuffer(part);
    VkDeviceSize offset = part.offset;
    const unsigned char *from = (const unsigned char *)data;
    while (size > 0) {
        const VkDeviceSize now = Room(size, 1);
        if (now == 0)
            return;
        memcpy(m_turns[m_turn].data.data + m_used, from, (size_t)now);
        const VkBufferCopy copy = { m_used, offset, now };
        vk.CmdCopyBuffer(m_turns[m_turn].commands, m_turns[m_turn].data.buffer, buffer, 1, &copy);
        m_used += now;
        from += now;
        offset += now;
        size -= now;
    }
}

// ---- what changes with every picture

VkDeviceSize cVulkanStream::GetTaken() const
{
    VkDeviceSize all = 0;
    for (const std::vector<sVulkanMapped> &buffers : m_buffers)
        for (const sVulkanMapped &buffer : buffers)
            all += buffer.size;
    return all;
}

void cVulkanStream::Stop()
{
    for (std::vector<sVulkanMapped> &buffers : m_buffers) {
        for (sVulkanMapped &buffer : buffers)
            buffer.Delete(m_device);
        buffers.clear();
    }
    Begin(0);
}

void cVulkanStream::Begin(int turn)
{
    m_turn = turn;
    m_buffer = 0;
    m_used = 0;
}

void *cVulkanStream::Take(VkDeviceSize size, VkDeviceSize alignment, sPlace &place)
{
    std::vector<sVulkanMapped> &buffers = m_buffers[m_turn];
    m_used = (m_used + alignment - 1) / alignment * alignment;
    while (m_buffer < buffers.size() && m_used + size > buffers[m_buffer].size) {
        m_buffer++;
        m_used = 0;
    }
    if (m_buffer == buffers.size()) {
        sVulkanMapped more;
        if (!more.Make(m_device, size > SIZE ? size : (VkDeviceSize)SIZE,
                       VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | m_usage | m_moreUsage,
                       VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
            return 0;
        buffers.push_back(more);
    }
    place.buffer = buffers[m_buffer].buffer;
    place.offset = m_used;
    place.address = buffers[m_buffer].address ? buffers[m_buffer].address + m_used : 0;
    m_used += size;
    return buffers[m_buffer].data + place.offset;
}
