#ifndef LR2_SCENEOBJECTS_H
#define LR2_SCENEOBJECTS_H

// Everything a scene consists of for the modern renderers: one table each for cameras, objects, materials and lights, vertices that shaders fetch
// themselves, and few steps that draw many objects at once. What is here is the same for every way to reach the graphics card; VulkanObjects.h draws
// it. Port only.
//
// Models, terrain, flat things and the volumes of shadows are all "objects" here, drawn in the order of the game. Only opaque ones that follow
// each other are sorted. What lies over the finished picture (menus, displays) is drawn apart from the rest, when that is no longer light.
#include "Camera.h"
#include "CardMemory.h"
#include "MaterialRules.h"
#include "Scene.h"
#include "ScreenRays.h"
#include "SkyLight.h"
#include "SunShadows.h"
#include "SystemVector.h"
#include <stdint.h>

// x and y of the first pixel of an image, from -1 to 1 on the picture, and from one to the next
struct sPixelPlaces { float start[2], step[2]; };

// What liquids do to the whole picture of a camera (finish.frag), only with sWorldViews::splashes
struct sLiquidView {
    float heat;                     // 0 to 1: the air shimmers over lava
    float time;                     // of the game, in seconds
    float under[4];                 // the colour of the liquid the camera is in, and how much of it
};

// What is known of the cameras that show a world.
struct sWorldViews {
    int occlusion, solid;                           // the light that corners do not get (occlusion.frag), in the table of textures. -1 = there is none
    int last;                                       // the light of the picture before, there. The same
    int skyCube;                                    // all of the sky, in the table of cubes. The same
    float time;                                     // of the game, in seconds
    int portals;                                    // they are windows to their tracks (portal.glsl). The same
    int water;                                      // it gets waves and the like (water.glsl). Only with cSceneObjects::Start's `mirrors`
    int raysMirror;                                 // rays find what the picture does not show of what is mirrored. Only with cSceneObjects::Start's `rays`
    int ice;                                        // what is inside of it (IcePattern.h), in the table of textures. -1 = there is no ice
    int shapes;                                     // bricks and studs have real shapes (shape.glsl)
    int rain;                                       // it rains: the ground is wet (wet.glsl)
    float puddles;                                  // how far they have grown, 0 to 1
    int splashes;                                   // drops fly where wheels meet liquids (Splashes.h)
    int particles;                                  // they get light and are soft where they meet something, and the marks of tyres shine
    int isMenu;                                     // no camera shows a world
    cSystemVector<sPixelPlaces>    places;          // of the pixels of `solid`
    cSystemVector<uint64_t> probes;          // for each of `rays` what probes.glsl wants, 0 = it has none
    uint64_t probeLights;                    // for each pixel of `solid` what they say there (around.comp), 0 = nothing
    cSystemVector<sScreenRays>     rays;            // sCameraShadows::rays is the number in this and the next two
    cSystemVector<sScreenMovement> movements;
    cSystemVector<int>             known;           // is there a picture before that can be used?
    struct sJitter { float x, y; };
    cSystemVector<sJitter>         jitters;         // for each camera, sCamera::jitter
    struct sTraces { int place; float x, z, reach; };
    cSystemVector<sTraces>         traces;          // for each of `rays` what wheels have left around it (cTraceMap), in the table of textures
};

struct cRayScene;

struct cSceneObjects {
    void Begin(uint64_t picture, int turn, uint64_t done);      // each picture first: its number, whose turn it is, so many are done

    // Vertices and indices that seldom change stay on the graphics card. `number`: of the buffer, below cBasicRenderer::MAX_BUFFERS.
    void KeepPoints(size_t number, cMemoryVertexBuffer &buffer);
    void KeepOrder(size_t number, const cMemoryPrimitiveBuffer &buffer);
    void ForgetPoints(size_t number)
    {
        Retire(m_keptPoints[number].part);
        m_keptBalls[number].buffer = 0;
    }
    void ForgetOrder(size_t number) { Retire(m_keptOrders[number].part); }

    // The points of the terrain from now on.
    bool HasTerrain() const { return !m_terrainPlaces.empty(); }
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
    uint64_t GetMovements() const { return m_movements; }        // of what was added last
    uint64_t GetTiles() const { return m_tiles; }                // the same: cSunShadows::m_tiles
    // What is drawn of the world, in place of all of it: NO_COATS leaves out what mirrors its surroundings on top of a thing, SOLID_ONLY
    // also what is mixed with what is behind it, NO_WORLD everything that rays meet. `shown`: see surfaces.glsl
    enum eOnly { EVERYTHING, NO_COATS, SOLID_ONLY, NO_WORLD };
    void ShowOnly(eOnly only, int shown) { m_only = only; m_shown = shown; }            // before Start
    // The textures of the whole terrain that are to be seen now, four for each strip
    void SetTerrainTextures(const cSystemVector<int> &textures) { m_terrainTextures = textures; }
    struct sRayTables { uint64_t things, objects, materials; };
    const sRayTables &GetRayTables() const { return m_rayTables; }      // for GetRayScene
    uint64_t GetRayScene() const { return m_rayScene; }          // of what was added last, 0 = it has none
    static void FindEye(const sMatrix4 &view, float (&eye)[3]);         // where a camera is: the place that `view` moves to 0, 0, 0
    int  IsEmpty() const { return m_steps.empty(); }
    // The world is drawn with fewer pixels, `part` of them each way (GetDrawnArea). Before Add; `width` and `height` are then those of what is drawn.
    void SetPart(float part)
    {
        m_part = part;
        if (part < 1.0f && part != m_smallPart)         // threads read it, see Prepare
            m_smallPart = part;
    }
    void Clear() { m_steps.clear(); m_shadowSteps.clear(); }

    int  m_numDrawn, m_numCommands;     // of the last picture: objects, and commands for them
    int  m_numShadows;                  // objects drawn into the tiles

protected:
    cSceneObjects();
    virtual ~cSceneObjects() {}
    // `cardHasRays`: it can follow them itself. The others as in cVulkanObjects::Start. 0 = failed
    int  StartTables(int mirrors, cRayScene *rays, int cardHasRays);
    void StopTables();                  // the memory itself is given back by who gave it

    // What the graphics card has to do for this. `Keep` is for what stays: 0 = there is no memory left
    virtual int      Keep(const void *data, uint64_t size, sCardPart &part) = 0;
    virtual void     Free(sCardPart &part) = 0;                                 // nothing uses it any more
    virtual uint64_t GetBuffer(const sCardPart &part) const = 0;
    virtual uint64_t GetAddress(const sCardPart &part) const = 0;
    virtual void     BeginPicture(int turn) = 0;                                // what was taken in this turn before is no longer used
    virtual void    *Take(uint64_t size, uint64_t alignment, sCardPlace &place) = 0;        // for this picture. 0 = there is no memory left
    virtual int      GetPicture(int number, int cube) const = 0;                // where shaders find a texture. White if there is none
    virtual int      GetWhite() const = 0;
    virtual uint64_t FinishRays(cRayScene &rays) = 0;                           // cRayScene::Finish

    enum eKind { ALL, DEPTH, SMALL_DEPTH, MOVEMENT };           // what is drawn of a step
    enum eShape { TRIANGLES, LINES, POINTS, STRIP, NUM_SHAPES };
    struct sKept { sCardPart part; unsigned revision; };
    struct sOld { uint64_t picture; sCardPart part; };
    struct sOrder { uint64_t buffer; uint32_t first; uint64_t address; };
    // All that needs another pipeline. Only of type int, like the next one, so that two can be compared as memory.
    struct sLook { int ground, shape, holes, over, shines, colourWrite, blend, blendSource, blendThere, onlyDepth, byLamp, small, mirrors, water, rays, ice, bumps, effect, wet, probed, halved; };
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
        int      late;                      // bricks and studs come after all else that is solid, so what hides them saves their work

        bool operator<(const sDraw &other) const { return late != other.late ? late < other.late : way != other.way ? way < other.way : object < other.object; }
    };
    struct sTables {
        uint64_t cameras, objects, materials, lights, shadows, moves, movements;
        uint32_t lastObject, lastMaterial;
    };
    // Objects that are drawn at once, or something that is cleared.
    struct sStep {
        unsigned  clear;                // see sSceneClear, 0 = draw
        float     colour[4];
        sWay      way;
        uint32_t  count;
        uint64_t  order;
        sCardPlace commands;
        sTables   tables;
        cRect     area;
        int       solid;                // it belongs into DrawSolid
    };
    struct sBall { float middle[3], radius; };          // radius < 0 = there is nothing
    struct sKeptBall { const cMemoryVertexBuffer *buffer; unsigned revision; sBall ball; int times; };      // `times`: sent for one picture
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
        uint64_t    order;
        sCardPlace  commands;
        sTables     tables;
    };
    struct sLightSet { int chosen; uint64_t lamps; uint32_t first; int32_t count; };    // `chosen`: in cScene::m_lights, `lamps`: bits for m_allLights
    struct sTerrainPart { uint32_t first, count; sBall ball; int tiles; };

    // All lamps that reach a ball, and what shines everywhere of those the game has chosen. `ball` 0 = all
    // that `camera` sees. `chosen` -1 = no matter what the game has chosen. Returns the number in m_lightSets.
    bool   IsByLamp(const sLightSet &set, int camera) const;
    size_t FindLights(const cScene &scene, int chosen, int camera, const sBall *ball, bool isSign);
    bool   Sees(int camera, const Vector &middle, float radius) const;
    static bool IsSolid(const sStep &step);             // all of it hides what is behind it
    void  Retire(sCardPart &part);
    const sCardPart &KeepAnew(sKept &kept, unsigned revision, const void *data, size_t size);
    uint64_t PlacePoints(const cScene &scene, const sSceneVertices &vertices);          // 0 = there is no memory left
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
    int   FindBuffer(uint64_t indices);             // its number in m_buffers
    bool  ReachesTile(const sBall &ball) const;         // of this scene
    bool  IsForNothing(const cScene &scene, const sSceneItem &item, const sSceneModel &model, sBall &ball) const;
    int   AddCaster(const sSceneItem &item, const sSceneModel &model, const sCardObject &object, const sLook &look, const sOrder &order, uint32_t count,
                    const sBall &known);        // `known`: where it is in the world, and it reaches a tile; radius < 0 = find out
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
    void  AddDraw(const sSceneItem &item, int over, const sCardObject &object, sLook look, uint64_t indices, uint32_t first, uint32_t count);
    void  AddModel(const cScene &scene, const sSceneItem &item, int over);
    void  AddTerrain(const cScene &scene, const sSceneItem &item, int over);
    void  AddDrops(const cScene &scene, int camera, float time);
    void  AddFlat(const cScene &scene, const sSceneItem &item, int over, uint64_t vertices);
    void  AddVolume(const cScene &scene, const sSceneItem &item, int over, cVertexBuffer &buffer);
    virtual void FitMaterials(cSystemVector<sCardMaterial> &) {}        // the last chance to change them, before SendTables
    void  SortDraws();                  // those since m_firstUnsorted
    sTables SendTables(const cSunShadows &sun);
    void  AddSteps(const cScene &scene, const sTables &tables);
    template <class T> uint64_t Send(const cSystemVector<T> &table);

    int                    m_mirrors, m_cardHasRays;       // StartTables
    cRayScene             *m_rays;              // 0 = nobody follows any
    uint64_t               m_rayScene;
    sRayTables             m_rayTables;
    eOnly                  m_only;
    int                    m_shown;
    float                  m_part, m_smallPart;     // 1 = all pixels. The last one below that: what pipelines are made for
    cSystemVector<int>     m_terrainTextures;
    cSystemVector<uint32_t> m_terrainListParts;     // the indices of each strip in m_terrainList
    cSystemVector<uint32_t> m_terrainCorners;       // what is in m_terrainList
    cSystemVector<float>    m_rayCorners;           // sRayMesh::corners and triangles, while something is added
    cSystemVector<uint32_t> m_rayTriangles;
    sCardPart              m_terrainList;       // all of it as a list of triangles, for them
    uint32_t               m_terrainListCount;
    unsigned               m_terrainNumber;     // another one for each terrain
    int                    m_portals;           // sWorldViews::portals, the same
    int                    m_water;             // sWorldViews::water, while Add works
    int                    m_ice;               // is sWorldViews::ice there? The same
    int                    m_shapes;            // sWorldViews::shapes, the same
    int                    m_rain;              // sWorldViews::rain, the same
    int                    m_particles;         // sWorldViews::particles, the same
    int                    m_isMenu;            // sWorldViews::isMenu, the same
    int                    m_raysMirror;        // sWorldViews::raysMirror, while Add works
    int                    m_probesNeedSky;     // their rays also see the sky. The same
    sCardPart              m_strip, m_rectangles;       // indices: a list for one long strip, and for one rectangle after the other
    sCardPart              m_terrain, m_wholeTerrain;   // points; all indices
    cSystemVector<float>   m_terrainPlaces;             // three for each point
    cSystemVector<sTerrainPart> m_terrainParts;
    cSystemVector<sKeptBall> m_keptBalls;               // around m_keptPoints
    cSystemVector<sKept>   m_keptPoints, m_keptOrders;
    cSystemVector<sOld>    m_old;
    uint64_t               m_picture;
    cSystemVector<sStep>   m_steps;
    cSystemVector<sShadowStep> m_shadowSteps;

    // Only while Add works.
    struct sCardCamera { float toPicture[4][4], view[4][3], eye[3]; uint32_t firstTile, numTiles, shadowMap; float lamp; uint32_t lampTile; sSkyLight sky; uint32_t occlusion, solid; float nearness[2], jitter[2]; uint32_t movement; sPixelPlaces places; uint32_t last, skyCube; float time; uint32_t rayScene[2], things[2], ice; float puddles; uint32_t probes[2], probeLights[2], traces; float tracesMiddle[2], tracesReach; uint32_t ruts[2]; };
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
        float          shape[3], shallow[3], sight, deep[3], foam, grounds[4];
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
    cSystemVector<uint64_t>        m_points;            // for each of cScene::m_vertices
    cSystemVector<sBall>           m_balls;             // around them
    cSystemVector<sCaster>         m_casters;
    cSystemVector<sOrder>          m_orders;            // for each of cScene::m_indices
    cSystemVector<uint64_t>        m_buffers;           // different ones of m_orders
    cSystemVector<sWay>            m_ways;              // in the order they are first needed
    cSystemVector<sDraw>           m_draws;
    size_t                         m_firstUnsorted;
    cSystemVector<sCardCommand>    m_commands;     // of one tile
    bool                           m_throwsShadows;     // the sun does, for a camera of this scene
    size_t                         m_firstTile;         // of this scene
    const cSunShadows             *m_sun;               // while Add works, like the next one
    const cSystemVector<sSurface> *m_surfaces;          // while Add works
    const cScene                  *m_before;            // the scene of the last picture
    uint64_t                       m_movements, m_tiles;        // stay until the next picture
    cSystemVector<sCardMove>       m_moves;
    cSystemVector<uint64_t>        m_pointsBefore;      // for each of m_before->m_vertices, 0 = not sent yet
    cSystemVector<char>            m_over;              // for each of cScene::m_items: it lies over the finished picture
    cSystemVector<cRect>           m_areas;
    cSystemVector<unsigned short>  m_list;
};

#endif // LR2_SCENEOBJECTS_H
