#ifndef LR2_TEXTUREUV_H
#define LR2_TEXTUREUV_H

// cTextureUV: eight-byte value shared by overlays and vertex buffers.
// PAL cPolygonVertex ctor 0x362f10 and PC 0x46ae60 prove the empty constructor;
// PC vertex setters 0x4ab7f0/0x4ab820 copy both words. FLOAT components (2026-12-11): the arithmetic-use
// evidence is cShockwaveRing::FillRingVertexBuffer 0x0048ab80, which steps the u/v it hands to
// cVertexBuffer::SetTextureCoord (slot 36) by 0.25f / 0.5f; the overlay UV corners are floats too.
struct cTextureUV {
    float u, v;
    cTextureUV() {}
    cTextureUV(float _u, float _v) : u(_u), v(_v) {}
    // [inferred] cWaterCourse::InitialiseObject 0x00500c7d: only the operator keeps retail's order of the two sums and the
    // stores between them; written out per component in seven orders, at the same inline budget, it does not.
    cTextureUV &operator+=(const cTextureUV &o)
    {
        u += o.u;
        v += o.v;
        return *this;
    }
};

#endif
