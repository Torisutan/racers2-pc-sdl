// Rays without ray hardware, see SoftRays.h.
#include "SoftRays.h"
#include "Times.h"
#include <algorithm>
#include <cmath>
#include <cstring>

enum { ANEW_AFTER = 32 };                       // so many times a tree is adapted before it is built anew
enum { FORGET_AFTER = 120 };                    // pictures without something until its tree is gone

struct sSoftScene {                             // follow.glsl
    VkDeviceAddress nodes, things;
    uint32_t        roots[2];                   // of the world, and of the sky, which lies around 0, 0, 0
};
static_assert(sizeof(sSoftScene) == 24 && sizeof(sRayNode) == 56 && sizeof(sRayTriangle) == 44, "as in follow.glsl");

cSoftRays::cSoftRays(cVulkanDevice &device, cVulkanSender &sender)
    : m_numThings(0), m_numMeshes(0), m_numBuilt(0), m_numAdapted(0), m_sender(sender),
      m_memory(device, 8 << 20, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT), m_first(MAX_MESHES, NOTHING), m_picture(0)
{
}

void cSoftRays::Stop()
{
    m_meshes.clear();
    m_first.assign(MAX_MESHES, NOTHING);
    m_placed.clear();
    m_things.clear();
    m_old.clear();
    m_memory.Stop();
    m_thingsPlace = 0;
}

void cSoftRays::Begin(uint64_t picture, uint64_t done)
{
    m_picture = picture;
    size_t left = 0;
    for (sOld &old : m_old) {
        if (old.picture > done)
            m_old[left++] = old;
        else
            m_memory.Free(old.part);
    }
    m_old.resize(left);
    m_placed.clear();
    m_things.clear();
    m_thingsPlace = 0;
    m_numBuilt = m_numAdapted = m_numThings = 0;
}

void cSoftRays::Retire(sVulkanPart &part)
{
    if (part.block >= 0)
        m_old.push_back({ m_picture, part });
    part = sVulkanPart();
}

void cSoftRays::Drop(int number)
{
    sMesh &mesh = m_meshes[(size_t)number];
    int *link = &m_first[mesh.points];
    while (*link != number)
        link = &m_meshes[(size_t)*link].next;
    *link = mesh.next;
    Retire(mesh.part);
    mesh = sMesh();
    mesh.isFree = 1;
}

int cSoftRays::Find(const sRayMesh &mesh, int &old) const
{
    old = NOTHING;
    for (int i = m_first[mesh.points]; i != NOTHING; i = m_meshes[(size_t)i].next) {
        const sMesh &known = m_meshes[(size_t)i];
        if (known.order != mesh.order || known.count != mesh.count)
            continue;
        if (known.pointsRevision == mesh.pointsRevision && known.orderRevision == mesh.orderRevision)
            return i;
        if (known.used != m_picture)            // else this picture has it twice, once before and once after a change
            old = i;
    }
    return NOTHING;
}

int cSoftRays::Lacks(const sRayMesh &mesh)
{
    int old;
    return !mesh.scatters && mesh.count >= 3 && mesh.numPoints > 0 && mesh.points < MAX_MESHES && Find(mesh, old) == NOTHING;
}

int cSoftRays::Update(const sRayMesh &mesh)
{
    int old;
    int number = Find(mesh, old);
    if (number != NOTHING)
        return number;
    if (mesh.corners == 0 || mesh.triangles == 0)
        return NOTHING;
    cTimed timed("Trees for rays");
    number = old;
    if (number == NOTHING) {
        size_t place = 0;
        while (place < m_meshes.size() && !m_meshes[place].isFree)
            place++;
        if (place == m_meshes.size())
            m_meshes.push_back(sMesh());
        sMesh &made = m_meshes[place];
        made = sMesh();
        made.points = mesh.points;
        made.order = mesh.order;
        made.count = mesh.count;
        made.next = m_first[mesh.points];
        m_first[mesh.points] = number = (int)place;
    } else {
        m_meshes[(size_t)number].changes++;
    }
    sMesh &known = m_meshes[(size_t)number];
    Retire(known.part);
    const size_t numTriangles = mesh.count / 3;
    if (known.changes % ANEW_AFTER > 1 && known.orderRevision == mesh.orderRevision && known.tree.m_triangles.size() == numTriangles) {
        known.tree.Adapt(mesh.corners, 3, mesh.triangles);
        m_numAdapted++;
    } else {
        known.tree.Build(mesh.corners, 3, mesh.triangles, numTriangles, mesh.parts ? 4 : 1);     // the triangles of the ground are in order
        m_numBuilt++;
        if (mesh.parts) {
            cSystemVector<uint32_t> parts, firsts;
            for (size_t i = 0; i < mesh.numParts; i++) {
                firsts.push_back((uint32_t)parts.size());
                parts.insert(parts.end(), mesh.parts[i] / 3, (uint32_t)i);
            }
            for (sRayTriangle &triangle : known.tree.m_triangles) {
                triangle.part = triangle.number < parts.size() ? parts[triangle.number] : 0;
                triangle.number -= firsts[triangle.part];
            }
        }
    }
    known.pointsRevision = mesh.pointsRevision;
    known.orderRevision = mesh.orderRevision;
    known.box = known.tree.m_all;
    known.sent = 0;
    return number;
}

static bool Invert(const float (&m)[4][3], float (&to)[4][3])
{
    float size = 0.0f;
    for (int i = 0; i < 3; i++) {
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        for (int column = 0; column < 3; column++) {
            const int a = (column + 1) % 3, b = (column + 2) % 3;
            to[column][i] = m[j][a] * m[k][b] - m[j][b] * m[k][a];
        }
    }
    for (int i = 0; i < 3; i++)
        size += m[0][i] * to[i][0];
    if (!(fabsf(size) > 1.0e-20f))
        return false;
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 3; i++)
            to[row][i] /= size;
    for (int i = 0; i < 3; i++)
        to[3][i] = -(m[3][0] * to[0][i] + m[3][1] * to[1][i] + m[3][2] * to[2][i]);
    return true;
}

void cSoftRays::Add(const sRayMesh &mesh, const float (&world)[4][3], uint32_t object, eRayKind kind, eRaySides)
{
    if (mesh.scatters || mesh.count < 3 || mesh.numPoints == 0 || mesh.points >= MAX_MESHES || mesh.places == 0 || mesh.list == 0)
        return;
    sPlaced placed = {};
    if (!Invert(world, placed.thing.toThing))
        return;                                 // it is flat, or not there at all
    placed.mesh = Update(mesh);
    if (placed.mesh == NOTHING)
        return;
    sMesh &known = m_meshes[(size_t)placed.mesh];
    known.used = m_picture;
    for (int i = 0; i < 3; i++) {
        placed.box.low[i] = placed.box.high[i] = world[3][i];
        for (int row = 0; row < 3; row++) {
            const float a = known.box.low[row] * world[row][i], b = known.box.high[row] * world[row][i];
            placed.box.low[i] += std::min(a, b);
            placed.box.high[i] += std::max(a, b);
        }
    }
    placed.thing.first = (uint32_t)m_things.size();
    placed.thing.kind = (uint32_t)kind;
    AddThings(mesh, object);
    m_placed.push_back(placed);
}

// So that shaders find its tree in this picture. 0 = there is no memory for it
int cSoftRays::Place(sMesh &mesh, cVulkanStream &stream)
{
    if (mesh.part.block >= 0 || mesh.sent == m_picture)
        return 1;
    const size_t nodes = mesh.tree.m_nodes.size() * sizeof(sRayNode), triangles = mesh.tree.m_triangles.size() * sizeof(sRayTriangle);
    if (mesh.changes == 0) {                    // it is thought to stay
        if (!m_memory.TakeForBuffer(nodes + triangles, mesh.part))
            return 0;
        cSystemVector<unsigned char> data(nodes + triangles);
        memcpy(data.data(), mesh.tree.m_nodes.data(), nodes);
        memcpy(data.data() + nodes, mesh.tree.m_triangles.data(), triangles);
        m_sender.SendBuffer(m_memory, mesh.part, data.data(), data.size());
        mesh.nodes = m_memory.GetAddress(mesh.part);
        mesh.tree = cRayTree();
    } else {
        cVulkanStream::sPlace place = {};
        unsigned char *const room = static_cast<unsigned char *>(stream.Take(nodes + triangles, 16, place));
        if (room == 0)
            return 0;
        memcpy(room, mesh.tree.m_nodes.data(), nodes);
        memcpy(room + nodes, mesh.tree.m_triangles.data(), triangles);
        mesh.nodes = place.address;
        mesh.sent = m_picture;
    }
    mesh.triangleData = mesh.nodes + nodes;
    return 1;
}

VkDeviceAddress cSoftRays::Finish(cVulkanStream &stream)
{
    cTimed timed("Trees for rays");
    for (size_t i = 0; i < m_meshes.size(); i++)
        if (!m_meshes[i].isFree && m_meshes[i].used + FORGET_AFTER < m_picture)
            Drop((int)i);
    m_numMeshes = (int)std::count_if(m_meshes.begin(), m_meshes.end(), [](const sMesh &mesh) { return !mesh.isFree; });
    m_numThings += (int)m_placed.size();
    cSystemVector<sRayNode> nodes;
    cSystemVector<sThing> things;
    sSoftScene scene = {};
    for (int sky = 0; sky < 2; sky++) {
        cSystemVector<sRayBox> boxes;
        cSystemVector<size_t> numbers;
        for (size_t i = 0; i < m_placed.size(); i++)
            if ((m_placed[i].thing.kind == RAY_SKY) == (sky != 0) && Place(m_meshes[(size_t)m_placed[i].mesh], stream)) {
                boxes.push_back(m_placed[i].box);
                numbers.push_back(i);
            }
        cRayTree tree;
        tree.BuildOverBoxes(boxes, 1);
        const uint32_t firstNode = (uint32_t)nodes.size(), firstThing = (uint32_t)things.size();
        scene.roots[sky] = firstNode;
        for (sRayNode node : tree.m_nodes) {
            for (uint32_t &child : node.child)
                child += child >= RAY_LEAF ? firstThing : firstNode;
            nodes.push_back(node);
        }
        for (const uint32_t number : tree.m_order) {
            const sPlaced &placed = m_placed[numbers[number]];
            const sMesh &mesh = m_meshes[(size_t)placed.mesh];
            things.push_back(placed.thing);
            things.back().nodes = mesh.nodes;
            things.back().triangles = mesh.triangleData;
        }
    }
    m_placed.clear();
    if (things.empty())
        things.push_back(sThing());
    cVulkanStream::sPlace nodesPlace = {}, thingsPlace = {}, scenePlace = {};
    void *const nodesRoom = stream.Take(nodes.size() * sizeof(nodes[0]), 16, nodesPlace), *const thingsRoom = stream.Take(things.size() * sizeof(things[0]), 16, thingsPlace),
         *const sceneRoom = stream.Take(sizeof(scene), 16, scenePlace);
    if (nodesRoom == 0 || thingsRoom == 0 || sceneRoom == 0 || !SendThings(stream))
        return 0;
    memcpy(nodesRoom, nodes.data(), nodes.size() * sizeof(nodes[0]));
    memcpy(thingsRoom, things.data(), things.size() * sizeof(things[0]));
    scene.nodes = nodesPlace.address;
    scene.things = thingsPlace.address;
    memcpy(sceneRoom, &scene, sizeof(scene));
    return scenePlace.address;
}

void cSoftRays::TellMemory() const
{
    Times_Memory("Trees for rays", m_memory.GetUsed(), m_memory.GetTaken());
}
