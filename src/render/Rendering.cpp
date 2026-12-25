
// Rendering.cpp -- the PC / Direct3D8 backend of LR2.MAP's `cRenderer` (the DX8 twin of the PS2
// build's "PS2 Rendering.cpp"). SAME renderer as the PS2 build with a DX8 device swapped in for the
// PS2's VU/VIF/GIF backend, so class + high-level methods carry their real PS2 names; only the leaf
// IDirect3DDevice8 COM calls have no PS2 twin (-> d3d8.h). Byte-match target. Backend base.
//
// SCOPE (2026-07-08 render/textures de-dup, docs/ai/kickoff-textures-render-dedup.md): this TU is the
// Rendering.cpp .obj ONLY -- device-state caches, viewport, format helpers, the tiny vtable accessors,
// and the array-element/sub-object ctors. The cRenderer texture/material surface (AddTexture /
// LoadTexture / SetDelayedTextureLoading / GetTextureBind / GetMaterial / the cMaterial + cBaseTexture
// methods) that a naming session had reconstructed here has moved to its true home,
// src/textures/Textures.cpp; the projected-shadow AddTerrainToShadowList moved to src/shadows/.
// Renamed from PCRendering.cpp to match the OG .obj now that only Rendering.cpp functions remain.
//
// The other half of the renderer, 0x004ab420..0x004aeca0, is an .obj of its own: PCRendererSetup.cpp.
//
// ============================================================================================
// ANCHORING (verified in Ghidra, LEGO Racers 2.exe, 2026-07-08)
// --------------------------------------------------------------------------------------------
//  * Class = cRenderer. Ctor FUN_004ab9e0 ends with `*this = &PTR_FUN_00535554`, so the primary
//    vtable base is 0x00535554 and vtable[0] = FUN_004ac130 (the D3D8 device-init: Direct3DCreate8
//    @0x4ac3aa -> IDirect3D8::CreateDevice). cRenderer is a monolithic god-object (~0xc8000 bytes;
//    embeds the VB/IB pools + render-state shadow arrays).
//  * Object fingerprint:
//        this+0x7ac  IDirect3D8*        (= Direct3DCreate8 result, param_1[0x1eb])
//        this+0x7b0  IDirect3DDevice8*  (created device,          param_1[0x1ec])   <- pDevice
//        this+0x820  cRenderObject*-ish current-object ptr (its +0x444 = D3D caps/flags word)
//        this+0xc734c  renderStateShadow[]       (dword per D3DRS; FUN_004adba0 invalidates w/0x12345678)
//        this+0xc75fc  per-stage "sampler dirty" markers (8 dwords)
//        this+0xc761c  cached current SetStreamSource vertex buffer
//        this+0xc7620  cached current SetVertexShader/FVF handle
//        this+0xc7624  textureStageStateShadow[8*32]  (index = (stage<<5)|type)
//
// DX8 IDirect3DDevice8 vtable slot -> method (from docs/reference/dx8/include/d3d8.h; byte-off = slot*4).
// Slots observed across the render cluster (FUN_004ac130 / FUN_004e5f90 / FUN_004adfe0 / FUN_004ae010):
//        +0x10 s4  GetAvailableTextureMem     +0xa8 s42 SetMaterial
//        +0x5c s23 CreateVertexBuffer         +0xc8 s50 SetRenderState          <- FUN_004adfe0
//        +0x60 s24 CreateIndexBuffer          +0xf4 s61 SetTexture
//        +0x100 s64 ValidateDevice            +0xfc s63 SetTextureStageState    <- FUN_004ae310
//        +0x130 s76 SetVertexShader           +0x14c s83 SetStreamSource        +0x154 s85 SetIndices
// IDirect3D8 (this+0x7ac): +0x20 s8 GetAdapterDisplayMode, +0x2c s11 CheckDeviceMultiSampleType,
//        +0x3c s15 CreateDevice.
// ============================================================================================

#include "FMemcpy.h"   // fmemcpy -- the OG copies with the jecxz-guarded rep movsd/movsb helper
#include "PortableMaths.h"
#include "StateHash.h"
void SaveBackBuffer(const char *name);   // Screenshot.cpp
#include "PlatformWindow.h"
#include "PlatformTime.h"
#include "FMemset.h"   // fmemset -- the engine's fast fill
#include "FMemclear.h" // fmemclear -- the zero-fill twin (GetScreenResolution)
#include <windows.h>
#include <d3d8.h>
#include <string.h>
#include <math.h>
#include "VertexBuffer.h"
#include "PrimitiveBuffer.h"
#include "Texture.h"   // cPS2Texture -- the element type of the renderer's 800-entry texture array

#include "PS2Renderer.h"
#include "Maths.h"


#include "Rendering.h"
#include "MathsConstants.h"   // TWOPI: start-up code 0x004dc580 -> 0x0067bc74

#include "Camera.h"   // g_screenSize @0x0065307c -- the display-settings block
#include "RenderQuad.h"   // cPolygon and its records

D3DTRANSFORMSTATETYPE gTextureTransforms[8] = {   // 0x0054ae10
    D3DTS_TEXTURE0, D3DTS_TEXTURE1, D3DTS_TEXTURE2, D3DTS_TEXTURE3,
    D3DTS_TEXTURE4, D3DTS_TEXTURE5, D3DTS_TEXTURE6, D3DTS_TEXTURE7
};
D3DMATRIX gSphereMapTransform = {   // 0x0054ae30
    0.25f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.25f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.5f, 0.5f, 0.0f, 1.0f,
};
D3DMATRIX gSphereMapTransform2 = {   // 0x0054ae70
    0.5f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.5f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.5f, 0.5f, 0.0f, 1.0f,
};

// [inferred] Cotangent of a half view angle; both projection scales go through it.
inline float Cot(float angle)
{
    float c = (float)Cos(angle);
    float s = (float)Sin(angle);
    return c / s;
}

// cPS2Renderer::CreateBumpMapDirections(cRenderGroup&)  (0x004de460, slot 33; an empty stub on PS2, 0x00227570). For a
// group with a bump map: find the directions in which u and v grow on every face, then give each vertex the sum of its
// faces' directions, two unit vectors per vertex. Not needed where the card can do DOTPRODUCT3.
void cPS2Renderer::CreateBumpMapDirections(cRenderGroup &group)
{
    if (IsDotProduct3Available() == 1)
        return;
    group.fc->GetVertexSize();
    Vector s;
    Vector t;
    cTextureBlend *blend = group.m_textureBlends.GetBlend(0);
    unsigned int i;
    float length;
    int uvSet;
    if (blend)
        uvSet = blend->m_state.m_b6 & 15;
    else
        uvSet = 15;
    cVertexBuffer *vertices = group.fc;
    cPrimitiveBuffer *primitives = group.f10;
    if (primitives->m_type != 0 || group.m_bumpVectors != 0)
        return;
    group.m_bumpVectors = (Vector *)cMemorySystem::GetMemorySys()->GetMemoryHigh(group.GetNumVertices() * 2 * sizeof(Vector), "Bump map vectors");
    Vector *faceDirections = (Vector *)cMemorySystem::GetMemorySys()->GetMemory(group.GetNumPrimitives() * 2 * sizeof(Vector), "FaceDirections");
    unsigned short *index = primitives->indexBase;
    Vector *sOut = faceDirections;
    Vector *tOut = faceDirections + group.f0;
    if (vertices->Open(0, group.GetNumVertices(), 0, 0) == 1) {
        for (i = 0; i < group.f0; i++) {
            Vector *p0 = vertices->GetVector(*index);
            cTextureUV *uv0 = vertices->GetTextureCoord(*index++, 0);
            Vector *p1 = vertices->GetVector(*index);
            cTextureUV *uv1 = vertices->GetTextureCoord(*index++, 0);
            Vector *p2 = vertices->GetVector(*index);
            cTextureUV *uv2 = vertices->GetTextureCoord(*index++, 0);
            float dx1 = p0->x - p1->x;
            float dy1 = p0->y - p1->y;
            float dz1 = p0->z - p1->z;
            float du1 = uv0[uvSet].u - uv1[uvSet].u;
            float dv1 = uv0[uvSet].v - uv1[uvSet].v;
            float dx2 = p1->x - p2->x;
            float dy2 = p1->y - p2->y;
            float dz2 = p1->z - p2->z;
            float du2 = uv1[uvSet].u - uv2[uvSet].u;
            float dv2 = uv1[uvSet].v - uv2[uvSet].v;
            s.x = dv2 * dx1 - dx2 * dv1;
            s.y = dv2 * dy1 - dy2 * dv1;
            s.z = dv2 * dz1 - dz2 * dv1;
            t.x = dx2 * du1 - du2 * dx1;
            t.y = dy2 * du1 - du2 * dy1;
            t.z = dz2 * du1 - du2 * dz1;
            if ((length = SquareRoot(s.GetLengthSquared())) > 0.0001f)
                s *= 1.0f / length;
            if ((length = SquareRoot(t.GetLengthSquared())) > 0.0001f)
                t *= 1.0f / length;
            *sOut++ = s;
            *tOut++ = t;
        }
        group.fc->Close(0);
    }
    tOut = faceDirections + group.f0;
    Vector *out = group.m_bumpVectors;
    for (i = 0; i < group.f2; i++) {
        s = Vector(0.0f, 0.0f, 0.0f);
        t = Vector(0.0f, 0.0f, 0.0f);
        index = primitives->indexBase;
        for (unsigned int face = 0; face < group.f0; face++) {
            for (int corner = 0; corner < 3; corner++) {
                if (*index++ == i) {
                    s += faceDirections[face];
                    t += tOut[face];
                }
            }
        }
        if ((length = SquareRoot(s.GetLengthSquared())) > 0.0001f)
            s *= 1.0f / length;
        if ((length = SquareRoot(t.GetLengthSquared())) > 0.0001f)
            t *= 1.0f / length;
        *out++ = s;
        *out++ = t;
    }
    cMemorySystem::GetMemorySys()->FreeMemory(faceDirections);
}

static float gBumpLightAngle;       // 0x0067bd60
static float gBumpMapLightAngle;    // 0x0067bd64

// The texture coordinate set of a map, 15 if the group has no such map. [inferred] The block occurs twice below.
static inline int GetTextureCoordSet(cTextureBlends &blends, int mapType)
{
    cTextureBlend *blend = blends.GetBlend(mapType);
    if (blend)
        return blend->m_state.m_b6 & 15;
    return 15;
}

// cPS2Renderer::CreateBumpMapCoords(cRenderGroup&)  (0x004de990) [inferred name], PC only. With dot-product blending the
// light direction goes into the vertex colours, otherwise into the texture coordinates of the bump map (map type 3).
// Open (journal bumpcoords-getblend-budget): the original calls GetBlend for the base map and for the texture and
// expands it only for the bump map's coordinate set; here all three are expanded.
void cPS2Renderer::CreateBumpMapCoords(cRenderGroup &group)
{
    if (IsDotProduct3Available() == 1) {
        cVertexBuffer *vertices = group.GetVertexBuffer();
        int numVertices = vertices->GetNumVertices();
        Matrix world;
        world.Set(0, 0, transforms.world._11);
        world.Set(1, 0, transforms.world._12);
        world.Set(2, 0, transforms.world._13);
        world.Set(0, 1, transforms.world._21);
        world.Set(1, 1, transforms.world._22);
        world.Set(2, 1, transforms.world._23);
        world.Set(0, 2, transforms.world._31);
        world.Set(1, 2, transforms.world._32);
        world.Set(2, 2, transforms.world._33);
        Vector light;
        light.x = (float)Sin(gBumpLightAngle);
        light.y = 1.0f;
        light.z = (float)Cos(gBumpLightAngle);
        light.Normalise();
        gBumpLightAngle += 0.02f;
        Vector normal;
        Matrix toLight;
        toLight.CreateReorientationMatrix(Vector(0.0f, 1.0f, 0.0f), light);
        Matrix rotation;
        rotation.GetMatMul(toLight, world);
        vertices->SetDirectAccess(1);
        if (vertices->Open(0, numVertices, 0, 0) == 1) {
            vertices->SetVertex(0);
            for (int i = 0; i < numVertices; i++) {
                normal = *vertices->GetNormal();
                normal *= rotation;
                cBGRA colour;
                colour.r = FloatToInt(normal.x * 127.0f + 128.0f);
                colour.g = FloatToInt(normal.z * 127.0f + 128.0f);
                colour.b = FloatToInt(normal.y * 127.0f + 128.0f);
                vertices->SetColour(colour);
                vertices->SetNextVertex();
            }
            vertices->Close(1);
        }
        vertices->SetDirectAccess(0);
    } else {
        Vector *directions = group.m_bumpVectors;
        cTextureBlends &blends = group.m_textureBlends;
        int baseSet = GetTextureCoordSet(blends, 0);
        int bumpSet = GetTextureCoordSet(blends, 3);
        cVertexBuffer *vertices = group.GetVertexBuffer();
        Matrix world;
        world.Set(0, 0, transforms.world._11);
        world.Set(1, 0, transforms.world._21);
        world.Set(2, 0, transforms.world._31);
        world.Set(0, 1, transforms.world._12);
        world.Set(1, 1, transforms.world._22);
        world.Set(2, 1, transforms.world._32);
        world.Set(0, 2, transforms.world._13);
        world.Set(1, 2, transforms.world._23);
        world.Set(2, 2, transforms.world._33);
        if (baseSet == 15 || bumpSet == 15 || directions == 0)
            return;
        cTextureBlend *blend = group.m_textureBlends.GetBlend(3);
        cPS2Texture *texture = &resourcePool[stageTexPool[1 + (blend ? blend->m_state.m_texture : -1)]];
        float texelU = 1.0f / texture->m_width;
        float texelV = 1.0f / texture->m_height;
        Vector light;
        light.x = (float)Sin(gBumpMapLightAngle);
        light.y = 1.0f;
        light.z = (float)Cos(gBumpMapLightAngle);
        light.Normalise();
        gBumpMapLightAngle += 0.002f;
        light *= world;
        if (vertices->Open(0, group.GetNumVertices(), 0, 0) == 1) {
            vertices->SetVertex(0);
            for (unsigned int i = 0; i < group.f2; i++) {
                float u = light.Dot(*directions++);
                float v = light.Dot(*directions++);
                cTextureUV uv = *vertices->GetTextureCoord(baseSet);
                uv.u += u * texelU;
                uv.v += v * texelV;
                vertices->SetTextureCoord(bumpSet, uv);
                vertices->SetNextVertex();
            }
            group.GetVertexBuffer()->Close(1);
        }
    }
}

// cPS2Renderer::SetProjectionMatrix(float, float, float, float, float, int)  (0x004de2e0, slot 10; PS2 0x00225cb0).
// cCamera::Use passes (fov or altFov, two view angles, near, far, projection mode). Mode 0 is the flat projection:
// `scale` sizes both axes and depth is squeezed to 0.0001. field_80c flips the x axis and with it the cull side.
void cPS2Renderer::SetProjectionMatrix(float scale, float fovX, float fovY, float nearClip, float farClip,
                                       int perspective)
{
    fmemset(&transforms.projection, 0, sizeof(transforms.projection));
    transforms.nearClipDistance = nearClip;
    transforms.farClipDistance = farClip;

    if (perspective) {
        float depth = farClip / (farClip - nearClip);
        transforms.projection._11 = Cot(fovX * 0.5f);
        transforms.projection._22 = Cot(fovY * 0.5f);
        transforms.projection._33 = depth;
        transforms.projection._34 = 1.0f;
        transforms.projection._43 = -(depth * nearClip);
    } else {
        float aspect = g_screenSize->aspect;
        transforms.projection._11 = aspect * scale;
        transforms.projection._22 = scale;
        transforms.projection._33 = 0.0001f;
        transforms.projection._44 = 1.0f;
    }

    SetRenderState(D3DRS_CULLMODE, GetCullMode());
    transforms.projectedPixelScale = transforms.projection._11 * (400.0f * ((float)(unsigned int)g_screenSize->w / 640.0f));
    if (field_80c == 1)
        transforms.projection._11 *= -1.0f;
    pDevice->SetTransform(D3DTS_PROJECTION, &transforms.projection);
}

// cPS2Renderer::SetFogRange  (0x004dc790; PS2 name) -- set the fog range
// (D3DRS_FOGSTART=36 / D3DRS_FOGEND=37, DWord-encoded floats) through the write-through cache.
void cPS2Renderer::SetFogRange(float start, float end)
{
    SetRenderState(D3DRS_FOGSTART, *(DWord *)&start);
    SetRenderState(D3DRS_FOGEND, *(DWord *)&end);
}

// cPS2Renderer::SetZBuffer  (0x004dc7f0; PS2 name) -- enable/disable the depth
// buffer through the write-through cache: enable -> ZENABLE=1, ZWRITEENABLE=1, ZFUNC=D3DCMP_LESSEQUAL(4);
// disable -> ZENABLE=0, ZWRITEENABLE=0.
void cPS2Renderer::SetZBuffer(int enable)
{
    if (enable == 1) {
        SetRenderState(D3DRS_ZENABLE, 1);
        SetRenderState(D3DRS_ZWRITEENABLE, 1);
        SetRenderState(D3DRS_ZFUNC, 4);
    } else {
        SetRenderState(D3DRS_ZENABLE, 0);
        SetRenderState(D3DRS_ZWRITEENABLE, 0);
    }
}

// cPS2Renderer::SetZBufferWriteOnly  (0x004dc900; PS2 name) -- force the depth mode used
// for depth-writing overlays: D3DRS_ZWRITEENABLE=1 and D3DRS_ZFUNC=D3DCMP_ALWAYS(8), through the cache.
void cPS2Renderer::SetZBufferWriteOnly()
{
    SetRenderState(D3DRS_ZWRITEENABLE, 1);
    SetRenderState(D3DRS_ZFUNC, 8);          // D3DCMP_ALWAYS
}

// FUN_004dc590 [inferred -- PC-only DX8 TSS programming, no PS2 twin] -- program the per-stage
// texture-coordinate-transform states (TEXCOORDINDEX 0x10 / TEXTURETRANSFORMFLAGS 0x11) for all 8
// stages from the current object's D3D caps/flags word, through the write-through TSS cache.
// mode==1: "enable" pass -- gate on flag bits 0x2000000 (stage 0x10) / 0x200 (stage 0x11), value 2.
// otherwise: "restore" pass -- gate on bits 0x1000000 / 0x100, value 1. The flags word is re-read for
// each test (the intervening device vcall may alias). Double-index shadow access lets the compiler
// preserve the slot address in a register across the value re-load.
void cPS2Renderer::SetTexCoordTransformStages(int mode)
{
    unsigned int stage;

    if (mode == 1) {
        stage = 0;
        do {
            if ((pCurObject->caps.TextureFilterCaps & 0x2000000) && tssShadow[(stage << 5) | 0x10] != 2) {
                tssShadow[(stage << 5) | 0x10] = 2;
                pDevice->SetTextureStageState(stage, (D3DTEXTURESTAGESTATETYPE)0x10, 2);
            }
            if ((pCurObject->caps.TextureFilterCaps & 0x200) && tssShadow[(stage << 5) | 0x11] != 2) {
                tssShadow[(stage << 5) | 0x11] = 2;
                pDevice->SetTextureStageState(stage, (D3DTEXTURESTAGESTATETYPE)0x11, 2);
            }
            stage++;
        } while (stage < 8);
        return;
    }

    stage = 0;
    do {
        if ((pCurObject->caps.TextureFilterCaps & 0x1000000) && tssShadow[(stage << 5) | 0x10] != 1) {
            tssShadow[(stage << 5) | 0x10] = 1;
            pDevice->SetTextureStageState(stage, (D3DTEXTURESTAGESTATETYPE)0x10, 1);
        }
        if ((pCurObject->caps.TextureFilterCaps & 0x100) && tssShadow[(stage << 5) | 0x11] != 1) {
            tssShadow[(stage << 5) | 0x11] = 1;
            pDevice->SetTextureStageState(stage, (D3DTEXTURESTAGESTATETYPE)0x11, 1);
        }
        stage++;
    } while (stage < 8);
}

// cPS2Renderer::SetFog  (0x004dc6e0, slot 65; PS2 name) --
// enable/disable fog (D3DRS_FOGENABLE=28) through the write-through render-state cache.
void cPS2Renderer::SetFog(int enable)
{
    if (enable == 1)
        SetRenderState(D3DRS_FOGENABLE, 1);
    else
        SetRenderState(D3DRS_FOGENABLE, 0);
}

// cPS2Renderer::SetTransparency  (0x004dccc0, slot 50; PS2 name) --
// program the alpha-blend SRCBLEND(0x13)/DESTBLEND(0x14) factors for a blend `mode` (with an override
// from field_c6288/c628c). mode 0 = opaque (alpha-blend off, alpha-test on, zwrite on); non-zero modes
// are translucency presets sharing the "alpha-blend on, alpha-test off, zwrite off" tail. Every write
// goes through the write-through SetRenderState cache; MSVC's /Ob2 budget inlines the leading ones and
// emits the tail (and case 5) as real calls -- the same inline-split behaviour as FlushRenderStates.
void cPS2Renderer::SetTransparency(int mode)
{
    if (blendOverrideOn == 1)
        mode = blendOverrideMode;

    if (mode == 0) {
        SetRenderState(0x1b, 0);
        SetRenderState(0xf, 1);
        SetRenderState(0xe, 1);
        return;
    }

    switch (mode) {
    case 1:
    case 7:
        SetRenderState(0x13, 5);
        SetRenderState(0x14, 6);
        break;
    case 3:
        SetRenderState(0x13, 5);
        SetRenderState(0x14, 2);
        break;
    case 2:
        SetRenderState(0x13, 2);
        SetRenderState(0x14, 4);
        break;
    case 4:
        SetRenderState(0x13, 2);
        SetRenderState(0x14, 2);
        break;
    case 6:
        SetRenderState(0x13, 1);
        SetRenderState(0x14, 4);
        break;
    case 5:
        SetRenderState(0x13, 1);
        SetRenderState(0x14, 6);
        break;
    }

    SetRenderState(0x1b, 1);
    SetRenderState(0xf, 0);
    SetRenderState(0xe, 0);
}

// cPS2Renderer::SetStencilWriteOp  (0x004deff0, slot 37; PS2 name) -- set a stencil
// operation through the render-state shadow cache (direct device SetRenderState, device slot 50/+0xc8).
// `which` selects the state: 0->STENCILFAIL(0x35), 1->STENCILZFAIL(0x36), 2->STENCILPASS(0x37). `mode`
// selects the D3DSTENCILOP value (0->KEEP(1), 1->ZERO(2), 2->REPLACE(3) [+ STENCILREF(0x39)=ref],
// 3->INCRSAT(4), 4->DECRSAT(5), 5->INVERT(6), 6->INCR(7), 7->DECR(8)). Gated on field_24570==1.
void cPS2Renderer::SetStencilWriteOp(int which, int mode, int ref)
{
    if (field_24570 != 1)
        return;

    D3DRENDERSTATETYPE state;
    switch (which) {
    case 0:
        state = D3DRS_STENCILFAIL;
        break;
    case 1:
        state = D3DRS_STENCILZFAIL;
        break;
    case 2:
        state = D3DRS_STENCILPASS;
        break;
    }

    switch (mode) {
    case 0:
        SetRenderState(state, D3DSTENCILOP_KEEP);
        break;
    case 1:
        SetRenderState(state, D3DSTENCILOP_ZERO);
        break;
    case 2:
        SetRenderState(state, D3DSTENCILOP_REPLACE);
        SetRenderState(D3DRS_STENCILREF, ref);
        break;
    case 3:
        SetRenderState(state, D3DSTENCILOP_INCRSAT);
        break;
    case 4:
        SetRenderState(state, D3DSTENCILOP_DECRSAT);
        break;
    case 5:
        SetRenderState(state, D3DSTENCILOP_INVERT);
        break;
    case 6:
        SetRenderState(state, D3DSTENCILOP_INCR);
        break;
    case 7:
        SetRenderState(state, D3DSTENCILOP_DECR);
        break;
    }
}

// cPS2Renderer::SetStencilTestOp(eStencilTestOp)  (0x004deed0, slot 36; PS2 0x2275b0 is a void stub) --
// set D3DRS_STENCILFUNC (0x38) to D3DCMP_(op + 1) through the render-state shadow cache, gated on
// field_24570 == 1. Same case shape as SetStencilWriteOp below.
void cPS2Renderer::SetStencilTestOp(eStencilTestOp op)
{
    int v;

    if (field_24570 != 1)
        return;

    switch (op) {
    case STENCIL_TEST_NEVER:
        if (rsShadow[0x38] == 1)
            return;
        rsShadow[0x38] = 1;
        pDevice->SetRenderState((D3DRENDERSTATETYPE)0x38, 1);
        return;
    case STENCIL_TEST_LESS:
        v = 2;
        if (rsShadow[0x38] == 2)
            return;
        break;
    case STENCIL_TEST_EQUAL:
        v = 3;
        if (rsShadow[0x38] == 3)
            return;
        break;
    case STENCIL_TEST_LESSEQUAL:
        v = 4;
        if (rsShadow[0x38] == 4)
            return;
        break;
    case STENCIL_TEST_GREATER:
        v = 5;
        if (rsShadow[0x38] == 5)
            return;
        break;
    case STENCIL_TEST_NOTEQUAL:
        v = 6;
        if (rsShadow[0x38] == 6)
            return;
        break;
    case STENCIL_TEST_GREATEREQUAL:
        if (rsShadow[0x38] == 7)
            return;
        rsShadow[0x38] = 7;
        pDevice->SetRenderState((D3DRENDERSTATETYPE)0x38, 7);
        return;
    case STENCIL_TEST_ALWAYS:
        v = 8;
        if (rsShadow[0x38] == 8)
            return;
        break;
    default:
        return;
    }

    rsShadow[0x38] = v;
    pDevice->SetRenderState((D3DRENDERSTATETYPE)0x38, v);
}

// cPS2Renderer::SetStencilWrites  (0x004dee90, slot 35; PS2 name) -- when field_24570==1,
// reset the per-stage texture-filter state (own vtable slot 37) for stages 0, 1 and 2. Ignores its arg.
void cPS2Renderer::SetStencilWrites(int)
{
    if (field_24570 == 1) {
        SetStencilWriteOp(0, 0, 0);
        SetStencilWriteOp(1, 0, 0);
        SetStencilWriteOp(2, 0, 0);
    }
}

// cPS2Renderer::SetStencilBuffer  (0x004dee20, slot 34; PS2 name) --
// set D3DRS 0x34 (rsShadow[0x34]=0xc741c) through the write-through cache: 1 when mode==1 AND the
// field at this+0x24570 is 1, else 0.
void cPS2Renderer::SetStencilBuffer(int mode)
{
    if (mode == 1 && field_24570 == 1)
        SetRenderState(0x34, 1);
    else
        SetRenderState(0x34, 0);
}

// cPS2Renderer::RemoveMaterialColourOverride  (0x004df220, slot 49; PS2 name) -- clear the color-override
// enable flag at this+0xc6274 (inverse of SetMaterialColourOverride).
void cPS2Renderer::RemoveMaterialColourOverride()
{
    colorOverrideOn = 0;
}

// cPS2Renderer::SetTransparencyOverride  (0x004df230, slot 51; PS2 name) -- enable the blend-mode
// override (this+0xc6288 = 1) and store the forced mode (this+0xc628c). SetTransparency consults these.
void cPS2Renderer::SetTransparencyOverride(int mode)
{
    blendOverrideOn = 1;
    blendOverrideMode = mode;
}

// cPS2Renderer::RemoveTransparencyOverride  (0x004df250, slot 52; PS2 name) -- clear the blend-mode
// override flag at this+0xc6288.
void cPS2Renderer::RemoveTransparencyOverride()
{
    blendOverrideOn = 0;
}

// cPS2Renderer::SetZBufferBias  (0x004dc8c0, slot 39; PS2 name) --
// set D3DRS 0x2f (rsShadow[0x2f]=0xc7408) through the write-through cache, clamping the value to 0x10.
void cPS2Renderer::SetZBufferBias(unsigned int bias)
{
    if (bias > 0x10)
        bias = 0x10;
    SetRenderState(0x2f, bias);
}

// cPS2Renderer::SetSkyBoxClearsZBuffer  (0x004dc960, slot 41; PS2 name) -- increment the counter at
// this+0xc6268 when `enable` is non-zero, decrement it otherwise.
void cPS2Renderer::SetSkyBoxClearsZBuffer(unsigned int enable)
{
    if (enable)
        counterC6268++;
    else
        counterC6268--;
}

// cPS2Renderer::SkyBoxClearsZBuffer  (0x004dc990, slot 42; PS2 name) -- true only when
// field_c626c == 3 and the counter at this+0xc6268 is non-zero.
int cPS2Renderer::SkyBoxClearsZBuffer()
{
    if (field_c626c != 3)
        return 0;
    return 0 < (unsigned int)counterC6268;
}

// cPS2Renderer::SetFogColour  (0x004dc740, slot 66; PS2 name) --
// set the fog color (D3DRS_FOGCOLOR=34) through the write-through cache, swapping the low three bytes
// of `color` (b0<<16 | b1<<8 | b2) -- an RGB<->BGR reorder into D3DCOLOR order.
void cPS2Renderer::SetFogColour(cRGBA colour)
{
    SetRenderState(D3DRS_FOGCOLOR, (((colour.r << 8) | colour.g) << 8) | colour.b);
}

// [inferred, inlining evidence only] CalculateMatrices 0x004abf00 expands sPCTransforms::Multiply three times, so that is an
// inline; ProcessPoint calls it, which VC6 does only when two more inline calls follow. The rest of the function is the test
// against the screen, so they are taken to be these.
inline int GetScreenWidth() { return g_screenSize->w; }
inline int GetScreenHeight() { return g_screenSize->h; }

// cPS2Renderer::ProcessPoint(const Vector&,Vector&)  (0x004dd9f0, slot 21; PS2 0x00311d90). Projects `in`
// to pixels and reports whether it lands on screen. The CalculateMatrices call is the header inline,
// expanded in place (no virtual dispatch), exactly as the OG shows it.
int cPS2Renderer::ProcessPoint(const Vector &in, Vector &out)
{
    cPS2Renderer::CalculateMatrices();
    if (TransformProjectAndScale(in, out) > 0.0f) {
        if (out.x >= 0.0f && out.y >= 0.0f && out.x < GetScreenWidth() && out.y < GetScreenHeight())
            return 1;
    }
    return 0;
}

// cPS2Renderer::GetProjectedSize(float,float)  (0x004ddb30, slot 22; PS2 0x002267c0). Screen size of an
// object of `size` at `depth`, the depth clamped to the near clip. PS2 scales by |proj| / (h/2); the PC
// reads the projection's x scale directly and flips its sign in mirrored mode (field_80c == 1).
float cPS2Renderer::GetProjectedSize(float size, float depth)
{
    if (depth < transforms.nearClipDistance)
        depth = transforms.nearClipDistance;
    float scale = transforms.projection._11;
    if (field_80c == 1)
        scale = -scale;
    return size * (scale / depth);
}

// cPS2Renderer::TransformVector(const Vector&,Vector&)  (0x004ddb70, slot 23; PS2 0x00311e70). Takes a point into view
// space with the world*view matrix. Inline assembly: the matrix is read off the global renderer, not `this`, and the three
// sums run side by side on the x87 stack. The next two functions do the same sums in C++, one after the other.
void cPS2Renderer::TransformVector(const Vector &in, Vector &out)
{
    __asm {
        mov   edx, in
        mov   eax, out
        fld   dword ptr [edx]
        fmul  gMDRenderer.transforms.worldView._11
        fld   dword ptr [edx]
        fmul  gMDRenderer.transforms.worldView._12
        fld   dword ptr [edx]
        fmul  gMDRenderer.transforms.worldView._13
        fld   dword ptr [edx+4]
        fmul  gMDRenderer.transforms.worldView._21
        fld   dword ptr [edx+4]
        fmul  gMDRenderer.transforms.worldView._22
        fld   dword ptr [edx+4]
        fmul  gMDRenderer.transforms.worldView._23
        fxch  st(2)
        faddp st(5), st
        faddp st(3), st
        faddp st(1), st
        fld   dword ptr [edx+8]
        fmul  gMDRenderer.transforms.worldView._31
        fld   dword ptr [edx+8]
        fmul  gMDRenderer.transforms.worldView._32
        fld   dword ptr [edx+8]
        fmul  gMDRenderer.transforms.worldView._33
        fxch  st(2)
        faddp st(5), st
        faddp st(3), st
        faddp st(1), st
        fxch  st(2)
        fadd  gMDRenderer.transforms.worldView._41
        fxch  st(1)
        fadd  gMDRenderer.transforms.worldView._42
        fxch  st(2)
        fadd  gMDRenderer.transforms.worldView._43
        fxch  st(1)
        fstp  dword ptr [eax]
        fstp  dword ptr [eax+8]
        fstp  dword ptr [eax+4]
    }
}

// cPS2Renderer::TransformAndProject(const Vector&,Vector&)  (0x004ddc00, slot 24; PS2 0x00311ee0). Run `in`
// through the combined world*view*projection matrix; in front of the eye divide by w and hand back 1/w,
// otherwise hand back w itself (callers test the sign, FlareFX). PS2 does the same on VU0. The matrix is
// read straight off the member each time: a `const D3DMATRIX &` alias reorders VC6's sums (79.0%).
float cPS2Renderer::TransformAndProject(const Vector &in, Vector &out)
{
    out.x = in.x * transforms.worldViewProjection._11
            + in.y * transforms.worldViewProjection._21
            + in.z * transforms.worldViewProjection._31;
    out.y = in.x * transforms.worldViewProjection._12
            + in.y * transforms.worldViewProjection._22
            + in.z * transforms.worldViewProjection._32;
    out.z = in.x * transforms.worldViewProjection._13
            + in.y * transforms.worldViewProjection._23
            + in.z * transforms.worldViewProjection._33;
    float w = in.x * transforms.worldViewProjection._14
              + in.y * transforms.worldViewProjection._24
              + in.z * transforms.worldViewProjection._34;
    out.x += transforms.worldViewProjection._41;
    out.y += transforms.worldViewProjection._42;
    out.z += transforms.worldViewProjection._43;
    w += transforms.worldViewProjection._44;
    if (w > 0.0f) {
        w = 1.0f / w;
        out.x *= w;
        out.y *= w;
        out.z *= w;
    }
    return w;
}

// cPS2Renderer::TransformProjectAndScale(const Vector&,Vector&)  (0x004ddce0, slot 25; PS2 0x00311fe0). The
// same as TransformAndProject through the world-to-screen matrix, so `out` lands in pixels; ProcessPoint
// tests the returned value for > 0.
float cPS2Renderer::TransformProjectAndScale(const Vector &in, Vector &out)
{
    out.x = in.x * transforms.worldToScreen._11
            + in.y * transforms.worldToScreen._21
            + in.z * transforms.worldToScreen._31;
    out.y = in.x * transforms.worldToScreen._12
            + in.y * transforms.worldToScreen._22
            + in.z * transforms.worldToScreen._32;
    out.z = in.x * transforms.worldToScreen._13
            + in.y * transforms.worldToScreen._23
            + in.z * transforms.worldToScreen._33;
    float w = in.x * transforms.worldToScreen._14
              + in.y * transforms.worldToScreen._24
              + in.z * transforms.worldToScreen._34;
    out.x += transforms.worldToScreen._41;
    out.y += transforms.worldToScreen._42;
    out.z += transforms.worldToScreen._43;
    w += transforms.worldToScreen._44;
    if (w > 0.0f) {
        w = 1.0f / w;
        out.x *= w;
        out.y *= w;
        out.z *= w;
    }
    return w;
}

// cPS2Renderer::SetTextureCoordModifier(cTextureBlend*,eTextureModifier)  (0x004dfd10, slot 72; PAL 0x227700
// is an empty platform stub). Picks the stage's coordinate-generation nibble (high 4 bits of m_b6): map
// type 1 -> 3; map type 9 -> 1 when modifier 1 is asked for and the bound texture has flag bit 3, else 3;
// anything else -> 0.
void cPS2Renderer::SetTextureCoordModifier(cTextureBlend *blend, eTextureModifier modifier)
{
    int coord = 0;
    if (blend->m_mapType == 1 || blend->m_mapType == 9) {
        if (blend->m_mapType == 9 && resourcePool[blend->m_state.m_texture].m_bit3 == 1)
            coord = (modifier == 1) ? 0x10 : 0x30;
        else
            coord = 0x30;
    }
    blend->m_state.m_b6 = (blend->m_state.m_b6 & 0xf) | coord;
}

// PC-only statistics implementation (0x004dd240); PAL slot76 is a zeroing stub.
// Names of the report and sampling timestamp are [inferred].
static sGraphicsPerformance g_graphicsPerformance; // 0x0067bc78
static unsigned long g_performanceSampleTime;     // 0x0067bd5c

// Empty: 0x00479030, called at 0x004ab54c.
cPCPerformanceCounters::~cPCPerformanceCounters()
{
}

void cPCPerformanceCounters::Read(sGraphicsPerformance &stats)
{
    unsigned long now = PlatformMilliseconds();
    if (g_performanceSampleTime == 0)
        fmemset(&g_graphicsPerformance, 0, sizeof(g_graphicsPerformance));

    if (now - g_performanceSampleTime > 1000) {
        if (g_performanceSampleTime != 0) {
            g_graphicsPerformance.values[0] = (float)(frameCount - previousFrameCount);
            g_graphicsPerformance.values[1] = (float)(primitiveCount - previousPrimitiveCount);
            g_graphicsPerformance.values[2] = g_graphicsPerformance.values[0] > 0.0f
                ? g_graphicsPerformance.values[1] / g_graphicsPerformance.values[0]
                : g_graphicsPerformance.values[1];
            unsigned int changes = 0;
            for (int i = 0; i < 8; ++i)
                changes += textureChanges[i].first - previousTextureChanges[i].first;
            g_graphicsPerformance.values[3] = g_graphicsPerformance.values[0] > 0.0f
                ? (float)changes / g_graphicsPerformance.values[0] : (float)changes;
            g_graphicsPerformance.values[5] = g_graphicsPerformance.values[0] > 0.0f
                ? (float)(finalCounter.first - previousFinalCounter.first) / g_graphicsPerformance.values[0]
                : (float)(finalCounter.first - previousFinalCounter.first);
        }
        previousPrimitiveCount = primitiveCount;
        previousFrameCount = frameCount;
        fmemcpy(previousStateChanges, stateChanges, sizeof(stateChanges));
        fmemcpy(previousTextureChanges, textureChanges, sizeof(textureChanges));
        fmemcpy(&previousFinalCounter, &finalCounter, sizeof(finalCounter));
        g_performanceSampleTime = now;
    }
    stats = g_graphicsPerformance;
}

// 0x004de110 (slot 13; PS2 SetNoWorldMatrix__12cPS2RendererFv 0x002264f0) -- copy the stored
// 4x4 world matrix (this+0x73c) into the active matrix slot (this+0x57c) and push it to the device
// (IDirect3DDevice8::SetTransform, D3DTS_WORLD, device slot 37 / +0x94), then clear this+0x788.
//
// The copy is inline assembly (owner-approved 22.12.2026, this function only, pinned in tools/user_rulings.py): retail
// keeps both pointers in the frame (0x004de121, 0x004de12a), then runs `mov ecx,10h / mov edi,[dest] / mov esi,[source] /
// rep movsd`. For an assignment or memcpy of 0x40 bytes VC6 loads esi and edi directly and makes no ebp frame, and
// fmemcpy has the jecxz guards and the byte tail that are missing here.
void cPS2Renderer::SetNoWorldMatrix()
{
    D3DMATRIX *source = &transforms.storedWorld;
    D3DMATRIX *dest = &transforms.world;
    __asm {
        mov   ecx, 10h
        mov   edi, dest
        mov   esi, source
        rep   movsd
    }
    pDevice->SetTransform(D3DTS_WORLD, &transforms.world);
    transforms.valid = 0;
}

// [inferred helpers] A D3D matrix from a game rotation (column vectors) and a translation.
static inline float GetElement(const Matrix &matrix, int row, int column) { return matrix.m[row * 3 + column]; }
static inline void SetTransformMatrix(D3DMATRIX *out, const Matrix &rotation, const Vector &position)
{
    out->_11 = GetElement(rotation, 0, 0);
    out->_12 = GetElement(rotation, 1, 0);
    out->_13 = GetElement(rotation, 2, 0);
    out->_21 = GetElement(rotation, 0, 1);
    out->_22 = GetElement(rotation, 1, 1);
    out->_23 = GetElement(rotation, 2, 1);
    out->_31 = GetElement(rotation, 0, 2);
    out->_32 = GetElement(rotation, 1, 2);
    out->_33 = GetElement(rotation, 2, 2);
    out->_41 = position.x;
    out->_42 = position.y;
    out->_43 = position.z;
    out->_34 = 0.0f;
    out->_24 = 0.0f;
    out->_14 = 0.0f;
    out->_44 = 1.0f;
}

// cPS2Renderer::SetWorldMatrix(const Quaternion*,const Vector*)  (0x004ddf30, emitted slot 11; PS2 0x2266c0, which makes a Matrix and
// calls the other overload). The sums are those of Matrix::operator=(const Quaternion &), written straight into the world matrix.
void cPS2Renderer::SetWorldMatrix(const Quaternion *rotation, const Vector *position)
{
    const Quaternion &q = *rotation;
    float w2 = 2.0f * q.w;
    float xx = 2.0f * q.x * q.x;
    float yy = 2.0f * q.y * q.y;
    float zz = 2.0f * q.z * q.z;
    float wx = w2 * q.x;
    float wy = w2 * q.y;
    float wz = w2 * q.z;
    float xy = 2.0f * (q.x * q.y);
    float xz = 2.0f * (q.x * q.z);
    float yz = 2.0f * (q.y * q.z);
    transforms.world._11 = 1.0f - yy - zz;
    transforms.world._21 = xy - wz;
    transforms.world._31 = xz + wy;
    transforms.world._12 = xy + wz;
    transforms.world._22 = 1.0f - xx - zz;
    transforms.world._32 = yz - wx;
    transforms.world._13 = xz - wy;
    transforms.world._23 = yz + wx;
    transforms.world._33 = 1.0f - xx - yy;
    transforms.world._41 = position->x;
    transforms.world._42 = position->y;
    transforms.world._43 = position->z;
    transforms.world._44 = 1.0f;
    transforms.world._34 = 0.0f;
    transforms.world._24 = 0.0f;
    transforms.world._14 = 0.0f;
    pDevice->SetTransform(D3DTS_WORLD, &transforms.world);
    transforms.valid = 0;
}

// cPS2Renderer::SetWorldMatrix(const Matrix*,const Vector*)  (0x004de080, emitted slot 12; PS2 0x226560).
// (PS2 also builds the inverse.)
void cPS2Renderer::SetWorldMatrix(const Matrix *rotation, const Vector *position)
{
    SetTransformMatrix(&transforms.world, *rotation, *position);
    pDevice->SetTransform(D3DTS_WORLD, &transforms.world);
    transforms.valid = 0;
}


// cPS2Renderer::SetMaterialColourOverride  (0x004df190, slot 48; PS2 name) -- unpack a packed RGBA
// color into four floats at this+0xc6278.. (each byte / 255) and set the enable flag at this+0xc6274.
void cPS2Renderer::SetMaterialColourOverride(cRGBA colour)
{
    colorOverrideOn = 1;
    colorOverride.r = colour.r * (1.0f / 255.0f);
    colorOverride.g = colour.g * (1.0f / 255.0f);
    colorOverride.b = colour.b * (1.0f / 255.0f);
    colorOverride.a = colour.a * (1.0f / 255.0f);
}

// 0x004e18a0. PAL 0x00207260: transpose the 3x3 into the DX8 map transform.
void cPS2Renderer::SetMapTypeTransform(eMapType idx, Matrix &mat, Vector &trans)
{
    sXformSlot &slot = xformSlots[idx];
    SetTransformMatrix(&slot.matrix, mat, trans);
    slot.active = 1;
    xformDirty = 1;
}

// cPS2Renderer::DisplayBackSurface  (0x004dfb20, slot 9; PS2 name) -- present the back
// buffer (IDirect3DDevice8::Present, device slot 15 / +0x3c) and invalidate all 8 sampler-dirty markers.
int cPS2Renderer::DisplayBackSurface()
{
    int i;

    char picture[32];
    if (StateHash_PictureDue(picture))
        SaveBackBuffer(picture);
    pDevice->Present(0, 0, 0, 0);
    for (i = 0; i < 8; i++)
        samplerDirty[i] = 0x12345678;
    return 1;
}

// cPS2Renderer::FinishRendering  (0x004dd230, slot 4; PS2 name) -- end the D3D scene
// (IDirect3DDevice8::EndScene, device slot 35 / +0x8c).
int cPS2Renderer::FinishRendering()
{
    return pDevice->EndScene();
}

// ---------------------------------------------------------------------------------------------
#include "FloatToInt.h"   // FloatToInt (attested header inline, fld/fistp)

// 0x004dfec0. PC-only ambient-colour upload; the PS2 light writes gPS2AmbLight instead.
// Names inferred from cAmbientLight's caller and the D3DRS_AMBIENT device operation.
void cPS2Renderer::SetAmbientColour(const sColour &colour)
{
    ambientColour = colour;
    ambientBGRA.r = FloatToInt(colour.r * 255.0f);
    ambientBGRA.g = FloatToInt(colour.g * 255.0f);
    ambientBGRA.b = FloatToInt(colour.b * 255.0f);
    ambientBGRA.a = FloatToInt(colour.a * 255.0f);
    SetRenderState(D3DRS_AMBIENT, *(DWord *)&ambientBGRA);
}

#include "Application.h" // cApplication::GetApp(): GetGraphicsSettings/GetAppName/IsEditor/RenderingOptions
#include "RenderGroup.h" // cRenderGroup + sRenderGroupRec (canonical spine header)
#include "TGAReader.h"   // cBitmap -- the white 4 x 4 texture

#include "Particles.h"

// 0x004df6b0. PAL 0x002c9950: PC binds state through DX8 and ignores the sizes.
void cPS2Renderer::SetupParticleRendering(int texture, eTransparencyType mode, float, float)
{
    FlushParticles();
    SetTransparency(mode);
    PrepareMovieTexture(texture);
}

// 0x004df6e0. PAL 0x002ca180 uses the same calls after a platform-specific depth test.
void cPS2Renderer::RenderParticleSetup(cParticle &particle)
{
    float width = particle.m_f38;
    float height = particle.m_size;
    SetupParticleRendering(particle.m_tex.m_handle, particle.m_mode, width, height);
    RenderParticle(particle);
}

// 0x004df760. [inferred] Flush batched particle quads, then discard/relock their VB.
// This is a PC DX8 operation; the PS2 setup uses its GS stream instead.
HRESULT g_particleDrawResult; // 0x0067bd58
void cPS2Renderer::FlushParticles()
{
    if (particleVertexCount != 0) {
        particleVB->Unlock();
        g_particleDrawResult = pDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0,
            particleVertexCount, 0, particleVertexCount >> 1);
        particleVertexCount = 0;
        particleVB->Lock(0, 0x10000, &particleData, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
    }
}

// cPS2Renderer::RenderLineList(Vector*,int)  (0x004e02d0, slot 78; PS2 0x227740 is a void stub). Draw `count`
// points as `count / 2` unlit, untextured, unblended position-only lines with z-bias 2, then restore bias and
// lighting.
void cPS2Renderer::RenderLineList(Vector *points, int count)
{
    cachedStreamVB = 0;
    if (cachedVShader != D3DFVF_XYZ) {
        cachedVShader = D3DFVF_XYZ;
        pDevice->SetVertexShader(D3DFVF_XYZ);
    }
    PrepareMovieTexture(-1);
    SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
    SetRenderState(D3DRS_LIGHTING, 0);
    SetZBufferBias(2);
    g_particleDrawResult = pDevice->DrawPrimitiveUP(D3DPT_LINELIST, count / 2, points, sizeof(Vector));
    SetZBufferBias(0);
    SetRenderState(D3DRS_LIGHTING, 1);
}

// cPS2Renderer::SetRenderPipeline(eRenderPipeline)  (0x004e0560, slot 73; PS2 0x00227190, PS2 Renderer Setup.cpp).
// PS2 shape: END_CURRENT (14) maps the open pipeline (odd) to its closing one (+1), anything else returns
// without recording; then one switch over the pipeline; every handled path records it. The PC adds the 9/10 pair
// and cases 11..13; PS2 Begin/FinishParticleRendering (PS2 Particles.cpp, another TU) are cases 5/6 written in
// place. The SetRenderState / SetStreamSource expansions vs calls are the inline budget, not the source.
void cPS2Renderer::SetRenderPipeline(eRenderPipeline pipeline)
{
    static eRenderPipeline LastType;   // 0x0067bd70; PS2 LastType$2960 (guarded local)
    static DWord stencilRef;                  // 0x0067bd74 [inferred name] PC-only, pipelines 11/12

    if (pipeline == RENDER_PIPELINE_END_CURRENT) {
        switch (LastType) {
        case 1: pipeline = (eRenderPipeline)2; break;
        case 3: pipeline = (eRenderPipeline)4; break;
        case 5: pipeline = (eRenderPipeline)6; break;
        case 7: pipeline = (eRenderPipeline)8; break;
        case 9: pipeline = (eRenderPipeline)10; break;
        default: return;
        }
    }

    switch (pipeline) {
    case 1:
        SetZBuffer(0);
        if (field_c7ec8 == 0)
            SetStencilWrites(0);
        SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
        SetRenderState(D3DRS_SPECULARENABLE, 0);
        SetRenderState(D3DRS_LIGHTING, 0);
        PrepareMovieTexture(-1);
        break;
    case 2:
        SetRenderState(D3DRS_LIGHTING, 1);
        SetZBuffer(1);
        break;
    case 3: {
        cPS2VertexBuffer *vb = field_c7eec;
        SetStreamSource((IDirect3DVertexBuffer8 *)vb->GetHardwareBuffer(), vb->GetVertexSize(), vb->m_storage->fvf);
        GetDevice()->SetIndices((IDirect3DIndexBuffer8 *)field_c7ef0->GetHardwareBuffer(), 0);
        PrepareMovieTexture(-1);
        SetRenderState(D3DRS_SPECULARENABLE, 0);
        SetRenderState(D3DRS_LIGHTING, 0);
        SetRenderState(D3DRS_ZWRITEENABLE, 0);
        if (field_c7ec8 == 0) {
            SetRenderState(D3DRS_STENCILENABLE, 1);
            SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
            SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
            SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
            SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
        }
        SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
        SetRenderState(D3DRS_ALPHATESTENABLE, 0);
        SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
        SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        break;
    }
    case 4:
        if (field_c7ec8 == 0) {
            SetRenderState(D3DRS_STENCILENABLE, 0);
            SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
            SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
            SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
            SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
        }
        SetRenderState(D3DRS_LIGHTING, 1);
        break;
    case RENDER_PIPELINE_BEGIN_PARTICLES:
        SetNoWorldMatrix();
        SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        SetRenderState(D3DRS_SPECULARENABLE, 0);
        SetRenderState(D3DRS_LIGHTING, 0);
        SetStreamSource(particleVB, 0x20, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
        transforms.Calculate();
        GetDevice()->SetIndices((IDirect3DIndexBuffer8 *)field_c7efc->GetHardwareBuffer(), 0);
        particleVB->Lock(0, 0x10000, &particleData, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
        break;
    case RENDER_PIPELINE_END_PARTICLES:
        FlushParticles();
        particleVB->Unlock();
        SetRenderState(D3DRS_LIGHTING, 1);
        SetRenderState(D3DRS_CULLMODE, GetCullMode());
        break;
    case 7:
        SetRenderState(D3DRS_SPECULARENABLE, 0);
        SetRenderState(D3DRS_LIGHTING, 0);
        SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        SetNoWorldMatrix();
        PrepareMovieTexture(-1);
        break;
    case 8:
        SetRenderState(D3DRS_CULLMODE, GetCullMode());
        SetRenderState(D3DRS_LIGHTING, 1);
        field_c7a24 = -1;
        break;
    case 9:
        SetZBuffer(0);
        SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
        break;
    case 10:
        SetRenderState(D3DRS_CULLMODE, GetCullMode());
        SetZBuffer(1);
        break;
    case 11:
        field_c7ec8 = 1;
        stencilRef = 0;
        SetRenderState(D3DRS_STENCILENABLE, 1);
        SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
        SetRenderState(D3DRS_STENCILREF, stencilRef);
        SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
        SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
        SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
        SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
        break;
    case 12:
        SetRenderState(D3DRS_STENCILREF, ++stencilRef);
        break;
    case 13:
        SetRenderState(D3DRS_CULLMODE, GetCullMode());
        SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
        break;
    }
    LastType = pipeline;
}

// [inferred] The vertices of a polygon that already is in screen space.
struct sPolygonScreenVertex {
    float      x, y, z, rhw;
    cBGRA      diffuse;
    cTextureUV uv;
};
struct sPolygonScreenVertex2 {
    float      x, y, z, rhw;
    cBGRA      diffuse;
    cTextureUV uv, uv2;
};

// sRenderQuad setters (declared in RenderQuad.h, see the note there).
inline void sRenderQuad::SetTexture(int material, const cTextureUV &low, const cTextureUV &high)
{
    m_material = material;
    v[0].u = low.u;
    v[1].u = high.u;
    v[2].u = low.u;
    v[3].u = high.u;
    v[0].v = low.v;
    v[1].v = low.v;
    v[2].v = high.v;
    v[3].v = high.v;
}
inline void sRenderQuad::SetCorners(const sPoint &low, const sPoint &high)
{
    v[0].pos.x = low.x;
    v[1].pos.x = high.x;
    v[2].pos.x = low.x;
    v[3].pos.x = high.x;
    v[0].pos.y = low.y;
    v[1].pos.y = low.y;
    v[2].pos.y = high.y;
    v[3].pos.y = high.y;
}
inline void sRenderQuad::SetDepth(float z)
{
    v[0].pos.z = z;
    v[1].pos.z = z;
    v[2].pos.z = z;
    v[3].pos.z = z;
}

// cPS2Renderer::EraseBackSurface(unsigned int)  (0x004dc9b0, slot 8; PS2 0x00227470, PS2 Renderer Setup.cpp, empty there).
// Bit 0 = colour, 1 = depth, 2 = stencil. Bit 3 clears by drawing a black quad over the whole target instead of calling Clear.
// The retail code never releases the surface that GetRenderTarget returns.
// PackColour [inferred name]: retail converts blue, green, red, alpha, the order in which VC6 evaluates the arguments of a
// call (a, r, g, b). Written as one expression the order is the other way round.
static inline DWord PackColour(int a, int r, int g, int b)
{
    return ((((a << 8) | r) << 8 | g) << 8) | b;
}

int cPS2Renderer::EraseBackSurface(unsigned int what)
{
    if (what & 8) {
        sRenderQuad quad;
        IDirect3DSurface8 *surface;
        D3DSURFACE_DESC desc;
        GetDevice()->GetRenderTarget(&surface);
        surface->GetDesc(&desc);
        SetRenderPipeline(eRenderPipeline(7));
        SetZBuffer(0);
        SetRenderState(D3DRS_ZWRITEENABLE, (what >> 1) & 1);
        if ((what & 4) && field_24570 == 1) {
            SetRenderState(D3DRS_STENCILENABLE, 1);
            SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
            SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_ZERO);
        } else {
            SetRenderState(D3DRS_STENCILENABLE, 0);
        }
        quad.m_kind = 6;
        quad.m_mode = 0;
        quad.SetDepth(transforms.farClipDistance);
        quad.SetColour(cBGRA(0xff000000));
        quad.SetCorners(sPoint(0.0f, 0.0f), sPoint((float)(int)desc.Width, (float)(int)desc.Height));
        quad.SetTexture(-1, cTextureUV(0.0f, 0.0f), cTextureUV(0.0f, 0.0f));
        RenderPolygon(quad);
        SetZBuffer(1);
        SetRenderPipeline(eRenderPipeline(8));
        return 1;
    }

    DWord flags = 0;
    if (what & 1)
        flags = D3DCLEAR_TARGET;
    if (what & 2)
        flags |= D3DCLEAR_ZBUFFER;
    if ((what & 4) && field_24570 == 1)
        flags |= D3DCLEAR_STENCIL;
    if (flags != 0) {
        SetCurrentViewport(defaultViewport);
        g_particleDrawResult = GetDevice()->Clear(0, 0, flags, PackColour(FloatToInt(backgroundMaterial.Ambient.a * 255.0f), FloatToInt(backgroundMaterial.Ambient.r * 255.0f), FloatToInt(backgroundMaterial.Ambient.g * 255.0f), FloatToInt(backgroundMaterial.Ambient.b * 255.0f)), 1.0f, 0);
        if (g_particleDrawResult != 0)
            return 0;
    }
    return 1;
}

// cPS2Renderer::CreateNormalMap(const char*, cTGABitmap&)  (0x004db650, slot 55; PS2 0x00227670, PS2 Renderer Setup.cpp, empty
// there). Save a normal map made from the slopes of a height image: the palette brightness of an 8-bit one, the alpha of a
// 32-bit one. The 8-bit path does not wrap at the right edge, as in retail.
int cPS2Renderer::CreateNormalMap(const char *name, cTGABitmap &bitmap)
{
    cTGABitmap normalMap;
    if (bitmap.GetBitsPerPixel() != 8 && bitmap.GetBitsPerPixel() != 32)
        return 0;
    int width = bitmap.GetWidth();
    int height = bitmap.GetHeight();
    normalMap = bitmap;
    normalMap.SetNumColours(0);
    normalMap.SetBitsPerPixel(32);
    normalMap.SetPalette(0);
    normalMap.SetData(cMemorySystem::GetMemorySys()->GetMemoryHigh(width * height * 4, "Temporary normal map"));
    cBGRA *palette = (cBGRA *)bitmap.GetPalette();
    cBGRA *out = (cBGRA *)normalMap.GetData();
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            float here;
            float right;
            float below;
            if (bitmap.GetBitsPerPixel() == 8) {
                unsigned char *pixels = (unsigned char *)bitmap.GetMipMapData();
                int index = pixels[y * width + x];
                here = (palette[index].r + palette[index].g + palette[index].b) * (1.0f / 3.0f) * (1.0f / 255.0f);
                index = pixels[y * width + x + 1];
                right = (palette[index].r + palette[index].g + palette[index].b) * (1.0f / 3.0f) * (1.0f / 255.0f);
                index = pixels[(y + 1) % height * width + x];
                below = (palette[index].r + palette[index].g + palette[index].b) * (1.0f / 3.0f) * (1.0f / 255.0f);
            } else if (bitmap.GetBitsPerPixel() == 32) {
                cBGRA *pixels = (cBGRA *)bitmap.GetMipMapData();
                here = pixels[y * width + x].a * (1.0f / 255.0f);
                right = pixels[y * width + (x + 1) % width].a * (1.0f / 255.0f);
                below = pixels[(y + 1) % height * width + x].a * (1.0f / 255.0f);
            }
            sPoint delta;
            delta.x = (here - right) * 10.0f;
            delta.y = (here - below) * 10.0f;
            float scale = 1.0f / (float)sqrt(delta.x * delta.x + delta.y * delta.y + 1.0f);
            Vector normal;
            normal.Set(-(delta.x * scale), delta.y * scale, scale);
            out->r = FloatToInt(normal.x * 127.0f + 128.0f);
            out->g = FloatToInt(normal.y * 127.0f + 128.0f);
            out->b = FloatToInt(normal.z * 127.0f + 128.0f);
            out->a = 255;
            out++;
        }
    }
    normalMap.SaveFile(name);
    return 1;
}

// [inferred] The two coordinates of a point turned about the origin.
static inline float TurnedX(float x, float y, float s, float c)
{
    float along = x * c;
    float across = y * s;
    return along - across;
}
static inline float TurnedY(float x, float y, float s, float c)
{
    float along = y * c;
    float across = x * s;
    return across + along;
}

// cPS2Renderer::RenderOverlay(sOverlayProps &, cTextureBlends &)  (0x004df260, slot 61; PS2 0x00260280). Draw one overlay
// as a textured rectangle, cut to its clip window or turned about its centre.
// The angle is tested as an integer (0x004df3db). Near: `centre += half` loads centre.y first in retail (0x004df439), half.y here.
void cPS2Renderer::RenderOverlay(sOverlayProps &props, cTextureBlends &blends)
{
    sScreenVertex vertices[4];
    sOverlayProps clipped;
    sOverlayProps *overlay = &props;
    if (overlay->corner[0].x < overlay->clip[0].x || overlay->corner[0].y < overlay->clip[0].y ||
        overlay->corner[1].x > overlay->clip[1].x || overlay->corner[1].y > overlay->clip[1].y) {
        clipped = *overlay;
        if (ClipOverlay(clipped) == 0)
            return;
        overlay = &clipped;
    }
    int transparency = overlay->i44;
    if (transparency == 7 && overlay->colour.a == 255)
        transparency = 0;
    SetTransparency(transparency);
    SetRenderState(D3DRS_ZWRITEENABLE, 0);
    renderSetupCache.ApplyStage(blends, 0);
    if (*(int *)&overlay->angle != 0) {
        float angle = -overlay->angle;
        float s = (float)Sin(angle);
        float c = (float)Cos(angle);
        sPoint half = overlay->corner[1];
        half -= overlay->corner[0];
        half *= 0.5f;
        sPoint centre = overlay->corner[0];
        centre += half;
        centre.x *= viewportSize.x;
        centre.y *= viewportSize.y;
        centre += viewportMin;
        half.x *= viewportSize.x;
        half.y *= viewportSize.y;
        vertices[0].x = TurnedX(-half.x, -half.y, s, c) + centre.x;
        vertices[0].y = TurnedY(-half.x, -half.y, s, c) + centre.y;
        vertices[1].x = TurnedX(half.x, -half.y, s, c) + centre.x;
        vertices[1].y = TurnedY(half.x, -half.y, s, c) + centre.y;
        vertices[2].x = TurnedX(-half.x, half.y, s, c) + centre.x;
        vertices[2].y = TurnedY(-half.x, half.y, s, c) + centre.y;
        vertices[3].x = TurnedX(half.x, half.y, s, c) + centre.x;
        vertices[3].y = TurnedY(half.x, half.y, s, c) + centre.y;
    } else {
        vertices[0].x = overlay->corner[0].x * viewportSize.x + viewportMin.x;
        vertices[0].y = overlay->corner[0].y * viewportSize.y + viewportMin.y;
        vertices[1].x = overlay->corner[1].x * viewportSize.x + viewportMin.x;
        vertices[1].y = overlay->corner[0].y * viewportSize.y + viewportMin.y;
        vertices[2].x = overlay->corner[0].x * viewportSize.x + viewportMin.x;
        vertices[2].y = overlay->corner[1].y * viewportSize.y + viewportMin.y;
        vertices[3].x = overlay->corner[1].x * viewportSize.x + viewportMin.x;
        vertices[3].y = overlay->corner[1].y * viewportSize.y + viewportMin.y;
    }
    vertices[0].uv = overlay->texture.m_uv[0];
    vertices[1].uv.u = overlay->texture.m_uv[1].u;
    vertices[1].uv.v = overlay->texture.m_uv[0].v;
    vertices[2].uv.u = overlay->texture.m_uv[0].u;
    vertices[2].uv.v = overlay->texture.m_uv[1].v;
    vertices[3].uv = overlay->texture.m_uv[1];
    for (int i = 0; i < 4; i++) {
        vertices[i].z = 1.0f;
        vertices[i].rhw = 1.0f;
        vertices[i].diffuse = overlay->colour;
        vertices[i].specular = cBGRA(0, 0, 0, 0);
    }
    SetStreamSource(0, sizeof(sScreenVertex), D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
    g_particleDrawResult = pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(sScreenVertex));
}

// cPS2Renderer::RenderPolygon(cPolygon&)  (0x004e0db0, slot 80; PS2 0x00349cf0, Render Polygon.cpp). Draw one polygon as a
// triangle strip. The PC has eight kinds: triangle or quad, one or two textures, in the world or in screen space.
// field_c7a24 remembers which of the four vertex formats is set.
void cPS2Renderer::RenderPolygon(cPolygon &polygon)
{
    switch (polygon.m_kind) {
    case 0: {
        sRenderTri &poly = (sRenderTri &)polygon;
        if (poly.m_flags.m_bits & 0x80) {
            BindTextureHandle(0, stageTexPool[poly.m_material + 1]);
        } else {
            SetTransparency(poly.m_mode);
            PrepareMovieTexture(poly.m_material);
        }
        if (field_c7a24 != 4) {
            field_c7a24 = 4;
            SetStreamSource(0, sizeof(sQuadVertex), D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        }
        pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, poly.v, sizeof(sQuadVertex));
        break;
    }
    case 1: {
        sRenderPoly2 &poly = (sRenderPoly2 &)polygon;
        if (field_c7a24 != 5) {
            field_c7a24 = 5;
            SetStreamSource(0, sizeof(sQuadVertex2), D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2);
        }
        if (poly.m_flags.m_bits & 0x80) {
            BindTextureHandle(0, stageTexPool[poly.m_texture + 1]);
            BindTextureHandle(1, stageTexPool[poly.m_texture2 + 1]);
            pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, poly.v, sizeof(sQuadVertex2));
        } else {
            SetTransparency(poly.m_mode);
            field_c7f04.m_blends[0].m_state.m_texture = poly.m_texture;
            field_c7f04.m_blends[1].m_state.m_texture = poly.m_texture2;
            field_c7f04.m_blends[1].m_mapType = poly.m_mapType;
            int stage = 0;
            while (renderSetupCache.ApplyStage(field_c7f04, stage++) == 1)
                pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, poly.v, sizeof(sQuadVertex2));
        }
        break;
    }
    case 2: {
        sRenderQuad &poly = (sRenderQuad &)polygon;
        if (poly.m_flags.m_bits & 0x80) {
            BindTextureHandle(0, stageTexPool[poly.m_material + 1]);
        } else {
            SetTransparency(poly.m_mode);
            PrepareMovieTexture(poly.m_material);
        }
        if (field_c7a24 != 4) {
            field_c7a24 = 4;
            SetStreamSource(0, sizeof(sQuadVertex), D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        }
        pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, poly.v, sizeof(sQuadVertex));
        break;
    }
    case 3: {
        sRenderPoly2 &poly = (sRenderPoly2 &)polygon;
        if (field_c7a24 != 5) {
            field_c7a24 = 5;
            SetStreamSource(0, sizeof(sQuadVertex2), D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2);
        }
        if (poly.m_flags.m_bits & 0x80) {
            BindTextureHandle(0, stageTexPool[poly.m_texture + 1]);
            BindTextureHandle(1, stageTexPool[poly.m_texture2 + 1]);
            pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, poly.v, sizeof(sQuadVertex2));
        } else {
            SetTransparency(poly.m_mode);
            field_c7f04.m_blends[0].m_state.m_texture = poly.m_texture;
            field_c7f04.m_blends[1].m_state.m_texture = poly.m_texture2;
            field_c7f04.m_blends[1].m_mapType = poly.m_mapType;
            int stage = 0;
            while (renderSetupCache.ApplyStage(field_c7f04, stage++) == 1)
                pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, poly.v, sizeof(sQuadVertex2));
        }
        break;
    }
    case 4: {
        static sPolygonScreenVertex vertices[3];   // 0x0067bd00
        sRenderTri &poly = (sRenderTri &)polygon;
        if (poly.m_flags.m_bits & 0x80) {
            BindTextureHandle(0, stageTexPool[poly.m_material + 1]);
        } else {
            SetTransparency(poly.m_mode);
            PrepareMovieTexture(poly.m_material);
        }
        if (field_c7a24 != 0) {
            field_c7a24 = 0;
            SetStreamSource(0, sizeof(sPolygonScreenVertex), D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        }
        for (int i = 0; i < 3; i++) {
            vertices[i].x = poly.v[i].pos.x;
            vertices[i].y = poly.v[i].pos.y;
            vertices[i].z = (1.0f - transforms.nearClipDistance / poly.v[i].pos.z) * transforms.projection._33;
            vertices[i].rhw = 1.0f / poly.v[i].pos.z;
            vertices[i].diffuse = poly.v[i].colour;
            vertices[i].uv.u = poly.v[i].uv.u;
            vertices[i].uv.v = poly.v[i].uv.v;
        }
        pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, vertices, sizeof(sPolygonScreenVertex));
        break;
    }
    case 5: {
        static sPolygonScreenVertex2 vertices[3];   // 0x0067bc08
        sRenderPoly2 &poly = (sRenderPoly2 &)polygon;
        if (field_c7a24 != 1) {
            field_c7a24 = 1;
            SetStreamSource(0, sizeof(sPolygonScreenVertex2), D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX2);
        }
        for (int i = 0; i < 3; i++) {
            vertices[i].x = poly.v[i].pos.x;
            vertices[i].y = poly.v[i].pos.y;
            vertices[i].z = (1.0f - transforms.nearClipDistance / poly.v[i].pos.z) * transforms.projection._33;
            vertices[i].rhw = 1.0f / poly.v[i].pos.z;
            vertices[i].diffuse = poly.v[i].colour;
            vertices[i].uv = poly.v[i].uv;
            vertices[i].uv2 = poly.v[i].uv2;
        }
        if (poly.m_flags.m_bits & 0x80) {
            BindTextureHandle(0, stageTexPool[poly.m_texture + 1]);
            BindTextureHandle(1, stageTexPool[poly.m_texture2 + 1]);
            pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, vertices, sizeof(sPolygonScreenVertex2));
        } else {
            SetTransparency(poly.m_mode);
            field_c7f04.m_blends[0].m_state.m_texture = poly.m_texture;
            field_c7f04.m_blends[1].m_state.m_texture = poly.m_texture2;
            field_c7f04.m_blends[1].m_mapType = poly.m_mapType;
            int stage = 0;
            while (renderSetupCache.ApplyStage(field_c7f04, stage++) == 1)
                pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 1, vertices, sizeof(sPolygonScreenVertex2));
        }
        break;
    }
    case 6: {
        static sPolygonScreenVertex vertices[4];   // 0x0067bc90
        sRenderQuad &poly = (sRenderQuad &)polygon;
        if (poly.m_flags.m_bits & 0x80) {
            BindTextureHandle(0, stageTexPool[poly.m_material + 1]);
        } else {
            SetTransparency(poly.m_mode);
            PrepareMovieTexture(poly.m_material);
        }
        if (field_c7a24 != 0) {
            field_c7a24 = 0;
            SetStreamSource(0, sizeof(sPolygonScreenVertex), D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        }
        for (int i = 0; i < 4; i++) {
            vertices[i].x = poly.v[i].pos.x;
            vertices[i].y = poly.v[i].pos.y;
            vertices[i].z = (1.0f - transforms.nearClipDistance / poly.v[i].pos.z) * transforms.projection._33;
            vertices[i].rhw = 1.0f / poly.v[i].pos.z;
            vertices[i].diffuse = poly.v[i].colour;
            vertices[i].uv.u = poly.v[i].u;
            vertices[i].uv.v = poly.v[i].v;
        }
        pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(sPolygonScreenVertex));
        break;
    }
    case 7: {
        static sPolygonScreenVertex2 vertices[4];   // 0x0067bb78
        sRenderPoly2 &poly = (sRenderPoly2 &)polygon;
        if (field_c7a24 != 1) {
            field_c7a24 = 1;
            SetStreamSource(0, sizeof(sPolygonScreenVertex2), D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX2);
        }
        for (int i = 0; i < 4; i++) {
            vertices[i].x = poly.v[i].pos.x;
            vertices[i].y = poly.v[i].pos.y;
            vertices[i].z = (1.0f - transforms.nearClipDistance / poly.v[i].pos.z) * transforms.projection._33;
            vertices[i].rhw = 1.0f / poly.v[i].pos.z;
            vertices[i].diffuse = poly.v[i].colour;
            vertices[i].uv = poly.v[i].uv;
            vertices[i].uv2 = poly.v[i].uv2;
        }
        if (poly.m_flags.m_bits & 0x80) {
            BindTextureHandle(0, stageTexPool[poly.m_texture + 1]);
            BindTextureHandle(1, stageTexPool[poly.m_texture2 + 1]);
            pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(sPolygonScreenVertex2));
        } else {
            SetTransparency(poly.m_mode);
            field_c7f04.m_blends[0].m_state.m_texture = poly.m_texture;
            field_c7f04.m_blends[1].m_state.m_texture = poly.m_texture2;
            field_c7f04.m_blends[1].m_mapType = poly.m_mapType;
            int stage = 0;
            while (renderSetupCache.ApplyStage(field_c7f04, stage++) == 1)
                pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(sPolygonScreenVertex2));
        }
        break;
    }
    }
}

// cPS2Renderer::RenderShadowVolume(int)  (0x004dffb0, slot 84; PS2 0x227780 is a void stub). Two-pass stencil
// shadow volume over the bound buffers when the stencil buffer is in use: front faces decrement, back faces
// increment (cull order flipped in mirrored mode); `count` vertices, count / 2 triangles.
void cPS2Renderer::RenderShadowVolume(int count)
{
    if (field_24570 != 1)
        return;
    g_particleDrawResult = pDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, count, 0, count >> 1);
    SetRenderState(D3DRS_CULLMODE, field_80c != 0 ? D3DCULL_CCW : D3DCULL_CW);
    if (field_c7ec8 == 0)
        SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
    g_particleDrawResult = pDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, count, 0, count >> 1);
    SetRenderState(D3DRS_CULLMODE, GetCullMode());
    if (field_c7ec8 == 0)
        SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
}

// cPS2Renderer::RenderShadow()  (0x004e00d0, slot 85; PS2 0x227790 is a void stub). Darken the pixels the shadow volumes
// have marked in the stencil buffer: one rectangle over the whole viewport.
void cPS2Renderer::RenderShadow()
{
    if (field_24570 != 1)
        return;
    sScreenVertex vertices[4];
    float depth = 0.1f;   // [inferred name]
    for (int i = 0; i < 4; i++) {
        vertices[i].z = (1.0f - transforms.nearClipDistance / depth) * transforms.projection._33;
        vertices[i].rhw = 1.0f / depth;
        vertices[i].diffuse = cBGRA(255, 255, 255, 48);
        vertices[i].specular = cBGRA(0, 0, 0, 0);
        vertices[i].uv.u = 0.0f;
        vertices[i].uv.v = 0.0f;
    }
    vertices[0].x = vertices[2].x = viewportMin.x;
    vertices[1].x = vertices[3].x = viewportSize.x + viewportMin.x;
    vertices[0].y = vertices[1].y = viewportMin.y;
    vertices[2].y = vertices[3].y = viewportSize.y + viewportMin.y;
    SetZBuffer(0);
    if (field_c7ec8 == 0) {
        SetRenderState(D3DRS_STENCILREF, 1);
        SetRenderState(D3DRS_STENCILFUNC, D3DCMP_LESSEQUAL);
        SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
    }
    SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    SetStreamSource(0, sizeof(sScreenVertex), D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
    g_particleDrawResult = pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(sScreenVertex));
    SetZBuffer(1);
}

// ---- frame set-up and drawing helpers, 0x004dd0b0..0x004dffad ----

// 0x004dd130 (slot 3). 0 = nothing can be drawn: in the background, or the device is lost.
int cPS2Renderer::BeginRendering()
{
    if (resourcesReady != 0
        && (cApplication::GetApp()->RenderInBackground() != 0 || presentParameters.Windowed   // the original stops without the focus
            || PlatformWindowInFront())) {
        HRESULT result = pDevice->TestCooperativeLevel();
        if (result != D3DERR_DEVICELOST) {
            if (result == D3DERR_DEVICENOTRESET) {
                ReleaseDeviceResources();
                if (pDevice->Reset(&presentParameters) == D3D_OK) {
                    RestoreLights();
                    CreateDynamicBuffers();
                    CreateDeviceResources();
                }
                pDevice->TestCooperativeLevel();
                FlushRenderStates();
            }
            if (pDevice->BeginScene() == D3D_OK) {
                specularEnabled = m_detailLevel > 3 || UsingHardwareTransformation() == 1;
                PrepareDefaultTexture();
                return 1;
            }
        }
    }
    return 0;
}

#include "Textures.h"      // cMaterial

// 0x00536bac [inferred name]. The Direct3D primitive type of each ePrimitiveType.
D3DPRIMITIVETYPE gD3DPrimitiveTypes[6] = {
    D3DPT_TRIANGLELIST, D3DPT_TRIANGLESTRIP, D3DPT_TRIANGLEFAN, D3DPT_LINELIST, D3DPT_LINESTRIP, D3DPT_POINTLIST
};

// 0x004dd8d0 [inferred name]. Inline: ProcessAndRenderGeometryNoSetup expands it, ProcessAndRenderGeometry calls the copy
// emitted right behind it.
inline void cPS2VertexBuffer::GetStreamInfo(sStreamInfo *info)
{
    info->buffer = m_storage->buffer;
    info->firstVertex = m_storageFirst;
    info->stride = GetVertexSize();
    info->fvf = m_storage->fvf;
}

// [inferred name, inlining evidence only] Bind a vertex buffer and an index buffer, through the stream cache.
inline void cPS2Renderer::SetBuffers(cPS2VertexBuffer *vertices, cPrimitiveBuffer *primitives)
{
    sStreamInfo stream;
    vertices->GetStreamInfo(&stream);
    if (cachedStreamVB != stream.buffer) {
        cachedStreamVB = stream.buffer;
        GetDevice()->SetStreamSource(0, stream.buffer, stream.stride);
        if (cachedVShader != stream.fvf) {
            cachedVShader = stream.fvf;
            GetDevice()->SetVertexShader(stream.fvf);
        }
    }
    GetDevice()->SetIndices((IDirect3DIndexBuffer8 *)primitives->GetHardwareBuffer(), stream.firstVertex);
}

// [inferred names, inlining evidence only; owner ruling 23.12.2026] The two parts of ProcessAndRenderGeometry that retail
// expands as functions of their own: the render states a group's flags ask for, and the passes of its texture set-up.
inline void cPS2Renderer::SetGroupFlags(sRenderGroupFlags flags)
{
    groupFlags = flags;
    if (flags.m_flag8)
        SetRenderState(D3DRS_CLIPPING, 0);
    if (flags.GetWord() & 0xfeff) {
        if (flags.m_flag5)
            SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        if (flags.m_flag6)
            SetRenderState(D3DRS_LIGHTING, 0);
        if (flags.m_noZTest)
            SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
        if (flags.m_flag4)
            SetRenderState(D3DRS_ZWRITEENABLE, 0);
        if (flags.m_flag0)
            SetRenderState(D3DRS_ZBIAS, 2);
        if (flags.m_flag9) {
            SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_COLOR1);
            SetRenderState(D3DRS_COLORVERTEX, 1);
        }
    }
}

inline void cPS2Renderer::DrawPasses(cRenderGroup &group, cPrimitiveBuffer *primitives)
{
    if (group.GetMapTypes() & 8)
        CreateBumpMapCoords(group);
    sRenderSetup *setup = renderSetupCache.Lookup(group.GetMapTypes());
    int numStages = setup->m_numStages;
    for (int i = 0; i < numStages; i++) {
        if (setup->m_stages[i].Apply(group.m_textureBlends) == 1)
            GetDevice()->DrawIndexedPrimitive(gD3DPrimitiveTypes[primitives->GetType()], 0, group.GetNumVertices(), 0, group.GetNumPrimitives());
    }
}

// cPS2Renderer::ProcessAndRenderGeometry(cRenderGroup&)  (0x004dd460, slot 19; PS2 0x002040b0, where the set-up is a
// vector-unit upload). Set the render states the group's flags ask for, draw every pass of its texture set-up, then once
// more as a wireframe in the material's light colour if flag 1 is set, and put the states back.
void cPS2Renderer::ProcessAndRenderGeometry(cRenderGroup &group)
{
    cPS2VertexBuffer *vertices = (cPS2VertexBuffer *)group.GetVertexBuffer();
    cPrimitiveBuffer *primitives = group.GetPrimitiveBuffer();
    SetGroupFlags(group.m_flags);
    ApplyMaterial(group);
    SetBuffers(vertices, primitives);
    if (!group.GetFlags().m_flag2)
        DrawPasses(group, primitives);
    if (group.GetFlags().m_flag1) {
        cMaterial *material = GetMaterial((short)group.f4);
        sColour colour = material->props.m_lightColour;
        cRGBA packed;
        packed.r = FloatToInt(colour.r * 255.0f);
        packed.g = FloatToInt(colour.g * 255.0f);
        packed.b = FloatToInt(colour.b * 255.0f);
        packed.a = FloatToInt((1.0f - material->GetTransparency()) * 255.0f);
        SetMaterialColourOverride(packed);
        SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
        ApplyMaterial(group);
        PrepareMovieTexture(-1);
        GetDevice()->DrawIndexedPrimitive(gD3DPrimitiveTypes[primitives->GetType()], 0, group.GetNumVertices(), 0, group.GetNumPrimitives());
        RemoveMaterialColourOverride();
        RemoveTransparencyOverride();
        SetRenderState(D3DRS_FILLMODE, field_c626c);
    }
    if (groupFlags.GetWord()) {
        if (groupFlags.GetWord() & 0x20)
            SetRenderState(D3DRS_CULLMODE, GetCullMode());
        if (groupFlags.GetWord() & 0x40)
            SetRenderState(D3DRS_LIGHTING, 1);
        if (groupFlags.GetWord() & 8)
            SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
        if (groupFlags.GetWord() & 0x10)
            SetRenderState(D3DRS_ZWRITEENABLE, 1);
        if (groupFlags.GetWord() & 1)
            SetRenderState(D3DRS_ZBIAS, 0);
        if (groupFlags.GetWord() & 0x200) {
            SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, 0);
            SetRenderState(D3DRS_COLORVERTEX, 0);
        }
    }
    SetRenderState(D3DRS_CLIPPING, 1);
}

// cPS2Renderer::ProcessAndRenderGeometryNoSetup(cRenderGroup&)  (0x004dd900, slot 20; PS2 0x00203d40). Draw a group with
// the render states as they are.
void cPS2Renderer::ProcessAndRenderGeometryNoSetup(cRenderGroup &group)
{
    cPS2VertexBuffer *vertices = (cPS2VertexBuffer *)group.GetVertexBuffer();
    cPrimitiveBuffer *primitives = group.GetPrimitiveBuffer();
    SetBuffers(vertices, primitives);
    D3DPRIMITIVETYPE type = gD3DPrimitiveTypes[primitives->GetType()];
    g_particleDrawResult = GetDevice()->DrawIndexedPrimitive(type, 0, group.GetNumVertices(), 0, group.GetNumPrimitives());
}

// 0x004df720 [inferred name]. Room for one particle quad.
sParticleVertex *cPS2Renderer::AllocateParticleVertices()
{
    if (particleVertexCount + 4 > 0x800)
        FlushParticles();
    sParticleVertex *vertices = (sParticleVertex *)particleData + particleVertexCount;
    particleVertexCount += 4;
    return vertices;
}

// 0x004df7d0 (slot 82). One particle as a rectangle facing the camera, turned by its angle, written as four vertices with
// screen coordinates into the particle buffer. Nothing is drawn if it is too near, too small or outside the viewport.
// OPEN: 33.4 %; the two sums that take the position to the screen are assembler in retail, written in C++ here.
void cPS2Renderer::RenderParticle(cParticle &particle)
{
    float minSize = 0.002f;
    const Vector *position = &particle.m_pos;
    Vector screen;
    float w;

    const D3DMATRIX &toScreen = gMDRenderer.transforms.worldToScreen;
    screen.z = (position->x * toScreen._13 + toScreen._43 + position->y * toScreen._23) +
               (position->z * toScreen._33 + particle.m_depthBias);
    if (*(int *)&screen.z < *(int *)&transforms.nearClipDistance)
        return;
    screen.x = position->x * toScreen._11 + position->y * toScreen._21 + position->z * toScreen._31 + toScreen._41;
    screen.y = position->x * toScreen._12 + position->y * toScreen._22 + position->z * toScreen._32 + toScreen._42;
    w = position->x * toScreen._14 + position->y * toScreen._24 + position->z * toScreen._34 + toScreen._44;
    w = 1.0f / w;
    screen *= w;
    float scale = w * transforms.projectedPixelScale;
    float width = particle.m_f38;
    float height = particle.m_f3c;
    width *= scale;
    height *= scale;
    if (*(int *)&width < *(int *)&minSize)
        return;
    float limit = particle.m_size;
    limit *= viewportHalfSize.x;
    if (*(int *)&width > *(int *)&limit) {
        float ratio = limit / width;
        width *= ratio;
        height *= ratio;
    }

    // Floats compared as integers, as long as they are not both negative.
    float right = screen.x + width;
    float edge = right;
    if (*(int *)&edge <= *(int *)&viewportMin.x)
        return;
    float bottom = screen.y + height;
    edge = bottom;
    if (*(int *)&edge <= *(int *)&viewportMin.y)
        return;
    float left = screen.x - width;
    edge = left;
    if (*(int *)&edge >= *(int *)&viewportMax.x)
        return;
    float top = screen.y - height;
    edge = top;
    if (*(int *)&edge >= *(int *)&viewportMax.y)
        return;

    sParticleVertex *vertices = AllocateParticleVertices();
    int angle = particle.m_f40;
    if (angle == 0) {
        vertices[0].x = vertices[2].x = left;
        vertices[1].x = vertices[3].x = right;
        vertices[0].y = vertices[1].y = top;
        vertices[2].y = vertices[3].y = bottom;
    } else {
        float s = SineLut(angle);
        angle += 0x40;
        if (angle > 0xff)
            angle -= 0x100;
        float c = SineLut(angle);
        float cw = c * width;
        float sw = s * width;
        float ch = c * height;
        float sh = s * height;
        float x;
        float y;
        x = sh - cw;
        y = -sw - ch;
        vertices[0].x = x + screen.x;
        vertices[0].y = y + screen.y;
        x = sh + cw;
        y = sw - ch;
        vertices[1].x = x + screen.x;
        vertices[1].y = y + screen.y;
        x = -cw - sh;
        y = ch - sw;
        vertices[2].x = x + screen.x;
        vertices[2].y = y + screen.y;
        x = cw - sh;
        y = ch + sw;
        vertices[3].x = x + screen.x;
        vertices[3].y = y + screen.y;
    }

    float rhw = 1.0f / screen.z;
    DWORD colour = *(DWORD *)&particle.m_tint;
    *(DWord *)&vertices[0].u = *(DWord *)&vertices[2].u = *(DWord *)&particle.m_tex.m_uv[0].u;
    *(DWord *)&vertices[0].v = *(DWord *)&vertices[1].v = *(DWord *)&particle.m_tex.m_uv[0].v;
    *(DWord *)&vertices[1].u = *(DWord *)&vertices[3].u = *(DWord *)&particle.m_tex.m_uv[1].u;
    *(DWord *)&vertices[2].v = *(DWord *)&vertices[3].v = *(DWord *)&particle.m_tex.m_uv[1].v;
    for (sParticleVertex *vertex = &vertices[3]; vertex >= vertices; vertex--) {
        vertex->z = screen.z;
        vertex->rhw = rhw;
        vertex->diffuse = colour;
    }
}

// 0x004dfb60 [inferred name]. Hand the texture matrix of a blend's map type to the device: the map-type
// transform, combined for environment maps with the camera rotation (cube) or the sphere-map scale (flat).
void cPS2Renderer::ApplyTextureTransform(cTextureBlend *blend, int stage)
{
    sXformSlot *slot = 0;
    if (xformDirty == 1) {
        slot = &xformSlots[blend->m_mapType];
        slot->active = 1;
    }
    if (blend->m_mapType == 1 || blend->m_mapType == 9) {
        D3DMATRIX matrix;
        if (resourcePool[blend->m_state.m_texture].m_bit3 == 1) {
            if (slot != 0) {
                fmemcpy(&matrix, &transforms.envMapTransform, sizeof(matrix));
                MultiplyMatrix(matrix, slot->matrix);
                pDevice->SetTransform(gTextureTransforms[stage], &matrix);
            } else {
                pDevice->SetTransform(gTextureTransforms[stage], &transforms.envMapTransform);
            }
        } else {
            if (slot != 0) {
                fmemcpy(&matrix, &gSphereMapTransform2, sizeof(matrix));
                MultiplyMatrix(matrix, slot->matrix);
                pDevice->SetTransform(gTextureTransforms[stage], &matrix);
            } else {
                pDevice->SetTransform(gTextureTransforms[stage], &gSphereMapTransform);
            }
        }
    } else if (slot != 0) {
        pDevice->SetTransform(gTextureTransforms[stage], &slot->matrix);
    }
}

// 0x004dff90 [inferred name].
// [inferred] name. Empty: 0x00479030, called by BuildRenderSetup.
void cPS2Renderer::PrepareStageFactorColour()
{
}

DWord cPS2Renderer::GetStageFactorColour()
{
    return stageFactorColour;
}

// 0x004dffa0 [inferred name].
DWord cPS2Renderer::GetInverseStageFactorColour()
{
    return ~stageFactorColour & 0xffffff;
}

// ---- 0x004ada60..0x004e055c, more PC bodies ----

D3DMATRIX gEnvMapFlip = {            // 0x0054add0
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, -1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};
IDirect3DSurface8 *gScreenTarget;    // 0x0067bd68
D3DVIEWPORT8 *gScreenViewport;       // 0x0067bd6c

// 0x004dcf30 [inferred name]. Set the device up for a render group's material: its animator runs, a colour
// override replaces the three lit colours, and specular lighting needs a specular power.
void cPS2Renderer::ApplyMaterial(cRenderGroup &group)
{
    cMaterial *material = GetMaterial((short)group.f4);
    if (xformDirty == 1) {
        for (int i = 0; i < 9; i++)
            xformSlots[i].active = 0;
        xformDirty = 0;
    }
    material->Animate(0);
    material->GetDeviceMaterial(&currentMaterial);
    if (colorOverrideOn == 1) {
        currentMaterial.Power = 0.0f;
        currentMaterial.Ambient = *(D3DCOLORVALUE *)&colorOverride;
        currentMaterial.Diffuse = *(D3DCOLORVALUE *)&colorOverride;
        currentMaterial.Emissive = *(D3DCOLORVALUE *)&colorOverride;
        SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, 0);
        SetRenderState(D3DRS_COLORVERTEX, 0);
    }
    pDevice->SetMaterial(&currentMaterial);
    SetRenderState(D3DRS_SPECULARENABLE, *(int *)&currentMaterial.Power == 0 ? 0 : specularEnabled);
    SetTransparency(material->props.m_blendMode);
}

// 0x004dd0b0 [inferred name]. The same for a material by itself, without the colour override.
void cPS2Renderer::ApplyMaterial(int index)
{
    cMaterial *material = GetMaterial(index);
    material->GetDeviceMaterial(&currentMaterial);
    pDevice->SetMaterial(&currentMaterial);
    SetRenderState(D3DRS_SPECULARENABLE, *(int *)&currentMaterial.Power == 0 ? 0 : specularEnabled);
    SetTransparency(material->props.m_blendMode);
}

// 0x004dddc0 [inferred name], no PS2 counterpart. A rotation about the three axes as a D3D matrix, the elements of
// Matrix::RotAnglesToMatrix 0x004a4f60.
void CreateRotation(const Vector &angles, D3DMATRIX *matrix)
{
    float sx = (float)Sin(angles.x), cx = (float)Cos(angles.x);
    float sy = (float)Sin(angles.y), cy = (float)Cos(angles.y);
    float sz = (float)Sin(angles.z), cz = (float)Cos(angles.z);
    float sysx = sy * sx;
    float sycx = sy * cx;
    matrix->_11 = cz * cy;
    matrix->_12 = -(sz * cy);
    matrix->_13 = sy;
    matrix->_21 = (sysx * cz) + (sz * cx);
    matrix->_22 = (cz * cx) - (sysx * sz);
    matrix->_23 = -(cy * sx);
    matrix->_31 = (sz * sx) - (sycx * cz);
    matrix->_32 = (sycx * sz) + (cz * sx);
    matrix->_33 = (cy * cx);
    matrix->_14 = 0.0f;
    matrix->_24 = 0.0f;
    matrix->_34 = 0.0f;
    matrix->_41 = 0.0f;
    matrix->_42 = 0.0f;
    matrix->_43 = 0.0f;
    matrix->_44 = 1.0f;
}

// 0x004ddeb0. a = a * b
void MultiplyMatrix(D3DMATRIX &a, const D3DMATRIX &b)
{
    D3DMATRIX product;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            product.m[i][j] = a.m[i][0] * b.m[0][j];
            product.m[i][j] += a.m[i][1] * b.m[1][j];
            product.m[i][j] += a.m[i][2] * b.m[2][j];
            product.m[i][j] += a.m[i][3] * b.m[3][j];
        }
    fmemcpy(&a, &product, sizeof(product));
}

// 0x004de160 (slot 14; PS2 0x00226710). The camera's inverse as the view matrix, and its rotation, turned a
// quarter and mirrored, as the texture matrix of environment maps.
void cPS2Renderer::SetViewMatrix(const Matrix *rotation, const Vector *position)
{
    Matrix inverse;
    inverse.Transpose(*rotation);
    Vector origin;
    origin.x = -position->x;
    origin.y = -position->y;
    origin.z = -position->z;
    origin *= inverse;
    SetTransformMatrix(&transforms.view, inverse, origin);
    pDevice->SetTransform(D3DTS_VIEW, &transforms.view);
    D3DMATRIX *envMap = &transforms.envMapTransform;
    origin = Vector(0.0f, 0.0f, 0.0f);
    SetTransformMatrix(envMap, *rotation, origin);
    D3DMATRIX turn;
    CreateRotation(Vector(0.0f, PI * 0.5f, 0.0f), &turn);
    MultiplyMatrix(*envMap, turn);
    MultiplyMatrix(*envMap, gEnvMapFlip);
}

// 0x004dfd80 (slot 60). Draw into a texture; 0 goes back to the screen and its viewport.
void cPS2Renderer::SetRenderTarget(cTexture *texture)
{
    IDirect3DSurface8 *depth;
    pDevice->GetDepthStencilSurface(&depth);
    if (texture == 0) {
        pDevice->SetRenderTarget(gScreenTarget, depth);
        pDevice->SetViewport(gScreenViewport);
        ApplyViewport(gScreenViewport);
        gScreenTarget = 0;
        gScreenViewport = 0;
    } else {
        IDirect3DSurface8 *surface;
        D3DVIEWPORT8 viewport;
        if (gScreenTarget == 0)
            pDevice->GetRenderTarget(&gScreenTarget);
        if (gScreenViewport == 0)
            gScreenViewport = &viewports[curViewportIdx].vp;
        ((IDirect3DTexture8 *)((cPS2Texture *)texture)->m_d3dTextures[1])->GetSurfaceLevel(0, &surface);
        pDevice->SetRenderTarget(surface, depth);
        viewport.X = 0;
        viewport.Y = 0;
        viewport.Width = texture->m_width;
        viewport.Height = texture->m_height;
        viewport.MinZ = 0.0f;
        viewport.MaxZ = 1.0f;
        pDevice->SetViewport(&viewport);
        ApplyViewport(&viewport);
    }
}

// 0x004e03d0 (slot 79). Draw `count` vertices (position and normal) as plain white triangles.
void cPS2Renderer::RenderTriangleList(Vector *vertices, int count)
{
    SetStreamSource(0, 0, D3DFVF_XYZ | D3DFVF_NORMAL);
    PrepareMovieTexture(-1);
    cMaterial *material = GetMaterial(0);
    material->GetDeviceMaterial(&currentMaterial);
    D3DCOLORVALUE black = { 0.0f, 0.0f, 0.0f, 0.0f };
    D3DCOLORVALUE white = { 1.0f, 1.0f, 1.0f, 1.0f };
    currentMaterial.Ambient = black;
    currentMaterial.Diffuse = white;
    currentMaterial.Emissive = black;
    pDevice->SetMaterial(&currentMaterial);
    SetRenderState(D3DRS_SPECULARENABLE, 0);
    SetRenderState(D3DRS_COLORVERTEX, 0);
    SetTransparency(0);
    g_particleDrawResult = pDevice->DrawPrimitiveUP(D3DPT_TRIANGLELIST, count / 3, vertices, 2 * sizeof(Vector));
}
