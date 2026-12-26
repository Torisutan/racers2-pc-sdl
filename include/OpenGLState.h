#ifndef LR2_OPENGLSTATE_H
#define LR2_OPENGLSTATE_H

// What OpenGL is set to, so that nothing is set twice: a call that changes nothing still costs the driver time, and the game sets nearly
// everything again for each model. Port only.
//
// Whatever is listed here must only be changed through it. Forget() makes it set everything again, for a new window.
#include "OpenGL.h"
#include <string.h>

class cOpenGLState {
public:
    enum { UNITS = 3 };

    cOpenGLState() { Forget(); }
    void Forget();

    void Enable(GLenum what) { Switch(what, 1); }
    void Disable(GLenum what) { Switch(what, 0); }
    void DepthMask(GLboolean on);
    void DepthFunc(GLenum test);
    void BlendFunc(GLenum source, GLenum destination);
    void CullFace(GLenum side);
    void PolygonOffset(float factor, float units);
    void UseProgram(GLuint program);
    void BindVertexArray(GLuint vertices);
    void BindVertexBuffer(GLuint buffer);                           // GL_ARRAY_BUFFER; the other one belongs to the vertex array
    void BindTexture(GLuint unit, GLenum target, GLuint texture);   // to draw with
    void OpenTexture(GLenum target, GLuint texture);                // to change it: it is also the active one then
    void BindSampler(GLuint unit, GLuint sampler);
    // OpenGL gives their numbers out again.
    void DeleteTexture(GLuint &texture);
    void DeleteVertexArray(GLuint &vertices);
    void DeleteBuffer(GLuint &buffer);

private:
    enum { SWITCHES = 5 };
    static constexpr GLuint UNKNOWN = 0xffffffffu;

    void Switch(GLenum what, int on);
    void Activate(GLuint unit);

    int    m_switches[SWITCHES];        // -1 = unknown
    int    m_depthMask;
    GLenum m_depthFunc, m_blendSource, m_blendDestination, m_cullFace;
    bool   m_offsetKnown;
    float  m_offsetFactor, m_offsetUnits;
    GLuint m_program, m_vertices, m_buffer, m_activeUnit;
    GLuint m_textures[UNITS], m_cubes[UNITS], m_samplers[UNITS];
};
extern cOpenGLState glState;

// The value of a uniform of the program in use, sent only if it is another one. COUNT: how many numbers it has at most.
template <int COUNT> class cOpenGLUniform {
public:
    cOpenGLUniform() : m_place(-1), m_known(0) {}
    void Find(GLuint program, const char *name)
    {
        m_place = gl.GetUniformLocation(program, name);
        m_known = 0;
    }
    void Set(int value)
    {
        static_assert(COUNT == 1 && sizeof(int) == sizeof(float), "one number");
        if (IsNew(&value, 1))
            gl.Uniform1i(m_place, value);
    }
    void Set(float value)
    {
        static_assert(COUNT == 1, "one number");
        if (IsNew(&value, 1))
            gl.Uniform1f(m_place, value);
    }
    void SetVectors(const float *values, int vectors)
    {
        if (IsNew(values, vectors * 4))
            gl.Uniform4fv(m_place, vectors, values);
    }
    bool SetMatrix4(const float *values)        // false: it is the same
    {
        static_assert(COUNT == 16, "a matrix");
        if (!IsNew(values, 16))
            return false;
        gl.UniformMatrix4fv(m_place, 1, GL_FALSE, values);
        return true;
    }
    void SetMatrix3(const float *values)
    {
        static_assert(COUNT == 9, "a matrix");
        if (IsNew(values, 9))
            gl.UniformMatrix3fv(m_place, 1, GL_FALSE, values);
    }

private:
    bool IsNew(const void *values, int count)
    {
        const size_t size = (size_t)count * sizeof(float);
        if (count <= m_known && memcmp(m_values, values, size) == 0)
            return false;
        memcpy(m_values, values, size);
        if (count > m_known)
            m_known = count;
        return true;
    }

    GLint m_place;
    int   m_known;                      // so many of m_values are what the program has
    unsigned char m_values[COUNT * sizeof(float)];
};

#endif // LR2_OPENGLSTATE_H
