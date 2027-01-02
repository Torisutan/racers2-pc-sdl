// SceneObjects.cpp -- the objects of a scene for the modern renderers (SceneObjects.h). Port only.
#include "SceneObjects.h"
#include "Splashes.h"
#include "Lighting.h"
#include "Times.h"
#include "VertexBuffer.h"
#include "VulkanRays.h"
#include <algorithm>
#include <math.h>
#include <stddef.h>
#include <string.h>

enum { MOST_STRIP = 512 * 6, STRIP_INDICES = (MOST_STRIP - 2) * 3, RECTANGLE_INDICES = cBasicRenderer::MAX_SHADOW_VERTICES / 4 * 6 };

static const uint32_t NOTHING = 0xffffffffu;

cSceneObjects::cSceneObjects()
    : m_numDrawn(0), m_numCommands(0), m_numShadows(0), m_mirrors(0), m_cardHasRays(0), m_rays(0), m_rayScene(0), m_rayTables(), m_only(EVERYTHING), m_shown(0), m_part(1.0f),
      m_smallPart(1.0f), m_terrainListCount(0), m_terrainNumber(0), m_portals(0), m_water(0), m_ice(0), m_shapes(0), m_rain(0), m_particles(0), m_isMenu(0), m_raysMirror(0), m_probesNeedSky(0), m_picture(0),
      m_skyCamera(-1), m_flatNumber(0), m_rayFirst(), m_numRayCameras(0), m_firstUnsorted(0), m_throwsShadows(false), m_firstTile(0), m_sun(0), m_surfaces(0), m_before(0),
      m_movements(0), m_tiles(0)
{
    static_assert(sizeof(sCardCamera) == 328 && sizeof(sRut) == 68 && sizeof(sCardObject) == 96 && sizeof(sCardMove) == 60 && sizeof(sCardMaterial) == 324 && sizeof(sShaderLight) == 96 &&
                  sizeof(sShadowTile) == 88, "as in scene.glsl");
}

static float ToLinear(float seen) { return seen <= 0.04045f ? seen / 12.92f : powf((seen + 0.055f) / 1.055f, 2.4f); }

int cSceneObjects::StartTables(int mirrors, cRayScene *rays, int cardHasRays)
{
    m_mirrors = mirrors;
    m_rays = rays;
    m_cardHasRays = cardHasRays;
    m_keptPoints.resize(cBasicRenderer::MAX_BUFFERS);
    m_keptOrders.resize(cBasicRenderer::MAX_BUFFERS);
    m_keptBalls.resize(cBasicRenderer::MAX_BUFFERS);
    return MakeOrders();
}

void cSceneObjects::StopTables()
{
    Clear();
    m_old.clear();
    m_keptPoints.clear();
    m_keptOrders.clear();
    m_strip = m_rectangles = m_terrain = m_wholeTerrain = m_terrainList = sCardPart();
    m_terrainListCount = 0;
    m_terrainParts.clear();
}
int cSceneObjects::MakeOrders()
{
    cSystemVector<unsigned short> order(MOST_STRIP);
    for (size_t i = 0; i < order.size(); i++)
        order[i] = (unsigned short)i;
    MakeList(PRIMITIVE_TYPE_1, order.data(), order.size());
    if (!Keep(m_list.data(), STRIP_INDICES * sizeof(unsigned short), m_strip))
        return 0;
    static const int corners[6] = { 0, 1, 2, 1, 3, 2 };
    m_list.clear();
    for (int i = 0; i < RECTANGLE_INDICES; i++)
        m_list.push_back((unsigned short)(i / 6 * 4 + corners[i % 6]));
    return Keep(m_list.data(), RECTANGLE_INDICES * sizeof(unsigned short), m_rectangles);
}

// ---- vertices and indices

void cSceneObjects::Begin(uint64_t picture, int turn, uint64_t done)
{
    m_picture = picture;
    BeginPicture(turn);
    size_t left = 0;
    for (sOld &old : m_old) {
        if (old.picture > done)
            m_old[left++] = old;
        else
            Free(old.part);
    }
    m_old.resize(left);
}

void cSceneObjects::Retire(sCardPart &part)
{
    if (part.block < 0)
        return;
    m_old.push_back({ m_picture, part });
    part = sCardPart();
}

// Never into the old place, a picture may still use that.
const sCardPart &cSceneObjects::KeepAnew(sKept &kept, unsigned revision, const void *data, size_t size)
{
    cTimed timed("Sending points");
    Retire(kept.part);
    if (size > 0 && Keep(data, size, kept.part))
        kept.revision = revision;
    return kept.part;
}

// Strips and fans become lists: then everything can be drawn at once, and rays need lists as well. The first triangles stay the first.
void cSceneObjects::MakeList(ePrimitiveType type, const unsigned short *indices, size_t count)
{
    m_list.clear();
    const auto Put = [this, indices](size_t a, size_t b, size_t c) {
        m_list.push_back(indices[a]);
        m_list.push_back(indices[b]);
        m_list.push_back(indices[c]);
    };
    switch (type) {
    case PRIMITIVE_TYPE_1:
        for (size_t i = 0; i + 2 < count; i++)
            Put(i, i + 1 + i % 2, i + 2 - i % 2);
        break;
    case PRIMITIVE_TYPE_2:
        for (size_t i = 2; i < count; i++)
            Put(0, i - 1, i);
        break;
    case PRIMITIVE_TYPE_4:
        for (size_t i = 1; i < count; i++) {
            m_list.push_back(indices[i - 1]);
            m_list.push_back(indices[i]);
        }
        break;
    case PRIMITIVE_TYPE_0:
    case PRIMITIVE_TYPE_3:
    case PRIMITIVE_TYPE_5:
        m_list.insert(m_list.end(), indices, indices + count);
        break;
    }
}

// So many indices the list has for the first `count` of the original.
static uint32_t GetListCount(ePrimitiveType type, int count)
{
    if (type == PRIMITIVE_TYPE_1 || type == PRIMITIVE_TYPE_2)
        return count > 2 ? (uint32_t)(count - 2) * 3 : 0;
    if (type == PRIMITIVE_TYPE_4)
        return count > 1 ? (uint32_t)(count - 1) * 2 : 0;
    return (uint32_t)count;
}

static size_t GetSize(cMemoryVertexBuffer &buffer)
{
    return (size_t)buffer.GetNumVertices() * (size_t)buffer.GetVertexSize();
}

void cSceneObjects::KeepPoints(size_t number, cMemoryVertexBuffer &buffer)
{
    sKept &kept = m_keptPoints[number];
    if (kept.part.block < 0 || kept.revision != buffer.m_revision)
        KeepAnew(kept, buffer.m_revision, buffer.GetVertexOffset(0), GetSize(buffer));
}

void cSceneObjects::KeepOrder(size_t number, const cMemoryPrimitiveBuffer &buffer)
{
    sKept &kept = m_keptOrders[number];
    if (kept.part.block >= 0 && kept.revision == buffer.m_revision)
        return;
    MakeList(buffer.GetType(), buffer.GetIndices(), (size_t)buffer.GetNumIndices());
    KeepAnew(kept, buffer.m_revision, m_list.data(), m_list.size() * sizeof(m_list[0]));
}

void cSceneObjects::SetTerrain(const sTerrainPoint *points, int count)
{
    Retire(m_terrain);
    const size_t size = (size_t)count * sizeof(sTerrainPoint);
    if (size > 0)
        Keep(points, size, m_terrain);
    m_terrainPlaces.clear();
    for (int i = 0; i < count; i++)
        m_terrainPlaces.insert(m_terrainPlaces.end(), { points[i].position.x, points[i].position.y, points[i].position.z });
    Retire(m_wholeTerrain);
    Retire(m_terrainList);
    m_terrainListCount = 0;
    m_terrainParts.clear();
}

// In parts, as only few of them are near a camera. Each goes on with the last two points of the one before.
void cSceneObjects::SetWholeTerrain(const cSystemVector<sTerrainStrip> &strips, const cSystemVector<unsigned int> &indices, const cSystemVector<sTerrainStrip> &coarseStrips,
                                     const cSystemVector<unsigned int> &coarseIndices)
{
    Retire(m_wholeTerrain);
    Retire(m_terrainList);
    m_terrainListCount = 0;
    m_terrainParts.clear();
    cSystemVector<unsigned int> both = indices;
    both.insert(both.end(), coarseIndices.begin(), coarseIndices.end());
    const size_t size = both.size() * sizeof(both[0]);
    if (size == 0 || !Keep(both.data(), size, m_wholeTerrain))
        return;
    if (m_rays) {
        cSystemVector<uint32_t> &list = m_terrainCorners;
        list.clear();
        m_terrainListParts.clear();
        for (const sTerrainStrip &strip : strips) {
            const size_t before = list.size();
            for (int i = 0; i + 2 < strip.numIndices; i++) {
                const unsigned int *const corners = &indices[(size_t)(strip.first + i)];
                if (corners[0] == corners[1] || corners[1] == corners[2] || corners[0] == corners[2])
                    continue;                   // it only leads to the next part
                list.push_back(corners[0]);
                list.push_back(corners[1 + i % 2]);
                list.push_back(corners[2 - i % 2]);
            }
            m_terrainListParts.push_back((uint32_t)(list.size() - before));
        }
        const size_t bytes = list.size() * sizeof(list[0]);
        if (bytes > 0 && Keep(list.data(), bytes, m_terrainList)) {
            m_terrainListCount = (uint32_t)list.size();
            m_terrainNumber++;
        }
    }
    AddTerrainParts(strips, indices, 0, NEAR_TILES);
    AddTerrainParts(coarseStrips, coarseIndices, (uint32_t)indices.size(), WIDE_TILES);
}

// `start`: where `indices` are in m_wholeTerrain
void cSceneObjects::AddTerrainParts(const cSystemVector<sTerrainStrip> &strips, const cSystemVector<unsigned int> &indices, uint32_t start, int tiles)
{
    enum { PART = 600 };
    cSystemVector<float> places;
    for (const sTerrainStrip &strip : strips)
        for (int first = 0; first + 2 < strip.numIndices; first += PART - 2) {
            const int count = std::min((int)PART, strip.numIndices - first);
            places.clear();
            for (int i = 0; i < count; i++) {
                const size_t point = (size_t)indices[(size_t)(strip.first + first + i)] * 3;
                if (point + 2 < m_terrainPlaces.size())
                    places.insert(places.end(), m_terrainPlaces.begin() + (ptrdiff_t)point, m_terrainPlaces.begin() + (ptrdiff_t)point + 3);
            }
            sTerrainPart part = { start + (uint32_t)(strip.first + first), (uint32_t)count, {}, tiles };
            part.ball.radius = FindBall((const unsigned char *)places.data(), 3 * sizeof(float), places.size() / 3, part.ball.middle);
            m_terrainParts.push_back(part);
        }
}

uint64_t cSceneObjects::PlacePoints(const cScene &scene, const sSceneVertices &vertices)
{
    cMemoryVertexBuffer &buffer = *vertices.buffer;
    const void *const data = vertices.isCopy ? &scene.m_bytes[vertices.first] : buffer.GetVertexOffset(0);
    const size_t size = GetSize(buffer);
    sBall ball = { {}, -1.0f };
    m_balls.push_back(ball);
    if (size == 0)
        return 0;
    const auto FindIt = [&buffer, data, &ball] {
        ball.radius = FindBall((const unsigned char *)data + buffer.GetVectorOffset(), (size_t)buffer.GetVertexSize(), (size_t)buffer.GetNumVertices(), ball.middle);
    };
    // What may change seldom does. It is sent for one picture each, until it has been the same for some: with many pictures between two steps of the game
    // what moves is the same for a few as well.
    enum { STAYS = 8 };
    sKept &kept = m_keptPoints[vertices.number];
    sKeptBall &known = m_keptBalls[vertices.number];
    const bool isKnown = known.buffer == &buffer && known.revision == vertices.revision;
    if (!isKnown) {
        FindIt();
        known = { &buffer, vertices.revision, ball, 0 };
    }
    m_balls.back() = known.ball;
    if (kept.part.block >= 0 && kept.revision == vertices.revision)
        return GetAddress(kept.part);
    if (!buffer.m_modifiable || ++known.times >= STAYS) {
        KeepAnew(kept, vertices.revision, data, size);
        if (kept.part.block >= 0)
            return GetAddress(kept.part);
    }
    Retire(kept.part);
    sCardPlace place = {};
    void *const room = Take(size, 16, place);
    if (room == 0)
        return 0;
    memcpy(room, data, size);
    return place.address;
}

cSceneObjects::sOrder cSceneObjects::PlaceOrder(const cScene &scene, const sSceneIndices &indices)
{
    const cMemoryPrimitiveBuffer &buffer = *indices.buffer;
    sKept &kept = m_keptOrders[indices.number];
    if (kept.part.block < 0 || kept.revision != indices.revision) {
        MakeList(buffer.GetType(), indices.isCopy ? &scene.m_order[indices.first] : buffer.GetIndices(), (size_t)buffer.GetNumIndices());
        KeepAnew(kept, indices.revision, m_list.data(), m_list.size() * sizeof(m_list[0]));
    }
    if (kept.part.block < 0)
        return { 0, 0, 0 };
    return { GetBuffer(kept.part), (uint32_t)(kept.part.offset / sizeof(unsigned short)), GetAddress(kept.part) };
}

// ---- a scene

template <class T> uint64_t cSceneObjects::Send(const cSystemVector<T> &table)
{
    sCardPlace place = {};
    if (table.empty())
        return 0;
    void *const room = Take(table.size() * sizeof(T), 16, place);
    if (room == 0)
        return 0;
    memcpy(room, table.data(), table.size() * sizeof(T));
    return place.address;
}

static void CopyRows(float (&to)[4][3], const sMatrix4 &from)
{
    for (int row = 0; row < 4; row++)
        for (int i = 0; i < 3; i++)
            to[row][i] = from.m[row][i];
}

void cSceneObjects::FindEye(const sMatrix4 &view, float (&eye)[3])
{
    const float (&m)[4][4] = view.m;
    float across[3][3], size = 0.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            const int i1 = (i + 1) % 3, i2 = (i + 2) % 3, j1 = (j + 1) % 3, j2 = (j + 2) % 3;
            across[i][j] = m[i1][j1] * m[i2][j2] - m[i1][j2] * m[i2][j1];
        }
    for (int j = 0; j < 3; j++)
        size += m[0][j] * across[0][j];
    for (int i = 0; i < 3; i++)
        eye[i] = size == 0.0f ? 0.0f : -(m[3][0] * across[i][0] + m[3][1] * across[i][1] + m[3][2] * across[i][2]) / size;
}

uint32_t cSceneObjects::AddMaterial(const sCardMaterial &material)
{
    if (m_materials.empty() || memcmp(&m_materials.back(), &material, sizeof(material)) != 0)
        m_materials.push_back(material);
    return (uint32_t)m_materials.size() - 1;
}

static uint32_t GetSampler(const sSceneTexture &texture) { return (uint32_t)(texture.down * 3 + texture.right); }

// See sMaterial::darkens in scene.glsl.
static uint32_t Darkens(const sDrawState &state)
{
    return !state.blend || state.blendThere != BLEND_NOT_SOURCE_ALPHA ? 0u : state.blendSource == BLEND_ZERO ? 2u : state.blendSource == BLEND_SOURCE_ALPHA ? 1u : 0u;
}

// See sMaterial::haze in scene.glsl.
static uint32_t GetHaze(const sSceneItem &item)
{
    const sDrawState &state = item.state;
    if (item.layer == SCENE_SKY)
        return 0;
    if (!state.blend)
        return 1;
    if (state.blendSource == BLEND_ZERO && state.blendThere == BLEND_NOT_SOURCE_ALPHA)
        return 3;
    if (state.blendSource == BLEND_ZERO && state.blendThere == BLEND_SOURCE_COLOUR)
        return 4;
    return state.blendThere == BLEND_ONE || state.blendThere == BLEND_NOT_SOURCE_COLOUR ? 2 : 1;
}

// What is added to the picture is light, like a flame, and has no surface.
static bool Adds(const sDrawState &state) { return state.blend && state.blendThere == BLEND_ONE; }

// Something shiny is drawn a second time, with its surroundings on it, and that is added. Rays find the surroundings themselves.
static bool IsCoat(const sSceneItem &item, const sSceneModel &model)
{
    return Adds(item.state) && item.layer != SCENE_SKY && (model.draw.shader & MODEL_SECOND) && model.draw.secondIsCube && model.draw.combine == 3;
}

void cSceneObjects::FindCoats(const cScene &scene)
{
    for (const sSceneItem &item : scene.m_items)
        if (item.kind == SCENE_MODEL) {
            const sSceneModel &model = scene.m_models[(size_t)item.number];
            if (IsCoat(item, model))
                m_coats.push_back({ model.points, model.order, model.count });
        }
}

// See sMaterial::blend in scene.glsl.
static uint32_t GetBlend(const sDrawState &state)
{
    return !state.blend ? 0u : 64u | (uint32_t)state.blendSource | (uint32_t)state.blendThere << 3;
}

bool cSceneObjects::HasProbes(int camera) const { return GetRayCamera(camera) && (m_cameras[(size_t)camera].probes[0] | m_cameras[(size_t)camera].probes[1]) != 0; }

int cSceneObjects::GetRayCamera(int camera) const { return camera < 0 || (size_t)camera >= m_rayCameras.size() ? 0 : m_rayCameras[(size_t)camera]; }

// A sign for the player, like the arrow that shows the way: nothing in the world hides it, not even a hill.
static bool IsSign(const sSceneItem &item) { return item.kind == SCENE_MODEL && item.layer != SCENE_SKY && item.state.depthTest && item.state.depthAlways && !item.state.depthWrite; }

static const float MENU_ROUGHNESS = 0.5f;

// Matt things have a shorter shader. The sky has no surface either.
static bool Shines(const sSceneItem &item, const sSceneModel &model)
{
    const sVector4 &shine = model.material.specular;
    return shine.w > 0.0f && shine.x + shine.y + shine.z > 0.1f && !Adds(item.state) && item.layer != SCENE_SKY;
}

// What mirrors, as paths of light see it: all that shone in 2001, and smoother what had its surroundings painted on it.
void cSceneObjects::FindPolish(const sSceneItem &item, const sSceneModel &model, sCardMaterial &material) const
{
    const float SMOOTH = 0.1f, PLASTIC = 0.045f, WATER = 0.02f;
    if (model.lights < 0 || item.layer == SCENE_SKY || Adds(item.state))
        return;
    if (model.draw.combine == 5) {              // only water is mixed with a picture of the sky
        material.polish = 1.0f - SMOOTH;
        material.straight = WATER;
        return;
    }
    const bool hasCoat = std::any_of(m_coats.begin(), m_coats.end(), [&model](const sCoat &coat) { return coat.points == model.points && coat.order == model.order && coat.count == model.count; });
    if (!hasCoat && !Shines(item, model) && !(material.polishes[0] > 0.0f && !item.state.blend))
        return;
    material.polish = 1.0f - (hasCoat ? std::min(material.roughness, SMOOTH) : material.roughness);
    material.straight = PLASTIC;
}

uint32_t cSceneObjects::AddModelMaterial(const sSceneItem &item, const sSceneModel &model)
{
    const sModelDraw &draw = model.draw;
    sCardMaterial material = {};
    const sSceneTexture &first = item.textures[0], &second = item.textures[draw.secondIsCube ? 2 : 1];
    material.material = model.material;
    if (draw.secondFrom)
        CopyRows(material.secondTransform, draw.secondTransform);
    material.alpha = model.materialAlpha;
    material.leastAlpha = (draw.shader & MODEL_HOLES) ? item.leastAlpha : 0.0f;
    material.combine = (uint32_t)draw.combine;
    material.picture = (uint32_t)GetPicture(first.number, 0);
    material.pictureSampler = GetSampler(first);
    if (draw.shader & MODEL_SECOND) {
        material.secondFrom = (uint32_t)draw.secondFrom;
        material.secondIsCube = draw.secondIsCube ? 1 : 0;
        material.second = (uint32_t)GetPicture(second.number, draw.secondIsCube);
        material.secondSampler = GetSampler(second);
    }
    material.darkens = Darkens(item.state);
    material.haze = GetHaze(item);
    const sSurface surface = first.number >= 0 ? (*m_surfaces)[(size_t)first.number] : PLAIN_SURFACE;
    sVector4 &diffuse = material.material.diffuse;
    if (model.material.glow.w != 0.0f && model.lights >= 0) {       // somebody painted light into the vertices
        material.sun = 1;
        if (model.material.ambient.w == 0.0f && diffuse.x == 0.0f && diffuse.y == 0.0f && diffuse.z == 0.0f) {
            material.sun = 2;                                       // all of it. Lamps still shine on it
            diffuse.x = diffuse.y = diffuse.z = 1.0f;
        }
    }
    if (item.layer == SCENE_SKY)
        material.sun = 3;
    material.isClear = item.state.blend && item.state.blendSource == BLEND_SOURCE_ALPHA;
    material.roughness = surface.roughness >= 0.0f ? surface.roughness : GetRoughness(model.material.specular.w);
    // In the car builder both the light and the camera look straight down: a bright, small highlight made all of the car white, and its studs were lost.
    if (m_isMenu)
        material.roughness = std::max(material.roughness, MENU_ROUGHNESS);
    material.metal = surface.metal;
    material.clears[0] = surface.clear;
    const int bumps = model.bumps >= 0 ? GetPicture(model.bumps, 0) : GetWhite();
    material.bumpPicture = bumps == GetWhite() ? (uint32_t)NOTHING : (uint32_t)bumps;
    const float high = m_shapes ? std::max(surface.bump, surface.relief) : surface.bump;
    material.heights[0] = model.draw.combine == COMBINE_PLAIN && high > 0.0f && !(m_shapes && surface.shape == SHAPE_FLAT) ? bumps == GetWhite() ? high : 1.0f : 0.0f;
    material.shape[0] = surface.columns;
    material.shape[1] = surface.rows;
    material.shape[2] = surface.start;
    material.polishes[0] = surface.clear > 0.0f && surface.roughness >= 0.0f ? 1.0f - surface.roughness : 0.0f;
    material.shines = Adds(item.state) ? -surface.glow : surface.glow;
    material.blend = GetBlend(item.state);
    material.bias = (float)item.state.depthBias / 65536.0f;
    if (m_rays || m_mirrors)
        FindPolish(item, model, material);
    return AddMaterial(material);
}

// Without what makes no difference, so that more can be drawn at once.
static sDrawState Simplify(sDrawState state)
{
    if (!state.depthTest)
        state.depthAlways = state.depthWrite = state.depthBias = 0;
    if (!state.colourWrite)
        state.blend = 0;
    if (!state.blend)
        state.blendSource = state.blendThere = 0;
    if (!state.cull)
        state.cullFront = 0;
    if (!state.stencil) {
        state.stencilTest = state.stencilValue = 0;
        memset(state.stencilOps, 0, sizeof(state.stencilOps));
    }
    return state;
}

int cSceneObjects::FindBuffer(uint64_t indices)
{
    size_t buffer = 0;
    while (buffer < m_buffers.size() && m_buffers[buffer] != indices)
        buffer++;
    if (buffer == m_buffers.size())
        m_buffers.push_back(indices);
    return (int)buffer;
}

// `object` still needs its world and camera. Of `look` only ground, shape and holes count.
bool cSceneObjects::IsLeftOut(const sSceneItem &item, int over) const
{
    if (over || m_only < SOLID_ONLY || !GetRayCamera(item.camera))
        return false;
    return m_only == NO_WORLD || (item.layer != SCENE_SKY && (item.state.blend || !item.state.depthWrite));
}

void cSceneObjects::AddDraw(const sSceneItem &item, int over, const sCardObject &object, sLook look, uint64_t indices, uint32_t first, uint32_t count)
{
    if (IsLeftOut(item, over)) {
        m_objects.push_back(object);            // so that the others keep their numbers
        return;
    }
    sWay way = {};
    way.state = Simplify(item.state);
    // It is close to the camera, which the passes after this one have to know.
    if (IsSign(item) && !over && m_only == EVERYTHING)
        way.state.depthWrite = 1;
    way.camera = item.camera;
    way.sky = item.layer == SCENE_SKY;
    way.moves = object.moved != NOTHING;
    way.buffer = FindBuffer(indices);
    way.look = look;
    way.look.over = over;
    way.look.small = !over && m_part < 1.0f;
    way.look.colourWrite = way.state.colourWrite;
    way.look.blend = way.state.blend;
    way.look.blendSource = way.state.blendSource;
    way.look.blendThere = way.state.blendThere;
    size_t number = m_ways.size();
    while (number > 0 && memcmp(&m_ways[number - 1], &way, sizeof(way)) != 0)
        number--;
    if (number == 0) {
        m_ways.push_back(way);
        number = m_ways.size();
    }

    const sDrawState &state = way.state;
    const bool stays = over || !state.depthWrite || state.depthAlways || state.blend || !state.colourWrite || state.stencil;
    if (stays)
        SortDraws();
    m_draws.push_back({ (int)number - 1, (uint32_t)m_objects.size(), first, count, !stays && look.bumps > 1 });
    if (stays)
        m_firstUnsorted++;
    m_objects.push_back(object);
}

void cSceneObjects::SortDraws()
{
    std::sort(m_draws.begin() + (ptrdiff_t)m_firstUnsorted, m_draws.end());
    m_firstUnsorted = m_draws.size();
}

// sLook::effect, as in scene.glsl
enum { PARTICLES = 1, MARKS = 2, MIST = 3, RAIN = 4, LAVA = 5, PORTAL = 6, DROPS = 7 };

static uint32_t At(int offset) { return (uint32_t)offset / 4; }

static void PutAddress(uint32_t (&to)[2], uint64_t address)
{
    to[0] = (uint32_t)address;
    to[1] = (uint32_t)(address >> 32);
}

static const sMatrix4 s_same = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };

static bool IsSun(const cScene &scene, const sShaderLight &light)
{
    if (scene.m_sun < 0 || light.position.w != 0.0f)
        return false;
    const sShaderLight sun = GetShaderLight(scene.m_allLights[(size_t)scene.m_sun].settings, s_same);
    return memcmp(&sun.direction, &light.direction, 3 * sizeof(float)) == 0 && memcmp(&sun.diffuse, &light.diffuse, 3 * sizeof(float)) == 0;
}

// Could a part of the ball be in the picture?
bool cSceneObjects::Sees(int camera, const Vector &middle, float radius) const
{
    const float (&m)[4][4] = m_cameras[(size_t)camera].toPicture;
    for (int side = 0; side < 6; side++) {
        float plane[4];                 // more than 0 inside
        for (int i = 0; i < 4; i++) {
            const float edge = m[i][side / 2];
            plane[i] = side == 4 ? edge : side & 1 ? m[i][3] - edge : m[i][3] + edge;
        }
        const float size = sqrtf(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
        if (plane[0] * middle.x + plane[1] * middle.y + plane[2] * middle.z + plane[3] < -radius * size)
            return false;
    }
    return true;
}

// The original lets at most four lights reach a thing, suns among them, and for the ground the nearest ones to the camera: lamps went on and off
// as one drove by.
size_t cSceneObjects::FindLights(const cScene &scene, int chosen, int camera, const sBall *ball, bool isSign)
{
    uint64_t lamps = 0;
    for (size_t i = 0; m_throwsShadows && i < scene.m_allLights.size() && i < 64; i++) {
        const sLightSettings &light = scene.m_allLights[i].settings;
        if (isSign && scene.m_allLights[i].number > cBasicRenderer::MAX_LIGHTS)        // see cShaderRenderer::AddOwnLamps
            continue;
        if (light.type == LIGHT_DIRECTIONAL || (light.diffuse.r == 0.0f && light.diffuse.g == 0.0f && light.diffuse.b == 0.0f && light.ambient.r == 0.0f &&
                                                light.ambient.g == 0.0f && light.ambient.b == 0.0f))
            continue;
        if (ball != 0) {
            const float x = light.position.x - ball->middle[0], y = light.position.y - ball->middle[1], z = light.position.z - ball->middle[2];
            const float reach = light.range + ball->radius;
            if (x * x + y * y + z * z >= reach * reach)
                continue;
        } else if (!Sees(camera, light.position, light.range)) {
            continue;
        }
        lamps |= (uint64_t)1 << i;
    }
    for (size_t i = m_lightSets.size(); i-- > 0;)
        if (m_lightSets[i].chosen == chosen && m_lightSets[i].lamps == lamps)
            return i;
    sLightSet set = { chosen, lamps, (uint32_t)m_lights.size(), 0 };
    const size_t count = chosen < 0 ? scene.m_allLights.size() : (size_t)scene.m_lights[(size_t)chosen].count;
    for (size_t i = 0; i < count; i++) {
        const sLightSettings &light = chosen < 0 ? scene.m_allLights[i].settings : scene.m_lights[(size_t)chosen].lights[i];
        if ((m_throwsShadows || chosen < 0) && light.type != LIGHT_DIRECTIONAL)
            continue;
        m_lights.push_back(GetShaderLight(light, s_same));
        m_lights.back().cone.w = m_throwsShadows && IsSun(scene, m_lights.back()) ? 1.0f : 0.0f;
    }
    for (size_t i = 0; i < 64; i++)
        if (lamps >> i & 1) {
            m_lights.push_back(GetShaderLight(scene.m_allLights[i].settings, s_same));
            m_lights.back().cone.w = (float)(i + 2);
        }
    set.count = (int32_t)(m_lights.size() - set.first);
    m_lightSets.push_back(set);
    return m_lightSets.size() - 1;
}

// Does the lamp reach it that throws shadows for this camera?
bool cSceneObjects::IsByLamp(const sLightSet &set, int camera) const
{
    const float lamp = m_cameras[(size_t)camera].lamp;
    return lamp != 0.0f && (set.lamps >> ((unsigned)lamp - 2) & 1) != 0;
}

// Moves the ball around a model to where it is in the world.
static void MoveBall(const float (&world)[4][3], const float (&middle)[3], float radius, float (&newMiddle)[3], float &newRadius)
{
    float most = 0.0f;
    for (int i = 0; i < 3; i++) {
        const float (&row)[3] = world[i];
        most = std::max(most, row[0] * row[0] + row[1] * row[1] + row[2] * row[2]);
        newMiddle[i] = middle[0] * world[0][i] + middle[1] * world[1][i] + middle[2] * world[2][i] + world[3][i];
    }
    newRadius = radius * sqrtf(most);
}

bool cSceneObjects::ReachesTile(const sBall &ball) const
{
    for (size_t i = m_firstTile; i < m_sun->m_tiles.size(); i++)
        if (cSunShadows::Reaches(m_sun->m_tiles[i], ball.middle, ball.radius))
            return true;
    return false;
}

// Most things in a scene are not seen, and most of those throw no shadow that is seen either. This finds them before anything is made for them. `ball` is set for the others,
// if its radius is not less than 0.
bool cSceneObjects::IsForNothing(const cScene &scene, const sSceneItem &item, const sSceneModel &model, sBall &ball) const
{
    if (item.layer != SCENE_UNSEEN || m_rays)
        return false;
    const sBall &own = m_balls[model.points];
    if (!m_throwsShadows || model.lights < 0 || own.radius < 0.0f)
        return true;
    float world[4][3];
    CopyRows(world, scene.m_worlds[(size_t)item.world]);
    MoveBall(world, own.middle, own.radius, ball.middle, ball.radius);
    return !ReachesTile(ball);
}

// Does the model throw a shadow into one of the tiles? Then it is the next one in m_objects, whether it is seen or not. Glass, light and what lies over
// the world do not.
int cSceneObjects::AddCaster(const sSceneItem &item, const sSceneModel &model, const sCardObject &object, const sLook &look, const sOrder &order, uint32_t count, const sBall &known)
{
    const sDrawState &state = item.state;
    if ((item.layer != SCENE_WORLD && item.layer != SCENE_UNSEEN) || model.lights < 0 || look.shape != TRIANGLES || state.blend || !state.depthWrite ||
        !state.depthTest || !state.colourWrite)
        return 0;
    const sBall &ball = m_balls[model.points];
    if (ball.radius < 0.0f)
        return 0;
    sCaster caster = { 0, look.holes, 0, (uint32_t)m_objects.size(), order.first, count, known, ALL_TILES };
    if (known.radius < 0.0f) {
        MoveBall(object.world, ball.middle, ball.radius, caster.ball.middle, caster.ball.radius);
        if (!ReachesTile(caster.ball))
            return 0;
    }
    caster.buffer = FindBuffer(order.buffer);
    m_casters.push_back(caster);
    return 1;
}

cSceneObjects::sCardObject cSceneObjects::GetWholeTerrain(const cScene &scene) const
{
    sCardObject object = {};
    object.moved = NOTHING;
    for (const sSceneItem &item : scene.m_items)
        if (item.kind == SCENE_TERRAIN) {
            CopyRows(object.world, scene.m_worlds[(size_t)item.world]);
            break;
        }
    PutAddress(object.points, GetAddress(m_terrain));
    object.size = sizeof(sTerrainPoint) / 4;
    object.position = offsetof(sTerrainPoint, position) / 4;
    object.normal = object.colour = object.place = NOTHING;
    object.numLights = -1;
    return object;
}

int cSceneObjects::AddForRays(const cScene &scene, const sSceneItem &item, const sSceneModel &model, const sCardObject &object, const sLook &look, const sOrder &order, uint32_t count)
{
    const sDrawState &state = item.state;
    const bool sky = item.layer == SCENE_SKY;
    if ((item.layer != SCENE_WORLD && item.layer != SCENE_UNSEEN && !sky) || m_numRayCameras == 0 || look.shape != TRIANGLES || (!state.depthTest && !sky) || !state.colourWrite ||
        (item.layer != SCENE_UNSEEN && !GetRayCamera(item.camera)) || IsCoat(item, model) || IsSign(item))
        return 0;
    if (sky) {
        if ((m_only != NO_WORLD && !m_probesNeedSky) || (m_skyCamera >= 0 && m_skyCamera != item.camera))
            return 0;
        m_skyCamera = item.camera;
    }
    if (m_numRayCameras > 1) {          // each camera has drawn it
        int &first = m_rayFirst[model.points % 1024];
        for (int i = first; i >= 0; i = m_rayKeys[(size_t)i].next) {
            const sRayKey &other = m_rayKeys[(size_t)i];
            if (other.camera != item.camera && other.object == model.object && other.points == model.points && other.order == model.order && other.source == model.source &&
                other.count == model.count && memcmp(other.world, object.world, sizeof(other.world)) == 0)
                return 0;
        }
        sRayKey key = { model.object, model.points, model.order, {}, model.source, model.count, item.camera, first };
        memcpy(key.world, object.world, sizeof(key.world));
        first = (int)m_rayKeys.size();
        m_rayKeys.push_back(key);
    }
    const sSceneVertices &vertices = scene.m_vertices[model.points];
    const sSceneIndices &indices = scene.m_indices[model.order];
    cMemoryVertexBuffer &buffer = *vertices.buffer;
    sRayMesh mesh = { vertices.number, indices.number, vertices.revision, indices.revision, count, m_points[model.points] + (uint64_t)buffer.GetVectorOffset(), order.address,
                            (uint32_t)buffer.GetVertexSize(), (uint32_t)buffer.GetNumVertices(), VK_INDEX_TYPE_UINT16, 0, 0, 0, state.blend, 0, 0 };
    if (m_rays->Lacks(mesh)) {
        const char *const points = vertices.isCopy ? reinterpret_cast<const char *>(&scene.m_bytes[vertices.first]) : buffer.GetVertexOffset(0);
        m_rayCorners.resize((size_t)buffer.GetNumVertices() * 3);
        for (size_t i = 0; i < (size_t)buffer.GetNumVertices(); i++)
            memcpy(&m_rayCorners[i * 3], points + i * (size_t)buffer.GetVertexSize() + (size_t)buffer.GetVectorOffset(), 3 * sizeof(float));
        const cMemoryPrimitiveBuffer &list = *indices.buffer;
        MakeList(list.GetType(), indices.isCopy ? &scene.m_order[indices.first] : list.GetIndices(), (size_t)list.GetNumIndices());
        m_rayTriangles.assign(m_list.begin(), m_list.begin() + (ptrdiff_t)std::min<size_t>(count, m_list.size()));
        m_rayTriangles.resize(count, 0);
        for (uint32_t &corner : m_rayTriangles)         // no point of another thing
            corner = std::min(corner, mesh.numPoints - 1);
        mesh.corners = m_rayCorners.data();
        mesh.triangles = m_rayTriangles.data();
    }
    m_rays->Add(mesh, object.world, (uint32_t)m_objects.size(), sky ? RAY_SKY : state.blend || !state.depthWrite ? RAY_CLEAR : look.holes ? RAY_HOLES : RAY_SOLID,
                !state.cull ? RAY_BOTH_SIDES : state.cullFront ? RAY_BACK : RAY_FRONT);
    return 1;
}

void cSceneObjects::AddTerrainForRays(const cScene &scene)
{
    static_assert((int)cVulkanRays::MAX_MESHES - 1 > (int)cBasicRenderer::MAX_BUFFERS, "the last number is that of the terrain, and the one before that of all that is flat");
    if (m_terrain.block < 0 || m_terrainList.block < 0 || m_terrainListCount == 0 || scene.m_terrains.empty())
        return;
    sCardObject object = GetWholeTerrain(scene);
    object.normal = offsetof(sTerrainPoint, normal) / 4;
    object.colour = offsetof(sTerrainPoint, weights) / 4;
    object.place = offsetof(sTerrainPoint, uv) / 4;
    const sRayMesh mesh = { cVulkanRays::MAX_MESHES - 1, 0, m_terrainNumber, 0, m_terrainListCount, GetAddress(m_terrain) + offsetof(sTerrainPoint, position),
                            GetAddress(m_terrainList), (uint32_t)sizeof(sTerrainPoint), (uint32_t)(m_terrainPlaces.size() / 3), VK_INDEX_TYPE_UINT32,
                            m_terrainListParts.data(), m_terrainListParts.size(), 0, 0, m_terrainPlaces.data(), m_terrainCorners.data() };
    m_rays->Add(mesh, object.world, (uint32_t)m_objects.size(), RAY_SOLID, RAY_BOTH_SIDES);
    sCardMaterial material = {};
    material.material = scene.m_terrains[0].material;
    material.roughness = 1.0f;
    for (size_t i = 0; i < m_terrainListParts.size(); i++) {
        material.numLayers = 0;
        for (size_t layer = 0; layer < 4; layer++) {
            const int texture = i * 4 + layer < m_terrainTextures.size() ? m_terrainTextures[i * 4 + layer] : -2;       // -2: it has no more of them
            material.layers[layer] = (uint32_t)GetPicture(texture, 0);
            material.numLayers += texture > -2 ? 1 : 0;
        }
        object.material = AddMaterial(material);
        m_objects.push_back(object);
    }
}

// Smoke, sparks and the like: a mesh for each camera, as they turn to it, with the triangles of all of them. Particles have places on the screen; they are put back to where they are in the
// world, along the rays of their camera.
void cSceneObjects::AddFlatsForRays(const cScene &scene, const sWorldViews &views)
{
    m_flatPoints.clear();
    for (const sRayFlat &flat : m_rayFlats) {
        const sFlatVertex *const vertices = &scene.m_flatVertices[flat.first];
        const sScreenRays &rays = views.rays[(size_t)GetRayCamera(flat.camera) - 1];
        const cRect &area = scene.m_cameras[(size_t)flat.camera].area;
        const float (&eye)[3] = m_cameras[(size_t)flat.camera].eye;
        for (int i = 0; i < flat.count; i++) {
            sFlatVertex vertex = vertices[i];
            float place[3];
            if (flat.world < 0) {
                const float right = (vertex.x - (float)area.x) * 2.0f / (float)area.w - 1.0f, down = (vertex.y - (float)area.y) * 2.0f / (float)area.h - 1.0f;
                const float far = 1.0f / (rays.nearness[0] * vertex.z + rays.nearness[1]);
                for (int k = 0; k < 3; k++)
                    place[k] = eye[k] + far * (rays.middle[k] + rays.right[k] * right + rays.down[k] * down);
            } else {
                const float (&m)[4][4] = scene.m_worlds[(size_t)flat.world].m;
                for (int k = 0; k < 3; k++)
                    place[k] = vertex.x * m[0][k] + vertex.y * m[1][k] + vertex.z * m[2][k] + m[3][k];
            }
            vertex.x = place[0];
            vertex.y = place[1];
            vertex.z = place[2];
            m_flatPoints.push_back(vertex);
        }
    }
    const uint64_t points = Send(m_flatPoints);
    if (points == 0)
        return;
    for (int camera = 1; camera <= m_numRayCameras && camera <= MOST_RAY_CAMERAS; camera++) {
        m_flatList.clear();
        m_flatObjects.clear();
        uint32_t first = 0;
        const uint32_t start = (uint32_t)m_objects.size();
        for (const sRayFlat &flat : m_rayFlats) {
            if (GetRayCamera(flat.camera) == camera) {
                for (uint32_t i = 0; i + 2 < (uint32_t)flat.count; i++) {
                    for (uint32_t k = 0; k < 3; k++)
                        m_flatList.push_back(first + i + k);
                    m_flatObjects.push_back((uint32_t)m_objects.size());
                }
                sCardObject object = m_objects[flat.object];
                CopyRows(object.world, s_same);
                PutAddress(object.points, points);
                m_objects.push_back(object);
            }
            first += (uint32_t)flat.count;
        }
        if (m_flatObjects.empty())
            continue;
        size_t room = 64;                       // in steps, as another size needs another structure. The rest has no area
        while (room < m_flatObjects.size())
            room *= 2;
        m_flatList.resize(room * 3, 0);
        m_flatList.insert(m_flatList.end(), m_flatObjects.begin(), m_flatObjects.end());
        const uint64_t list = Send(m_flatList);
        if (list == 0)
            return;
        m_flatNumber++;
        const sRayMesh mesh = { cVulkanRays::MAX_MESHES - 2, (size_t)camera, m_flatNumber, m_flatNumber, (uint32_t)room * 3, points + offsetof(sFlatVertex, x), list,
                                (uint32_t)sizeof(sFlatVertex), (uint32_t)m_flatPoints.size(), VK_INDEX_TYPE_UINT32, 0, 0, (uint32_t)room * 3, 1, 0, 0 };
        m_rays->Add(mesh, m_objects[start].world, start, (eRayKind)(RAY_FLAT << (camera - 1)), RAY_BOTH_SIDES);
    }
}

void cSceneObjects::AddTerrainCasters(const cScene &scene)
{
    if (m_terrainParts.empty() || m_wholeTerrain.block < 0 || m_terrain.block < 0 || scene.m_terrains.empty())
        return;
    const sCardObject object = GetWholeTerrain(scene);
    // At the foot of a hill the ground with fewer triangles lies above the real one, which would be in its shadow. So it is put as much lower as it may be wrong.
    sCardObject coarse = object;
    coarse.world[3][1] -= COARSE_GROUND;
    const uint32_t number = (uint32_t)m_objects.size();
    const uint64_t indices = GetBuffer(m_wholeTerrain);
    const int buffer = FindBuffer(indices);
    const uint32_t first = (uint32_t)(m_wholeTerrain.offset / sizeof(unsigned int));
    for (const sTerrainPart &part : m_terrainParts) {
        if (part.ball.radius < 0.0f)
            continue;
        const bool isCoarse = part.tiles == WIDE_TILES;
        sCaster caster = { 1, 0, buffer, number + (isCoarse ? 1 : 0), first + part.first, part.count, part.ball, part.tiles };
        for (int i = 0; i < 3; i++)         // it is moved, but never turned
            caster.ball.middle[i] += (isCoarse ? coarse : object).world[3][i];
        m_casters.push_back(caster);
    }
    m_objects.push_back(object);
    m_objects.push_back(coarse);
}

// Only what hides everything behind it: the others are seen together with that, and it decides.
uint32_t cSceneObjects::AddMove(const cScene &scene, const sSceneItem &item, const sSceneModel &model)
{
    const sDrawState &state = item.state;
    if (m_cameras[(size_t)item.camera].movement == NOTHING || state.blend || state.stencil || state.depthAlways || !state.depthTest || !state.depthWrite || !state.colourWrite)
        return NOTHING;
    const sMatrix4 &world = scene.m_worlds[(size_t)item.world], &old = model.worldBefore < 0 ? world : m_before->m_worlds[(size_t)model.worldBefore];
    if (model.worldBefore >= 0 && model.pointsBefore < 0 && memcmp(&old, &world, sizeof(world)) == 0)
        return NOTHING;
    uint64_t points = m_points[model.points];
    if (model.pointsBefore >= 0) {
        uint64_t &sent = m_pointsBefore[(size_t)model.pointsBefore];
        if (sent == 0) {
            const size_t size = GetSize(*scene.m_vertices[model.points].buffer);
            sCardPlace place = {};
            void *const room = Take(size, 16, place);
            if (room == 0)
                return NOTHING;
            memcpy(room, &m_before->m_bytes[m_before->m_vertices[(size_t)model.pointsBefore].first], size);
            sent = place.address;
        }
        points = sent;
    }
    sCardMove move = {};
    CopyRows(move.world, old);
    PutAddress(move.points, points);
    move.isNew = model.worldBefore < 0;
    m_moves.push_back(move);
    return (uint32_t)m_moves.size() - 1;
}

// The marks of tyres: only their texture says what they are (MaterialRules.cpp). They take their colour away from what is below.
static bool IsMark(const sSceneItem &item, const sSceneModel &model, const cSystemVector<sSurface> &surfaces)
{
    const int texture = item.textures[0].number;
    return model.lights < 0 && item.layer == SCENE_WORLD && item.state.blend && item.state.blendSource == BLEND_ZERO && item.state.blendThere == BLEND_NOT_SOURCE_COLOUR && texture >= 0 &&
           surfaces[(size_t)texture].roughness >= 0.0f;
}

void cSceneObjects::AddModel(const cScene &scene, const sSceneItem &item, int over)
{
    const sSceneModel &model = scene.m_models[(size_t)item.number];
    sBall moved = { {}, -1.0f };
    if (IsForNothing(scene, item, model, moved))
        return;
    cMemoryVertexBuffer &buffer = *scene.m_vertices[model.points].buffer;
    const uint64_t points = m_points[model.points];
    sOrder order = m_orders[model.order];
    const ePrimitiveType type = scene.m_indices[model.order].buffer->GetType();
    const int flags = buffer.GetFlags(), numCoordinates = (flags & 8) ? buffer.GetNumTextureCoords() : 0;
    sLook look = {};
    look.holes = (model.draw.shader & MODEL_HOLES) != 0;
    look.shape = type == PRIMITIVE_TYPE_5 ? POINTS : type == PRIMITIVE_TYPE_3 || type == PRIMITIVE_TYPE_4 ? LINES : TRIANGLES;
    uint32_t count = GetListCount(type, model.count);
    if (model.lines >= 0) {
        const size_t size = (size_t)model.count * sizeof(unsigned short);
        sCardPlace place = {};
        void *const room = Take(size, 16, place);
        if (room == 0)
            return;
        memcpy(room, &scene.m_lines[(size_t)model.lines], size);
        order = { place.buffer, (uint32_t)(place.offset / sizeof(unsigned short)), 0 };
        count = (uint32_t)model.count;
        look.shape = LINES;
    }
    if (points == 0 || order.buffer == 0 || count == 0)
        return;
    sCardObject object = {};
    object.moved = NOTHING;
    CopyRows(object.world, scene.m_worlds[(size_t)item.world]);
    if (m_only == NO_WORLD && item.layer == SCENE_SKY && GetRayCamera(item.camera))
        for (int i = 0; i < 3; i++)             // RAY_SKY
            object.world[3][i] -= m_cameras[(size_t)item.camera].eye[i];
    PutAddress(object.points, points);
    object.size = At(buffer.GetVertexSize());
    object.position = At(buffer.GetVectorOffset());
    object.normal = (flags & 2) ? At(buffer.GetNormalOffset()) : NOTHING;
    object.colour = (flags & 0x14) ? At(buffer.GetColourOffset()) : NOTHING;
    object.place = model.draw.coordinates < numCoordinates ? At(buffer.GetTextureCoordsOffset()) + 2 * (uint32_t)model.draw.coordinates : NOTHING;
    object.camera = (uint32_t)item.camera;
    object.numLights = -1;
    if (model.lights >= 0 && item.layer != SCENE_UNSEEN) {
        const sBall &own = m_balls[model.points];
        sBall ball = {};
        MoveBall(object.world, own.middle, own.radius, ball.middle, ball.radius);
        const sLightSet &set = m_lightSets[FindLights(scene, model.lights, item.camera, own.radius < 0.0f ? 0 : &ball, IsSign(item))];
        object.firstLight = set.first;
        object.numLights = set.count;
        look.byLamp = !over && IsByLamp(set, item.camera);
    }
    look.shines = !over && object.numLights >= 0 && Shines(item, model);
    const int throws = m_throwsShadows && AddCaster(item, model, object, look, order, count, moved);
    const int followed = m_rays && AddForRays(scene, item, model, object, look, order, count);
    if (item.layer != SCENE_UNSEEN || followed || (throws && look.holes))       // else nobody asks for it
        object.material = AddModelMaterial(item, model);
    if (item.layer == SCENE_UNSEEN) {
        if (throws || followed)
            m_objects.push_back(object);
        return;
    }
    if (!over && (m_only != EVERYTHING || m_mirrors) && GetRayCamera(item.camera) && IsCoat(item, model)) {
        m_objects.push_back(object);
        return;
    }
    // A portal shows its track.
    const int liquid = item.textures[0].number >= 0 ? (*m_surfaces)[(size_t)item.textures[0].number].liquid : LIQUID_NONE;
    sSceneItem added;
    const sSceneItem *drawn = &item;
    if (m_water && liquid != LIQUID_PORTAL && !over && buffer.m_isWater && GetRayCamera(item.camera) && item.state.blend && m_materials[object.material].shines == 0.0f) {
        look.water = 1;
        look.shines = 0;
        const sSurface surface = item.textures[0].number >= 0 ? (*m_surfaces)[(size_t)item.textures[0].number] : PLAIN_SURFACE;
        sCardMaterial &material = m_materials[object.material];
        for (int i = 0; i < 3; i++) {
            material.shallow[i] = ToLinear(surface.shallow[i]);
            material.deep[i] = ToLinear(surface.deep[i]);
        }
        if (Adds(item.state)) {                 // the rivers of Dino Island, which were only light on their ground
            added = item;
            added.state.blendSource = BLEND_SOURCE_ALPHA;
            added.state.blendThere = BLEND_NOT_SOURCE_ALPHA;
            drawn = &added;
            material.haze = GetHaze(added);
            material.alpha = 1.0f;
            material.material.ambient = material.material.diffuse = { 1.0f, 1.0f, 1.0f, 1.0f };     // it was dark, as light is added to light
        }
        material.sight = surface.sight;
        material.foam = surface.foam;
        material.shape[0] = buffer.m_isRiver ? 1.0f : 0.0f;
    }
    if (m_mirrors && !over && !IsSign(item) && GetRayCamera(item.camera) && model.draw.combine != 5 && m_materials[object.material].polish > 0.0f) {
        look.shines = look.mirrors = 1;
        look.rays = m_raysMirror;
    }
    if (m_water && liquid == LIQUID_LAVA && !over && buffer.m_isWater && GetRayCamera(item.camera) && m_materials[object.material].shines != 0.0f) {
        if (Adds(item.state))           // light on top of it, which would only hide the plates
            return;
        look.effect = LAVA;
        look.shines = look.mirrors = look.rays = look.byLamp = 0;
        object.moved = AddMove(scene, item, model);
        AddDraw(item, over, object, look, order.buffer, order.first, count);
        return;
    }
    if (m_portals && liquid == LIQUID_PORTAL && !over && buffer.m_isWater == 2 && GetRayCamera(item.camera) && !Adds(item.state)) {
        look.effect = PORTAL;
        look.shines = look.mirrors = look.rays = look.byLamp = 0;
        m_materials[object.material].shape[0] = buffer.m_waterWidth * 0.5f;
        m_materials[object.material].shape[1] = buffer.m_waterLength * 0.5f;
        object.moved = AddMove(scene, item, model);
        AddDraw(item, over, object, look, order.buffer, order.first, count);
        return;
    }
    if (m_ice && !over && GetRayCamera(item.camera) && !look.water && m_materials[object.material].clears[0] > IS_ICE)
        look.ice = 1;
    if (!over && GetRayCamera(item.camera) && !look.water && m_materials[object.material].heights[0] > 0.0f)
        look.bumps = 1;
    const int shape = item.textures[0].number >= 0 ? (*m_surfaces)[(size_t)item.textures[0].number].shape : SHAPE_NONE;
    if (m_shapes && (shape == SHAPE_BRICK || shape == SHAPE_STUD) && !over && GetRayCamera(item.camera) && !look.water && object.numLights >= 0 && model.draw.combine < 2)
        look.bumps = 1 + shape;         // takes the place of bumps
    look.probed = !over && !look.water && object.numLights >= 0 && m_materials[object.material].sun != 3 && HasProbes(item.camera);
    if (!over)
        object.moved = AddMove(scene, item, model);
    if (m_particles && !over && GetRayCamera(item.camera) && IsMark(item, model, *m_surfaces)) {
        // It takes light away, and now adds some as well: that needs another way to mix the two.
        const sLightSet &set = m_lightSets[FindLights(scene, -1, item.camera, 0, false)];
        object.firstLight = set.first;
        object.numLights = set.count;
        look.effect = MARKS;
        sSceneItem mark = item;
        mark.state.blendSource = BLEND_ONE;
        mark.state.blendThere = BLEND_NOT_SOURCE_ALPHA;
        AddDraw(mark, over, object, look, order.buffer, order.first, count);
        return;
    }
    const int texture = item.textures[0].number;
    look.wet = m_rain && !over && GetRayCamera(item.camera) && !look.shines && !look.water && object.numLights >= 0 && !item.state.blend && texture >= 0 && (*m_surfaces)[(size_t)texture].wet > 0.0f;
    if (m_rain && !over && GetRayCamera(item.camera) && texture >= 0 && (*m_surfaces)[(size_t)texture].mist > 0.0f && item.state.blend && item.state.blendSource == BLEND_ONE &&
        item.state.blendThere == BLEND_NOT_SOURCE_COLOUR) {
        look.effect = RAIN;
        look.shines = look.mirrors = look.rays = look.byLamp = 0;
        sSceneItem drops = item;
        drops.state.blendThere = BLEND_NOT_SOURCE_ALPHA;
        AddDraw(drops, over, object, look, order.buffer, order.first, count);
        return;
    }
    AddDraw(*drawn, over, object, look, order.buffer, order.first, count);
}

void cSceneObjects::AddTerrain(const cScene &scene, const sSceneItem &item, int over)
{
    const sSceneTerrain &terrain = scene.m_terrains[(size_t)item.number];
    const size_t size = (size_t)terrain.numIndices * sizeof(unsigned int);
    sCardPlace place = {};
    void *const room = m_terrain.block >= 0 && size > 0 ? Take(size, 16, place) : 0;
    if (room == 0)
        return;
    memcpy(room, &scene.m_terrainIndices[terrain.firstIndex], size);
    sCardObject object = {};
    object.moved = NOTHING;
    CopyRows(object.world, scene.m_worlds[(size_t)item.world]);
    PutAddress(object.points, GetAddress(m_terrain));
    object.size = sizeof(sTerrainPoint) / 4;
    object.position = offsetof(sTerrainPoint, position) / 4;
    object.normal = offsetof(sTerrainPoint, normal) / 4;
    object.colour = offsetof(sTerrainPoint, weights) / 4;
    object.place = offsetof(sTerrainPoint, uv) / 4;
    object.camera = (uint32_t)item.camera;
    bool byLamp = false;
    if (terrain.lights >= 0) {
        const sLightSet &set = m_lightSets[FindLights(scene, terrain.lights, item.camera, 0, false)];
        object.firstLight = set.first;
        object.numLights = set.count;
        byLamp = !over && IsByLamp(set, item.camera);
    }
    sCardMaterial material = {};
    material.material = terrain.material;
    material.roughness = 1.0f;
    material.haze = GetHaze(item);
    sLook look = {};
    look.ground = 1;
    look.shape = STRIP;
    look.byLamp = byLamp;
    look.wet = m_rain && !over && GetRayCamera(item.camera);
    for (int i = 0; i < terrain.numStrips; i++) {
        const sTerrainStrip &strip = scene.m_strips[terrain.firstStrip + (size_t)i];
        if (strip.numIndices == 0 || strip.numLayers == 0)
            continue;
        material.numLayers = (uint32_t)strip.numLayers;
        look.mirrors = look.rays = look.ice = look.bumps = 0;
        look.probed = !over && HasProbes(item.camera);
        for (int layer = 0; layer < 4; layer++) {
            const int texture = layer < strip.numLayers ? strip.textures[layer] : -1;
            material.layers[layer] = (uint32_t)GetPicture(texture, 0);
            const sSurface surface = texture >= 0 ? (*m_surfaces)[(size_t)texture] : PLAIN_SURFACE;
            material.heights[layer] = surface.bump;
            look.bumps |= surface.bump > 0.0f && !over && GetRayCamera(item.camera);
            material.clears[layer] = surface.clear;
            material.grounds[layer] = (float)surface.ground;
            look.ice |= m_ice && !over && surface.clear > IS_ICE && GetRayCamera(item.camera);
            material.polishes[layer] = m_mirrors && surface.roughness >= 0.0f ? 1.0f - surface.roughness : 0.0f;
            if (material.polishes[layer] > 0.0f && !over && GetRayCamera(item.camera)) {
                look.mirrors = 1;
                look.rays = m_raysMirror;
            }
        }
        object.material = AddMaterial(material);
        AddDraw(item, over, object, look, place.buffer, (uint32_t)(place.offset / sizeof(unsigned int)) + (uint32_t)strip.first, (uint32_t)strip.numIndices);
    }
}

struct sCardDrop { float from[3], born, speed[3], life, size, floor; uint32_t colour, kind; };        // PlaceDrop in object.vert

static uint32_t MixColour(const float (&a)[3], const float (&b)[3], float part, bool glows)
{
    uint32_t all = glows ? 0u : 0xff000000u;
    for (int i = 0; i < 3; i++)
        all |= (uint32_t)((a[i] + (b[i] - a[i]) * part) * 255.0f + 0.5f) << (16 - 8 * i);
    return all;
}

// Those that are in the air. Where they are is worked out on the graphics card.
void cSceneObjects::AddDrops(const cScene &scene, int camera, float time)
{
    if (time > gSplashes.GetLastEnd())
        return;
    cSystemVector<sCardDrop> drops;
    for (unsigned i = gSplashes.GetBegin(); i < gSplashes.GetEnd(); i++) {
        const sSplashDrop &drop = gSplashes.Get(i);
        if (time - drop.born > drop.life)
            continue;
        if (drop.texture < 0) {
            drops.push_back({ { drop.from.x, drop.from.y, drop.from.z }, drop.born, { drop.speed.x, drop.speed.y, drop.speed.z }, drop.life, drop.size, drop.floor, 0xff000000u | drop.colour, (uint32_t)drop.kind });
            continue;
        }
        const sSurface &surface = (*m_surfaces)[(size_t)drop.texture];
        if ((surface.liquid == LIQUID_PORTAL) != (drop.kind >= SPLASH_SPARK))
            continue;
        if (drop.kind >= SPLASH_SPARK) {        // the shader finds its colour in the picture
            const uint32_t kind = (uint32_t)drop.kind | ((uint32_t)GetPicture(drop.texture, 0) << 4);
            drops.push_back({ { drop.from.x, drop.from.y, drop.from.z }, drop.born, { drop.speed.x, drop.speed.y, drop.speed.z }, drop.life, drop.size, drop.floor, 0xffa0c8ffu, kind });
            continue;
        }
        const bool glows = surface.liquid == LIQUID_LAVA || (surface.liquid == LIQUID_NONE && surface.glow > 0.0f);
        const bool isThick = glows || surface.liquid == LIQUID_SLIME;       // throws few large lumps in place of many small drops
        if (isThick && drop.kind == SPLASH_DROP && i % 2 != 0) {
            if (glows && i % 4 == 1)                // and lava smokes
                drops.push_back({ { drop.from.x, drop.from.y + 0.3f, drop.from.z }, drop.born, { drop.speed.x * 0.25f, 1.5f + drop.speed.y * 0.15f, drop.speed.z * 0.25f }, std::min(drop.life, 1.6f),
                                  drop.size * 9.0f, drop.floor, 0xff2c2522u, SPLASH_DUST });
            continue;
        }
        static const float white[3] = { 1.0f, 1.0f, 1.0f };
        drops.push_back({ { drop.from.x, drop.from.y, drop.from.z }, drop.born, { drop.speed.x, drop.speed.y, drop.speed.z }, drop.life, drop.size * (isThick && drop.kind == SPLASH_DROP ? 1.9f : 1.0f), drop.floor,
                          surface.liquid == LIQUID_SLIME ? MixColour(surface.shallow, surface.deep, 0.3f, false) : MixColour(surface.shallow, white, 0.5f, glows), (uint32_t)drop.kind });
    }
    const uint64_t points = drops.empty() ? 0 : Send(drops);
    if (points == 0)
        return;
    sSceneItem item = {};
    item.kind = SCENE_FLAT;
    item.layer = SCENE_PARTICLES;
    item.camera = camera;
    item.world = -1;
    item.state.depthTest = item.state.colourWrite = item.state.blend = 1;
    item.state.blendSource = BLEND_SOURCE_ALPHA;
    item.state.blendThere = BLEND_NOT_SOURCE_ALPHA;
    for (sSceneTexture &texture : item.textures)
        texture.number = -1;
    sCardMaterial material = {};
    material.picture = (uint32_t)GetPicture(-1, 0);
    material.haze = 1;
    sCardObject object = {};
    object.moved = object.normal = object.colour = object.place = NOTHING;
    CopyRows(object.world, s_same);
    object.size = sizeof(sCardDrop) / 4;
    object.material = AddMaterial(material);
    object.camera = (uint32_t)camera;
    const sLightSet &set = m_lightSets[FindLights(scene, -1, camera, 0, false)];
    object.firstLight = set.first;
    object.numLights = set.count;
    sLook look = {};
    look.effect = DROPS;
    for (size_t first = 0; first < drops.size(); first += MOST_STRIP / 6) {
        const size_t count = std::min(drops.size() - first, (size_t)(MOST_STRIP / 6));
        PutAddress(object.points, points + first * sizeof(sCardDrop));
        AddDraw(item, 0, object, look, GetBuffer(m_strip), (uint32_t)(m_strip.offset / sizeof(unsigned short)), (uint32_t)(count * 6 - 2) * 3);
    }
}

// `vertices`: where cScene::m_flatVertices is.
void cSceneObjects::AddFlat(const cScene &scene, const sSceneItem &item, int over, uint64_t vertices)
{
    const sSceneFlat &flat = scene.m_flats[(size_t)item.number];
    if (vertices == 0 || flat.count < 3 || flat.count > MOST_STRIP)
        return;
    sCardMaterial material = {};
    material.leastAlpha = item.leastAlpha;
    material.picture = (uint32_t)GetPicture(item.textures[0].number, 0);
    material.pictureSampler = GetSampler(item.textures[0]);
    material.darkens = Darkens(item.state);
    material.haze = GetHaze(item);
    material.blend = GetBlend(item.state);
    material.bias = (float)item.state.depthBias / 65536.0f;
    sCardObject object = {};
    object.moved = NOTHING;
    CopyRows(object.world, item.world < 0 ? s_same : scene.m_worlds[(size_t)item.world]);
    PutAddress(object.points, vertices + flat.first * sizeof(sFlatVertex));
    object.size = sizeof(sFlatVertex) / 4;
    object.position = offsetof(sFlatVertex, x) / 4;
    object.normal = NOTHING;
    object.colour = offsetof(sFlatVertex, colour) / 4;
    object.place = offsetof(sFlatVertex, uv) / 4;
    object.material = AddMaterial(material);
    object.camera = (uint32_t)(item.world < 0 ? (size_t)item.camera + scene.m_cameras.size() : (size_t)item.camera);
    object.numLights = -1;
    sLook look = {};
    look.holes = item.leastAlpha > 0.0f;
    // Each particle has six vertices, see cShaderRenderer::RenderParticle.
    if (m_particles && !over && item.world < 0 && item.layer == SCENE_PARTICLES && GetRayCamera(item.camera) && item.state.blend && item.state.depthTest && flat.count % 6 == 0) {
        look.effect = PARTICLES;
        object.normal = (uint32_t)item.camera;
        const int texture = item.textures[0].number;
        if (texture >= 0 && (*m_surfaces)[(size_t)texture].mist > 0.0f && item.state.blendSource == BLEND_ONE && item.state.blendThere == BLEND_NOT_SOURCE_COLOUR) {
            // In 2001 it was light. Now it covers as much as it was bright, and gets light itself, which needs another way to mix the two.
            look.effect = MIST;
            const sLightSet &set = m_lightSets[FindLights(scene, -1, item.camera, 0, false)];
            object.firstLight = set.first;
            object.numLights = set.count;
            material.haze = 1;
            object.material = AddMaterial(material);
        }
    }
    if (m_rays && m_only == NO_WORLD && !over && GetRayCamera(item.camera) && (item.layer == SCENE_PARTICLES || item.layer == SCENE_POLYGONS))
        m_rayFlats.push_back({ item.camera, item.world, (uint32_t)m_objects.size(), flat.first, flat.count });
    sSceneItem drawn = item;
    if (look.effect == MIST)
        drawn.state.blendThere = BLEND_NOT_SOURCE_ALPHA;
    // Many sparks over each other were cut off at white in 2001, each colour for itself, so flames stayed yellow. Here they would go on getting brighter, and pale.
    else if (look.effect == PARTICLES && item.state.blendSource == BLEND_ONE && item.state.blendThere == BLEND_ONE)
        drawn.state.blendThere = BLEND_NOT_SOURCE_COLOUR;
    AddDraw(drawn, over, object, look, GetBuffer(m_strip), (uint32_t)(m_strip.offset / sizeof(unsigned short)), (uint32_t)(flat.count - 2) * 3);
}

void cSceneObjects::AddVolume(const cScene &scene, const sSceneItem &item, int over, cVertexBuffer &buffer)
{
    const sSceneFlat &flat = scene.m_flats[(size_t)item.number];
    const size_t size = (size_t)flat.count * (size_t)buffer.GetVertexSize();
    sCardPlace place = {};
    void *const room = size > 0 && flat.count <= cBasicRenderer::MAX_SHADOW_VERTICES ? Take(size, 16, place) : 0;
    if (room == 0)
        return;
    memcpy(room, &scene.m_bytes[flat.first], size);
    sCardObject object = {};
    object.moved = NOTHING;
    CopyRows(object.world, scene.m_worlds[(size_t)item.world]);
    PutAddress(object.points, place.address);
    object.size = At(buffer.GetVertexSize());
    object.position = At(buffer.GetVectorOffset());
    object.normal = object.colour = object.place = NOTHING;
    object.material = AddMaterial(sCardMaterial());
    object.camera = (uint32_t)item.camera;
    object.numLights = -1;
    AddDraw(item, over, object, sLook(), GetBuffer(m_rectangles), (uint32_t)(m_rectangles.offset / sizeof(unsigned short)),
            (uint32_t)(flat.count / 4 * 6));
}

// Overlays lie over the finished picture, unless something else is drawn in the same area after them, like the car in front of a menu's background.
void cSceneObjects::FindOver(const cScene &scene)
{
    m_over.assign(scene.m_items.size(), 0);
    m_areas.clear();
    for (size_t i = scene.m_items.size(); i-- > 0;) {
        const sSceneItem &item = scene.m_items[i];
        if (item.kind == SCENE_CLEAR && (scene.m_clears[(size_t)item.number].what & 1))
            break;
        if (item.layer == SCENE_UNSEEN)
            continue;
        const cRect &area = scene.m_cameras[(size_t)item.camera].area;
        bool covered = false;
        for (const cRect &other : m_areas)
            covered = covered || (area.x < other.x + other.w && other.x < area.x + area.w && area.y < other.y + other.h && other.y < area.y + area.h);
        if (m_only == NO_WORLD && IsSign(item) && GetRayCamera(item.camera)) {
            m_over[i] = 1;
        } else if (item.kind == SCENE_CLEAR) {
            m_over[i] = m_areas.empty();
            if (!m_areas.empty())
                break;
        } else if (item.layer == SCENE_OVERLAYS && !covered) {
            m_over[i] = 1;
        } else if (m_areas.empty() || memcmp(&m_areas.back(), &area, sizeof(area)) != 0) {
            m_areas.push_back(area);
        }
    }
}

cSceneObjects::sTables cSceneObjects::SendTables(const cSunShadows &sun)
{
    if (m_steps.empty() && m_shadowSteps.empty())
        m_numDrawn = m_numCommands = m_numShadows = 0;
    FitMaterials(m_materials);
    return { Send(m_cameras), Send(m_objects), Send(m_materials), Send(m_lights), Send(sun.m_tiles), Send(m_moves), m_movements,
             (uint32_t)std::max<size_t>(m_objects.size(), 1) - 1, (uint32_t)std::max<size_t>(m_materials.size(), 1) - 1 };
}

// Into each tile what can be seen there.
void cSceneObjects::AddShadowSteps(const cSunShadows &sun, const sTables &tables)
{
    if (m_casters.empty() || !tables.objects || !tables.materials || !tables.shadows)
        return;
    std::sort(m_casters.begin(), m_casters.end());
    for (size_t number = m_firstTile; number < sun.m_tiles.size(); number++) {
        const sShadowTile &tile = sun.m_tiles[number];
        const bool wide = tile.IsWide();
        m_commands.clear();
        const size_t firstStep = m_shadowSteps.size();
        const sCaster *last = 0;
        for (const sCaster &caster : m_casters) {
            if (caster.tiles == (wide ? NEAR_TILES : WIDE_TILES) || !cSunShadows::Reaches(tile, caster.ball.middle, caster.ball.radius))
                continue;
            if (last == 0 || !last->IsLike(caster)) {
                sShadowStep step = {};
                step.tile = tile;
                step.number = (uint32_t)number;
                step.ground = caster.ground;
                step.holes = caster.holes;
                step.order = m_buffers[(size_t)caster.buffer];
                step.commands.offset = m_commands.size() * sizeof(m_commands[0]);
                step.tables = tables;
                m_shadowSteps.push_back(step);
            }
            m_commands.push_back({ caster.count, 1, caster.first, 0, caster.object });
            m_shadowSteps.back().count++;
            last = &caster;
        }
        sCardPlace place = {};
        const size_t size = m_commands.size() * sizeof(m_commands[0]);
        void *const room = size > 0 ? Take(size, 16, place) : 0;
        if (room == 0) {
            m_shadowSteps.resize(firstStep);
            continue;
        }
        memcpy(room, m_commands.data(), size);
        for (size_t i = firstStep; i < m_shadowSteps.size(); i++) {
            m_shadowSteps[i].commands.buffer = place.buffer;
            m_shadowSteps[i].commands.offset += place.offset;
        }
        m_numShadows += (int)m_commands.size();
    }
}

void cSceneObjects::AddSteps(const cScene &scene, const sTables &tables)
{
    SortDraws();
    sCardPlace place = {};
    unsigned char *const room = m_draws.empty() ? 0 : (unsigned char *)Take(m_draws.size() * sizeof(sCardCommand), 16, place);
    const bool good = room && tables.cameras && tables.objects && tables.materials && (tables.lights || m_lights.empty()) && (tables.moves || m_moves.empty());
    int last = -1;
    for (size_t i = 0; i < m_draws.size(); i++) {
        const sDraw &draw = m_draws[i];
        if (draw.way < 0) {
            const sSceneItem &item = scene.m_items[draw.object];
            const sSceneClear &clear = scene.m_clears[(size_t)item.number];
            sStep step = {};
            step.clear = clear.what;
            step.way.look.over = m_over[draw.object];
            memcpy(step.colour, clear.colour, sizeof(step.colour));
            step.area = cRect(0, 0, 0, 0);
            m_steps.push_back(step);
        } else if (good) {
            const sCardCommand command = { draw.count, 1, draw.first, 0, draw.object };
            memcpy(room + i * sizeof(command), &command, sizeof(command));
            if (draw.way != last) {
                sStep step = {};
                step.way = m_ways[(size_t)draw.way];
                step.order = m_buffers[(size_t)step.way.buffer];
                step.commands = place;
                step.commands.offset += i * sizeof(command);
                step.tables = tables;
                step.area = scene.m_cameras[(size_t)step.way.camera].area;
                const sLook &look = step.way.look;
                step.solid = m_cameras[(size_t)step.way.camera].solid != NOTHING && !step.way.sky && !look.over && !look.holes &&
                             (look.shape == TRIANGLES || look.shape == STRIP) && IsSolid(step);
                m_steps.push_back(step);
                m_numCommands++;
            }
            m_steps.back().count++;
            m_numDrawn++;
        }
        last = draw.way;
    }
}

// The shadows of the original: volumes that are counted, the rectangle that makes it dark there, and dark spots on the ground.
static bool IsOldShadow(const cScene &scene, const sSceneItem &item, const cSystemVector<sSurface> &surfaces)
{
    if (item.layer == SCENE_SHADOWS)
        return true;
    const int texture = item.textures[0].number;
    return item.kind == SCENE_MODEL && scene.m_models[(size_t)item.number].lights < 0 && texture >= 0 && surfaces[(size_t)texture].isShadow;
}

void cSceneObjects::Add(const cScene &scene, const cSystemVector<sMatrix4> &toPicture, cVertexBuffer &volumes, const cSystemVector<sSurface> &surfaces,
                         const cSunShadows &sun, const cSystemVector<sCameraShadows> &shadows, int shadowMap, const sSkyLight &sky, const sWorldViews &views, const cScene &before)
{
    cTimed timed("Tables for the graphics card");
    m_cameras.clear();
    m_objects.clear();
    m_moves.clear();
    m_before = &before;
    m_pointsBefore.assign(before.m_vertices.size(), 0);
    m_materials.clear();
    m_lights.clear();
    m_lightSets.clear();
    m_points.clear();
    m_balls.clear();
    m_casters.clear();
    m_orders.clear();
    m_buffers.clear();
    m_ways.clear();
    m_draws.clear();
    m_firstUnsorted = 0;
    m_surfaces = &surfaces;
    const size_t numCameras = scene.m_cameras.size();
    m_throwsShadows = false;
    m_rayScene = 0;
    m_numRayCameras = 0;
    m_rayCameras.clear();
    m_rayKeys.clear();
    m_rayFlats.clear();
    m_coats.clear();
    m_skyCamera = -1;
    std::fill(m_rayFirst, m_rayFirst + 1024, -1);
    m_firstTile = sun.m_tiles.size();
    m_sun = &sun;
    m_water = m_mirrors && views.water;
    m_portals = m_mirrors && views.portals;
    m_isMenu = views.isMenu;
    m_ice = views.ice >= 0;
    m_shapes = views.shapes && m_only == EVERYTHING && m_shown == 0;
    m_raysMirror = m_cardHasRays && views.raysMirror;
    m_probesNeedSky = !views.probes.empty();
    m_rain = views.rain && m_only == EVERYTHING && m_shown == 0;
    m_particles = views.particles && m_only == EVERYTHING && m_shown == 0;
    const uint64_t ruts = views.traces.empty() ? 0 : Send(cMaterialRules::GetRuts());
    for (size_t i = 0; i < toPicture.size(); i++) {
        sCardCamera camera = {};
        const sMatrix4 &view = i < numCameras ? scene.m_cameras[i].view : s_same;
        memcpy(camera.toPicture, toPicture[i].m, sizeof(camera.toPicture));
        CopyRows(camera.view, view);
        FindEye(view, camera.eye);
        camera.sky = sky;
        camera.occlusion = camera.solid = camera.movement = camera.last = camera.traces = NOTHING;
        camera.time = views.time;
        camera.puddles = views.puddles;
        camera.ice = (uint32_t)std::max(views.ice, 0);
        camera.skyCube = views.skyCube < 0 ? (uint32_t)NOTHING : (uint32_t)views.skyCube;
        if (i < numCameras) {
            camera.jitter[0] = views.jitters[i].x;
            camera.jitter[1] = views.jitters[i].y;
        }
        if (i < numCameras && shadows[i].rays >= 0) {
            const size_t number = (size_t)shadows[i].rays;
            memcpy(camera.nearness, views.rays[number].nearness, sizeof(camera.nearness));
            if (views.occlusion >= 0)
                camera.occlusion = (uint32_t)views.occlusion;
            if (views.solid >= 0) {
                camera.solid = (uint32_t)views.solid;
                camera.places = views.places[number];
            }
            if (ruts != 0 && number < views.traces.size() && views.traces[number].place >= 0) {
                const sWorldViews::sTraces &traces = views.traces[number];
                camera.traces = (uint32_t)traces.place;
                camera.tracesMiddle[0] = traces.x;
                camera.tracesMiddle[1] = traces.z;
                camera.tracesReach = traces.reach;
                PutAddress(camera.ruts, ruts);
            }
            if (number < views.probes.size())
                PutAddress(camera.probes, views.probes[number]);
            if (views.solid >= 0)
                PutAddress(camera.probeLights, views.probeLights);
            if (views.known[number]) {
                camera.movement = (uint32_t)number;
                if (m_mirrors && views.last >= 0 && views.solid >= 0)
                    camera.last = (uint32_t)views.last;
            }
        }
        if (i >= numCameras && i - numCameras < numCameras && shadows[i - numCameras].rays >= 0) {
            // From pixels back into the world, for particles. Nothing else needs `view` here.
            const sScreenRays &rays = views.rays[(size_t)shadows[i - numCameras].rays];
            const cRect &area = scene.m_cameras[i - numCameras].area;
            const float right = 2.0f / (float)area.w, down = 2.0f / (float)area.h;
            for (int k = 0; k < 3; k++) {
                camera.view[0][k] = rays.middle[k] - rays.right[k] * (1.0f + right * (float)area.x) - rays.down[k] * (1.0f + down * (float)area.y);
                camera.view[1][k] = rays.right[k] * right;
                camera.view[2][k] = rays.down[k] * down;
            }
            camera.view[3][0] = sqrtf(rays.middle[0] * rays.middle[0] + rays.middle[1] * rays.middle[1] + rays.middle[2] * rays.middle[2]);
        }
        if (i < numCameras) {
            m_rayCameras.push_back((char)(shadows[i].rays + 1));
            m_numRayCameras += shadows[i].rays >= 0;
        }
        if (i < numCameras && shadows[i].first >= 0) {
            camera.firstTile = (uint32_t)shadows[i].first;
            camera.numTiles = cSunShadows::TILES;
            camera.shadowMap = (uint32_t)shadowMap;
            m_firstTile = std::min(m_firstTile, (size_t)shadows[i].first);
            if (shadows[i].lamp >= 0) {
                camera.lamp = (float)(shadows[i].light + 2);
                camera.lampTile = (uint32_t)shadows[i].lamp;
            }
            m_throwsShadows = true;
        }
        m_cameras.push_back(camera);
    }
    for (const sSceneVertices &vertices : scene.m_vertices)
        m_points.push_back(PlacePoints(scene, vertices));
    for (const sSceneIndices &indices : scene.m_indices)
        m_orders.push_back(PlaceOrder(scene, indices));
    const uint64_t flat = Send(scene.m_flatVertices);
    FindOver(scene);
    if ((m_rays || m_mirrors) && m_numRayCameras > 0)
        FindCoats(scene);
    const bool splashes = views.splashes && m_only == EVERYTHING && m_shown == 0;
    std::vector<size_t> dropsAfter(numCameras, scene.m_items.size());        // over the water, below what the game writes on the picture
    for (size_t i = 0; splashes && i < scene.m_items.size(); i++) {
        const sSceneItem &seen = scene.m_items[i];
        if (seen.camera >= 0 && seen.layer <= SCENE_PARTICLES && GetRayCamera(seen.camera))
            dropsAfter[(size_t)seen.camera] = i;
    }
    const auto addDropsAfter = [&](size_t number) {
        const int camera = scene.m_items[number].camera;
        if (splashes && camera >= 0 && dropsAfter[(size_t)camera] == number)
            AddDrops(scene, camera, views.time);
    };
    for (size_t i = 0; i < scene.m_items.size(); i++) {
        if (i > 0)
            addDropsAfter(i - 1);
        const sSceneItem &item = scene.m_items[i];
        if (item.layer == SCENE_UNSEEN ? (!m_throwsShadows && !(m_rays && m_numRayCameras > 0)) || item.kind != SCENE_MODEL : (m_throwsShadows || m_only != EVERYTHING) && IsOldShadow(scene, item, surfaces))
            continue;
        switch (item.kind) {
        case SCENE_CLEAR:
            SortDraws();
            m_draws.push_back({ -1, (uint32_t)i, 0, 0, 0 });
            m_firstUnsorted++;
            break;
        case SCENE_MODEL:
            AddModel(scene, item, m_over[i]);
            break;
        case SCENE_TERRAIN:
            AddTerrain(scene, item, m_over[i]);
            break;
        case SCENE_FLAT:
            AddFlat(scene, item, m_over[i], flat);
            break;
        case SCENE_VOLUME:
            AddVolume(scene, item, m_over[i], volumes);
            break;
        }
    }
    if (!scene.m_items.empty())
        addDropsAfter(scene.m_items.size() - 1);
    if (m_throwsShadows)
        AddTerrainCasters(scene);
    if (m_rays && m_numRayCameras > 0) {
        AddTerrainForRays(scene);
        AddFlatsForRays(scene, views);
        m_rayScene = FinishRays(*m_rays);
    }
    for (sCardCamera &camera : m_cameras)
        if (m_raysMirror && m_rayScene != 0) {
            PutAddress(camera.rayScene, m_rayScene);
            PutAddress(camera.things, m_rays->GetThings());
        }
    m_movements = Send(views.movements);
    const sTables tables = SendTables(sun);
    m_tiles = tables.shadows;
    m_rayTables = { m_rays ? m_rays->GetThings() : 0, tables.objects, tables.materials };
    AddShadowSteps(sun, tables);
    AddSteps(scene, tables);
    m_surfaces = 0;
    m_sun = 0;
    m_before = 0;
}

bool cSceneObjects::IsSolid(const sStep &step)
{
    const sDrawState &state = step.way.state;
    return !step.clear && state.depthTest && state.depthWrite && !state.depthAlways && !state.blend && !state.stencil && state.colourWrite;
}
