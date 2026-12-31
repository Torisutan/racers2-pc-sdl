// VulkanRays.cpp -- structures for rays through the world (VulkanRays.h). Port only.
#include "VulkanRays.h"
#include "Log.h"
#include "PlatformThread.h"
#include "Times.h"
#include <algorithm>
#include <string.h>

enum { ANEW_AFTER = 32 };                       // so many times a structure is adapted before it is built anew
enum { FORGET_AFTER = 120 };                    // pictures without something until its structure is gone
static const VkDeviceSize MOST_SCRATCH = 16 << 20;      // for what is built at once, if one alone does not need more

cVulkanRays::cVulkanRays(cVulkanDevice &device)
    : m_numThings(0), m_numMeshes(0), m_numBuilt(0), m_numAdapted(0), m_size(0), m_device(device),
      m_memory(device, 8 << 20, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT),
      m_scratchAlignment(256), m_queries(VK_NULL_HANDLE), m_thread(0), m_picture(0), m_done(0), m_turn(0), m_numScenes(0)
{
}

int cVulkanRays::Start()
{
    VkPhysicalDeviceAccelerationStructurePropertiesKHR structures = {};
    structures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
    VkPhysicalDeviceProperties2 properties = {};
    properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties.pNext = &structures;
    vk.GetPhysicalDeviceProperties2(m_device.m_card, &properties);
    m_scratchAlignment = std::max<VkDeviceSize>(structures.minAccelerationStructureScratchOffsetAlignment, 256);
    m_first.assign(MAX_MESHES, NOTHING);
    m_freeQueries.clear();
    for (int i = 0; i < MOST_QUERIES; i++)
        m_freeQueries.push_back(i);
    VkQueryPoolCreateInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    info.queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR;
    info.queryCount = MOST_QUERIES;
    if (!m_device.Check(vk.CreateQueryPool(m_device.m_device, &info, 0, &m_queries), "vkCreateQueryPool"))
        return 0;
    m_thread = PlatformStartThread(WarmUpThread, this, "Rays", PRIORITY_NORMAL);        // without it the first pictures take longer
    return 1;
}

void cVulkanRays::Stop()
{
    if (m_device.m_device == VK_NULL_HANDLE || m_queries == VK_NULL_HANDLE)
        return;
    PlatformJoinThread(m_thread);
    m_thread = 0;
    for (sBottom &bottom : m_bottoms)
        Delete(bottom.structure);
    for (sOld &old : m_old)
        Delete(old.structure);
    for (cSystemVector<sTop> &tops : m_tops) {
        for (sTop &top : tops)
            Delete(top.structure);
        tops.clear();
    }
    m_bottoms.clear();
    m_first.clear();
    m_old.clear();
    m_oldScratch.clear();
    m_jobs.clear();
    m_topJobs.clear();
    m_copies.clear();
    m_instances.clear();
    m_scratch = sVulkanPart();
    m_memory.Stop();
    vk.DestroyQueryPool(m_device.m_device, m_queries, 0);
    m_queries = VK_NULL_HANDLE;
    m_size = 0;
}

// ---- structures

int cVulkanRays::MakeStructure(VkAccelerationStructureTypeKHR type, VkDeviceSize size, sStructure &structure)
{
    structure = { VK_NULL_HANDLE, sVulkanPart(), 0 };
    if (m_device.IsLost() || !m_memory.TakeForBuffer(size, structure.part, 256))
        return 0;
    VkAccelerationStructureCreateInfoKHR info = {};
    info.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
    info.buffer = m_memory.GetBuffer(structure.part);
    info.offset = structure.part.offset;
    info.size = size;
    info.type = type;
    if (!m_device.Check(vk.CreateAccelerationStructureKHR(m_device.m_device, &info, 0, &structure.handle), "vkCreateAccelerationStructureKHR")) {
        structure.handle = VK_NULL_HANDLE;
        m_memory.Free(structure.part);
        return 0;
    }
    VkAccelerationStructureDeviceAddressInfoKHR address = {};
    address.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR;
    address.accelerationStructure = structure.handle;
    structure.address = vk.GetAccelerationStructureDeviceAddressKHR(m_device.m_device, &address);
    m_size += structure.part.size;
    return 1;
}

void cVulkanRays::Delete(sStructure &structure)
{
    vk.DestroyAccelerationStructureKHR(m_device.m_device, structure.handle, 0);
    m_size -= structure.part.size;
    m_memory.Free(structure.part);
    structure = { VK_NULL_HANDLE, sVulkanPart(), 0 };
}

void cVulkanRays::Retire(sStructure &structure)
{
    if (structure.handle != VK_NULL_HANDLE)
        m_old.push_back({ m_picture, structure });
    structure = { VK_NULL_HANDLE, sVulkanPart(), 0 };
}

void cVulkanRays::Drop(int number)
{
    sBottom &bottom = m_bottoms[(size_t)number];
    int *link = &m_first[bottom.points];
    while (*link != number)
        link = &m_bottoms[(size_t)*link].next;
    *link = bottom.next;
    if (bottom.query != NOTHING)
        m_freeQueries.push_back(bottom.query);
    Retire(bottom.structure);
    bottom.isFree = 1;
}

void cVulkanRays::Begin(uint64_t picture, int turn, uint64_t done)
{
    m_picture = picture;
    m_done = done;
    m_turn = turn;
    m_numScenes = 0;
    size_t left = 0;
    for (sOld &old : m_old) {
        if (old.picture > done)
            m_old[left++] = old;
        else
            Delete(old.structure);
    }
    m_old.resize(left);
    left = 0;
    for (sOldScratch &old : m_oldScratch) {
        if (old.picture > done)
            m_oldScratch[left++] = old;
        else
            m_memory.Free(old.part);
    }
    m_oldScratch.resize(left);
    m_jobs.clear();
    m_topJobs.clear();
    m_geometries.clear();
    m_ranges.clear();
    m_copies.clear();
    m_instances.clear();
    m_things.clear();
    m_thingsPlace = 0;
    m_numBuilt = m_numAdapted = m_numThings = 0;
}

// ---- meshes

int cVulkanRays::AddJob(int number, const sRayMesh &mesh, bool adapt)
{
    sBottom &bottom = m_bottoms[(size_t)number];
    sJob job = {};
    job.bottom = number;
    VkAccelerationStructureGeometryKHR geometry = {};
    geometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geometry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
    VkAccelerationStructureGeometryTrianglesDataKHR &triangles = geometry.geometry.triangles;
    triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
    triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
    triangles.vertexData.deviceAddress = mesh.places;
    triangles.vertexStride = mesh.size;
    triangles.maxVertex = mesh.numPoints - 1;
    triangles.indexType = mesh.type;
    triangles.indexData.deviceAddress = mesh.list;
    job.build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    job.build.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    job.build.flags = bottom.changes > 0 ? VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR :
                                           VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR;
    job.build.mode = adapt ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    job.first = m_geometries.size();
    m_most.clear();
    const size_t numParts = mesh.parts ? mesh.numParts : 1;
    uint32_t start = 0;
    for (size_t i = 0; i < numParts; i++) {
        const uint32_t count = mesh.parts ? mesh.parts[i] : mesh.count;
        m_geometries.push_back(geometry);
        m_ranges.push_back({ count / 3, start * (mesh.type == VK_INDEX_TYPE_UINT32 ? 4u : 2u), 0, 0 });
        m_most.push_back(count / 3);
        start += count;
    }
    job.build.geometryCount = (uint32_t)numParts;
    if (bottom.structure.handle == VK_NULL_HANDLE) {
        job.build.pGeometries = &m_geometries[job.first];
        VkAccelerationStructureBuildSizesInfoKHR sizes = {};
        sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
        vk.GetAccelerationStructureBuildSizesKHR(m_device.m_device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &job.build, m_most.data(), &sizes);
        if (!MakeStructure(job.build.type, sizes.accelerationStructureSize, bottom.structure))
            return 0;
        bottom.scratchBuild = sizes.buildScratchSize;
        bottom.scratchAdapt = sizes.updateScratchSize;
    }
    job.build.srcAccelerationStructure = adapt ? bottom.structure.handle : VK_NULL_HANDLE;
    job.build.dstAccelerationStructure = bottom.structure.handle;
    job.scratch = adapt ? bottom.scratchAdapt : bottom.scratchBuild;
    if (bottom.changes == 0 && bottom.query == NOTHING && !m_freeQueries.empty()) {
        bottom.query = m_freeQueries.back();
        m_freeQueries.pop_back();
    }
    bottom.pointsRevision = mesh.pointsRevision;
    bottom.orderRevision = mesh.orderRevision;
    bottom.built = m_picture;
    m_jobs.push_back(job);
    (adapt ? m_numAdapted : m_numBuilt)++;
    return 1;
}

// It has other points than the last time.
int cVulkanRays::Change(int number, const sRayMesh &mesh)
{
    sBottom &bottom = m_bottoms[(size_t)number];
    if (bottom.changes == 0) {              // it was made to stay
        Retire(bottom.structure);
        if (bottom.query != NOTHING)
            m_freeQueries.push_back(bottom.query);
        bottom.query = NOTHING;
    }
    const bool adapt = bottom.structure.handle != VK_NULL_HANDLE && bottom.changes % ANEW_AFTER != 0 && !mesh.scatters && bottom.orderRevision == mesh.orderRevision;
    bottom.changes++;
    return AddJob(number, mesh, adapt);
}

int cVulkanRays::Find(const sRayMesh &mesh)
{
    int old = NOTHING;
    for (int i = m_first[mesh.points]; i != NOTHING; i = m_bottoms[(size_t)i].next) {
        const sBottom &bottom = m_bottoms[(size_t)i];
        if (bottom.order != mesh.order || bottom.count != mesh.count)
            continue;
        if (bottom.pointsRevision == mesh.pointsRevision && bottom.orderRevision == mesh.orderRevision)
            return i;
        if (bottom.used != m_picture)       // else this picture has it twice, once before and once after a change
            old = i;
    }
    if (old != NOTHING)
        return Change(old, mesh) ? old : NOTHING;
    size_t place = 0;
    while (place < m_bottoms.size() && !m_bottoms[place].isFree)
        place++;
    if (place == m_bottoms.size())
        m_bottoms.push_back(sBottom());
    sBottom &bottom = m_bottoms[place];
    bottom = sBottom();
    bottom.points = mesh.points;
    bottom.order = mesh.order;
    bottom.count = mesh.count;
    bottom.query = NOTHING;
    bottom.used = m_picture;
    bottom.next = m_first[mesh.points];
    m_first[mesh.points] = (int)place;
    if (AddJob((int)place, mesh, false))
        return (int)place;
    Drop((int)place);
    return NOTHING;
}

void cRayScene::AddThings(const sRayMesh &mesh, uint32_t object)
{
    VkDeviceAddress order = mesh.list;
    for (size_t i = 0; i < (mesh.parts ? mesh.numParts : 1); i++) {
        m_things.push_back({ order, object + (uint32_t)i, mesh.type == VK_INDEX_TYPE_UINT32 ? 1u : 0u, mesh.each, 0 });
        order += mesh.parts ? (VkDeviceAddress)mesh.parts[i] * (mesh.type == VK_INDEX_TYPE_UINT32 ? 4 : 2) : 0;
    }
}

int cRayScene::SendThings(cVulkanStream &stream)
{
    cVulkanStream::sPlace place = {};
    const size_t size = std::max<size_t>(m_things.size(), 1) * sizeof(sRayThing);
    void *const room = stream.Take(size, 16, place);
    if (room == 0)
        return 0;
    if (!m_things.empty())
        memcpy(room, m_things.data(), size);
    m_things.clear();
    m_thingsPlace = place.address;
    return 1;
}

void cVulkanRays::Add(const sRayMesh &mesh, const float (&world)[4][3], uint32_t object, eRayKind kind, eRaySides sides)
{
    if (mesh.count < 3 || mesh.numPoints == 0 || mesh.points >= MAX_MESHES || mesh.places == 0 || mesh.list == 0)
        return;
    const int number = Find(mesh);
    if (number == NOTHING)
        return;
    sBottom &bottom = m_bottoms[(size_t)number];
    bottom.used = m_picture;
    VkAccelerationStructureInstanceKHR instance = {};
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 4; i++)
            instance.transform.matrix[row][i] = world[i][row];
    instance.instanceCustomIndex = (uint32_t)m_things.size() & 0xffffffu;
    AddThings(mesh, object);
    instance.mask = (uint32_t)kind & 0xffu;
    // Unlike what is drawn, a mirrored thing keeps its sides.
    const float mirrored = world[0][0] * (world[1][1] * world[2][2] - world[1][2] * world[2][1]) - world[0][1] * (world[1][0] * world[2][2] - world[1][2] * world[2][0]) +
                           world[0][2] * (world[1][0] * world[2][1] - world[1][1] * world[2][0]);
    const VkGeometryInstanceFlagsKHR facing = sides == RAY_BOTH_SIDES ? VkGeometryInstanceFlagsKHR{ VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR } :
                            (sides == RAY_FRONT) == (mirrored < 0.0f) ? VkGeometryInstanceFlagsKHR{ VK_GEOMETRY_INSTANCE_TRIANGLE_FLIP_FACING_BIT_KHR } : VkGeometryInstanceFlagsKHR{ 0 };
    instance.flags = (facing |
                      (kind == RAY_SOLID ? VK_GEOMETRY_INSTANCE_FORCE_OPAQUE_BIT_KHR : VK_GEOMETRY_INSTANCE_FORCE_NO_OPAQUE_BIT_KHR)) & 0xffu;
    instance.accelerationStructureReference = (uint64_t)number;     // Pack may still move it
    m_instances.push_back(instance);
}

// What was built for good and is done says how small it can get. It moves there with this picture.
void cVulkanRays::Pack()
{
    for (sBottom &bottom : m_bottoms) {
        if (bottom.isFree || bottom.query == NOTHING || bottom.built > m_done)
            continue;
        uint64_t size = 0;
        const VkResult result = vk.GetQueryPoolResults(m_device.m_device, m_queries, (uint32_t)bottom.query, 1, sizeof(size), &size, sizeof(size), VK_QUERY_RESULT_64_BIT);
        m_freeQueries.push_back(bottom.query);
        bottom.query = NOTHING;
        sStructure packed;
        if (result != VK_SUCCESS || size == 0 || size >= bottom.structure.part.size || !MakeStructure(VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, size, packed))
            continue;
        m_copies.push_back({ bottom.structure.handle, packed.handle });
        Retire(bottom.structure);
        bottom.structure = packed;
    }
}

VkDeviceAddress cVulkanRays::Finish(cVulkanStream &stream)
{
    for (size_t i = 0; i < m_bottoms.size(); i++)
        if (!m_bottoms[i].isFree && m_bottoms[i].used + FORGET_AFTER < m_picture)
            Drop((int)i);
    if (m_numScenes == 0)
        Pack();
    m_numMeshes = (int)std::count_if(m_bottoms.begin(), m_bottoms.end(), [](const sBottom &bottom) { return !bottom.isFree; });
    m_numThings += (int)m_instances.size();
    for (VkAccelerationStructureInstanceKHR &instance : m_instances)
        instance.accelerationStructureReference = m_bottoms[(size_t)instance.accelerationStructureReference].structure.address;

    const uint32_t count = (uint32_t)m_instances.size();
    const size_t size = std::max<size_t>(count, 1) * sizeof(VkAccelerationStructureInstanceKHR);
    cVulkanStream::sPlace place = {};
    void *const room = stream.Take(size, 16, place);
    if (room == 0)
        return 0;
    if (count > 0)
        memcpy(room, m_instances.data(), size);
    m_instances.clear();
    if (!SendThings(stream))
        return 0;
    cSystemVector<sTop> &tops = m_tops[m_turn];
    if (m_numScenes == tops.size())
        tops.push_back({ { VK_NULL_HANDLE, sVulkanPart(), 0 }, 0 });
    sTop &top = tops[m_numScenes++];
    sJob job = {};
    job.bottom = NOTHING;
    job.first = m_geometries.size();
    VkAccelerationStructureGeometryKHR geometry = {};
    geometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
    geometry.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
    geometry.geometry.instances.data.deviceAddress = place.address;
    m_geometries.push_back(geometry);
    m_ranges.push_back({ count, 0, 0, 0 });
    job.build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    job.build.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
    job.build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
    job.build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    job.build.geometryCount = 1;
    job.build.pGeometries = &m_geometries[job.first];
    const uint32_t most = std::max(top.room, (count + 255) / 256 * 256);
    VkAccelerationStructureBuildSizesInfoKHR sizes = {};
    sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
    vk.GetAccelerationStructureBuildSizesKHR(m_device.m_device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &job.build, &most, &sizes);
    if (top.structure.handle == VK_NULL_HANDLE || most > top.room) {
        Retire(top.structure);
        top.room = 0;
        if (!MakeStructure(job.build.type, sizes.accelerationStructureSize, top.structure))
            return 0;
        top.room = most;
    }
    job.scratch = sizes.buildScratchSize;
    job.build.dstAccelerationStructure = top.structure.handle;
    m_topJobs.push_back(job);
    return top.structure.address;
}

// ---- on the graphics card

static void Wait(VkCommandBuffer commands, VkPipelineStageFlags2 before, VkAccessFlags2 written, VkPipelineStageFlags2 after, VkAccessFlags2 needed)
{
    VkMemoryBarrier2 barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = before;
    barrier.srcAccessMask = written;
    barrier.dstStageMask = after;
    barrier.dstAccessMask = needed;
    VkDependencyInfo order = {};
    order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    order.memoryBarrierCount = 1;
    order.pMemoryBarriers = &barrier;
    vk.CmdPipelineBarrier2(commands, &order);
}

static const VkPipelineStageFlags2 BUILDING = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
static const VkPipelineStageFlags2 LOOKING = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
static const VkAccessFlags2 READ = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR, WRITTEN = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;

void cVulkanRays::WarmUpThread(void *rays)
{
    static_cast<const cVulkanRays *>(rays)->WarmUp();
}

// A driver may make its own shaders for structures when the first of each kind is written into a command buffer: 0.45 s with that of Mesa for AMD, if
// it has not kept them. So all kinds are written once here, few and many triangles, and then thrown away: the graphics card never sees it.
// What fails is not reported: it comes again when it is needed.
void cVulkanRays::WarmUp() const
{
    const uint32_t MANY = 4096, MANY_THINGS = 1024, ORDER_SIZE = 3 * MANY * sizeof(uint16_t), NUM_POINTS = 1024;
    const VkDevice device = m_device.m_device;
    cVulkanMemory memory(m_device, 4 << 20, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
                                            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR);
    sVulkanPart input;
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer commands = VK_NULL_HANDLE;
    VkQueryPool queries = VK_NULL_HANDLE;
    VkCommandPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = m_device.m_family;
    VkQueryPoolCreateInfo queryInfo = {};
    queryInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    queryInfo.queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR;
    queryInfo.queryCount = 1;
    VkCommandBufferAllocateInfo bufferInfo = {};
    bufferInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    bufferInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    bufferInfo.commandBufferCount = 1;
    VkCommandBufferBeginInfo begin = {};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    int good = vk.CreateCommandPool(device, &poolInfo, 0, &pool) == VK_SUCCESS && vk.CreateQueryPool(device, &queryInfo, 0, &queries) == VK_SUCCESS;
    bufferInfo.commandPool = pool;
    good = good && vk.AllocateCommandBuffers(device, &bufferInfo, &commands) == VK_SUCCESS && vk.BeginCommandBuffer(commands, &begin) == VK_SUCCESS &&
           memory.TakeForBuffer(MANY_THINGS * sizeof(VkAccelerationStructureInstanceKHR), input, 256);
    cSystemVector<VkAccelerationStructureKHR> made;
    // Like AddJob and Finish: still, moving, adapted, and those over all
    for (int kind = 0; kind < 8 && good; kind++) {
        const int isMany = kind & 1, isTop = kind / 2 == 3, moves = kind / 2 == 1 || kind / 2 == 2, adapts = kind / 2 == 2;
        VkAccelerationStructureGeometryKHR geometry = {};
        geometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
        geometry.geometryType = isTop ? VK_GEOMETRY_TYPE_INSTANCES_KHR : VK_GEOMETRY_TYPE_TRIANGLES_KHR;
        if (isTop) {
            geometry.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
            geometry.geometry.instances.data.deviceAddress = memory.GetAddress(input);
        } else {
            VkAccelerationStructureGeometryTrianglesDataKHR &triangles = geometry.geometry.triangles;
            triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
            triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
            triangles.vertexData.deviceAddress = memory.GetAddress(input) + ORDER_SIZE;
            triangles.vertexStride = 3 * sizeof(float);
            triangles.maxVertex = NUM_POINTS - 1;
            triangles.indexType = VK_INDEX_TYPE_UINT16;
            triangles.indexData.deviceAddress = memory.GetAddress(input);
        }
        VkAccelerationStructureBuildGeometryInfoKHR build = {};
        build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
        build.type = isTop ? VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR : VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
        const VkBuildAccelerationStructureFlagsKHR still = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
        const VkBuildAccelerationStructureFlagsKHR moving = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
        build.flags = isTop ? still : moves ? moving : still | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR;
        build.mode = adapts ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
        build.geometryCount = 1;
        build.pGeometries = &geometry;
        const uint32_t count = isTop ? isMany ? MANY_THINGS : 1 : isMany ? MANY : 2;
        VkAccelerationStructureBuildSizesInfoKHR sizes = {};
        sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
        vk.GetAccelerationStructureBuildSizesKHR(device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &build, &count, &sizes);
        sVulkanPart scratch, room;
        VkAccelerationStructureKHR structure = VK_NULL_HANDLE;
        good = memory.TakeForBuffer(std::max(sizes.buildScratchSize, sizes.updateScratchSize), scratch, m_scratchAlignment) &&
               memory.TakeForBuffer(sizes.accelerationStructureSize, room, 256);
        if (!good)
            break;
        VkAccelerationStructureCreateInfoKHR info = {};
        info.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
        info.buffer = memory.GetBuffer(room);
        info.offset = room.offset;
        info.size = sizes.accelerationStructureSize;
        info.type = build.type;
        good = vk.CreateAccelerationStructureKHR(device, &info, 0, &structure) == VK_SUCCESS;
        if (!good)
            break;
        made.push_back(structure);
        build.srcAccelerationStructure = adapts ? structure : VK_NULL_HANDLE;
        build.dstAccelerationStructure = structure;
        build.scratchData.deviceAddress = memory.GetAddress(scratch);
        const VkAccelerationStructureBuildRangeInfoKHR range = { count, 0, 0, 0 };
        const VkAccelerationStructureBuildRangeInfoKHR *const ranges = &range;
        vk.CmdBuildAccelerationStructuresKHR(commands, 1, &build, &ranges);
    }
    if (good) {                                 // Pack
        VkCopyAccelerationStructureInfoKHR info = {};
        info.sType = VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR;
        info.src = made[0];
        info.dst = made[1];
        info.mode = VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR;
        Wait(commands, BUILDING, WRITTEN, BUILDING, READ | WRITTEN);
        vk.CmdCopyAccelerationStructureKHR(commands, &info);
        vk.CmdResetQueryPool(commands, queries, 0, 1);
        vk.CmdWriteAccelerationStructuresPropertiesKHR(commands, 1, &made[0], VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, queries, 0);
    }
    vk.DestroyCommandPool(device, pool, 0);     // with its buffer
    vk.DestroyQueryPool(device, queries, 0);
    for (const VkAccelerationStructureKHR structure : made)
        vk.DestroyAccelerationStructureKHR(device, structure, 0);
    memory.Stop();
    Log("The kinds of structures for rays are ready");
}

// As many at once as have room for what they work with.
void cVulkanRays::RunJobs(VkCommandBuffer commands, cSystemVector<sJob> &jobs)
{
    cSystemVector<VkAccelerationStructureBuildGeometryInfoKHR> builds;
    cSystemVector<const VkAccelerationStructureBuildRangeInfoKHR *> ranges;
    const VkDeviceSize alignment = m_scratchAlignment;
    const auto Round = [alignment](VkDeviceSize size) { return (size + alignment - 1) / alignment * alignment; };
    for (size_t first = 0; first < jobs.size();) {
        VkDeviceSize used = 0;
        builds.clear();
        ranges.clear();
        size_t i = first;
        for (; i < jobs.size() && (i == first || used + Round(jobs[i].scratch) <= m_scratch.size); i++) {
            sJob &job = jobs[i];
            job.build.pGeometries = &m_geometries[job.first];
            job.build.scratchData.deviceAddress = m_memory.GetAddress(m_scratch) + used;
            used += Round(job.scratch);
            builds.push_back(job.build);
            ranges.push_back(&m_ranges[job.first]);
        }
        Wait(commands, BUILDING, WRITTEN, BUILDING, READ | WRITTEN);
        vk.CmdBuildAccelerationStructuresKHR(commands, (uint32_t)builds.size(), builds.data(), ranges.data());
        first = i;
    }
}

void cVulkanRays::Build(VkCommandBuffer commands)
{
    if (m_topJobs.empty())
        return;
    cTimed timed("Structures for rays");
    VkDeviceSize all = 0, most = 0;
    for (const cSystemVector<sJob> *const jobs : { &m_jobs, &m_topJobs })
        for (const sJob &job : *jobs) {
            const VkDeviceSize size = (job.scratch + m_scratchAlignment - 1) / m_scratchAlignment * m_scratchAlignment;
            all += size;
            most = std::max(most, size);
        }
    const VkDeviceSize needed = std::max(most, std::min(all, MOST_SCRATCH));
    if (m_scratch.block < 0 || m_scratch.size < needed) {
        if (m_scratch.block >= 0)
            m_oldScratch.push_back({ m_picture, m_scratch });
        m_scratch = sVulkanPart();
        if (!m_memory.TakeForBuffer(needed, m_scratch, m_scratchAlignment)) {
            m_device.Check(VK_ERROR_OUT_OF_DEVICE_MEMORY, "memory to build structures for rays");
            return;
        }
    }
    // The points and indices have only just been sent, and rays of the last picture may still be on their way.
    Wait(commands, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT | LOOKING | BUILDING, VK_ACCESS_2_TRANSFER_WRITE_BIT | WRITTEN, BUILDING, VK_ACCESS_2_SHADER_READ_BIT | READ | WRITTEN);
    for (const sCopy &copy : m_copies) {
        VkCopyAccelerationStructureInfoKHR info = {};
        info.sType = VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR;
        info.src = copy.from;
        info.dst = copy.to;
        info.mode = VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR;
        vk.CmdCopyAccelerationStructureKHR(commands, &info);
    }
    RunJobs(commands, m_jobs);
    bool waited = false;
    for (const sJob &job : m_jobs) {
        const int query = m_bottoms[(size_t)job.bottom].query;
        if (query == NOTHING)
            continue;
        if (!waited)
            Wait(commands, BUILDING, WRITTEN, BUILDING, READ);
        waited = true;
        vk.CmdResetQueryPool(commands, m_queries, (uint32_t)query, 1);
        vk.CmdWriteAccelerationStructuresPropertiesKHR(commands, 1, &job.build.dstAccelerationStructure, VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, m_queries,
                                                       (uint32_t)query);
    }
    RunJobs(commands, m_topJobs);
    Wait(commands, BUILDING, WRITTEN, LOOKING, READ);
    m_jobs.clear();
    m_topJobs.clear();
    m_copies.clear();
}

void cVulkanRays::TellMemory() const
{
    Times_Memory("Structures for rays", m_memory.GetUsed(), m_memory.GetTaken());
}
