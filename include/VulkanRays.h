#ifndef LR2_VULKANRAYS_H
#define LR2_VULKANRAYS_H

// The world in the form in which the graphics card can follow rays through it: a structure for each mesh, and one over all of them for each scene. Port
// only, for a device with cVulkanDevice::m_hasRays.
//
// What does not change is built once, for fast rays, and packed afterwards. What bends or moves inside itself is built for fast building and then only
// adapted; every now and then it is built anew, as it gets slower with each change.
#include "SystemVector.h"
#include "VulkanMemory.h"

// Triangles on the graphics card.
struct sRayMesh {
    size_t          points, order;                  // numbers of the buffers, below cVulkanRays::MAX_MESHES
    unsigned        pointsRevision, orderRevision;
    uint32_t        count;                          // of indices, three for each triangle
    VkDeviceAddress places, list;                   // of the first vertex' place, and of the indices
    uint32_t        size, numPoints;                // `size`: from one vertex to the next, in bytes
    VkIndexType     type;
};

// Bits, for the rays to choose from.
enum eRayKind {
    RAY_SOLID = 1,      // nothing goes through
    RAY_HOLES = 2,      // the texture says where
    RAY_CLEAR = 4       // it is mixed with what is behind it
};

struct cVulkanRays {
    enum { MAX_MESHES = 1 << 13 };

    explicit cVulkanRays(cVulkanDevice &device);
    int  Start();                       // 0 = failed
    void Stop();                        // nothing may be in use by the graphics card any more

    void Begin(uint64_t picture, int turn, uint64_t done);      // each picture first, as cVulkanObjects::Begin
    // One thing of the scene. `world`: rows, for vectors on the left. `object`: its number for the shaders
    void Add(const sRayMesh &mesh, const float (&world)[4][3], uint32_t object, eRayKind kind);
    VkDeviceAddress Finish(cVulkanStream &stream);              // the scene is complete. For shaders, 0 = failed
    void Build(VkCommandBuffer commands);                       // all that was added, before the first ray of the picture

    // Of the last picture that had something, for "/times" and the like
    int      m_numThings, m_numMeshes, m_numBuilt, m_numAdapted;
    uint64_t m_size;                    // bytes of all structures

private:
    enum { TURNS = 2, NOTHING = -1, MOST_QUERIES = 1024 };
    struct sStructure {
        VkAccelerationStructureKHR handle;
        sVulkanPart                part;
        VkDeviceAddress            address;
    };
    struct sBottom {
        size_t     points, order;
        unsigned   pointsRevision, orderRevision;
        uint32_t   count;
        sStructure structure;
        VkDeviceSize scratchBuild, scratchAdapt;
        uint64_t   used, built;         // pictures
        int        changes;             // how often it was changed. 0 = it is packed
        int        query;               // where its packed size will be, NOTHING = nobody asks
        int        next;                // the next with the same points, NOTHING = none
        int        isFree;
    };
    struct sJob {
        VkAccelerationStructureGeometryKHR          geometry;
        VkAccelerationStructureBuildGeometryInfoKHR build;
        VkAccelerationStructureBuildRangeInfoKHR    range;
        VkDeviceSize                                scratch;
        int                                         bottom;
    };
    struct sCopy { VkAccelerationStructureKHR from, to; };
    struct sOld { uint64_t picture; sStructure structure; };
    struct sTop { sStructure structure; uint32_t room; };       // room: for so many instances

    int  Find(const sRayMesh &mesh);            // in m_bottoms, NOTHING = failed
    int  Change(int number, const sRayMesh &mesh);
    int  AddJob(int number, const sRayMesh &mesh, bool adapt);
    int  MakeStructure(VkAccelerationStructureTypeKHR type, VkDeviceSize size, sStructure &structure);
    void Retire(sStructure &structure);
    void Delete(sStructure &structure);
    void Drop(int number);                      // out of m_bottoms
    void Pack();
    void RunJobs(VkCommandBuffer commands, cSystemVector<sJob> &jobs);

    cVulkanDevice              &m_device;
    cVulkanMemory               m_memory;
    VkDeviceSize                m_scratchAlignment;
    sVulkanPart                 m_scratch;
    cSystemVector<sBottom>      m_bottoms;
    cSystemVector<int>          m_first;        // for each buffer of points the first in m_bottoms
    cSystemVector<sJob>         m_jobs, m_topJobs;
    cSystemVector<sCopy>        m_copies;
    cSystemVector<sOld>         m_old;
    struct sOldScratch { uint64_t picture; sVulkanPart part; };
    cSystemVector<sOldScratch>  m_oldScratch;
    cSystemVector<sTop>         m_tops[TURNS];
    cSystemVector<VkAccelerationStructureInstanceKHR> m_instances;
    cSystemVector<int>          m_freeQueries;
    VkQueryPool                 m_queries;
    uint64_t                    m_picture, m_done;
    int                         m_turn;
    size_t                      m_numScenes;    // of this picture
};

#endif // LR2_VULKANRAYS_H
