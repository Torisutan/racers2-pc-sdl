#ifndef LR2_POLYGON_VERTEX_H
#define LR2_POLYGON_VERTEX_H
#include "LayoutCheck.h"

#include "Maths.h"
#include "Overlay.h" // cTextureUV, cBGRA

// PS2 cPolygonVertex (ctor 0x00362f10): one UV entry at +0x10,
// stride 0x18. Position/colour/UV usage confirmed by Clouds InitialiseObject.
struct cPolygonVertex {
    Vector m_position;          // +0x00 [inferred]
    cBGRA m_colour;             // +0x0c [inferred]
    cTextureUV m_uv[1];         // +0x10 [inferred]
};
LR2_CHECK(sizeof(cPolygonVertex) == 0x18);

#endif
