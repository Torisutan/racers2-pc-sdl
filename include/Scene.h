#ifndef LR2_SCENE_H
#define LR2_SCENE_H

// Everything a picture consists of, written down in the order the game draws it. The game calls the renderer thing after thing; renderers with
// shadows, reflections or rays have to know all of it before they begin. Port only.
#include "BasicRenderer.h"
#include "DrawValues.h"
#include "SystemVector.h"
#include <stdint.h>
#include <stdio.h>

struct cCamera;
struct cRenderObject;

enum eSceneKind {
    SCENE_CLEAR,                // number: m_clears
    SCENE_MODEL,                // number: m_models
    SCENE_TERRAIN,              // number: m_terrains
    SCENE_FLAT,                 // number: m_flats
    SCENE_VOLUME                // what lies in the shadow of an object. number: m_flats, of which only the places count
};

enum eSceneLayer { SCENE_SKY, SCENE_WORLD, SCENE_SHADOWS, SCENE_PARTICLES, SCENE_POLYGONS, SCENE_OVERLAYS,
                   SCENE_UNSEEN,        // no camera sees it. Only for shadows, reflections and the like, never drawn itself
                   NUM_SCENE_LAYERS };

struct sSceneCamera {
    sMatrix4 view, projection;
    cRect    area;              // of the picture
    unsigned viewport;
    const cCamera *camera;      // whose view it is. Only to tell one from another
    int      before;            // the same one in the picture before, -1 = there is none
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

// One of all the lights that are on.
struct sSceneLight {
    int            number;              // stays the same as long as it is there
    sLightSettings settings;            // in the world; the colours as the original adds them up, not linear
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
    cMemoryVertexBuffer *buffer;        // 0 = deleted, only for the picture before
    size_t   number;                    // of the buffer
    unsigned revision;
    int      isCopy;                    // then they are in m_bytes from here
    size_t   first;
};

struct sSceneIndices {
    cMemoryPrimitiveBuffer *buffer;
    size_t   number;
    unsigned revision;
    int      isCopy;                    // then they are in m_order from here
    size_t   first;
};

struct sSceneModel {
    unsigned       object;              // cRenderObject::m_number, 0 = an effect
    int            item;                // in m_items
    int            source;              // the number of its cMaterial
    unsigned       number;              // stays the same from picture to picture as long as it is seen
    int            worldBefore;         // where it was, in m_worlds of the picture before. -1 = it is new
    int            pointsBefore;        // its vertices then, in m_vertices of the picture before and always a copy. -1 = they have not changed
    size_t         points, order;       // m_vertices, m_indices
    int            bumps;               // its normal map, which only the modern renderer knows: a texture, -1 = none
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
    int    HasVertices(size_t number) const { return m_lastVertices[number].picture == m_picture; }
    int    HasIndices(size_t number) const { return m_lastIndices[number].picture == m_picture; }
    void   CopyVertices(size_t number);         // before the buffer changes
    void   CopyIndices(size_t number);
    void   ForgetVertices(size_t number);       // the buffer is deleted
    void   ForgetIndices(size_t number);
    void   Watch() const;                       // sets m_watched of all buffers again
    // Finds everything again that was in the picture before.
    void   Connect(const cScene &before, unsigned &lastNumber);
    // Takes over the lights and finds the sun: the brightest that shines everywhere.
    void AddLight(int number, const sLightSettings &settings);
    // Another number if anything in the world looks different, or a camera does. What lies over the picture does not count.
    uint64_t GetSum() const;
    uint64_t GetPlacesSum() const;              // only of where everything is: another one = GetSum is another one too. Much quicker
    void WriteSummary(FILE *file) const;        // the same for the same scene, for tests
    void AddTerrain(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips, sSceneTerrain &terrain);

    cSystemVector<sSceneItem>     m_items;        // in the order they are drawn
    cSystemVector<sSceneModel>    m_models;
    cSystemVector<sSceneTerrain>  m_terrains;
    cSystemVector<sSceneFlat>     m_flats;
    cSystemVector<sSceneClear>    m_clears;
    cSystemVector<sSceneCamera>   m_cameras;
    cSystemVector<sMatrix4>       m_worlds;
    cSystemVector<sSceneLights>   m_lights;       // the few that are chosen for each thing, as in the original
    cSystemVector<sSceneLight>    m_allLights;    // only in a whole scene, like the next two
    int                         m_sun;          // in m_allLights, -1 = there is none
    sColour                     m_ambient;      // everywhere, from all sides
    cSystemVector<sTerrainStrip>  m_strips;
    cSystemVector<unsigned int>   m_terrainIndices;
    cSystemVector<sFlatVertex>    m_flatVertices;
    cSystemVector<sSceneVertices> m_vertices;
    cSystemVector<sSceneIndices>  m_indices;
    cSystemVector<unsigned short> m_order, m_lines;
    cSystemVector<char>           m_bytes;        // vertices of any kind, to be copied out

private:
    // What makes two models of two pictures the same one. If several have the same key, their order counts.
    struct sKey {
        unsigned object, viewport;
        size_t   points, order;         // numbers of the buffers
        int      way;                   // how it is drawn
        int      model;

        int Compare(const sKey &other) const;
        bool operator<(const sKey &other) const { const int c = Compare(other); return c ? c < 0 : model < other.model; }
    };
    void MakeKeys();
    int  FindVertices(const cScene &before, const sSceneModel &now, const sSceneModel &then) const;

    cSystemVector<sKey>  m_keys;                  // sorted, made by Connect
    struct sLast { unsigned picture; size_t place; };
    cSystemVector<sLast> m_lastVertices, m_lastIndices;       // for each buffer the place of its newest entry, if it is of this picture
    unsigned           m_picture;
};

#endif // LR2_SCENE_H
