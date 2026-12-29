// Scene.cpp -- everything a picture consists of (Scene.h). Port only.
#include "Scene.h"
#include <algorithm>
#include <string.h>

cScene::cScene() : m_sun(-1), m_ambient(0.0f, 0.0f, 0.0f, 0.0f), m_lastVertices(cBasicRenderer::MAX_BUFFERS), m_lastIndices(cBasicRenderer::MAX_BUFFERS), m_picture(1) {}

void cScene::Clear()
{
    for (const sSceneVertices &vertices : m_vertices)
        if (vertices.buffer)
            vertices.buffer->m_watched = WATCH_NOTHING;
    for (const sSceneIndices &indices : m_indices)
        if (indices.buffer)
            indices.buffer->m_watched = WATCH_NOTHING;
    m_keys.clear();
    m_vertices.clear();         // all of them keep their memory
    m_indices.clear();
    m_order.clear();
    m_items.clear();
    m_models.clear();
    m_terrains.clear();
    m_flats.clear();
    m_clears.clear();
    m_cameras.clear();
    m_worlds.clear();
    m_lights.clear();
    m_allLights.clear();
    m_sun = -1;
    m_ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    m_strips.clear();
    m_terrainIndices.clear();
    m_flatVertices.clear();
    m_lines.clear();
    m_bytes.clear();
    m_picture++;
}

static bool IsSame(const sMatrix4 &a, const sMatrix4 &b)
{
    return memcmp(a.m, b.m, sizeof(a.m)) == 0;
}

int cScene::AddCamera(const sSceneCamera &camera)
{
    if (!m_cameras.empty()) {
        const sSceneCamera &last = m_cameras.back();
        if (IsSame(last.view, camera.view) && IsSame(last.projection, camera.projection) && last.area.x == camera.area.x &&
            last.area.y == camera.area.y && last.area.w == camera.area.w && last.area.h == camera.area.h &&
            last.viewport == camera.viewport && last.camera == camera.camera)
            return (int)m_cameras.size() - 1;
    }
    m_cameras.push_back(camera);
    return (int)m_cameras.size() - 1;
}

int cScene::AddWorld(const sMatrix4 &world)
{
    if (m_worlds.empty() || !IsSame(m_worlds.back(), world))
        m_worlds.push_back(world);
    return (int)m_worlds.size() - 1;
}

int cScene::AddLights(const sSceneLights &lights)
{
    m_lights.push_back(lights);
    return (int)m_lights.size() - 1;
}

size_t cScene::AddVertices(cMemoryVertexBuffer &buffer, size_t number)
{
    sLast &last = m_lastVertices[number];
    if (last.picture != m_picture || m_vertices[last.place].revision != buffer.m_revision) {
        last = { m_picture, m_vertices.size() };
        m_vertices.push_back({ &buffer, number, buffer.m_revision, 0, 0 });
        buffer.m_watched = WATCH_ALL;
    }
    return last.place;
}

size_t cScene::AddIndices(cMemoryPrimitiveBuffer &buffer, size_t number)
{
    sLast &last = m_lastIndices[number];
    if (last.picture != m_picture || m_indices[last.place].revision != buffer.m_revision) {
        last = { m_picture, m_indices.size() };
        m_indices.push_back({ &buffer, number, buffer.m_revision, 0, 0 });
        buffer.m_watched = WATCH_ALL;
    }
    return last.place;
}

void cScene::CopyVertices(size_t number)
{
    sSceneVertices &vertices = m_vertices[m_lastVertices[number].place];
    const char *const from = vertices.buffer->GetVertexOffset(0);
    vertices.isCopy = 1;
    vertices.first = m_bytes.size();
    m_bytes.insert(m_bytes.end(), from, from + (size_t)vertices.buffer->GetNumVertices() * (size_t)vertices.buffer->GetVertexSize());
}

void cScene::CopyIndices(size_t number)
{
    sSceneIndices &indices = m_indices[m_lastIndices[number].place];
    const unsigned short *const from = indices.buffer->GetIndices();
    indices.isCopy = 1;
    indices.first = m_order.size();
    m_order.insert(m_order.end(), from, from + indices.buffer->GetNumIndices());
}

void cScene::ForgetVertices(size_t number)
{
    for (sSceneVertices &vertices : m_vertices)
        if (vertices.number == number)
            vertices.buffer = 0;
}

void cScene::ForgetIndices(size_t number)
{
    for (sSceneIndices &indices : m_indices)
        if (indices.number == number)
            indices.buffer = 0;
}

// Of several entries for a buffer the newest is the last.
void cScene::Watch() const
{
    for (const sSceneVertices &vertices : m_vertices)
        if (vertices.buffer)
            vertices.buffer->m_watched = vertices.isCopy ? WATCH_DELETION : WATCH_ALL;
    for (const sSceneIndices &indices : m_indices)
        if (indices.buffer)
            indices.buffer->m_watched = indices.isCopy ? WATCH_DELETION : WATCH_ALL;
}

void cScene::AddTerrain(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips, sSceneTerrain &terrain)
{
    terrain.firstStrip = m_strips.size();
    terrain.firstIndex = m_terrainIndices.size();
    terrain.numStrips = numStrips;
    terrain.numIndices = numIndices;
    m_strips.insert(m_strips.end(), strips, strips + numStrips);
    m_terrainIndices.insert(m_terrainIndices.end(), indices, indices + numIndices);
}

// ---- the picture before

int cScene::sKey::Compare(const sKey &other) const
{
    if (object != other.object)
        return object < other.object ? -1 : 1;
    if (viewport != other.viewport)
        return viewport < other.viewport ? -1 : 1;
    if (points != other.points)
        return points < other.points ? -1 : 1;
    if (order != other.order)
        return order < other.order ? -1 : 1;
    return way < other.way ? -1 : way > other.way;
}

void cScene::MakeKeys()
{
    m_keys.reserve(m_models.size());
    for (size_t i = 0; i < m_models.size(); i++) {
        const sSceneModel &model = m_models[i];
        const sSceneItem &item = m_items[(size_t)model.item];
        m_keys.push_back({ model.object, m_cameras[(size_t)item.camera].viewport, m_vertices[model.points].number, m_indices[model.order].number,
                           model.draw.combine * 8 + model.draw.coordinates * 2 + (model.lines >= 0), (int)i });
    }
    std::sort(m_keys.begin(), m_keys.end());
}

// For sSceneModel::pointsBefore.
int cScene::FindVertices(const cScene &before, const sSceneModel &now, const sSceneModel &then) const
{
    const sSceneVertices &a = m_vertices[now.points], &b = before.m_vertices[then.points];
    return a.revision != b.revision && b.isCopy && b.buffer ? (int)then.points : -1;
}

void cScene::Connect(const cScene &before, unsigned &lastNumber)
{
    size_t from = 0;
    for (sSceneCamera &camera : m_cameras) {            // both lists have them in the order they were used
        camera.before = -1;
        for (size_t i = from; i < before.m_cameras.size(); i++) {
            if (before.m_cameras[i].viewport == camera.viewport && before.m_cameras[i].camera == camera.camera) {
                camera.before = (int)i;
                from = i + 1;
                break;
            }
        }
    }

    MakeKeys();
    const cSystemVector<sKey> &then = before.m_keys;
    size_t old = 0;
    for (size_t first = 0, end; first < m_keys.size(); first = end) {
        const sKey &key = m_keys[first];
        for (end = first + 1; end < m_keys.size() && m_keys[end].Compare(key) == 0; end++) {}
        while (old < then.size() && then[old].Compare(key) < 0)
            old++;
        size_t oldEnd = old;
        while (oldEnd < then.size() && then[oldEnd].Compare(key) == 0)
            oldEnd++;
        const bool same = oldEnd - old == end - first;          // else nobody knows which of them is new
        // An object that shows another of its models now, for example as it has come nearer, is at least known by its place, if all its parts had the same.
        int world = -1;
        if (!same && key.object) {
            auto part = std::lower_bound(then.begin(), then.end(), key.object, [](const sKey &a, unsigned object) { return a.object < object; });
            for (; part != then.end() && part->object == key.object; ++part) {
                const int place = before.m_items[(size_t)before.m_models[(size_t)part->model].item].world;
                if (world >= 0 && place != world && memcmp(&before.m_worlds[(size_t)place], &before.m_worlds[(size_t)world], sizeof(before.m_worlds[0])) != 0) {
                    world = -1;
                    break;
                }
                world = place;
            }
        }
        for (size_t i = first; i < end; i++) {
            sSceneModel &model = m_models[(size_t)m_keys[i].model];
            if (same) {
                const sSceneModel &last = before.m_models[(size_t)then[old + i - first].model];
                model.number = last.number;
                model.worldBefore = before.m_items[(size_t)last.item].world;
                model.pointsBefore = FindVertices(before, model, last);
            } else {
                model.number = ++lastNumber;
                model.worldBefore = world;
                model.pointsBefore = -1;
            }
        }
        old = oldEnd;
    }
}

// ---- lights

static float GetBrightness(const sLightSettings &light)
{
    return light.diffuse.r * 0.2126f + light.diffuse.g * 0.7152f + light.diffuse.b * 0.0722f;
}

void cScene::AddLight(int number, const sLightSettings &settings)
{
    if (settings.type == LIGHT_DIRECTIONAL && GetBrightness(settings) > (m_sun < 0 ? 0.0f : GetBrightness(m_allLights[(size_t)m_sun].settings)))
        m_sun = (int)m_allLights.size();
    m_allLights.push_back({ number, settings });
}

// ---- is it still the same?

// FNV-1a, but with four bytes each time
struct sSum {
    uint64_t value = 14695981039346656037u;
    void AddBytes(const void *from, size_t size)
    {
        const unsigned char *const bytes = (const unsigned char *)from;
        for (size_t i = 0; i < size; i += 4) {
            uint32_t word = 0;
            memcpy(&word, bytes + i, std::min(size - i, (size_t)4));
            value = (value ^ word) * 1099511628211u;
            value ^= value >> 29;
        }
    }
    // Only what consists of numbers with four bytes: nothing unknown is between them.
    template <class T> void Add(const T &what)
    {
        static_assert(alignof(T) == 4, "there may be gaps in it");
        AddBytes(&what, sizeof(what));
    }
    void AddLights(const sLightSettings *lights, size_t count)
    {
        for (size_t i = 0; i < count; i++)
            Add(lights[i]);
    }
};

static void AddUsedVertices(sSum &sum, const cScene &scene, const sSceneModel &model)
{
    const sSceneVertices &vertices = scene.m_vertices[model.points];
    const sSceneIndices &indices = scene.m_indices[model.order];
    const size_t size = (size_t)vertices.buffer->GetVertexSize(), all = (size_t)vertices.buffer->GetNumVertices();
    const char *const points = vertices.isCopy ? &scene.m_bytes[vertices.first] : vertices.buffer->GetVertexOffset(0);
    const unsigned short *const order = model.lines >= 0 ? &scene.m_lines[(size_t)model.lines] : indices.isCopy ? &scene.m_order[indices.first] : indices.buffer->GetIndices();
    for (int i = 0; i < model.count; i++)
        if (order[i] < all)
            sum.AddBytes(points + order[i] * size, size);
}

uint64_t cScene::GetPlacesSum() const
{
    sSum sum;
    int camera = -1;
    for (const sSceneItem &item : m_items) {
        if (item.layer == SCENE_OVERLAYS || item.kind == SCENE_CLEAR)
            continue;
        if (item.camera != camera) {
            camera = item.camera;
            sum.Add(m_cameras[(size_t)camera].view);
            sum.Add(m_cameras[(size_t)camera].projection);
        }
        if (item.world >= 0)
            sum.Add(m_worlds[(size_t)item.world]);
    }
    return sum.value;
}

uint64_t cScene::GetSum() const
{
    sSum sum;
    for (const sSceneItem &item : m_items) {
        if (item.layer == SCENE_OVERLAYS || item.kind == SCENE_CLEAR)
            continue;
        const sSceneCamera &camera = m_cameras[(size_t)item.camera];
        sum.Add(item.kind);
        sum.Add(item.layer);
        sum.Add(camera.view);
        sum.Add(camera.projection);
        sum.Add(camera.area);
        sum.Add(item.state);
        sum.Add(item.leastAlpha);
        sum.Add(item.textures);
        if (item.world >= 0)
            sum.Add(m_worlds[(size_t)item.world]);
        int lights = -1;
        if (item.kind == SCENE_MODEL) {
            const sSceneModel &model = m_models[(size_t)item.number];
            const sSceneVertices &vertices = m_vertices[model.points];
            const sSceneIndices &indices = m_indices[model.order];
            const unsigned numbers[] = { model.object, (unsigned)model.source, (unsigned)model.count };
            sum.Add(numbers);
            if (model.object == 0) {            // an effect: many take turns in one buffer, which is written again for each picture, even if nothing moves
                AddUsedVertices(sum, *this, model);
            } else {
                const unsigned buffers[] = { (unsigned)vertices.number, vertices.revision, (unsigned)indices.number, indices.revision };
                sum.Add(buffers);
            }
            sum.Add(model.draw);
            sum.Add(model.material);
            sum.Add(model.materialAlpha);
            if (model.lines >= 0)
                sum.AddBytes(&m_lines[(size_t)model.lines], (size_t)model.count * sizeof(m_lines[0]));
            lights = model.lights;
        } else if (item.kind == SCENE_TERRAIN) {
            const sSceneTerrain &terrain = m_terrains[(size_t)item.number];
            sum.Add(terrain.numIndices);
            sum.Add(terrain.material);
            sum.Add(terrain.materialAlpha);
            lights = terrain.lights;
        } else if (item.kind == SCENE_FLAT) {
            const sSceneFlat &flat = m_flats[(size_t)item.number];
            for (int i = 0; i < flat.count; i++)
                sum.Add(m_flatVertices[flat.first + (size_t)i]);
        }
        if (lights >= 0)
            sum.AddLights(m_lights[(size_t)lights].lights, (size_t)m_lights[(size_t)lights].count);
    }
    for (const sSceneLight &light : m_allLights)
        sum.Add(light.settings);
    return sum.value;
}

// ---- for tests

static void WriteColour(FILE *file, const char *name, const sColour &colour)
{
    fprintf(file, ", %s %.3f %.3f %.3f", name, (double)colour.r, (double)colour.g, (double)colour.b);
}

void cScene::WriteSummary(FILE *file) const
{
    static const char *const layers[NUM_SCENE_LAYERS] = { "sky", "world", "shadows", "particles", "polygons", "overlays", "unseen" };
    static const char *const lights[] = { "point", "spot", "directional" };
    for (int layer = 0; layer < NUM_SCENE_LAYERS; layer++) {
        unsigned items = 0, indices = 0;
        cSystemVector<unsigned> objects;
        cSystemVector<int> textures;
        for (const sSceneItem &item : m_items) {
            if (item.layer != layer)
                continue;
            items++;
            for (const sSceneTexture &texture : item.textures)
                if (texture.number >= 0)
                    textures.push_back(texture.number);
            if (item.kind == SCENE_MODEL) {
                objects.push_back(m_models[(size_t)item.number].object);
                indices += (unsigned)m_models[(size_t)item.number].count;
            } else if (item.kind == SCENE_TERRAIN) {
                indices += (unsigned)m_terrains[(size_t)item.number].numIndices;
            }
        }
        std::sort(objects.begin(), objects.end());
        std::sort(textures.begin(), textures.end());
        fprintf(file, "  %s: %u items, %u objects, %u indices, %u textures\n", layers[layer], items,
                (unsigned)(std::unique(objects.begin(), objects.end()) - objects.begin()), indices,
                (unsigned)(std::unique(textures.begin(), textures.end()) - textures.begin()));
    }
    fprintf(file, "  %u cameras, %u lights", (unsigned)m_cameras.size(), (unsigned)m_allLights.size());
    WriteColour(file, "ambient", m_ambient);
    fprintf(file, "\n");
    for (size_t i = 0; i < m_cameras.size(); i++) {
        const float (&view)[4][4] = m_cameras[i].view.m;
        float eye[3];
        for (int k = 0; k < 3; k++)
            eye[k] = -(view[3][0] * view[k][0] + view[3][1] * view[k][1] + view[3][2] * view[k][2]);
        fprintf(file, "  camera %u: at %.2f %.2f %.2f, looks to %.3f %.3f %.3f\n", (unsigned)i, (double)eye[0], (double)eye[1], (double)eye[2],
                (double)view[0][2], (double)view[1][2], (double)view[2][2]);
    }
    for (size_t i = 0; i < m_allLights.size(); i++) {
        const sLightSettings &light = m_allLights[i].settings;
        fprintf(file, "  light %d: %s", m_allLights[i].number, (int)i == m_sun ? "sun" : lights[light.type]);
        if (light.type != LIGHT_DIRECTIONAL)
            fprintf(file, ", at %.2f %.2f %.2f, range %.2f, attenuation %.4f", (double)light.position.x, (double)light.position.y, (double)light.position.z,
                    (double)light.range, (double)light.attenuation);
        if (light.type != LIGHT_POINT)
            fprintf(file, ", to %.3f %.3f %.3f", (double)light.direction.x, (double)light.direction.y, (double)light.direction.z);
        WriteColour(file, "diffuse", light.diffuse);
        WriteColour(file, "ambient", light.ambient);
        WriteColour(file, "specular", light.specular);
        fprintf(file, "\n");
    }
}
