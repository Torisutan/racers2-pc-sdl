#ifndef LR2_BASICRENDERER_H
#define LR2_BASICRENDERER_H

// What a renderer needs whatever draws the picture: matrices, viewports, the lights' settings, vertices, indices and textures as the
// game sees them, all in ordinary memory. A renderer derives from it and adds the drawing. Port only; the calculations are those of
// the original's DirectX renderer, which is no longer here.
#include "ObjectAt.h"
#include "Camera.h"            // cRect
#include "Lighting.h"
#include "Point.h"
#include "PrimitiveBuffer.h"
#include "PlatformWindow.h"
#include "Renderer.h"
#include "Texture.h"
#include "TextureBlends.h"
#include "VertexBuffer.h"
#include "SystemVector.h"

// m_watched of a buffer: a renderer that has not drawn it yet wants to know when it is about to be opened or deleted, or only the latter
// (cBasicRenderer::BeforeOpen). For whatever it is opened: water and animated materials write although they open it for reading.
enum eBufferWatch { WATCH_NOTHING, WATCH_ALL, WATCH_DELETION };

// Vertices in memory. m_revision goes up whenever they have been written: a renderer that keeps a copy elsewhere renews it then.
struct cMemoryVertexBuffer : cVertexBuffer, cSourceVertexBuffer {
    int      m_inUse;
    unsigned m_revision;
    int      m_openFor;       // 0 closed, 1 reading, 2 writing
    int      m_watched;       // eBufferWatch
    int      m_isWater;       // SetWater: 0 no, 1 yes, 2 and it is known where
    int      m_waterTexture;
    Vector   m_waterMiddle;
    bool     m_isRiver = false;
    float    m_waterWidth, m_waterLength;
    static unsigned s_waters; // another number whenever there is more or less of it

    cMemoryVertexBuffer() : m_inUse(0), m_revision(0), m_openFor(0), m_watched(0), m_isWater(0), m_waterTexture(-1), m_waterMiddle(0.0f, 0.0f, 0.0f), m_waterWidth(0.0f), m_waterLength(0.0f) { m_modifiable = 0; m_ownsData = 0; }
    ~cMemoryVertexBuffer() {}
    void Create(unsigned flags, int vertices, int uvCount, int dynamic);

    void  Delete() override;
    int   Open(int first, int count, int write, int flags) override;
    void  Close(int write) override;
    void  AddVertices(cSourceVertexBuffer &source, int first) override;
    void  AddVertices(cVertexBuffer &source, int first) override;
    void  Copy(cSourceVertexBuffer &destination) override;
    void  SetModifiable(int value) override { m_modifiable = value; }
    void  SetDirectAccess(int /*value*/) override {}
    void  Optimise() override {}
    void *GetHardwareBuffer() override { return 0; }
    void  SetWater(int texture, const Vector *middle, float width, float length, bool isRiver) override;
    int   GetFlags() override { return flags18; }
    int   GetVertexSize() override { return size10; }
    int   GetNumVertices() override { return field1a; }
    int   GetNumTextureCoords() override { return count14; }
    char *GetVertexOffset(int i) override { return m_data + i * size10; }
    int   GetVectorOffset() override { return offset00; }
    int   GetNormalOffset() override { return offset04; }
    int   GetColourOffset() override { return offset08; }
    int   GetTextureCoordsOffset() override { return offset0c; }
    void  SetVertex(int i) override { cSourceVertexBuffer::SetVertex(i); }
    void  SetNextVertex() override { cSourceVertexBuffer::SetNextVertex(); }
    Vector     *GetVector() override { return cSourceVertexBuffer::GetVector(); }
    Vector     *GetVector(int i) override { return cSourceVertexBuffer::GetVector(i); }
    Vector     *GetNormal() override { return cSourceVertexBuffer::GetNormal(); }
    Vector     *GetNormal(int i) override { return ObjectAt<Vector>(m_data + i * size10 + offset04); }
    cBGRA      *GetColour() override { return cSourceVertexBuffer::GetColour(); }
    cBGRA      *GetColour(int i) override { return (cBGRA *)(m_data + i * size10 + offset08); }
    cTextureUV *GetTextureCoord(int t) override { return cSourceVertexBuffer::GetTextureCoord(t); }
    cTextureUV *GetTextureCoord(int i, int t) override { return cSourceVertexBuffer::GetTextureCoord(i, t); }
    void SetVector(const Vector &v) override { *GetVector() = v; }
    void SetVector(int i, const Vector &v) override { *GetVector(i) = v; }
    void SetNormal(const Vector &v) override { *GetNormal() = v; }
    void SetNormal(int i, const Vector &v) override { *GetNormal(i) = v; }
    void SetColour(const cBGRA &v) override { *GetColour() = v; }
    void SetColour(int i, const cBGRA &v) override { *GetColour(i) = v; }
    void SetTextureCoord(int t, const cTextureUV &v) override { *GetTextureCoord(t) = v; }
    void SetTextureCoord(int i, int t, const cTextureUV &v) override { *GetTextureCoord(i, t) = v; }

private:
    template <class cSource> void AddFrom(cSource &source, const char *data, int first);
};

// Indices in memory, m_revision as above.
struct cMemoryPrimitiveBuffer : cPrimitiveBuffer {
    int      m_inUse;
    unsigned m_revision;
    int      m_openEnd;
    int      m_watched;

    cMemoryPrimitiveBuffer() : m_inUse(0), m_revision(0), m_openEnd(0), m_watched(0) { numIndices = 0; indexBase = nextIndex = 0; }
    void Create(ePrimitiveType type, int count);

    void  Delete() override;
    int   Open(int first, int count, int write) override;
    void  Close(int write, int finalise) override;
    void  SetModifiable(int /*value*/) override {}
    void  SetDirectAccess(int /*value*/) override {}
    void  Optimise() override {}
    void *GetHardwareBuffer() override { return 0; }
};

struct cParticle;
struct cTerrain2;
struct sGridInfo;

// Row vectors, as in Direct3D: a point times the matrix.
struct sMatrix4 {
    float m[4][4];
};

// A model can have several textures of different kinds (eMapType). This is one time it is drawn for them.
enum eTextureCombine {           // `plain`, `second`: colours of the textures; `light`: of the material and the lights
    COMBINE_PLAIN,               // plain * light
    COMBINE_PLAIN_ALPHA,         // the same, but as transparent as the texture alone
    COMBINE_ONLY_PLAIN,          // plain
    COMBINE_SECOND,              // second * light
    COMBINE_GLOSS,               // plain * light * second.alpha + second, as transparent as `plain`
    COMBINE_REFLECTION           // from plain * light (light.alpha = 0) to second (1), as transparent as the material
};
enum eTextureBlendMode {         // how it goes with what is there
    TEXTURE_BLEND_MATERIAL,      // as the material says
    TEXTURE_BLEND_ADD,
    TEXTURE_BLEND_DARKEN,        // what is there * (1 - colour)
    TEXTURE_BLEND_MULTIPLY       // what is there * colour
};
struct sTexturePass {
    int               plain;     // kind of the texture with coordinates in the vertices, -1 = none
    int               second;    // kind of the texture that the surroundings are seen in, -1 = none
    eTextureCombine   combine;
    eTextureBlendMode blend;
};

struct sTerrainPoint {
    Vector        position, normal;
    unsigned char weights[4];    // how much of each layer is seen, 0 to 240
    cTextureUV    uv;
};
// Parts of the terrain that have the same textures, as one strip of triangles.
struct sTerrainStrip {
    int first, numIndices;       // in sTerrainPicture::indices
    int numLayers;
    int textures[4];             // of the layers. All of them repeat
};
// What is in sight of it, or some of that.
struct sTerrainPicture {
    enum { MAX_GRIDS = 96, MAX_INDICES = MAX_GRIDS * 16 * (16 * 5 + 4) };
    unsigned int  indices[MAX_INDICES];      // into the points MakeTerrainPoints makes
    sTerrainStrip strips[MAX_GRIDS];
    int           numIndices, numStrips;
};

struct cBasicRenderer : cRenderer {
    enum { MAX_BUFFERS = 5000, MAX_TEXTURES = 800, MAX_VIEWPORTS = 16, MAX_LIGHTS = 32, MAX_SHADOW_VERTICES = 12000 };

    cBasicRenderer();

    // A renderer calls them first in Initialise and last in Shutdown. The size of the picture comes from the settings and /width, /height.
    int  Initialise() override;
    void Shutdown() override;

    void  SetProjectionMatrix(float scale, float fovX, float fovY, float nearClip, float farClip, int perspective) override;
    void  SetWorldMatrix(const Matrix *rotation, const Vector *position) override;
    void  SetWorldMatrix(const Quaternion *rotation, const Vector *position) override;
    void  SetNoWorldMatrix() override;
    void  SetViewMatrix(const Matrix *rotation, const Vector *position) override;
    void  CalculateMatrices() override;
    int   ProcessPoint(const Vector &in, Vector &out) override;
    float GetProjectedSize(float size, float depth) override;
    void  TransformVector(const Vector &in, Vector &out) override;
    float TransformAndProject(const Vector &in, Vector &out) override;
    float TransformProjectAndScale(const Vector &in, Vector &out) override;
    void  SetMirrored(int mirrored) override { m_mirrored = mirrored; }

    unsigned int CreateViewport(cRect area) override;
    void SetViewport(unsigned int viewport, cRect area) override;
    void SetCurrentViewport(unsigned int viewport) override;
    void DeleteViewport(unsigned int viewport) override;

    int     CreateLight() override;
    void    DeleteLight(int light) override;
    void    SetLight(int light, const sLightSettings &settings) override;
    void    SwitchLight(int light, int on) override;
    void    SetAmbientLight(const sColour &colour) override { m_ambientLight = colour; }
    void    SetupLights(const Vector *position, float radius, int solidShadow, cActiveLights &active) override;
    Vector *GetGlobalLightDirection() override { return &m_shadowDirection; }

    size_t GetNumber(const cMemoryVertexBuffer &buffer) const { return (size_t)(&buffer - m_vertexBuffers); }
    size_t GetNumber(const cMemoryPrimitiveBuffer &buffer) const { return (size_t)(&buffer - m_primitiveBuffers); }
    cVertexBuffer    *CreateVertexBuffer(unsigned flags, int vertices, int uvCount, int dynamic) override;
    cPrimitiveBuffer *CreatePrimitiveBuffer(ePrimitiveType type, int numIndices) override;
    cVertexBuffer    *GetShadowBuffer() override { return m_shadowBuffer; }

    int       CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels, int &hasAlpha, int noSystemCopy) override;
    int       UploadTexture(int texture, cTGABitmap &bitmap, eMapType type, const char *name) override;
    int       UploadCubeTexture(int texture, cTGABitmap &bitmap, const char *name, int face) override;
    void      RemoveTexture(int /*texture*/) override {}
    void      SetupTextureRedirection(int from, int to) override { m_redirection[from] = to; }
    void      SetTextureCoordModifier(cTextureBlend *blend, eTextureModifier modifier) override;
    void      CreateRenderSetup(cRenderGroup &group) override;
    void      SetMapTypeTransform(eMapType type, Matrix &rotation, Vector &position) override;
    int       GetMaxTextureSize() override { return 1024; }
    cBaseTexture *CreateAVIVideoFile(char * /*name*/, int /*load*/) override { return 0; }

    int  DoesMapTypeUseAlphaChannel(int mapType) override { return mapType == 2; }
    int  DoesMapTypeHaveCoordSet(int mapType) override { return mapType != 1 && mapType != 3 && mapType != 9; }
    int  DoesMapTypeModifyVertices(int mapType) override { return mapType == 3; }
    int  GetAdditionalVertexFlags(unsigned int mapTypes) override { return (mapTypes & 8) ? 0x10 : 0; }
    void SetSkyBoxClearsZBuffer(unsigned int enable) override { m_clearingSkyBoxes += enable ? 1 : -1; }
    // The DirectX renderer does not clear the picture if there is a sky, which is drawn over everything. Clearing costs a graphics card of
    // today nothing, it even helps those that draw in tiles.
    int  SkyBoxClearsZBuffer() override { return 0; }
    float GetCustomAlpha() override { return m_customAlpha; }
    void  SetCustomAlpha(float alpha) override { m_customAlpha = alpha; }

    void RenderParticleSetup(cParticle &particle) override;

    // The sizes the menu offers for the picture. It is enlarged or reduced to the screen, whose own mode never changes.
    int  GetNumScreenResolutions() override;
    void GetScreenResolution(int mode, int &width, int &height, int &depth, int &refresh) override;
    int  SetScreenResolution(int width, int height, int depth, int refresh) override;
    int  HasOwnPicture() const override { return 1; }

    // Called for the buffers that are watched. s_watching must be there as long as there are any.
    virtual void BeforeOpen(cMemoryVertexBuffer & /*vertices*/) {}
    virtual void BeforeOpen(cMemoryPrimitiveBuffer & /*indices*/) {}
    virtual void BeforeDelete(cMemoryVertexBuffer & /*vertices*/) {}
    virtual void BeforeDelete(cMemoryPrimitiveBuffer & /*indices*/) {}
    static cBasicRenderer *s_watching;

    int  InitialisePlatformSpecificGeometry(cFile *, cModel *, unsigned int, int, int, int) override { return 0; }
    void DeletePlatformSpecificGeometry(cModel *) override {}
    unsigned short *GetPlatformSpecificGeometry(int, int, int) override { return 0; }

protected:
    // Called by Initialise when g_screenSize has the wanted size of the picture, before anything is loaded. A renderer with a window opens
    // it here (OpenPictureWindow) and gets ready to draw. 0 = failed, with the reason in SetStartError.
    virtual int OpenOutput() { return 1; }
    // g_screenSize has changed: a renderer with a picture needs a new one. 0 = failed; then it is called again with the old size.
    virtual int ResizeOutput() { return 1; }
    // The size of the screen, and the largest picture that has room there, for the sizes that the menu offers.
    static int WaitsForScreen();        // vertical sync, but not for tests, which need not take as long
    virtual void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const { width = roomWidth = 1600, height = roomHeight = 1200; }
    // Nobody has chosen a size yet, so OpenOutput may put one into g_screenSize that suits the screen.
    int m_sizeIsOpen;

    // For renderers that draw a picture of their own and copy it to a window of any size.
    int  OpenPictureWindow(ePlatformDrawing drawing);       // with the size for OpenOutput. 0 = failed
    void FitWindowToPicture() const;                        // for ResizeOutput
    void GetWindowScreen(int &width, int &height, int &roomWidth, int &roomHeight) const;       // for GetScreen
    // Where the picture is in the window: as large as it allows without a change of shape. 0 = the window has no size now (minimised).
    int  PlacePicture(cRect &area) const;

private:
    enum { MAX_PICTURE_SIZES = 12 };
    struct sPictureSize { int width, height; };
    int  FindPictureSizes(sPictureSize (&sizes)[MAX_PICTURE_SIZES]) const;

protected:
    // For each part of the terrain, how detailed it is drawn, -1 = out of sight. RenderTerrain must call it, whatever it draws:
    // GetTerrainGeometry takes the same detail for the shadows. Returns how many parts are in sight.
    int ChooseTerrainDetail(cTerrain2 &terrain);
    // The points never change, so a renderer makes them once for each cTerrain2::s_revision and keeps them on the graphics card. They are
    // those of all parts in all details; what is on an edge is there twice, see AddTerrainGrid.
    int  CountTerrainPoints(const cTerrain2 &terrain) const;
    void MakeTerrainPoints(const cTerrain2 &terrain, sTerrainPoint *points) const;
    // Calls DrawTerrainPicture, perhaps several times, for everything that is in sight. Each layer is added to what is there:
    // texture * weight * light.
    void DrawTerrain(cTerrain2 &terrain);
    // All of the terrain, whatever is in sight. `error`: so far each part may be from where it really is, up or down; the further, the fewer triangles. 0 = full detail. `textures` of the strips as in cTerrain2::m_textures.
    void MakeWholeTerrain(cTerrain2 &terrain, float error, cSystemVector<sTerrainStrip> &strips, cSystemVector<unsigned int> &indices);
    virtual void DrawTerrainPicture(const sTerrainPicture & /*picture*/) {}

    // Where a particle is on the screen, in pixels: top left, top right, bottom left, bottom right, before it is turned. depth: 0 to 1.
    // 0 = nothing of it is seen. CalculateMatrices first, without a world matrix.
    int GetParticleCorners(const cParticle &particle, sPoint (&corner)[4], float &depth) const;

    // How often a model with these kinds of texture (bits) is drawn, at most twice, and how.
    int GetTexturePasses(unsigned int mapTypes, sTexturePass (&passes)[2]) const;
    // Called before each model, then its material may move the textures (SetMapTypeTransform).
    void ForgetTextureTransforms() { m_texturesMoved = 0; }
    // Turns the direction something is seen in (1, 9: the surroundings) into the place in the texture.
    void GetTextureTransform(int mapType, int isCube, sMatrix4 &matrix) const;

    int  CountTerrainPoints(const cTerrain2 &terrain, int level) const;             // of one part
    template <class Draw> void CollectTerrain(const cTerrain2 &terrain, Draw draw);
    void AddTerrainGrid(const cTerrain2 &terrain, const sGridInfo &grid, sTerrainStrip &strip);

    struct sLight { int inUse, on; sLightSettings settings; };
    struct sViewport { int inUse; cRect area; };

    sMatrix4  m_world, m_view, m_projection, m_screen;                       // m_screen: clip space to pixels
    sMatrix4  m_worldView, m_worldViewProjection, m_worldToScreen;           // CalculateMatrices
    int       m_matricesValid;
    sMatrix4  m_surroundings;                                                // directions seen by the camera to those of a cube texture
    sMatrix4  m_textureTransforms[10];                                       // for each kind of texture, SetMapTypeTransform
    int       m_texturesMoved;
    sTerrainPicture m_terrainPicture;
    float     m_nearClip;
    float     m_particleScale;                                               // pixels for the size 1 at the distance 1
    int       m_mirrored;
    sViewport m_viewports[MAX_VIEWPORTS];
    unsigned  m_currentViewport;
    unsigned  m_wholeViewport;          // the whole picture
    sLight    m_lights[MAX_LIGHTS];
    sColour   m_ambientLight;
    Vector    m_shadowDirection;
    int       m_redirection[MAX_TEXTURES];      // the texture that is shown in place of each
    int       m_clearingSkyBoxes;
    float     m_customAlpha;
    cVertexBuffer *m_shadowBuffer;
    cMemoryVertexBuffer    m_vertexBuffers[MAX_BUFFERS];
    cMemoryPrimitiveBuffer m_primitiveBuffers[MAX_BUFFERS];
};

#endif // LR2_BASICRENDERER_H
