// scFile Write.cpp -- copies of collision shells.
//
// Retail copies a shell by writing it into a block in the form of the file (cCollisionShell::Write 0x004fab00, scShape::Write
// 0x004fab80, scAABBtree::Write 0x004facd0, scTerrain::Write 0x004fade0, scMesh::Write 0x004fad40, scChilds::Write 0x004fa670)
// and reading it there again. The port copies the parts one by one, each at an address that suits its type.

#include "scFileRead.h"
#include "FileData.h"
#include "ScMesh.h"
#include "ScSphere.h"

#include <new>

template <class T> static T *CopyArray(cBlockLayout &layout, const T *from, int count)
{
    T *to = layout.Take<T>(count);
    if (to != 0) {
        for (int i = 0; i < count; i++)
            new (&to[i]) T(from[i]);
    }
    return to;
}

static void CopyMesh(cBlockLayout &layout, const scMesh &from, scMesh *to)
{
    scTriangle *triangles = CopyArray(layout, from.m_triangles, from.m_numTriangles);
    scVertex *vertices = CopyArray(layout, from.m_vertices, from.m_numVertices);
    if (to == 0)
        return;
    for (int i = 0; i < from.m_numTriangles; i++) {
        const scTriangle &triangle = from.m_triangles[i];
        if (triangle.v0 == 0)   // the triangles of the terrain get their corners in a query
            continue;
        triangles[i].v0 = vertices + (triangle.v0 - from.m_vertices);
        triangles[i].v1 = vertices + (triangle.v1 - from.m_vertices);
        triangles[i].v2 = vertices + (triangle.v2 - from.m_vertices);
    }
    to->m_triangles = triangles;
    to->m_vertices = vertices;
}

static cCollisionShell *CopyShell(cBlockLayout &layout, const cCollisionShell &from)
{
    cCollisionShell *shell = CopyArray(layout, &from, 1);
    const scShape &shape = from.m_shape;
    scAABBtree *tree = shape.m_tree != 0 ? CopyArray(layout, shape.m_tree, 1) : 0;
    scTerrain *terrain = shape.m_terrain != 0 ? CopyArray(layout, shape.m_terrain, 1) : 0;
    scSphere *spheres = CopyArray(layout, shape.m_spheres, shape.m_numSpheres);
    scOBox *boxes = CopyArray(layout, shape.m_boxes, shape.m_numBoxes);
    if (shape.m_tree != 0) {
        unsigned short *nodes = CopyArray(layout, shape.m_tree->m_nodes, shape.m_tree->m_numNodes);
        if (tree != 0)
            tree->m_nodes = nodes;
        CopyMesh(layout, shape.m_tree->m_mesh, tree != 0 ? &tree->m_mesh : 0);
    }
    if (shape.m_terrain != 0)
        CopyMesh(layout, shape.m_terrain->m_mesh, terrain != 0 ? &terrain->m_mesh : 0);
    if (shell != 0) {
        shell->m_unk4c = 0;
        shell->m_shape.m_tree = tree;
        shell->m_shape.m_terrain = terrain;
        shell->m_shape.m_spheres = spheres;
        shell->m_shape.m_boxes = boxes;
    }

    const scChilds &childs = from.m_childs;
    if (childs.m_numShells == 0)
        return shell;
    scPhysics *physics = CopyArray(layout, childs.m_physics, childs.m_numPhysics);
    int *index = CopyArray(layout, childs.m_index, childs.m_numPhysics);
    cCollisionShell **shells = CopyArray(layout, childs.m_shells, childs.m_numShells);
    for (int i = 0; i < childs.m_numShells; i++) {
        cCollisionShell *child = CopyShell(layout, *childs.m_shells[i]);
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

// A copy of the shell and all its parts in one block from the high heap; `size` is the size of the block.
cCollisionShell *cCollisionShell::Copy(const char *name, unsigned int &size) const
{
    cBlockLayout layout;
    CopyShell(layout, *this);
    cBlockLayout filled(cMemorySystem::GetMemorySys()->GetMemoryHigh((unsigned int)layout.used, name));
    size = (unsigned int)layout.used;
    return CopyShell(filled, *this);
}
