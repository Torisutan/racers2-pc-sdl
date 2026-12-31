#ifndef LR2_SOFTRAYS_H
#define LR2_SOFTRAYS_H

// The world as trees of boxes, in which ordinary shaders follow rays (follow.glsl), for graphics cards that cannot do it by themselves. Port only, for a device with VULKAN_MODERN.
//
// What does not change has a tree that lies on the graphics card. The tree of what bends or moves inside itself is adapted and sent with each picture. What scatters is left out.
#include "RayTree.h"
#include "VulkanRays.h"

struct cSoftRays : cRayScene {
    cSoftRays(cVulkanDevice &device, cVulkanSender &sender);
    void Stop();                        // nothing may be in use by the graphics card any more
    void Begin(uint64_t picture, uint64_t done);        // each picture first, as cVulkanObjects::Begin
    int  Lacks(const sRayMesh &mesh) override;
    void Add(const sRayMesh &mesh, const float (&world)[4][3], uint32_t object, eRayKind kind, eRaySides sides) override;
    VkDeviceAddress Finish(cVulkanStream &stream) override;
    void TellMemory() const;            // for "/times"

    int m_numThings, m_numMeshes, m_numBuilt, m_numAdapted;     // of the last picture that had something

private:
    enum { NOTHING = -1 };
    struct sMesh {
        size_t          points, order;
        unsigned        pointsRevision, orderRevision;
        uint32_t        count;
        cRayTree        tree;           // empty if it lies on the graphics card
        sRayBox         box;
        sVulkanPart     part;
        VkDeviceAddress nodes, triangleData;    // of this picture
        uint64_t        used, sent;
        int             changes;        // how often it was changed
        int             next;           // the next with the same points, NOTHING = none
        int             isFree;
    };
    struct sThing {                     // sSoftThing in follow.glsl
        float           toThing[4][3];
        VkDeviceAddress nodes, triangles;
        uint32_t        first, kind;
    };
    struct sPlaced { int mesh; sRayBox box; sThing thing; };
    struct sOld { uint64_t picture; sVulkanPart part; };

    int  Find(const sRayMesh &mesh, int &old) const;       // `old`: another state of it that this picture does not use. Both NOTHING = there is none
    int  Update(const sRayMesh &mesh);
    void Retire(sVulkanPart &part);
    void Drop(int number);
    int  Place(sMesh &mesh, cVulkanStream &stream);

    cVulkanSender          &m_sender;
    cVulkanMemory           m_memory;
    std::vector<sMesh>      m_meshes;
    cSystemVector<int>      m_first;            // for each buffer of points the first in m_meshes
    cSystemVector<sPlaced>  m_placed;
    cSystemVector<sOld>     m_old;
    uint64_t                m_picture;
};

#endif // LR2_SOFTRAYS_H
