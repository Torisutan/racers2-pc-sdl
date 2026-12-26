// OpenGLState.cpp -- see OpenGLState.h. Port only.
#include "OpenGLState.h"

cOpenGLState glState;

void cOpenGLState::Forget()
{
    for (int &on : m_switches)
        on = -1;
    m_depthMask = -1;
    m_depthFunc = m_blendSource = m_blendDestination = m_cullFace = UNKNOWN;
    m_offsetKnown = false;
    m_offsetFactor = m_offsetUnits = 0.0f;
    m_program = m_vertices = m_buffer = m_activeUnit = UNKNOWN;
    for (int i = 0; i < UNITS; i++)
        m_textures[i] = m_cubes[i] = m_samplers[i] = UNKNOWN;
}

void cOpenGLState::Switch(GLenum what, int on)
{
    static const GLenum known[SWITCHES] = { GL_BLEND, GL_CULL_FACE, GL_DEPTH_TEST, GL_STENCIL_TEST, GL_POLYGON_OFFSET_FILL };
    for (int i = 0; i < SWITCHES; i++) {
        if (known[i] != what)
            continue;
        if (m_switches[i] == on)
            return;
        m_switches[i] = on;
    }
    if (on)
        gl.Enable(what);
    else
        gl.Disable(what);
}

void cOpenGLState::DepthMask(GLboolean on)
{
    if (m_depthMask == on)
        return;
    m_depthMask = on;
    gl.DepthMask(on);
}

void cOpenGLState::DepthFunc(GLenum test)
{
    if (m_depthFunc == test)
        return;
    m_depthFunc = test;
    gl.DepthFunc(test);
}

void cOpenGLState::BlendFunc(GLenum source, GLenum destination)
{
    if (m_blendSource == source && m_blendDestination == destination)
        return;
    m_blendSource = source;
    m_blendDestination = destination;
    gl.BlendFunc(source, destination);
}

void cOpenGLState::CullFace(GLenum side)
{
    if (m_cullFace == side)
        return;
    m_cullFace = side;
    gl.CullFace(side);
}

void cOpenGLState::PolygonOffset(float factor, float units)
{
    const float now[2] = { factor, units }, before[2] = { m_offsetFactor, m_offsetUnits };
    if (m_offsetKnown && memcmp(now, before, sizeof(now)) == 0)
        return;
    m_offsetKnown = true;
    m_offsetFactor = factor;
    m_offsetUnits = units;
    gl.PolygonOffset(factor, units);
}

void cOpenGLState::UseProgram(GLuint program)
{
    if (m_program == program)
        return;
    m_program = program;
    gl.UseProgram(program);
}

void cOpenGLState::BindVertexArray(GLuint vertices)
{
    if (m_vertices == vertices)
        return;
    m_vertices = vertices;
    gl.BindVertexArray(vertices);
}

void cOpenGLState::BindVertexBuffer(GLuint buffer)
{
    if (m_buffer == buffer)
        return;
    m_buffer = buffer;
    gl.BindBuffer(GL_ARRAY_BUFFER, buffer);
}

void cOpenGLState::Activate(GLuint unit)
{
    if (m_activeUnit == unit)
        return;
    m_activeUnit = unit;
    gl.ActiveTexture(GL_TEXTURE0 + unit);
}

void cOpenGLState::BindTexture(GLuint unit, GLenum target, GLuint texture)
{
    GLuint &known = (target == GL_TEXTURE_2D ? m_textures : m_cubes)[unit];
    if (known == texture)
        return;
    Activate(unit);
    known = texture;
    gl.BindTexture(target, texture);
}

void cOpenGLState::OpenTexture(GLenum target, GLuint texture)
{
    Activate(0);
    BindTexture(0, target, texture);
}

void cOpenGLState::BindSampler(GLuint unit, GLuint sampler)
{
    if (m_samplers[unit] == sampler)
        return;
    m_samplers[unit] = sampler;
    gl.BindSampler(unit, sampler);
}

void cOpenGLState::DeleteTexture(GLuint &texture)
{
    if (texture == 0)
        return;
    for (int i = 0; i < UNITS; i++) {
        if (m_textures[i] == texture)
            m_textures[i] = UNKNOWN;
        if (m_cubes[i] == texture)
            m_cubes[i] = UNKNOWN;
    }
    gl.DeleteTextures(1, &texture);
    texture = 0;
}

void cOpenGLState::DeleteVertexArray(GLuint &vertices)
{
    if (vertices == 0)
        return;
    if (m_vertices == vertices)
        m_vertices = UNKNOWN;
    gl.DeleteVertexArrays(1, &vertices);
    vertices = 0;
}

void cOpenGLState::DeleteBuffer(GLuint &buffer)
{
    if (buffer == 0)
        return;
    if (m_buffer == buffer)
        m_buffer = UNKNOWN;
    gl.DeleteBuffers(1, &buffer);
    buffer = 0;
}
