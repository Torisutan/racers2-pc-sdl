// ModernScene.cpp -- what the modern renderers find out about a scene before they draw it. Port only.
#include "ModernScene.h"
#include "Splashes.h"
#include "Camera.h"
#include "CmdLine.h"
#include "GameControl.h"
#include "PortOptions.h"
#include "StateHash.h"
#include "SubFrame.h"
#include "Times.h"
#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <string.h>

cModernScene::cModernScene(int followsRays)
    : m_followsRays(followsRays), m_width(0), m_height(0), m_lavaNumber(~0u), m_sunWay(), m_sunLight(), m_rainBegan(0),
      m_worldViews{ -1, -1, -1, -1, 0.0f, 0, 0, 0, -1, 0, 0, 0.0f, 0, 0, 0, {}, {}, 0, {}, {}, {}, {}, {} }, m_skyLight(cSkyLight::Nothing()), m_shadowSize(0), m_part(1.0f), m_hasLast(0), m_numPictures(0), m_sentTerrain(0),
      m_worldCamera(0), m_isFoyer(false), m_foyerCamera(0), m_foyerWaters(0), m_smallVersion(0)
{
}

// A light of the game as a part of what is white, linear. ToLight in light.glsl
float ToLight(float seen)
{
    seen = std::min(std::max(seen, 0.0f), 1.5f);
    return seen * (seen * (seen * 0.305306011f + 0.682171111f) + 0.012522878f);
}

sMatrix4 cModernScene::GetToPicture(const sSceneCamera &camera)
{
    sMatrix4 both;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            both.m[i][j] = 0.0f;
            for (int k = 0; k < 4; k++)
                both.m[i][j] += camera.view.m[i][k] * camera.projection.m[k][j];
        }
    m_viewports[m_currentViewport].area = camera.area;      // for ToCard
    return ToCard(both);
}

// The rule of cSkyBox::InitialiseObject. More counts as sky for the game, also large things that move.
static bool IsSkySide(const char *name)
{
    static const char *const sides[6] = { "_RT.TGA", "_LF.TGA", "_DN.TGA", "_UP.TGA", "_BK.TGA", "_FR.TGA" };
    const size_t length = strlen(name);
    return length > 7 && std::any_of(sides, sides + 6, [name, length](const char *side) { return strcmp(name + length - 7, side) == 0; });
}

bool cModernScene::IsSamePart(const sSkyPart &a, const sSkyPart &b)
{
    return a.points == b.points && a.order == b.order && a.pointsRevision == b.pointsRevision && a.orderRevision == b.orderRevision &&
           a.pictureVersion == b.pictureVersion && a.texture == b.texture && a.count == b.count && a.coordinates == b.coordinates &&
           memcmp(a.world, b.world, sizeof(a.world)) == 0;
}

sSkyLight cModernScene::FindSky(const cScene &scene)
{
    m_skyParts.clear();
    int camera = -1;
    for (const sSceneItem &item : scene.m_items) {
        const int texture = item.textures[0].number;
        if (item.layer != SCENE_SKY || item.kind != SCENE_MODEL || texture < 0 || m_small.empty() || !m_small[(size_t)texture].version || !IsSkySide(m_textures[texture].m_name) || (camera >= 0 && item.camera != camera))
            continue;
        camera = item.camera;
        const sSceneModel &model = scene.m_models[(size_t)item.number];
        const sSceneVertices &vertices = scene.m_vertices[model.points];
        const sSceneIndices &indices = scene.m_indices[model.order];
        const ePrimitiveType type = indices.buffer->GetType();
        if (vertices.isCopy || indices.isCopy || model.lines >= 0 || type == PRIMITIVE_TYPE_3 || type == PRIMITIVE_TYPE_4 || type == PRIMITIVE_TYPE_5 ||
            model.draw.coordinates >= vertices.buffer->GetNumTextureCoords())
            continue;
        sSkyPart part = { vertices.buffer, indices.buffer, vertices.buffer->m_revision, indices.buffer->m_revision, m_small[(size_t)texture].version,
                          texture, model.count, model.draw.coordinates, {} };
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                part.world[i][j] = scene.m_worlds[(size_t)item.world].m[i][j];
        m_skyParts.push_back(part);
    }
    if (m_skyParts.size() == m_skyKnown.size() && std::equal(m_skyParts.begin(), m_skyParts.end(), m_skyKnown.begin(), IsSamePart))
        return m_skyLight;
    cTimed timed("Light of the sky");
    m_skyKnown = m_skyParts;
    cSkyLight sky;
    for (const sSkyPart &part : m_skyParts) {
        const float (&world)[3][3] = part.world;
        cMemoryVertexBuffer &points = *part.points;
        const ePrimitiveType type = part.order->GetType();
        const unsigned short *const order = part.order->GetIndices();
        const int numPoints = points.GetNumVertices(), step = type == PRIMITIVE_TYPE_1 || type == PRIMITIVE_TYPE_2 ? 1 : 3;
        for (int i = 0; i + 2 < part.count; i += step) {
            const int corners[3] = { order[type == PRIMITIVE_TYPE_2 ? 0 : i], order[i + 1], order[i + 2] };
            float places[3][3], uv[3][2];
            bool good = true;
            for (int j = 0; j < 3 && good; j++) {
                good = corners[j] < numPoints;
                if (!good)
                    break;
                const char *const point = points.GetVertexOffset(corners[j]);
                float own[3];
                memcpy(own, point + points.GetVectorOffset(), sizeof(own));
                memcpy(uv[j], point + points.GetTextureCoordsOffset() + 8 * part.coordinates, sizeof(uv[j]));
                for (int k = 0; k < 3; k++)         // only turned: the camera is always in the middle
                    places[j][k] = own[0] * world[0][k] + own[1] * world[1][k] + own[2] * world[2][k];
            }
            if (good)
                sky.AddTriangle(places, uv, m_small[(size_t)part.texture].pixels);
        }
    }
    m_skyLight = CmdLine_HasArg("/noskylight") ? cSkyLight::Nothing() : sky.Finish();
    if (CmdLine_HasArg("/nohaze"))
        m_skyLight.haze = 0.0f;
    return m_skyLight;
}

// cWorldRain has this texture for as long as the level is there, also while the camera is in a cave.
int cModernScene::IsRaining() const
{
    static const char RAIN[] = "RAIN SCALE.TGA";
    for (int i = 0; i < MAX_TEXTURES; i++) {
        cCardTexture &texture = const_cast<cCardTexture &>(m_textures[i]);
        if (!texture.IsInUse())
            continue;
        const size_t length = strlen(texture.m_name), wanted = sizeof(RAIN) - 1;
        if (length < wanted)
            continue;
        size_t same = 0;
        while (same < wanted && toupper((unsigned char)texture.m_name[length - wanted + same]) == RAIN[same])
            same++;
        if (same == wanted)
            return 1;
    }
    return 0;
}

// The name of a texture is only certain once it is drawn.
void cModernScene::FindSurfaces(const cScene &scene)
{
    if (m_surfaces.empty()) {
        if (m_rules.IsEmpty())
            m_rules.AddOwn();
        m_surfaces.resize(MAX_TEXTURES);
        m_knownSurfaces.resize(MAX_TEXTURES);
    }
    // For paths of light ice is still like snow.
    const bool hasBumps = !m_followsRays && !CmdLine_HasArg("/nobumps");
    const bool isClear = !m_followsRays && !CmdLine_HasArg("/noice");
    const auto look = [this, isClear, hasBumps](int texture) {
        if (texture < 0 || m_knownSurfaces[(size_t)texture])
            return;
        sSurface &surface = m_surfaces[(size_t)texture];
        surface = m_rules.Find(m_textures[texture].m_name);
        if (!hasBumps)
            surface.bump = 0.0f;
        if (!isClear && surface.clear > 0.0f) {
            surface.clear = 0.0f;
            surface.roughness = -1.0f;
        }
        m_knownSurfaces[(size_t)texture] = 1;
        if (surface.clear > IS_ICE && m_worldViews.ice < 0)
            MakeIcePattern();
    };
    for (const sSceneItem &item : scene.m_items)
        if (item.kind == SCENE_MODEL || (item.kind == SCENE_FLAT && item.layer == SCENE_PARTICLES))
            look(item.textures[0].number);
    for (const sTerrainStrip &strip : scene.m_strips)
        for (int layer = 0; layer < strip.numLayers; layer++)
            look(strip.textures[layer]);
}

// A pool of lava becomes a few lamps close above it, two parts of a river one.
void cModernScene::FindLava()
{
    const float BETWEEN = 60.0f, REACH = 1.6f;          // from one lamp to the next, and how much further each shines
    const int   MOST = 3;                               // each way
    if (m_lavaNumber == cMemoryVertexBuffer::s_waters)
        return;
    m_lavaNumber = cMemoryVertexBuffer::s_waters;
    m_lava.clear();
    bool isAlone = false;                               // the last lamp stands for a single part
    if (m_rules.IsEmpty())
        m_rules.AddOwn();
    for (const cMemoryVertexBuffer &buffer : m_vertexBuffers) {
        if (buffer.m_isWater != 2 || buffer.m_waterTexture < 0 || !(buffer.m_waterWidth > 0.0f) || !(buffer.m_waterLength > 0.0f))
            continue;
        const float glow = m_rules.Find(m_textures[buffer.m_waterTexture].m_name).glow;
        if (glow <= 0.0f)
            continue;
        const float sizes[2] = { buffer.m_waterWidth, buffer.m_waterLength };
        int counts[2];
        for (int i = 0; i < 2; i++)
            counts[i] = std::clamp((int)(sizes[i] / BETWEEN + 0.5f), 1, MOST);
        float between = std::max(sizes[0] / (float)counts[0], sizes[1] / (float)counts[1]);
        Vector middle = buffer.m_waterMiddle;
        const bool isSmall = counts[0] * counts[1] == 1;
        if (isSmall && isAlone) {
            const Vector &last = m_lava.back().position;
            const float x = last.x - middle.x, z = last.z - middle.z, distance = sqrtf(x * x + z * z);
            if (distance < BETWEEN) {
                middle = Vector((last.x + middle.x) * 0.5f, middle.y, (last.z + middle.z) * 0.5f);
                between = std::max(between, distance) * 1.4f;
                m_lava.pop_back();
                isAlone = false;
            }
        } else {
            isAlone = isSmall;
        }
        sLightSettings lamp = {};
        lamp.type = LIGHT_POINT;
        lamp.ambient = lamp.specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        lamp.diffuse = sColour(1.0f * glow, 0.32f * glow, 0.07f * glow, 1.0f);
        lamp.range = between * REACH;
        lamp.attenuation = 1.0f / (between * 0.4f);     // so far away it is as bright as the lava says
        for (int i = 0; i < counts[0]; i++)
            for (int j = 0; j < counts[1]; j++) {
                lamp.position = middle;
                lamp.position.x += (((float)i + 0.5f) / (float)counts[0] - 0.5f) * sizes[0];
                lamp.position.y += between * 0.1f;
                lamp.position.z += (((float)j + 0.5f) / (float)counts[1] - 0.5f) * sizes[1];
                m_lava.push_back(lamp);
            }
    }
}

static const float LEAST_LAMP = 0.1f;       // a lamp that is darker needs no shadows

// Foyers have no ground, but sheets of liquid and portals, which no menu has. Their camera is the one that shows most of the world, and that has seen one of those.
void cModernScene::FindFoyer(const cScene &scene)
{
    const sSceneItem *last = 0;
    size_t most = 0;
    cSystemVector<size_t> counts(scene.m_cameras.size(), 0);
    cSystemVector<char> sees(scene.m_cameras.size(), 0);
    for (const sSceneItem &item : scene.m_items) {
        if (item.kind != SCENE_MODEL || item.layer != SCENE_WORLD || scene.m_cameras[(size_t)item.camera].projection.m[3][3] != 0.0f)
            continue;
        const sSceneModel &model = scene.m_models[(size_t)item.number];
        const cMemoryVertexBuffer *const buffer = scene.m_vertices[model.points].buffer;
        sees[(size_t)item.camera] |= buffer && buffer->m_isWater == 2;
        if (++counts[(size_t)item.camera] > most) {
            most = counts[(size_t)item.camera];
            last = &item;
        }
    }
    if (last == 0)
        return;
    const sSceneCamera &camera = scene.m_cameras[(size_t)last->camera];
    if (!sees[(size_t)last->camera] && (camera.camera != m_foyerCamera || cMemoryVertexBuffer::s_waters != m_foyerWaters))
        return;
    const cRect &area = camera.area;
    const int left = std::max(area.x, 0), top = std::max(area.y, 0), right = std::min(area.x + area.w, m_width), bottom = std::min(area.y + area.h, m_height);
    if (left >= right || top >= bottom)
        return;
    m_isFoyer = true;
    m_worldCamera = m_foyerCamera = camera.camera;
    m_foyerWaters = cMemoryVertexBuffer::s_waters;          // it changes when the foyer is unloaded, and nothing else is then taken for its camera
    if (m_views.empty())                    // the lava of Mars counts as sky there
        m_views.push_back(cRect(left, top, right - left, bottom - top));
}

// A camera that shows ground or sky. The cameras of menus and displays do not.
void cModernScene::FindViews(const cScene &scene)
{
    for (const sSceneItem &item : scene.m_items) {
        if (item.layer == SCENE_UNSEEN || item.layer == SCENE_OVERLAYS || (item.kind != SCENE_TERRAIN && item.layer != SCENE_SKY) || item.kind == SCENE_CLEAR)
            continue;
        const cRect &area = scene.m_cameras[(size_t)item.camera].area;
        const int left = std::max(area.x, 0), top = std::max(area.y, 0), right = std::min(area.x + area.w, m_width), bottom = std::min(area.y + area.h, m_height);
        if (left >= right || top >= bottom)
            continue;
        const cRect view(left, top, right - left, bottom - top);
        bool known = false;
        for (const cRect &other : m_views)
            known = known || memcmp(&other, &view, sizeof(view)) == 0;
        if (!known && m_views.size() < MAX_VIEWS)
            m_views.push_back(view);
    }
    m_isFoyer = false;
    if (!Objects().HasTerrain() && !m_followsRays && !CmdLine_HasArg("/flatfoyers"))
        FindFoyer(scene);
}

int cModernScene::GetLamp() const
{
    for (const sCameraShadows &shadows : m_cameraShadows)
        if (shadows.lamp >= 0)
            return shadows.light;
    return -1;
}

// The lamp that shines brightest on what the camera looks at gets a tile. On a small graphics chip that takes 3 to 4 ms of a picture, too much.
void cModernScene::PlaceLampShadows(const cScene &scene, const sSceneCamera &camera, sCameraShadows &shadows)
{
    if (CmdLine_HasArg("/nolampshadows") || (!HasLampShadows() && !CmdLine_HasArg("/testlamp")))
        return;
    float most = LEAST_LAMP;
    for (size_t i = 0; i < scene.m_allLights.size(); i++) {
        const float strength = cSunShadows::GetStrength(camera.view, scene.m_allLights[i].settings);
        if (strength > most) {
            most = strength;
            shadows.light = (int)i;
        }
    }
    if (shadows.light >= 0)
        shadows.lamp = m_sun.AddLamp(camera.view, scene.m_allLights[(size_t)shadows.light].settings);
}

// Shadows for each camera that shows the world. In a cave there may be no ground in sight, then it is the one that showed some last.
void cModernScene::PlaceSunShadows(const cScene &scene)
{
    m_cameraShadows.assign(scene.m_cameras.size(), { -1, -1, -1, -1 });
    if (m_wholeRevision != m_sentTerrain) {
        Objects().SetWholeTerrain(m_wholeStrips, m_wholeIndices, m_coarseStrips, m_coarseIndices);
        m_sentTerrain = m_wholeRevision;
    }
    if (NeedsTerrainTextures()) {
        cSystemVector<int> textures;
        for (const sTerrainStrip &strip : m_wholeStrips)
            for (int layer = 0; layer < 4; layer++) {
                const cCardTexture *const shown = layer < strip.numLayers ? GetShownTexture(strip.textures[layer], 1) : 0;
                textures.push_back(shown ? shown->m_number : layer < strip.numLayers ? -1 : -2);
            }
        Objects().SetTerrainTextures(textures);
    }
    // The sun of a foyer is only a light from a side: a roof over everything would keep all of it out.
    if (scene.m_sun < 0 || m_views.empty() || m_isFoyer || CmdLine_HasArg("/nosunshadows"))
        return;
    if (m_sun.m_tiles.empty())
        m_sun.Begin(m_shadowSize, (int)m_views.size());
    const sLightSettings &sun = scene.m_allLights[(size_t)scene.m_sun].settings;
    const Vector &direction = sun.direction;
    const float way[3] = { -direction.x, -direction.y, -direction.z }, colours[3] = { sun.diffuse.r, sun.diffuse.g, sun.diffuse.b };
    memcpy(m_sunWay, way, sizeof(m_sunWay));
    for (int i = 0; i < 3; i++)
        m_sunLight[i] = ToLight(colours[i]);
    for (int pass = 0; pass < 2; pass++) {
        int found = 0;
        for (const sSceneItem &item : scene.m_items) {
            const sSceneCamera &camera = scene.m_cameras[(size_t)item.camera];
            const bool shows = pass == 0 ? item.kind == SCENE_TERRAIN : item.kind == SCENE_MODEL && item.layer == SCENE_WORLD && camera.camera == m_worldCamera;
            if (item.layer == SCENE_UNSEEN || !shows || camera.projection.m[3][3] != 0.0f)
                continue;
            sCameraShadows &shadows = m_cameraShadows[(size_t)item.camera];
            if (shadows.first < 0 && !m_followsRays) {
                shadows.first = m_sun.Add(camera.view, direction);
                if (shadows.first >= 0)
                    PlaceLampShadows(scene, camera, shadows);
            }
            m_worldCamera = camera.camera;
            found = 1;
        }
        if (found)
            break;
    }
}

void cModernScene::KeepSmall(const cCardTexture &texture, int side, int level, const unsigned char *pixels)
{
    if (side != 0 || texture.m_number < 0 || texture.m_number >= MAX_TEXTURES)
        return;
    if (m_small.empty())
        m_small.resize(MAX_TEXTURES);
    sSmall &small = m_small[(size_t)texture.m_number];
    if (level == 0)
        small.version = 0;
    if (texture.m_width >> level == cSkyLight::SMALL && texture.m_height >> level == cSkyLight::SMALL) {
        memcpy(small.pixels, pixels, sizeof(small.pixels));
        small.version = ++m_smallVersion;
    }
}

void cModernScene::ForgetSurface(const cCardTexture &texture)
{
    if ((size_t)texture.m_number < m_knownSurfaces.size())
        m_knownSurfaces[(size_t)texture.m_number] = 0;
}

void cModernScene::FindMatrices(const cScene &scene)
{
    m_toPicture.clear();
    m_fromPixels.clear();
    for (const sSceneCamera &camera : scene.m_cameras) {
        m_toPicture.push_back(GetToPicture(camera));
        m_fromPixels.push_back(ToCard(FromPixels()));
    }
    m_toPicture.insert(m_toPicture.end(), m_fromPixels.begin(), m_fromPixels.end());
}

static float ToLinear(float seen) { return seen <= 0.04045f ? seen / 12.92f : powf((seen + 0.055f) / 1.055f, 2.4f); }

sLiquidView cModernScene::FindLiquidsAbout(size_t camera) const
{
    sLiquidView about = {};
    if (!m_worldViews.splashes || camera >= m_eyes.size() || CmdLine_HasArg("/noheat"))
        return about;
    const auto IsLava = [this](int texture) {
        if (texture < 0 || (size_t)texture >= m_surfaces.size())
            return false;
        const sSurface &surface = m_surfaces[(size_t)texture];
        return surface.liquid == LIQUID_LAVA || (surface.liquid == LIQUID_NONE && surface.glow > 0.0f);
    };
    const float (&at)[3] = m_eyes[camera].place;
    const Vector eye(at[0], at[1], at[2]);
    about.time = fmodf(m_worldViews.time, 1000.0f);
    about.heat = gLiquids.HasNear(eye, 150.0f, IsLava) ? 1.0f : 0.0f;
    sLiquidPlace place = {};
    if (gLiquids.Find(eye, place) && place.texture >= 0 && (size_t)place.texture < m_surfaces.size() && place.height - eye.y < 20.0f) {
        const sSurface &surface = m_surfaces[(size_t)place.texture];
        static const float glowing[3] = { 1.0f, 0.35f, 0.05f };
        for (int i = 0; i < 3; i++)
            about.under[i] = IsLava(place.texture) ? glowing[i] : ToLinear(surface.shallow[i] * 0.5f + surface.deep[i] * 0.5f);
        about.under[3] = 1.0f;
    }
    return about;
}

void cModernScene::FindWeather()
{
    m_worldViews.water = !CmdLine_HasArg("/nowater");
    m_worldViews.portals = !CmdLine_HasArg("/noportals");
    // "/surfacedepth on" or "off", and "/nosurfacedepth": bricks and studs have real shapes (shape.glsl)
    const int depth = PortOption_Get(OPTION_SURFACE_DEPTH);
    m_worldViews.shapes = !m_followsRays && !CmdLine_HasArg("/nosurfacedepth") && (depth == BY_QUALITY_ON || (depth == BY_QUALITY_AUTOMATIC && ShowsShapes()));
    m_worldViews.particles = !CmdLine_HasArg("/flatparticles");
    // "/nosplashes", and with the ruts "/traces on" or "off"
    const int traces = PortOption_Get(OPTION_TRACES);
    m_worldViews.splashes = !m_followsRays && !CmdLine_HasArg("/nosplashes") && (traces == BY_QUALITY_ON || (traces == BY_QUALITY_AUTOMATIC && ShowsShapes()));
    gSplashes.SetWanted(m_worldViews.splashes != 0);
    gSplashes.SetRain(m_worldViews.rain != 0, m_worldViews.puddles);
    m_worldViews.time = InSubFramePerSecond((float)gStepNumber * cAtomPhysics::PhysicsDeltaTime, 1.0f);
    const int wasRaining = m_worldViews.rain;
    m_worldViews.rain = !m_followsRays && !CmdLine_HasArg("/norain") && IsRaining();
    if (!wasRaining || gStepNumber < m_rainBegan)       // another race, or the same from its start
        m_rainBegan = gStepNumber;
    const float FULL = 150.0f;                          // seconds, most of a race
    m_worldViews.puddles = std::min((float)(gStepNumber - m_rainBegan) * cAtomPhysics::PhysicsDeltaTime / FULL, 1.0f);
    if (CmdLine_HasArg("/puddles"))                     // percent, for tests
        m_worldViews.puddles = std::clamp((float)CmdLine_GetArgInt("/puddles") / 100.0f, 0.0f, 1.0f);
}

void cModernScene::ClearViews()
{
    m_worldViews.rays.clear();
    m_worldViews.movements.clear();
    m_worldViews.known.clear();
    m_firstTiles.clear();
    m_eyes.clear();
    m_steadyViews.clear();
    m_seenViews.clear();
    m_enclosedViews.clear();
    m_worldViews.places.clear();
}

void cModernScene::FindWorldViews(const cScene &scene)
{
    m_worldViews.isMenu = m_views.empty();
    m_worldViews.jitters.assign(scene.m_cameras.size(), { 0.0f, 0.0f });
    if (m_views.empty())
        return;
    const cScene &before = GetSceneBefore();
    for (const sSceneItem &item : scene.m_items) {
        const sSceneCamera &camera = scene.m_cameras[(size_t)item.camera];
        sCameraShadows &found = m_cameraShadows[(size_t)item.camera];
        const bool shows = item.kind == SCENE_TERRAIN || (item.kind == SCENE_MODEL && item.layer == SCENE_WORLD && camera.camera == m_worldCamera);
        if (item.layer == SCENE_UNSEEN || item.layer == SCENE_OVERLAYS || !shows || found.rays >= 0 || m_worldViews.rays.size() >= MAX_VIEWS)
            continue;
        const cRect &shown = camera.area, area = GetDrawnArea(shown, GetPart());
        const int left = std::max(area.x, 0), top = std::max(area.y, 0), right = std::min(area.x + area.w, DrawnWidth()), bottom = std::min(area.y + area.h, DrawnHeight());
        const int shownLeft = std::max(shown.x, 0), shownTop = std::max(shown.y, 0);
        sScreenRays rays;
        if (left >= right || top >= bottom || !FindScreenRays(m_toPicture[(size_t)item.camera], rays))
            continue;
        // From the pixels of the small picture to -1 to 1 in this camera's part.
        const float x = 4.0f / (float)area.w, y = 4.0f / (float)area.h;
        const float startX = (float)(1 - area.x) * 0.5f * x - 1.0f, startY = (float)(1 - area.y) * 0.5f * y - 1.0f;
        found.rays = (int)m_worldViews.rays.size();
        m_worldViews.rays.push_back(rays);
        sEye eye = {};
        cSceneObjects::FindEye(camera.view, eye.place);
        m_eyes.push_back(eye);
        m_firstTiles.push_back(found.first);
        m_steadyViews.push_back(cRect(left, top, right - left, bottom - top));
        m_seenViews.push_back(cRect(shownLeft, shownTop, std::min(shown.x + shown.w, m_width) - shownLeft, std::min(shown.y + shown.h, m_height) - shownTop));
        m_enclosedViews.push_back(cRect(left / 2, top / 2, (right + 1) / 2 - left / 2, (bottom + 1) / 2 - top / 2));
        m_worldViews.places.push_back({ { startX, startY }, { x, y } });
        sScreenMovement movement = {};
        const sSceneCamera *const old = m_hasLast && camera.before >= 0 ? &before.m_cameras[(size_t)camera.before] : 0;
        const bool known = old && old->area.x == shown.x && old->area.y == shown.y && old->area.w == shown.w && old->area.h == shown.h &&
                           FindScreenMovement(m_toPicture[(size_t)item.camera], GetToPicture(*old), movement);
        m_worldViews.movements.push_back(movement);
        m_worldViews.known.push_back(known);
    }
    if (!MovesPixels())
        return;
    // The sky has a camera of its own, but the same part of the picture.
    float place[2];
    FindPixelPlace(m_numPictures % CountPlaces(), place);
    for (size_t i = 0; i < scene.m_cameras.size(); i++)
        for (size_t j = 0; j < scene.m_cameras.size(); j++) {
            const cRect &area = scene.m_cameras[i].area, &world = scene.m_cameras[j].area;
            if (m_cameraShadows[j].rays >= 0 && area.x == world.x && area.y == world.y && area.w == world.w && area.h == world.h) {
                const cRect drawn = GetDrawnArea(area, GetPart());
                m_worldViews.jitters[i] = { place[0] * 2.0f / (float)drawn.w, place[1] * 2.0f / (float)drawn.h };
            }
        }
}

// The game puts the sky of the level into this texture (CopyDefaultSkyBox).
int cModernScene::FindSkyTexture() const
{
    if (field_4dc != 1 || m_isFoyer)
        return -1;
    for (int i = 0; i < MAX_TEXTURES; i++) {
        cCardTexture &texture = const_cast<cCardTexture &>(m_textures[i]);          // the functions of the original are not const
        if (texture.IsInUse() && texture.UsesDefaultSkyBox() && texture.m_made && texture.m_sides == 6) {
            return i;
        }
    }
    return -1;
}

// What is not needed any more leaves the graphics card, and everything that is loaded goes there, so that no picture of a race has to wait for it.
void cModernScene::KeepLoaded(int state)
{
    for (size_t i = 0; i < MAX_BUFFERS; i++) {
        cMemoryVertexBuffer &vertices = m_vertexBuffers[i];
        const cMemoryPrimitiveBuffer &indices = m_primitiveBuffers[i];
        if (!vertices.m_inUse)
            Objects().ForgetPoints(i);
        else if (state == 2 && !vertices.m_modifiable)
            Objects().KeepPoints(i, vertices);
        if (!indices.m_inUse)
            Objects().ForgetOrder(i);
        else if (state == 2)
            Objects().KeepOrder(i, indices);
    }
}
