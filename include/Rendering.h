// Rendering.h -- globals of the renderer's two compilands, Rendering.cpp and PCRendererSetup.cpp.

#ifndef LR2_RENDERING_H
#define LR2_RENDERING_H



void MultiplyMatrix(D3DMATRIX &a, const D3DMATRIX &b);         // 0x004ddeb0 [inferred] a = a * b
void CreateRotation(const Vector &angles, D3DMATRIX *matrix);  // 0x004dddc0 [inferred]
extern int g_hr;                         // 0x00653078
extern D3DMATRIX gEnvMapFlip;            // 0x0054add0 [inferred] identity with y negated
extern D3DFORMAT gDepthFormats16[6]; // 0x00549e00 [inferred]
extern int       gNumDepthFormats16; // 0x00549e18 [inferred]
extern D3DFORMAT gDepthFormats32[6]; // 0x00549e1c [inferred]
extern int       gNumDepthFormats32; // 0x00549e34 [inferred]
extern IDirect3DSurface8 *gScreenTarget; // 0x0067bd68 [inferred] render target replaced by SetRenderTarget
extern D3DVIEWPORT8 *gScreenViewport;    // 0x0067bd6c [inferred] its viewport
extern D3DTRANSFORMSTATETYPE gTextureTransforms[8]; // 0x0054ae10 [inferred] D3DTS_TEXTURE0..7
extern D3DMATRIX gSphereMapTransform;  // 0x0054ae30 [inferred] scale 0.25, offset 0.5
extern D3DMATRIX gSphereMapTransform2; // 0x0054ae70 [inferred] scale 0.5, offset 0.5

extern D3DPRIMITIVETYPE gD3DPrimitiveTypes[6]; // 0x00536bac [inferred name], indexed by ePrimitiveType

// 0x004ddad0 [inferred name], here and not in PS2Renderer.h: an inline more there changes BuildRenderSetup 0x004e2850.
inline void sPCTransforms::Multiply(D3DMATRIX *out, const D3DMATRIX *a, const D3DMATRIX *b)
{
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            out->m[i][j] = a->m[i][0] * b->m[0][j];
            out->m[i][j] += a->m[i][1] * b->m[1][j];
            out->m[i][j] += a->m[i][2] * b->m[2][j];
            out->m[i][j] += a->m[i][3] * b->m[3][j];
        }
}

#endif // LR2_RENDERING_H
