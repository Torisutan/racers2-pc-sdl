#ifndef LR2_SHADERRENDERER_H
#define LR2_SHADERRENDERER_H

// What the renderers for graphics cards with shaders have in common (OpenGL, Vulkan): which states something is drawn with, its textures,
// materials and lights, and how often a model is drawn. They only draw, and keep the copies on the graphics card. Port only.
#include "NoRenderer.h"
#include "RenderEnums.h"
#include <vector>

struct cMaterial;
struct cShaderRenderer;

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

// The shaders for models and terrain: SECOND has a second texture, HOLES leaves out what is more transparent than the least alpha. Each model
// gets the simplest one that will do. TERRAIN: with one layer, then with two ...
enum { MODEL_SECOND = 1, MODEL_HOLES = 2, MODEL_TERRAIN = 4, NUM_MODEL_SHADERS = 8 };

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
    int      shader;            // MODEL_SECOND, MODEL_HOLES
    int      coordinates;       // which of those in the vertices
    int      combine;           // eTextureCombine
    int      secondFrom;        // the second texture shows: 0 nothing (there is none), 1 where the normal points, 2 what is mirrored
    int      secondIsCube;
    sMatrix4 secondTransform;
};

// Vertices that have their final colour.
struct sFlatVertex {
    float      x, y, z, w;
    cBGRA      colour;
    cTextureUV uv;
};

struct cCardTexture : cTexture {
    cShaderRenderer *m_owner;
    int m_number;               // its own
    int m_made;                 // the graphics card has it
    int m_sides;                // 6 = a cube, else 1
    int m_solid;                // no pixel is transparent
    std::vector<unsigned char> m_drawn;         // what UploadBitmap put into it, if the renderer keeps that

    cCardTexture() : m_owner(0), m_number(0), m_made(0), m_sides(1), m_solid(0)
    {
        m_name[0] = 0;
        m_width = m_height = m_type = m_i8e = 0;
        m_texInUse = 0;
        m_defaultSkyBox = 0;
        m_bitsPerPixel = 0;
        m_mipLevels = 0;
        field4 = 0;
    }
    void UploadBitmap(cBitmap &bitmap) override;
};

struct cShaderRenderer : cNoRenderer {
    cShaderRenderer();

    void Shutdown() override;
    int  SetLoadingState(int state) override;
    void SetBackgroundColour(cRGBA colour) override { m_background = colour; }
    int  EraseBackSurface(unsigned int what) override;
    void SaveScreenshot() override { SavePicture(0); }

    cTexture *GetTexture(int texture) override { return &m_textures[texture]; }
    int  CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels, int &hasAlpha, int noSystemCopy) override;
    int  UploadTexture(int texture, cTGABitmap &bitmap, eMapType type, const char *name) override;
    int  UploadCubeTexture(int texture, cTGABitmap &bitmap, const char *name, int side) override;
    void RemoveTexture(int texture) override;
    int  FillTexture(cCardTexture &texture, const cBitmap &bitmap, int side, int levels);
    // Can the graphics card forget everything? Then what comes from no file is kept.
    virtual int CanLoseTextures() const { return 0; }

    void SetProjectionMatrix(float scale, float fovX, float fovY, float nearClip, float farClip, int perspective) override;
    void SetViewMatrix(const Matrix *rotation, const Vector *position) override;
    int  CreateLight() override;
    void DeleteLight(int light) override;
    void SetLight(int light, const sLightSettings &settings) override;
    void SwitchLight(int light, int on) override;
    void SetupLights(const Vector *position, float radius, int solidShadow, cActiveLights &active) override;
    void FinaliseRenderGroup(cRenderGroup &group) override;
    void SetTextureCoordModifier(cTextureBlend *blend, eTextureModifier modifier) override;
    void ProcessAndRenderGeometry(cRenderGroup &group) override;
    void RenderTerrain(cTerrain2 *terrain) override;
    void SetupParticleRendering(int texture, eTransparencyType mode, float width, float size) override;
    void RenderParticle(cParticle &particle) override;
    void SetStencilBuffer(int enable) override;
    void SetStencilWrites(int) override;
    void SetStencilTestOp(eStencilTestOp op) override;
    void SetStencilWriteOp(int when, int op, int value) override;
    void RenderShadow() override;
    void SetMaterialColourOverride(cRGBA colour) override;
    void RemoveMaterialColourOverride() override { m_colourOverrideOn = 0; }

    void SetZBuffer(int enable) override;
    void SetZBufferBias(unsigned int bias) override;
    void SetZBufferWriteOnly() override;
    void SetTransparency(int mode) override;
    void SetTransparencyOverride(int mode) override { m_transparencyOverride = mode; }
    void RemoveTransparencyOverride() override { m_transparencyOverride = -1; }
    void SetRenderPipeline(eRenderPipeline pipeline) override;
    void RenderOverlay(sOverlayProps &props, cTextureBlends &blends) override;
    void RenderPolygon(cPolygon &polygon) override;

protected:
    // ---- what a renderer adds; it calls Shutdown last in its own

    virtual void ClearPicture(unsigned int what, const float (&colour)[4]) = 0;     // 1 colour, 2 depth, 4 stencil
    // The picture in red, green, blue, alpha. `pixels` has room for it. Returns its top row, with the bytes from there to the next one in
    // `pitch`; 0 = failed.
    virtual unsigned char *ReadPicture(unsigned char *pixels, int &pitch) = 0;

    virtual int  MostTextureSize(int sides) const = 0;
    virtual void MakeTexture(cCardTexture &texture) = 0;        // with undefined pixels, as large as it says
    virtual void DeleteTexture(cCardTexture &texture) = 0;
    virtual void SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels) = 0;     // red, green, blue, alpha
    // A side and all of its smaller pictures from `level` of `source` on, without changing the size.
    virtual void CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level) = 0;
    // For what is drawn next: unit 2 is for cubes, the others are not. `shown` 0 = white. `right`, `down`: 0 the edge of the texture goes on,
    // 1 it repeats, 2 it repeats mirrored.
    virtual void UseTexture(unsigned int unit, const cCardTexture *shown, int right, int down) = 0;

    // From the clip space of Direct3D to that of the renderer.
    virtual sMatrix4 ToCard(const sMatrix4 &toClipSpace) const = 0;

    // They draw with m_state, m_leastAlpha and the textures of UseTexture.
    virtual void DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace) = 0;        // a strip of triangles, texture 0
    // With m_model and m_shaderLights. lines: pairs of vertices to draw in place of the group's own indices, or 0.
    virtual void DrawModel(cRenderGroup &group, const sModelDraw &draw, const unsigned short *lines, int numLineIndices) = 0;
    virtual void SendTerrainPoints(const sTerrainPoint *points, int count) = 0;

    // ---- what it can use

    void ResetStates();                         // those nobody sets again for each thing that is drawn
    void SavePicture(const char *name);         // 0 = as a photo
    void DeleteAllTextures();
    void SendTexturesAgain();                   // the graphics card has none of them any more, nor the terrain
    const cCardTexture *GetShownTexture(int texture, int sides) const;
    void BindTexture(unsigned int unit, int texture, int addressing);
    void SetCulling(int enable);
    sMatrix4 ShiftPixels(const sMatrix4 &toClipSpace) const;        // for ToCard: "/halfpixel"
    static const unsigned int s_layerUnits[4];      // of the textures of the terrain; 2 is for cubes

    sDrawState    m_state;
    float         m_leastAlpha;                 // what is more transparent is left out
    sModelValues  m_model;
    sShaderLight  m_shaderLights[8];
    int           m_numShining;                 // so many of them
    unsigned      m_lightsNumber;               // goes up when they change
    cCardTexture  m_textures[MAX_TEXTURES];

private:
    void UpdateTerrainPoints(const cTerrain2 &terrain);
    // The level's surroundings go into the textures that stand for them in models which are the same in every level.
    void CopyDefaultSkyBox();
    int  UploadSide(int texture, const cBitmap &bitmap, int side, int sides);
    int  MakeCardTexture(cCardTexture &texture, int width, int height, int levels, int sides);
    int  HasHoles(cRenderGroup &group, const sTexturePass &pass) const;
    void SwitchShining(int light, int on);
    void MakeLights();
    void ApplyMaterial(cMaterial &material, int vertexGlow, int vertexDiffuse);
    void MakeMatrices();
    void DrawParticles();
    void CopyStencilOps();
    void SetBlend(eBlendFactor source, eBlendFactor there);
    sMatrix4 FromPixels() const;
    void DrawPass(cRenderGroup &group, const sTexturePass &pass);
    void DrawModelLines(cRenderGroup &group);

    float       m_pixelShift;                   // "/halfpixel"
    cRGBA       m_background;
    sFlatVertex m_particles[512 * 6];           // with the same texture and transparency
    int         m_numParticleVertices;
    int         m_stencilOps[3];
    int         m_overdrawMap;                  // "/overdraw": the stencil buffer counts everything that is drawn
    int         m_transparencyOverride;         // -1 = none
    eRenderPipeline m_pipeline;
    unsigned    m_terrainRevision;              // of the points that were sent, 0 = none
    unsigned    m_shining;                      // the lights that are on for what is drawn
    int         m_lightsValid;                  // m_shaderLights
    int         m_lighting;
    int         m_colourOverrideOn;
    sColour     m_colourOverride;
};

#endif // LR2_SHADERRENDERER_H
