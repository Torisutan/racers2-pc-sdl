// OpenGLRenderer.cpp -- draws with OpenGL 3.3 ("/renderer opengl"; stands in where Vulkan does not start). Port only.
//
// The game draws into a picture of its own with the size it wants; showing it copies that to the window. So a picture can be saved even
// if the window is covered, and in full screen the screen keeps its mode.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "KeyDelay.h"
#include "PortOptions.h"
#include "Log.h"
#include "MovieFile.h"
#include "OpenGLState.h"
#include "PlatformTime.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
#include "RenderGroup.h"
#include "ScreenPace.h"
#include "ShaderRenderer.h"
#include "Terrain2.h"
#include "Texture.h"
#include "Times.h"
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
#if BUMPS                       // the pixels do the light of the sun, see shaders/relief.frag
out vec4 shade, weights;
out vec3 gloss, sunlit, across, there;
flat out vec3 toSun;
#elif LAYERS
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
#if BUMPS
    sunlit = toSun = vec3(0.0);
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
#if BUMPS
        bool isSun = source.w == 0.0 && toSun == vec3(0.0);
        if (isSun) {                                    // the pixels do that
            toSun = toLight;
            sunlit = surface.rgb * diffuse.rgb;
        }
#endif
        if (towards > 0.0) {
#if BUMPS
            if (!isSun)
#endif
            colour += surface.rgb * diffuse.rgb * (towards * strength);
            float mirrored = dot(facing, normalize(toLight - normalize(seen)));
            if (material[3].w != 0.0 && mirrored > 0.0)
                shine += material[3].rgb * specular.rgb * (pow(mirrored, material[3].w) * strength);
        }
    }
#if BUMPS
    shade = vec4(colour, clamp(surface.a, 0.0, 1.0));
    gloss = clamp(shine, 0.0, 1.0);
    weights = vertexColour;
    across = facing;
    there = seen;
#elif LAYERS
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

// "/bumps", in place of the one above.
static const char sReliefFragmentShader[] = R"(
precision highp float;
uniform sampler2D picture, picture1, picture2, picture3, second;       // `second`: the normal map of a model
uniform vec4  heights;          // of the bumps of each layer
uniform bool  isMapped;
uniform float leastAlpha;
in vec4 shade, weights;
in vec3 gloss, sunlit, across, there;
flat in vec3 toSun;
in vec2 place;
out vec4 colour;

const float HIGH = 10.0, DEEP = 10.0, FURTHEST = 6.0;   // see shaders/relief.frag, the same for Vulkan

float GetHeight(sampler2D from, vec2 at, vec2 right, vec2 down) { return dot(textureGrad(from, at, right, down).rgb, vec3(0.2126, 0.7152, 0.0722)); }

float GetGround(vec2 at, vec2 right, vec2 down)
{
#if LAYERS
    vec4 high = heights * weights;
    float sum = 0.0;
    if (high.x > 0.0)
        sum += GetHeight(picture, at, right, down) * high.x;
#if LAYERS > 1
    if (high.y > 0.0)
        sum += GetHeight(picture1, at, right, down) * high.y;
#endif
#if LAYERS > 2
    if (high.z > 0.0)
        sum += GetHeight(picture2, at, right, down) * high.z;
#endif
#if LAYERS > 3
    if (high.w > 0.0)
        sum += GetHeight(picture3, at, right, down) * high.w;
#endif
    return sum;
#else
    return GetHeight(picture, at, right, down) * heights.x;
#endif
}

void main()
{
    vec2 right = dFdx(place), down = dFdy(place), at = place, size = vec2(textureSize(picture, 0));
    vec3 x = dFdx(there), y = dFdy(there);
    float away = max(length(right * size), length(down * size)), fade = clamp(1.5 - away * 0.4, 0.0, 1.0), strong = length(across);
    vec3 normal = strong > 0.0 ? across / strong : vec3(0.0);
    if (fade > 0.0 && strong > 0.0) {
        // Where the texture goes on the surface, see FindLie in bump.glsl
        vec3 off = normalize(cross(x, y) + vec3(0.0, 1.0e-12, 0.0));
        if (dot(off, there) > 0.0)
            off = -off;
        vec3 a = cross(y, off), b = cross(off, x);
        float whole = dot(x, a);
        whole = abs(whole) < 1.0e-12 ? 1.0e-12 : whole;
        vec3 u = (a * right.x + b * down.x) / whole, v = (a * right.y + b * down.y) / whole;
        u /= max(length(u), 1.0e-8);
        v /= max(length(v), 1.0e-8);

        float wide = max(4.0 / max(away, 0.001), 1.0);
        float higher = GetGround(place, right * wide, down * wide) - GetGround(place, vec2(1.0, 0.0), vec2(0.0, 1.0));
        vec3 toEye = -normalize(there);
        vec2 way = vec2(dot(u, toEye), dot(v, toEye)) / max(dot(off, toEye), 0.3) * (higher * DEEP);
        at -= way * min(1.0, FURTHEST / max(length(way), 1.0e-6)) / size * fade;

        vec2 slope;
#if !LAYERS
        if (isMapped) {
            vec3 n = textureGrad(second, at, right, down).rgb * 2.0 - 1.0;
            slope = vec2(n.x, -n.y) / max(n.z, 0.2) * 0.4;
        } else
#endif
        {
            float apart = max(away, 1.0), here = GetGround(at, right, down);
            slope = vec2(GetGround(at + vec2(apart / size.x, 0.0), right, down) - here, GetGround(at + vec2(0.0, apart / size.y), right, down) - here) / apart * HIGH;
        }
        normal = normalize(normal - (u * slope.x + v * slope.y) * fade);
    }
    vec3 light = shade.rgb + sunlit * (max(dot(normal, toSun), 0.0) * strong);
#if LAYERS
    colour = vec4(textureGrad(picture, at, right, down).rgb * clamp(light * weights.x, 0.0, 1.0), 1.0);
#if LAYERS > 1
    colour.rgb += textureGrad(picture1, at, right, down).rgb * clamp(light * weights.y, 0.0, 1.0);
#endif
#if LAYERS > 2
    colour.rgb += textureGrad(picture2, at, right, down).rgb * clamp(light * weights.z, 0.0, 1.0);
#endif
#if LAYERS > 3
    colour.rgb += textureGrad(picture3, at, right, down).rgb * clamp(light * weights.w, 0.0, 1.0);
#endif
#else
    colour = textureGrad(picture, at, right, down) * vec4(clamp(light, 0.0, 1.0), shade.a);
#if HOLES
    if (colour.a < leastAlpha)
        discard;
#endif
    colour.rgb += gloss;
#endif
}
)";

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

// One of the shaders for models and terrain with what it has been sent.
struct sModelShader {
    GLuint program;
    cOpenGLUniform<16> transform, toCamera, secondTransform, material;
    cOpenGLUniform<9>  turnNormal;
    cOpenGLUniform<1>  numLights, leastAlpha, secondFrom, isCube, combine, materialAlpha, isMapped;
    cOpenGLUniform<4>  heights;
    GLint    lights;
    unsigned lightsNumber;      // of the lights it has, see m_lightsNumber
};
struct cOpenGLRenderer : cShaderRenderer {
    cOpenGLRenderer()
        : m_frame(0), m_frameColour(0), m_frameDepth(0), m_noVertices(0), m_movieProgram(0), m_movieTexture(0), m_movieWidth(0),
          m_movieHeight(0), m_moviePixels(0), m_checking(0), m_copyFrames(), m_white(0), m_whiteCube(0), m_samplers(),
          m_flatProgram(0), m_flatVertices(0), m_flatBuffer(0), m_volumeVertices(0), m_volumePoints(0), m_volumeIndices(0), m_modelShaders(),
          m_terrainVertices(0), m_terrainPoints(0), m_terrainIndices(0), m_lineBuffer(0), m_vertexCopies(), m_indexCopies(), m_sharedBuffers(),
          m_sentState(), m_stateSent(0), m_objects(),
          m_pace(), m_keyDelay(), m_keysRead(0), m_lastShown(0), m_keysShown(0), m_work(0.0f), m_previous(0) {}

    void Shutdown() override;
    int  SetLoadingState(int state) override;
    int  BeginRendering() override;
    int  DisplayBackSurface() override;
    int  BeginMovie(int width, int height) override;
    void ShowMoviePicture(const sMoviePicture &picture) override;
    void EndMovie() override;
    int  ReadTexture(int texture, int side, int level, unsigned char *pixels) override;
    void SetCurrentViewport(unsigned int viewport) override;
    void DrawVolume(const void *vertices, int numVertices, const sMatrix4 &toClipSpace) override;

protected:
    int  OpenOutput() override;
    int  ResizeOutput() override;
    int  CanUseOption(int option) const override { return option == OPTION_VSYNC; }
    void WaitForTurn() override;
    void UseOptions(unsigned) override
    {
        g_screenSize->vSync = PortOption_Get(OPTION_VSYNC);
        SetVSync();
    }
    void SetVSync();
    void ShowInWindow();
    void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const override { GetWindowScreen(width, height, roomWidth, roomHeight); }
    void ClearPicture(unsigned int what, const float (&colour)[4]) override;
    unsigned char *ReadPicture(unsigned char *pixels, int &pitch) override;
    int  MostTextureSize(int sides) const override;
    void MakeTexture(cCardTexture &texture) override;
    void DeleteTexture(cCardTexture &texture) override;
    void SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels) override;
    void CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level) override;
    void UseTexture(unsigned int unit, const cCardTexture *shown, int right, int down) override;
    sMatrix4 ToCard(const sMatrix4 &toClipSpace) const override;
    void DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace) override;
    void DrawModel(const sModelPoints &points, const sModelDraw &draw) override;
    void SendTerrainPoints(const sTerrainPoint *points, int count) override;
    void DrawTerrainStrips(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips) override;

private:
    void CheckErrors(const char *where) const;
    void ApplyViewport();
    void PrepareStates();
    void SendState();
    int  PrepareModels();
    sModelShader &UseModelShader(int kind);
    void PrepareShadows();
    void BindModel(const sModelPoints &model, int coordinates);
    void BindPoints(cMemoryVertexBuffer &vertices, int coordinates);
    void SendIndices(const cMemoryPrimitiveBuffer &indices);
    void SendEverything();
    void Release(sCardBuffer &copy);
    void SendAlone(sCardBuffer &copy, const void *data, int bytes, GLenum usage);
    void ForgetUnusedCopies(int all);

    GLuint m_frame, m_frameColour, m_frameDepth;        // the game's picture
    GLuint m_noVertices;                                // for shaders that make their vertices themselves
    GLuint m_movieProgram, m_movieTexture;
    int    m_movieWidth, m_movieHeight;
    unsigned char *m_moviePixels;
    int    m_checking;                                  // "/checkopengl"
    GLuint m_copyFrames[2];                             // to read and copy textures: from, to
    GLuint m_white, m_whiteCube;                        // in place of a texture that is not there
    GLuint m_samplers[9];                               // how a texture goes on at its edges, see UseTexture
    GLuint m_flatProgram;
    cOpenGLUniform<16> m_flatTransform;
    cOpenGLUniform<1>  m_flatLeastAlpha;
    GLuint m_flatVertices, m_flatBuffer;
    GLuint m_volumeVertices, m_volumePoints, m_volumeIndices;
    sModelShader  m_modelShaders[NUM_MODEL_SHADERS];    // MODEL_...
    GLuint m_terrainVertices, m_terrainPoints, m_terrainIndices;
    GLuint m_lineBuffer;
    sCardVertices m_vertexCopies[MAX_BUFFERS];
    sCardBuffer m_indexCopies[MAX_BUFFERS];
    std::vector<sSharedBuffer> m_sharedBuffers;         // those without users are free
    sDrawState m_sentState;                             // the one OpenGL has
    int    m_stateSent;                                 // 0 = not all of it: something has changed it without m_state
    GLuint m_objects[MAX_TEXTURES];                     // of the textures, 0 = none
    cScreenPace m_pace;                                 // when to read the keys
    cKeyDelay   m_keyDelay;
    unsigned long long m_keysRead, m_lastShown;         // when; 0 = not for this picture
    unsigned long long m_keysShown;                     // those of the picture that was sent to the screen
    float       m_work;                                 // milliseconds from the keys to the end of drawing, 0 = not known
    GLsync      m_previous;                             // the end of the last picture, if one may wait for the screen
};

int cOpenGLRenderer::ResizeOutput()
{
    const int width = g_screenSize->w, height = g_screenSize->h;
    FitWindowToPicture();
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
    if (!OpenPictureWindow(DRAWING_OPENGL))
        return 0;
    if (const char *missing = gl.Load()) {
        SetStartError("The graphics driver has no %s.", missing);
        return 0;
    }
    glState.Forget();
    m_checking = CmdLine_HasArg("/checkopengl");
    if (m_checking)
        fprintf(stderr, "OpenGL version: %s\n", (const char *)gl.GetString(GL_VERSION));
    SetVSync();
    m_keyDelay.Start(VK_NULL_HANDLE, VK_NULL_HANDLE);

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

    gl.GenFramebuffers(2, m_copyFrames);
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
    PrepareStates();
    ResetStates();
    EraseBackSurface(7);
    CheckErrors("start");
    return 1;
}

void cOpenGLRenderer::Shutdown()
{
    m_keyDelay.Stop();
    if (m_previous)
        gl.DeleteSync(m_previous);
    m_previous = 0;
    EndMovie();
    DeleteAllTextures();
    gl.DeleteFramebuffers(2, m_copyFrames);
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
    m_movieProgram = m_noVertices = m_frame = m_frameDepth = m_frameColour = 0;
    cShaderRenderer::Shutdown();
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
        LogError("OpenGL: error 0x%04x, %s", error, where);
    }
}

int cOpenGLRenderer::BeginRendering()
{
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    ApplyViewport();
    return 1;
}

void cOpenGLRenderer::ClearPicture(unsigned int what, const float (&colour)[4])
{
    m_stateSent = 0;
    GLbitfield parts = 0;
    if (what & 1) {
        parts |= GL_COLOR_BUFFER_BIT;
        gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl.ClearColor(colour[0], colour[1], colour[2], colour[3]);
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
    gl.Clear(parts);
}

unsigned char *cOpenGLRenderer::ReadPicture(unsigned char *pixels, int &pitch)
{
    const int width = g_screenSize->w, height = g_screenSize->h;
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    gl.ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    pitch = width * -4;                 // OpenGL has the bottom row first
    return pixels + (ptrdiff_t)(height - 1) * (width * 4);
}

// ---- the keys as late as the screen allows, see ScreenPace.h

static float Milliseconds(unsigned long long from, unsigned long long to)
{
    return (float)((double)(to - from) * 1000.0 / (double)PlatformTicksPerSecond());
}

// For tests, "/ahead": 9 = the driver lets pictures wait, as it was; 0 = no pause before the keys. -1: as it is best
static int TestedPace()
{
    static const int wanted = CmdLine_HasArg("/ahead") ? CmdLine_GetArgInt("/ahead") : -1;
    return wanted;
}
static bool LetsDriverQueue() { return TestedPace() >= 9; }

void cOpenGLRenderer::SetVSync()
{
    const int waits = WaitsForScreen();
    PlatformSetVSync(waits);
    const float rate = PlatformScreenRate();
    m_pace.Start(waits && rate > 0.0f ? 1000.0f / rate : 0.0f);
    m_keysRead = m_lastShown = 0;
}

// Without waiting for the end of drawing, the driver lets pictures wait for the screen.
void cOpenGLRenderer::ShowInWindow()
{
    const bool mayWait = LetsDriverQueue() || m_pace.MostWaiting() > 0;
    m_work = 0.0f;
    if (m_keysRead && !mayWait && WaitsForScreen()) {
        gl.Finish();
        m_work = Milliseconds(m_keysRead, PlatformTicks());
    }
    m_keysShown = m_keysRead;
    m_keysRead = 0;             // a movie or a picture while loading comes without WaitForTurn
    PlatformShowPicture();
    m_keyDelay.Shown(0);
}

void cOpenGLRenderer::WaitForTurn()
{
    if (!LetsDriverQueue()) {
        if (m_pace.MostWaiting() > 0) {         // the graphics card may still draw the last one, but no other
            const GLsync last = gl.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            if (m_previous) {
                gl.ClientWaitSync(m_previous, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000);
                gl.DeleteSync(m_previous);
            }
            m_previous = last;
            m_pace.Count(0.0f, 0.0f);
            m_lastShown = 0;
        } else {
            gl.Finish();
            if (m_previous)
                gl.DeleteSync(m_previous);
            m_previous = 0;
            const unsigned long long now = PlatformTicks();
            if (m_lastShown && m_work > 0.0f)
                m_pace.Count(Milliseconds(m_lastShown, now), m_work);
            if (m_work > 0.0f)          // it was waited for the screen
                m_keyDelay.Seen(m_keysShown, now);
            m_lastShown = now;
            const float pause = TestedPace() == 0 ? 0.0f : m_pace.GetPause();
            if (pause > 0.0f)
                PlatformSleepUntil(now + (unsigned long long)((double)pause * (double)PlatformTicksPerSecond() / 1000.0));
        }
    }
    m_keysRead = PlatformTicks();
    m_keyDelay.ReadKeys();
}

int cOpenGLRenderer::DisplayBackSurface()
{
    char name[32];
    if (StateHash_PictureDue(name))
        SavePicture(name);
    SaveWantedPhoto();

    if (gTimesActive) {     // otherwise its time would be lost in whichever call has to wait for it
        cTimed timed("Waiting for the graphics chip");
        gl.Finish();
    }

    const int width = g_screenSize->w, height = g_screenSize->h;
    cRect area;
    if (PlacePicture(area)) {
        gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_frame);
        gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        m_stateSent = 0;
        gl.ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        gl.Clear(GL_COLOR_BUFFER_BIT);         // what is beside it stays black
        gl.BlitFramebuffer(0, 0, width, height, area.x, area.y, area.x + area.w, area.y + area.h, GL_COLOR_BUFFER_BIT,
                           area.w == width && area.h == height ? GL_NEAREST : GL_LINEAR);
        ShowInWindow();
        gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    }
    CheckErrors("picture");
    return 1;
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
    m_stateSent = 0;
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

// Those that are not in sDrawState and never change.
void cOpenGLRenderer::PrepareStates()
{
    gl.FrontFace(GL_CW);
    glState.Disable(GL_DITHER);
    if (!gl.isES)
        glState.Enable(LR2_GL_TEXTURE_CUBE_MAP_SEAMLESS);
    m_stateSent = 0;
}

// Before each drawing.
void cOpenGLRenderer::SendState()
{
    const sDrawState &to = m_state, &from = m_sentState;
    if (m_stateSent && memcmp(&to, &from, sizeof(to)) == 0)
        return;
    static const GLenum factors[] = { GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA };
    static const GLenum tests[8] = { GL_NEVER, GL_LESS, GL_EQUAL, GL_LEQUAL, GL_GREATER, GL_NOTEQUAL, GL_GEQUAL, GL_ALWAYS };
    static const GLenum ops[8] = { GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, GL_INCR_WRAP, GL_DECR_WRAP };
    const auto Switch = [](GLenum what, int on) {
        if (on)
            glState.Enable(what);
        else
            glState.Disable(what);
    };
    Switch(GL_DEPTH_TEST, to.depthTest);
    if (to.depthTest)
        glState.DepthFunc(to.depthAlways ? GL_ALWAYS : GL_LEQUAL);
    glState.DepthMask(to.depthWrite ? GL_TRUE : GL_FALSE);
    Switch(GL_POLYGON_OFFSET_FILL, to.depthBias);
    if (to.depthBias)
        glState.PolygonOffset(0.0f, (float)to.depthBias * -256.0f);     // the depth has 24 bits
    Switch(GL_BLEND, to.blend);
    if (to.blend)
        glState.BlendFunc(factors[to.blendSource], factors[to.blendThere]);
    Switch(GL_CULL_FACE, to.cull);
    if (to.cull)
        glState.CullFace(to.cullFront ? GL_FRONT : GL_BACK);
    if (!m_stateSent || to.colourWrite != from.colourWrite) {
        const GLboolean write = to.colourWrite ? GL_TRUE : GL_FALSE;
        gl.ColorMask(write, write, write, write);
    }
    Switch(GL_STENCIL_TEST, to.stencil);
    if (!m_stateSent || to.stencilTest != from.stencilTest || to.stencilValue != from.stencilValue)
        gl.StencilFunc(tests[to.stencilTest], to.stencilValue, 0xff);
    if (!m_stateSent || memcmp(to.stencilOps, from.stencilOps, sizeof(to.stencilOps)) != 0)
        for (int back = 0; back < 2; back++)
            gl.StencilOpSeparate(back ? GL_BACK : GL_FRONT, ops[to.stencilOps[back][0]], ops[to.stencilOps[back][1]], ops[to.stencilOps[back][2]]);
    m_sentState = m_state;
    m_stateSent = 1;
}

void cOpenGLRenderer::SetCurrentViewport(unsigned int viewport)
{
    cShaderRenderer::SetCurrentViewport(viewport);
    ApplyViewport();
}

void cOpenGLRenderer::ApplyViewport()
{
    const cRect &area = m_viewports[m_currentViewport].area;
    gl.Viewport(area.x, g_screenSize->h - area.y - area.h, area.w, area.h);       // counted from below
}

// In the clip space of Direct3D the nearest depth is 0, in that of OpenGL it is -1.
sMatrix4 cOpenGLRenderer::ToCard(const sMatrix4 &toClipSpace) const
{
    sMatrix4 matrix = ShiftPixels(toClipSpace);
    for (float (&row)[4] : matrix.m)
        row[2] = row[2] * 2.0f - row[3];
    return matrix;
}

// Draws a strip of triangles.
void cOpenGLRenderer::DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace)
{
    const sMatrix4 matrix = ToCard(toClipSpace);
    glState.UseProgram(m_flatProgram);
    m_flatTransform.SetMatrix4(matrix.m[0]);
    m_flatLeastAlpha.Set(m_leastAlpha);
    glState.BindVertexArray(m_flatVertices);
    glState.BindVertexBuffer(m_flatBuffer);
    gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)count * sizeof(sFlatVertex)), vertices, GL_STREAM_DRAW);
    SendState();
    gl.DrawArrays(GL_TRIANGLE_STRIP, 0, count);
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

// The volume that lies in the shadow of an object.
void cOpenGLRenderer::DrawVolume(const void *vertices, int numVertices, const sMatrix4 &toClipSpace)
{
    cVertexBuffer &buffer = *GetShadowBuffer();
    glState.UseProgram(m_flatProgram);
    m_flatTransform.SetMatrix4(ToCard(toClipSpace).m[0]);
    m_flatLeastAlpha.Set(0.0f);
    glState.BindVertexArray(m_volumeVertices);
    glState.BindVertexBuffer(m_volumePoints);
    gl.BufferData(GL_ARRAY_BUFFER, numVertices * buffer.GetVertexSize(), vertices, GL_STREAM_DRAW);
    gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, buffer.GetVertexSize(), (const void *)(size_t)buffer.GetVectorOffset());
    SendState();
    gl.DrawElements(GL_TRIANGLES, numVertices / 4 * 6, GL_UNSIGNED_SHORT, 0);
}

// ---- models

int cOpenGLRenderer::PrepareModels()
{
    static_assert(sizeof(sModelMaterial) == 4 * 4 * sizeof(float) && sizeof(sShaderLight) == 6 * 4 * sizeof(float), "as in the shader");
    for (int kind = 0; kind < NUM_MODEL_SHADERS; kind++) {
        const int bumps = kind & MODEL_BUMPS, layers = kind & MODEL_TERRAIN ? (kind & 3) + 1 : 0;
        if (bumps && (!WantsBumps() || (!layers && (kind & MODEL_SECOND))))
            continue;
        char settings[96];
        snprintf(settings, sizeof(settings), "#define SECOND %d\n#define HOLES %d\n#define LAYERS %d\n#define BUMPS %d\n", !layers && (kind & MODEL_SECOND) ? 1 : 0,
                 !layers && (kind & MODEL_HOLES) ? 1 : 0, layers, bumps ? 1 : 0);
        sModelShader &shader = m_modelShaders[kind];
        const GLuint program = shader.program = BuildOpenGLProgram(layers ? "terrain" : "model", sModelVertexShader, bumps ? sReliefFragmentShader : sModelFragmentShader, settings);
        if (program == 0)
            return 0;
        glState.UseProgram(program);
        gl.Uniform1i(gl.GetUniformLocation(program, "picture"), 0);
        gl.Uniform1i(gl.GetUniformLocation(program, "second"), 1);          // what a shader does not have is left out
        gl.Uniform1i(gl.GetUniformLocation(program, "secondCube"), 2);
        gl.Uniform1i(gl.GetUniformLocation(program, "picture1"), (GLint)s_layerUnits[1]);
        gl.Uniform1i(gl.GetUniformLocation(program, "picture2"), (GLint)s_layerUnits[2]);
        gl.Uniform1i(gl.GetUniformLocation(program, "picture3"), (GLint)s_layerUnits[3]);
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
        shader.heights.Find(program, "heights");
        shader.isMapped.Find(program, "isMapped");
        shader.lights = gl.GetUniformLocation(program, "lights");
        shader.lightsNumber = 0;
    }
    gl.GenBuffers(1, &m_lineBuffer);

    gl.GenVertexArrays(1, &m_terrainVertices);
    glState.BindVertexArray(m_terrainVertices);
    gl.GenBuffers(1, &m_terrainPoints);
    gl.GenBuffers(1, &m_terrainIndices);
    gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_terrainIndices);
    glState.BindVertexBuffer(m_terrainPoints);
    gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(sTerrainPoint), (const void *)offsetof(sTerrainPoint, position));
    gl.VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(sTerrainPoint), (const void *)offsetof(sTerrainPoint, normal));
    gl.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(sTerrainPoint), (const void *)offsetof(sTerrainPoint, weights));
    gl.VertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(sTerrainPoint), (const void *)offsetof(sTerrainPoint, uv));
    for (GLuint i = 0; i < 4; i++)
        gl.EnableVertexAttribArray(i);
    return 1;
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

void cOpenGLRenderer::BindModel(const sModelPoints &model, int coordinates)
{
    cMemoryVertexBuffer &vertices = *model.vertices;
    const cMemoryPrimitiveBuffer &indices = *model.indices;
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
    CheckErrors("loading");
}

void cOpenGLRenderer::DrawModel(const sModelPoints &model, const sModelDraw &draw)
{
    static const GLenum types[6] = { GL_TRIANGLES, GL_TRIANGLE_STRIP, GL_TRIANGLE_FAN, GL_LINES, GL_LINE_STRIP, GL_POINTS };
    BindModel(model, draw.coordinates);
    sModelShader &shader = UseModelShader(draw.shader);
    if (draw.secondFrom)
        shader.secondTransform.SetMatrix4(draw.secondTransform.m[0]);
    shader.secondFrom.Set(draw.secondFrom);
    shader.isCube.Set(draw.secondIsCube);
    shader.combine.Set(draw.combine);
    shader.leastAlpha.Set(m_leastAlpha);
    if (draw.shader & MODEL_BUMPS) {
        const float heights[4] = { draw.bump, 0.0f, 0.0f, 0.0f };
        shader.heights.SetVectors(heights, 1);
        shader.isMapped.Set(draw.isMapped);
    }
    SendState();
    if (model.lines) {
        gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_lineBuffer);
        m_vertexCopies[model.vertices - m_vertexBuffers].indices = 0;
        gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)((size_t)model.count * sizeof(unsigned short)), model.lines, GL_STREAM_DRAW);
        gl.DrawElements(GL_LINES, model.count, GL_UNSIGNED_SHORT, 0);
        return;
    }
    const sCardBuffer &copy = m_indexCopies[model.indices - m_primitiveBuffers];
    gl.DrawElements(types[model.indices->GetType()], model.count, GL_UNSIGNED_SHORT, (const void *)copy.offset);
}

// ---- terrain

void cOpenGLRenderer::SendTerrainPoints(const sTerrainPoint *points, int count)
{
    glState.BindVertexBuffer(m_terrainPoints);
    gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)count * sizeof(sTerrainPoint)), points, GL_STATIC_DRAW);
}

void cOpenGLRenderer::DrawTerrainStrips(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips)
{
    SendState();
    glState.BindVertexArray(m_terrainVertices);
    gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, numIndices * (int)sizeof(unsigned int), indices, GL_STREAM_DRAW);
    for (int i = 0; i < numStrips; i++) {
        const sTerrainStrip &strip = strips[i];
        if (strip.numIndices == 0 || strip.numLayers == 0)
            continue;
        float heights[4];
        const int bumps = GetBumps(strip, heights);
        sModelShader &shader = UseModelShader(MODEL_TERRAIN + strip.numLayers - 1 + (bumps ? MODEL_BUMPS : 0));
        if (bumps)
            shader.heights.SetVectors(heights, 1);
        for (int layer = 0; layer < strip.numLayers; layer++)
            UseSeenTexture(s_layerUnits[layer], { strip.textures[layer], 1, 1 });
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

static GLenum Target(const cCardTexture &texture)
{
    return texture.m_sides == 6 ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
}

static GLenum Side(const cCardTexture &texture, int side)
{
    return texture.m_sides == 6 ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + (GLenum)side : GL_TEXTURE_2D;
}

int cOpenGLRenderer::MostTextureSize(int sides) const
{
    GLint most = 0;
    gl.GetIntegerv(sides == 6 ? GL_MAX_CUBE_MAP_TEXTURE_SIZE : GL_MAX_TEXTURE_SIZE, &most);
    return most;
}

void cOpenGLRenderer::MakeTexture(cCardTexture &texture)
{
    const GLenum target = Target(texture);
    const int levels = texture.m_mipLevels;
    gl.GenTextures(1, &m_objects[texture.m_number]);
    glState.OpenTexture(target, m_objects[texture.m_number]);
    for (int side = 0; side < texture.m_sides; side++)
        for (int level = 0; level < levels; level++)
            gl.TexImage2D(Side(texture, side), level, GL_RGBA8, texture.m_width >> level, texture.m_height >> level, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    gl.TexParameteri(target, GL_TEXTURE_MAX_LEVEL, levels - 1);
    gl.TexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl.TexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

void cOpenGLRenderer::DeleteTexture(cCardTexture &texture)
{
    glState.DeleteTexture(m_objects[texture.m_number]);
    m_objects[texture.m_number] = 0;
}

void cOpenGLRenderer::SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels)
{
    glState.OpenTexture(Target(texture), m_objects[texture.m_number]);
    gl.TexSubImage2D(Side(texture, side), level, 0, 0, texture.m_width >> level, texture.m_height >> level, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}

void cOpenGLRenderer::CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level)
{
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_copyFrames[0]);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, m_copyFrames[1]);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    m_stateSent = 0;
    for (int to = 0; to < texture.m_mipLevels && level + to < source.m_mipLevels; to++) {
        gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, Side(source, 0), m_objects[source.m_number], level + to);
        gl.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, Side(texture, side), m_objects[texture.m_number], to);
        gl.BlitFramebuffer(0, 0, source.m_width >> (level + to), source.m_height >> (level + to), 0, 0, texture.m_width >> to, texture.m_height >> to,
                           GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    gl.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    CheckErrors("copying a texture");
}

void cOpenGLRenderer::UseTexture(unsigned int unit, const cCardTexture *shown, int right, int down)
{
    if (unit == 2)
        glState.BindTexture(unit, GL_TEXTURE_CUBE_MAP, shown ? m_objects[shown->m_number] : m_whiteCube);
    else
        glState.BindTexture(unit, GL_TEXTURE_2D, shown ? m_objects[shown->m_number] : m_white);
    glState.BindSampler(unit, m_samplers[down * 3 + right]);
}

int cOpenGLRenderer::ReadTexture(int texture, int side, int level, unsigned char *pixels)
{
    const cCardTexture &source = m_textures[texture];
    if (!source.m_made || side >= source.m_sides || level >= source.m_mipLevels)
        return 0;
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_copyFrames[0]);
    gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, Side(source, side), m_objects[texture], level);
    gl.ReadPixels(0, 0, source.m_width >> level, source.m_height >> level, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_frame);
    return 1;
}

int cOpenGLRenderer::SetLoadingState(int state)
{
    ForgetUnusedCopies(0);
    if (state == 2)
        SendEverything();
    return cShaderRenderer::SetLoadingState(state);
}

cRenderer *GetOpenGLRenderer()
{
    static cOpenGLRenderer renderer;
    return &renderer;
}
