// ShaderRenderer.cpp -- what the renderers with shaders have in common (ShaderRenderer.h). Port only.
#include "ShaderRenderer.h"
#include "ActiveLights.h"
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "DebugHandling.h"
#include "FloatToInt.h"
#include "Models.h"
#include "Overlay.h"
#include "Object.h"
#include "Particles.h"
#include "RenderGroup.h"
#include "RenderObject.h"
#include "RenderQuad.h"
#include "Screenshot.h"
#include "Terrain2.h"
#include "TextureImage.h"
#include "TGAReader.h"
#include "Textures.h"    // cMaterial
#include "Times.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <map>
#include <set>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <utility>

static const float COARSE_ERROR = 2.0f;         // a square of the ground is as wide

const unsigned int cShaderRenderer::s_layerUnits[4] = { 0, 1, 3, 4 };

cShaderRenderer::cShaderRenderer()
    : m_state(), m_leastAlpha(0.0f), m_model(), m_shaderLights(), m_numShining(0), m_lightsNumber(0), m_wholeRevision(0), m_pixelShift(0.0f), m_background(0, 0, 0, 255),
      m_particles(), m_numParticleVertices(0), m_stencilOps(), m_overdrawMap(0), m_transparencyOverride(-1), m_pipeline(RENDER_PIPELINE_0),
      m_terrainRevision(0), m_shining(0), m_lightsValid(0), m_chosen(), m_viaScene(0), m_showBefore(0), m_lastNumber(0), m_wholeScene(0), m_showBehind(0), m_addingUnseen(0), m_scenesWritten(0), m_units(), m_writtenLights(-1), m_scenePictures(0), m_layerItems(),
      m_earlyScenes(0), m_sceneModels(0), m_foundModels(0), m_bentModels(0), m_lighting(1), m_colourOverrideOn(0), m_colourOverride(0.0f, 0.0f, 0.0f, 0.0f),
      m_photoWanted(0)
{
    for (int i = 0; i < MAX_TEXTURES; i++) {
        m_textures[i].m_owner = this;
        m_textures[i].m_number = i;
    }
}

void cShaderRenderer::Shutdown()
{
    m_terrainRevision = 0;
    m_lightsValid = 0;
    if (m_viaScene && !NeedsWholeScene())        // else it is not a test
        printf("Scene: %u pictures with %u things of the sky, %u of the world, %u shadows, %u particles, %u polygons, %u overlays, %u unseen; %u times drawn early; "
               "%u of %u models were there before, %u of those were bent\n",
               m_scenePictures, m_layerItems[SCENE_SKY], m_layerItems[SCENE_WORLD], m_layerItems[SCENE_SHADOWS], m_layerItems[SCENE_PARTICLES],
               m_layerItems[SCENE_POLYGONS], m_layerItems[SCENE_OVERLAYS], m_layerItems[SCENE_UNSEEN], m_earlyScenes, m_foundModels, m_sceneModels, m_bentModels);
    DropScenes();
    m_viaScene = 0;
    m_scenePictures = m_earlyScenes = m_sceneModels = m_foundModels = m_bentModels = 0;
    memset(m_layerItems, 0, sizeof(m_layerItems));
    cNoRenderer::Shutdown();
}

// 2 = a level is loaded.
int cShaderRenderer::SetLoadingState(int state)
{
    if (state == 2) {
        CopyDefaultSkyBox();
        if (terrainShadowList->count > 0)
            UpdateTerrainPoints(**ObjectAt<cTerrain2 *>(terrainShadowList->GetElement(0)));
    }
    return 1;
}

// `what`: 1 colour, 2 depth, 4 stencil; 8 = black instead of the background's colour, the original draws a rectangle for it.
int cShaderRenderer::EraseBackSurface(unsigned int what)
{
    if ((what & 7) && !(what & 8))
        SetCurrentViewport(0);              // the whole picture, made by Initialise; as the original
    const unsigned int parts = (what & 7) | (what & 8 ? 1 : 0);
    const float part = what & 8 ? 0.0f : 1.0f / 255.0f;
    const float colour[4] = { (float)m_background.r * part, (float)m_background.g * part, (float)m_background.b * part, 1.0f };
    if (parts && m_viaScene) {
        AddItem(SCENE_CLEAR, m_scene.m_clears.size(), 1);
        m_scene.m_clears.push_back({ parts, { colour[0], colour[1], colour[2], colour[3] } });
    } else if (parts) {
        ClearPicture(parts, colour);
    }
    if (what & 2)
        SetZBuffer(1);
    return 1;
}

void cShaderRenderer::SavePicture(const char *name)
{
    const int width = g_screenSize->w, height = g_screenSize->h;
    const size_t size = (size_t)width * (size_t)height * 4;
    unsigned char *const pixels = (unsigned char *)malloc(size);
    if (pixels == 0)
        return;
    FinishScene();
    int pitch = 0;
    const unsigned char *const top = ReadPicture(pixels, pitch);
    for (size_t i = 0; top && i < size; i += 4) {       // to blue, green, red
        const unsigned char red = pixels[i];
        pixels[i] = pixels[i + 2];
        pixels[i + 2] = red;
    }
    if (top && name)
        SaveBitmap(name, top, pitch, width, height);
    else if (top)
        SavePhoto(top, pitch, width, height);
    free(pixels);
}

void cShaderRenderer::SaveWantedPhoto()
{
    if (!m_photoWanted || !IsPhotoReady())
        return;
    m_photoWanted = 0;
    SavePicture(0);
}

// ---- states

void cShaderRenderer::ResetStates()
{
    // A pixel of DirectX 8 has its middle in its corner. The bit less than a half keeps the edges on the same side of the pixels' middles.
    m_pixelShift = CmdLine_HasArg("/halfpixel") ? 0.5f - 1.0f / 256.0f : 0.0f;
    m_showBefore = CmdLine_HasArg("/scenebefore");
    m_showBehind = CmdLine_HasArg("/scenebehind");
    m_hasBumps = WantsBumps();
    m_wholeScene = NeedsWholeScene() || m_showBehind || CmdLine_HasArg("/scenewhole") || CmdLine_HasArg("/scene");
    m_viaScene = CanDrawScene() && (m_showBefore || m_wholeScene || CmdLine_HasArg("/viascene"));
    if (m_viaScene)
        s_watching = this;
    for (sSceneTexture &unit : m_units)
        unit = { -1, 0, 0 };
    m_state.colourWrite = 1;
    SetCulling(1);
    SetZBufferBias(0);
    m_lighting = 1;
    SetStencilBuffer(0);
    SetStencilTestOp(STENCIL_TEST_ALWAYS);
    SetStencilWrites(0);
    m_pipeline = RENDER_PIPELINE_0;
    SetZBuffer(1);
    SetTransparency(0);
}

void cShaderRenderer::SetZBuffer(int enable)
{
    m_state.depthTest = m_state.depthWrite = enable == 1;
    if (enable == 1)
        m_state.depthAlways = 0;
}

void cShaderRenderer::SetZBufferWriteOnly()
{
    m_state.depthWrite = m_state.depthAlways = 1;
}

// In a mirrored picture the front faces turn the other way.
void cShaderRenderer::SetCulling(int enable)
{
    m_state.cullFront = m_mirrored != 0;
    m_state.cull = enable != 0;
}

// Draws nearer to the camera than it is, for things that lie on others.
void cShaderRenderer::SetZBufferBias(unsigned int bias)
{
    m_state.depthBias = bias > 16 ? 16 : (int)bias;
}

void cShaderRenderer::SetBlend(eBlendFactor source, eBlendFactor there)
{
    m_state.blendSource = source;
    m_state.blendThere = there;
}

// 0 = solid, but pixels that are more than half transparent are left out. The other modes as in cPS2Renderer::SetTransparency.
void cShaderRenderer::SetTransparency(int mode)
{
    if (m_transparencyOverride != -1)
        mode = m_transparencyOverride;
    m_leastAlpha = mode == 0 ? 127.5f / 255.0f : 0.0f;
    m_state.depthWrite = mode == 0;
    m_state.blend = mode != 0;
    switch (mode) {
    case 1:
    case 7:
        SetBlend(BLEND_SOURCE_ALPHA, BLEND_NOT_SOURCE_ALPHA);
        break;
    case 2:
        SetBlend(BLEND_ONE, BLEND_NOT_SOURCE_COLOUR);
        break;
    case 3:
        SetBlend(BLEND_SOURCE_ALPHA, BLEND_ONE);
        break;
    case 4:
        SetBlend(BLEND_ONE, BLEND_ONE);
        break;
    case 5:
        SetBlend(BLEND_ZERO, BLEND_NOT_SOURCE_ALPHA);
        break;
    case 6:
        SetBlend(BLEND_ZERO, BLEND_NOT_SOURCE_COLOUR);
        break;
    }
}

// So far only the parts for overlays, polygons and particles.
void cShaderRenderer::SetRenderPipeline(eRenderPipeline pipeline)
{
    if (pipeline == RENDER_PIPELINE_END_CURRENT) {
        if (m_pipeline > RENDER_PIPELINE_BEGIN_OVERLAYS || m_pipeline % 2 == 0)
            return;
        pipeline = (eRenderPipeline)(m_pipeline + 1);
    }
    switch (pipeline) {
    case RENDER_PIPELINE_3:                 // the shadows' volumes, then RenderShadow
        BindTexture(0, -1, 0);
        m_state.colourWrite = 0;
        m_state.depthWrite = 0;
        SetCulling(0);
        m_leastAlpha = 0.0f;
        if (!m_overdrawMap) {
            SetStencilBuffer(1);
            SetStencilTestOp(STENCIL_TEST_ALWAYS);
            // Counts how many volumes begin in front of what is there and do not end in front of it.
            for (int back = 0; back < 2; back++) {
                m_state.stencilOps[back][0] = m_state.stencilOps[back][1] = STENCIL_WRITE_KEEP;
                m_state.stencilOps[back][2] = back == (m_mirrored != 0) ? STENCIL_WRITE_INCR : STENCIL_WRITE_DECR;
            }
        }
        break;
    case RENDER_PIPELINE_4:
        m_state.colourWrite = 1;
        SetCulling(1);
        if (!m_overdrawMap) {
            SetStencilBuffer(0);
            SetStencilTestOp(STENCIL_TEST_ALWAYS);
            SetStencilWrites(0);
        }
        break;
    case RENDER_PIPELINE_11:                // shows the overdraw map: only where the count is 0, then 1 (12) and so on
        m_overdrawMap = 1;
        m_state.stencilValue = 0;
        SetStencilBuffer(1);
        SetStencilTestOp(STENCIL_TEST_EQUAL);
        SetStencilWrites(0);
        m_state.cullFront = 0;
        break;
    case RENDER_PIPELINE_12:
        m_state.stencilValue++;
        CopyStencilOps();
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
        m_state.cullFront = 0;           // an overlay is not mirrored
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

// The texture that is shown for `texture`: an animated one has others in its place. 0 = none, so a white one.
const cCardTexture *cShaderRenderer::GetShownTexture(int texture, int sides) const
{
    if (texture < 0)
        return 0;
    const cCardTexture &shown = m_textures[m_redirection[texture]];
    return shown.m_sides == sides && shown.m_made ? &shown : 0;
}

// `addressing` is cTextureBlend's m_b7: the texture repeats to the right (1) and down (2), or mirrored (4, 8); otherwise its edge goes on.
void cShaderRenderer::BindTexture(unsigned int unit, int texture, int addressing)
{
    const int sides = unit == 2 ? 6 : 1;        // the shaders have cubes only there
    const cCardTexture *const shown = GetShownTexture(texture, sides);
    const int number = shown ? shown->m_number : -1;
    const int right = (addressing & 5) == 1 ? 1 : (addressing & 5) == 4 ? 2 : 0;
    const int down = (addressing & 10) == 2 ? 1 : (addressing & 10) == 8 ? 2 : 0;
    if (m_viaScene)
        m_units[unit] = { number, right, down };
    else
        UseTexture(unit, shown, right, down);
}

void cShaderRenderer::UseSeenTexture(unsigned int unit, const sSceneTexture &texture)
{
    UseTexture(unit, texture.number < 0 ? 0 : &m_textures[texture.number], texture.right, texture.down);
}

sMatrix4 cShaderRenderer::ShiftPixels(const sMatrix4 &toClipSpace) const
{
    const cRect &area = m_viewports[m_currentViewport].area;
    const float shiftX = m_pixelShift * 2.0f / (float)area.w, shiftY = m_pixelShift * -2.0f / (float)area.h;
    sMatrix4 matrix = toClipSpace;
    for (float (&row)[4] : matrix.m) {
        row[0] += row[3] * shiftX;
        row[1] += row[3] * shiftY;
    }
    return matrix;
}

void cShaderRenderer::MakeBlock(sModelBlock &block, const sModelDraw &draw, const float *heights) const
{
    block = {};
    block.toCamera = m_model.toCamera;
    if (draw.secondFrom)
        block.secondTransform = draw.secondTransform;
    for (int i = 0; heights && i < 4; i++)
        block.secondTransform.m[0][i] = heights[i];
    if (draw.isMapped)
        block.secondTransform.m[1][0] = 1.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            block.turnNormal[i][j] = m_model.turnNormal[i][j];
    block.material = m_model.material;
    block.materialAlpha = m_model.materialAlpha;
    block.numLights = m_model.numLights;
}

// From the pixels of the game's picture to clip space.
sMatrix4 cShaderRenderer::FromPixels() const
{
    const cRect &area = m_viewports[m_currentViewport].area;
    const float width = (float)area.w, height = (float)area.h;
    return { { { 2.0f / width, 0.0f, 0.0f, 0.0f }, { 0.0f, -2.0f / height, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f },
               { -1.0f - (float)area.x * 2.0f / width, 1.0f + (float)area.y * 2.0f / height, 0.0f, 1.0f } } };
}

void cShaderRenderer::PutWholePicture(int texture)
{
    SetCurrentViewport(0);
    m_state = sDrawState();
    m_state.colourWrite = 1;
    m_leastAlpha = 0.0f;
    m_units[0] = { texture, 0, 0 };
    const cRect &area = m_viewports[0].area;
    const float left = (float)area.x, top = (float)area.y, right = left + (float)area.w, bottom = top + (float)area.h;
    const cBGRA white(255, 255, 255, 255);
    const sFlatVertex vertices[4] = { { left, top, 0.0f, 1.0f, white, cTextureUV(0.0f, 0.0f) }, { right, top, 0.0f, 1.0f, white, cTextureUV(1.0f, 0.0f) },
                                      { left, bottom, 0.0f, 1.0f, white, cTextureUV(0.0f, 1.0f) }, { right, bottom, 0.0f, 1.0f, white, cTextureUV(1.0f, 1.0f) } };
    PutFlat(vertices, 4, 1);
}

// ---- particles

void cShaderRenderer::SetupParticleRendering(int texture, eTransparencyType mode, float, float)
{
    DrawParticles();
    SetTransparency(mode);
    BindTexture(0, texture, 0);
}

void cShaderRenderer::RenderParticle(cParticle &particle)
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

void cShaderRenderer::DrawParticles()
{
    if (m_numParticleVertices > 0)
        PutFlat(m_particles, m_numParticleVertices, 1);
    m_numParticleVertices = 0;
}

// ---- shadows

void cShaderRenderer::SetStencilBuffer(int enable)
{
    m_state.stencil = enable == 1;
}

// The same for both sides of the triangles, until RENDER_PIPELINE_3 or this again.
void cShaderRenderer::CopyStencilOps()
{
    for (int (&ops)[3] : m_state.stencilOps)
        memcpy(ops, m_stencilOps, sizeof(ops));
}

void cShaderRenderer::SetStencilWrites(int)
{
    for (int &op : m_stencilOps)
        op = STENCIL_WRITE_KEEP;
    CopyStencilOps();
}

void cShaderRenderer::SetStencilTestOp(eStencilTestOp op)
{
    m_state.stencilTest = op;
    CopyStencilOps();
}

// `when`: 0 the stencil test fails, 1 the depth test fails, 2 both pass.
void cShaderRenderer::SetStencilWriteOp(int when, int op, int value)
{
    m_stencilOps[when] = op;
    if (op == STENCIL_WRITE_REPLACE)
        m_state.stencilValue = value;
    CopyStencilOps();
}

// Darkens what lies in at least one of the volumes.
void cShaderRenderer::RenderShadow()
{
    const cRect &area = m_viewports[m_currentViewport].area;
    const float left = (float)area.x, top = (float)area.y, right = left + (float)area.w, bottom = top + (float)area.h;
    const cBGRA colour(255, 255, 255, 48);
    const cTextureUV uv(0.0f, 0.0f);
    const sFlatVertex vertices[4] = { { left, top, 0.0f, 1.0f, colour, uv }, { right, top, 0.0f, 1.0f, colour, uv },
                                      { left, bottom, 0.0f, 1.0f, colour, uv }, { right, bottom, 0.0f, 1.0f, colour, uv } };
    m_state.colourWrite = 1;
    SetZBuffer(0);
    if (!m_overdrawMap) {
        m_state.stencilValue = 1;
        SetStencilWrites(0);
        SetStencilTestOp(STENCIL_TEST_LESSEQUAL);
    }
    m_state.blend = 1;
    SetBlend(BLEND_ZERO, BLEND_NOT_SOURCE_ALPHA);
    PutFlat(vertices, 4, 1);
    SetZBuffer(1);
}

// ---- overlays and polygons

void cShaderRenderer::RenderOverlay(sOverlayProps &props, cTextureBlends &blends)
{
    const cRect &area = m_viewports[m_currentViewport].area;
    sPoint corner[4];
    cTextureUV uv[4];
    if (GetOverlayCorners(props, sPoint((float)area.x, (float)area.y), sPoint((float)area.w, (float)area.h), corner, uv) == 0)
        return;
    SetTransparency(props.i44 == 7 && props.colour.a == 255 ? 0 : props.i44);
    m_state.depthWrite = 0;
    BindTexture(0, blends.m_blends[0].m_state.m_texture, blends.m_blends[0].m_state.m_b7);
    sFlatVertex vertices[4];
    for (int i = 0; i < 4; i++)
        vertices[i] = { corner[i].x, corner[i].y, 1.0f, 1.0f, props.colour, uv[i] };
    PutFlat(vertices, 4, 1);
}

// A triangle or a rectangle in the world. The game has no polygons of the other kinds: with two textures (1, 3, 5, 7) or in screen space
// (4 to 7).
void cShaderRenderer::RenderPolygon(cPolygon &polygon)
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
    PutFlat(vertices, count, 0);
}

// ---- models

void cShaderRenderer::SetProjectionMatrix(float scale, float fovX, float fovY, float nearClip, float farClip, int perspective)
{
    cNoRenderer::SetProjectionMatrix(scale, fovX, fovY, nearClip, farClip, perspective);
    SetCulling(1);          // the picture may be mirrored now
}

void cShaderRenderer::SetViewMatrix(const Matrix *rotation, const Vector *position)
{
    cNoRenderer::SetViewMatrix(rotation, position);
    m_lightsValid = 0;
}

// A light also shines right after it was switched on, until the next SetupLights chooses.
void cShaderRenderer::SwitchShining(int light, int on)
{
    if (light < 0)
        return;
    if (on)
        m_shining |= 1u << light;
    else
        m_shining &= ~(1u << light);
    m_lightsValid = 0;
}

int cShaderRenderer::CreateLight()
{
    const int light = cNoRenderer::CreateLight();
    SwitchShining(light, 1);
    return light;
}

void cShaderRenderer::DeleteLight(int light)
{
    cNoRenderer::DeleteLight(light);
    SwitchShining(light, 0);
}

void cShaderRenderer::SetLight(int light, const sLightSettings &settings)
{
    cNoRenderer::SetLight(light, settings);
    m_lightsValid = 0;
}

void cShaderRenderer::SwitchLight(int light, int on)
{
    cNoRenderer::SwitchLight(light, on);
    SwitchShining(light, on);
}

void cShaderRenderer::SetupLights(const Vector *position, float radius, int solidShadow, cActiveLights &active)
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
void cShaderRenderer::MakeLights()
{
    if (m_lightsValid)
        return;
    m_chosen.count = 0;
    for (int i = 0; i < MAX_LIGHTS && m_chosen.count < sSceneLights::MAX; i++)
        if (m_shining >> i & 1)
            m_chosen.lights[m_chosen.count++] = m_lights[i].settings;
    m_writtenLights = -1;
    PlaceLights();
}

sShaderLight GetShaderLight(const sLightSettings &from, const sMatrix4 &view)
{
    const float (&v)[4][4] = view.m;
    sShaderLight light;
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
    return light;
}

void cShaderRenderer::PlaceLights()
{
    m_numShining = m_chosen.count;
    for (int i = 0; i < m_numShining; i++)
        m_shaderLights[i] = GetShaderLight(m_chosen.lights[i], m_view);
    m_lightsNumber++;
    m_lightsValid = 1;
}

void cShaderRenderer::SetMaterialColourOverride(cRGBA colour)
{
    const float part = 1.0f / 255.0f;
    m_colourOverrideOn = 1;
    m_colourOverride = sColour((float)colour.r * part, (float)colour.g * part, (float)colour.b * part, (float)colour.a * part);
}

void cShaderRenderer::FinaliseRenderGroup(cRenderGroup &group)
{
    if (group.fc->GetFlags() & 4)
        group.m_flags.m_flag9 = 1;
    CreateRenderSetup(group);
}

// As in the DirectX renderer: only a cube texture can show where the normals point.
void cShaderRenderer::SetTextureCoordModifier(cTextureBlend *blend, eTextureModifier modifier)
{
    const int texture = blend->m_state.m_texture;
    if (texture < 0 || m_textures[texture].m_sides != 6)
        modifier = TEXTURE_MODIFIER_NONE;
    cNoRenderer::SetTextureCoordModifier(blend, modifier);
}

// `vertexGlow`: the colours of the vertices are light of their own. `vertexDiffuse`: they are the colour of the material.
void cShaderRenderer::ApplyMaterial(cMaterial &material, int vertexGlow, int vertexDiffuse)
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

// The edges of the triangles; not every graphics card has another way to draw them. Lines have no front, so the triangles that are seen from behind are
// left out here.
void cShaderRenderer::DrawModelLines(cRenderGroup &group)
{
    const cPrimitiveBuffer &primitives = *group.GetPrimitiveBuffer();
    const ePrimitiveType type = primitives.GetType();
    const unsigned short *indices = primitives.GetIndices();
    const int triangles = group.GetNumPrimitives(), both = group.GetFlags().m_flag5;
    cVertexBuffer &vertices = *group.GetVertexBuffer();
    sModelDraw draw;
    draw.shader = m_leastAlpha > 0.0f ? MODEL_HOLES : 0;
    draw.coordinates = draw.secondFrom = draw.secondIsCube = draw.isMapped = 0;
    draw.bump = 0.0f;
    draw.combine = COMBINE_PLAIN;
    if (type > 2) {
        PutModel(group, draw, 0, 0);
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
    PutModel(group, draw, lines, count);
    free(lines);
}

void cShaderRenderer::MakeMatrices()
{
    CalculateMatrices();
    const float (&m)[4][4] = m_worldView.m;
    m_model.transform = ToCard(m_worldViewProjection);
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
int cShaderRenderer::HasHoles(cRenderGroup &group, const sTexturePass &pass) const
{
    if (m_leastAlpha <= 0.0f || pass.blend != TEXTURE_BLEND_MATERIAL || pass.combine == COMBINE_REFLECTION)
        return 0;
    const cTextureBlend *const plain = pass.plain >= 0 ? group.m_textureBlends.GetBlend(pass.plain) : 0;
    const cCardTexture *const texture = GetShownTexture(plain ? plain->m_state.m_texture : -1, 1);
    if (pass.combine == COMBINE_SECOND || (texture && !texture->m_solid))
        return 1;
    if (pass.combine != COMBINE_PLAIN)
        return 0;
    const int hasColours = (group.GetVertexBuffer()->GetFlags() & 0x14) != 0;
    if (m_model.numLights < 0 || m_model.material.ambient.w != 0.0f)
        return hasColours;          // the vertices say how transparent it is
    return m_model.material.diffuse.w < 0.51f;
}

int cShaderRenderer::WantsBumps() const { return !NeedsWholeScene() && !CmdLine_HasArg("/nobumps"); }

float cShaderRenderer::GetBump(int texture)
{
    if (!m_hasBumps || texture < 0)
        return 0.0f;
    if (m_bumps.empty())
        m_bumps.resize(MAX_TEXTURES, -1.0f);
    if (m_bumpRules.IsEmpty())
        m_bumpRules.AddOwn();
    float &bump = m_bumps[(size_t)texture];
    if (bump < 0.0f)
        bump = m_bumpRules.Find(m_textures[texture].m_name).bump;
    return bump;
}

int cShaderRenderer::GetBumps(const sTerrainStrip &strip, float (&heights)[4])
{
    int any = 0;
    for (int layer = 0; layer < 4; layer++) {
        heights[layer] = layer < strip.numLayers ? GetBump(strip.textures[layer]) : 0.0f;
        any |= heights[layer] > 0.0f;
    }
    return any;
}

// Sets up the textures and draws the model once.
void cShaderRenderer::DrawPass(cRenderGroup &group, const sTexturePass &pass)
{
    const cTextureBlend *const plain = pass.plain >= 0 ? group.m_textureBlends.GetBlend(pass.plain) : 0;
    const cTextureBlend *const second = pass.second >= 0 ? group.m_textureBlends.GetBlend(pass.second) : 0;
    sModelDraw draw;
    draw.shader = (second || pass.combine >= COMBINE_SECOND ? MODEL_SECOND : 0) | (HasHoles(group, pass) ? MODEL_HOLES : 0);
    draw.coordinates = plain ? plain->m_state.m_b6 & 0xf : 0;
    draw.combine = pass.combine;
    draw.secondFrom = draw.secondIsCube = draw.isMapped = 0;
    draw.bump = 0.0f;
    BindTexture(0, plain ? plain->m_state.m_texture : -1, plain ? plain->m_state.m_b7 : 0);
    if (second) {
        const int texture = second->m_state.m_texture;
        draw.secondIsCube = texture >= 0 && m_textures[texture].m_sides == 6;
        draw.secondFrom = second->m_state.m_b6 >> 4 == 1 ? 1 : 2;
        GetTextureTransform(pass.second, draw.secondIsCube, draw.secondTransform);
        BindTexture(draw.secondIsCube ? 2 : 1, texture, second->m_state.m_b7);
    }
    if (m_hasBumps && plain && !second && pass.combine == COMBINE_PLAIN && pass.blend == TEXTURE_BLEND_MATERIAL && m_model.numLights >= 0) {
        const cCardTexture *const shown = GetShownTexture(plain->m_state.m_texture, 1);
        draw.bump = shown ? GetBump(shown->m_number) : 0.0f;
        if (draw.bump > 0.0f)
            draw.shader |= MODEL_BUMPS;
        for (int i = 0; draw.bump > 0.0f && i < group.m_textureBlends.m_count; i++) {
            const cTextureBlend &blend = group.m_textureBlends.m_blends[i];
            if (blend.m_mapType == MAP_TYPE_3 && GetShownTexture(blend.m_state.m_texture, 1)) {
                draw.isMapped = 1;
                BindTexture(1, blend.m_state.m_texture, blend.m_state.m_b7);
            }
        }
    }
    if (pass.blend != TEXTURE_BLEND_MATERIAL) {
        m_state.blend = 1;
        if (pass.blend == TEXTURE_BLEND_ADD)
            SetBlend(BLEND_ONE, BLEND_ONE);
        else
            SetBlend(BLEND_ZERO, pass.blend == TEXTURE_BLEND_DARKEN ? BLEND_NOT_SOURCE_COLOUR : BLEND_SOURCE_COLOUR);
    }
    PutModel(group, draw, 0, 0);
}

// The states change in the order of the DirectX renderer: a solid material writes the depth even if the group's flag 4 is set.
void cShaderRenderer::ProcessAndRenderGeometry(cRenderGroup &group)
{
    const sRenderGroupFlags flags = group.GetFlags();
    cMaterial &material = *GetMaterial((short)group.f4);
    if (flags.m_flag5)
        SetCulling(0);
    if (flags.m_noZTest)
        m_state.depthAlways = 1;
    if (flags.m_flag4)
        m_state.depthWrite = 0;
    if (flags.m_flag0)
        SetZBufferBias(2);

    sTexturePass passes[2];
    const int count = GetTexturePasses(group.GetMapTypes(), passes);
    const int hasColours = (group.GetVertexBuffer()->GetFlags() & 0x14) != 0;
    ForgetTextureTransforms();
    if (!m_addingUnseen)
        material.Animate(0);                // tracks and rotors go on with each time they are drawn
    ApplyMaterial(material, flags.m_flag9, passes[0].combine == COMBINE_REFLECTION && hasColours);
    MakeLights();
    m_model.numLights = m_lighting && !flags.m_flag6 ? m_numShining : -1;
    MakeMatrices();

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
        if (!m_addingUnseen)
            material.Animate(0);
        ApplyMaterial(material, 0, 0);
        BindTexture(0, -1, 0);
        DrawModelLines(group);
        RemoveMaterialColourOverride();
        RemoveTransparencyOverride();
    }

    if (flags.m_flag5)
        SetCulling(1);
    if (flags.m_noZTest)
        m_state.depthAlways = 0;
    if (flags.m_flag4)
        m_state.depthWrite = 1;
    if (flags.m_flag0)
        SetZBufferBias(0);
}

// ---- terrain

void cShaderRenderer::RenderTerrain(cTerrain2 *terrain)
{
    cActiveLights lights;
    UpdateTerrainPoints(*terrain);          // first, as it may draw what is written down
    SetWorldMatrix(terrain->m_physics->GetRotationMat(), terrain->m_physics->GetPosition());
    SetupLights(gCurrentCamera->GetPosition(), 1000.0f, 0, lights);
    SetTransparency(4);
    SetZBuffer(1);
    m_state.blend = 0;          // all layers are added up at once

    // White; the weights of the layers darken it.
    const cRGBA &light = terrain->m_shade.f04;
    const float part = 1.0f / 255.0f;
    m_model.material = { { (float)light.r * part, (float)light.g * part, (float)light.b * part, 0.0f },
                         { 1.0f, 1.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };
    MakeLights();
    MakeMatrices();
    m_model.numLights = m_numShining;
    DrawTerrain(*terrain);
    SetTransparency(0);
}

void cShaderRenderer::UpdateTerrainPoints(const cTerrain2 &terrain)
{
    if (m_terrainRevision == cTerrain2::s_revision)
        return;
    FinishScene();              // it may have the old one
    cTimed timed("Sending the terrain");
    const int count = CountTerrainPoints(terrain);
    sTerrainPoint *const points = (sTerrainPoint *)malloc((size_t)count * sizeof(sTerrainPoint));
    if (points == 0)
        Fatal("Not enough memory for the terrain.");
    MakeTerrainPoints(terrain, points);
    SendTerrainPoints(points, count);
    free(points);
    m_terrainRevision = cTerrain2::s_revision;
}

// ---- the scene

// Each of these takes the values as they are at this moment, just as the graphics card would.

eSceneLayer cShaderRenderer::GetLayer() const
{
    if (m_addingUnseen)
        return SCENE_UNSEEN;
    switch (m_pipeline) {
    case RENDER_PIPELINE_3:
        return SCENE_SHADOWS;
    case RENDER_PIPELINE_BEGIN_PARTICLES:
        return SCENE_PARTICLES;
    case RENDER_PIPELINE_BEGIN_POLYGONS:
        return SCENE_POLYGONS;
    case RENDER_PIPELINE_BEGIN_OVERLAYS:
        return SCENE_OVERLAYS;
    default:
        break;
    }
    const cObject *const owner = currentObject ? currentObject->m_owner : 0;
    return owner && owner->m_objType >> 8 == 2 ? SCENE_SKY : SCENE_WORLD;
}

void cShaderRenderer::AddItem(eSceneKind kind, size_t number, int inPixels)
{
    sSceneItem item;
    item.kind = kind;
    item.layer = GetLayer();
    if (kind == SCENE_TERRAIN && item.layer == SCENE_SKY)       // it is no object, so the one before it still counts as the current one, and that is the sky
        item.layer = SCENE_WORLD;
    item.number = (int)number;
    item.camera = m_scene.AddCamera({ m_view, m_projection, m_viewports[m_currentViewport].area, m_currentViewport, gCurrentCamera, -1 });
    item.world = inPixels ? -1 : m_scene.AddWorld(m_world);
    item.state = m_state;
    item.leastAlpha = m_leastAlpha;
    for (int unit = 0; unit < 3; unit++)
        item.textures[unit] = m_units[unit];
    m_scene.m_items.push_back(item);
    m_layerItems[item.layer]++;
}

int cShaderRenderer::AddShining()
{
    if (m_model.numLights < 0)
        return -1;
    if (m_writtenLights < 0)
        m_writtenLights = m_scene.AddLights(m_chosen);
    return m_writtenLights;
}

// A strip of triangles, in pixels or in the world.
void cShaderRenderer::PutFlat(const sFlatVertex *vertices, int count, int inPixels)
{
    if (m_viaScene) {
        AddItem(SCENE_FLAT, m_scene.m_flats.size(), inPixels);
        m_scene.m_flats.push_back({ m_scene.m_flatVertices.size(), count });
        m_scene.m_flatVertices.insert(m_scene.m_flatVertices.end(), vertices, vertices + count);
        return;
    }
    if (!inPixels)
        CalculateMatrices();
    DrawFlat(vertices, count, inPixels ? FromPixels() : m_worldViewProjection);
}

void cShaderRenderer::RenderShadowVolume(int numVertices)
{
    cVertexBuffer &buffer = *GetShadowBuffer();
    if (numVertices < 4)
        return;
    if (m_viaScene) {
        const char *const from = buffer.GetVertexOffset(0);
        AddItem(SCENE_VOLUME, m_scene.m_flats.size(), 0);
        m_scene.m_flats.push_back({ m_scene.m_bytes.size(), numVertices });
        m_scene.m_bytes.insert(m_scene.m_bytes.end(), from, from + (size_t)numVertices * (size_t)buffer.GetVertexSize());
        return;
    }
    CalculateMatrices();
    DrawVolume(buffer.GetVertexOffset(0), numVertices, m_worldViewProjection);
}

// lines: pairs of vertices to draw in place of the group's own indices, or 0.
void cShaderRenderer::PutModel(cRenderGroup &group, const sModelDraw &draw, const unsigned short *lines, int numLineIndices)
{
    cMemoryVertexBuffer &vertices = *static_cast<cMemoryVertexBuffer *>(group.GetVertexBuffer());
    cMemoryPrimitiveBuffer &indices = *static_cast<cMemoryPrimitiveBuffer *>(group.GetPrimitiveBuffer());
    const int count = lines ? numLineIndices : group.GetNumIndices(indices.GetType());
    if (!m_viaScene) {
        DrawModel({ &vertices, &indices, vertices.GetVertexOffset(0), indices.GetIndices(), vertices.m_revision, indices.m_revision, !vertices.m_modifiable, lines,
                    count }, draw);
        return;
    }
    if (count <= 0)
        return;
    AddItem(SCENE_MODEL, m_scene.m_models.size(), 0);
    sSceneModel model;
    model.object = currentObject ? currentObject->m_number : 0;
    model.item = (int)m_scene.m_items.size() - 1;
    model.source = (short)group.f4;
    model.number = 0;
    model.worldBefore = model.pointsBefore = model.bumps = -1;
    for (int i = 0; i < group.m_textureBlends.m_count; i++)
        if (group.m_textureBlends.m_blends[i].m_mapType == MAP_TYPE_3)
            if (const cCardTexture *const shown = GetShownTexture(group.m_textureBlends.m_blends[i].m_state.m_texture, 1))
                model.bumps = shown->m_number;
    model.points = m_scene.AddVertices(vertices, (size_t)(&vertices - m_vertexBuffers));
    model.order = m_scene.AddIndices(indices, (size_t)(&indices - m_primitiveBuffers));
    model.lines = lines ? (int)m_scene.m_lines.size() : -1;
    if (lines)
        m_scene.m_lines.insert(m_scene.m_lines.end(), lines, lines + count);
    model.count = count;
    model.draw = draw;
    model.material = m_model.material;
    model.materialAlpha = m_model.materialAlpha;
    model.lights = AddShining();
    m_scene.m_models.push_back(model);
}

void cShaderRenderer::DrawTerrainPicture(const sTerrainPicture &picture)
{
    sTerrainStrip strips[sTerrainPicture::MAX_GRIDS];
    for (int i = 0; i < picture.numStrips; i++) {
        strips[i] = picture.strips[i];
        for (int layer = 0; layer < strips[i].numLayers; layer++) {
            const cCardTexture *const shown = GetShownTexture(strips[i].textures[layer], 1);
            strips[i].textures[layer] = shown ? shown->m_number : -1;
        }
    }
    if (!m_viaScene) {
        DrawTerrainStrips(picture.indices, picture.numIndices, strips, picture.numStrips);
        return;
    }
    AddItem(SCENE_TERRAIN, m_scene.m_terrains.size(), 0);
    sSceneTerrain terrain;
    m_scene.AddTerrain(picture.indices, picture.numIndices, strips, picture.numStrips, terrain);
    terrain.material = m_model.material;
    terrain.materialAlpha = m_model.materialAlpha;
    terrain.lights = AddShining();
    m_scene.m_terrains.push_back(terrain);
}

// The lights for the camera that is set.
void cShaderRenderer::ShineFromScene(int lights)
{
    if (lights < 0) {
        m_model.numLights = -1;
        return;
    }
    if (lights != m_writtenLights) {
        m_chosen = m_scene.m_lights[(size_t)lights];
        m_writtenLights = lights;
        PlaceLights();
    }
    m_model.numLights = m_numShining;
}

void cShaderRenderer::BeforeOpen(cMemoryVertexBuffer &vertices)
{
    const size_t number = (size_t)(&vertices - m_vertexBuffers);
    (m_scene.HasVertices(number) ? m_scene : m_sceneBefore).CopyVertices(number);
}

void cShaderRenderer::BeforeOpen(cMemoryPrimitiveBuffer &indices)
{
    const size_t number = (size_t)(&indices - m_primitiveBuffers);
    (m_scene.HasIndices(number) ? m_scene : m_sceneBefore).CopyIndices(number);
}

void cShaderRenderer::FinishEarly()
{
    if (!m_scene.IsEmpty()) {
        m_earlyScenes++;
        FinishScene();
    }
}

void cShaderRenderer::BeforeDelete(cMemoryVertexBuffer &vertices)
{
    const size_t number = (size_t)(&vertices - m_vertexBuffers);
    if (m_scene.HasVertices(number))
        FinishEarly();
    m_sceneBefore.ForgetVertices(number);
}

void cShaderRenderer::BeforeDelete(cMemoryPrimitiveBuffer &indices)
{
    const size_t number = (size_t)(&indices - m_primitiveBuffers);
    if (m_scene.HasIndices(number))
        FinishEarly();
    m_sceneBefore.ForgetIndices(number);
}

void cShaderRenderer::DrawSceneModel(const sSceneModel &model)
{
    const int bent = m_showBefore && model.pointsBefore >= 0;
    const cScene &from = bent ? m_sceneBefore : m_scene;
    const sSceneVertices &vertices = from.m_vertices[bent ? (size_t)model.pointsBefore : model.points];
    const sSceneIndices &indices = m_scene.m_indices[model.order];
    if (m_showBefore && model.worldBefore >= 0) {
        m_world = m_sceneBefore.m_worlds[(size_t)model.worldBefore];
        m_matricesValid = 0;
    }
    m_model.material = model.material;
    m_model.materialAlpha = model.materialAlpha;
    ShineFromScene(model.lights);
    MakeMatrices();
    DrawModel({ vertices.buffer, indices.buffer, vertices.isCopy ? &from.m_bytes[vertices.first] : vertices.buffer->GetVertexOffset(0),
                indices.isCopy ? &m_scene.m_order[indices.first] : indices.buffer->GetIndices(), vertices.revision, indices.revision,
                !vertices.buffer->m_modifiable, model.lines < 0 ? 0 : &m_scene.m_lines[(size_t)model.lines], model.count }, model.draw);
}

void cShaderRenderer::DrawSceneTerrain(const sSceneTerrain &terrain)
{
    m_model.material = terrain.material;
    m_model.materialAlpha = terrain.materialAlpha;
    ShineFromScene(terrain.lights);
    MakeMatrices();
    if (m_showBehind) {
        cSystemVector<sTerrainStrip> strips = m_wholeStrips;
        for (sTerrainStrip &strip : strips)
            for (int layer = 0; layer < strip.numLayers; layer++) {
                const cCardTexture *const shown = GetShownTexture(strip.textures[layer], 1);
                strip.textures[layer] = shown ? shown->m_number : -1;
            }
        DrawTerrainStrips(m_wholeIndices.data(), (int)m_wholeIndices.size(), strips.data(), (int)strips.size());
        return;
    }
    DrawTerrainStrips(&m_scene.m_terrainIndices[terrain.firstIndex], terrain.numIndices, &m_scene.m_strips[terrain.firstStrip], terrain.numStrips);
}

// Its camera is set already.
void cShaderRenderer::DrawItem(const sSceneItem &item)
{
    m_state = item.state;
    m_leastAlpha = item.leastAlpha;
    if (item.world >= 0) {
        m_world = m_scene.m_worlds[(size_t)item.world];
        m_matricesValid = 0;
        CalculateMatrices();
    }
    for (unsigned int unit = 0; unit < 3; unit++)
        UseSeenTexture(unit, item.textures[unit]);
    const size_t number = (size_t)item.number;
    switch (item.kind) {
    case SCENE_CLEAR:
        ClearPicture(m_scene.m_clears[number].what, m_scene.m_clears[number].colour);
        break;
    case SCENE_MODEL:
        DrawSceneModel(m_scene.m_models[number]);
        break;
    case SCENE_TERRAIN:
        DrawSceneTerrain(m_scene.m_terrains[number]);
        break;
    case SCENE_FLAT:
        DrawFlat(&m_scene.m_flatVertices[m_scene.m_flats[number].first], m_scene.m_flats[number].count, item.world < 0 ? FromPixels() : m_worldViewProjection);
        break;
    case SCENE_VOLUME:
        DrawVolume(&m_scene.m_bytes[m_scene.m_flats[number].first], m_scene.m_flats[number].count, m_worldViewProjection);
        break;
    }
}

void cShaderRenderer::DropScenes()
{
    m_scene.Clear();
    m_sceneBefore.Clear();
    m_unseen.clear();
    m_wholeRevision = 0;
    m_writtenLights = -1;
}

const sSceneCamera &cShaderRenderer::GetSceneCamera(int number) const
{
    const sSceneCamera &camera = m_scene.m_cameras[(size_t)number];
    return m_showBefore && camera.before >= 0 ? m_sceneBefore.m_cameras[(size_t)camera.before] : camera;
}

// What the game has set stays as it is, it may go on with this picture.
// ---- what is not in sight

void cShaderRenderer::RenderUnseen(cRenderObject &object)
{
    if (m_wholeScene && m_viaScene && object.m_model)
        m_unseen.push_back({ &object, m_scene.AddCamera({ m_view, m_projection, m_viewports[m_currentViewport].area, m_currentViewport, gCurrentCamera, -1 }) });
}

// cModel::RenderDirectly without what belongs to being seen: cObject::PreRenderFunc also tells the game that the object was, so somebody with a
// skeleton stands here as last seen.
void cShaderRenderer::AddUnseen(cRenderObject &object)
{
    const cModel &model = *object.m_model;
    if (model.m_detailCount <= 0)
        return;
    currentObject = &object;
    SetWorldMatrix(&object.m_orientation, &object.m_position);
    cActiveLights lights;
    if (object.m_bbox)
        SetupLights(object.GetCentreOffset(), object.m_bbox->m_unk70, model.m_solidShadow, lights);
    else
        SetupLights(&object.m_position, model.GetRadius(), model.m_solidShadow, lights);
    const cDetailLevel &detail = model.m_detailLevels[0];
    for (int i = 0; i < detail.groupCount; i++)
        ProcessAndRenderGeometry(detail.groups[i]);
}

void cShaderRenderer::CompleteScene()
{
    if (!m_wholeScene || m_scene.IsEmpty())
        return;
    if (terrainShadowList->count > 0 && m_wholeRevision != cTerrain2::s_revision) {
        cTerrain2 &terrain = **ObjectAt<cTerrain2 *>(terrainShadowList->GetElement(0));
        MakeWholeTerrain(terrain, 0.0f, m_wholeStrips, m_wholeIndices);
        MakeWholeTerrain(terrain, COARSE_ERROR, m_coarseStrips, m_coarseIndices);
        m_wholeRevision = cTerrain2::s_revision;
    }
    for (int i = 0; i < MAX_LIGHTS; i++)
        if (m_lights[i].inUse && m_lights[i].on)
            m_scene.AddLight(i, m_lights[i].settings);
    AddOwnLamps(m_scene);
    const auto ground = std::find_if(m_scene.m_items.begin(), m_scene.m_items.end(), [](const sSceneItem &item) { return item.kind == SCENE_TERRAIN; });
    if (CmdLine_HasArg("/testlamp") && ground != m_scene.m_items.end()) {       // above the camera and to its side
        const float (&m)[4][4] = m_scene.m_cameras[(size_t)ground->camera].view.m;
        const Vector eye(-m[3][0] * m[0][0] - m[3][1] * m[0][1] - m[3][2] * m[0][2], -m[3][0] * m[1][0] - m[3][1] * m[1][1] - m[3][2] * m[1][2],
                         -m[3][0] * m[2][0] - m[3][1] * m[2][1] - m[3][2] * m[2][2]);
        sLightSettings lamp = {};
        lamp.type = LIGHT_POINT;
        lamp.position = Vector(eye.x + 9.0f, eye.y + 14.0f, eye.z);
        lamp.ambient = lamp.specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        lamp.diffuse = sColour(24.0f, 20.0f, 12.0f, 1.0f);
        lamp.range = 60.0f;
        lamp.attenuation = 1.0f;
        m_scene.AddLight(MAX_LIGHTS, lamp);
    }
    m_scene.m_ambient = m_ambientLight;
    if (CmdLine_HasArg("/answer") && m_testScene.Show(CmdLine_GetArgInt("/answer"), *this, m_scene))
        m_unseen.clear();
    if (m_unseen.empty())
        return;
    m_seen.clear();
    for (const sSceneModel &model : m_scene.m_models)
        if (model.object)
            m_seen.push_back(model.object);
    std::sort(m_seen.begin(), m_seen.end());
    // Each once, for the first camera that did not see it.
    std::sort(m_unseen.begin(), m_unseen.end(), [](const sUnseen &a, const sUnseen &b) {
        return a.object->m_number != b.object->m_number ? a.object->m_number < b.object->m_number : a.camera < b.camera;
    });

    const sDrawState state = m_state;
    const float leastAlpha = m_leastAlpha;
    const sModelValues values = m_model;
    const sMatrix4 world = m_world, view = m_view, projection = m_projection;
    const unsigned shining = m_shining;         // some things are drawn with the lights of the one before
    const Vector shadowDirection = *GetGlobalLightDirection();
    cRenderObject *const current = currentObject;
    sSceneTexture units[3];
    std::copy(m_units, m_units + 3, units);
    m_addingUnseen = 1;
    unsigned last = 0;
    for (const sUnseen &unseen : m_unseen) {
        const unsigned number = unseen.object->m_number;
        if (number == last || std::binary_search(m_seen.begin(), m_seen.end(), number))
            continue;
        last = number;
        m_view = m_scene.m_cameras[(size_t)unseen.camera].view;
        m_projection = m_scene.m_cameras[(size_t)unseen.camera].projection;
        m_matricesValid = m_lightsValid = 0;
        AddUnseen(*unseen.object);
    }
    m_addingUnseen = 0;
    m_unseen.clear();
    std::copy(units, units + 3, m_units);
    currentObject = current;
    m_shining = shining;
    *GetGlobalLightDirection() = shadowDirection;
    m_state = state;
    m_leastAlpha = leastAlpha;
    m_model = values;
    m_world = world;
    m_view = view;
    m_projection = projection;
    m_matricesValid = m_lightsValid = 0;
}

// Each way in which something is drawn, once: name of the material, textures, how they go together, and its colours.
void cShaderRenderer::WriteMaterials(FILE *file)
{
    std::set<std::string> lines;
    for (const sSceneModel &model : m_sceneBefore.m_models) {
        const sSceneItem &item = m_sceneBefore.m_items[(size_t)model.item];
        const sModelMaterial &m = model.material;
        const char *names[2] = { "-", "-" };
        for (int i = 0; i < 2; i++) {
            const int texture = item.textures[i ? (model.draw.secondIsCube ? 2 : 1) : 0].number;
            if (texture >= 0 && (i == 0 || (model.draw.shader & MODEL_SECOND)))
                names[i] = m_textures[texture].m_name;
        }
        char line[600];
        snprintf(line, sizeof(line), "  material %.8s: %s %s, combine %d, blend %d %d %d, lights %s, glow %.2f %.2f %.2f %.0f, ambient %.2f %.2f %.2f %.0f, "
                 "diffuse %.2f %.2f %.2f %.2f, specular %.2f %.2f %.2f %.1f\n", GetMaterial(model.source)->name, names[0], names[1], model.draw.combine,
                 item.state.blend, item.state.blendSource, item.state.blendThere, model.lights < 0 ? "no" : "yes", (double)m.glow.x, (double)m.glow.y,
                 (double)m.glow.z, (double)m.glow.w, (double)m.ambient.x, (double)m.ambient.y, (double)m.ambient.z, (double)m.ambient.w, (double)m.diffuse.x,
                 (double)m.diffuse.y, (double)m.diffuse.z, (double)m.diffuse.w, (double)m.specular.x, (double)m.specular.y, (double)m.specular.z,
                 (double)m.specular.w);
        lines.insert(line);
    }
    for (const std::string &line : lines)
        fputs(line.c_str(), file);
}

// Models whose vertices have light in their colours: where they are, that light (darkest, mean and brightest of red, green and blue in 255), and how
// many lights shine on them as well.
void cShaderRenderer::WritePaintedLight(FILE *file)
{
    for (const sSceneModel &model : m_sceneBefore.m_models) {
        const sSceneItem &item = m_sceneBefore.m_items[(size_t)model.item];
        const sSceneVertices &vertices = m_sceneBefore.m_vertices[model.points];
        if (model.material.glow.w == 0.0f || vertices.buffer == 0 || !(vertices.buffer->GetFlags() & 0x14))
            continue;
        cMemoryVertexBuffer &buffer = *vertices.buffer;
        const unsigned char *const first = vertices.isCopy ? (const unsigned char *)&m_sceneBefore.m_bytes[vertices.first]
                                                           : (const unsigned char *)buffer.GetVertexOffset(0);
        const int count = buffer.GetNumVertices();
        int least = 255, most = 0, sum = 0;
        for (int i = 0; i < count; i++) {
            const unsigned char *const colour = first + (size_t)i * (size_t)buffer.GetVertexSize() + (size_t)buffer.GetColourOffset();
            for (int part = 0; part < 3; part++) {
                least = colour[part] < least ? colour[part] : least;
                most = colour[part] > most ? colour[part] : most;
                sum += colour[part];
            }
        }
        const sMatrix4 &world = m_sceneBefore.m_worlds[(size_t)item.world];
        const int texture = item.textures[0].number;
        fprintf(file, "  painted %s: at %.0f %.0f %.0f, %d vertices, light %d %d %d, %d lights%s\n", texture < 0 ? "-" : m_textures[texture].m_name,
                (double)world.m[3][0], (double)world.m[3][1], (double)world.m[3][2], count, least, count ? sum / (3 * count) : 0, most,
                model.lights < 0 ? 0 : m_sceneBefore.m_lights[(size_t)model.lights].count, item.layer == SCENE_UNSEEN ? ", unseen" : "");
    }
}

void cShaderRenderer::WriteScene(const char *picture)
{
    char name[256];
    if (!CmdLine_GetArgValue("/scene", name, (int)sizeof(name)))
        return;
    FILE *const file = fopen(name, m_scenesWritten++ ? "ab" : "wb");
    if (file == 0)
        return;
    fprintf(file, "%s\n  terrain: %u indices, %u strips\n", picture, (unsigned)m_wholeIndices.size(), (unsigned)m_wholeStrips.size());
    std::map<std::string, int> ground;
    for (const sTerrainStrip &strip : m_wholeStrips)
        for (int layer = 0; layer < strip.numLayers; layer++)
            if (strip.textures[layer] >= 0)
                ground[m_textures[strip.textures[layer]].m_name] += strip.numIndices;
    for (const auto &[texture, count] : ground)
        fprintf(file, "  ground %s: %d indices\n", texture.c_str(), count);
    m_sceneBefore.WriteSummary(file);
    WriteMaterials(file);
    WritePaintedLight(file);
    fclose(file);
}

void cShaderRenderer::FinishScene()
{
    if (m_scene.IsEmpty())
        return;
    m_scene.Connect(m_sceneBefore, m_lastNumber);
    const sDrawState state = m_state;
    const float leastAlpha = m_leastAlpha;
    const sModelValues model = m_model;
    const sMatrix4 world = m_world, view = m_view, projection = m_projection;
    cRect &area = m_viewports[m_currentViewport].area;
    const cRect ownArea = area;

    int camera = -1;
    m_writtenLights = -1;
    const int whole = DrawWholeScene(m_scene);
    for (const sSceneItem &item : m_scene.m_items) {
        if (whole)
            break;
        if (item.camera != camera) {
            const sSceneCamera &from = GetSceneCamera(item.camera);
            m_view = from.view;
            m_projection = from.projection;
            area = from.area;
            camera = item.camera;
            m_matricesValid = 0;
            m_writtenLights = -1;       // they have another place seen from there
            if (m_showBehind && m_projection.m[3][3] == 0.0f)       // turned round
                for (int row = 0; row < 4; row++) {
                    m_view.m[row][0] = -m_view.m[row][0];
                    m_view.m[row][2] = -m_view.m[row][2];
                }
        }
        if (item.layer != SCENE_UNSEEN || m_showBehind)
            DrawItem(item);
    }
    m_unseen.clear();
    m_scenePictures++;
    m_sceneModels += (unsigned)m_scene.m_models.size();
    for (const sSceneModel &made : m_scene.m_models) {
        m_foundModels += made.worldBefore >= 0;
        m_bentModels += made.pointsBefore >= 0;
    }
    m_sceneBefore.Clear();
    std::swap(m_scene, m_sceneBefore);
    m_sceneBefore.Watch();
    m_writtenLights = -1;

    m_state = state;
    m_leastAlpha = leastAlpha;
    m_model = model;
    m_world = world;
    m_view = view;
    m_projection = projection;
    area = ownArea;
    m_matricesValid = m_lightsValid = 0;
}

// ---- textures

void cCardTexture::UploadBitmap(cBitmap &bitmap)
{
    m_owner->FillTexture(*this, bitmap, 0, 1);
    if (m_owner->CanLoseTextures()) {
        m_drawn.resize((size_t)m_width * (size_t)m_height * 4);
        ReadTextureImage(bitmap, m_width, m_height, m_drawn.data());
    }
}

int cShaderRenderer::MakeCardTexture(cCardTexture &texture, int width, int height, int levels, int sides)
{
    RemoveTexture(texture.m_number);
    texture.m_width = (short)width;
    texture.m_height = (short)height;
    texture.m_sides = sides;
    texture.m_solid = 0;
    texture.SetMipLevels(levels);
    MakeTexture(texture);
    texture.m_made = 1;
    return 1;
}

int cShaderRenderer::FillTexture(cCardTexture &texture, const cBitmap &bitmap, int side, int levels)
{
    cTimed timed("Sending a texture");
    unsigned char *pixels = (unsigned char *)malloc((size_t)texture.m_width * (size_t)texture.m_height * 4);
    if (pixels == 0 || !texture.m_made) {
        free(pixels);
        return 0;
    }
    int solid = 1;
    for (int level = 0; level < levels; level++) {
        const int width = texture.m_width >> level, height = texture.m_height >> level;
        ReadTextureImage(bitmap, width, height, pixels);
        SendTexture(texture, side, level, pixels);
        for (int i = 0; i < width * height; i++)
            solid &= pixels[i * 4 + 3] == 255;
    }
    free(pixels);
    if (!solid)
        texture.m_solid = 0;
    else if (levels >= texture.m_mipLevels && texture.m_sides == 1)     // else other parts of it are not known
        texture.m_solid = 1;
    return 1;
}

// From their files or, for the letters of the fonts, from the copy.
void cShaderRenderer::SendTexturesAgain()
{
    int redirection[MAX_TEXTURES];              // loading a texture resets it
    static_assert(sizeof(redirection) == sizeof(m_redirection), "all of them");
    memcpy(redirection, m_redirection, sizeof(redirection));
    for (cCardTexture &texture : m_textures) {
        if (!texture.m_made)
            continue;
        if (texture.m_drawn.empty() && texture.IsInUse() && texture.m_name[0]) {
            texture.m_made = 0;                 // it stays white if there is no such file any more
            texture.Load();
            continue;
        }
        MakeTexture(texture);
        if (!texture.m_drawn.empty())
            SendTexture(texture, 0, 0, texture.m_drawn.data());
    }
    memcpy(m_redirection, redirection, sizeof(redirection));
    CopyDefaultSkyBox();
    m_terrainRevision = 0;                      // it is sent when it is drawn
}

void cShaderRenderer::DeleteAllTextures()
{
    for (int i = 0; i < MAX_TEXTURES; i++)
        RemoveTexture(i);
}

// An empty texture for the game to draw into, or for the letters of a font.
int cShaderRenderer::CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels, int &hasAlpha, int noSystemCopy)
{
    if (!cNoRenderer::CreateTexture(type, texture, width, height, mipLevels, hasAlpha, noSystemCopy))
        return 0;
    int levels = 0;
    for (int size = width < height ? width : height; size >= 4 && (mipLevels == 0 || levels < mipLevels); size >>= 1)
        levels++;
    return MakeCardTexture(m_textures[texture], width, height, levels, 1);
}

int cShaderRenderer::UploadSide(int texture, const cBitmap &bitmap, int side, int sides)
{
    m_redirection[texture] = texture;
    cCardTexture &target = m_textures[texture];
    if (side == 0) {
        int width = bitmap.GetWidth(), height = bitmap.GetHeight(), levels = TextureLevels(bitmap);
        if (levels == 0)
            return 0;
        if (sides == 6)
            width = height = width > height ? width : height;
        const int most = MostTextureSize(sides);
        const bool halved = field_4d8 >= 8 && levels > 4;       // the lowest detail of the textures goes without the full size
        while (levels > 1 && (width > most || height > most || (halved && width == bitmap.GetWidth()))) {
            width >>= 1;
            height >>= 1;
            levels--;
        }
        if (width > most || height > most)
            return 0;
        MakeCardTexture(target, width, height, levels, sides);
    }
    return FillTexture(target, bitmap, side, target.m_mipLevels);
}

int cShaderRenderer::UploadTexture(int texture, cTGABitmap &bitmap, eMapType, const char *)
{
    return UploadSide(texture, bitmap, 0, 1);
}

int cShaderRenderer::UploadCubeTexture(int texture, cTGABitmap &bitmap, const char *, int side)
{
    return UploadSide(texture, bitmap, side, 6);
}

void cShaderRenderer::RemoveTexture(int texture)
{
    if (texture != -1 && !m_bumps.empty())
        m_bumps[(size_t)texture] = -1.0f;
    if (texture != -1 && m_textures[texture].m_made) {
        FinishEarly();
        for (sSceneTexture &unit : m_units)
            if (unit.number == texture)
                unit.number = -1;
        DeleteTexture(m_textures[texture]);
        m_textures[texture].m_made = 0;
        std::vector<unsigned char>().swap(m_textures[texture].m_drawn);
    }
}

// The sides are single textures there. A texture smaller than them gets their smaller pictures.
void cShaderRenderer::CopyDefaultSkyBox()
{
    if (field_4dc != 1)
        return;
    for (cCardTexture &texture : m_textures) {
        if (!texture.IsInUse() || !texture.UsesDefaultSkyBox() || !texture.m_made)
            continue;
        texture.m_solid = 0;
        for (int side = 0; side < texture.m_sides; side++) {
            const int from = texture.m_sides == 6 ? m_envMapTextures[side] : m_envMapFlag;
            if (from == -1 || !m_textures[from].m_made)
                continue;
            const cCardTexture &source = m_textures[from];
            int first = 0;
            while (first < source.m_mipLevels - 1 && source.m_width >> first > texture.m_width)
                first++;
            CopyTexture(texture, side, source, first);
        }
    }
}
