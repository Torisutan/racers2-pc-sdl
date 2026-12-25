#ifndef LR2_SHADOWINFO_H
#define LR2_SHADOWINFO_H

// sShadowInfo -- a model's shadow descriptor (0x38), owned by cModel::m_shadowInfo (@+0x28).
// PS2 oracle: Shadows.cpp (operator= 0x267720, SetDimensions 0x268570, SetNoOffset 0x268690,
// GetCorners 0x2686a0). Hoisted 2026-12-04 from the two identical .cpp-local views in
// src/models/Models.cpp and src/shadows/Shadows.cpp.
//
// Layout evidence (PC):
//  - size 0x38 + the full default state: the inline ctor that cModel::ReadShadowInfo 0x004c6e80
//    inlines after `push 0x38 / call operator new` (0,0,0,0,1,1.0f,1.0f,0,0,0,-1,0,0,0).
//  - +0x00/+0x08 edge table + count (stride 0x24, "Shadow edge info"), +0x04/+0x0c face table + count
//    (stride 0xc, "Shadow face info"): ReadShadowInfo / operator= 0x004c6d60.
//  - +0x14/+0x18 half extents (x/z, scaled), +0x1c..+0x24 centre offset: SetDimensions 0x004c75d0.
//  - +0x28 shadow texture handle (-1 = none), +0x2c texture-loaded mask, +0x30 tables-allocated mask,
//    +0x34 reference count (also the bit index of both masks): DeleteShadowInfo 0x004c6c90 / operator=.
// Member names are [inferred]; the PS2 has no field names for this struct.

#include "Maths.h"   // Vector

struct cBoundingBox;

struct sShadowInfo {
    void  *m_edges;         // +0x00  edge table (m_numEdges * 0x24)
    void  *m_faces;         // +0x04  face table (m_numFaces * 0xc)
    int    m_numEdges;      // +0x08
    int    m_numFaces;      // +0x0c
    int    m_enabled;       // +0x10  seeded to 1 [inferred]
    float  m_halfX;         // +0x14  SetDimensions: half x extent * scale
    float  m_halfZ;         // +0x18  SetDimensions: half z extent * scale
    Vector m_offset;        // +0x1c  SetDimensions: box centre (y forced 0)
    int    m_texture;       // +0x28  shadow texture handle, -1 = none
    unsigned m_texMask;     // +0x2c  bit m_refCount: texture loaded for this reference
    unsigned m_allocMask;   // +0x30  bit m_refCount: edge/face tables allocated for this reference
    int    m_refCount;      // +0x34

    sShadowInfo()
    {
        m_edges = 0; m_faces = 0; m_numEdges = 0; m_numFaces = 0;
        m_enabled = 1;
        m_halfX = 1.0f; m_halfZ = 1.0f;
        m_offset.x = 0; m_offset.y = 0; m_offset.z = 0;
        m_texture = -1;
        m_texMask = 0; m_allocMask = 0; m_refCount = 0;
    }

    sShadowInfo &operator=(const sShadowInfo &o);                    // 0x004c6d60
    void SetDimensions(cBoundingBox &box, float sx, float sz);       // 0x004c75d0
    void SetNoOffset();                                              // 0x004c7700
    void GetCorners(Vector *out);                                    // 0x004c7740
};

#endif
