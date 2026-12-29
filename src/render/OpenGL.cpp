// OpenGL.cpp -- gets the functions of OpenGL from the system and builds shaders (OpenGL.h). Port only.
#include "OpenGL.h"
#include "Log.h"
#include "PlatformWindow.h"
#include <stdio.h>
#include <string.h>

sOpenGL gl;

const char *sOpenGL::Load()
{
#define LR2_LOAD(type, name) \
    name = reinterpret_cast<type>(PlatformOpenGLFunction("gl" #name)); \
    if (name == 0) \
        return "gl" #name;
    LR2_OPENGL_FUNCTIONS(LR2_LOAD)
#undef LR2_LOAD
    const char *version = reinterpret_cast<const char *>(gl.GetString(GL_VERSION));
    const char *vendor = reinterpret_cast<const char *>(gl.GetString(GL_VENDOR)), *card = reinterpret_cast<const char *>(gl.GetString(GL_RENDERER));
    Log("OpenGL: %s, \"%s\" of %s", version ? version : "?", card ? card : "?", vendor ? vendor : "?");
    isES = version != 0 && strncmp(version, "OpenGL ES", 9) == 0;
    return 0;
}

static GLuint BuildShader(const char *name, GLenum kind, const char *settings, const char *source)
{
    const char *parts[] = { gl.isES ? "#version 300 es\n" : "#version 330 core\n", settings, source };
    const GLuint shader = gl.CreateShader(kind);
    gl.ShaderSource(shader, 3, parts, 0);
    gl.CompileShader(shader);
    GLint ok = 0;
    gl.GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok)
        return shader;
    char text[1000] = "";
    gl.GetShaderInfoLog(shader, (GLsizei)sizeof(text), 0, text);
    LogError("OpenGL: %s shader \"%s\": %s", kind == GL_VERTEX_SHADER ? "vertex" : "fragment", name, text);
    gl.DeleteShader(shader);
    return 0;
}

GLuint BuildOpenGLProgram(const char *name, const char *vertexShader, const char *fragmentShader, const char *settings)
{
    const GLuint vertex = BuildShader(name, GL_VERTEX_SHADER, settings, vertexShader);
    const GLuint fragment = BuildShader(name, GL_FRAGMENT_SHADER, settings, fragmentShader);
    GLuint program = 0;
    if (vertex && fragment) {
        program = gl.CreateProgram();
        gl.AttachShader(program, vertex);
        gl.AttachShader(program, fragment);
        gl.LinkProgram(program);
        GLint ok = 0;
        gl.GetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            char text[1000] = "";
            gl.GetProgramInfoLog(program, (GLsizei)sizeof(text), 0, text);
            LogError("OpenGL: program \"%s\": %s", name, text);
            gl.DeleteProgram(program);
            program = 0;
        }
    }
    gl.DeleteShader(vertex);            // the program keeps them; 0 is allowed
    gl.DeleteShader(fragment);
    return program;
}
