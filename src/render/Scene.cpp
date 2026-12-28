// Scene.cpp -- everything a picture consists of (Scene.h). Port only.
#include "Scene.h"
#include <string.h>

cScene::cScene() : m_lastVertices(cBasicRenderer::MAX_BUFFERS), m_lastIndices(cBasicRenderer::MAX_BUFFERS), m_picture(1) {}

void cScene::Clear()
{
    for (const sSceneVertices &vertices : m_vertices)
        vertices.buffer->m_watched = cBufferWatcher::WATCH_NOTHING;
    for (const sSceneIndices &indices : m_indices)
        indices.buffer->m_watched = cBufferWatcher::WATCH_NOTHING;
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
            last.area.y == camera.area.y && last.area.w == camera.area.w && last.area.h == camera.area.h)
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
        m_vertices.push_back({ &buffer, buffer.m_revision, 0, 0 });
        buffer.m_watched = cBufferWatcher::WATCH_ALL;
    }
    return last.place;
}

size_t cScene::AddIndices(cMemoryPrimitiveBuffer &buffer, size_t number)
{
    sLast &last = m_lastIndices[number];
    if (last.picture != m_picture || m_indices[last.place].revision != buffer.m_revision) {
        last = { m_picture, m_indices.size() };
        m_indices.push_back({ &buffer, buffer.m_revision, 0, 0 });
        buffer.m_watched = cBufferWatcher::WATCH_ALL;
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

void cScene::AddTerrain(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips, sSceneTerrain &terrain)
{
    terrain.firstStrip = m_strips.size();
    terrain.firstIndex = m_terrainIndices.size();
    terrain.numStrips = numStrips;
    terrain.numIndices = numIndices;
    m_strips.insert(m_strips.end(), strips, strips + numStrips);
    m_terrainIndices.insert(m_terrainIndices.end(), indices, indices + numIndices);
}
