// scFile Read.cpp — the collision shells of the model files.
//
// Retail reads the COLD chunk of a model as it is and turns the offsets in it into pointers (cCollisionShell::Read 0x004fa8f0,
// scShape::Read 0x004fa930, scAABBtree::Read 0x004fa9a0, scMesh::Read 0x004faa90, scTerrain::Read 0x004fad30,
// scTriangle::ResetIndices 0x004fa9e0, scChilds::Read 0x004fa790). That only works with 32-bit pointers in little-endian
// memory, so the port reads the chunk number by number and lays the shell out anew in one block.

#include "scFileRead.h"
#include "FileData.h"
#include "ScMesh.h"
#include "ScSphere.h"

#include <new>

// The sizes in the file.
enum {
    FILE_TREE_SIZE = 0x100,
    FILE_TERRAIN_SIZE = 0x14,
    FILE_VERTEX_SIZE = 0x18
};

static Vector ReadVector(cFileReader &file)
{
    const float x = file.Float();
    const float y = file.Float();
    const float z = file.Float();
    return Vector(x, y, z);
}

// The four words of a mesh. The two addresses are those of the program that wrote the file; the one of the vertices is the
// base of the corners of the triangles.
struct sFileMesh {
    uint32_t vertices;
    int      numVertices;
    int      numTriangles;

    void Read(cFileReader &file)
    {
        file.Skip(4);
        vertices = file.Unsigned();
        numVertices = file.Int();
        numTriangles = file.Int();
    }
};

// The triangles and vertices of a mesh, after the block in which its four words are.
static void ReadMesh(cFileReader &file, cBlockLayout &layout, const sFileMesh &header, scMesh *mesh)
{
    if (header.numTriangles < 0 || header.numVertices < 0) {
        file.failed = true;
        return;
    }
    scTriangle *triangles = layout.Take<scTriangle>((size_t)header.numTriangles);
    scVertex *vertices = layout.Take<scVertex>((size_t)header.numVertices);
    for (int i = 0; i < header.numTriangles && !file.failed; i++) {
        uint32_t corner[3];
        for (int k = 0; k < 3; k++) {
            corner[k] = (file.Unsigned() - header.vertices) / FILE_VERTEX_SIZE;
            if (corner[k] >= (uint32_t)header.numVertices)
                file.failed = true;
        }
        const Vector normal = ReadVector(file);
        const float planeK = file.Float();
        if (triangles != 0 && !file.failed) {
            scTriangle *triangle = new (&triangles[i]) scTriangle;
            triangle->v0 = &vertices[corner[0]];
            triangle->v1 = &vertices[corner[1]];
            triangle->v2 = &vertices[corner[2]];
            triangle->normal = normal;
            triangle->planeK = planeK;
        }
    }
    for (int i = 0; i < header.numVertices && !file.failed; i++) {
        const Vector a = ReadVector(file);
        const Vector b = ReadVector(file);
        if (vertices != 0)
            new (&vertices[i]) scVertex(a, b);
    }
    if (mesh != 0) {
        mesh->m_triangles = triangles;
        mesh->m_vertices = vertices;
        mesh->m_numTriangles = header.numTriangles;
        mesh->m_numVertices = header.numVertices;
    }
}

struct sFileTree {
    int       numNodes;
    sFileMesh mesh;

    void Read(cFileReader &file, scAABBtree *tree)
    {
        file.Skip(4);
        numNodes = file.Int();
        mesh.Read(file);
        const Vector centre = ReadVector(file);
        const Vector halfSize = ReadVector(file);
        file.Skip(FILE_TREE_SIZE - 0x30);   // what follows is worked out again (GetSubdivisionInfo)
        if (tree != 0) {
            tree->m_box.m_centre = centre;
            tree->m_box.m_halfSize = halfSize;
        }
    }
};

static cCollisionShell *ReadShell(cFileReader &file, cBlockLayout &layout)
{
    if (file.Int() != 0x82) {
        file.failed = true;
        return 0;
    }
    cCollisionShell *shell = layout.Take<cCollisionShell>(1);
    if (shell != 0)
        new (shell) cCollisionShell;

    const bool hasTree = file.Unsigned() != 0;
    const bool hasTerrain = file.Unsigned() != 0;
    file.Skip(8);
    const int numSpheres = file.Int();
    const int numBoxes = file.Int();
    const float radius = file.Float();
    const Vector low = ReadVector(file);
    const Vector high = ReadVector(file);
    file.Skip(8);
    const int numPhysics = file.Int();
    file.Skip(4);
    const int numShells = file.Int();
    file.Skip(4);
    if (numSpheres < 0 || numBoxes < 0 || numPhysics < 0 || numShells < 0)
        file.failed = true;
    if (file.failed)
        return 0;

    scAABBtree *tree = hasTree ? layout.Take<scAABBtree>(1) : 0;
    scTerrain *terrain = hasTerrain ? layout.Take<scTerrain>(1) : 0;
    if (tree != 0)
        new (tree) scAABBtree;
    if (terrain != 0)
        new (terrain) scTerrain;
    sFileTree treeHeader = {};
    sFileMesh terrainHeader = {};
    if (hasTree)
        treeHeader.Read(file, tree);
    if (hasTerrain) {
        file.Skip(FILE_TERRAIN_SIZE - 0x10);
        terrainHeader.Read(file);
    }

    scSphere *spheres = layout.Take<scSphere>((size_t)numSpheres);
    for (int i = 0; i < numSpheres && !file.failed; i++) {
        const Vector centre = ReadVector(file);
        const float size = file.Float();
        const float squared = file.Float();
        if (spheres != 0) {
            scSphere *sphere = new (&spheres[i]) scSphere;
            sphere->centre = centre;
            sphere->radius = size;
            sphere->radiusSquared = squared;
        }
    }
    scOBox *boxes = layout.Take<scOBox>((size_t)numBoxes);
    for (int i = 0; i < numBoxes && !file.failed; i++) {
        Vector part[5];
        for (int k = 0; k < 5; k++)
            part[k] = ReadVector(file);
        if (boxes != 0) {
            scOBox *box = new (&boxes[i]) scOBox;
            box->m_centre = part[0];
            for (int k = 0; k < 3; k++)
                box->m_axis[k] = part[1 + k];
            box->m_halfExtent = part[4];
        }
    }

    if (hasTree) {
        if (treeHeader.numNodes < 0) {
            file.failed = true;
            return 0;
        }
        unsigned short *nodes = layout.Take<unsigned short>((size_t)treeHeader.numNodes);
        for (int i = 0; i < treeHeader.numNodes && !file.failed; i++) {
            const uint16_t node = file.Word();
            if (nodes != 0)
                nodes[i] = node;
        }
        if (tree != 0) {
            tree->m_nodes = nodes;
            tree->m_numNodes = treeHeader.numNodes;
        }
        ReadMesh(file, layout, treeHeader.mesh, tree != 0 ? &tree->m_mesh : 0);
        if (tree != 0)
            tree->GetSubdivisionInfo();
    }
    if (hasTerrain)
        ReadMesh(file, layout, terrainHeader, terrain != 0 ? &terrain->m_mesh : 0);

    if (shell != 0) {
        shell->m_shape.m_tree = tree;
        shell->m_shape.m_terrain = terrain;
        shell->m_shape.m_spheres = spheres;
        shell->m_shape.m_boxes = boxes;
        shell->m_shape.m_numSpheres = numSpheres;
        shell->m_shape.m_numBoxes = numBoxes;
        shell->m_bound.radius = radius;
        shell->m_bound.min = low;
        shell->m_bound.max = high;
        shell->m_childs.m_numPhysics = numPhysics;
        shell->m_childs.m_numShells = numShells;
    }
    if (numShells == 0)
        return shell;

    scPhysics *physics = layout.Take<scPhysics>((size_t)numPhysics);
    for (int i = 0; i < numPhysics && !file.failed; i++) {
        const Vector position = ReadVector(file);
        Matrix rotation;
        for (int k = 0; k < 9; k++)
            rotation.m[k] = file.Float();
        if (physics != 0) {
            scPhysics *entry = new (&physics[i]) scPhysics;
            entry->pos = position;
            entry->mat = rotation;
        }
    }
    int *index = layout.Take<int>((size_t)numPhysics);
    for (int i = 0; i < numPhysics && !file.failed; i++) {
        const int child = file.Int();
        if (child < 0 || child >= numShells)
            file.failed = true;
        if (index != 0)
            index[i] = child;
    }
    cCollisionShell **shells = layout.Take<cCollisionShell *>((size_t)numShells);
    file.Skip(4 * (size_t)numShells);
    for (int i = 0; i < numShells && !file.failed; i++) {
        cCollisionShell *child = ReadShell(file, layout);
        if (shells != 0)
            shells[i] = child;
    }
    if (shell != 0) {
        shell->m_childs.m_physics = physics;
        shell->m_childs.m_index = index;
        shell->m_childs.m_shells = shells;
    }
    return shell;
}

// The shell of a COLD chunk in one block from the high heap, or 0 if the chunk is damaged. `size` is the size of the block.
cCollisionShell *cCollisionShell::Read(const void *chunk, int chunkSize, unsigned int &size)
{
    size = 0;
    cFileReader count(chunk, (size_t)chunkSize);
    cBlockLayout layout;
    ReadShell(count, layout);
    if (count.failed)
        return 0;
    cBlockLayout filled(cMemorySystem::GetMemorySys()->GetMemoryHigh(layout.used, "New Collision Data"));
    cFileReader file(chunk, (size_t)chunkSize);
    size = (unsigned int)layout.used;
    return ReadShell(file, filled);
}
