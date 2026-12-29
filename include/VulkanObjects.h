#ifndef LR2_VULKANOBJECTS_H
#define LR2_VULKANOBJECTS_H

// Everything a scene consists of on the graphics card: one table each for cameras, objects, materials and lights, vertices that shaders fetch by
// their address, and few commands that draw many objects at once. Port only, for a device with VULKAN_MODERN.
//
// Models, terrain, flat things and the volumes of shadows are all "objects" here, drawn in the order of the game. Only opaque ones that follow
// each other are sorted. What lies over the finished picture (menus, displays) is drawn apart from the rest, when that is no longer light.
#include "Camera.h"
#include "MaterialRules.h"
#include "Scene.h"
#include "ScreenRays.h"
#include "SkyLight.h"
#include "SunShadows.h"
#include "SystemVector.h"
#include "VulkanTextures.h"

// The light that corners do not get (occlusion.frag): its pictures in the table of textures, and the cameras of the whole picture that have it.
struct sOcclusion { int picture, solid; cSystemVector<sScreenRays> rays; };

struct cVulkanObjects {
    cVulkanObjects(cVulkanDevice &device, cVulkanSender &sender, const cVulkanTextures &textures);
    // The formats of light, of depth and stencil, and of the finished picture. 0 = failed
    // `softShadows`: their edges get wider with the distance, which costs a small graphics chip too much.
    int  Start(VkFormat light, VkFormat depth, VkFormat seen, int softShadows, int occlusion);
    void Stop();                        // nothing may be in use by the graphics card any more

    void Begin(uint64_t picture, int turn, uint64_t done);      // each picture first: its number, whose turn it is, so many are done

    // Vertices and indices that seldom change stay on the graphics card. `number`: of the buffer, below cBasicRenderer::MAX_BUFFERS.
    void KeepPoints(size_t number, cMemoryVertexBuffer &buffer);
    void KeepOrder(size_t number, const cMemoryPrimitiveBuffer &buffer);
    void ForgetPoints(size_t number) { Retire(m_keptPoints[number].part); }
    void ForgetOrder(size_t number) { Retire(m_keptOrders[number].part); }

    // The points of the terrain from now on.
    void SetTerrain(const sTerrainPoint *points, int count);
    // All of it as strips of triangles, for the shadows. After its points.
    void SetWholeTerrain(const cSystemVector<sTerrainStrip> &strips, const cSystemVector<unsigned int> &indices);

    // To be drawn into this picture, after what was added before. `toPicture`: for each camera from the world, then for each from pixels.
    // `volumes`: how the vertices of the shadows' volumes are laid out. `surfaces`: for each texture.
    // `shadows`: for each camera its tiles in `sun`.
    // `shadowMap`: the place of the image with the tiles in the table of textures.
    void Add(const cScene &scene, const cSystemVector<sMatrix4> &toPicture, cVertexBuffer &volumes, const cSystemVector<sSurface> &surfaces,
             const cSunShadows &sun, const cSystemVector<sCameraShadows> &shadows, int shadowMap, const sSkyLight &sky, const sOcclusion &occlusion);
    // The depth of what is solid in views with occlusion, into a picture of half the size
    void DrawSolid(VkCommandBuffer commands, int width, int height);
    int  IsEmpty() const { return m_steps.empty(); }
    void Draw(VkCommandBuffer commands, int width, int height, int over);       // while it is drawn into. `over`: only what lies over it
    void DrawShadows(VkCommandBuffer commands);         // while the image with the tiles is drawn into, all of them
    void Clear() { m_steps.clear(); m_shadowSteps.clear(); }

    int  m_numDrawn, m_numCommands;     // of the last picture: objects, and commands for them
    int  m_numShadows;                  // objects drawn into the tiles

private:
    enum eShape { TRIANGLES, LINES, POINTS, STRIP, NUM_SHAPES };
    struct sKept { sVulkanPart part; unsigned revision; };
    struct sOld { uint64_t picture; sVulkanPart part; };
    struct sOrder { VkBuffer buffer; uint32_t first; };
    // All that needs another pipeline. Only of type int, like the next one, so that two can be compared as memory.
    struct sLook { int ground, shape, holes, over, shines, colourWrite, blend, blendSource, blendThere, onlyDepth, byLamp; };
    struct sPipeline { sLook look; VkPipeline pipeline; };
    // All that needs another command.
    struct sWay {
        sLook      look;
        int        camera, buffer;          // m_cameras, m_buffers
        int        sky;
        sDrawState state;
    };
    // One object, or something that is cleared.
    struct sDraw {
        int      way;                       // m_ways, -1 = clear
        uint32_t object, first, count;      // or m_clears

        bool operator<(const sDraw &other) const { return way != other.way ? way < other.way : object < other.object; }
    };
    struct sTables { VkDeviceAddress cameras, objects, materials, lights, shadows; };
    // Objects that are drawn at once, or something that is cleared.
    struct sStep {
        unsigned  clear;                // see sSceneClear, 0 = draw
        float     colour[4];
        sWay      way;
        uint32_t  count;
        VkBuffer  order;
        cVulkanStream::sPlace commands;
        sTables   tables;
        cRect     area;
        int       solid;                // it belongs into DrawSolid
    };
    struct sBall { float middle[3], radius; };          // radius < 0 = there is nothing
    struct sKeptBall { const cMemoryVertexBuffer *buffer; unsigned revision; sBall ball; };
    // Something that throws a shadow.
    struct sCaster {
        int      ground, holes, buffer;     // what needs another command
        uint32_t object, first, count;
        sBall    ball;                      // in the world

        bool IsLike(const sCaster &other) const { return ground == other.ground && holes == other.holes && buffer == other.buffer; }
        bool operator<(const sCaster &other) const
        {
            return ground != other.ground ? ground < other.ground : holes != other.holes ? holes < other.holes :
                   buffer != other.buffer ? buffer < other.buffer : object != other.object ? object < other.object : first < other.first;
        }
    };
    struct sShadowStep {
        sShadowTile tile;
        uint32_t    number;             // of it in sTables::shadows
        int         ground, holes;
        uint32_t    count;
        VkBuffer    order;
        cVulkanStream::sPlace commands;
        sTables     tables;
    };
    struct sLightSet { int chosen; uint32_t lamps, first; int32_t count; };     // `chosen`: in cScene::m_lights, `lamps`: bits for m_allLights
    struct sTerrainPart { uint32_t first, count; sBall ball; };

    int   MakePipelines();
    // All lamps that reach a ball, and what shines everywhere of those the game has chosen. `ball` 0 = all
    // that `camera` sees. Returns the number in m_lightSets.
    bool   IsByLamp(const sLightSet &set, int camera) const;
    size_t FindLights(const cScene &scene, int chosen, int camera, const sBall *ball);
    bool   Sees(int camera, const Vector &middle, float radius) const;
    VkPipeline GetPipeline(const sLook &look);         // VK_NULL_HANDLE = failed
    static bool IsSolid(const sStep &step);             // all of it hides what is behind it
    void  DrawStep(VkCommandBuffer commands, const sStep &step, int width, int height, int onlyDepth);
    VkPipeline GetShadowPipeline(int ground, int holes);        // the same
    int   MakeShadowPipeline(int ground, int holes, VkPipeline &pipeline);
    void  Retire(sVulkanPart &part);
    const sVulkanPart &Keep(sKept &kept, unsigned revision, const void *data, size_t size);
    VkDeviceAddress PlacePoints(const cScene &scene, const sSceneVertices &vertices);          // 0 = there is no memory left
    sOrder PlaceOrder(const cScene &scene, const sSceneIndices &indices);
    void  MakeList(ePrimitiveType type, const unsigned short *indices, size_t count);          // into m_list
    int   MakeOrders();                 // m_strip, m_rectangles
    struct sCardObject;
    struct sCardMaterial;
    void  FindOver(const cScene &scene);
    uint32_t AddMaterial(const sCardMaterial &material);
    uint32_t AddModelMaterial(const sSceneItem &item, const sSceneModel &model);
    int   GetBuffer(VkBuffer indices);              // its number in m_buffers
    int   AddCaster(const sSceneItem &item, const sSceneModel &model, const sCardObject &object, const sLook &look, const sOrder &order, uint32_t count);
    void  AddTerrainCasters(const cScene &scene);
    void  AddShadowSteps(const cSunShadows &sun, const sTables &tables);
    void  AddDraw(const sSceneItem &item, int over, const sCardObject &object, sLook look, VkBuffer indices, uint32_t first, uint32_t count);
    void  AddModel(const cScene &scene, const sSceneItem &item, int over);
    void  AddTerrain(const cScene &scene, const sSceneItem &item, int over);
    void  AddFlat(const cScene &scene, const sSceneItem &item, int over, VkDeviceAddress vertices);
    void  AddVolume(const cScene &scene, const sSceneItem &item, int over, cVertexBuffer &buffer);
    void  SortDraws();                  // those since m_firstUnsorted
    sTables SendTables(const cSunShadows &sun);
    void  AddSteps(const cScene &scene, const sTables &tables);
    template <class T> VkDeviceAddress Send(const cSystemVector<T> &table);

    cVulkanDevice         &m_device;
    cVulkanSender         &m_sender;
    const cVulkanTextures &m_textures;
    cVulkanMemory          m_memory;            // for what stays
    cVulkanStream          m_stream;            // for what changes with every picture
    VkPipelineLayout       m_layout;
    VkFormat               m_light, m_depth, m_seen;
    int                    m_softShadows, m_hasOcclusion;       // what the shaders are made for
    VkShaderModule         m_shaders[8];        // vertices and pixels of objects, of the ground, of shadows; vertices for depth: objects, ground
    VkPipeline             m_shadowPipelines[2][2];     // ground, holes
    cSystemVector<sPipeline> m_pipelines;
    sVulkanPart            m_strip, m_rectangles;       // indices: a list for one long strip, and for one rectangle after the other
    sVulkanPart            m_terrain, m_wholeTerrain;   // points; all indices
    cSystemVector<float>   m_terrainPlaces;             // three for each point
    cSystemVector<sTerrainPart> m_terrainParts;
    cSystemVector<sKeptBall> m_keptBalls;               // around m_keptPoints
    cSystemVector<sKept>   m_keptPoints, m_keptOrders;
    cSystemVector<sOld>    m_old;
    uint64_t               m_picture;
    cSystemVector<sStep>   m_steps;
    cSystemVector<sShadowStep> m_shadowSteps;

    // Only while Add works.
    struct sCardCamera { float toPicture[4][4], view[4][3], eye[3]; uint32_t firstTile, numTiles, shadowMap; float lamp; uint32_t lampTile; sSkyLight sky; uint32_t occlusion, solid; float nearness[2]; };
    struct sCardObject {
        float    world[4][3];
        uint32_t points[2], size, position, normal, colour, place, material, camera, firstLight;
        int32_t  numLights;
    };
    struct sCardMaterial {
        sModelMaterial material;
        float          secondTransform[4][3], alpha, leastAlpha;
        uint32_t       combine, secondFrom, secondIsCube, picture, pictureSampler, second, secondSampler, darkens, haze, numLayers, layers[4];
        float          roughness, metal, shines;
        uint32_t       isClear, sun;
    };
    cSystemVector<sCardCamera>     m_cameras;
    cSystemVector<sCardObject>     m_objects;
    cSystemVector<sCardMaterial>   m_materials;
    cSystemVector<sShaderLight>    m_lights;
    cSystemVector<sLightSet>       m_lightSets;
    cSystemVector<VkDeviceAddress> m_points;            // for each of cScene::m_vertices
    cSystemVector<sBall>           m_balls;             // around them
    cSystemVector<sCaster>         m_casters;
    cSystemVector<sOrder>          m_orders;            // for each of cScene::m_indices
    cSystemVector<VkBuffer>        m_buffers;           // different ones of m_orders
    cSystemVector<sWay>            m_ways;              // in the order they are first needed
    cSystemVector<sDraw>           m_draws;
    size_t                         m_firstUnsorted;
    cSystemVector<VkDrawIndexedIndirectCommand> m_commands;     // of one tile
    bool                           m_throwsShadows;     // the sun does, for a camera of this scene
    size_t                         m_firstTile;         // of this scene
    const cSunShadows             *m_sun;               // while Add works, like the next one
    const cSystemVector<sSurface> *m_surfaces;          // while Add works
    cSystemVector<char>            m_over;              // for each of cScene::m_items: it lies over the finished picture
    cSystemVector<cRect>           m_areas;
    cSystemVector<unsigned short>  m_list;
};

#endif // LR2_VULKANOBJECTS_H
