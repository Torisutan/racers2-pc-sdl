#ifndef LR2_SHADERRENDERER_H
#define LR2_SHADERRENDERER_H

// What the renderers for graphics cards with shaders have in common (OpenGL, Vulkan): which states something is drawn with, its textures,
// materials and lights, and how often a model is drawn. They only draw, and keep the copies on the graphics card. Port only.
#include "DrawValues.h"
#include "MaterialRules.h"
#include "NoRenderer.h"
#include "RenderEnums.h"
#include "Scene.h"
#include "TestScene.h"
#include <vector>

struct cMaterial;
struct cShaderRenderer;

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
    void SaveScreenshot() override { m_photoWanted = 1; }      // the key comes between two pictures, when there is nothing to see yet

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
    void RenderShadowVolume(int numVertices) override;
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

    void BeforeOpen(cMemoryVertexBuffer &vertices) override;
    void BeforeOpen(cMemoryPrimitiveBuffer &indices) override;
    void BeforeDelete(cMemoryVertexBuffer &vertices) override;
    void BeforeDelete(cMemoryPrimitiveBuffer &indices) override;

protected:
    void SendTerrainAgain() { m_terrainRevision = 0; }          // when it is drawn the next time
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

    // They draw with m_state, m_leastAlpha and the textures of UseTexture, into the current viewport.
    virtual void DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace) = 0;        // a strip of triangles, texture 0
    virtual void DrawModel(const sModelPoints &points, const sModelDraw &draw) = 0;         // with m_model and m_shaderLights
    // The same. The textures of the strips are those that are seen, -1 = white; they are not set yet.
    virtual void DrawTerrainStrips(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips) = 0;
    // Rectangles laid out like the shadow buffer. Nothing of them is seen, see RENDER_PIPELINE_3.
    virtual void DrawVolume(const void *vertices, int numVertices, const sMatrix4 &toClipSpace) = 0;
    virtual void SendTerrainPoints(const sTerrainPoint *points, int count) = 0;

    // Can it draw a picture from its scene ("/viascene")? Then what it sends to the graphics card has to be there for all of the picture.
    virtual int  CanDrawScene() const { return 0; }
    // Does it always do so, and needs what no camera sees and all lights as well?
    virtual int  NeedsWholeScene() const { return 0; }
    virtual void AddOwnLamps(cScene &) {}       // to those of the game, before a whole scene is drawn
    // The scene of the picture before, whose places cScene::Connect has found.
    const cScene &GetSceneBefore() const { return m_sceneBefore; }
    // All of it at once, in place of the calls above for each thing. It may change the area of the current viewport. 0 = it does not do that
    virtual int  DrawWholeScene(const cScene &) { return 0; }

    // ---- what it can use

    // Draws what has been written down so far, if anything. To be called before the picture is shown, read or gets another size.
    void FinishScene();
    void CompleteScene();                       // at the end of a picture: adds what no camera has seen, and all lights
    void WriteMaterials(FILE *file);
    void WritePaintedLight(FILE *file);
    void WriteScene(const char *picture);       // "/scene FILE": what was in it. Right after FinishScene
    void ResetStates();                         // those nobody sets again for each thing that is drawn
    void SavePicture(const char *name);         // 0 = as a photo
    void SaveWantedPhoto();                     // for each picture that is complete, before it is shown
    virtual int IsPhotoReady() const { return 1; }      // 0 = the picture is about to get better, so the photo waits
    int  IsPhotoWanted() const { return m_photoWanted; }
    void DeleteAllTextures();
    void SendTexturesAgain();                   // the graphics card has none of them any more, nor the terrain
    const cCardTexture *GetShownTexture(int texture, int sides) const;
    void UseSeenTexture(unsigned int unit, const sSceneTexture &texture);
    void SetCulling(int enable);
    sMatrix4 FromPixels() const;
    void     PutWholePicture(int texture);      // over all of it, for movies
    // What the shaders need for m_model. heights: of the bumps of four layers, or 0
    void     MakeBlock(sModelBlock &block, const sModelDraw &draw, const float *heights) const;
    sMatrix4 ShiftPixels(const sMatrix4 &toClipSpace) const;        // for ToCard: "/halfpixel"
    // "/bumps" (not in the modern renderer, which has its own): how high those of a texture are, 0 = it has none. The number is that of the one that is seen.
    float GetBump(int texture);
    int   GetBumps(const sTerrainStrip &strip, float (&heights)[4]);      // 0 = none in all of its layers
    int   WantsBumps() const;
    int   m_hasBumps;                           // the answer, for each model
    static const unsigned int s_layerUnits[4];      // of the textures of the terrain; 2 is for cubes

    sDrawState    m_state;
    float         m_leastAlpha;                 // what is more transparent is left out
    sModelValues  m_model;
    sShaderLight  m_shaderLights[8];
    int           m_numShining;                 // so many of them
    unsigned      m_lightsNumber;               // goes up when they change
    cCardTexture  m_textures[MAX_TEXTURES];

    // The whole terrain in full detail, made once.
    cSystemVector<sTerrainStrip> m_wholeStrips;
    cSystemVector<unsigned int>  m_wholeIndices;
    cSystemVector<sTerrainStrip> m_coarseStrips;    // the same with fewer triangles, for shadows far away
    cSystemVector<unsigned int>  m_coarseIndices;
    unsigned                   m_wholeRevision; // of the terrain, 0 = none

private:
    void BindTexture(unsigned int unit, int texture, int addressing);
    // They write down what is drawn, or draw it at once.
    void PutFlat(const sFlatVertex *vertices, int count, int inPixels);
    void PutModel(cRenderGroup &group, const sModelDraw &draw, const unsigned short *lines, int numLineIndices);
    void DrawTerrainPicture(const sTerrainPicture &picture) override;
    void AddItem(eSceneKind kind, size_t number, int inPixels);
    eSceneLayer GetLayer() const;
    void RenderUnseen(cRenderObject &object) override;
    void AddUnseen(cRenderObject &object);
    int  AddShining();                          // to the scene. -1 = without light
    void DrawItem(const sSceneItem &item);
    void DrawSceneModel(const sSceneModel &model);
    void DrawSceneTerrain(const sSceneTerrain &terrain);
    void ShineFromScene(int lights);
    void PlaceLights();
    void DropScenes();
    const sSceneCamera &GetSceneCamera(int number) const;
    void FinishEarly();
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
    void DrawPass(cRenderGroup &group, const sTexturePass &pass);
    void DrawModelLines(cRenderGroup &group);

    cMaterialRules m_bumpRules;                 // for the bumps, read when the first is needed
    std::vector<float> m_bumps;                 // of each texture, -1 = not known yet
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
    int         m_lightsValid;                  // m_chosen and m_shaderLights
    sSceneLights m_chosen;                      // those of m_shaderLights in the world
    cTestScene  m_testScene;                    // "/answer"
    cScene      m_scene, m_sceneBefore;         // "/viascene": this picture so far, and the last one
    int         m_viaScene;
    int         m_showBefore;                   // "/scenebefore": everything where it was in the last picture, to test that this is known
    unsigned    m_lastNumber;                   // of a model in the scenes
    // "/scenewhole": what no camera sees is in the scene too. "/scenebehind" shows it: the world as it is behind the camera.
    int         m_wholeScene, m_showBehind, m_addingUnseen;
    int         m_scenesWritten;                // to the file of "/scene"
    struct sUnseen { cRenderObject *object; int camera; };
    cSystemVector<sUnseen>  m_unseen;             // of this picture; an object can be here for one camera and be seen by another
    cSystemVector<unsigned> m_seen;               // cRenderObject::m_number, sorted
    sSceneTexture m_units[3];                   // for what is written down next
    int         m_writtenLights;                // the number of m_chosen in m_scene, or of the last ones drawn from it. -1 = not there
    unsigned    m_scenePictures, m_layerItems[NUM_SCENE_LAYERS], m_earlyScenes, m_sceneModels, m_foundModels, m_bentModels;
    int         m_lighting;
    int         m_colourOverrideOn;
    sColour     m_colourOverride;
    int         m_photoWanted;      // F10 was pressed
};

#endif // LR2_SHADERRENDERER_H
