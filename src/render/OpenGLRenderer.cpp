// OpenGLRenderer.cpp -- draws with OpenGL 3.3 ("/renderer opengl"). Port only. So far it shows the movies and an empty picture
// (docs/ROADMAP.md, step 8).
//
// The game draws into a picture of its own with the size it wants; showing it copies that to the window. So a picture can be saved even
// if the window is covered, and in full screen the screen keeps its mode.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "MovieFile.h"
#include "NoRenderer.h"
#include "OpenGL.h"
#include "PlatformWindow.h"
#include "RenderBackends.h"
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
          m_movieHeight(0), m_moviePixels(0), m_background(0, 0, 0, 255), m_checking(0), m_copyFrame(0) {}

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

protected:
    int OpenOutput() override;

private:
    void SavePicture(const char *name);     // 0 = as a photo
    void CheckErrors(const char *where) const;
    int  UploadSide(int texture, const cBitmap &bitmap, int side, int sides);
    void CopyDefaultSkyBox();

    GLuint m_frame, m_frameColour, m_frameDepth;        // the game's picture
    GLuint m_noVertices;                                // for shaders that make their vertices themselves
    GLuint m_movieProgram, m_movieTexture;
    int    m_movieWidth, m_movieHeight;
    unsigned char *m_moviePixels;
    cRGBA  m_background;
    int    m_checking;                                  // "/checkopengl"
    GLuint m_copyFrame;                                 // to read textures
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
    gl.DeleteProgram(m_movieProgram);
    gl.DeleteVertexArrays(1, &m_noVertices);
    gl.DeleteFramebuffers(1, &m_frame);
    gl.DeleteRenderbuffers(1, &m_frameDepth);
    gl.DeleteTextures(1, &m_frameColour);
    CheckErrors("end");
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
    gl.Viewport(0, 0, g_screenSize->w, g_screenSize->h);
    return 1;
}

// `what`: 1 colour, 2 depth, 4 stencil; 8 = black instead of the background's colour, the original draws a rectangle for it.
int cOpenGLRenderer::EraseBackSurface(unsigned int what)
{
    GLbitfield parts = 0;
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
}

void cOpenGLRenderer::ShowMoviePicture(const sMoviePicture &picture)
{
    if (m_movieTexture == 0 || picture.width != m_movieWidth || picture.height != m_movieHeight)
        return;
    cMovieFile::ToPixels(picture, m_moviePixels, m_movieWidth * 4);
    BeginRendering();
    gl.Disable(GL_BLEND);
    gl.Disable(GL_CULL_FACE);
    gl.Disable(GL_DEPTH_TEST);
    gl.Disable(GL_STENCIL_TEST);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(GL_TEXTURE_2D, m_movieTexture);
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_movieWidth, m_movieHeight, GL_RGBA, GL_UNSIGNED_BYTE, m_moviePixels);
    gl.UseProgram(m_movieProgram);
    gl.BindVertexArray(m_noVertices);
    gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    FinishRendering();
    DisplayBackSurface();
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
