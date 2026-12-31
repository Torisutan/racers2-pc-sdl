#ifndef LR2_RAYTREE_H
#define LR2_RAYTREE_H

// A tree of boxes over triangles, or over things that have trees of their own, to follow rays without the help of the graphics card (follow.glsl). Knows nothing of Vulkan. Port only.
#include "SystemVector.h"

// As in follow.glsl. Each knows the boxes of both its children, so a ray only visits what it can meet.
struct sRayNode {
    float    low[2][3], high[2][3];
    uint32_t child[2];          // the number of a node, or RAY_LEAF + (how many - 1) * RAY_COUNT + the first one
};
enum : uint32_t { RAY_LEAF = 0x80000000u, RAY_COUNT = 0x10000000u, RAY_FIRST = RAY_COUNT - 1 };

struct sRayTriangle {
    float    start[3], second[3], third[3];     // the first corner, and the ways to the others
    uint32_t number, part;                      // which one it was. `part`: for who builds the tree, 0
};
struct sRayBox { float low[3], high[3]; };

struct cRayTree {
    enum { MOST_IN_LEAF = 4, DEEPEST = 40 };    // DEEPEST: so many nodes may wait while a ray is followed

    cSystemVector<sRayNode>     m_nodes;        // the first is the root, and children come after their parents. Never empty
    cSystemVector<sRayTriangle> m_triangles;    // in the order of the leaves. Only of Build
    cSystemVector<uint32_t>     m_order;        // which box or triangle that is
    sRayBox                     m_all;
    int                         m_depth;

    // `corners`: three numbers of points for each triangle, `places`: x, y and z of the first point, `step`: so many numbers from one to the next. `together`: so many that follow each other
    // are neighbours and stay in one leaf, at most 8, which is faster to build. 1 = nobody knows
    void Build(const float *places, size_t step, const uint32_t *corners, size_t numTriangles, size_t together = 1);
    // The same triangles have moved. The tree keeps its shape, which gets worse the farther they go.
    void Adapt(const float *places, size_t step, const uint32_t *corners);
    void BuildOverBoxes(const cSystemVector<sRayBox> &boxes, size_t most);          // `most`: in one leaf

private:
    struct sWork { uint32_t node; int side; size_t first, count; int depth; };
    bool   m_isEven = false;            // what comes lies evenly, like the ground: halves of the space are as good as the best split, and faster to find
    void   Split(const cSystemVector<sRayBox> &boxes, size_t most);
    size_t FindSplit(const cSystemVector<sRayBox> &boxes, size_t first, size_t count, size_t most, const sRayBox &middles, int depth);
    void   SetTriangle(size_t place, const float *places, size_t step, const uint32_t *corners);
};

#endif // LR2_RAYTREE_H
