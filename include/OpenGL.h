#ifndef LR2_OPENGL_H
#define LR2_OPENGL_H

// The functions of OpenGL that the renderer uses: `gl.Clear(...)` is glClear. Port only. The header is that of OpenGL ES 3.0, so that
// nothing gets in that only a PC has; OpenGL 3.3 has all of it as well.
#define GL_GLES_PROTOTYPES 0
#include <GLES3/gl3.h>

// The one thing OpenGL 3.3 must be told that OpenGL ES 3 always does (and has no name for): to mix the sides of a cube texture along its
// edges. Not with gl.isES.
#define LR2_GL_TEXTURE_CUBE_MAP_SEAMLESS 0x884f

// The type of each function in gl3.h, and its name without "gl".
#define LR2_OPENGL_FUNCTIONS(F) \
    F(PFNGLACTIVETEXTUREPROC, ActiveTexture) \
    F(PFNGLATTACHSHADERPROC, AttachShader) \
    F(PFNGLBINDBUFFERPROC, BindBuffer) \
    F(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) \
    F(PFNGLBINDRENDERBUFFERPROC, BindRenderbuffer) \
    F(PFNGLBINDSAMPLERPROC, BindSampler) \
    F(PFNGLBINDTEXTUREPROC, BindTexture) \
    F(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) \
    F(PFNGLBLENDFUNCPROC, BlendFunc) \
    F(PFNGLBLITFRAMEBUFFERPROC, BlitFramebuffer) \
    F(PFNGLFINISHPROC, Finish) \
    F(PFNGLFENCESYNCPROC, FenceSync) \
    F(PFNGLCLIENTWAITSYNCPROC, ClientWaitSync) \
    F(PFNGLDELETESYNCPROC, DeleteSync) \
    F(PFNGLBUFFERDATAPROC, BufferData) \
    F(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus) \
    F(PFNGLCLEARPROC, Clear) \
    F(PFNGLCLEARCOLORPROC, ClearColor) \
    F(PFNGLCLEARDEPTHFPROC, ClearDepthf) \
    F(PFNGLCLEARSTENCILPROC, ClearStencil) \
    F(PFNGLCOLORMASKPROC, ColorMask) \
    F(PFNGLCOMPILESHADERPROC, CompileShader) \
    F(PFNGLCREATEPROGRAMPROC, CreateProgram) \
    F(PFNGLCREATESHADERPROC, CreateShader) \
    F(PFNGLCULLFACEPROC, CullFace) \
    F(PFNGLDELETEBUFFERSPROC, DeleteBuffers) \
    F(PFNGLDELETEFRAMEBUFFERSPROC, DeleteFramebuffers) \
    F(PFNGLDELETEPROGRAMPROC, DeleteProgram) \
    F(PFNGLDELETERENDERBUFFERSPROC, DeleteRenderbuffers) \
    F(PFNGLDELETESAMPLERSPROC, DeleteSamplers) \
    F(PFNGLDELETESHADERPROC, DeleteShader) \
    F(PFNGLDELETETEXTURESPROC, DeleteTextures) \
    F(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays) \
    F(PFNGLDEPTHFUNCPROC, DepthFunc) \
    F(PFNGLDEPTHMASKPROC, DepthMask) \
    F(PFNGLDISABLEPROC, Disable) \
    F(PFNGLDISABLEVERTEXATTRIBARRAYPROC, DisableVertexAttribArray) \
    F(PFNGLDRAWARRAYSPROC, DrawArrays) \
    F(PFNGLDRAWELEMENTSPROC, DrawElements) \
    F(PFNGLENABLEPROC, Enable) \
    F(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) \
    F(PFNGLFRAMEBUFFERRENDERBUFFERPROC, FramebufferRenderbuffer) \
    F(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) \
    F(PFNGLFRONTFACEPROC, FrontFace) \
    F(PFNGLGENBUFFERSPROC, GenBuffers) \
    F(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) \
    F(PFNGLGENRENDERBUFFERSPROC, GenRenderbuffers) \
    F(PFNGLGENSAMPLERSPROC, GenSamplers) \
    F(PFNGLGENTEXTURESPROC, GenTextures) \
    F(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) \
    F(PFNGLGETERRORPROC, GetError) \
    F(PFNGLGETINTEGERVPROC, GetIntegerv) \
    F(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog) \
    F(PFNGLGETPROGRAMIVPROC, GetProgramiv) \
    F(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) \
    F(PFNGLGETSHADERIVPROC, GetShaderiv) \
    F(PFNGLGETSTRINGPROC, GetString) \
    F(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) \
    F(PFNGLLINKPROGRAMPROC, LinkProgram) \
    F(PFNGLPOLYGONOFFSETPROC, PolygonOffset) \
    F(PFNGLREADPIXELSPROC, ReadPixels) \
    F(PFNGLRENDERBUFFERSTORAGEPROC, RenderbufferStorage) \
    F(PFNGLSAMPLERPARAMETERIPROC, SamplerParameteri) \
    F(PFNGLSHADERSOURCEPROC, ShaderSource) \
    F(PFNGLSTENCILFUNCPROC, StencilFunc) \
    F(PFNGLSTENCILMASKPROC, StencilMask) \
    F(PFNGLSTENCILOPPROC, StencilOp) \
    F(PFNGLSTENCILOPSEPARATEPROC, StencilOpSeparate) \
    F(PFNGLTEXIMAGE2DPROC, TexImage2D) \
    F(PFNGLTEXPARAMETERIPROC, TexParameteri) \
    F(PFNGLTEXSUBIMAGE2DPROC, TexSubImage2D) \
    F(PFNGLUNIFORM1FPROC, Uniform1f) \
    F(PFNGLUNIFORM1IPROC, Uniform1i) \
    F(PFNGLUNIFORM4FPROC, Uniform4f) \
    F(PFNGLUNIFORM4FVPROC, Uniform4fv) \
    F(PFNGLUNIFORMMATRIX3FVPROC, UniformMatrix3fv) \
    F(PFNGLUNIFORMMATRIX4FVPROC, UniformMatrix4fv) \
    F(PFNGLUSEPROGRAMPROC, UseProgram) \
    F(PFNGLVERTEXATTRIB4FPROC, VertexAttrib4f) \
    F(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) \
    F(PFNGLVIEWPORTPROC, Viewport)

struct sOpenGL {
#define LR2_DECLARE(type, name) type name;
    LR2_OPENGL_FUNCTIONS(LR2_DECLARE)
#undef LR2_DECLARE
    int isES;                   // OpenGL ES 3 instead of OpenGL 3.3

    const char *Load();         // with a window that has OpenGL. 0 = all are there, else the name of one that is missing
};
extern sOpenGL gl;

// Builds a program of a vertex and a fragment shader, written for both GLSL 3.30 and GLSL ES 3.00 without their first line. An error is
// printed, and the result is 0. `settings` comes before both: lines with #define.
GLuint BuildOpenGLProgram(const char *name, const char *vertexShader, const char *fragmentShader, const char *settings = "");

#endif // LR2_OPENGL_H
