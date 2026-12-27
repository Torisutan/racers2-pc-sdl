// OpenGLRenderer.cpp -- draws with OpenGL 3.3 ("/renderer opengl"; the default where there is no DirectX 8). Port only.
//
// The game draws into a picture of its own with the size it wants; showing it copies that to the window. So a picture can be saved even
// if the window is covered, and in full screen the screen keeps its mode.
#include "ActiveLights.h"
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "FloatToInt.h"
#include "MovieFile.h"
#include "NoRenderer.h"
#include "Overlay.h"
#include "DebugHandling.h"
#include "OpenGLState.h"
#include "Particles.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
#include "RenderGroup.h"
#include "RenderQuad.h"
#include "Screenshot.h"
#include "Terrain2.h"
#include "TGAReader.h"
#include "Texture.h"
#include "TextureImage.h"
#include "Times.h"
#include "Textures.h"    // cMaterial
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

// A rectangle over the whole picture. In a texture of a movie the first row is the top one, and the bytes are blue, green, red.
static const char sMovieVertexShader[] = R"(
out vec2 place;
void main()
{
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    place = vec2(corner.x, 1.0 - corner.y);
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
)";
static const char sMovieFragmentShader[] = R"(
precision mediump float;
uniform sampler2D picture;
in vec2 place;
out vec4 colour;
void main()
{
    colour = vec4(texture(picture, place).bgr, 1.0);
}
)";

// Vertices that have their final colour. The matrix is that of row vectors, so its rows are the columns here.
static const char sFlatVertexShader[] = R"(
invariant gl_Position;          // the same depth as in the other shader: volumes of shadows begin on the models that throw them
layout(location = 0) in vec4 position;
layout(location = 1) in vec4 vertexColour;      // blue, green, red, alpha
layout(location = 2) in vec2 vertexPlace;
uniform mat4 transform;
out vec4 shade;
out highp vec2 place;
void main()
{
    shade = vertexColour.bgra;
    place = vertexPlace;
    gl_Position = transform * position;
}
)";
static const char sFlatFragmentShader[] = R"(
precision mediump float;
uniform sampler2D picture;
uniform float leastAlpha;       // what is more transparent is left out
in vec4 shade;
in highp vec2 place;
out vec4 colour;
void main()
{
    colour = texture(picture, place) * shade;
    if (colour.a < leastAlpha)
        discard;
}
)";

// SECOND: with a second texture. HOLES: what is more transparent than leastAlpha is left out. Each model gets the simplest shader that will do:
// a graphics chip that draws in tiles looks up both textures for each pixel otherwise, and cannot leave out what will be hidden.
// LAYERS: 0 for models; 1 to 4 for the terrain, whose textures are added up at once: drawing it again for each layer costs such a chip far more.
// Models, with the light of Direct3D: worked out for each vertex, in the space of the camera. The normals are not made one long again.
static const char sModelVertexShader[] = R"(
invariant gl_Position;
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 vertexColour;      // blue, green, red, alpha
layout(location = 3) in vec2 vertexPlace;
uniform mat4 transform;
uniform mat4 toCamera;
uniform mat3 turnNormal;
uniform vec4 material[4];       // see sModelMaterial
uniform vec4 lights[48];        // six for each light, see sShaderLight
uniform int  numLights;         // -1 = without light: the vertices have their final colour
#if SECOND
uniform int  secondFrom;        // the second texture shows: 0 nothing (there is none), 1 where the normal points, 2 what is mirrored
uniform mat4 secondTransform;
out highp vec3 secondPlace;
#endif
#if LAYERS
out vec3 layerShade[LAYERS];    // the light times one of the four numbers in vertexColour
#else
out vec4 shade;
out vec3 gloss;
#endif
out highp vec2 place;
void main()
{
    gl_Position = transform * vec4(position, 1.0);
    place = vertexPlace;
#if SECOND
    secondPlace = vec3(0.0);
    if (secondFrom != 0) {
        vec3 direction = turnNormal * normal;
        if (secondFrom == 2) {
            vec3 toEye = -normalize((toCamera * vec4(position, 1.0)).xyz);
            direction = 2.0 * dot(toEye, direction) * direction - toEye;
        }
        secondPlace = (secondTransform * vec4(direction, 1.0)).xyz;
    }
#endif
    vec3 shine = vec3(0.0);
#if !LAYERS
    gloss = vec3(0.0);
    shade = vertexColour.bgra;
    if (numLights < 0)
        return;
#endif
    vec3 seen = (toCamera * vec4(position, 1.0)).xyz;
    vec3 facing = turnNormal * normal;
    vec4 surface = mix(material[2], vertexColour.bgra, material[1].w);
    vec3 colour = material[0].rgb + material[0].a * vertexColour.bgr;
    for (int i = 0; i < numLights; i++) {
        vec4 source = lights[i * 6], direction = lights[i * 6 + 1], ambient = lights[i * 6 + 2];
        vec4 diffuse = lights[i * 6 + 3], specular = lights[i * 6 + 4], cone = lights[i * 6 + 5];
        vec3 toLight = -direction.xyz;
        float strength = 1.0;
        if (source.w != 0.0) {
            toLight = source.xyz - seen;
            float distance = length(toLight);
            if (distance > direction.w)
                continue;
            toLight /= distance;
            strength = 1.0 / (distance * diffuse.w);
            if (source.w == 2.0) {
                float middle = dot(-toLight, direction.xyz);
                if (middle <= cone.y)
                    continue;
                if (middle <= cone.x)
                    strength *= pow((middle - cone.y) / (cone.x - cone.y), cone.z);
            }
        }
        colour += material[1].rgb * ambient.rgb * strength;
        float towards = dot(facing, toLight);
        if (towards > 0.0) {
            colour += surface.rgb * diffuse.rgb * (towards * strength);
            float mirrored = dot(facing, normalize(toLight - normalize(seen)));
            if (material[3].w != 0.0 && mirrored > 0.0)
                shine += material[3].rgb * specular.rgb * (pow(mirrored, material[3].w) * strength);
        }
    }
#if LAYERS
    for (int i = 0; i < LAYERS; i++)
        layerShade[i] = clamp(colour * vertexColour[i], 0.0, 1.0);
#else
    shade = clamp(vec4(colour, surface.a), 0.0, 1.0);
    gloss = clamp(shine, 0.0, 1.0);
#endif
}
)";
static const char sModelFragmentShader[] = R"(
precision mediump float;
uniform sampler2D picture;
#if LAYERS
uniform sampler2D picture1, picture2, picture3;
in vec3 layerShade[LAYERS];
in highp vec2 place;
out vec4 colour;
void main()
{
    colour = vec4(texture(picture, place).rgb * layerShade[0], 1.0);
#if LAYERS > 1
    colour.rgb += texture(picture1, place).rgb * layerShade[1];
#endif
#if LAYERS > 2
    colour.rgb += texture(picture2, place).rgb * layerShade[2];
#endif
#if LAYERS > 3
    colour.rgb += texture(picture3, place).rgb * layerShade[3];
#endif
}
#else
#if SECOND
uniform sampler2D second;
uniform samplerCube secondCube;
uniform bool  isCube;           // the second texture
uniform float materialAlpha;
in highp vec3 secondPlace;
#endif
uniform int   combine;          // eTextureCombine
uniform float leastAlpha;
in vec4 shade;
in vec3 gloss;
in highp vec2 place;
out vec4 colour;
void main()
{
    vec4 plain = texture(picture, place);
#if SECOND
    vec4 around = isCube ? texture(secondCube, secondPlace) : texture(second, secondPlace.xy);
#endif
    if (combine == 0)
        colour = plain * shade;
    else if (combine == 1)
        colour = vec4(plain.rgb * shade.rgb, plain.a);
#if SECOND
    else if (combine == 2)
        colour = plain;
    else if (combine == 3)
        colour = around * shade;
    else if (combine == 4)
        colour = vec4(clamp(around.rgb + around.a * plain.rgb * shade.rgb, 0.0, 1.0), plain.a);
    else
        colour = vec4(mix(plain.rgb * shade.rgb, around.rgb, shade.a), materialAlpha);
#else
    else
        colour = plain;
#endif
#if HOLES
    if (colour.a < leastAlpha)
        discard;
#endif
    colour.rgb += gloss;
}
#endif
)";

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

// A copy of vertices or indices in the memory of the graphics card.
struct sCardBuffer {
    GLuint   object;
    unsigned revision;          // of what it holds
    size_t   offset;            // where that begins
    int      shared;            // 0: `object` belongs to it alone, else its number in m_sharedBuffers + 1
};

// Everything that is loaded for a race in one: a small buffer costs the driver several pieces of memory of at least 4 KB.
struct sSharedBuffer {
    GLuint object;
    int    users;
};

// Where the parts of the vertices of a model are, for OpenGL. Kept with each buffer, as setting it costs more than drawing.
struct sCardVertices : sCardBuffer {
    GLuint layout;              // the vertex array object
    GLuint indices;             // the index buffer in it, 0 = none or not known
    int    flags, size, numCoordinates, coordinates;    // what `layout` was made for; `size` 0 = nothing yet
};

struct sFlatVertex {
    float      x, y, z, w;
    cBGRA      colour;
    cTextureUV uv;
};

struct cOpenGLTexture : cTexture {
    GLuint m_object;            // 0 = empty
    int    m_sides;             // 6 = a cube, else 1
    int    m_solid;             // no pixel is transparent

    cOpenGLTexture() : m_object(0), m_sides(1), m_solid(0)
    {
        m_name[0] = 0;
        m_width = m_height = m_type = m_i8e = 0;
        m_texInUse = 0;
        m_defaultSkyBox = 0;
        m_bitsPerPixel = 0;
        m_mipLevels = 0;
        field4 = 0;
    }
    GLenum Target() const { return m_sides == 6 ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D; }
    GLenum Side(int side) const { return m_sides == 6 ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + (GLenum)side : GL_TEXTURE_2D; }
    int  Create(int width, int height, int levels, int sides);      // with undefined pixels
    void Delete();
    int  Fill(const cBitmap &bitmap, int side, int levels);
    void UploadBitmap(cBitmap &bitmap) override { Fill(bitmap, 0, 1); }
};

// One of the shaders for models and terrain with what it has been sent.
struct sModelShader {
    GLuint program;
    cOpenGLUniform<16> transform, toCamera, secondTransform, material;
    cOpenGLUniform<9>  turnNormal;
    cOpenGLUniform<1>  numLights, leastAlpha, secondFrom, isCube, combine, materialAlpha;
    GLint    lights;
    unsigned lightsNumber;      // of the lights it has, see m_lightsNumber
};
enum { MODEL_SECOND = 1, MODEL_HOLES = 2, MODEL_TERRAIN = 4, NUM_MODEL_SHADERS = 8 };     // MODEL_TERRAIN with one layer, then with two ...

// What each of them needs for the model that is drawn next.
struct sModelValues {
    sMatrix4       transform, toCamera;
    float          turnNormal[3][3];
    sModelMaterial material;
    float          materialAlpha;
    int            numLights;
};

struct cOpenGLRenderer : cNoRenderer {
    cOpenGLRenderer()
        : m_frame(0), m_frameColour(0), m_frameDepth(0), m_noVertices(0), m_movieProgram(0), m_movieTexture(0), m_movieWidth(0),
          m_movieHeight(0), m_moviePixels(0), m_background(0, 0, 0, 255), m_checking(0), m_copyFrame(0), m_white(0), m_samplers(),
          m_flatProgram(0), m_flatVertices(0), m_flatBuffer(0), m_particles(), m_numParticleVertices(0), m_volumeVertices(0),
          m_volumePoints(0), m_volumeIndices(0), m_stencilOps(), m_stencilTest(GL_ALWAYS), m_stencilRef(0), m_overdrawMap(0), m_pixelShift(0.0f),
          m_transparencyOverride(-1), m_pipeline(RENDER_PIPELINE_0), m_leastAlpha(0.0f), m_modelShaders(), m_model(), m_shaderLights(), m_lightsNumber(0), m_whiteCube(0),
          m_terrainVertices(0), m_terrainPoints(0), m_terrainIndices(0), m_terrainRevision(0),
          m_lineBuffer(0), m_vertexCopies(), m_indexCopies(), m_sharedBuffers(),
          m_shining(0), m_numShining(0), m_lightsValid(0), m_lighting(1), m_colourOverrideOn(0), m_colourOverride(0.0f, 0.0f, 0.0f, 0.0f) {}

    void Shutdown() override;
    int  SetLoadingState(int state) override;
    int  BeginRendering() override;
    void SetBackgroundColour(cRGBA colour) override { m_background = colour; }
    int  EraseBackSurface(unsigned int what) override;
    int  DisplayBackSurface() override;
    void SaveScreenshot() override { SavePicture(0); }
    int  BeginMovie(int width, int height) override;
    void ShowMoviePicture(const sMoviePicture &picture) override;
    void EndMovie() override;

    cTexture *GetTexture(int texture) override { return &m_textures[texture]; }
    int  CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels, int &hasAlpha, int noSystemCopy) override;
    int  UploadTexture(int texture, cTGABitmap &bitmap, eMapType type, const char *name) override;
    int  UploadCubeTexture(int texture, cTGABitmap &bitmap, const char *name, int side) override;
    void RemoveTexture(int texture) override;
    int  ReadTexture(int texture, int side, int level, unsigned char *pixels) override;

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

    void SetCurrentViewport(unsigned int viewport) override;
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
    int OpenOutput() override;
    int ResizeOutput() override;
    void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const override;
    void DrawTerrainPicture(const sTerrainPicture &picture) override;
    void SendTerrainPoints(const cTerrain2 &terrain);

private:
    void SavePicture(const char *name);     // 0 = as a photo
    void CheckErrors(const char *where) const;
    int  UploadSide(int texture, const cBitmap &bitmap, int side, int sides);
    void CopyDefaultSkyBox();
    void ApplyViewport();
    void ResetStates();
    const cOpenGLTexture *GetShownTexture(int texture, int sides) const;
    void BindTexture(unsigned int unit, int texture, int addressing);
    sMatrix4 ToOpenGL(const sMatrix4 &toClipSpace) const;
    void DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace);
    int  PrepareModels();
    sModelShader &UseModelShader(int kind);
    int  HasHoles(cRenderGroup &group, const sTexturePass &pass) const;
    void SetCulling(int enable);
    void SwitchShining(int light, int on);
    void SendLights();
    void ApplyMaterial(cMaterial &material, int vertexGlow, int vertexDiffuse);
    void SendMatrices();
    void DrawParticles();
    void PrepareShadows();
    void SendStencil();
    sMatrix4 FromPixels() const;
    void DrawPass(cRenderGroup &group, const sTexturePass &pass);
    void BindModel(cRenderGroup &group, int coordinates);
    void BindPoints(cMemoryVertexBuffer &vertices, int coordinates);
    void SendIndices(const cMemoryPrimitiveBuffer &indices);
    void SendEverything();
    void Release(sCardBuffer &copy);
    void SendAlone(sCardBuffer &copy, const void *data, int bytes, GLenum usage);
    void DrawModel(cRenderGroup &group);
    void DrawModelLines(cRenderGroup &group);
    void ForgetUnusedCopies(int all);

    GLuint m_frame, m_frameColour, m_frameDepth;        // the game's picture
    GLuint m_noVertices;                                // for shaders that make their vertices themselves
    GLuint m_movieProgram, m_movieTexture;
    int    m_movieWidth, m_movieHeight;
    unsigned char *m_moviePixels;
    cRGBA  m_background;
    int    m_checking;                                  // "/checkopengl"
    GLuint m_copyFrame;                                 // to read textures
    GLuint m_white;                                     // in place of a texture that is not there
    GLuint m_samplers[9];                               // how a texture goes on at its edges, see BindTexture
    GLuint m_flatProgram;
    cOpenGLUniform<16> m_flatTransform;
    cOpenGLUniform<1>  m_flatLeastAlpha;
    GLuint m_flatVertices, m_flatBuffer;
    sFlatVertex m_particles[512 * 6];                   // with the same texture and transparency
    int    m_numParticleVertices;
    GLuint m_volumeVertices, m_volumePoints, m_volumeIndices;
    GLenum m_stencilOps[3];                             // if the stencil test fails, if the depth test fails, if both pass
    GLenum m_stencilTest;
    int    m_stencilRef;
    int    m_overdrawMap;                               // "/overdraw": the stencil buffer counts everything that is drawn
    float  m_pixelShift;                                // "/halfpixel"
    int    m_transparencyOverride;                      // -1 = none
    eRenderPipeline m_pipeline;
    float  m_leastAlpha;

    sModelShader  m_modelShaders[NUM_MODEL_SHADERS];    // MODEL_...
    sModelValues  m_model;
    sShaderLight  m_shaderLights[8];
    unsigned      m_lightsNumber;                       // goes up when m_shaderLights change
    GLuint m_whiteCube;
    GLuint m_terrainVertices, m_terrainPoints, m_terrainIndices;
    unsigned m_terrainRevision;                         // of what is in m_terrainPoints, 0 = nothing
    GLuint m_lineBuffer;
    sCardVertices m_vertexCopies[MAX_BUFFERS];
    sCardBuffer m_indexCopies[MAX_BUFFERS];
    std::vector<sSharedBuffer> m_sharedBuffers;         // those without users are free
    unsigned m_shining;                                 // the lights that are on for what is drawn
    int    m_numShining, m_lightsValid;                 // of m_shaderLights
    int    m_lighting;
    int    m_colourOverrideOn;
    sColour m_colourOverride;
    cOpenGLTexture m_textures[MAX_TEXTURES];
};

void cOpenGLRenderer::GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const
{
    PlatformScreenSize(width, height, roomWidth, roomHeight);
    if (g_screenSize->fullScreen) {     // the window has all of its pixels
        PlatformWindowSize(width, height);
        roomWidth = width, roomHeight = height;
    }
}

int cOpenGLRenderer::ResizeOutput()
{
    const int width = g_screenSize->w, height = g_screenSize->h;
    if (!g_screenSize->fullScreen) {
        int windowWidth, windowHeight;
        PlatformWindowSize(windowWidth, windowHeight);
        if (width != windowWidth || height != windowHeight)
            PlatformSetWindowSize(width, height);
    }
    GLint most = 0, mostDepth = 0;
    gl.GetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
    gl.GetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &mostDepth);
    if (width < 1 || height < 1 || width > most || height > most || width > mostDepth || height > mostDepth)
        return 0;
    glState.OpenTexture(GL_TEXTURE_2D, m_frameColour);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    gl.BindRenderbuffer(GL_RENDERBUFFER, m_frameDepth);
    gl.RenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_frameColour, 0);
    gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_frameDepth);
    return gl.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

int cOpenGLRenderer::OpenOutput()
{
    if (!OpenRendererWindow(m_sizeIsOpen ? 0 : g_screenSize->w, m_sizeIsOpen ? 0 : g_screenSize->h, g_screenSize->fullScreen, 1))
        return 0;
    if (const char *missing = gl.Load()) {
        SetStartError("The graphics driver has no %s.", missing);
        return 0;
    }
    glState.Forget();
    m_checking = CmdLine_HasArg("/checkopengl");
    if (m_checking)
        fprintf(stderr, "OpenGL version: %s\n", (const char *)gl.GetString(GL_VERSION));
    PlatformSetVSync(g_screenSize->vSync && !CmdLine_HasArg("/fast") && !CmdLine_HasArg("/between"));     // not for tests, they need not take as long
    if (!g_screenSize->fullScreen || m_sizeIsOpen) {
        int width, height;
        PlatformWindowSize(width, height);
        if (g_screenSize->fullScreen && height * 5 > width * 4)     // a higher screen shows no more, but black bars
            height = width * 3 / 4;
        if (width > 0 && height > 0)
            SetScreenMode(g_screenSize, width, height, 32, g_screenSize->fullScreen);
    }

    gl.GenTextures(1, &m_frameColour);
    glState.OpenTexture(GL_TEXTURE_2D, m_frameColour);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.GenRenderbuffers(1, &m_frameDepth);
    gl.GenFramebuffers(1, &m_frame);
    if (!ResizeOutput()) {
        SetStartError("OpenGL cannot draw a picture with %d x %d pixels.", g_screenSize->w, g_screenSize->h);
        return 0;
    }

    gl.GenFramebuffers(1, &m_copyFrame);
    gl.GenVertexArrays(1, &m_noVertices);
    m_movieProgram = BuildOpenGLProgram("movie", sMovieVertexShader, sMovieFragmentShader);
    if (m_movieProgram == 0) {
        SetStartError("The graphics driver does not accept the shaders of the game.");
        return 0;
    }
    glState.UseProgram(m_movieProgram);
    gl.Uniform1i(gl.GetUniformLocation(m_movieProgram, "picture"), 0);

    m_flatProgram = BuildOpenGLProgram("flat", sFlatVertexShader, sFlatFragmentShader);
    if (m_flatProgram == 0) {
        SetStartError("The graphics driver does not accept the shaders of the game.");
        return 0;
    }
    glState.UseProgram(m_flatProgram);
    gl.Uniform1i(gl.GetUniformLocation(m_flatProgram, "picture"), 0);
    m_flatTransform.Find(m_flatProgram, "transform");
    m_flatLeastAlpha.Find(m_flatProgram, "leastAlpha");
    gl.GenVertexArrays(1, &m_flatVertices);
    glState.BindVertexArray(m_flatVertices);
    gl.GenBuffers(1, &m_flatBuffer);
    glState.BindVertexBuffer(m_flatBuffer);
    gl.VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(sFlatVertex), (const void *)offsetof(sFlatVertex, x));
    gl.VertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(sFlatVertex), (const void *)offsetof(sFlatVertex, colour));
    gl.VertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(sFlatVertex), (const void *)offsetof(sFlatVertex, uv));
    for (GLuint i = 0; i < 3; i++)
        gl.EnableVertexAttribArray(i);

    if (!PrepareModels()) {
        SetStartError("The graphics driver does not accept the shaders of the game.");
        return 0;
    }

    PrepareShadows();

    static const unsigned char white[4] = { 255, 255, 255, 255 };
    gl.GenTextures(1, &m_white);
    glState.OpenTexture(GL_TEXTURE_2D, m_white);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    gl.GenTextures(1, &m_whiteCube);
    glState.OpenTexture(GL_TEXTURE_CUBE_MAP, m_whiteCube);
    for (GLenum side = 0; side < 6; side++)
        gl.TexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + side, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    gl.TexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, 0);
    static const GLint edges[3] = { GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT };
    gl.GenSamplers(9, m_samplers);
    for (int i = 0; i < 9; i++) {
        gl.SamplerParameteri(m_samplers[i], GL_TEXTURE_WRAP_S, edges[i % 3]);
        gl.SamplerParameteri(m_samplers[i], GL_TEXTURE_WRAP_T, edges[i / 3]);
        gl.SamplerParameteri(m_samplers[i], GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        gl.SamplerParameteri(m_samplers[i], GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
    // A pixel of DirectX 8 has its middle in its corner. The bit less than a half keeps the edges on the same side of the pixels' middles.
    m_pixelShift = CmdLine_HasArg("/halfpixel") ? 0.5f - 1.0f / 256.0f : 0.0f;
    ResetStates();
    EraseBackSurface(7);
    CheckErrors("start");
    return 1;
}

void cOpenGLRenderer::Shutdown()
{
    EndMovie();
    for (cOpenGLTexture &texture : m_textures)
        texture.Delete();
    gl.DeleteFramebuffers(1, &m_copyFrame);
    glState.DeleteTexture(m_white);
    glState.DeleteTexture(m_whiteCube);
    gl.DeleteSamplers(9, m_samplers);
    glState.DeleteBuffer(m_flatBuffer);
    glState.DeleteVertexArray(m_flatVertices);
    ForgetUnusedCopies(1);
    glState.DeleteBuffer(m_lineBuffer);
    glState.DeleteBuffer(m_volumePoints);
    glState.DeleteBuffer(m_volumeIndices);
    glState.DeleteVertexArray(m_volumeVertices);
    glState.DeleteBuffer(m_terrainPoints);
    glState.DeleteBuffer(m_terrainIndices);
    glState.DeleteVertexArray(m_terrainVertices);
    for (sModelShader &shader : m_modelShaders) {
        gl.DeleteProgram(shader.program);
        shader.program = 0;
    }
    gl.DeleteProgram(m_flatProgram);
    gl.DeleteProgram(m_movieProgram);
    glState.DeleteVertexArray(m_noVertices);
    gl.DeleteFramebuffers(1, &m_frame);
    gl.DeleteRenderbuffers(1, &m_frameDepth);
    glState.DeleteTexture(m_frameColour);
    CheckErrors("end");
    m_lineBuffer = m_terrainVertices = m_terrainPoints = m_terrainIndices = 0;
    m_volumeVertices = m_volumePoints = m_volumeIndices = 0;
    m_flatProgram = m_flatVertices = m_flatBuffer = m_white = m_whiteCube = 0;
    m_movieProgram = m_noVertices = m_copyFrame = m_frame = m_frameDepth = m_frameColour = 0;
    cNoRenderer::Shutdown();
}

// Also needed for errors that change nothing one can see: "/checkopengl" names them, once for each picture.
void cOpenGLRenderer::CheckErrors(const char *where) const
{
    if (!m_checking)
        return;
    for (int i = 0; i < 8; i++) {
        const GLenum error = gl.GetError();
        if (error == GL_NO_ERROR)
            break;
        fprintf(stderr, "OpenGL: error 0x%04x, %s\n", error, where);
    }
}

int cOpenGLRenderer::BeginRendering()
{
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    ApplyViewport();
    return 1;
}

// `what`: 1 colour, 2 depth, 4 stencil; 8 = black instead of the background's colour, the original draws a rectangle for it.
int cOpenGLRenderer::EraseBackSurface(unsigned int what)
{
    GLbitfield parts = 0;
    if ((what & 7) && !(what & 8))
        SetCurrentViewport(0);              // the whole picture, made by Initialise; as the original
    if (what & (1 | 8)) {
        const float part = what & 8 ? 0.0f : 1.0f / 255.0f;
        parts |= GL_COLOR_BUFFER_BIT;
        gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl.ClearColor((float)m_background.r * part, (float)m_background.g * part, (float)m_background.b * part, 1.0f);
    }
    if (what & 2) {
        parts |= GL_DEPTH_BUFFER_BIT;
        glState.DepthMask(GL_TRUE);
        gl.ClearDepthf(1.0f);
    }
    if (what & 4) {
        parts |= GL_STENCIL_BUFFER_BIT;
        gl.StencilMask(0xff);
        gl.ClearStencil(0);
    }
    if (parts)
        gl.Clear(parts);
    if (what & 2)
        SetZBuffer(1);
    return 1;
}

int cOpenGLRenderer::DisplayBackSurface()
{
    char name[32];
    if (StateHash_PictureDue(name))
        SavePicture(name);

    if (gTimesActive) {     // otherwise its time would be lost in whichever call has to wait for it
        cTimed timed("Waiting for the graphics chip");
        gl.Finish();
    }

    // As large as the window allows without a change of shape; what is left stays black.
    const int width = g_screenSize->w, height = g_screenSize->h;
    int windowWidth, windowHeight;
    PlatformWindowSize(windowWidth, windowHeight);
    if (windowWidth > 0 && windowHeight > 0) {          // it is not while it is minimised
        int shownWidth = windowWidth, shownHeight = windowHeight;
        if (windowWidth * height > windowHeight * width)
            shownWidth = (windowHeight * width + height / 2) / height;
        else
            shownHeight = (windowWidth * height + width / 2) / width;
        const int x = (windowWidth - shownWidth) / 2, y = (windowHeight - shownHeight) / 2;
        PlatformSetPictureArea(x, y, shownWidth, shownHeight);
        gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_frame);
        gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl.ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        gl.Clear(GL_COLOR_BUFFER_BIT);
        gl.BlitFramebuffer(0, 0, width, height, x, y, x + shownWidth, y + shownHeight, GL_COLOR_BUFFER_BIT,
                           shownWidth == width && shownHeight == height ? GL_NEAREST : GL_LINEAR);
        PlatformShowPicture();
        gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    }
    CheckErrors("picture");
    return 1;
}

void cOpenGLRenderer::SavePicture(const char *name)
{
    const int width = g_screenSize->w, height = g_screenSize->h, row = width * 4;
    unsigned char *pixels = (unsigned char *)malloc((size_t)row * (size_t)height);
    if (pixels == 0)
        return;
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    gl.ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    for (size_t i = 0; i < (size_t)row * (size_t)height; i += 4) {      // to blue, green, red
        const unsigned char red = pixels[i];
        pixels[i] = pixels[i + 2];
        pixels[i + 2] = red;
    }
    const unsigned char *top = pixels + (ptrdiff_t)(height - 1) * row;  // OpenGL has the bottom row first
    if (name)
        SaveBitmap(name, top, -row, width, height);
    else
        SavePhoto(top, -row, width, height);
    free(pixels);
}

int cOpenGLRenderer::BeginMovie(int width, int height)
{
    EndMovie();
    GLint most = 0;
    gl.GetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
    if (width > most || height > most)
        return 0;
    m_moviePixels = (unsigned char *)malloc((size_t)width * (size_t)height * 4);
    if (m_moviePixels == 0)
        return 0;
    m_movieWidth = width;
    m_movieHeight = height;
    gl.GenTextures(1, &m_movieTexture);
    glState.OpenTexture(GL_TEXTURE_2D, m_movieTexture);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return 1;
}

void cOpenGLRenderer::EndMovie()
{
    if (m_movieTexture)
        glState.DeleteTexture(m_movieTexture);
    m_movieTexture = 0;
    free(m_moviePixels);
    m_moviePixels = 0;
    ResetStates();
}

void cOpenGLRenderer::ShowMoviePicture(const sMoviePicture &picture)
{
    if (m_movieTexture == 0 || picture.width != m_movieWidth || picture.height != m_movieHeight)
        return;
    cMovieFile::ToPixels(picture, m_moviePixels, m_movieWidth * 4);
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    gl.Viewport(0, 0, g_screenSize->w, g_screenSize->h);
    glState.Disable(GL_BLEND);
    glState.Disable(GL_CULL_FACE);
    glState.Disable(GL_DEPTH_TEST);
    glState.Disable(GL_STENCIL_TEST);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glState.BindSampler(0, 0);
    glState.OpenTexture(GL_TEXTURE_2D, m_movieTexture);
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_movieWidth, m_movieHeight, GL_RGBA, GL_UNSIGNED_BYTE, m_moviePixels);
    glState.UseProgram(m_movieProgram);
    glState.BindVertexArray(m_noVertices);
    gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    FinishRendering();
    DisplayBackSurface();
}

// ---- states and flat pictures

// The states nobody sets again for each thing that is drawn.
void cOpenGLRenderer::ResetStates()
{
    gl.FrontFace(GL_CW);
    SetCulling(1);
    SetZBufferBias(0);
    m_lighting = 1;
    SetStencilBuffer(0);
    SetStencilTestOp(STENCIL_TEST_ALWAYS);
    SetStencilWrites(0);
    glState.Disable(GL_DITHER);
    if (!gl.isES)
        glState.Enable(LR2_GL_TEXTURE_CUBE_MAP_SEAMLESS);
    m_pipeline = RENDER_PIPELINE_0;
    SetZBuffer(1);
    SetTransparency(0);
}

void cOpenGLRenderer::SetCurrentViewport(unsigned int viewport)
{
    cNoRenderer::SetCurrentViewport(viewport);
    ApplyViewport();
}

void cOpenGLRenderer::ApplyViewport()
{
    const cRect &area = m_viewports[m_currentViewport].area;
    gl.Viewport(area.x, g_screenSize->h - area.y - area.h, area.w, area.h);       // counted from below
}

void cOpenGLRenderer::SetZBuffer(int enable)
{
    if (enable == 1) {
        glState.Enable(GL_DEPTH_TEST);
        glState.DepthMask(GL_TRUE);
        glState.DepthFunc(GL_LEQUAL);
    } else {
        glState.Disable(GL_DEPTH_TEST);
        glState.DepthMask(GL_FALSE);
    }
}

void cOpenGLRenderer::SetZBufferWriteOnly()
{
    glState.DepthMask(GL_TRUE);
    glState.DepthFunc(GL_ALWAYS);
}

// In a mirrored picture the front faces turn the other way.
void cOpenGLRenderer::SetCulling(int enable)
{
    glState.CullFace(m_mirrored ? GL_FRONT : GL_BACK);
    if (enable)
        glState.Enable(GL_CULL_FACE);
    else
        glState.Disable(GL_CULL_FACE);
}

// Draws nearer to the camera than it is, for things that lie on others: `bias` of 65536 parts of the depth, which has 24 bits.
void cOpenGLRenderer::SetZBufferBias(unsigned int bias)
{
    if (bias > 16)
        bias = 16;
    glState.PolygonOffset(0.0f, (float)bias * -256.0f);
    if (bias)
        glState.Enable(GL_POLYGON_OFFSET_FILL);
    else
        glState.Disable(GL_POLYGON_OFFSET_FILL);
}

// 0 = solid, but pixels that are more than half transparent are left out. The other modes as in cPS2Renderer::SetTransparency.
void cOpenGLRenderer::SetTransparency(int mode)
{
    if (m_transparencyOverride != -1)
        mode = m_transparencyOverride;
    m_leastAlpha = mode == 0 ? 127.5f / 255.0f : 0.0f;
    glState.DepthMask(mode == 0 ? GL_TRUE : GL_FALSE);
    if (mode == 0) {
        glState.Disable(GL_BLEND);
        return;
    }
    glState.Enable(GL_BLEND);
    switch (mode) {
    case 1:
    case 7:
        glState.BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case 2:
        glState.BlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
        break;
    case 3:
        glState.BlendFunc(GL_SRC_ALPHA, GL_ONE);
        break;
    case 4:
        glState.BlendFunc(GL_ONE, GL_ONE);
        break;
    case 5:
        glState.BlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case 6:
        glState.BlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
        break;
    }
}

// So far only the parts for overlays, polygons and particles.
void cOpenGLRenderer::SetRenderPipeline(eRenderPipeline pipeline)
{
    if (pipeline == RENDER_PIPELINE_END_CURRENT) {
        if (m_pipeline > RENDER_PIPELINE_BEGIN_OVERLAYS || m_pipeline % 2 == 0)
            return;
        pipeline = (eRenderPipeline)(m_pipeline + 1);
    }
    switch (pipeline) {
    case RENDER_PIPELINE_3:                 // the shadows' volumes, then RenderShadow
        BindTexture(0, -1, 0);
        gl.ColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glState.DepthMask(GL_FALSE);
        SetCulling(0);
        m_leastAlpha = 0.0f;
        if (!m_overdrawMap) {
            SetStencilBuffer(1);
            SetStencilTestOp(STENCIL_TEST_ALWAYS);
            // Counts how many volumes begin in front of what is there and do not end in front of it.
            const GLenum in = m_mirrored ? GL_BACK : GL_FRONT, out = m_mirrored ? GL_FRONT : GL_BACK;
            gl.StencilOpSeparate(in, GL_KEEP, GL_KEEP, GL_INCR_WRAP);
            gl.StencilOpSeparate(out, GL_KEEP, GL_KEEP, GL_DECR_WRAP);
        }
        break;
    case RENDER_PIPELINE_4:
        gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        SetCulling(1);
        if (!m_overdrawMap) {
            SetStencilBuffer(0);
            SetStencilTestOp(STENCIL_TEST_ALWAYS);
            SetStencilWrites(0);
        }
        break;
    case RENDER_PIPELINE_11:                // shows the overdraw map: only where the count is 0, then 1 (12) and so on
        m_overdrawMap = 1;
        m_stencilRef = 0;
        SetStencilBuffer(1);
        SetStencilTestOp(STENCIL_TEST_EQUAL);
        SetStencilWrites(0);
        glState.CullFace(GL_BACK);
        break;
    case RENDER_PIPELINE_12:
        m_stencilRef++;
        SendStencil();
        break;
    case RENDER_PIPELINE_13:
        SetCulling(1);
        SetStencilTestOp(STENCIL_TEST_ALWAYS);
        break;
    case RENDER_PIPELINE_BEGIN_PARTICLES:
    case RENDER_PIPELINE_BEGIN_POLYGONS:
        SetCulling(0);
        m_lighting = 0;
        SetNoWorldMatrix();
        CalculateMatrices();
        break;
    case RENDER_PIPELINE_END_PARTICLES:
        DrawParticles();
        SetCulling(1);
        m_lighting = 1;
        break;
    case RENDER_PIPELINE_END_POLYGONS:
        SetCulling(1);
        m_lighting = 1;
        break;
    case RENDER_PIPELINE_BEGIN_OVERLAYS:
        SetZBuffer(0);
        glState.CullFace(GL_BACK);           // an overlay is not mirrored
        break;
    case RENDER_PIPELINE_END_OVERLAYS:
        SetCulling(1);
        SetZBuffer(1);
        break;
    default:
        break;
    }
    m_pipeline = pipeline;
}

// `addressing` is cTextureBlend's m_b7: the texture repeats to the right (1) and down (2), or mirrored (4, 8); otherwise its edge goes on.
// The texture that is shown for `texture`: an animated one has others in its place. 0 = none, so a white one.
const cOpenGLTexture *cOpenGLRenderer::GetShownTexture(int texture, int sides) const
{
    if (texture < 0)
        return 0;
    const cOpenGLTexture &shown = m_textures[m_redirection[texture]];
    return shown.m_sides == sides && shown.m_object != 0 ? &shown : 0;
}

void cOpenGLRenderer::BindTexture(unsigned int unit, int texture, int addressing)
{
    const int sides = unit == 2 ? 6 : 1;        // the shaders have cubes only there
    const cOpenGLTexture *const shown = GetShownTexture(texture, sides);
    const int right = (addressing & 5) == 1 ? 1 : (addressing & 5) == 4 ? 2 : 0;
    const int down = (addressing & 10) == 2 ? 1 : (addressing & 10) == 8 ? 2 : 0;
    if (sides == 6)
        glState.BindTexture(unit, GL_TEXTURE_CUBE_MAP, shown ? shown->m_object : m_whiteCube);
    else
        glState.BindTexture(unit, GL_TEXTURE_2D, shown ? shown->m_object : m_white);
    glState.BindSampler(unit, m_samplers[down * 3 + right]);
}

// In the clip space of Direct3D the nearest depth is 0, in that of OpenGL it is -1.
sMatrix4 cOpenGLRenderer::ToOpenGL(const sMatrix4 &toClipSpace) const
{
    const cRect &area = m_viewports[m_currentViewport].area;
    const float shiftX = m_pixelShift * 2.0f / (float)area.w, shiftY = m_pixelShift * -2.0f / (float)area.h;
    sMatrix4 matrix = toClipSpace;
    for (float (&row)[4] : matrix.m) {
        row[0] += row[3] * shiftX;
        row[1] += row[3] * shiftY;
        row[2] = row[2] * 2.0f - row[3];
    }
    return matrix;
}

// Draws a strip of triangles.
void cOpenGLRenderer::DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace)
{
    const sMatrix4 matrix = ToOpenGL(toClipSpace);
    glState.UseProgram(m_flatProgram);
    m_flatTransform.SetMatrix4(matrix.m[0]);
    m_flatLeastAlpha.Set(m_leastAlpha);
    glState.BindVertexArray(m_flatVertices);
    glState.BindVertexBuffer(m_flatBuffer);
    gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)count * sizeof(sFlatVertex)), vertices, GL_STREAM_DRAW);
    gl.DrawArrays(GL_TRIANGLE_STRIP, 0, count);
}

// From the pixels of the game's picture to clip space.
sMatrix4 cOpenGLRenderer::FromPixels() const
{
    const cRect &area = m_viewports[m_currentViewport].area;
    const float width = (float)area.w, height = (float)area.h;
    return { { { 2.0f / width, 0.0f, 0.0f, 0.0f }, { 0.0f, -2.0f / height, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f },
               { -1.0f - (float)area.x * 2.0f / width, 1.0f + (float)area.y * 2.0f / height, 0.0f, 1.0f } } };
}

// ---- particles

void cOpenGLRenderer::SetupParticleRendering(int texture, eTransparencyType mode, float, float)
{
    DrawParticles();
    SetTransparency(mode);
    BindTexture(0, texture, 0);
}

void cOpenGLRenderer::RenderParticle(cParticle &particle)
{
    sPoint corner[4];
    float depth;
    if (!GetParticleCorners(particle, corner, depth))
        return;
    if (m_numParticleVertices == (int)(sizeof(m_particles) / sizeof(m_particles[0])))
        DrawParticles();
    // The first and the last corner twice: so all particles are one strip.
    static const int order[6] = { 0, 0, 1, 2, 3, 3 };
    const cTextureUV *const uv = particle.m_tex.m_uv;
    for (int i : order)
        m_particles[m_numParticleVertices++] = { corner[i].x, corner[i].y, depth, 1.0f, particle.m_tint,
                                                 cTextureUV(uv[i & 1].u, uv[i >> 1].v) };
}

void cOpenGLRenderer::DrawParticles()
{
    if (m_numParticleVertices > 0)
        DrawFlat(m_particles, m_numParticleVertices, FromPixels());
    m_numParticleVertices = 0;
}

// ---- shadows

void cOpenGLRenderer::PrepareShadows()
{
    static const unsigned short corners[6] = { 0, 1, 2, 1, 3, 2 };
    static unsigned short indices[MAX_SHADOW_VERTICES / 4 * 6];
    for (int i = 0; i < MAX_SHADOW_VERTICES / 4 * 6; i++)
        indices[i] = (unsigned short)(i / 6 * 4 + corners[i % 6]);
    gl.GenVertexArrays(1, &m_volumeVertices);
    glState.BindVertexArray(m_volumeVertices);
    gl.GenBuffers(1, &m_volumePoints);
    gl.EnableVertexAttribArray(0);
    gl.GenBuffers(1, &m_volumeIndices);
    gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_volumeIndices);
    gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
}

void cOpenGLRenderer::SetStencilBuffer(int enable)
{
    if (enable == 1)
        glState.Enable(GL_STENCIL_TEST);
    else
        glState.Disable(GL_STENCIL_TEST);
}

void cOpenGLRenderer::SendStencil()
{
    gl.StencilFunc(m_stencilTest, m_stencilRef, 0xff);
    gl.StencilOp(m_stencilOps[0], m_stencilOps[1], m_stencilOps[2]);
}

void cOpenGLRenderer::SetStencilWrites(int)
{
    for (GLenum &op : m_stencilOps)
        op = GL_KEEP;
    SendStencil();
}

void cOpenGLRenderer::SetStencilTestOp(eStencilTestOp op)
{
    static const GLenum tests[8] = { GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS };
    m_stencilTest = tests[op];
    SendStencil();
}

// `when`: 0 the stencil test fails, 1 the depth test fails, 2 both pass.
void cOpenGLRenderer::SetStencilWriteOp(int when, int op, int value)
{
    static const GLenum ops[8] = { GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, GL_INCR_WRAP, GL_DECR_WRAP };
    m_stencilOps[when] = ops[op];
    if (op == STENCIL_WRITE_REPLACE)
        m_stencilRef = value;
    SendStencil();
}

// The volume that lies in the shadow of an object, as rectangles in the shadow buffer. Nothing of it is seen, see RENDER_PIPELINE_3.
void cOpenGLRenderer::RenderShadowVolume(int numVertices)
{
    cVertexBuffer &vertices = *GetShadowBuffer();
    CalculateMatrices();
    glState.UseProgram(m_flatProgram);
    m_flatTransform.SetMatrix4(ToOpenGL(m_worldViewProjection).m[0]);
    m_flatLeastAlpha.Set(0.0f);
    glState.BindVertexArray(m_volumeVertices);
    glState.BindVertexBuffer(m_volumePoints);
    gl.BufferData(GL_ARRAY_BUFFER, numVertices * vertices.GetVertexSize(), vertices.GetVertexOffset(0), GL_STREAM_DRAW);
    gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, vertices.GetVertexSize(), (const void *)(size_t)vertices.GetVectorOffset());
    gl.DrawElements(GL_TRIANGLES, numVertices / 4 * 6, GL_UNSIGNED_SHORT, 0);
}

// Darkens what lies in at least one of the volumes.
void cOpenGLRenderer::RenderShadow()
{
    const cRect &area = m_viewports[m_currentViewport].area;
    const float left = (float)area.x, top = (float)area.y, right = left + (float)area.w, bottom = top + (float)area.h;
    const cBGRA colour(255, 255, 255, 48);
    const cTextureUV uv(0.0f, 0.0f);
    const sFlatVertex vertices[4] = { { left, top, 0.0f, 1.0f, colour, uv }, { right, top, 0.0f, 1.0f, colour, uv },
                                      { left, bottom, 0.0f, 1.0f, colour, uv }, { right, bottom, 0.0f, 1.0f, colour, uv } };
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    SetZBuffer(0);
    if (!m_overdrawMap) {
        m_stencilRef = 1;
        SetStencilWrites(0);
        SetStencilTestOp(STENCIL_TEST_LESSEQUAL);
    }
    glState.Enable(GL_BLEND);
    glState.BlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
    DrawFlat(vertices, 4, FromPixels());
    SetZBuffer(1);
}

// ---- overlays and polygons

void cOpenGLRenderer::RenderOverlay(sOverlayProps &props, cTextureBlends &blends)
{
    const cRect &area = m_viewports[m_currentViewport].area;
    sPoint corner[4];
    cTextureUV uv[4];
    if (GetOverlayCorners(props, sPoint((float)area.x, (float)area.y), sPoint((float)area.w, (float)area.h), corner, uv) == 0)
        return;
    SetTransparency(props.i44 == 7 && props.colour.a == 255 ? 0 : props.i44);
    glState.DepthMask(GL_FALSE);
    BindTexture(0, blends.m_blends[0].m_state.m_texture, blends.m_blends[0].m_state.m_b7);
    sFlatVertex vertices[4];
    for (int i = 0; i < 4; i++)
        vertices[i] = { corner[i].x, corner[i].y, 1.0f, 1.0f, props.colour, uv[i] };
    DrawFlat(vertices, 4, FromPixels());
}

// A triangle or a rectangle in the world. The game has no polygons of the other kinds: with two textures (1, 3, 5, 7) or in screen space
// (4 to 7).
void cOpenGLRenderer::RenderPolygon(cPolygon &polygon)
{
    sFlatVertex vertices[4];
    int count, texture;
    if (polygon.m_kind == 0) {
        const sRenderTri &triangle = (const sRenderTri &)polygon;
        count = 3;
        texture = triangle.m_material;
        for (int i = 0; i < 3; i++) {
            const sTriVertex &v = triangle.v[i];
            vertices[i] = { v.pos.x, v.pos.y, v.pos.z, 1.0f, v.colour, v.uv };
        }
    } else if (polygon.m_kind == 2) {
        const sRenderQuad &quad = (const sRenderQuad &)polygon;
        count = 4;
        texture = quad.m_material;
        for (int i = 0; i < 4; i++) {
            const sQuadVertex &v = quad.v[i];
            vertices[i] = { v.pos.x, v.pos.y, v.pos.z, 1.0f, v.colour, cTextureUV(v.u, v.v) };
        }
    } else {
        return;
    }
    if (!(polygon.m_flags.m_bits & 0x80))
        SetTransparency(polygon.m_mode);
    BindTexture(0, texture, 0);
    CalculateMatrices();
    DrawFlat(vertices, count, m_worldViewProjection);
}

// ---- models

static const unsigned int sLayerUnits[4] = { 0, 1, 3, 4 };       // of the textures of the terrain; 2 is for cubes, see BindTexture

int cOpenGLRenderer::PrepareModels()
{
    static_assert(sizeof(sModelMaterial) == 4 * 4 * sizeof(float) && sizeof(sShaderLight) == 6 * 4 * sizeof(float), "as in the shader");
    for (int kind = 0; kind < NUM_MODEL_SHADERS; kind++) {
        const int layers = kind < MODEL_TERRAIN ? 0 : kind - MODEL_TERRAIN + 1;
        char settings[64];
        snprintf(settings, sizeof(settings), "#define SECOND %d\n#define HOLES %d\n#define LAYERS %d\n", !layers && (kind & MODEL_SECOND) ? 1 : 0,
                 !layers && (kind & MODEL_HOLES) ? 1 : 0, layers);
        sModelShader &shader = m_modelShaders[kind];
        const GLuint program = shader.program = BuildOpenGLProgram(layers ? "terrain" : "model", sModelVertexShader, sModelFragmentShader, settings);
        if (program == 0)
            return 0;
        glState.UseProgram(program);
        gl.Uniform1i(gl.GetUniformLocation(program, "picture"), 0);
        gl.Uniform1i(gl.GetUniformLocation(program, "second"), 1);          // what a shader does not have is left out
        gl.Uniform1i(gl.GetUniformLocation(program, "secondCube"), 2);
        gl.Uniform1i(gl.GetUniformLocation(program, "picture1"), (GLint)sLayerUnits[1]);
        gl.Uniform1i(gl.GetUniformLocation(program, "picture2"), (GLint)sLayerUnits[2]);
        gl.Uniform1i(gl.GetUniformLocation(program, "picture3"), (GLint)sLayerUnits[3]);
        shader.secondFrom.Find(program, "secondFrom");
        shader.secondTransform.Find(program, "secondTransform");
        shader.isCube.Find(program, "isCube");
        shader.combine.Find(program, "combine");
        shader.materialAlpha.Find(program, "materialAlpha");
        shader.transform.Find(program, "transform");
        shader.toCamera.Find(program, "toCamera");
        shader.turnNormal.Find(program, "turnNormal");
        shader.material.Find(program, "material");
        shader.numLights.Find(program, "numLights");
        shader.leastAlpha.Find(program, "leastAlpha");
        shader.lights = gl.GetUniformLocation(program, "lights");
        shader.lightsNumber = 0;
    }
    m_model = sModelValues();
    gl.GenBuffers(1, &m_lineBuffer);

    gl.GenVertexArrays(1, &m_terrainVertices);
    glState.BindVertexArray(m_terrainVertices);
    gl.GenBuffers(1, &m_terrainPoints);
    m_terrainRevision = 0;
    gl.GenBuffers(1, &m_terrainIndices);
    gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_terrainIndices);
    glState.BindVertexBuffer(m_terrainPoints);
    gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(sTerrainPoint), (const void *)offsetof(sTerrainPoint, position));
    gl.VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(sTerrainPoint), (const void *)offsetof(sTerrainPoint, normal));
    gl.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(sTerrainPoint), (const void *)offsetof(sTerrainPoint, weights));
    gl.VertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(sTerrainPoint), (const void *)offsetof(sTerrainPoint, uv));
    for (GLuint i = 0; i < 4; i++)
        gl.EnableVertexAttribArray(i);
    m_lightsValid = 0;
    return 1;
}

void cOpenGLRenderer::SetProjectionMatrix(float scale, float fovX, float fovY, float nearClip, float farClip, int perspective)
{
    cNoRenderer::SetProjectionMatrix(scale, fovX, fovY, nearClip, farClip, perspective);
    SetCulling(1);          // the picture may be mirrored now
}

void cOpenGLRenderer::SetViewMatrix(const Matrix *rotation, const Vector *position)
{
    cNoRenderer::SetViewMatrix(rotation, position);
    m_lightsValid = 0;
}

// A light also shines right after it was switched on, until the next SetupLights chooses.
void cOpenGLRenderer::SwitchShining(int light, int on)
{
    if (light < 0)
        return;
    if (on)
        m_shining |= 1u << light;
    else
        m_shining &= ~(1u << light);
    m_lightsValid = 0;
}

int cOpenGLRenderer::CreateLight()
{
    const int light = cNoRenderer::CreateLight();
    SwitchShining(light, 1);
    return light;
}

void cOpenGLRenderer::DeleteLight(int light)
{
    cNoRenderer::DeleteLight(light);
    SwitchShining(light, 0);
}

void cOpenGLRenderer::SetLight(int light, const sLightSettings &settings)
{
    cNoRenderer::SetLight(light, settings);
    m_lightsValid = 0;
}

void cOpenGLRenderer::SwitchLight(int light, int on)
{
    cNoRenderer::SwitchLight(light, on);
    SwitchShining(light, on);
}

void cOpenGLRenderer::SetupLights(const Vector *position, float radius, int solidShadow, cActiveLights &active)
{
    cNoRenderer::SetupLights(position, radius, solidShadow, active);
    if (m_shining != active.mask) {
        m_shining = active.mask;
        m_lightsValid = 0;
    }
}

static sVector4 ToVector4(const sColour &colour, float w)
{
    return { colour.r, colour.g, colour.b, w };
}

// The lights as the shader wants them, in the space of the camera.
void cOpenGLRenderer::SendLights()
{
    if (m_lightsValid)
        return;
    const float (&v)[4][4] = m_view.m;
    m_numShining = 0;
    for (int i = 0; i < MAX_LIGHTS && m_numShining < 8; i++) {
        if (!(m_shining >> i & 1))
            continue;
        const sLightSettings &from = m_lights[i].settings;
        sShaderLight &light = m_shaderLights[m_numShining++];
        const Vector &p = from.position;
        Vector d = from.direction;
        light.ambient = ToVector4(from.ambient, 0.0f);
        light.diffuse = ToVector4(from.diffuse, from.attenuation);
        light.specular = ToVector4(from.specular, 0.0f);
        light.position = { 0.0f, 0.0f, 0.0f, 0.0f };
        light.direction = { 0.0f, 0.0f, 0.0f, from.range };
        light.cone = { 0.0f, 0.0f, 0.0f, 0.0f };
        if (from.type != LIGHT_DIRECTIONAL)
            light.position = { p.x * v[0][0] + p.y * v[1][0] + p.z * v[2][0] + v[3][0], p.x * v[0][1] + p.y * v[1][1] + p.z * v[2][1] + v[3][1],
                               p.x * v[0][2] + p.y * v[1][2] + p.z * v[2][2] + v[3][2], from.type == LIGHT_SPOT ? 2.0f : 1.0f };
        if (from.type != LIGHT_POINT) {
            d.Normalise();
            light.direction = { d.x * v[0][0] + d.y * v[1][0] + d.z * v[2][0], d.x * v[0][1] + d.y * v[1][1] + d.z * v[2][1],
                                d.x * v[0][2] + d.y * v[1][2] + d.z * v[2][2], from.range };
        }
        if (from.type == LIGHT_SPOT)
            light.cone = { cosf(from.cone.theta * 0.5f), cosf(from.cone.phi * 0.5f), from.cone.falloff, 0.0f };
    }
    m_lightsNumber++;
    m_lightsValid = 1;
}

// Makes one of the shaders for models the current one and sends what has changed since it was used last.
sModelShader &cOpenGLRenderer::UseModelShader(int kind)
{
    sModelShader &shader = m_modelShaders[kind];
    glState.UseProgram(shader.program);
    shader.transform.SetMatrix4(m_model.transform.m[0]);
    shader.toCamera.SetMatrix4(m_model.toCamera.m[0]);
    shader.turnNormal.SetMatrix3(m_model.turnNormal[0]);
    shader.material.SetVectors(&m_model.material.glow.x, 4);
    shader.materialAlpha.Set(m_model.materialAlpha);
    shader.numLights.Set(m_model.numLights);
    if (shader.lightsNumber != m_lightsNumber) {
        if (m_numShining > 0)
            gl.Uniform4fv(shader.lights, m_numShining * 6, &m_shaderLights[0].position.x);
        shader.lightsNumber = m_lightsNumber;
    }
    return shader;
}

void cOpenGLRenderer::SetMaterialColourOverride(cRGBA colour)
{
    const float part = 1.0f / 255.0f;
    m_colourOverrideOn = 1;
    m_colourOverride = sColour((float)colour.r * part, (float)colour.g * part, (float)colour.b * part, (float)colour.a * part);
}

void cOpenGLRenderer::FinaliseRenderGroup(cRenderGroup &group)
{
    if (group.fc->GetFlags() & 4)
        group.m_flags.m_flag9 = 1;
    CreateRenderSetup(group);
}

// As in the DirectX renderer: only a cube texture can show where the normals point.
void cOpenGLRenderer::SetTextureCoordModifier(cTextureBlend *blend, eTextureModifier modifier)
{
    const int texture = blend->m_state.m_texture;
    if (texture < 0 || m_textures[texture].m_sides != 6)
        modifier = TEXTURE_MODIFIER_NONE;
    cNoRenderer::SetTextureCoordModifier(blend, modifier);
}

// `vertexGlow`: the colours of the vertices are light of their own. `vertexDiffuse`: they are the colour of the material.
void cOpenGLRenderer::ApplyMaterial(cMaterial &material, int vertexGlow, int vertexDiffuse)
{
    const cMatPropBlock &props = material.props;
    sColour ambient = props.m_colour0, diffuse = props.m_colour10, glow = props.m_lightColour;
    float alpha = 1.0f - material.GetTransparency(), power = props.m_unknown40;
    if (m_colourOverrideOn) {
        ambient = diffuse = glow = m_colourOverride;
        alpha = m_colourOverride.a;
        power = 0.0f;
        vertexGlow = 0;
    }
    if (vertexGlow)
        glow = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    glow.r += ambient.r * m_ambientLight.r;
    glow.g += ambient.g * m_ambientLight.g;
    glow.b += ambient.b * m_ambientLight.b;
    m_model.material = { ToVector4(glow, vertexGlow ? 1.0f : 0.0f), ToVector4(ambient, vertexDiffuse ? 1.0f : 0.0f), ToVector4(diffuse, alpha),
                         ToVector4(props.m_colour20, power) };
    SetTransparency(props.m_blendMode);
    m_model.materialAlpha = alpha;
}

void cOpenGLRenderer::Release(sCardBuffer &copy)
{
    if (copy.shared) {
        sSharedBuffer &shared = m_sharedBuffers[(size_t)copy.shared - 1];
        if (--shared.users == 0)
            glState.DeleteBuffer(shared.object);
        copy.object = 0;
    } else {
        glState.DeleteBuffer(copy.object);
    }
    copy.revision = 0;
    copy.offset = 0;
    copy.shared = 0;
}

// Into a buffer of its own.
void cOpenGLRenderer::SendAlone(sCardBuffer &copy, const void *data, int bytes, GLenum usage)
{
    if (copy.shared)
        Release(copy);
    if (copy.object == 0)
        gl.GenBuffers(1, &copy.object);
    glState.BindVertexBuffer(copy.object);      // OpenGL takes indices there as well, and that belongs to no layout
    gl.BufferData(GL_ARRAY_BUFFER, bytes, data, usage);
}

// Sends the vertices to the graphics card if they have changed, and makes their layout the current one.
void cOpenGLRenderer::BindPoints(cMemoryVertexBuffer &vertices, int coordinates)
{
    sCardVertices &vertexCopy = m_vertexCopies[&vertices - m_vertexBuffers];
    if (vertexCopy.layout == 0)
        gl.GenVertexArrays(1, &vertexCopy.layout);
    glState.BindVertexArray(vertexCopy.layout);
    const int flags = vertices.GetFlags(), size = vertices.GetVertexSize();
    if (vertexCopy.revision != vertices.m_revision) {
        cTimed timed("Sending points");
        if (vertexCopy.shared || vertexCopy.object == 0)
            vertexCopy.size = 0;        // the layout is for another buffer
        SendAlone(vertexCopy, vertices.GetVertexOffset(0), vertices.GetNumVertices() * size, vertices.m_modifiable ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
        vertexCopy.revision = vertices.m_revision;
    }
    const int numCoordinates = (flags & 8) ? vertices.GetNumTextureCoords() : 0;
    if (vertexCopy.flags != flags || vertexCopy.size != size || vertexCopy.numCoordinates != numCoordinates || vertexCopy.coordinates != coordinates) {
        const bool hasNormal = (flags & 2) != 0, hasColour = (flags & 0x14) != 0, hasPlace = coordinates < numCoordinates;
        glState.BindVertexBuffer(vertexCopy.object);
        const size_t begin = vertexCopy.offset;
        const auto Attribute = [size, begin](GLuint index, bool there, GLint count, GLenum type, GLboolean normalised, int offset) {
            if (there) {
                gl.VertexAttribPointer(index, count, type, normalised, size, (const void *)(begin + (size_t)offset));
                gl.EnableVertexAttribArray(index);
            } else {
                gl.DisableVertexAttribArray(index);
            }
        };
        Attribute(0, true, 3, GL_FLOAT, GL_FALSE, vertices.GetVectorOffset());
        Attribute(1, hasNormal, 3, GL_FLOAT, GL_FALSE, hasNormal ? vertices.GetNormalOffset() : 0);
        Attribute(2, hasColour, 4, GL_UNSIGNED_BYTE, GL_TRUE, hasColour ? vertices.GetColourOffset() : 0);
        Attribute(3, hasPlace, 2, GL_FLOAT, GL_FALSE,
                  hasPlace ? vertices.GetTextureCoordsOffset() + coordinates * (int)sizeof(cTextureUV) : 0);
        vertexCopy.flags = flags;
        vertexCopy.size = size;
        vertexCopy.numCoordinates = numCoordinates;
        vertexCopy.coordinates = coordinates;
    }
}

void cOpenGLRenderer::SendIndices(const cMemoryPrimitiveBuffer &indices)
{
    sCardBuffer &copy = m_indexCopies[&indices - m_primitiveBuffers];
    if (copy.revision == indices.m_revision)
        return;
    cTimed timed("Sending indices");
    SendAlone(copy, indices.GetIndices(), indices.GetNumIndices() * (int)sizeof(unsigned short), GL_STATIC_DRAW);
    copy.revision = indices.m_revision;
}

void cOpenGLRenderer::BindModel(cRenderGroup &group, int coordinates)
{
    cMemoryVertexBuffer &vertices = *static_cast<cMemoryVertexBuffer *>(group.GetVertexBuffer());
    const cMemoryPrimitiveBuffer &indices = *static_cast<cMemoryPrimitiveBuffer *>(group.GetPrimitiveBuffer());
    SendIndices(indices);
    BindPoints(vertices, coordinates);

    sCardVertices &vertexCopy = m_vertexCopies[&vertices - m_vertexBuffers];
    // What stands for the parts that vertices do not have. Models with them may have changed it.
    if (!(vertexCopy.flags & 2))
        gl.VertexAttrib4f(1, 0.0f, 0.0f, 0.0f, 0.0f);
    if (!(vertexCopy.flags & 0x14))
        gl.VertexAttrib4f(2, 1.0f, 1.0f, 1.0f, 1.0f);
    if (coordinates >= vertexCopy.numCoordinates)
        gl.VertexAttrib4f(3, 0.0f, 0.0f, 0.0f, 0.0f);

    const GLuint object = m_indexCopies[&indices - m_primitiveBuffers].object;
    if (vertexCopy.indices != object) {
        gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, object);
        vertexCopy.indices = object;
    }
}

// Everything that is loaded and does not change, so that no picture of a race has to wait for it when it comes into sight.
void cOpenGLRenderer::SendEverything()
{
    cTimed timed("Sending everything");
    // First how much it is, then all of it into one buffer.
    char *all = 0;
    size_t size = 0;
    sSharedBuffer shared = { 0, 0 };
    size_t number = 0;
    while (number < m_sharedBuffers.size() && m_sharedBuffers[number].users != 0)
        number++;
    const auto Add = [&](sCardBuffer &copy, unsigned revision, const void *data, int bytes) {
        if (copy.revision == revision || bytes == 0)
            return false;
        if (all) {
            Release(copy);
            memcpy(all + size, data, (size_t)bytes);
            copy.object = shared.object;
            copy.revision = revision;
            copy.offset = size;
            copy.shared = (int)number + 1;
            shared.users++;
        }
        size += ((size_t)bytes + 15) & ~(size_t)15;
        return true;
    };
    const auto AddAll = [&]() {
        size = 0;
        for (int i = 0; i < MAX_BUFFERS; i++) {
            cMemoryVertexBuffer &vertices = m_vertexBuffers[i];
            const cMemoryPrimitiveBuffer &indices = m_primitiveBuffers[i];
            if (vertices.m_inUse && !vertices.m_modifiable
                && Add(m_vertexCopies[i], vertices.m_revision, vertices.GetVertexOffset(0), vertices.GetNumVertices() * vertices.GetVertexSize()))
                m_vertexCopies[i].size = 0;
            if (indices.m_inUse)
                Add(m_indexCopies[i], indices.m_revision, indices.GetIndices(), indices.GetNumIndices() * (int)sizeof(unsigned short));
        }
    };
    AddAll();
    if (size > 0)
        all = (char *)calloc(size, 1);
    if (all) {              // else each is sent when it comes into sight
        gl.GenBuffers(1, &shared.object);
        AddAll();
        glState.BindVertexBuffer(shared.object);
        gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)size, all, GL_STATIC_DRAW);
        free(all);
        if (number == m_sharedBuffers.size())
            m_sharedBuffers.push_back(shared);
        else
            m_sharedBuffers[number] = shared;
        for (int i = 0; i < MAX_BUFFERS; i++)
            if (m_vertexCopies[i].shared == (int)number + 1)
                BindPoints(m_vertexBuffers[i], 0);          // makes the layout; most have only these coordinates
    }
    if (terrainShadowList->count > 0 && m_terrainRevision != cTerrain2::s_revision)
        SendTerrainPoints(**ObjectAt<cTerrain2 *>(terrainShadowList->GetElement(0)));
    CheckErrors("loading");
}

void cOpenGLRenderer::DrawModel(cRenderGroup &group)
{
    static const GLenum types[6] = { GL_TRIANGLES, GL_TRIANGLE_STRIP, GL_TRIANGLE_FAN, GL_LINES, GL_LINE_STRIP, GL_POINTS };
    const ePrimitiveType type = group.GetPrimitiveBuffer()->GetType();
    const sCardBuffer &copy = m_indexCopies[static_cast<const cMemoryPrimitiveBuffer *>(group.GetPrimitiveBuffer()) - m_primitiveBuffers];
    gl.DrawElements(types[type], group.GetNumIndices(type), GL_UNSIGNED_SHORT, (const void *)copy.offset);
}

// Is the triangle seen from behind? `matrix` takes its corners to clip space.
static int IsFromBehind(const sMatrix4 &matrix, const Vector *const (&corners)[3])
{
    float x[3], y[3], w[3];
    for (int i = 0; i < 3; i++) {
        const Vector &v = *corners[i];
        const float (&m)[4][4] = matrix.m;
        x[i] = v.x * m[0][0] + v.y * m[1][0] + v.z * m[2][0] + m[3][0];
        y[i] = v.x * m[0][1] + v.y * m[1][1] + v.z * m[2][1] + m[3][1];
        w[i] = v.x * m[0][3] + v.y * m[1][3] + v.z * m[2][3] + m[3][3];
    }
    return x[0] * (y[1] * w[2] - y[2] * w[1]) + x[1] * (y[2] * w[0] - y[0] * w[2]) + x[2] * (y[0] * w[1] - y[1] * w[0]) >= 0.0f;
}

// The edges of the triangles; OpenGL ES has no other way to draw them. Lines have no front, so the triangles that are seen from behind are
// left out here.
void cOpenGLRenderer::DrawModelLines(cRenderGroup &group)
{
    const cPrimitiveBuffer &primitives = *group.GetPrimitiveBuffer();
    const ePrimitiveType type = primitives.GetType();
    const unsigned short *indices = primitives.GetIndices();
    const int triangles = group.GetNumPrimitives(), both = group.GetFlags().m_flag5;
    cVertexBuffer &vertices = *group.GetVertexBuffer();
    if (type > 2) {
        DrawModel(group);
        return;
    }
    const size_t bytes = (size_t)triangles * 6 * sizeof(unsigned short);
    unsigned short *lines = (unsigned short *)malloc(bytes);
    if (lines == 0)
        return;
    int count = 0;
    for (int i = 0; i < triangles; i++) {
        const unsigned short a = indices[type == 0 ? i * 3 : type == 1 ? i : 0];
        const unsigned short b = indices[type == 0 ? i * 3 + 1 : i + 1], c = indices[type == 0 ? i * 3 + 2 : i + 2];
        if (a == b || b == c || c == a)         // only there to join two parts of a strip
            continue;
        const Vector *const corners[3] = { vertices.GetVector(a), vertices.GetVector(b), vertices.GetVector(c) };
        const int turned = (type == 1 && i % 2 == 1) != (m_mirrored != 0);      // every other triangle of a strip, all in a mirrored picture
        if (!both && IsFromBehind(m_worldViewProjection, corners) != turned)
            continue;
        const unsigned short edges[6] = { a, b, b, c, c, a };
        for (unsigned short edge : edges)
            lines[count++] = edge;
    }
    gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_lineBuffer);
    m_vertexCopies[static_cast<cMemoryVertexBuffer *>(&vertices) - m_vertexBuffers].indices = 0;
    gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)((size_t)count * sizeof(unsigned short)), lines, GL_STREAM_DRAW);
    gl.DrawElements(GL_LINES, count, GL_UNSIGNED_SHORT, 0);
    free(lines);
}

void cOpenGLRenderer::SendMatrices()
{
    CalculateMatrices();
    const float (&m)[4][4] = m_worldView.m;
    m_model.transform = ToOpenGL(m_worldViewProjection);
    if (memcmp(&m_model.toCamera, &m_worldView, sizeof(m_worldView)) == 0)
        return;
    m_model.toCamera = m_worldView;
    // How normals turn: the cofactors of the matrix by its determinant.
    float (&turn)[3][3] = m_model.turnNormal, size = 0.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            const int i1 = (i + 1) % 3, i2 = (i + 2) % 3, j1 = (j + 1) % 3, j2 = (j + 2) % 3;
            turn[i][j] = m[i1][j1] * m[i2][j2] - m[i1][j2] * m[i2][j1];
        }
    for (int j = 0; j < 3; j++)
        size += m[0][j] * turn[0][j];
    if (size != 0.0f)
        for (float (&row)[3] : turn)
            for (float &value : row)
                value /= size;
}

// Can a pixel of the model be more transparent than m_leastAlpha?
int cOpenGLRenderer::HasHoles(cRenderGroup &group, const sTexturePass &pass) const
{
    if (m_leastAlpha <= 0.0f || pass.blend != TEXTURE_BLEND_MATERIAL || pass.combine == COMBINE_REFLECTION)
        return 0;
    const cTextureBlend *const plain = pass.plain >= 0 ? group.m_textureBlends.GetBlend(pass.plain) : 0;
    const cOpenGLTexture *const texture = GetShownTexture(plain ? plain->m_state.m_texture : -1, 1);
    if (pass.combine == COMBINE_SECOND || (texture && !texture->m_solid))
        return 1;
    if (pass.combine != COMBINE_PLAIN)
        return 0;
    const int hasColours = (group.GetVertexBuffer()->GetFlags() & 0x14) != 0;
    if (m_model.numLights < 0 || m_model.material.ambient.w != 0.0f)
        return hasColours;          // the vertices say how transparent it is
    return m_model.material.diffuse.w < 0.51f;
}

// Sets up the textures and draws the model once.
void cOpenGLRenderer::DrawPass(cRenderGroup &group, const sTexturePass &pass)
{
    const cTextureBlend *const plain = pass.plain >= 0 ? group.m_textureBlends.GetBlend(pass.plain) : 0;
    const cTextureBlend *const second = pass.second >= 0 ? group.m_textureBlends.GetBlend(pass.second) : 0;
    int from = 0, cube = 0;
    sMatrix4 matrix;
    BindTexture(0, plain ? plain->m_state.m_texture : -1, plain ? plain->m_state.m_b7 : 0);
    BindModel(group, plain ? plain->m_state.m_b6 & 0xf : 0);
    if (second) {
        const int texture = second->m_state.m_texture;
        cube = texture >= 0 && m_textures[texture].m_sides == 6;
        from = second->m_state.m_b6 >> 4 == 1 ? 1 : 2;
        GetTextureTransform(pass.second, cube, matrix);
        BindTexture(cube ? 2 : 1, texture, second->m_state.m_b7);
    }
    sModelShader &shader = UseModelShader((second || pass.combine >= COMBINE_SECOND ? MODEL_SECOND : 0) | (HasHoles(group, pass) ? MODEL_HOLES : 0));
    if (second)
        shader.secondTransform.SetMatrix4(matrix.m[0]);
    shader.secondFrom.Set(from);
    shader.isCube.Set(cube);
    shader.combine.Set(pass.combine);
    if (pass.blend != TEXTURE_BLEND_MATERIAL) {
        glState.Enable(GL_BLEND);
        if (pass.blend == TEXTURE_BLEND_ADD)
            glState.BlendFunc(GL_ONE, GL_ONE);
        else
            glState.BlendFunc(GL_ZERO, pass.blend == TEXTURE_BLEND_DARKEN ? GL_ONE_MINUS_SRC_COLOR : GL_SRC_COLOR);
    }
    shader.leastAlpha.Set(m_leastAlpha);
    DrawModel(group);
}

// The states change in the order of the DirectX renderer: a solid material writes the depth even if the group's flag 4 is set.
void cOpenGLRenderer::ProcessAndRenderGeometry(cRenderGroup &group)
{
    const sRenderGroupFlags flags = group.GetFlags();
    cMaterial &material = *GetMaterial((short)group.f4);
    if (flags.m_flag5)
        SetCulling(0);
    if (flags.m_noZTest)
        glState.DepthFunc(GL_ALWAYS);
    if (flags.m_flag4)
        glState.DepthMask(GL_FALSE);
    if (flags.m_flag0)
        SetZBufferBias(2);

    sTexturePass passes[2];
    const int count = GetTexturePasses(group.GetMapTypes(), passes);
    const int hasColours = (group.GetVertexBuffer()->GetFlags() & 0x14) != 0;
    ForgetTextureTransforms();
    material.Animate(0);
    ApplyMaterial(material, flags.m_flag9, passes[0].combine == COMBINE_REFLECTION && hasColours);
    SendLights();
    m_model.numLights = m_lighting && !flags.m_flag6 ? m_numShining : -1;

    SendMatrices();

    if (!flags.m_flag2)
        for (int i = 0; i < count; i++)
            DrawPass(group, passes[i]);
    if (flags.m_flag1) {
        const sColour &light = material.props.m_lightColour;
        cRGBA colour;
        colour.r = (unsigned char)FloatToInt(light.r * 255.0f);
        colour.g = (unsigned char)FloatToInt(light.g * 255.0f);
        colour.b = (unsigned char)FloatToInt(light.b * 255.0f);
        colour.a = (unsigned char)FloatToInt((1.0f - material.GetTransparency()) * 255.0f);
        SetMaterialColourOverride(colour);
        material.Animate(0);
        ApplyMaterial(material, 0, 0);
        BindTexture(0, -1, 0);
        BindModel(group, 0);
        sModelShader &shader = UseModelShader(m_leastAlpha > 0.0f ? MODEL_HOLES : 0);
        shader.combine.Set(COMBINE_PLAIN);
        shader.leastAlpha.Set(m_leastAlpha);
        DrawModelLines(group);
        RemoveMaterialColourOverride();
        RemoveTransparencyOverride();
    }

    if (flags.m_flag5)
        SetCulling(1);
    if (flags.m_noZTest)
        glState.DepthFunc(GL_LEQUAL);
    if (flags.m_flag4)
        glState.DepthMask(GL_TRUE);
    if (flags.m_flag0)
        SetZBufferBias(0);
}

// ---- terrain

void cOpenGLRenderer::RenderTerrain(cTerrain2 *terrain)
{
    cActiveLights lights;
    SetWorldMatrix(terrain->m_physics->GetRotationMat(), terrain->m_physics->GetPosition());
    SetupLights(gCurrentCamera->GetPosition(), 1000.0f, 0, lights);
    SetTransparency(4);
    SetZBuffer(1);

    // White; the weights of the layers darken it.
    const cRGBA &light = terrain->m_shade.f04;
    const float part = 1.0f / 255.0f;
    m_model.material = { { (float)light.r * part, (float)light.g * part, (float)light.b * part, 0.0f },
                         { 1.0f, 1.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };
    SendLights();
    SendMatrices();
    m_model.numLights = m_numShining;
    glState.BindVertexArray(m_terrainVertices);
    if (m_terrainRevision != cTerrain2::s_revision)
        SendTerrainPoints(*terrain);
    DrawTerrain(*terrain);
    SetTransparency(0);
}

void cOpenGLRenderer::SendTerrainPoints(const cTerrain2 &terrain)
{
    cTimed timed("Sending the terrain");
    const size_t size = (size_t)CountTerrainPoints(terrain) * sizeof(sTerrainPoint);
    sTerrainPoint *const points = (sTerrainPoint *)malloc(size);
    if (points == 0)
        Fatal("Not enough memory for the terrain.");
    MakeTerrainPoints(terrain, points);
    glState.BindVertexBuffer(m_terrainPoints);
    gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)size, points, GL_STATIC_DRAW);
    free(points);
    m_terrainRevision = cTerrain2::s_revision;
}

void cOpenGLRenderer::DrawTerrainPicture(const sTerrainPicture &picture)
{
    glState.Disable(GL_BLEND);
    gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, picture.numIndices * (int)sizeof(unsigned int), picture.indices, GL_STREAM_DRAW);
    for (int i = 0; i < picture.numStrips; i++) {
        const sTerrainStrip &strip = picture.strips[i];
        if (strip.numIndices == 0 || strip.numLayers == 0)
            continue;
        UseModelShader(MODEL_TERRAIN + strip.numLayers - 1);
        for (int layer = 0; layer < strip.numLayers; layer++)
            BindTexture(sLayerUnits[layer], strip.textures[layer], 3);
        gl.DrawElements(GL_TRIANGLE_STRIP, strip.numIndices, GL_UNSIGNED_INT, (const void *)((size_t)strip.first * sizeof(unsigned int)));
    }
}

// Copies of vertices and indices the game has given back, or all.
void cOpenGLRenderer::ForgetUnusedCopies(int all)
{
    for (int i = 0; i < MAX_BUFFERS; i++) {
        sCardVertices &vertices = m_vertexCopies[i];
        if (all || !m_vertexBuffers[i].m_inUse) {
            glState.DeleteVertexArray(vertices.layout);
            Release(vertices);
            vertices = sCardVertices();
        }
        if (all || !m_primitiveBuffers[i].m_inUse)
            Release(m_indexCopies[i]);
        vertices.indices = 0;       // its number may be given to another buffer now
    }
}

// ---- textures

int cOpenGLTexture::Create(int width, int height, int levels, int sides)
{
    Delete();
    m_width = (short)width;
    m_height = (short)height;
    m_sides = sides;
    m_solid = 0;
    SetMipLevels(levels);
    gl.GenTextures(1, &m_object);
    glState.OpenTexture(Target(), m_object);
    for (int side = 0; side < sides; side++)
        for (int level = 0; level < levels; level++)
            gl.TexImage2D(Side(side), level, GL_RGBA8, width >> level, height >> level, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    gl.TexParameteri(Target(), GL_TEXTURE_MAX_LEVEL, levels - 1);
    gl.TexParameteri(Target(), GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl.TexParameteri(Target(), GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return 1;
}

void cOpenGLTexture::Delete()
{
    if (m_object)
        glState.DeleteTexture(m_object);
    m_object = 0;
}

int cOpenGLTexture::Fill(const cBitmap &bitmap, int side, int levels)
{
    cTimed timed("Sending a texture");
    unsigned char *pixels = (unsigned char *)malloc((size_t)m_width * (size_t)m_height * 4);
    if (pixels == 0 || m_object == 0) {
        free(pixels);
        return 0;
    }
    glState.OpenTexture(Target(), m_object);
    int solid = 1;
    for (int level = 0; level < levels; level++) {
        const int width = m_width >> level, height = m_height >> level;
        ReadTextureImage(bitmap, width, height, pixels);
        gl.TexSubImage2D(Side(side), level, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        for (int i = 0; i < width * height; i++)
            solid &= pixels[i * 4 + 3] == 255;
    }
    free(pixels);
    if (!solid)
        m_solid = 0;
    else if (levels >= m_mipLevels && m_sides == 1)     // else other parts of it are not known
        m_solid = 1;
    return 1;
}

// An empty texture for the game to draw into, or for the letters of a font.
int cOpenGLRenderer::CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels, int &hasAlpha, int noSystemCopy)
{
    if (!cNoRenderer::CreateTexture(type, texture, width, height, mipLevels, hasAlpha, noSystemCopy))
        return 0;
    int levels = 0;
    for (int size = width < height ? width : height; size >= 4 && (mipLevels == 0 || levels < mipLevels); size >>= 1)
        levels++;
    return m_textures[texture].Create(width, height, levels, 1);
}

int cOpenGLRenderer::UploadSide(int texture, const cBitmap &bitmap, int side, int sides)
{
    m_redirection[texture] = texture;
    cOpenGLTexture &target = m_textures[texture];
    if (side == 0) {
        int width = bitmap.GetWidth(), height = bitmap.GetHeight(), levels = TextureLevels(bitmap);
        if (levels == 0)
            return 0;
        if (sides == 6)
            width = height = width > height ? width : height;
        GLint most = 0;
        gl.GetIntegerv(sides == 6 ? GL_MAX_CUBE_MAP_TEXTURE_SIZE : GL_MAX_TEXTURE_SIZE, &most);
        const bool halved = field_4d8 >= 8 && levels > 4;       // the lowest detail of the textures goes without the full size
        while (levels > 1 && (width > most || height > most || (halved && width == bitmap.GetWidth()))) {
            width >>= 1;
            height >>= 1;
            levels--;
        }
        if (width > most || height > most)
            return 0;
        target.Create(width, height, levels, sides);
    }
    return target.Fill(bitmap, side, target.m_mipLevels);
}

int cOpenGLRenderer::UploadTexture(int texture, cTGABitmap &bitmap, eMapType, const char *)
{
    return UploadSide(texture, bitmap, 0, 1);
}

int cOpenGLRenderer::UploadCubeTexture(int texture, cTGABitmap &bitmap, const char *, int side)
{
    return UploadSide(texture, bitmap, side, 6);
}

void cOpenGLRenderer::RemoveTexture(int texture)
{
    if (texture != -1)
        m_textures[texture].Delete();
}

int cOpenGLRenderer::ReadTexture(int texture, int side, int level, unsigned char *pixels)
{
    const cOpenGLTexture &source = m_textures[texture];
    if (source.m_object == 0 || side >= source.m_sides || level >= source.m_mipLevels)
        return 0;
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_copyFrame);
    gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, source.Side(side), source.m_object, level);
    gl.ReadPixels(0, 0, source.m_width >> level, source.m_height >> level, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_frame);
    return 1;
}

// 2 = a level is loaded.
int cOpenGLRenderer::SetLoadingState(int state)
{
    ForgetUnusedCopies(0);
    if (state == 2) {
        CopyDefaultSkyBox();
        SendEverything();
    }
    return 1;
}

// The level's surroundings go into the textures that stand for them in models which are the same in every level (chrome). The sides are
// single textures there. A texture smaller than them gets their smaller pictures.
void cOpenGLRenderer::CopyDefaultSkyBox()
{
    if (field_4dc != 1)
        return;
    GLuint frames[2];
    gl.GenFramebuffers(2, frames);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, frames[0]);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, frames[1]);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    for (cOpenGLTexture &texture : m_textures) {
        if (!texture.IsInUse() || !texture.UsesDefaultSkyBox() || texture.m_object == 0)
            continue;
        texture.m_solid = 0;
        for (int side = 0; side < texture.m_sides; side++) {
            const int from = texture.m_sides == 6 ? m_envMapTextures[side] : m_envMapFlag;
            if (from == -1 || m_textures[from].m_object == 0)
                continue;
            const cOpenGLTexture &source = m_textures[from];
            int first = 0;
            while (first < source.m_mipLevels - 1 && source.m_width >> first > texture.m_width)
                first++;
            for (int level = 0; level < texture.m_mipLevels && first + level < source.m_mipLevels; level++) {
                gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, source.Side(0), source.m_object, first + level);
                gl.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texture.Side(side), texture.m_object, level);
                gl.BlitFramebuffer(0, 0, source.m_width >> (first + level), source.m_height >> (first + level), 0, 0, texture.m_width >> level,
                                   texture.m_height >> level, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            }
        }
    }
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    gl.DeleteFramebuffers(2, frames);
    CheckErrors("sky box");
}

cRenderer *GetOpenGLRenderer()
{
    static cOpenGLRenderer renderer;
    return &renderer;
}
