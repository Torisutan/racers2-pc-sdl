// Brick Modifier.cpp - cLegoBrickObject's brick-editing surface. PS2 twin Brick Modifier.cpp.
// Backend base.
//
// OPENED AT t1240. The compiland's PC TU starts at the shared-header 2*PI constant 0x004037a0 and
// runs 0x004037b0..0x00403850 -- ChangeBrickModel, GetModelPointer, MoveThisBrick,
// PositionThisBrick -- ending where Lego Bricks.cpp's own block begins at 0x00403890.
//
// ⭐ include/LegoBricks.h HAD ALREADY RECORDED THE TRUTH: its declaration reads
//     void *GetModelPointer();   // 0x004037e0 (Brick Modifier.cpp; declared only)
// The DEFINITION nevertheless sat in src/brick/LegoBricks.cpp, so the header named the compiland
// and the filing ignored it. Found by tools/audit_obj_split.py --by-owner.

#include "LegoBricks.h"   // cLegoBrickObject (this method is declared there)
#include "RenderObject.h" // cRenderObject::m_model (+0x08)
#include "MathsConstants.h"

// cLegoBrickObject::ChangeBrickModel(int, int, cModel *)  (OG 0x004037b0, 0x2b bytes; PS2 0x002c0ea0) -- show
// another unique block's model on this brick and remember which block and rotation it came from. A null model
// leaves the brick as it is.
void cLegoBrickObject::ChangeBrickModel(int block, int rotation, cModel *model)
{
    if (model != 0) {
        m_renderObject->m_model = model;
        m_model = model;
        m_uniqueId = block;
        m_rotation = rotation;
    }
}

// cLegoBrickObject::GetModelPointer()  (OG 0x004037e0, 0x07 bytes) — the brick's model, reached through the
// sub-object @+0x48 (model @that+8).
void *cLegoBrickObject::GetModelPointer()
{
    return cObject::m_renderObject->m_model;
}

// cLegoBrickObject::MoveThisBrick(Vector &)  (PC 0x004037f0, PAL 0x002c0ee0) -- relative move.
void cLegoBrickObject::MoveThisBrick(Vector &d)
{
    Vector position = *GetPosition();
    position += d;
    SetPosition(position);
}

// cLegoBrickObject::PositionThisBrick(Vector &)  (PC 0x00403850, PAL 0x002c0f80) -- absolute move.
void cLegoBrickObject::PositionThisBrick(Vector &p)
{
    SetPosition(p);
}
