// BasicRenderer.cpp -- see BasicRenderer.h. Port only. The order of the additions is that of the DirectX renderer.
#include "BasicRenderer.h"
#include "ActiveLights.h"
#include "Application.h"
#include "CmdLine.h"
#include "PortOptions.h"
#include "FPUControl.h"
#include "MemorySystem.h"
#include "Particles.h"
#include "PlatformWindow.h"
#include "PortableMaths.h"
#include "RenderBackends.h"
#include "RenderGroup.h"
#include "Terrain2.h"
#include "TerrainOcclusion.h"
#include "TGAReader.h"
#include <math.h>
#include <string.h>

cBasicRenderer *cBasicRenderer::s_watching = 0;

template <class cBuffer> static void TellBeforeOpen(cBuffer &buffer)
{
    if (buffer.m_watched == WATCH_ALL) {
        buffer.m_watched = WATCH_DELETION;
        cBasicRenderer::s_watching->BeforeOpen(buffer);
    }
}

template <class cBuffer> static void TellBeforeDelete(cBuffer &buffer)
{
    if (buffer.m_watched != WATCH_NOTHING) {
        buffer.m_watched = WATCH_NOTHING;
        cBasicRenderer::s_watching->BeforeDelete(buffer);
    }
}

// ---- vertices

void cMemoryVertexBuffer::Create(unsigned flags, int vertices, int uvCount, int dynamic)
{
    cSourceVertexBuffer::Setup(flags, vertices, uvCount, 4);
    m_modifiable = dynamic;
    m_openFor = 0;
    s_waters += m_isWater != 0;
    m_isWater = 0;
    m_revision++;
    cApplication::GetApp()->eMemUsedWillChange();
    m_data = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)(size10 * vertices + 4), "Vertex buffer");
    m_currentVertex = m_data;
    m_inUse = 1;
}

unsigned cMemoryVertexBuffer::s_waters;

void cMemoryVertexBuffer::SetWater(int texture, const Vector *middle, float width, float length, bool isRiver)
{
    m_isRiver = isRiver;
    s_waters++;
    m_isWater = middle ? 2 : 1;
    m_waterTexture = texture;
    if (middle)
        m_waterMiddle = *middle;
    m_waterWidth = width;
    m_waterLength = length;
}

void cMemoryVertexBuffer::Delete()
{
    s_waters += m_isWater != 0;
    m_isWater = 0;
    TellBeforeDelete(*this);
    if (m_inUse) {
        cApplication::GetApp()->eMemUsedWillChange();
        cMemorySystem::GetMemorySys()->FreeMemory(m_data);
        m_data = 0;
        m_inUse = 0;
    }
}

int cMemoryVertexBuffer::Open(int /*first*/, int /*count*/, int write, int /*flags*/)
{
    if (m_openFor != 0)
        return 0;
    TellBeforeOpen(*this);
    m_openFor = write == 1 ? 2 : 1;
    return 1;
}

void cMemoryVertexBuffer::Close(int write)
{
    if (m_openFor != 0 && write == 1)
        m_revision++;
    m_openFor = 0;
}

template <class cSource> void cMemoryVertexBuffer::AddFrom(cSource &source, const char *data, int first)
{
    int count = source.GetNumVertices();
    if (Open(first, count, 1, 0) == 0)
        return;
    int uvCount = source.GetNumTextureCoords();
    if (source.GetFlags() == GetFlags() && uvCount == GetNumTextureCoords()) {
        memcpy(GetVertexOffset(first), data, (size_t)(source.GetVertexSize() * count));
    } else {
        int flags = source.GetFlags() & GetFlags();
        if (uvCount > GetNumTextureCoords())
            uvCount = GetNumTextureCoords();
        SetVertex(first);
        source.SetVertex(0);
        for (int i = 0; i < count; i++) {
            if (flags & 1)
                SetVector(*source.GetVector());
            if (flags & 2)
                SetNormal(*source.GetNormal());
            if (flags & 0x14)
                SetColour(*source.GetColour());
            if (flags & 8)
                for (int t = 0; t < uvCount; t++)
                    SetTextureCoord(t, *source.GetTextureCoord(t));
            SetNextVertex();
            source.SetNextVertex();
        }
    }
    Close(1);
}

void cMemoryVertexBuffer::AddVertices(cSourceVertexBuffer &source, int first)
{
    AddFrom(source, source.m_data, first);
}

void cMemoryVertexBuffer::AddVertices(cVertexBuffer &source, int first)
{
    AddFrom(source, source.GetVertexOffset(0), first);
}

void cMemoryVertexBuffer::Copy(cSourceVertexBuffer &destination)
{
    memcpy(destination.m_data, m_data, (size_t)(GetNumVertices() * GetVertexSize()));
}

// ---- indices

void cMemoryPrimitiveBuffer::Create(ePrimitiveType type, int count)
{
    cApplication::GetApp()->eMemUsedWillChange();
    Setup(type, count, (unsigned short *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)(count * 2 + 4), "Index buffer"));
    m_revision++;
    m_inUse = 1;
}

void cMemoryPrimitiveBuffer::Delete()
{
    TellBeforeDelete(*this);
    if (m_inUse) {
        cApplication::GetApp()->eMemUsedWillChange();
        cMemorySystem::GetMemorySys()->FreeMemory(indexBase);
        indexBase = nextIndex = 0;
        m_inUse = 0;
    }
}

int cMemoryPrimitiveBuffer::Open(int first, int count, int /*write*/)
{
    TellBeforeOpen(*this);
    m_openEnd = count == 0 ? numIndices : first + count;
    return 1;
}

void cMemoryPrimitiveBuffer::Close(int write, int /*finalise*/)
{
    if (write == 1) {
        if (nextIndex - indexBase < m_openEnd)
            nextIndex = indexBase + m_openEnd;
        m_revision++;
    }
}

// ---- the renderer

static const sMatrix4 sIdentity = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f },
                                      { 0.0f, 0.0f, 0.0f, 1.0f } } };

cBasicRenderer::cBasicRenderer()
    : m_sizeIsOpen(0), m_world(sIdentity), m_view(sIdentity), m_projection(sIdentity), m_screen(sIdentity), m_worldView(sIdentity),
      m_worldViewProjection(sIdentity), m_worldToScreen(sIdentity), m_matricesValid(0), m_surroundings(sIdentity), m_textureTransforms(), m_texturesMoved(0), m_terrainPicture(),
      m_nearClip(0.0f), m_particleScale(0.0f), m_mirrored(0),
      m_viewports(), m_currentViewport(0), m_wholeViewport(0), m_lights(), m_ambientLight(0.0f, 0.0f, 0.0f, 0.0f), m_shadowDirection(0.0f, -1.0f, 0.0f),
      m_clearingSkyBoxes(0), m_customAlpha(1.0f), m_shadowBuffer(0)
{
    for (int i = 0; i < MAX_TEXTURES; i++)
        m_redirection[i] = i;
}

int cBasicRenderer::WaitsForScreen()
{
    return g_screenSize->vSync && !CmdLine_HasArg("/fast") && !CmdLine_HasArg("/between");
}

int cBasicRenderer::Initialise()
{
    // The size of the screen, unless another one was chosen in the menu. What the original has saved is left alone: it could only choose among small ones.
    const int isFullScreen = PortOption_Get(OPTION_FULL_SCREEN);
    int width = 640, height = 480;
    m_sizeIsOpen = !CmdLine_HasArg("/width") && !CmdLine_HasArg("/height");
    if (isFullScreen && m_sizeIsOpen) {
        if (ReadPictureSize(width, height))
            m_sizeIsOpen = 0;
    }
    if (CmdLine_HasArg("/width"))
        width = CmdLine_GetArgInt("/width");
    if (CmdLine_HasArg("/height"))
        height = CmdLine_GetArgInt("/height");

    g_screenSize = new sScreenSize();
    g_screenSize->ditherEnable = 1;
    g_screenSize->writeOnlyVBs = 1;
    g_screenSize->largeVertexStorage = 1;
    g_screenSize->hardwareTransformAndLighting = 1;
    g_screenSize->vSync = 1;
    SetScreenMode(g_screenSize, width, height, 32, isFullScreen);
    cApplication::GetApp()->RenderingOptions();

    FPUSaveState();
    FPUSetLowPrecisionMode();
    if (!OpenOutput())
        return 0;
    m_wholeViewport = CreateViewport(cRect(0, 0, g_screenSize->w, g_screenSize->h));
    SetCurrentViewport(m_wholeViewport);
    LoadTexture("", 0, -1, 0, 1);       // the number 0 stands for "white"
    m_shadowBuffer = CreateVertexBuffer(1, MAX_SHADOW_VERTICES, 0, 1);
    return 1;
}

void cBasicRenderer::Shutdown()
{
    m_shadowBuffer = 0;
    for (int i = 0; i < MAX_BUFFERS; i++) {
        m_vertexBuffers[i].Delete();
        m_primitiveBuffers[i].Delete();
    }
    for (int i = 0; i < MAX_VIEWPORTS; i++)
        DeleteViewport((unsigned int)i);
    FPURestoreState();
    delete g_screenSize;
    g_screenSize = 0;
}

int cBasicRenderer::OpenPictureWindow(ePlatformDrawing drawing)
{
    if (!OpenRendererWindow(m_sizeIsOpen ? 0 : g_screenSize->w, m_sizeIsOpen ? 0 : g_screenSize->h, g_screenSize->fullScreen, drawing))
        return 0;
    if (!g_screenSize->fullScreen || m_sizeIsOpen) {
        int width, height;
        PlatformWindowSize(width, height);
        if (g_screenSize->fullScreen && height * 5 > width * 4)     // a higher screen shows no more, but black bars
            height = width * 3 / 4;
        if (width > 0 && height > 0)
            SetScreenMode(g_screenSize, width, height, 32, g_screenSize->fullScreen);
    }
    return 1;
}

void cBasicRenderer::FitWindowToPicture() const
{
    if (g_screenSize->fullScreen)
        return;
    int windowWidth, windowHeight;
    PlatformWindowSize(windowWidth, windowHeight);
    if (g_screenSize->w != windowWidth || g_screenSize->h != windowHeight)
        PlatformSetWindowSize(g_screenSize->w, g_screenSize->h);
}

void cBasicRenderer::GetWindowScreen(int &width, int &height, int &roomWidth, int &roomHeight) const
{
    PlatformScreenSize(width, height, roomWidth, roomHeight);
    if (g_screenSize->fullScreen) {     // the window has all of its pixels
        PlatformWindowSize(width, height);
        roomWidth = width, roomHeight = height;
    }
}

int cBasicRenderer::PlacePicture(cRect &area) const
{
    const int width = g_screenSize->w, height = g_screenSize->h;
    int windowWidth, windowHeight;
    PlatformWindowSize(windowWidth, windowHeight);
    if (windowWidth <= 0 || windowHeight <= 0)
        return 0;
    area = cRect(0, 0, windowWidth, windowHeight);
    if (windowWidth * height > windowHeight * width)
        area.w = (windowHeight * width + height / 2) / height;
    else
        area.h = (windowWidth * height + width / 2) / width;
    area.x = (windowWidth - area.w) / 2;
    area.y = (windowHeight - area.h) / 2;
    PlatformSetPictureArea(area.x, area.y, area.w, area.h);
    return 1;
}

// The sizes for the menu: the ones of the original, common heights in the shape of a wide screen, the screen itself, and what is set now, so
// that the menu can show it. Those that have no room on the screen are left out. cSecondaryManager puts them in order and drops equal ones.
int cBasicRenderer::FindPictureSizes(sPictureSize (&sizes)[MAX_PICTURE_SIZES]) const
{
    static const sPictureSize common[] = { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 1024 }, { 1600, 1200 } };
    static const int heights[] = { 720, 900, 1080, 1440, 2160 };
    int width, height, roomWidth, roomHeight, count = 0;
    GetScreen(width, height, roomWidth, roomHeight);
    for (const sPictureSize &size : common)
        if (count == 0 || (size.width <= roomWidth && size.height <= roomHeight))      // the smallest one is always there
            sizes[count++] = size;
    if (width * 3 > height * 4) {
        for (int high : heights) {
            const int wide = (int)((float)high * (float)width / (float)height * 0.5f + 0.5f) * 2;
            if (wide <= roomWidth && high <= roomHeight)
                sizes[count++] = { wide, high };
        }
        if (width <= roomWidth && height <= roomHeight)
            sizes[count++] = { width, height };
    }
    sizes[count++] = { g_screenSize->w, g_screenSize->h };
    return count;
}

int cBasicRenderer::GetNumScreenResolutions()
{
    sPictureSize sizes[MAX_PICTURE_SIZES];
    return FindPictureSizes(sizes);
}

void cBasicRenderer::GetScreenResolution(int mode, int &width, int &height, int &depth, int &refresh)
{
    sPictureSize sizes[MAX_PICTURE_SIZES];
    if (mode < 0 || mode >= FindPictureSizes(sizes))
        mode = 0;
    width = sizes[mode].width;
    height = sizes[mode].height;
    depth = 32;
    refresh = 0;                        // that of the screen
}

int cBasicRenderer::SetScreenResolution(int width, int height, int depth, int /*refresh*/)
{
    SetScreenMode(g_screenSize, width, height, depth, g_screenSize->fullScreen);
    SetViewport(m_wholeViewport, cRect(0, 0, width, height));
    if (!ResizeOutput())
        return 0;
    if (g_screenSize->fullScreen) {
        int screenWidth, screenHeight, roomWidth, roomHeight;
        GetScreen(screenWidth, screenHeight, roomWidth, roomHeight);
        KeepPictureSize(width, height, screenWidth, screenHeight);
    }
    return 1;
}

cVertexBuffer *cBasicRenderer::CreateVertexBuffer(unsigned flags, int vertices, int uvCount, int dynamic)
{
    for (int i = 0; i < MAX_BUFFERS; i++) {
        if (!m_vertexBuffers[i].m_inUse) {
            m_vertexBuffers[i].Create(flags, vertices, uvCount, dynamic);
            return &m_vertexBuffers[i];
        }
    }
    return 0;
}

cPrimitiveBuffer *cBasicRenderer::CreatePrimitiveBuffer(ePrimitiveType type, int numIndices)
{
    for (int i = 0; i < MAX_BUFFERS; i++) {
        if (!m_primitiveBuffers[i].m_inUse) {
            m_primitiveBuffers[i].Create(type, numIndices);
            return &m_primitiveBuffers[i];
        }
    }
    return 0;
}

// ---- matrices

static void Multiply(sMatrix4 &out, const sMatrix4 &a, const sMatrix4 &b)
{
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            out.m[i][j] = a.m[i][0] * b.m[0][j];
            out.m[i][j] += a.m[i][1] * b.m[1][j];
            out.m[i][j] += a.m[i][2] * b.m[2][j];
            out.m[i][j] += a.m[i][3] * b.m[3][j];
        }
}

static void SetTransform(sMatrix4 &out, const Matrix &rotation, const Vector &position)
{
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++)
            out.m[i][j] = rotation.m[j * 3 + i];
        out.m[i][3] = 0.0f;
    }
    out.m[3][0] = position.x;
    out.m[3][1] = position.y;
    out.m[3][2] = position.z;
    out.m[3][3] = 1.0f;
}

void cBasicRenderer::SetProjectionMatrix(float scale, float fovX, float fovY, float nearClip, float farClip, int perspective)
{
    memset(&m_projection, 0, sizeof(m_projection));
    m_nearClip = nearClip;
    if (perspective) {
        float depth = farClip / (farClip - nearClip);
        m_projection.m[0][0] = (float)(1.0 / Tan(fovX * 0.5f));
        m_projection.m[1][1] = (float)(1.0 / Tan(fovY * 0.5f));
        m_projection.m[2][2] = depth;
        m_projection.m[2][3] = 1.0f;
        m_projection.m[3][2] = -(depth * nearClip);
    } else {
        m_projection.m[0][0] = g_screenSize->aspect * scale;
        m_projection.m[1][1] = scale;
        m_projection.m[2][2] = 0.0001f;
        m_projection.m[3][3] = 1.0f;
    }
    m_particleScale = m_projection.m[0][0] * (400.0f * ((float)g_screenSize->w / 640.0f));
    if (m_mirrored == 1)
        m_projection.m[0][0] *= -1.0f;
    m_matricesValid = 0;
}

void cBasicRenderer::SetWorldMatrix(const Matrix *rotation, const Vector *position)
{
    SetTransform(m_world, *rotation, *position);
    m_matricesValid = 0;
}

void cBasicRenderer::SetWorldMatrix(const Quaternion *rotation, const Vector *position)
{
    Matrix matrix;
    matrix = *rotation;
    SetWorldMatrix(&matrix, position);
}

void cBasicRenderer::SetNoWorldMatrix()
{
    m_world = sIdentity;
    m_matricesValid = 0;
}

void cBasicRenderer::SetViewMatrix(const Matrix *rotation, const Vector *position)
{
    Matrix inverse;
    inverse.Transpose(*rotation);
    Vector origin(-position->x, -position->y, -position->z);
    origin *= inverse;
    SetTransform(m_view, inverse, origin);
    // The sides of the cube textures are a quarter turn round and upside down.
    static const sMatrix4 turn = { { { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };
    sMatrix4 camera;
    SetTransform(camera, *rotation, Vector(0.0f, 0.0f, 0.0f));
    Multiply(m_surroundings, camera, turn);
    m_matricesValid = 0;
}

void cBasicRenderer::CalculateMatrices()
{
    if (!m_matricesValid) {
        Multiply(m_worldView, m_world, m_view);
        Multiply(m_worldViewProjection, m_worldView, m_projection);
        Multiply(m_worldToScreen, m_worldViewProjection, m_screen);
        m_matricesValid = 1;
    }
}

int cBasicRenderer::ProcessPoint(const Vector &in, Vector &out)
{
    CalculateMatrices();
    return TransformProjectAndScale(in, out) > 0.0f && out.x >= 0.0f && out.y >= 0.0f && out.x < (float)g_screenSize->w && out.y < (float)g_screenSize->h;
}

float cBasicRenderer::GetProjectedSize(float size, float depth)
{
    if (depth < m_nearClip)
        depth = m_nearClip;
    float scale = m_projection.m[0][0];
    if (m_mirrored == 1)
        scale = -scale;
    return size * (scale / depth);
}

void cBasicRenderer::TransformVector(const Vector &in, Vector &out)
{
    const float (&m)[4][4] = m_worldView.m;
    float x = in.x * m[0][0] + in.y * m[1][0] + in.z * m[2][0] + m[3][0];
    float y = in.x * m[0][1] + in.y * m[1][1] + in.z * m[2][1] + m[3][1];
    float z = in.x * m[0][2] + in.y * m[1][2] + in.z * m[2][2] + m[3][2];
    out = Vector(x, y, z);
}

// 1 / w in front of the eye, else w.
static float Project(const sMatrix4 &matrix, const Vector &in, Vector &out)
{
    const float (&m)[4][4] = matrix.m;
    float x = in.x * m[0][0] + in.y * m[1][0] + in.z * m[2][0] + m[3][0];
    float y = in.x * m[0][1] + in.y * m[1][1] + in.z * m[2][1] + m[3][1];
    float z = in.x * m[0][2] + in.y * m[1][2] + in.z * m[2][2] + m[3][2];
    float w = in.x * m[0][3] + in.y * m[1][3] + in.z * m[2][3] + m[3][3];
    out = Vector(x, y, z);
    if (w > 0.0f) {
        w = 1.0f / w;
        out.x *= w;
        out.y *= w;
        out.z *= w;
    }
    return w;
}

float cBasicRenderer::TransformAndProject(const Vector &in, Vector &out)
{
    return Project(m_worldViewProjection, in, out);
}

float cBasicRenderer::TransformProjectAndScale(const Vector &in, Vector &out)
{
    return Project(m_worldToScreen, in, out);
}

// ---- viewports

unsigned int cBasicRenderer::CreateViewport(cRect area)
{
    for (int i = 0; i < MAX_VIEWPORTS; i++) {
        if (!m_viewports[i].inUse) {
            m_viewports[i].inUse = 1;
            SetViewport((unsigned int)i, area);
            return (unsigned int)i;
        }
    }
    return (unsigned int)-1;
}

void cBasicRenderer::SetViewport(unsigned int viewport, cRect area)
{
    m_viewports[viewport].area = area;
}

void cBasicRenderer::SetCurrentViewport(unsigned int viewport)
{
    m_currentViewport = viewport;
    const cRect &area = m_viewports[viewport].area;
    float halfWidth = (float)area.w * 0.5f;
    float halfHeight = (float)area.h * 0.5f;
    m_screen = sIdentity;
    m_screen.m[0][0] = halfWidth;
    m_screen.m[1][1] = -halfHeight;
    m_screen.m[3][0] = (float)area.x + halfWidth;
    m_screen.m[3][1] = (float)area.y + halfHeight;
    m_matricesValid = 0;
}

void cBasicRenderer::DeleteViewport(unsigned int viewport)
{
    m_viewports[viewport].inUse = 0;
}

// ---- lights

int cBasicRenderer::CreateLight()
{
    for (int i = 0; i < MAX_LIGHTS; i++) {
        if (!m_lights[i].inUse) {
            m_lights[i].inUse = 1;
            m_lights[i].on = 1;
            return i;
        }
    }
    return 0;
}

// The game also sets and switches lights that have no number (-1), when they are created asleep.
void cBasicRenderer::DeleteLight(int light)
{
    if (light >= 0)
        m_lights[light].inUse = m_lights[light].on = 0;
}

void cBasicRenderer::SetLight(int light, const sLightSettings &settings)
{
    if (light >= 0)
        m_lights[light].settings = settings;
}

void cBasicRenderer::SwitchLight(int light, int on)
{
    if (light >= 0)
        m_lights[light].on = on;
}

// Chooses the lights that reach a place, at most four, the nearest ones; keeps them in `active` until the game resets its mask.
void cBasicRenderer::SetupLights(const Vector *position, float radius, int solidShadow, cActiveLights &active)
{
    if (active.mask != 0xffffffff) {
        m_shadowDirection = active.direction;
        return;
    }
    Vector direction(0.0f, 0.0f, 0.0f);
    float distances[MAX_LIGHTS];         // -1 = everywhere
    int numLights = 0;
    active.mask = 0;
    for (int i = 0; i < MAX_LIGHTS; i++) {
        const sLight &light = m_lights[i];
        if (!light.on)
            continue;
        if (light.settings.type == LIGHT_DIRECTIONAL) {
            direction += light.settings.direction;
            distances[i] = -1.0f;
        } else {
            Vector delta = *position;
            delta -= light.settings.position;
            float distance = delta.GetLengthSquared();
            float reach = light.settings.range + radius;
            if (distance >= reach * reach)
                continue;
            distances[i] = distance;
            if (distance > 0.001f) {
                float weight = 1.0f - distance / (reach * reach);
                if (light.settings.type == LIGHT_SPOT)
                    weight *= 0.25f;
                delta.Normalise();
                delta *= weight;
                direction += delta;
            }
        }
        active.mask |= 1u << i;
        numLights++;
    }
    if (solidShadow == 1) {
        if (direction.GetLengthSquared() < 1e-8f)
            direction = Vector(0.35f, -1.0f, 0.35f);
        direction.Normalise();
        m_shadowDirection = active.direction = direction;
    }
    for (; numLights > 4; numLights--) {
        int furthest = -1;
        for (int i = 0; i < MAX_LIGHTS; i++)
            if ((active.mask >> i & 1) && distances[i] >= 0.0f && (furthest == -1 || distances[i] > distances[furthest]))
                furthest = i;
        if (furthest == -1)
            break;
        active.mask &= ~(1u << furthest);
    }
}

// ---- particles

void cBasicRenderer::RenderParticleSetup(cParticle &particle)
{
    SetupParticleRendering(particle.m_tex.m_handle, particle.m_mode, particle.m_f38, particle.m_size);
    RenderParticle(particle);
}

int cBasicRenderer::GetParticleCorners(const cParticle &particle, sPoint (&corner)[4], float &depth) const
{
    const sParticlePlace place = gParticleManager.GetPlace(particle);
    const Vector &p = place.position;
    const float (&m)[4][4] = m_worldToScreen.m;
    depth = p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2] + m[3][2] + particle.m_depthBias;
    if (depth < m_nearClip)
        return 0;
    const float w = 1.0f / (p.x * m[0][3] + p.y * m[1][3] + p.z * m[2][3] + m[3][3]);
    const float x = (p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0] + m[3][0]) * w;
    const float y = (p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1] + m[3][1]) * w;
    depth *= w;

    const cRect &area = m_viewports[m_currentViewport].area;
    float width = place.width * (w * m_particleScale), height = place.height * (w * m_particleScale);
    if (width < 0.002f)
        return 0;
    const float limit = particle.m_size * ((float)area.w * 0.5f);
    if (width > limit) {
        height *= limit / width;
        width = limit;
    }
    // Before it is turned, as in the original: the corner of one that is turned can vanish a little early at the edge.
    if (x + width <= (float)area.x || y + height <= (float)area.y || x - width >= (float)(area.x + area.w) || y - height >= (float)(area.y + area.h))
        return 0;

    const int angle = particle.m_f40;       // of 256
    const float s = angle == 0 ? 0.0f : SineLut(angle), c = angle == 0 ? 1.0f : SineLut(angle + 0x40 > 0xff ? angle + 0x40 - 0x100 : angle + 0x40);
    for (int i = 0; i < 4; i++) {
        const float right = i & 1 ? width : -width, down = i & 2 ? height : -height;
        corner[i] = sPoint(x + right * c - down * s, y + right * s + down * c);
    }
    return 1;
}

// ---- terrain

int cBasicRenderer::ChooseTerrainDetail(cTerrain2 &terrain)
{
    SetWorldMatrix(terrain.m_physics->GetRotationMat(), terrain.m_physics->GetPosition());
    CalculateMatrices();
    int numInSight = 0;
    int bias = 0;
    int maxLevel = terrain.m_maxMipLevels - 1;
    cOcclusionDeterminer *occlusion = terrain.m_occlusion;
    float nearDepth = m_worldView.m[3][2] - terrain.m_mipNegHalfDiag;
    terrain.SetupDynamicMipDists();
    if (m_detailLevel <= 3) {
        maxLevel--;
        bias = 1;
    }
    for (int i = 0; i < terrain.m_numGrids; i++) {
        sGridInfo &grid = terrain.m_grids[i];
        float depth = grid.centre.x * m_worldView.m[0][2] + grid.centre.y * m_worldView.m[1][2] + grid.centre.z * m_worldView.m[2][2]
                      + nearDepth;
        if (signbit(depth) || (occlusion->GetTerrainGridVisibility(i >> occlusion->m_gridColShift, i & occlusion->m_gridColMask) & 7)) {
            grid.mipLevel = -1;
            continue;
        }
        Vector view;
        TransformVector(grid.centre, view);
        float distance = view.GetLengthSquared();
        int level = maxLevel;
        while (level > 0 && distance < terrain.m_mipDists[level - 1])
            level--;
        level += bias;
        grid.mipLevel = (signed char)(level < grid.GetKind() ? level : grid.GetKind());
        numInSight++;
    }
    return numInSight;
}

// One part in one detail: its points row by row, then the points of its four edges (left, top, right, bottom) as they are where the
// neighbour is less detailed. The least detailed has no such neighbours.
int cBasicRenderer::CountTerrainPoints(const cTerrain2 &terrain, int level) const
{
    const sMapGrid &map = terrain.m_grids[0].mip[level];
    return map.width * map.height + (map.src ? 2 * (map.width + map.height) : 0);
}

int cBasicRenderer::CountTerrainPoints(const cTerrain2 &terrain) const
{
    int count = 0;
    for (int level = 0; level < terrain.m_maxMipLevels; level++)
        count += CountTerrainPoints(terrain, level);
    return count * terrain.m_numGrids;
}

void cBasicRenderer::MakeTerrainPoints(const cTerrain2 &terrain, sTerrainPoint *point) const
{
    const sTerrainTextureArea &area = terrain.m_textureArea;
    const float scaleU = 1.0f / (float)(terrain.m_gridSpanX - 1) * (area.x1 - area.x0);
    const float scaleV = 1.0f / (float)(terrain.m_gridSpanZ - 1) * (area.y1 - area.y0);
    const float toNormal = 1.0f / 127.0f;
    for (int level = 0; level < terrain.m_maxMipLevels; level++) {
        for (int i = 0; i < terrain.m_numGrids; i++) {
            const sGridInfo &grid = terrain.m_grids[i];
            const sMapGrid &map = grid.mip[level];
            const int width = map.width, height = map.height;
            const float originX = (float)(grid.originX - (terrain.m_dimX >> 1)), originZ = (float)(grid.originZ - (terrain.m_dimZ >> 1));
            const auto Add = [&](int column, int row, unsigned short pointHeight) {
                const sHMapPoint &from = map.points[row * width + column];
                const float x = (float)(column << level), z = (float)(row << level);
                // The scale of z for x as well, as the original does.
                point->position = Vector((x + originX) * terrain.m_scale.z, (float)(short)pointHeight * terrain.m_scale.y,
                                         (z + originZ) * terrain.m_scale.z);
                point->normal = Vector((float)from.normal[0] * toNormal, (float)from.normal[1] * toNormal, (float)from.normal[2] * toNormal);
                point->weights[0] = (unsigned char)(from.weight0 << 4);
                point->weights[1] = (unsigned char)(from.weight1 << 4);
                point->weights[2] = (unsigned char)(from.weight2 << 4);
                point->weights[3] = (unsigned char)(from.weight3 << 4);
                point->uv.u = x * scaleU;
                point->uv.v = z * scaleV;
                point++;
            };
            // The height of the i-th point of an edge. The outer edges of the terrain have none but that of the point.
            const auto OnEdge = [&map](int edge, int along, bool coarse, unsigned short other) {
                const int offset = (coarse ? map.srcOff1 : map.srcOff0)[edge];
                return map.src && offset != -1 ? map.src[offset + along] : other;
            };
            for (int row = 0; row < height; row++) {
                for (int column = 0; column < width; column++) {
                    // Not that of the point: SetMipEdges may have changed it already.
                    unsigned short pointHeight = map.points[row * width + column].height;
                    if (column == 0)
                        pointHeight = OnEdge(0, row, false, pointHeight);
                    if (row == 0)
                        pointHeight = OnEdge(1, column, false, pointHeight);
                    if (column == width - 1)
                        pointHeight = OnEdge(2, row, false, pointHeight);
                    if (row == height - 1)
                        pointHeight = OnEdge(3, column, false, pointHeight);
                    Add(column, row, pointHeight);
                }
            }
            if (map.src == 0)
                continue;
            for (int edge = 0; edge < 4; edge++) {
                for (int along = 0; along < (edge % 2 ? width : height); along++) {
                    const int column = edge == 0 ? 0 : edge == 2 ? width - 1 : along, row = edge == 1 ? 0 : edge == 3 ? height - 1 : along;
                    Add(column, row, OnEdge(edge, along, true, map.points[row * width + column].height));
                }
            }
        }
    }
}

// The order of the corners is that of the original: it decides along which diagonal a square is bent. Where a neighbour is less detailed
// (SetGridMipEdges), the points of that edge are taken that fit it. A corner of the part is the same in both.
void cBasicRenderer::AddTerrainGrid(const cTerrain2 &terrain, const sGridInfo &grid, sTerrainStrip &strip)
{
    const sMapGrid &map = grid.mip[grid.mipLevel];
    const int width = map.width, height = map.height;
    int origin = (int)(&grid - terrain.m_grids) * CountTerrainPoints(terrain, grid.mipLevel);
    for (int level = 0; level < grid.mipLevel; level++)
        origin += CountTerrainPoints(terrain, level) * terrain.m_numGrids;
    const int left = origin + width * height, top = left + height, right = top + width, bottom = right + height;

    // The marks of the least detailed are never set, they can be anything.
    const auto IsCoarse = [&map](int edge) { return map.src != 0 && map.edge[edge] != 0; };
    const bool coarse[4] = { IsCoarse(0), IsCoarse(1), IsCoarse(2), IsCoarse(3) };
    unsigned int *const first = &m_terrainPicture.indices[m_terrainPicture.numIndices], *index = first;
    const auto Again = [&index]() {
        const unsigned int last = index[-1];
        *index++ = last;
    };
    const auto Add = [&](int column, int row) {
        int point = origin + row * width + column;
        if (column == 0 && coarse[0])
            point = left + row;
        else if (column == width - 1 && coarse[2])
            point = right + row;
        else if (row == 0 && coarse[1])
            point = top + column;
        else if (row == height - 1 && coarse[3])
            point = bottom + column;
        *index++ = (unsigned int)point;
    };
    const bool joined = strip.numIndices != 0;
    if (joined) {
        Again();
        Add(0, 0);
    }
    unsigned int *const join = index;
    if (grid.GetKind() == 7) {                          // without holes: there and back
        for (int row = 0; row < height - 1; row++) {
            for (int i = 0; i < width; i++) {
                const int column = row % 2 == 0 ? i : width - 1 - i;
                Add(column, row);
                Add(column, row + 1);
            }
            Again();
        }
    } else {
        const unsigned int *const begin = joined ? join - 1 : join;
        const sHMapPoint *corner = map.points + width + 1;          // the far right one of a square says whether it is a hole
        int hole = corner->topFlag;
        for (int row = 0; row < height - 1; row++, corner++) {
            for (int column = 0; column < width - 1; column++, corner++) {
                if (hole != corner->topFlag) {
                    hole = corner->topFlag;
                    if (hole) {
                        Add(column, row);
                        Add(column, row + 1);
                    } else if (index > begin) {
                        Again();
                        Add(column, row);
                        Add(column, row);
                        Add(column, row);
                    }
                }
                if (!hole) {
                    Add(column, row);
                    Add(column, row + 1);
                }
            }
            if (!hole) {
                Add(width - 1, row);
                Add(width - 1, row + 1);
            }
            hole = 1;
        }
        if (index > join) {
            Again();
            Again();
        } else {
            index = first;
        }
    }
    strip.numIndices += (int)(index - first);
    m_terrainPicture.numIndices += (int)(index - first);
}

// Hands over what ChooseTerrainDetail and SetGridMipEdges have left of it, in one or more parts.
template <class Draw> void cBasicRenderer::CollectTerrain(const cTerrain2 &terrain, Draw draw)
{
    // m_gridList has the parts with the same textures next to each other.
    sTerrainPicture &picture = m_terrainPicture;
    sTerrainStrip *strip = 0;
    int count = 0;
    picture.numIndices = picture.numStrips = 0;
    for (int i = 0; i < terrain.m_numGrids; i++) {
        const sGridInfo &grid = *terrain.m_gridList[i];
        if (!grid.HasSameLayers())
            strip = 0;
        if (grid.mipLevel < 0)
            continue;
        if (count == sTerrainPicture::MAX_GRIDS) {
            draw(picture);
            picture.numIndices = picture.numStrips = count = 0;
            strip = 0;
        }
        if (strip == 0) {
            strip = &picture.strips[picture.numStrips++];
            strip->first = picture.numIndices;
            strip->numIndices = 0;
            strip->numLayers = grid.numLayers;
            for (int layer = 0; layer < grid.numLayers; layer++)
                strip->textures[layer] = terrain.m_textures[grid.terrainLayers[layer]];
        }
        count++;
        AddTerrainGrid(terrain, grid, *strip);
    }
    if (picture.numIndices > 0)
        draw(picture);
}

void cBasicRenderer::DrawTerrain(cTerrain2 &terrain)
{
    if (ChooseTerrainDetail(terrain) == 0)
        return;
    SetGridMipEdges(&terrain);
    CollectTerrain(terrain, [this](const sTerrainPicture &picture) { DrawTerrainPicture(picture); });
}

// How far the ground of a part is from where it really is at most, up or down, if it is drawn with that level.
static float GetTerrainError(const cTerrain2 &terrain, const sGridInfo &grid, int level)
{
    const sMapGrid &fine = grid.mip[0], &rough = grid.mip[level];
    const int step = 1 << level;
    float most = 0.0f;
    for (int row = 0; row < fine.height; row++)
        for (int column = 0; column < fine.width; column++) {
            const int x = std::min(column / step, rough.width - 2), z = std::min(row / step, rough.height - 2);
            const float right = (float)(column - x * step) / (float)step, down = (float)(row - z * step) / (float)step;
            const sHMapPoint *const above = rough.points + z * rough.width + x, *const below = above + rough.width;
            const float height = ((float)above[0].height * (1.0f - right) + (float)above[1].height * right) * (1.0f - down) +
                                 ((float)below[0].height * (1.0f - right) + (float)below[1].height * right) * down;
            most = std::max(most, fabsf(height - (float)fine.points[row * fine.width + column].height));
        }
    return most * terrain.m_scale.y;
}

// The edges of two parts only fit if their levels are at most one apart (sMapGrid::CreateMipEdgeData).
static void BringLevelsTogether(cTerrain2 &terrain)
{
    const int columns = terrain.m_gridCols;
    for (bool changed = true; changed;) {
        changed = false;
        const auto Limit = [&changed](sGridInfo &one, sGridInfo &other) {
            sGridInfo &rough = one.mipLevel > other.mipLevel ? one : other;
            const int most = std::min(one.mipLevel, other.mipLevel) + 1;
            if (rough.mipLevel > most) {
                rough.mipLevel = (signed char)most;
                changed = true;
            }
        };
        for (int i = 0; i < terrain.m_numGrids; i++) {
            if (i % columns != 0)
                Limit(terrain.m_grids[i - 1], terrain.m_grids[i]);
            if (i >= columns)
                Limit(terrain.m_grids[i - columns], terrain.m_grids[i]);
        }
    }
}

void cBasicRenderer::MakeWholeTerrain(cTerrain2 &terrain, float error, cSystemVector<sTerrainStrip> &strips, cSystemVector<unsigned int> &indices)
{
    cSystemVector<signed char> levels((size_t)terrain.m_numGrids);
    for (int i = 0; i < terrain.m_numGrids; i++) {
        sGridInfo &grid = terrain.m_grids[i];
        levels[(size_t)i] = grid.mipLevel;
        int level = error > 0.0f ? std::min(terrain.m_maxMipLevels - 1, (int)grid.GetKind()) : 0;
        while (level > 0 && GetTerrainError(terrain, grid, level) > error)
            level--;
        grid.mipLevel = (signed char)level;
    }
    BringLevelsTogether(terrain);
    SetGridMipEdges(&terrain);
    strips.clear();
    indices.clear();
    CollectTerrain(terrain, [&strips, &indices](const sTerrainPicture &picture) {
        for (int i = 0; i < picture.numStrips; i++) {
            strips.push_back(picture.strips[i]);
            strips.back().first += (int)indices.size();
        }
        indices.insert(indices.end(), picture.indices, picture.indices + picture.numIndices);
    });
    for (int i = 0; i < terrain.m_numGrids; i++)
        terrain.m_grids[i].mipLevel = levels[(size_t)i];
}

// ---- textures

int cBasicRenderer::CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels, int &hasAlpha, int /*noSystemCopy*/)
{
    if (width < 4 || height < 4)
        return 0;
    m_redirection[texture] = texture;
    cTexture &record = *GetTexture(texture);
    record.m_width = (short)width;
    record.m_height = (short)height;
    record.SetMipLevels(mipLevels);
    hasAlpha = type == BITMAP_TYPE_1;
    return 1;
}

int cBasicRenderer::UploadTexture(int texture, cTGABitmap &bitmap, eMapType /*type*/, const char * /*name*/)
{
    int hasAlpha;
    return CreateTexture(BITMAP_TYPE_0, texture, bitmap.m_width, bitmap.m_height, (unsigned char)bitmap.colorMapType, hasAlpha, 0);
}

int cBasicRenderer::UploadCubeTexture(int texture, cTGABitmap &bitmap, const char *name, int face)
{
    return face != 0 || UploadTexture(texture, bitmap, MAP_TYPE_9, name);
}

void cBasicRenderer::SetTextureCoordModifier(cTextureBlend *blend, eTextureModifier modifier)
{
    int coordinates = 0;
    if (blend->m_mapType == 1 || blend->m_mapType == 9)
        coordinates = blend->m_mapType == 9 && AreCubeTexturesAvailable() && modifier == TEXTURE_MODIFIER_1 ? 0x10 : 0x30;
    blend->m_state.m_b6 = (unsigned char)((blend->m_state.m_b6 & 0xf) | coordinates);
}

void cBasicRenderer::CreateRenderSetup(cRenderGroup &group)
{
    for (int i = 0; i < group.m_textureBlends.m_count; i++)
        SetTextureCoordModifier(&group.m_textureBlends.m_blends[i], TEXTURE_MODIFIER_NONE);
}

void cBasicRenderer::SetMapTypeTransform(eMapType type, Matrix &rotation, Vector &position)
{
    SetTransform(m_textureTransforms[type], rotation, position);
    m_texturesMoved = 1;
}

// What cRenderSetupCache makes of the kinds of texture on a graphics card of today. Kinds that do not go together are left out, the least
// important first; bumps (3) always are, the original knows no way to draw them.
int cBasicRenderer::GetTexturePasses(unsigned int mapTypes, sTexturePass (&passes)[2]) const
{
    static const struct { unsigned int mapTypes; int count; sTexturePass passes[2]; } setups[] = {
        { 0x000, 1, { { -1, -1, COMBINE_PLAIN, TEXTURE_BLEND_MATERIAL }, {} } },
        { 0x001, 1, { { 0, -1, COMBINE_PLAIN, TEXTURE_BLEND_MATERIAL }, {} } },
        { 0x002, 1, { { -1, 1, COMBINE_SECOND, TEXTURE_BLEND_MATERIAL }, {} } },
        { 0x200, 1, { { -1, 9, COMBINE_SECOND, TEXTURE_BLEND_MATERIAL }, {} } },
        { 0x003, 2, { { 0, -1, COMBINE_PLAIN, TEXTURE_BLEND_MATERIAL }, { -1, 1, COMBINE_SECOND, TEXTURE_BLEND_ADD } } },
        { 0x201, 2, { { 0, -1, COMBINE_PLAIN, TEXTURE_BLEND_MATERIAL }, { -1, 9, COMBINE_SECOND, TEXTURE_BLEND_ADD } } },
        { 0x011, 2, { { 0, -1, COMBINE_PLAIN, TEXTURE_BLEND_MATERIAL }, { 4, -1, COMBINE_PLAIN, TEXTURE_BLEND_ADD } } },
        { 0x021, 2, { { 0, -1, COMBINE_ONLY_PLAIN, TEXTURE_BLEND_MATERIAL }, { 5, -1, COMBINE_PLAIN, TEXTURE_BLEND_MULTIPLY } } },
        { 0x101, 2, { { 0, -1, COMBINE_PLAIN_ALPHA, TEXTURE_BLEND_MATERIAL }, { 8, -1, COMBINE_ONLY_PLAIN, TEXTURE_BLEND_DARKEN } } },
        { 0x205, 1, { { 0, 9, COMBINE_GLOSS, TEXTURE_BLEND_MATERIAL }, {} } },
        { 0x241, 1, { { 0, 9, COMBINE_REFLECTION, TEXTURE_BLEND_MATERIAL }, {} } }
    };
    static const int removal[10] = { 1, 6, 8, 9, 5, 2, 7, 3, 1, 4 };      // of the kinds that are there, the one with the highest number goes
    if (m_detailLevel < 2)
        mapTypes &= ~0x202u;
    for (;;) {
        for (const auto &setup : setups) {
            if (setup.mapTypes == mapTypes) {
                passes[0] = setup.passes[0];
                passes[1] = setup.passes[1];
                return setup.count;
            }
        }
        int removed = 0;
        for (int i = 0; i < 10; i++)
            if ((mapTypes >> i & 1) && removal[i] >= (mapTypes >> removed & 1 ? removal[removed] : 0))
                removed = i;
        mapTypes &= 0x3ff & ~(1u << removed);
    }
}

void cBasicRenderer::GetTextureTransform(int mapType, int isCube, sMatrix4 &matrix) const
{
    static const sMatrix4 round = { { { 0.25f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.25f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f },
                                      { 0.5f, 0.5f, 0.0f, 1.0f } } };
    static const sMatrix4 movedRound = { { { 0.5f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.5f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f },
                                           { 0.5f, 0.5f, 0.0f, 1.0f } } };
    if (m_texturesMoved)
        Multiply(matrix, isCube ? m_surroundings : movedRound, m_textureTransforms[mapType]);
    else
        matrix = isCube ? m_surroundings : round;
}
