#ifndef LR2_OPENGL_H
#define LR2_OPENGL_H

// The functions of OpenGL that the renderer uses: `gl.Clear(...)` is glClear. Port only. The header is that of OpenGL ES 3.0, so that
// nothing gets in that only a PC has; OpenGL 3.3 has all of it as well.
#define GL_GLES_PROTOTYPES 0
#include <GLES3/gl3.h>

// The type of each function in gl3.h, and its name without "gl".
#define LR2_OPENGL_FUNCTIONS(F) \
    F(PFNGLACTIVETEXTUREPROC, ActiveTexture) \
    F(PFNGLATTACHSHADERPROC, AttachShader) \
    F(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) \
    F(PFNGLBINDRENDERBUFFERPROC, BindRenderbuffer) \
    F(PFNGLBINDTEXTUREPROC, BindTexture) \
    F(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) \
    F(PFNGLBLITFRAMEBUFFERPROC, BlitFramebuffer) \
    F(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus) \
    F(PFNGLCLEARCOLORPROC, ClearColor) \
    F(PFNGLCLEARDEPTHFPROC, ClearDepthf) \
    F(PFNGLCLEARPROC, Clear) \
    F(PFNGLCLEARSTENCILPROC, ClearStencil) \
    F(PFNGLCOLORMASKPROC, ColorMask) \
    F(PFNGLCOMPILESHADERPROC, CompileShader) \
    F(PFNGLCREATEPROGRAMPROC, CreateProgram) \
    F(PFNGLCREATESHADERPROC, CreateShader) \
    F(PFNGLDELETEFRAMEBUFFERSPROC, DeleteFramebuffers) \
    F(PFNGLDELETEPROGRAMPROC, DeleteProgram) \
    F(PFNGLDELETERENDERBUFFERSPROC, DeleteRenderbuffers) \
    F(PFNGLDELETESHADERPROC, DeleteShader) \
    F(PFNGLDELETETEXTURESPROC, DeleteTextures) \
    F(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays) \
    F(PFNGLDEPTHMASKPROC, DepthMask) \
    F(PFNGLDISABLEPROC, Disable) \
    F(PFNGLDRAWARRAYSPROC, DrawArrays) \
    F(PFNGLFRAMEBUFFERRENDERBUFFERPROC, FramebufferRenderbuffer) \
    F(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) \
    F(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) \
    F(PFNGLGENRENDERBUFFERSPROC, GenRenderbuffers) \
    F(PFNGLGENTEXTURESPROC, GenTextures) \
    F(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) \
    F(PFNGLGETERRORPROC, GetError) \
    F(PFNGLGETINTEGERVPROC, GetIntegerv) \
    F(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog) \
    F(PFNGLGETPROGRAMIVPROC, GetProgramiv) \
    F(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) \
    F(PFNGLGETSHADERIVPROC, GetShaderiv) \
    F(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) \
    F(PFNGLLINKPROGRAMPROC, LinkProgram) \
    F(PFNGLREADPIXELSPROC, ReadPixels) \
    F(PFNGLRENDERBUFFERSTORAGEPROC, RenderbufferStorage) \
    F(PFNGLSHADERSOURCEPROC, ShaderSource) \
    F(PFNGLSTENCILMASKPROC, StencilMask) \
    F(PFNGLTEXIMAGE2DPROC, TexImage2D) \
    F(PFNGLTEXPARAMETERIPROC, TexParameteri) \
    F(PFNGLTEXSUBIMAGE2DPROC, TexSubImage2D) \
    F(PFNGLUNIFORM1IPROC, Uniform1i) \
    F(PFNGLUSEPROGRAMPROC, UseProgram) \
    F(PFNGLVIEWPORTPROC, Viewport)

struct sOpenGL {
#define LR2_DECLARE(type, name) type name;
    LR2_OPENGL_FUNCTIONS(LR2_DECLARE)
#undef LR2_DECLARE

    const char *Load();         // with a window that has OpenGL. 0 = all are there, else the name of one that is missing
};
extern sOpenGL gl;

// Builds a program of a vertex and a fragment shader, written for both GLSL 3.30 and GLSL ES 3.00 without their first line. An error is
// printed, and the result is 0.
GLuint BuildOpenGLProgram(const char *name, const char *vertexShader, const char *fragmentShader);

#endif // LR2_OPENGL_H
