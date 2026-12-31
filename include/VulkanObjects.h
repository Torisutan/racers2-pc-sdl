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
#include "VulkanRays.h"
#include "VulkanTextures.h"
#include <atomic>

const VkFormat MOVEMENT_FORMAT = VK_FORMAT_R16G16_SFLOAT;       // of the image with what moves, moved.glsl

// x and y of the first pixel of an image, from -1 to 1 on the picture, and from one to the next
struct sPixelPlaces { float start[2], step[2]; };

// What is known of the cameras that show a world.
struct sWorldViews {
    int occlusion, solid;                           // the light that corners do not get (occlusion.frag), in the table of textures. -1 = there is none
    int last;                                       // the light of the picture before, there. The same
    int skyCube;                                    // all of the sky, in the table of cubes. The same
    float time;                                     // of the game, in seconds
    int water;                                      // it gets waves and the like (water.glsl). Only with cVulkanObjects::Start's `mirrors`
    int raysMirror;                                 // rays find what the picture does not show of what is mirrored. Only with cVulkanObjects::Start's `rays`
    int ice;                                        // what is inside of it (IcePattern.h), in the table of textures. -1 = there is no ice
    int rain;                                       // it rains: the ground is wet (wet.glsl)
    float puddles;                                  // how far they have grown, 0 to 1
    int particles;                                  // they get light and are soft where they meet something, and the marks of tyres shine
    cSystemVector<sPixelPlaces>    places;          // of the pixels of `solid`
    cSystemVector<VkDeviceAddress> probes;          // for each of `rays` what probes.glsl wants, 0 = it has none
    VkDeviceAddress probeLights;                    // for each pixel of `solid` what they say there (around.comp), 0 = nothing
    cSystemVector<sScreenRays>     rays;            // sCameraShadows::rays is the number in this and the next two
    cSystemVector<sScreenMovement> movements;
    cSystemVector<int>             known;           // is there a picture before that can be used?
    struct sJitter { float x, y; };
    cSystemVector<sJitter>         jitters;         // for each camera, sCamera::jitter
};

struct cVulkanObjects {
    cVulkanObjects(cVulkanDevice &device, cVulkanSender &sender, const cVulkanTextures &textures);
    // The formats of light, of depth and stencil, and of the finished picture. 0 = failed
    // `softShadows`: their edges get wider with the distance, which costs a small graphics chip too much.
    // `mirrors`: what is smooth mirrors its surroundings (reflect.glsl)
    // `rays`: gets the whole world of each scene, started before this. 0 = nobody follows rays
    int  Start(VkFormat light, VkFormat depth, VkFormat seen, int softShadows, int occlusion, int steady, int bounces, int mirrors, cRayScene *rays);
    void Stop();                        // nothing may be in use by the graphics card any more

    void Begin(uint64_t picture, int turn, uint64_t done);      // each picture first: its number, whose turn it is, so many are done

    // Vertices and indices that seldom change stay on the graphics card. `number`: of the buffer, below cBasicRenderer::MAX_BUFFERS.
    void KeepPoints(size_t number, cMemoryVertexBuffer &buffer);
    void KeepOrder(size_t number, const cMemoryPrimitiveBuffer &buffer);
    void ForgetPoints(size_t number) { Retire(m_keptPoints[number].part); }
    void ForgetOrder(size_t number) { Retire(m_keptOrders[number].part); }

    // The points of the terrain from now on.
    void SetTerrain(const sTerrainPoint *points, int count);
    // All of it as strips of triangles, for the shadows, and once more with fewer of them for those far away. After its points.
    void SetWholeTerrain(const cSystemVector<sTerrainStrip> &strips, const cSystemVector<unsigned int> &indices, const cSystemVector<sTerrainStrip> &coarseStrips,
                         const cSystemVector<unsigned int> &coarseIndices);

    // To be drawn into this picture, after what was added before. `toPicture`: for each camera from the world, then for each from pixels.
    // `volumes`: how the vertices of the shadows' volumes are laid out. `surfaces`: for each texture.
    // `shadows`: for each camera its tiles in `sun`.
    // `shadowMap`: the place of the image with the tiles in the table of textures.
    void Add(const cScene &scene, const cSystemVector<sMatrix4> &toPicture, cVertexBuffer &volumes, const cSystemVector<sSurface> &surfaces,
             const cSunShadows &sun, const cSystemVector<sCameraShadows> &shadows, int shadowMap, const sSkyLight &sky, const sWorldViews &views, const cScene &before);
    // What has moved itself since `before`, into the image of movement (moved.glsl)
    void DrawMoved(VkCommandBuffer commands, int width, int height);
    VkDeviceAddress GetMovements() const { return m_movements; }        // of what was added last
    VkDeviceAddress GetTiles() const { return m_tiles; }                // the same: cSunShadows::m_tiles
    // The depth of what is solid in views with sWorldViews::solid, into a picture of half the size
    void DrawSolid(VkCommandBuffer commands, int width, int height);
    // What is drawn of the world, in place of all of it: NO_COATS leaves out what mirrors its surroundings on top of a thing, SOLID_ONLY
    // also what is mixed with what is behind it, NO_WORLD everything that rays meet. `shown`: see surfaces.glsl
    enum eOnly { EVERYTHING, NO_COATS, SOLID_ONLY, NO_WORLD };
    void ShowOnly(eOnly only, int shown) { m_only = only; m_shown = shown; }            // before Start
    // The textures of the whole terrain that are to be seen now, four for each strip
    void SetTerrainTextures(const cSystemVector<int> &textures) { m_terrainTextures = textures; }
    struct sRayTables { VkDeviceAddress things, objects, materials; };
    const sRayTables &GetRayTables() const { return m_rayTables; }      // for GetRayScene
    VkDeviceAddress GetRayScene() const { return m_rayScene; }          // of what was added last, 0 = it has none
    static void FindEye(const sMatrix4 &view, float (&eye)[3]);         // where a camera is: the place that `view` moves to 0, 0, 0
    int  IsEmpty() const { return m_steps.empty(); }
    // The world is drawn with fewer pixels, `part` of them each way (GetDrawnArea). Before Add; `width` and `height` are then those of what is drawn.
    void SetPart(float part)
    {
        m_part = part;
        if (part < 1.0f && part != m_smallPart)         // threads read it, see Prepare
            m_smallPart = part;
    }
    // Making a pipeline takes up to 0.5 s if the driver has not kept it from an earlier start. So threads make those the game is known to use
    // (ModernLooks.h) from now on; what is needed earlier is made or waited for. `level`: of the picture, 1 to 4. After Start and SetPart
    void Prepare(int level);
    void Draw(VkCommandBuffer commands, int width, int height, int over);       // while it is drawn into. `over`: only what lies over it
    void DrawShadows(VkCommandBuffer commands);         // while the image with the tiles is drawn into, all of them
    void Clear() { m_steps.clear(); m_shadowSteps.clear(); }

    int  m_numDrawn, m_numCommands;     // of the last picture: objects, and commands for them
    int  m_numShadows;                  // objects drawn into the tiles

    void TellMemory() const;                                    // for "/times"

private:
    enum eShape { TRIANGLES, LINES, POINTS, STRIP, NUM_SHAPES };
    struct sKept { sVulkanPart part; unsigned revision; };
    struct sOld { uint64_t picture; sVulkanPart part; };
    struct sOrder { VkBuffer buffer; uint32_t first; VkDeviceAddress address; };
    // All that needs another pipeline. Only of type int, like the next one, so that two can be compared as memory.
    struct sLook { int ground, shape, holes, over, shines, colourWrite, blend, blendSource, blendThere, onlyDepth, byLamp, small, mirrors, water, rays, ice, bumps, effect, wet, probed, halved; };
    struct sPipeline { sLook look; VkPipeline pipeline; };
    // All that needs another command.
    struct sWay {
        sLook      look;
        int        camera, buffer;          // m_cameras, m_buffers
        int        sky, moves;
        sDrawState state;
    };
    // One object, or something that is cleared.
    struct sDraw {
        int      way;                       // m_ways, -1 = clear
        uint32_t object, first, count;      // or m_clears

        bool operator<(const sDraw &other) const { return way != other.way ? way < other.way : object < other.object; }
    };
    struct sTables {
        VkDeviceAddress cameras, objects, materials, lights, shadows, moves, movements;
        uint32_t        lastObject, lastMaterial;
    };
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
    enum { ALL_TILES, NEAR_TILES, WIDE_TILES };     // see sShadowTile::IsWide
    struct sCaster {
        int      ground, holes, buffer;     // what needs another command
        uint32_t object, first, count;
        sBall    ball;                      // in the world
        int      tiles;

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
    struct sLightSet { int chosen; uint64_t lamps; uint32_t first; int32_t count; };    // `chosen`: in cScene::m_lights, `lamps`: bits for m_allLights
    struct sTerrainPart { uint32_t first, count; sBall ball; int tiles; };

    int   MakePipelines();
    // All lamps that reach a ball, and what shines everywhere of those the game has chosen. `ball` 0 = all
    // that `camera` sees. `chosen` -1 = no matter what the game has chosen. Returns the number in m_lightSets.
    bool   IsByLamp(const sLightSet &set, int camera) const;
    size_t FindLights(const cScene &scene, int chosen, int camera, const sBall *ball, bool isSign);
    bool   Sees(int camera, const Vector &middle, float radius) const;
    enum ePrepared { NOT_MADE, IN_WORK, MADE };
    // A pipeline that a thread or the first who needs it makes.
    struct sPrepared {
        std::atomic<int> state{NOT_MADE};
        int              isShadow = 0, ground = 0, holes = 0;       // for the shadows, else `look`
        sLook            look = {};
        VkPipeline       pipeline = VK_NULL_HANDLE;
        VkResult         result = VK_SUCCESS;
    };
    VkPipeline GetPipeline(const sLook &look);         // VK_NULL_HANDLE = failed
    VkResult   MakePipeline(const sLook &look, VkPipeline &pipeline) const;
    int        MakePrepared(sPrepared &prepared);     // 0 = somebody else does or did
    VkPipeline TakePrepared(sPrepared &prepared);           // waits for it, or makes it
    static void PrepareThread(void *objects);
    static bool IsSolid(const sStep &step);             // all of it hides what is behind it
    // `kind`: what is drawn of it, all or for one of the passes below
    enum eKind { ALL, DEPTH, SMALL_DEPTH, MOVEMENT };
    void  DrawStep(VkCommandBuffer commands, const sStep &step, int width, int height, eKind kind);
    VkPipeline GetShadowPipeline(int ground, int holes);        // the same
    VkResult MakeShadowPipeline(int ground, int holes, VkPipeline &pipeline) const;
    void  Retire(sVulkanPart &part);
    const sVulkanPart &Keep(sKept &kept, unsigned revision, const void *data, size_t size);
    VkDeviceAddress PlacePoints(const cScene &scene, const sSceneVertices &vertices);          // 0 = there is no memory left
    sOrder PlaceOrder(const cScene &scene, const sSceneIndices &indices);
    void  MakeList(ePrimitiveType type, const unsigned short *indices, size_t count);          // into m_list
    int   MakeOrders();                 // m_strip, m_rectangles
    struct sCardObject;
    struct sCardMaterial;
    void  FindOver(const cScene &scene);
    void  FindCoats(const cScene &scene);
    void  FindPolish(const sSceneItem &item, const sSceneModel &model, sCardMaterial &material) const;
    uint32_t AddMaterial(const sCardMaterial &material);
    uint32_t AddModelMaterial(const sSceneItem &item, const sSceneModel &model);
    uint32_t AddMove(const cScene &scene, const sSceneItem &item, const sSceneModel &model);        // NOTHING = it stands still
    int   GetBuffer(VkBuffer indices);              // its number in m_buffers
    int   AddCaster(const sSceneItem &item, const sSceneModel &model, const sCardObject &object, const sLook &look, const sOrder &order, uint32_t count);
    void  AddTerrainCasters(const cScene &scene);
    void  AddTerrainParts(const cSystemVector<sTerrainStrip> &strips, const cSystemVector<unsigned int> &indices, uint32_t start, int tiles);
    sCardObject GetWholeTerrain(const cScene &scene) const;     // without anything for its colours
    // What rays may meet, with the number the next object gets. 0 = nobody asks for it
    int   AddForRays(const cScene &scene, const sSceneItem &item, const sSceneModel &model, const sCardObject &object, const sLook &look, const sOrder &order, uint32_t count);
    void  AddTerrainForRays(const cScene &scene);
    void  AddFlatsForRays(const cScene &scene, const sWorldViews &views);
    bool  HasProbes(int camera) const;
    int   GetRayCamera(int camera) const;           // 0 = it does not show the world, else 1 and its number in sWorldViews
    void  AddShadowSteps(const cSunShadows &sun, const sTables &tables);
    bool  IsLeftOut(const sSceneItem &item, int over) const;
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
    cRayScene             *m_rays;              // 0 = nobody follows any
    VkDeviceAddress        m_rayScene;
    sRayTables             m_rayTables;
    eOnly                  m_only;
    int                    m_shown;
    float                  m_part, m_smallPart;     // 1 = all pixels. The last one below that: what pipelines are made for
    cSystemVector<int>     m_terrainTextures;
    cSystemVector<uint32_t> m_terrainListParts;     // the indices of each strip in m_terrainList
    cSystemVector<uint32_t> m_terrainCorners;       // what is in m_terrainList
    cSystemVector<float>    m_rayCorners;           // sRayMesh::corners and triangles, while something is added
    cSystemVector<uint32_t> m_rayTriangles;
    sVulkanPart            m_terrainList;       // all of it as a list of triangles, for them
    uint32_t               m_terrainListCount;
    unsigned               m_terrainNumber;     // another one for each terrain
    VkPipelineLayout       m_layout;
    VkFormat               m_light, m_depth, m_seen;
    int                    m_water;             // sWorldViews::water, while Add works
    int                    m_ice;               // is sWorldViews::ice there? The same
    int                    m_rain;              // sWorldViews::rain, the same
    int                    m_particles;         // sWorldViews::particles, the same
    int                    m_raysMirror;        // sWorldViews::raysMirror, while Add works
    int                    m_probesNeedSky;     // their rays also see the sky. The same
    int                    m_softShadows, m_hasOcclusion, m_isSteady, m_hasBounces, m_mirrors;       // what the shaders are made for
    VkShaderModule         m_shaders[12];       // vertices and pixels of objects, of the ground, of shadows; vertices for depth: objects, ground; what has moved; objects, ground with rays
    enum { NUM_SHADOW_PIPELINES = 4, NUM_THREADS = 2 };
    cSystemVector<sPrepared> m_prepared;                // first those of the shadows: ground * 2 + holes
    std::atomic<size_t>    m_nextPrepared, m_numPrepared;   // the next one for a thread; how many are made
    std::atomic<int>       m_stopThreads;
    struct cPlatformThread *m_threads[NUM_THREADS];
    cSystemVector<sPipeline> m_pipelines;               // all others, made while drawing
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
    struct sCardCamera { float toPicture[4][4], view[4][3], eye[3]; uint32_t firstTile, numTiles, shadowMap; float lamp; uint32_t lampTile; sSkyLight sky; uint32_t occlusion, solid; float nearness[2], jitter[2]; uint32_t movement; sPixelPlaces places; uint32_t last, skyCube; float time; uint32_t rayScene[2], things[2], ice; float puddles; uint32_t probes[2], probeLights[2]; };
    struct sCardObject {
        float    world[4][3];
        uint32_t points[2], size, position, normal, colour, place, material, camera, firstLight;
        int32_t  numLights;
        uint32_t moved;
    };
    struct sCardMove { float world[4][3]; uint32_t points[2], isNew; };
    struct sCardMaterial {
        sModelMaterial material;
        float          secondTransform[4][3], alpha, leastAlpha;
        uint32_t       combine, secondFrom, secondIsCube, picture, pictureSampler, second, secondSampler, darkens, haze, numLayers, layers[4];
        float          roughness, metal, shines;
        uint32_t       isClear, sun, blend;
        float          bias, polish, straight, polishes[4], clears[4], heights[4];
        uint32_t       bumpPicture;
    };
    cSystemVector<char>            m_rayCameras;        // for each: GetRayCamera
    struct sCoat { size_t points, order; int count; };
    cSystemVector<sCoat>           m_coats;             // what is drawn a second time with its surroundings on it
    int                            m_skyCamera;         // whose sky the rays get, -1 = none yet
    struct sRayFlat { int camera, world; uint32_t object; size_t first; int count; };
    cSystemVector<sRayFlat>        m_rayFlats;
    cSystemVector<sFlatVertex>     m_flatPoints;        // in the world
    cSystemVector<uint32_t>        m_flatList, m_flatObjects;
    unsigned                       m_flatNumber;        // so that they are built anew each time
    struct sRayKey { unsigned object; size_t points, order; float world[4][3]; int source, count, camera, next; };
    cSystemVector<sRayKey>         m_rayKeys;           // what is in m_rays, if there is more than one of them
    int                            m_rayFirst[1024];    // for each remainder of `points` the last one, -1 = none; `next` is the one before it
    int                            m_numRayCameras;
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
    const cScene                  *m_before;            // the scene of the last picture
    VkDeviceAddress                m_movements, m_tiles;        // stay until the next picture
    cSystemVector<sCardMove>       m_moves;
    cSystemVector<VkDeviceAddress> m_pointsBefore;      // for each of m_before->m_vertices, 0 = not sent yet
    cSystemVector<char>            m_over;              // for each of cScene::m_items: it lies over the finished picture
    cSystemVector<cRect>           m_areas;
    cSystemVector<unsigned short>  m_list;
};

#endif // LR2_VULKANOBJECTS_H
