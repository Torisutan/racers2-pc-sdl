#ifndef LR2_VULKANOBJECTS_H
#define LR2_VULKANOBJECTS_H

// The objects of a scene on the graphics card: one table each for cameras, objects, materials and lights, vertices that shaders fetch by their
// address, and few commands that draw many objects at once. Port only, for a device with VULKAN_MODERN.
#include "Camera.h"
#include "Scene.h"
#include "SystemVector.h"
#include "VulkanTextures.h"

struct cVulkanObjects {
    cVulkanObjects(cVulkanDevice &device, cVulkanSender &sender, const cVulkanTextures &textures);
    int  Start(VkFormat colour, VkFormat depth);        // of the picture. 0 = failed
    void Stop();                        // nothing may be in use by the graphics card any more

    void Begin(uint64_t picture, int turn, uint64_t done);      // each picture first: its number, whose turn it is, so many are done

    // Vertices and indices that seldom change stay on the graphics card. `number`: of the buffer, below cBasicRenderer::MAX_BUFFERS.
    void KeepPoints(size_t number, cMemoryVertexBuffer &buffer);
    void KeepOrder(size_t number, const cMemoryPrimitiveBuffer &buffer);
    void ForgetPoints(size_t number) { Retire(m_keptPoints[number].part); }
    void ForgetOrder(size_t number) { Retire(m_keptOrders[number].part); }

    // To be drawn into this picture, after what was added before. `toPicture`: for each camera, from the world.
    void Add(const cScene &scene, const cSystemVector<sMatrix4> &toPicture);
    int  IsEmpty() const { return m_steps.empty(); }
    void Draw(VkCommandBuffer commands, int width, int height) const;   // while the picture is drawn into
    void Clear() { m_steps.clear(); }

    int  m_numDrawn, m_numCommands;     // of the last picture: objects, and commands for them

private:
    enum eShape { TRIANGLES, LINES, POINTS, NUM_SHAPES };
    struct sKept { sVulkanPart part; unsigned revision; };
    struct sOld { uint64_t picture; sVulkanPart part; };
    struct sOrder { VkBuffer buffer; uint32_t first; };         // indices, always 16 bits
    // One object. `way` has all that needs another command, and is what they are sorted by.
    struct sDraw {
        uint32_t way, object, first, count;

        bool operator<(const sDraw &other) const { return way != other.way ? way < other.way : object < other.object; }
    };
    struct sTables { VkDeviceAddress cameras, objects, materials, lights; };
    // Objects that are drawn at once, or something that is cleared.
    struct sStep {
        unsigned  clear;                // see sSceneClear, 0 = draw
        float     colour[4];
        uint32_t  way, count;
        VkBuffer  order;
        cVulkanStream::sPlace commands;
        sTables   tables;
        cRect     area;
    };

    int   MakePipelines(VkFormat colour, VkFormat depth);
    void  Retire(sVulkanPart &part);
    const sVulkanPart &Keep(sKept &kept, unsigned revision, const void *data, size_t size);
    VkDeviceAddress PlacePoints(const cScene &scene, const sSceneVertices &vertices);          // 0 = there is no memory left
    sOrder PlaceOrder(const cScene &scene, const sSceneIndices &indices);
    void  MakeList(ePrimitiveType type, const unsigned short *indices, size_t count);          // into m_list
    uint32_t AddMaterial(const sSceneItem &item, const sSceneModel &model);
    void  AddModel(const cScene &scene, const sSceneItem &item, const sSceneModel &model);
    void  AddSteps(const cScene &scene, const sTables &tables);        // for m_draws
    template <class T> VkDeviceAddress Send(const cSystemVector<T> &table);

    cVulkanDevice         &m_device;
    cVulkanSender         &m_sender;
    const cVulkanTextures &m_textures;
    cVulkanMemory          m_memory;            // for what stays
    cVulkanStream          m_stream;            // for what changes with every picture
    VkPipelineLayout       m_layout;
    VkPipeline             m_pipelines[NUM_SHAPES][2];          // the second with holes
    cSystemVector<sKept>   m_keptPoints, m_keptOrders;
    cSystemVector<sOld>    m_old;
    uint64_t               m_picture;
    cSystemVector<sStep>   m_steps;

    // Only while Add works.
    struct sCardCamera { float toPicture[4][4], view[4][3], eye[3]; };
    struct sCardObject {
        float    world[4][3];
        uint32_t points[2], size, position, normal, colour, place, material, camera, firstLight;
        int32_t  numLights;
    };
    struct sCardMaterial {
        sModelMaterial material;
        float          secondTransform[4][3], alpha, leastAlpha;
        uint32_t       combine, secondFrom, secondIsCube, picture, pictureSampler, second, secondSampler;
    };
    cSystemVector<sCardCamera>     m_cameras;
    cSystemVector<sCardObject>     m_objects;
    cSystemVector<sCardMaterial>   m_materials;
    cSystemVector<sShaderLight>    m_lights;
    cSystemVector<uint32_t>        m_firstLights;       // for each of cScene::m_lights
    cSystemVector<VkDeviceAddress> m_points;            // for each of cScene::m_vertices
    cSystemVector<sOrder>          m_orders;            // for each of cScene::m_indices
    cSystemVector<VkBuffer>        m_buffers;           // different ones of m_orders
    cSystemVector<sDraw>           m_draws;
    cSystemVector<unsigned short>  m_list;
};

#endif // LR2_VULKANOBJECTS_H
