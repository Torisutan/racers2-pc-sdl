#ifndef LR2_BASICRENDERER_H
#define LR2_BASICRENDERER_H

// What a renderer needs whatever draws the picture: matrices, viewports, the lights' settings, vertices, indices and textures as the
// game sees them, all in ordinary memory. A renderer derives from it and adds the drawing. Port only; the calculations are those of
// the DirectX renderer (Rendering.cpp), which does not use this class.
#include "ObjectAt.h"
#include "Camera.h"            // cRect
#include "Lighting.h"
#include "PrimitiveBuffer.h"
#include "Renderer.h"
#include "Texture.h"
#include "TextureBlends.h"
#include "VertexBuffer.h"

// Vertices in memory. m_revision goes up whenever they have been written: a renderer that keeps a copy elsewhere renews it then.
struct cMemoryVertexBuffer : cVertexBuffer, cSourceVertexBuffer {
    int      m_inUse;
    unsigned m_revision;
    int      m_openFor;       // 0 closed, 1 reading, 2 writing

    cMemoryVertexBuffer() : m_inUse(0), m_revision(0), m_openFor(0) { m_modifiable = 0; m_ownsData = 0; }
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

    cMemoryPrimitiveBuffer() : m_inUse(0), m_revision(0), m_openEnd(0) { numIndices = 0; indexBase = nextIndex = 0; }
    void Create(ePrimitiveType type, int count);

    void  Delete() override;
    int   Open(int first, int count, int write) override;
    void  Close(int write, int finalise) override;
    void  SetModifiable(int /*value*/) override {}
    void  SetDirectAccess(int /*value*/) override {}
    void  Optimise() override {}
    void *GetHardwareBuffer() override { return 0; }
};

// Row vectors, as in Direct3D: a point times the matrix.
struct sMatrix4 {
    float m[4][4];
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

    cVertexBuffer    *CreateVertexBuffer(unsigned flags, int vertices, int uvCount, int dynamic) override;
    cPrimitiveBuffer *CreatePrimitiveBuffer(ePrimitiveType type, int numIndices) override;
    cVertexBuffer    *GetShadowBuffer() override { return m_shadowBuffer; }

    int       CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels, int &hasAlpha, int noSystemCopy) override;
    int       UploadTexture(int texture, cTGABitmap &bitmap, eMapType type, const char *name) override;
    int       UploadCubeTexture(int texture, cTGABitmap &bitmap, const char *name, int face) override;
    void      RemoveTexture(int /*texture*/) override {}
    cTexture *GetTexture(int texture) override { return &m_textures[texture]; }
    void      SetupTextureRedirection(int from, int to) override { m_redirection[from] = to; }
    void      SetTextureCoordModifier(cTextureBlend *blend, eTextureModifier modifier) override;
    int       GetMaxTextureSize() override { return 1024; }
    cAVIVideoFile *CreateAVIVideoFile(char * /*name*/, int /*load*/) override { return 0; }

    int  DoesMapTypeUseAlphaChannel(int mapType) override { return mapType == 2; }
    int  DoesMapTypeHaveCoordSet(int mapType) override { return mapType != 1 && mapType != 3 && mapType != 9; }
    int  DoesMapTypeModifyVertices(int mapType) override { return mapType == 3; }
    int  GetAdditionalVertexFlags(unsigned int mapTypes) override { return (mapTypes & 8) ? 0x10 : 0; }
    void SetSkyBoxClearsZBuffer(unsigned int enable) override { m_clearingSkyBoxes += enable ? 1 : -1; }
    int  SkyBoxClearsZBuffer() override { return 0; }
    float GetCustomAlpha() override { return m_customAlpha; }
    void  SetCustomAlpha(float alpha) override { m_customAlpha = alpha; }

    int  InitialisePlatformSpecificGeometry(cFile *, cModel *, unsigned int, int, int, int) override { return 0; }
    void DeletePlatformSpecificGeometry(cModel *) override {}
    unsigned short *GetPlatformSpecificGeometry(int, int, int) override { return 0; }

protected:
    // Called by Initialise when g_screenSize has the wanted size of the picture, before anything is loaded. A renderer with a window opens
    // it here (OpenRendererWindow) and gets ready to draw. 0 = failed, with the reason in SetStartError.
    virtual int OpenOutput() { return 1; }

    // For each part of the terrain, how detailed it is drawn, -1 = out of sight. RenderTerrain must call it, whatever it draws:
    // GetTerrainGeometry takes the same detail for the shadows. Returns how many parts are in sight.
    int ChooseTerrainDetail(cTerrain2 &terrain);

    struct sLight { int inUse, on; sLightSettings settings; };
    struct sViewport { int inUse; cRect area; };

    sMatrix4  m_world, m_view, m_projection, m_screen;                       // m_screen: clip space to pixels
    sMatrix4  m_worldView, m_worldViewProjection, m_worldToScreen;           // CalculateMatrices
    int       m_matricesValid;
    float     m_nearClip;
    int       m_mirrored;
    sViewport m_viewports[MAX_VIEWPORTS];
    unsigned  m_currentViewport;
    sLight    m_lights[MAX_LIGHTS];
    sColour   m_ambientLight;
    Vector    m_shadowDirection;
    cTexture  m_textures[MAX_TEXTURES];
    int       m_redirection[MAX_TEXTURES];      // the texture that is shown in place of each
    int       m_clearingSkyBoxes;
    float     m_customAlpha;
    cVertexBuffer *m_shadowBuffer;
    cMemoryVertexBuffer    m_vertexBuffers[MAX_BUFFERS];
    cMemoryPrimitiveBuffer m_primitiveBuffers[MAX_BUFFERS];
};

#endif // LR2_BASICRENDERER_H
