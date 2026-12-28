#ifndef LR2_SCENE_H
#define LR2_SCENE_H

// Everything a picture consists of, written down in the order the game draws it. The game calls the renderer thing after thing; renderers with
// shadows, reflections or rays have to know all of it before they begin. Port only.
#include "BasicRenderer.h"
#include "DrawValues.h"
#include <vector>

struct cRenderObject;

enum eSceneKind {
    SCENE_CLEAR,                // number: m_clears
    SCENE_MODEL,                // number: m_models
    SCENE_TERRAIN,              // number: m_terrains
    SCENE_FLAT,                 // number: m_flats
    SCENE_VOLUME                // what lies in the shadow of an object. number: m_flats, of which only the places count
};

enum eSceneLayer { SCENE_SKY, SCENE_WORLD, SCENE_SHADOWS, SCENE_PARTICLES, SCENE_POLYGONS, SCENE_OVERLAYS, NUM_SCENE_LAYERS };

struct sSceneCamera {
    sMatrix4 view, projection;
    cRect    area;              // of the picture
};

struct sSceneTexture {
    int number;                 // in cShaderRenderer::m_textures, the one that is seen (redirection is done). -1 = white
    int right, down;            // how it goes on, see cShaderRenderer::UseTexture
};

// The lights that shine on something, in the world.
struct sSceneLights {
    enum { MAX = 8 };
    int            count;
    sLightSettings lights[MAX];
};

struct sSceneItem {
    eSceneKind    kind;
    eSceneLayer   layer;
    int           number;
    int           camera;               // m_cameras
    int           world;                // m_worlds: from its own space to the world. -1 = it is in pixels of the picture
    sDrawState    state;
    float         leastAlpha;           // what is more transparent is left out
    sSceneTexture textures[3];          // 0, 1 flat, 2 a cube. Terrain has its own
};

// The vertices of a model. Most never change, so they are only copied if the game is about to write there before the picture is drawn.
struct sSceneVertices {
    cMemoryVertexBuffer *buffer;
    unsigned revision;
    int      isCopy;                    // then they are in m_bytes from here
    size_t   first;
};

struct sSceneIndices {
    cMemoryPrimitiveBuffer *buffer;
    unsigned revision;
    int      isCopy;                    // then they are in m_order from here
    size_t   first;
};

struct sSceneModel {
    const cRenderObject          *object;       // 0 = an effect. Only to tell one from another, it may be gone when the picture is drawn
    size_t         points, order;       // m_vertices, m_indices
    int            lines;               // pairs of vertices from here in m_lines take the place of the indices, -1 = none
    int            count;               // of indices
    sModelDraw     draw;
    sModelMaterial material;
    float          materialAlpha;
    int            lights;              // m_lights, -1 = the vertices have their final colour
};

struct sSceneTerrain {
    size_t         firstStrip, firstIndex;      // m_strips, m_terrainIndices
    int            numStrips, numIndices;       // sTerrainStrip::first counts from firstIndex, its textures are those that are seen
    sModelMaterial material;
    float          materialAlpha;
    int            lights;
};

struct sSceneClear {
    unsigned int what;                  // 1 colour, 2 depth, 4 stencil
    float        colour[4];
};

struct sSceneFlat {
    size_t first;                       // m_flatVertices; for SCENE_VOLUME in m_bytes
    int    count;
};

struct cScene {
    cScene();

    void Clear();                       // for the next picture
    int  IsEmpty() const { return m_items.empty(); }

    // Each returns the number, the last one again if it is the same.
    int  AddCamera(const sSceneCamera &camera);
    int  AddWorld(const sMatrix4 &world);
    int  AddLights(const sSceneLights &lights);

    // The same for vertices and indices. `number`: of the buffer, below MAX_BUFFERS.
    size_t AddVertices(cMemoryVertexBuffer &buffer, size_t number);
    size_t AddIndices(cMemoryPrimitiveBuffer &buffer, size_t number);
    void   CopyVertices(size_t number);         // before the buffer changes
    void   CopyIndices(size_t number);
    void AddTerrain(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips, sSceneTerrain &terrain);

    std::vector<sSceneItem>     m_items;        // in the order they are drawn
    std::vector<sSceneModel>    m_models;
    std::vector<sSceneTerrain>  m_terrains;
    std::vector<sSceneFlat>     m_flats;
    std::vector<sSceneClear>    m_clears;
    std::vector<sSceneCamera>   m_cameras;
    std::vector<sMatrix4>       m_worlds;
    std::vector<sSceneLights>   m_lights;
    std::vector<sTerrainStrip>  m_strips;
    std::vector<unsigned int>   m_terrainIndices;
    std::vector<sFlatVertex>    m_flatVertices;
    std::vector<sSceneVertices> m_vertices;
    std::vector<sSceneIndices>  m_indices;
    std::vector<unsigned short> m_order, m_lines;
    std::vector<char>           m_bytes;        // vertices of any kind, to be copied out

private:
    struct sLast { unsigned picture; size_t place; };
    std::vector<sLast> m_lastVertices, m_lastIndices;       // for each buffer the place of its newest entry, if it is of this picture
    unsigned           m_picture;
};

#endif // LR2_SCENE_H
