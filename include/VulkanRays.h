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
    const uint32_t *parts;                          // it consists of so many indices each, one after the other: each part is an object of its own. 0 = it is one
    size_t          numParts;
    uint32_t        each;                           // sRayThing
    int             scatters;                       // its points move far apart, like drops of rain: adapting would make its structure slow
    const float    *corners;                        // the same for this program, see cRayScene::Lacks: x, y and z of each point without gaps, and numbers of points
    const uint32_t *triangles;
};

// For shaders (hit.glsl): what the custom index of an instance and the number of the geometry are together
struct sRayThing {
    VkDeviceAddress order;
    uint32_t        object, isWide;
    uint32_t        each, unused;                   // not 0: the triangles are of different objects, whose numbers stand so many words of four bytes after `order`
};

// Bits, for the rays to choose from.
enum eRayKind {
    RAY_SOLID = 1,      // nothing goes through
    RAY_HOLES = 2,      // the texture says where
    RAY_CLEAR = 4,      // it is mixed with what is behind it
    RAY_SKY   = 8,      // it lies around 0, 0, 0, for rays that meet nothing else
    RAY_FLAT  = 16      // smoke and the like, that turns to a camera: times 2 for each camera, below 256
};
enum { MOST_RAY_CAMERAS = 4 };

// Which side of the triangles a ray with gl_RayFlagsCullBackFacingTrianglesEXT goes through. Others meet both.
enum eRaySides { RAY_BOTH_SIDES, RAY_FRONT, RAY_BACK };

// All things of a scene, for rays: with structures of the graphics card, or with trees of our own (SoftRays.h).
struct cRayScene {
    enum { MAX_MESHES = 1 << 13 };

    virtual ~cRayScene() {}
    // Does Add want `corners` and `triangles` of this mesh? They cost time, so they need not be there otherwise.
    virtual int  Lacks(const sRayMesh &mesh) = 0;
    // One thing of the scene. `world`: rows, for vectors on the left. `object`: its number for the shaders, that of the first part
    virtual void Add(const sRayMesh &mesh, const float (&world)[4][3], uint32_t object, eRayKind kind, eRaySides sides) = 0;
    virtual VkDeviceAddress Finish(cVulkanStream &stream) = 0;              // the scene is complete. For shaders, 0 = failed
    VkDeviceAddress GetThings() const { return m_thingsPlace; }             // of what was finished last: sRayThing

protected:
    cRayScene() : m_thingsPlace(0) {}
    void AddThings(const sRayMesh &mesh, uint32_t object);                  // to m_things
    int  SendThings(cVulkanStream &stream);                                 // sets m_thingsPlace. 0 = failed

    cSystemVector<sRayThing> m_things;
    VkDeviceAddress          m_thingsPlace;
};

struct cVulkanRays : cRayScene {

    explicit cVulkanRays(cVulkanDevice &device);
    int  Start();                       // 0 = failed
    void Stop();                        // nothing may be in use by the graphics card any more

    void Begin(uint64_t picture, int turn, uint64_t done);      // each picture first, as cVulkanObjects::Begin
    int  Lacks(const sRayMesh &) override { return 0; }
    void Add(const sRayMesh &mesh, const float (&world)[4][3], uint32_t object, eRayKind kind, eRaySides sides) override;
    VkDeviceAddress Finish(cVulkanStream &stream) override;
    void Build(VkCommandBuffer commands);                       // all that was added, before the first ray of the picture

    // Of the last picture that had something, for "/times" and the like
    int      m_numThings, m_numMeshes, m_numBuilt, m_numAdapted;
    uint64_t m_size;                    // bytes of all structures

    void TellMemory() const;                                    // for "/times"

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
        size_t                                      first;      // in m_geometries and m_ranges
        VkAccelerationStructureBuildGeometryInfoKHR build;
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
    static void WarmUpThread(void *rays);
    void WarmUp() const;

    cVulkanDevice              &m_device;
    cVulkanMemory               m_memory;
    VkDeviceSize                m_scratchAlignment;
    sVulkanPart                 m_scratch;
    cSystemVector<sBottom>      m_bottoms;
    cSystemVector<int>          m_first;        // for each buffer of points the first in m_bottoms
    cSystemVector<sJob>         m_jobs, m_topJobs;
    cSystemVector<VkAccelerationStructureGeometryKHR>       m_geometries;
    cSystemVector<VkAccelerationStructureBuildRangeInfoKHR> m_ranges;
    cSystemVector<uint32_t>     m_most;         // room to ask with
    cSystemVector<sCopy>        m_copies;
    cSystemVector<sOld>         m_old;
    struct sOldScratch { uint64_t picture; sVulkanPart part; };
    cSystemVector<sOldScratch>  m_oldScratch;
    cSystemVector<sTop>         m_tops[TURNS];
    cSystemVector<VkAccelerationStructureInstanceKHR> m_instances;
    cSystemVector<int>          m_freeQueries;
    VkQueryPool                 m_queries;
    struct cPlatformThread     *m_thread;       // WarmUp
    uint64_t                    m_picture, m_done;
    int                         m_turn;
    size_t                      m_numScenes;    // of this picture
};

#endif // LR2_VULKANRAYS_H
