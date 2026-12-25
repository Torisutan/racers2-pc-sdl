#ifndef LR2_SKINPROCESS_H
#define LR2_SKINPROCESS_H
#include "LayoutCheck.h"

// Render skin read from a model's SKN0 chunk. Member and record names are [inferred].
#include "Maths.h"

struct cSkeleton;

// One influence of a bone on a vertex: the bone-local position plus a 8.8 fixed-point weight.
struct sBlendInfluence {
    Vector pos;                 // +0x00  position in that bone's space
    short  weight;              // +0x0c  fixed-point, scaled by 1/256
    short  bone;                // +0x0e  index into the bone array
};                              // +0x10

// A skinned vertex: up to two influences, the blended result, and the live influence count.
struct sBlendVertex {
    sBlendInfluence inf[2];     // +0x00, +0x10
    Vector          out;        // +0x20  written by ProcessBlendVertices
    short           count;      // +0x2c  1 => single bone (fast path), 2 => blended
    short           pad2e;      // +0x2e
};                              // +0x30

// One entry for each render group in the model's first detail level.
struct sSkinLookup {
    int vertexCount;
    short *lookup;          // blended vertex indices in render-buffer order
    Vector *positions;
};

struct cModel;
struct cFile;

struct cRenderSkin {
    cRenderSkin(cModel *model, cFile &file);    // 0x004e7f10
    ~cRenderSkin();                            // 0x004e8030
    void ProcessBlendVertices();               // 0x004e8090
    void UpdateModel();                        // 0x004e82b0

    cSkeleton *skel;            // +0x00
    cModel *model;              // +0x04
    int field08;                // +0x08, initialized to 1 [purpose unknown]
    int vertexCount;            // +0x0c
    int groupCount;             // +0x10
    int dirty;                  // +0x14
    sBlendVertex *verts;        // +0x18
    sSkinLookup *groups;        // +0x1c
};

LR2_CHECK(sizeof(cRenderSkin) == 0x20);
LR2_CHECK(sizeof(sSkinLookup) == 0x0c);
static_assert(sizeof(sBlendVertex) == 0x30, "the vertices are read from the file as a whole");

#endif // LR2_SKINPROCESS_H
