#ifndef LR2_DRAWVALUES_H
#define LR2_DRAWVALUES_H

// What a renderer with shaders needs to draw something: states, material, light, and what flat things consist of. Port only.
#include "BasicRenderer.h"

enum eBlendFactor { BLEND_ZERO, BLEND_ONE, BLEND_SOURCE_COLOUR, BLEND_NOT_SOURCE_COLOUR, BLEND_SOURCE_ALPHA, BLEND_NOT_SOURCE_ALPHA };

// The states for what is drawn next. Only of type int, so that two can be compared as memory.
struct sDrawState {
    int depthTest;              // on; without it the depth is not written either
    int depthAlways;            // the test lets everything through, else what is not farther
    int depthWrite;
    int depthBias;              // 0 to 16: so many 65536th parts of the depth nearer
    int colourWrite;
    int blend;                  // colour * blendSource + what is there * blendThere
    int blendSource, blendThere;        // eBlendFactor
    int cull;                   // one side of the triangles is not drawn:
    int cullFront;              // the front, else the back. The front turns like a clock
    int stencil;                // on
    int stencilTest;            // eStencilTestOp
    int stencilValue;           // to compare with and for STENCIL_WRITE_REPLACE
    int stencilOps[2][3];       // STENCIL_WRITE_...: front, back; if the stencil test fails, if the depth test fails, if both pass
};

struct sVector4 {
    float x, y, z, w;
};

struct sModelMaterial {
    sVector4 glow;              // what shines without the lights; w = 1: and the colour of the vertices
    sVector4 ambient;           // w = 1: the colour of the vertices takes the place of `diffuse`
    sVector4 diffuse;           // w: alpha
    sVector4 specular;          // w: power, 0 = does not shine
};

struct sShaderLight {
    sVector4 position;          // w: 0 directional, 1 point, 2 spot
    sVector4 direction;         // w: range
    sVector4 ambient;
    sVector4 diffuse;           // w: how it gets weaker with the distance
    sVector4 specular;
    sVector4 cone;              // cosine of the inner and outer half angle, falloff
};

struct sLightSettings;
sShaderLight GetShaderLight(const sLightSettings &from, const sMatrix4 &view);        // from the world to where `view` leads (ShaderRenderer.cpp)

// The shaders for models and terrain: SECOND has a second texture, HOLES leaves out what is more transparent than the least alpha. Each model
// gets the simplest one that will do. TERRAIN: with one layer, then with two ... BUMPS: "/bumps", never together with SECOND
enum { MODEL_SECOND = 1, MODEL_HOLES = 2, MODEL_TERRAIN = 4, MODEL_BUMPS = 8, NUM_MODEL_SHADERS = 16 };

// What all of them need for the model that is drawn next.
struct sModelValues {
    sMatrix4       transform, toCamera;
    float          turnNormal[3][3];
    sModelMaterial material;
    float          materialAlpha;
    int            numLights;           // -1 = without light: the vertices have their final colour
};

// One time that a model is drawn.
struct sModelDraw {
    int      shader;            // MODEL_SECOND, MODEL_HOLES, MODEL_BUMPS
    int      coordinates;       // which of those in the vertices
    int      combine;           // eTextureCombine
    int      secondFrom;        // the second texture shows: 0 nothing (there is none), 1 where the normal points, 2 what is mirrored
    int      secondIsCube;
    int      isMapped;          // for MODEL_BUMPS: texture 1 is a normal map
    float    bump;              // sSurface::bump
    sMatrix4 secondTransform;
};

// The block "Values" of the shaders for models.
struct sModelBlock {
    sMatrix4       toCamera;
    sMatrix4       secondTransform;     // for bumps, which have no second texture: the heights of the layers, then 1 if there is a normal map
    float          turnNormal[3][4];
    sModelMaterial material;
    float          materialAlpha;
    int            numLights;
    float          unused[2];
};

// Vertices that have their final colour.
struct sFlatVertex {
    float      x, y, z, w;
    cBGRA      colour;
    cTextureUV uv;
};

// The vertices and indices of a model.
struct sModelPoints {
    cMemoryVertexBuffer          *vertices;     // whose they are, and how they are laid out
    const cMemoryPrimitiveBuffer *indices;
    const void           *points;       // the vertices themselves
    const unsigned short *order;        // and the indices, both from the time the game drew it,
    unsigned              pointsRevision, orderRevision;        // so from these m_revision
    bool                  lasting;      // the vertices seldom change
    const unsigned short *lines;        // pairs of vertices to draw in place of the indices, or 0
    int                   count;        // of the indices or `lines`
};

#endif // LR2_DRAWVALUES_H
