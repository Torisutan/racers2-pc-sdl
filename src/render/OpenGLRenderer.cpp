// OpenGLRenderer.cpp -- draws with OpenGL 3.3 ("/renderer opengl"). Port only. So far it shows the movies, overlays (text,
// menus, loading screens) and single polygons (docs/ROADMAP.md, step 8).
//
// The game draws into a picture of its own with the size it wants; showing it copies that to the window. So a picture can be saved even
// if the window is covered, and in full screen the screen keeps its mode.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "MovieFile.h"
#include "NoRenderer.h"
#include "Overlay.h"
#include "OpenGL.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
#include "RenderQuad.h"
#include "Screenshot.h"
#include "TGAReader.h"
#include "Texture.h"
#include "TextureImage.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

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

struct sFlatVertex {
    float      x, y, z, w;
    cBGRA      colour;
    cTextureUV uv;
};

struct cOpenGLTexture : cTexture {
    GLuint m_object;            // 0 = empty
    int    m_sides;             // 6 = a cube, else 1

    cOpenGLTexture() : m_object(0), m_sides(1)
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

struct cOpenGLRenderer : cNoRenderer {
    cOpenGLRenderer()
        : m_frame(0), m_frameColour(0), m_frameDepth(0), m_noVertices(0), m_movieProgram(0), m_movieTexture(0), m_movieWidth(0),
          m_movieHeight(0), m_moviePixels(0), m_background(0, 0, 0, 255), m_checking(0), m_copyFrame(0), m_white(0), m_samplers(),
          m_flatProgram(0), m_flatTransform(-1), m_flatLeastAlpha(-1), m_flatVertices(0), m_flatBuffer(0), m_pixelShift(0.0f),
          m_transparencyOverride(-1), m_pipeline(RENDER_PIPELINE_0), m_leastAlpha(0.0f) {}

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

    void SetCurrentViewport(unsigned int viewport) override;
    void SetZBuffer(int enable) override;
    void SetZBufferWriteOnly() override;
    void SetTransparency(int mode) override;
    void SetTransparencyOverride(int mode) override { m_transparencyOverride = mode; }
    void RemoveTransparencyOverride() override { m_transparencyOverride = -1; }
    void SetRenderPipeline(eRenderPipeline pipeline) override;
    void RenderOverlay(sOverlayProps &props, cTextureBlends &blends) override;
    void RenderPolygon(cPolygon &polygon) override;

protected:
    int OpenOutput() override;

private:
    void SavePicture(const char *name);     // 0 = as a photo
    void CheckErrors(const char *where) const;
    int  UploadSide(int texture, const cBitmap &bitmap, int side, int sides);
    void CopyDefaultSkyBox();
    void ApplyViewport();
    void ResetStates();
    void BindTexture(unsigned int unit, int texture, int addressing);
    void DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace);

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
    GLint  m_flatTransform, m_flatLeastAlpha;
    GLuint m_flatVertices, m_flatBuffer;
    float  m_pixelShift;                                // "/halfpixel"
    int    m_transparencyOverride;                      // -1 = none
    eRenderPipeline m_pipeline;
    float  m_leastAlpha;
    cOpenGLTexture m_textures[MAX_TEXTURES];
};

int cOpenGLRenderer::OpenOutput()
{
    if (!OpenRendererWindow(g_screenSize->w, g_screenSize->h, g_screenSize->fullScreen, 1))
        return 0;
    if (const char *missing = gl.Load()) {
        SetStartError("The graphics driver has no %s.", missing);
        return 0;
    }
    m_checking = CmdLine_HasArg("/checkopengl");
    PlatformSetVSync(g_screenSize->vSync);
    if (!g_screenSize->fullScreen) {
        int width, height;
        PlatformWindowSize(width, height);
        if (width > 0 && height > 0)
            SetScreenMode(g_screenSize, width, height, 32, 0);
    }

    gl.GenTextures(1, &m_frameColour);
    gl.BindTexture(GL_TEXTURE_2D, m_frameColour);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, g_screenSize->w, g_screenSize->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.GenRenderbuffers(1, &m_frameDepth);
    gl.BindRenderbuffer(GL_RENDERBUFFER, m_frameDepth);
    gl.RenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, g_screenSize->w, g_screenSize->h);
    gl.GenFramebuffers(1, &m_frame);
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_frame);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_frameColour, 0);
    gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_frameDepth);
    if (gl.CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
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
    gl.UseProgram(m_movieProgram);
    gl.Uniform1i(gl.GetUniformLocation(m_movieProgram, "picture"), 0);

    m_flatProgram = BuildOpenGLProgram("flat", sFlatVertexShader, sFlatFragmentShader);
    if (m_flatProgram == 0) {
        SetStartError("The graphics driver does not accept the shaders of the game.");
        return 0;
    }
    gl.UseProgram(m_flatProgram);
    gl.Uniform1i(gl.GetUniformLocation(m_flatProgram, "picture"), 0);
    m_flatTransform = gl.GetUniformLocation(m_flatProgram, "transform");
    m_flatLeastAlpha = gl.GetUniformLocation(m_flatProgram, "leastAlpha");
    gl.GenVertexArrays(1, &m_flatVertices);
    gl.BindVertexArray(m_flatVertices);
    gl.GenBuffers(1, &m_flatBuffer);
    gl.BindBuffer(GL_ARRAY_BUFFER, m_flatBuffer);
    gl.VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(sFlatVertex), (const void *)offsetof(sFlatVertex, x));
    gl.VertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(sFlatVertex), (const void *)offsetof(sFlatVertex, colour));
    gl.VertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(sFlatVertex), (const void *)offsetof(sFlatVertex, uv));
    for (GLuint i = 0; i < 3; i++)
        gl.EnableVertexAttribArray(i);

    static const unsigned char white[4] = { 255, 255, 255, 255 };
    gl.GenTextures(1, &m_white);
    gl.BindTexture(GL_TEXTURE_2D, m_white);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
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
    gl.DeleteTextures(1, &m_white);
    gl.DeleteSamplers(9, m_samplers);
    gl.DeleteBuffers(1, &m_flatBuffer);
    gl.DeleteVertexArrays(1, &m_flatVertices);
    gl.DeleteProgram(m_flatProgram);
    gl.DeleteProgram(m_movieProgram);
    gl.DeleteVertexArrays(1, &m_noVertices);
    gl.DeleteFramebuffers(1, &m_frame);
    gl.DeleteRenderbuffers(1, &m_frameDepth);
    gl.DeleteTextures(1, &m_frameColour);
    CheckErrors("end");
    m_flatProgram = m_flatVertices = m_flatBuffer = m_white = 0;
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
        gl.DepthMask(GL_TRUE);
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
    gl.ActiveTexture(GL_TEXTURE0);
    gl.GenTextures(1, &m_movieTexture);
    gl.BindTexture(GL_TEXTURE_2D, m_movieTexture);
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
        gl.DeleteTextures(1, &m_movieTexture);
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
    gl.Disable(GL_BLEND);
    gl.Disable(GL_CULL_FACE);
    gl.Disable(GL_DEPTH_TEST);
    gl.Disable(GL_STENCIL_TEST);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindSampler(0, 0);
    gl.BindTexture(GL_TEXTURE_2D, m_movieTexture);
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_movieWidth, m_movieHeight, GL_RGBA, GL_UNSIGNED_BYTE, m_moviePixels);
    gl.UseProgram(m_movieProgram);
    gl.BindVertexArray(m_noVertices);
    gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    FinishRendering();
    DisplayBackSurface();
}

// ---- states and flat pictures

// The states nobody sets again for each thing that is drawn.
void cOpenGLRenderer::ResetStates()
{
    gl.FrontFace(GL_CW);
    gl.CullFace(GL_BACK);
    gl.Enable(GL_CULL_FACE);
    gl.Disable(GL_STENCIL_TEST);
    gl.Disable(GL_DITHER);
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
        gl.Enable(GL_DEPTH_TEST);
        gl.DepthMask(GL_TRUE);
        gl.DepthFunc(GL_LEQUAL);
    } else {
        gl.Disable(GL_DEPTH_TEST);
        gl.DepthMask(GL_FALSE);
    }
}

void cOpenGLRenderer::SetZBufferWriteOnly()
{
    gl.DepthMask(GL_TRUE);
    gl.DepthFunc(GL_ALWAYS);
}

// 0 = solid, but pixels that are more than half transparent are left out. The other modes as in cPS2Renderer::SetTransparency.
void cOpenGLRenderer::SetTransparency(int mode)
{
    if (m_transparencyOverride != -1)
        mode = m_transparencyOverride;
    m_leastAlpha = mode == 0 ? 127.5f / 255.0f : 0.0f;
    gl.DepthMask(mode == 0 ? GL_TRUE : GL_FALSE);
    if (mode == 0) {
        gl.Disable(GL_BLEND);
        return;
    }
    gl.Enable(GL_BLEND);
    switch (mode) {
    case 1:
    case 7:
        gl.BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case 2:
        gl.BlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
        break;
    case 3:
        gl.BlendFunc(GL_SRC_ALPHA, GL_ONE);
        break;
    case 4:
        gl.BlendFunc(GL_ONE, GL_ONE);
        break;
    case 5:
        gl.BlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case 6:
        gl.BlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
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
    case RENDER_PIPELINE_BEGIN_PARTICLES:
    case RENDER_PIPELINE_BEGIN_POLYGONS:
        gl.Disable(GL_CULL_FACE);
        SetNoWorldMatrix();
        break;
    case RENDER_PIPELINE_END_PARTICLES:
    case RENDER_PIPELINE_END_POLYGONS:
        gl.Enable(GL_CULL_FACE);
        break;
    case RENDER_PIPELINE_BEGIN_OVERLAYS:
        SetZBuffer(0);
        break;
    case RENDER_PIPELINE_END_OVERLAYS:
        SetZBuffer(1);
        break;
    default:
        break;
    }
    m_pipeline = pipeline;
}

// `addressing` is cTextureBlend's m_b7: the texture repeats to the right (1) and down (2), or mirrored (4, 8); otherwise its edge goes on.
void cOpenGLRenderer::BindTexture(unsigned int unit, int texture, int addressing)
{
    GLuint object = 0;
    if (texture >= 0) {
        const cOpenGLTexture &shown = m_textures[m_redirection[texture]];
        if (shown.m_sides == 1)
            object = shown.m_object;
    }
    const int right = (addressing & 5) == 1 ? 1 : (addressing & 5) == 4 ? 2 : 0;
    const int down = (addressing & 10) == 2 ? 1 : (addressing & 10) == 8 ? 2 : 0;
    gl.ActiveTexture(GL_TEXTURE0 + unit);
    gl.BindTexture(GL_TEXTURE_2D, object ? object : m_white);
    gl.BindSampler(unit, m_samplers[down * 3 + right]);
}

// Draws a strip of triangles. In the clip space of Direct3D the nearest depth is 0, in that of OpenGL it is -1.
void cOpenGLRenderer::DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace)
{
    const cRect &area = m_viewports[m_currentViewport].area;
    const float shiftX = m_pixelShift * 2.0f / (float)area.w, shiftY = m_pixelShift * -2.0f / (float)area.h;
    sMatrix4 matrix = toClipSpace;
    for (int i = 0; i < 4; i++) {
        float (&row)[4] = matrix.m[i];
        row[0] += row[3] * shiftX;
        row[1] += row[3] * shiftY;
        row[2] = row[2] * 2.0f - row[3];
    }
    gl.UseProgram(m_flatProgram);
    gl.UniformMatrix4fv(m_flatTransform, 1, GL_FALSE, matrix.m[0]);
    gl.Uniform1f(m_flatLeastAlpha, m_leastAlpha);
    gl.BindVertexArray(m_flatVertices);
    gl.BindBuffer(GL_ARRAY_BUFFER, m_flatBuffer);
    gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)count * sizeof(sFlatVertex)), vertices, GL_STREAM_DRAW);
    gl.DrawArrays(GL_TRIANGLE_STRIP, 0, count);
}

void cOpenGLRenderer::RenderOverlay(sOverlayProps &props, cTextureBlends &blends)
{
    const cRect &area = m_viewports[m_currentViewport].area;
    const float width = (float)area.w, height = (float)area.h;
    sPoint corner[4];
    cTextureUV uv[4];
    if (GetOverlayCorners(props, sPoint(0.0f, 0.0f), sPoint(width, height), corner, uv) == 0)
        return;
    SetTransparency(props.i44 == 7 && props.colour.a == 255 ? 0 : props.i44);
    gl.DepthMask(GL_FALSE);
    BindTexture(0, blends.m_blends[0].m_state.m_texture, blends.m_blends[0].m_state.m_b7);
    sFlatVertex vertices[4];
    for (int i = 0; i < 4; i++)
        vertices[i] = { corner[i].x, corner[i].y, 1.0f, 1.0f, props.colour, uv[i] };
    const sMatrix4 fromPixels = { { { 2.0f / width, 0.0f, 0.0f, 0.0f }, { 0.0f, -2.0f / height, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f },
                                    { -1.0f, 1.0f, 0.0f, 1.0f } } };
    DrawFlat(vertices, 4, fromPixels);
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

// ---- textures

int cOpenGLTexture::Create(int width, int height, int levels, int sides)
{
    Delete();
    m_width = (short)width;
    m_height = (short)height;
    m_sides = sides;
    SetMipLevels(levels);
    gl.GenTextures(1, &m_object);
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(Target(), m_object);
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
        gl.DeleteTextures(1, &m_object);
    m_object = 0;
}

int cOpenGLTexture::Fill(const cBitmap &bitmap, int side, int levels)
{
    unsigned char *pixels = (unsigned char *)malloc((size_t)m_width * (size_t)m_height * 4);
    if (pixels == 0 || m_object == 0) {
        free(pixels);
        return 0;
    }
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(Target(), m_object);
    for (int level = 0; level < levels; level++) {
        const int width = m_width >> level, height = m_height >> level;
        ReadTextureImage(bitmap, width, height, pixels);
        gl.TexSubImage2D(Side(side), level, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    }
    free(pixels);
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
    if (state == 2)
        CopyDefaultSkyBox();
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
