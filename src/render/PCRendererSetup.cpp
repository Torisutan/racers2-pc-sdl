// PC Renderer Setup.cpp [inferred name]: the renderer itself, start-up, screen modes, viewports, the vertex and index buffer
// classes. PC twin of "PS2 Renderer Setup.cpp" in LR2.MAP, where Initialise, Shutdown, GetScreenResolution,
// SetScreenResolution, CreateViewport and SetBackgroundColour are. An .obj of its own, 0x004ab420..0x004aeca0: it has its own
// copy of PI (0x00535484) and its own start-up code, and stands between Debug Handling and DirectInput, far from the drawing
// half in Rendering.cpp (0x004dc570 up).
//
// 0x4ae9d0 / 0x4aeac0 / 0x4aeaf0 / 0x4aeb10 were in DInput.cpp as DirectInput wrappers until 21.12.2026. They are this
// .obj's surface helpers: it runs from the start-up code 0x4ab430 to DirectInput's own at 0x4aecb0, the callers of the
// last three (0x4d94c2..0x4dbf32) pass the renderer in ecx, and vtable slots 9/10/8 with 4/1/2 arguments are
// IDirect3DSurface8::LockRect / UnlockRect / GetDesc.
//
// This TU: the two device render-state cache wrappers (both [inferred] -- pure DX8, no PS2 twin):
//   cPS2Renderer::SetRenderState        FUN_004adfe0 (OG 0x004adfe0, 0x2a)  device slot 50
//   cPS2Renderer::SetTextureStageState  FUN_004ae310 (OG 0x004ae310, 0x42)  device slot 63
#include <limits.h>
#include "FMemcpy.h"   // fmemcpy -- the OG copies with the jecxz-guarded rep movsd/movsb helper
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
#include "RenderBackends.h"
#include "Maths.h"

int g_hr; // 0x00653078

// Layout guards for the fields split out of padding 2026-11-30 (negative array size = VC6 static assert).
LR2_CHECK(sizeof(cPS2Texture) == 0xa0);
LR2_CHECK(sizeof(cPS2PrimitiveBuffer) == 0x30);
LR2_CHECK(sizeof(sXformSlot) == 0x44);
#include <stddef.h>   // offsetof (header-only; the guards below emit no code)
#include "Rendering.h"
#include "MathsConstants.h"   // TWOPI: this compiland's copy is 0x0065306c
#define RND_AT(m, off) typedef char _chk_rnd_##m[(offsetof(cPS2Renderer, m) == (off)) ? 1 : -1]
RND_AT(transforms, 0x53c);
RND_AT(adapterInfo, 0x864);   RND_AT(adapterCount, 0x38d4);
RND_AT(viewportMin, 0x78c); RND_AT(viewportHalfSize, 0x7a4);
RND_AT(pD3D, 0x7ac);          RND_AT(field_7ec, 0x7ec);     RND_AT(field_7f0, 0x7f0);
RND_AT(field_810, 0x810);     RND_AT(pCurObject, 0x820);    RND_AT(resourcePool, 0x38d8);
RND_AT(stageTexPool, 0x22cd8); RND_AT(viewports, 0x24360); RND_AT(field_24570, 0x24570);
RND_AT(ambientBGRA, 0x24598); RND_AT(performance, 0x245e8); RND_AT(counterC6268, 0xc6268);
RND_AT(indexBuffers, 0x8b3e8); RND_AT(field_c626c, 0xc626c); RND_AT(colorOverrideOn, 0xc6274); RND_AT(blendOverrideMode, 0xc628c);
RND_AT(globalLightDirection, 0xc7094); RND_AT(xformSlots, 0xc70a4); RND_AT(rsShadow, 0xc734c);
RND_AT(tssShadow, 0xc7624);   RND_AT(field_c7a2c, 0xc7a2c); RND_AT(field_c7eec, 0xc7eec);
#undef RND_AT

#include "Camera.h"   // g_screenSize @0x0065307c -- the display-settings block
#include "PlatformWindow.h"
#include "RenderQuad.h"   // cPolygon and its records

void (cPS2Renderer::* g_keepSetRenderState)(DWord, DWord) = &cPS2Renderer::SetRenderState;

// FUN_004adba0 [inferred -- PC-only DX8 full render-state reset, no PS2 twin] -- invalidate the render-
// state / texture-stage / sampler shadow caches (fill with the 0x12345678 sentinel), then re-program the
// device to a known default state through the write-through cache. The leading run of SetRenderState()
// calls inlines under the /Ob2 budget; the tail emits as real calls to FUN_004adfe0. THIS is the OG's
// non-inline caller of SetRenderState (why FUN_004adfe0 is emitted standalone). Slots 38/50/73 are
// cRenderer's own virtuals (semantics unconfirmed).
void cPS2Renderer::FlushRenderStates()
{
    int i;

    for (i = 0; i < 0xac; i++)  rsShadow[i]     = 0x12345678;
    for (i = 0; i < 0x100; i++) tssShadow[i]    = 0x12345678;
    for (i = 0; i < 8; i++)     samplerDirty[i] = 0x12345678;
    cachedVShader  = 0;
    cachedStreamVB = 0;

    if (pDevice) {
        SetRenderState(8, field_c626c);
        SetRenderState(9, 2);
        SetRenderState(0x2f, 0);
        SetRenderState(0x8d, 0);
        SetRenderState(0x93, 0);
        SetRenderState(0x91, 0);
        SetRenderState(0x92, 0);
        SetRenderState(0x94, 0);
        if (field_808 > 0x10)
            SetRenderState(0x1a, 0);
        else
            SetRenderState(0x1a, (unsigned int)g_screenSize->ditherEnable);
        SetRenderState(0x16, GetCullMode());
        SetRenderState(0x28, 0);
        SetRenderState(0x1d, 0);
        SetRenderState(0x10, 0);
        SetRenderState(0x1c, 0);
        SetRenderState(0x22, 0);
        SetRenderState(0x23, 3);
        SetRenderState(0x24, 0);
        SetRenderState(0x25, 0);
        SetRenderState(0x30, 0);
        SetRenderState(0x8c, 0);
        SetRenderState(0xf, 0);
        SetRenderState(0x18, 0x7f);
        SetRenderState(0x19, 5);
        SetRenderState(0x3a, 0xffffffff);
        SetRenderState(0x3b, 0xffffffff);
        SetRenderState(0x88, 1);
        SetRenderState(0x89, 1);
        SetRenderState(0x3c, 0xffffffff);
        SetRenderState(0x34, 0);
        SetRenderState(0x35, 1);
        SetRenderState(0x36, 1);
        SetRenderState(0x37, 1);
        SetRenderState(0x38, 8);
        SetRenderState(0x39, 0);
        SetRenderState(0x8e, 1);
        SetRenderState(0x8f, 0);
        SetRenderState(0x97, 0);
        SetRenderState(0x98, 0);
        SetRenderState(D3DRS_AMBIENT, ambientBGRA.Packed());
        if (presentParameters.MultiSampleType)
            SetRenderState(0xa1, 1);
        SetTexCoordTransformStages(1);
        SetZBuffer(1);
        SetTransparency(0);
    }
    ResetTextureStages();
    SetRenderPipeline(eRenderPipeline(0));
}

// 0x004acd00 [inferred name; no PS2 counterpart]. Set field_c7ec4 when the adapter in use is one of the NVidia chips from
// the TNT to the GeForce 3, and the "NVidia" setting is on. Those chips get readable vertex buffers.
// The stack holds three records of the identifier's size and only the middle one is used; why is not known.
void cPS2Renderer::DetectNVidia()
{
    D3DADAPTER_IDENTIFIER8 identifier[3];

    field_c7ec4 = 0;
    if (pD3D->GetAdapterIdentifier((unsigned int)deviceOrdinal, D3DENUM_NO_WHQL_LEVEL, &identifier[1]) == D3D_OK &&
        identifier[1].VendorId == 0x10de) {
        switch (identifier[1].DeviceId) {
        case 0x0020:    // TNT
        case 0x0028:    // TNT2
        case 0x0029:
        case 0x002c:
        case 0x002d:
        case 0x00a0:
        case 0x0100:    // GeForce 256
        case 0x0101:
        case 0x0103:
        case 0x0110:    // GeForce 2
        case 0x0111:
        case 0x0113:
        case 0x0150:
        case 0x0151:
        case 0x0152:
        case 0x0153:
        case 0x0200:    // GeForce 3
            field_c7ec4 = 1;
            break;
        }
    }
    if (field_c7ec4 == 1)
        vertexBufferUsage = 0;
    if (g_screenSize->nVidia == 0)
        field_c7ec4 = 0;
}

// 0x004acfb0 [inferred name]. The write-only vertex buffers the renderer fills afresh every frame: for particles and,
// in one of two formats, for terrain. They live in video memory, so they are made again after a device reset.
int cPS2Renderer::CreateDynamicBuffers()
{
    pDevice->CreateVertexBuffer(2048 * sizeof(sParticleVertex), vertexBufferUsage | D3DUSAGE_DYNAMIC,
                                D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1, D3DPOOL_DEFAULT, &particleVB);
    // Port: four times as many, for each layer its own (RenderTerrain).
    pDevice->CreateVertexBuffer((size_t)field_c7edc * 4 * sizeof(sTerrainVertex), vertexBufferUsage | D3DUSAGE_DYNAMIC,
                                D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DPOOL_DEFAULT, &terrainVB0);
    if (UsingHardwareTransformation() == 0)
        pDevice->CreateVertexBuffer((size_t)field_c7edc * sizeof(sTerrainScreenVertex), vertexBufferUsage | D3DUSAGE_DYNAMIC,
                                    D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DPOOL_DEFAULT, &terrainVB1);
    return 1;
}

// 0x004ad130 [inferred name]. The number of bits of a colour channel, from its mask shifted down; 0 for anything else.
unsigned int cPS2Renderer::GetChannelBits(unsigned int mask)
{
    switch (mask) {
    case 0x01: return 1;
    case 0x03: return 2;
    case 0x07: return 3;
    case 0x0f: return 4;
    case 0x1f: return 5;
    case 0x3f: return 6;
    case 0x7f: return 7;
    case 0xff: return 8;
    }
    return 0;
}

// 0x004ad2c0 [inferred; PC-only, no PS2 symbol]. Fill adapterInfo with the display adapters whose HAL device has
// every capability the renderer needs; Initialise picks one of them.
int cPS2Renderer::EnumerateAdapters()
{
    D3DCAPS8 caps;
    D3DADAPTER_IDENTIFIER8 identifier;
    const UINT adapters = pD3D->GetAdapterCount();

    adapterCount = 0;
    for (UINT i = 0; i < adapters; i++) {
        fmemset(&caps, 0, sizeof(caps));
        fmemset(&identifier, 0, sizeof(identifier));
        g_hr = pD3D->GetDeviceCaps(i, D3DDEVTYPE_HAL, &caps);
        if (g_hr == 0) {
            g_hr = pD3D->GetAdapterIdentifier(i, D3DENUM_NO_WHQL_LEVEL, &identifier);
            if (g_hr == 0) {
                sPCAdapterInfo *info = &adapterInfo[adapterCount];
                const DWORD shade = D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_ALPHAGOURAUDBLEND;
                const DWORD ops = D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_ADD;
                const DWORD cull = D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW;
                const DWORD compare = D3DPCMPCAPS_LESSEQUAL | D3DPCMPCAPS_ALWAYS;
                const DWORD srcBlend = D3DPBLENDCAPS_ZERO | D3DPBLENDCAPS_ONE | D3DPBLENDCAPS_SRCALPHA;
                const DWORD destBlend = D3DPBLENDCAPS_ZERO | D3DPBLENDCAPS_ONE | D3DPBLENDCAPS_SRCCOLOR |
                                        D3DPBLENDCAPS_INVSRCCOLOR | D3DPBLENDCAPS_INVSRCALPHA;
                const DWORD texture = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_MIPMAP;
                const DWORD address = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_CLAMP;

                if (adapterCount < 10 && caps.DeviceType == D3DDEVTYPE_HAL &&
                    (caps.DevCaps & D3DDEVCAPS_HWRASTERIZATION) && (caps.DevCaps & D3DDEVCAPS_DRAWPRIMTLVERTEX) &&
                    (caps.ShadeCaps & shade) == shade && (caps.TextureOpCaps & ops) == ops &&
                    (caps.PrimitiveMiscCaps & cull) == cull && (caps.ZCmpCaps & compare) == compare &&
                    (caps.AlphaCmpCaps & compare) == compare && (caps.SrcBlendCaps & srcBlend) == srcBlend &&
                    (caps.DestBlendCaps & destBlend) == destBlend && (caps.TextureCaps & texture) == texture &&
                    (caps.TextureAddressCaps & address) == address) {
                    info->adapter = i;
                    info->caps = caps;
                    strcpy(info->driver, identifier.Driver);
                    strcpy(info->description, identifier.Description);
                    adapterCount++;
                }
            }
        }
    }
    return 1;
}

// FUN_004ae010 [inferred -- PC-only DX8 stage reset, no PS2 twin] -- reset all 8 texture stages to
// their default state: unbind the stage texture (device SetTexture, slot 61), mark the stage's
// sampler cache dirty (samplerDirty[stage]=0x12345678), then push a fixed table of default
// texture-stage-states through the write-through cache. The 17 in-loop + 2 post-loop calls are all
// SetTextureStageState(); MSVC's inline budget inlines the leading run and leaves the tail as calls.
void cPS2Renderer::ResetTextureStages()
{
    unsigned int stage;

    if (pDevice == 0)
        return;

    stage = 0;
    do {
        pDevice->SetTexture(stage, 0);
        samplerDirty[stage] = 0x12345678;
        SetTextureStageState(stage, 1, 1);
        SetTextureStageState(stage, 2, 2);
        SetTextureStageState(stage, 3, 1);
        SetTextureStageState(stage, 4, 1);
        SetTextureStageState(stage, 5, 2);
        SetTextureStageState(stage, 6, 1);
        SetTextureStageState(stage, 0xb, 0);
        SetTextureStageState(stage, 0xd, 3);
        SetTextureStageState(stage, 0xe, 3);
        SetTextureStageState(stage, 0x19, 3);
        SetTextureStageState(stage, 0x11, 2);
        SetTextureStageState(stage, 0x10, 2);
        SetTextureStageState(stage, 0x12, 2);
        SetTextureStageState(stage, 0x13, 0);
        SetTextureStageState(stage, 0x14, 0);
        SetTextureStageState(stage, 0xf, 0);
        SetTextureStageState(stage, 0x18, 0);
        stage++;
    } while (stage < 8);

    SetTextureStageState(0, 1, 4);
    SetTextureStageState(0, 4, 4);
}

// cPS2Renderer::SetBackgroundColour(cRGBA)  (OG 0x004ae5c0, slot 7; PS2 0x227460 is a void stub). Build the
// background material: the colour (bytes / 255) as diffuse, ambient and specular with alpha 1, a white
// emissive term and a specular power of 5.
void cPS2Renderer::SetBackgroundColour(cRGBA colour)
{
    D3DMATERIAL8 *mat = &backgroundMaterial;
    memset(mat, 0, sizeof(D3DMATERIAL8));
    mat->Ambient.r = mat->Diffuse.r = mat->Specular.r = colour.r / 255.0f;
    mat->Ambient.g = mat->Diffuse.g = mat->Specular.g = colour.g / 255.0f;
    mat->Ambient.b = mat->Diffuse.b = mat->Specular.b = colour.b / 255.0f;
    mat->Ambient.a = mat->Diffuse.a = mat->Specular.a = 1.0f;
    mat->Emissive.r = 1.0f;
    mat->Emissive.g = 1.0f;
    mat->Emissive.b = 1.0f;
    mat->Emissive.a = 1.0f;
    mat->Power = 5.0f;
}

// cPS2Renderer::CreateViewport(cRect)  (OG 0x004ae360, vtable slot 44; PS2 0x00226f60) -- claim the first
// free viewport slot, define it from the rectangle (own slot 45) and return its index; -1 when all 16 are
// taken (the PS2 build has 4 slots and returns 0).
unsigned int cPS2Renderer::CreateViewport(cRect r)
{
    unsigned int i;
    for (i = 0; i < 16; i++) {
        if (viewports[i].header == 0)
            break;
    }
    if (i == 16)
        return (unsigned int)-1;
    viewports[i].header = 1;
    SetViewport(i, r);
    return i;
}

// cPS2Renderer::SetViewport(unsigned int, cRect)  (OG 0x004ae3d0, vtable slot 45; PS2 0x00227010) --
// define viewports[idx].vp: zero the whole D3DVIEWPORT8, then set the X/Y/Width/Height rectangle from
// the args and a fixed depth range (MinZ 0.0, MaxZ 1.0). SetViewport (slot 46) later hands this to the
// device. viewports[] @+0x24360 stride 0x1c, .vp @rec+4 (idx*0x1c materialised as idx*7*4).
void cPS2Renderer::SetViewport(unsigned int viewport, cRect r)
{
    sViewportRec *rec = &viewports[viewport];
    D3DVIEWPORT8 *vp = &rec->vp;
    memset(vp, 0, sizeof(D3DVIEWPORT8));
    vp->X = (unsigned int)r.x;
    rec->vp.Y = (unsigned int)r.y;
    rec->vp.Width = (unsigned int)r.w;
    rec->vp.Height = (unsigned int)r.h;
    rec->vp.MinZ = 0.0f;
    rec->vp.MaxZ = 1.0f;
}

// 0x004ae480 [inferred; PC-only, no PS2 symbol]. SetViewport (slot 46) and SetRenderTarget (slot 60) call it with
// the rectangle the device just got: keep that in pixels and rebuild the clip-space -> pixel matrix, the last
// factor of CalculateMatrices (0x004abf00). X/Y/Width/Height are converted as signed ints.
void cPS2Renderer::ApplyViewport(D3DVIEWPORT8 *vp)
{
    viewportMin.x = (float)(int)vp->X;
    viewportMin.y = (float)(int)vp->Y;
    viewportSize.x = (float)(int)vp->Width;
    viewportSize.y = (float)(int)vp->Height;
    viewportHalfSize = viewportSize;
    viewportHalfSize *= 0.5f;
    viewportMax.x = viewportMin.x + viewportSize.x;
    viewportMax.y = viewportMin.y + viewportSize.y;

    fmemset(&transforms.viewport, 0, sizeof(transforms.viewport));
    transforms.viewport._11 = viewportHalfSize.x;
    transforms.viewport._22 = -viewportHalfSize.y;
    transforms.viewport._33 = 1.0f;
    transforms.viewport._44 = 1.0f;
    transforms.viewport._41 = viewportMin.x + viewportHalfSize.x;
    transforms.viewport._42 = viewportMin.y + viewportHalfSize.y;
}

// cPS2Renderer::DeleteViewport(unsigned int)  (OG 0x004ae5a0, vtable slot 47; PS2 0x00227090) -- free viewport
// slot `viewport` by clearing its 4-byte header (viewports[] @+0x24360 stride 0x1c).
void cPS2Renderer::DeleteViewport(unsigned int viewport)
{
    viewports[viewport].header = 0;
}

// cPS2Renderer::SetCurrentViewport  (0x004ae430, slot 46; PS2 name) -- select viewport `viewport`: hand the device the cached
// D3DVIEWPORT8, remember the index, and run the follow-up recompute helper.
void cPS2Renderer::SetCurrentViewport(unsigned int viewport)
{
    sViewportRec *rec = &viewports[viewport];
    g_hr = pDevice->SetViewport(&rec->vp);
    curViewportIdx = viewport;
    ApplyViewport(&rec->vp);
}

// cPS2Renderer::GetScreenResolution(int,int&,int&,int&,int&)  (0x004ad5c0, slot 92; PS2 0x002253c0). Report
// display mode `mode` of the current adapter. PS2 returns its one fixed screen (width, height, depth) and 0
// for the last; the PC enumerates the adapter's modes and returns the refresh rate there. Names of the
// out-params [inferred].
void cPS2Renderer::GetScreenResolution(int mode, int &width, int &height, int &depth, int &refresh)
{
    D3DDISPLAYMODE dm;
    fmemclear(&dm, sizeof(dm));
    pD3D->EnumAdapterModes(pCurObject->adapter, (unsigned int)mode, &dm);
    width = (int)dm.Width;
    height = (int)dm.Height;
    refresh = (int)dm.RefreshRate;
    depth = GetFormatBitDepth(dm.Format);
}

// FUN_004ad540 -- D3DFORMAT -> bit-depth lookup (dense switch over 0x14..0x1e). A member (callers pass
// ecx = this) whose body never reads `this`.
//   D3DFMT_R8G8B8(0x14)=24; A8R8G8B8/X8R8G8B8(0x15/0x16)=32; the 16-bit formats(0x17-0x1b,0x1e)=16.
int cPS2Renderer::GetFormatBitDepth(unsigned int fmt)
{
    unsigned int r = 0;
    switch (fmt) {
    case 0x14:
        return 0x18;
    case 0x15:
    case 0x16:
        return 0x20;
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1a:
    case 0x1b:
    case 0x1e:
        r = 0x10;
    }
    return (int)r;
}

// --- tiny cRenderer vtable accessors (0x4ac030 cluster) ---

// A free helper (FUN_004e6380, a __cdecl thunk to FUN_004e1c80(0x18)); its identity is unconfirmed, so
// the call is modeled as an extern for GetAdditionalVertexFlags (the matcher masks the call reloc).


// MaskToCount(mask)  (OG 0x004ae9d0, 0x46; [inferred])
// Map a full low-bit mask (2^n - 1) to (8 - n), anything else to 0: how many bits a colour channel loses. Its only
// caller, 0x004ae660, passes the shifted channel masks of a texture format.
int MaskToCount(unsigned mask)
{
    switch (mask) {
    case 0x7f: return 1;
    case 0x3f: return 2;
    case 0x1f: return 3;
    case 0x0f: return 4;
    case 0x07: return 5;
    case 0x03: return 6;
    case 0x01: return 7;
    }
    return 0;
}

// 0x004ae660 [inferred name]. The channel masks of a D3D format, and from them how far each channel is shifted and how
// many bits short of eight it is. Formats without colour channels get no masks at all; A8P8 and P8 are apart, because
// retail's switch counts them as two entries (its search starts at 50..52, 0x004ae668).
void sPixelFormat::Initialise(D3DFORMAT format)
{
    switch (format) {
    case D3DFMT_R8G8B8:
        redMask = 0xff0000;
        greenMask = 0xff00;
        blueMask = 0xff;
        alphaMask = 0;
        bitsPerPixel = 24;
        break;
    case D3DFMT_A8R8G8B8:
        redMask = 0xff0000;
        greenMask = 0xff00;
        blueMask = 0xff;
        alphaMask = 0xff000000;
        bitsPerPixel = 32;
        break;
    case D3DFMT_X8R8G8B8:
        redMask = 0xff0000;
        greenMask = 0xff00;
        blueMask = 0xff;
        alphaMask = 0;
        bitsPerPixel = 32;
        break;
    case D3DFMT_R5G6B5:
        redMask = 0xf800;
        greenMask = 0x7e0;
        blueMask = 0x1f;
        alphaMask = 0;
        bitsPerPixel = 16;
        break;
    case D3DFMT_X1R5G5B5:
        redMask = 0x7c00;
        greenMask = 0x3e0;
        blueMask = 0x1f;
        alphaMask = 0;
        bitsPerPixel = 16;
        break;
    case D3DFMT_A1R5G5B5:
        redMask = 0x7c00;
        greenMask = 0x3e0;
        blueMask = 0x1f;
        alphaMask = 0x8000;
        bitsPerPixel = 16;
        break;
    case D3DFMT_A4R4G4B4:
        redMask = 0xf00;
        greenMask = 0xf0;
        blueMask = 0xf;
        alphaMask = 0xf000;
        bitsPerPixel = 16;
        break;
    case D3DFMT_R3G3B2:
        redMask = 0xe0;
        greenMask = 0x1c;
        blueMask = 3;
        alphaMask = 0;
        bitsPerPixel = 8;
        break;
    case D3DFMT_A8:
        redMask = 0;
        greenMask = 0;
        blueMask = 0;
        alphaMask = 0xff;
        bitsPerPixel = 8;
        break;
    case D3DFMT_A8R3G3B2:
        redMask = 0xe0;
        greenMask = 0x1c;
        blueMask = 3;
        alphaMask = 0xff00;
        bitsPerPixel = 16;
        break;
    case D3DFMT_X4R4G4B4:
        redMask = 0xf00;
        greenMask = 0xf0;
        blueMask = 0xf;
        alphaMask = 0;
        bitsPerPixel = 16;
        break;
    case D3DFMT_UNKNOWN:
    case D3DFMT_A8P8:
        redMask = greenMask = blueMask = alphaMask = 0;
        bitsPerPixel = 0;
        break;
    case D3DFMT_P8:
    case D3DFMT_L8:
    case D3DFMT_A8L8:
    case D3DFMT_A4L4:
    case D3DFMT_V8U8:
    case D3DFMT_L6V5U5:
    case D3DFMT_X8L8V8U8:
    case D3DFMT_Q8W8V8U8:
    case D3DFMT_V16U16:
    case D3DFMT_W11V11U10:
    case D3DFMT_UYVY:
    case D3DFMT_YUY2:
    case D3DFMT_DXT1:
    case D3DFMT_DXT2:
    case D3DFMT_DXT3:
    case D3DFMT_DXT4:
    case D3DFMT_DXT5:
    case D3DFMT_D16_LOCKABLE:
    case D3DFMT_D32:
    case D3DFMT_D15S1:
    case D3DFMT_D24S8:
    case D3DFMT_D24X8:
    case D3DFMT_D24X4S4:
    case D3DFMT_D16:
    case D3DFMT_VERTEXDATA:
    case D3DFMT_INDEX16:
    case D3DFMT_INDEX32:
        redMask = greenMask = blueMask = alphaMask = 0;
        bitsPerPixel = 0;
        break;
    }
    DWord red = redMask;
    DWord green = greenMask;
    DWord blue = blueMask;
    redShift = greenShift = blueShift = alphaShift = 0;
    if (red != 0 && green != 0 && blue != 0) {
        while (!(red & 1)) {
            redShift++;
            red >>= 1;
        }
        while (!(green & 1)) {
            greenShift++;
            green >>= 1;
        }
        while (!(blue & 1)) {
            blueShift++;
            blue >>= 1;
        }
    }
    DWord alpha = alphaMask;
    if (alpha != 0) {
        while (!(alpha & 1)) {
            alphaShift++;
            alpha >>= 1;
        }
    }
    redLoss = (unsigned char)MaskToCount(redMask >> redShift);
    greenLoss = (unsigned char)MaskToCount(greenMask >> greenShift);
    blueLoss = (unsigned char)MaskToCount(blueMask >> blueShift);
    alphaLoss = (unsigned char)MaskToCount(alphaMask >> alphaShift);
    bytesPerPixel = bitsPerPixel >> 3;
}

// cPS2Renderer::LockSurface  (OG 0x004aeac0, 0x27; PC-only, name [inferred])
int cPS2Renderer::LockSurface(const RECT *area, IDirect3DSurface8 *surface, D3DLOCKED_RECT *rect)
{
    if (surface != 0)
        return surface->LockRect(rect, area, 0) == D3D_OK;
    return 0;
}

// cPS2Renderer::UnlockSurface  (OG 0x004aeaf0, 0x12; PC-only, name [inferred])
int cPS2Renderer::UnlockSurface(IDirect3DSurface8 *surface)
{
    return surface->UnlockRect() == D3D_OK;
}

// cPS2Renderer::GetSurfaceDescription  (OG 0x004aeb10, 0x1c; PC-only, name [inferred])
int cPS2Renderer::GetSurfaceDescription(D3DSURFACE_DESC *desc, IDirect3DSurface8 *surface)
{
    g_hr = surface->GetDesc(desc);
    return 1;
}

// The depth buffer formats to try, best first, for a display of up to 16 bits and for a deeper one. Names [inferred].
D3DFORMAT gDepthFormats16[6] = {   // 0x00549e00
    D3DFMT_D16, D3DFMT_D15S1, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D32, D3DFMT_D24X8
};
int gNumDepthFormats16 = 6;        // 0x00549e18
D3DFORMAT gDepthFormats32[6] = {   // 0x00549e1c
    D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D16, D3DFMT_D15S1
};
int gNumDepthFormats32 = 6;        // 0x00549e34

// 0x004aebb0 [inferred name]. Choose the format of the depth buffer: the first of the list that the adapter supports
// with the display mode. 0 = none.
int cPS2Renderer::ChooseDepthFormat()
{
    D3DFORMAT *formats = gDepthFormats32;
    int count = gNumDepthFormats32;
    if (field_808 <= 16) {
        formats = gDepthFormats16;
        count = gNumDepthFormats16;
    }
    ambientUnknown = 0;
    field_24570 = 0;
    for (int i = 0; i < count; i++) {
        if (pD3D->CheckDeviceFormat(pCurObject->adapter, D3DDEVTYPE_HAL, displayMode.Format, D3DUSAGE_DEPTHSTENCIL,
                                    D3DRTYPE_SURFACE, formats[i]) == D3D_OK) {
            if (formats[i] == D3DFMT_D24S8)
                field_24570 = 1;
            presentParameters.AutoDepthStencilFormat = formats[i];
            return 1;
        }
    }
    return 0;
}

// cPS2Renderer::GetAdditionalVertexFlags  (0x004aeb50, slot 68; PS2 name) -- returns 0x10 only when
// bit 3 of the argument is set AND the helper reports 1; otherwise 0. Does not use `this`.
int cPS2Renderer::GetAdditionalVertexFlags(unsigned int mapTypes)
{
    int result = 0;
    if ((mapTypes & 8) && IsDotProduct3Available() == 1)
        result = 0x10;
    return result;
}

// cPS2Renderer::UsesShadowVolumes  (0x004aeb70, slot 100; PS2 name) -- eligibility predicate:
// true only when the slot-102 caps bit (UsingHardwareTransformation) is set, the slot-31 mode (IsStencilBufferPresent) == 1, and both
// thresholds m_detailLevel > 9 and field_4d4 > 8. Both queries are issued through this object's own vtable.
int cPS2Renderer::UsesShadowVolumes()
{
    if (UsingHardwareTransformation() &&
        IsStencilBufferPresent() == 1 &&
        m_detailLevel > 9 && field_4d4 > 8)
        return 1;
    return 0;
}

// cPS2Renderer::GetTextureMemory  (0x004aec60, slot 101; PS2 name) -- field_814 >> 20 (signed).
int cPS2Renderer::GetTextureMemory()
{
    return field_814 >> 0x14;
}

// cPS2Renderer::AreCubeTexturesAvailable  (0x004aeb30, slot 58; PS2 name) -- bit 11 of the current
// render object's second flags word (pCurObject->caps.TextureCaps).
int cPS2Renderer::AreCubeTexturesAvailable()
{
    return (int)((pCurObject->caps.TextureCaps >> 11) & 1);
}

// cPS2Renderer::GetNumScreenResolutions  (0x004ad5a0, slot 91; PS2 name) -- ask Direct3D how
// many display modes the current adapter supports (IDirect3D8::GetAdapterModeCount, slot 6).
int cPS2Renderer::GetNumScreenResolutions()
{
    return (int)pD3D->GetAdapterModeCount(pCurObject->adapter);
}

// 0x004ab890; PS2 0x227410 is a stub returning 1.
int cPS2PrimitiveBuffer::Open(int first, int count, int)
{
    if (count == 0)
        count = numIndices - first;
    m_openFirst = first;
    m_openCount = count;
    if (IsWrittenOnCard()) {
        m_savedIndexBase = indexBase;
        BYTE *data;
        if (m_d3dBuffer->Lock((unsigned int)first, (unsigned int)(count * 2), &data, m_refilled && first == 0 ? D3DLOCK_DISCARD : 0) != D3D_OK)
            return 0;
        indexBase = (unsigned short *)data - m_openFirst;
    }
    return 1;
}

// 0x004ab900; PS2 0x2269b0 reconstructs triangle adjacency instead of copying
// the PC D3D index range.
void cPS2PrimitiveBuffer::Close(int write, int)
{
    if (write == 1) {
        if (nextIndex - indexBase < m_openCount + m_openFirst)
            nextIndex = indexBase + m_openCount + m_openFirst;
    }
    if (IsWrittenOnCard()) {
        m_d3dBuffer->Unlock();
        indexBase = m_savedIndexBase;
        return;
    }
    if (write == 1)
        SendAgain();
}

// The renderer itself. Its start-up code is 0x004ab440, which calls the constructor 0x004ab9e0 through 0x004ab450 and
// registers the call of the destructor 0x004ab470 (0x004ab460).
cPS2Renderer gMDRenderer;   // 0x0058b140


cRenderer *GetDirectX8Renderer()
{
    return &gMDRenderer;
}

// ---------------------------------------------------------------------------------------------
#include "FloatToInt.h"   // FloatToInt (attested header inline, fld/fistp)

#include "Application.h" // cApplication::GetApp(): GetGraphicsSettings/GetAppName/IsEditor/RenderingOptions
#include "RenderGroup.h" // cRenderGroup + sRenderGroupRec (canonical spine header)
#include "TGAReader.h"   // cBitmap -- the white 4 x 4 texture

#include "FPUControl.h"   // FPUSaveState / FPUSetLowPrecisionMode / FPURestoreState
#include "PlatformWindow.h"
#include "CmdLine.h"
#include "PortOptions.h"

// [inferred names] The last member of sScreenSize and two of its inlines. They stand here because one more member or
// inline in Camera.h changes cLegoMechRacer::SetupFootsteps 0x00446790 or cLegoMiniFig::SetupLegodudeFootsteps 0x00450e70.
static int sScreenWidth, sScreenHeight;     // port: the size of the screen before the game changed its mode

struct sScreenSettings : sScreenSize {
    // Expanded in PC 0x004ac130: the ten stores, then the pointer or 0 goes to g_screenSize. PS2 has them too.
    sScreenSettings()
    {
        m_unknown10 = 0;
        ditherEnable = 1;
        antiAliasing = 0;
        writeOnlyVBs = 1;
        largeVertexStorage = 1;
        hardwareTransformAndLighting = 1;
        nVidia = 0;
        vSync = 1;
        tripleBuffer = 0;
        adapter = 0;
    }
    int adapter;            // +0x38  the adapter asked for on the command line
};
LR2_CHECK(sizeof(sScreenSettings) == 0x3c);   // PC and PS2 allocate 0x3c


// 0x004ab9e0, no PS2 counterpart. The element constructors the compiler calls from here follow it, 0x004abdb0..0x004abeb0.
cPS2Renderer::cPS2Renderer()
    : pD3D(0), pDevice(0), field_7ec(VIDEO_RAM_SCHEME_FULL), field_80c(0), field_810(-1), field_814(0), vertexBufferUsage(0), field_24570(0),
      field_245e4(0), counterC6268(0), field_c626c(D3DFILL_SOLID), specularEnabled(1), colorOverrideOn(0), blendOverrideOn(0),
      lightPoolTail(0), globalLightDirection(0.0f, -1.0f, 0.0f), xformDirty(0), cachedStreamVB(0), cachedVShader(0),
      field_c7a24(-1), field_c7a2c(1.0f), field_c7ec0(0), field_c7ec8(0), field_c7ecc(1), resourcesReady(0),
      field_c7ed4(0), field_c7ed8(-1), terrainVB0(0), terrainVB1(0), field_c7ee8(0), field_c7eec(0), field_c7ef0(0),
      particleVertexCount(0), particleVB(0), field_c7efc(0)
{
    int i;
    for (i = 0; i < 32; i++)
        lights[i].slot = (unsigned short)i;
    for (i = 0; i < 800; i++)
        stageTexPool[i + 1] = i;
    for (i = 0; i < 16; i++)
        textureAddressModes[i] = D3DTADDRESS_CLAMP;
    textureAddressModes[1] = D3DTADDRESS_WRAP;
    textureAddressModes[2] = D3DTADDRESS_WRAP;
    textureAddressModes[4] = D3DTADDRESS_MIRROR;
    textureAddressModes[8] = D3DTADDRESS_MIRROR;
    if (cApplication::GetApp()->IsEditor()) {
        field_c7ed4 = 1;
        field_c7ecc = 1;
        resourcesReady = 1;
    }
}

// Port: from 2 GB on the original got negative numbers and took the card for one with little memory.
static int MemorySize(size_t bytes)
{
    return bytes > INT_MAX ? INT_MAX : (int)bytes;
}

// cPS2Renderer::Initialise() -- PC 0x004ac130, renderer vtable slot 0; PS2 0x00224d00 (LR2.MAP). The screen settings are
// shared with the PS2 twin, the Direct3D 8 part is PC-only, so its member names are [inferred].
// This compiler places locals whose address is taken by their names: Width, Height and BPP are spelled as the PS2 debug
// data spells members (cRect, sScreenResStore), Hz follows them [inferred].
int cPS2Renderer::Initialise()
{
    // Port: the size of the screen, or the one chosen in the menu, instead of 640 x 480 in 16 bits and what was saved with a game.
    int Width = 640;
    int Height = 480;
    int BPP = 32;
    int Hz = 60;
    const bool sizeIsGiven = CmdLine_HasArg("/width") || CmdLine_HasArg("/height");
    const bool sizeIsChosen = !sizeIsGiven && PortOption_Get(OPTION_FULL_SCREEN) && ReadPictureSize(Width, Height);
    const bool sizeIsOpen = !sizeIsGiven && !sizeIsChosen;
    if (sizeIsChosen)
        Hz = 0;
    deviceOrdinal = -1;

    MEMORYSTATUS memory;
    fmemclear(&memory, sizeof(memory));
    GlobalMemoryStatus(&memory);
    field_81c = MemorySize(memory.dwTotalPhys);

    g_screenSize = new sScreenSettings;

    if (CmdLine_HasArg("/width"))
        Width = CmdLine_GetArgInt("/width");
    if (CmdLine_HasArg("/height"))
        Height = CmdLine_GetArgInt("/height");
    if (CmdLine_HasArg("/bpp"))
        BPP = CmdLine_GetArgInt("/bpp");
    if (CmdLine_HasArg("/hz"))
        Hz = CmdLine_GetArgInt("/hz");
    if (CmdLine_HasArg("/device"))
        deviceOrdinal = CmdLine_GetArgInt("/device");
    if (CmdLine_HasArg("/wireframe"))
        field_c626c = D3DFILL_WIREFRAME;

    int windowed;
    if (cApplication::GetApp()->IsEditor())
        windowed = 1;
    else
        windowed = !PortOption_Get(OPTION_FULL_SCREEN);
    SetScreenMode(g_screenSize, Width, Height, BPP, windowed == 0);
    ((sScreenSettings *)g_screenSize)->adapter = deviceOrdinal;
    cApplication::GetApp()->RenderingOptions();

    vertexBufferUsage = g_screenSize->writeOnlyVBs == 1 ? D3DUSAGE_WRITEONLY : 0;
    if (!OpenRendererWindow(sizeIsOpen ? 0 : Width, sizeIsOpen ? 0 : Height, windowed == 0, DRAWING_DIRECTX))
        return 0;
    FPUSaveState();
    FPUSetLowPrecisionMode();

    pD3D = Direct3DCreate8(D3D_SDK_VERSION);
    if (pD3D == 0 || EnumerateAdapters() == 0 || adapterCount < 1) {
        SetStartError("DirectX 8 finds no graphics card that it can use.");
        return 0;
    }

    // The first adapter with hardware transform and lighting, unless the command line names one.
    int adapter;
    for (adapter = 0; adapter < adapterCount; adapter++)
        if (adapterInfo[adapter].caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
            break;
    if (adapter == adapterCount)
        adapter = 0;
    if (deviceOrdinal != -1 && deviceOrdinal < adapterCount)
        adapter = deviceOrdinal;
    deviceOrdinal = adapter;
    pCurObject = &adapterInfo[adapter];

    D3DDISPLAYMODE screen;
    if (pD3D->GetAdapterDisplayMode((UINT)adapter, &screen) == D3D_OK) {
        sScreenWidth = (int)screen.Width;
        sScreenHeight = (int)screen.Height;
        if (sizeIsOpen && windowed == 0) {
            Width = sScreenWidth;
            Height = sScreenHeight * 5 > sScreenWidth * 4 ? sScreenWidth * 3 / 4 : sScreenHeight;
            if (!CmdLine_HasArg("/hz"))
                Hz = (int)screen.RefreshRate;
        }
    }

    if (windowed == 1) {
        D3DDISPLAYMODE mode;
        pD3D->GetAdapterDisplayMode(0, &mode);
        Width = (int)mode.Width;
        Height = (int)mode.Height;
        BPP = GetFormatBitDepth(mode.Format);
        Hz = (int)mode.RefreshRate;
        FindDisplayMode(&Width, &Height, &BPP, &Hz);
        int areaWidth, areaHeight;
        PlatformWindowSize(areaWidth, areaHeight);
        displayMode.Width = (unsigned int)areaWidth;
        displayMode.Height = (unsigned int)areaHeight;
        if (cApplication::GetApp()->IsEditor() == 0)
            SetScreenMode(g_screenSize, areaWidth, areaHeight, BPP, 0);
        pCurObject->adapter = 0;
    } else if (FindDisplayMode(&Width, &Height, &BPP, &Hz) != 1) {
        Hz = 0;
        if (FindDisplayMode(&Width, &Height, &BPP, &Hz) != 1) {
            BPP = 16;
            if (FindDisplayMode(&Width, &Height, &BPP, &Hz) != 1) {
                SetStartError("The screen has no mode with at most %d x %d pixels. Try /windowed.", Width, Height);
                return 0;
            }
        }
    }

    if ((pCurObject->caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) && g_screenSize->hardwareTransformAndLighting == 1) {
        field_7f0 = D3DCREATE_HARDWARE_VERTEXPROCESSING;
        if (pCurObject->caps.DevCaps & D3DDEVCAPS_PUREDEVICE)
            field_7f0 = D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_PUREDEVICE;
    } else {
        field_7f0 = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
    }
    if (cApplication::GetApp()->IsEditor())
        field_7f0 |= D3DCREATE_MULTITHREADED;

    fmemclear(&presentParameters, sizeof(presentParameters));
    presentParameters.Windowed = windowed;
    presentParameters.EnableAutoDepthStencil = TRUE;
    presentParameters.hDeviceWindow = (HWND)PlatformNativeWindow();
    presentParameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    presentParameters.MultiSampleType = D3DMULTISAMPLE_NONE;
    presentParameters.BackBufferWidth = displayMode.Width;
    presentParameters.BackBufferHeight = displayMode.Height;
    presentParameters.BackBufferFormat = displayMode.Format;
    ChooseDepthFormat();

    if (windowed == 1) {
        field_7f4 = 0;
        presentParameters.BackBufferCount = 1;
        g_hr = pD3D->CreateDevice(pCurObject->adapter, D3DDEVTYPE_HAL, (HWND)PlatformNativeWindow(), field_7f0, &presentParameters, &pDevice);
        if (g_hr != D3D_OK) {
            SetStartError("DirectX 8 cannot draw in the window (error %08lx).", (unsigned long)g_hr);
            return 0;
        }
    } else {
        field_7f4 = 1;
        if (g_screenSize->antiAliasing == 1) {
            if (pD3D->CheckDeviceMultiSampleType(pCurObject->adapter, D3DDEVTYPE_HAL, displayMode.Format, windowed, D3DMULTISAMPLE_2_SAMPLES) == D3D_OK)
                presentParameters.MultiSampleType = D3DMULTISAMPLE_2_SAMPLES;
            else if (pD3D->CheckDeviceMultiSampleType(pCurObject->adapter, D3DDEVTYPE_HAL, displayMode.Format, windowed, D3DMULTISAMPLE_3_SAMPLES) == D3D_OK)
                presentParameters.MultiSampleType = D3DMULTISAMPLE_3_SAMPLES;
            else if (pD3D->CheckDeviceMultiSampleType(pCurObject->adapter, D3DDEVTYPE_HAL, displayMode.Format, windowed, D3DMULTISAMPLE_4_SAMPLES) == D3D_OK)
                presentParameters.MultiSampleType = D3DMULTISAMPLE_4_SAMPLES;
        }
        presentParameters.FullScreen_RefreshRateInHz = displayMode.RefreshRate;
        presentParameters.FullScreen_PresentationInterval = g_screenSize->vSync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
        if (g_screenSize->tripleBuffer == 1 && g_screenSize->vSync == 1)
            presentParameters.BackBufferCount = 2;
        else
            presentParameters.BackBufferCount = 1;
        g_hr = pD3D->CreateDevice(pCurObject->adapter, D3DDEVTYPE_HAL, (HWND)PlatformNativeWindow(), field_7f0, &presentParameters, &pDevice);
        if (g_hr != D3D_OK) {
            const HRESULT first = g_hr;
            // The mode did not work: fall back to 640 x 480 in 16 bits.
            Width = 640;
            Height = 480;
            BPP = 16;
            Hz = 0;
            if (FindDisplayMode(&Width, &Height, &BPP, &Hz) != 1)
                return 0;
            presentParameters.BackBufferWidth = displayMode.Width;
            presentParameters.BackBufferHeight = displayMode.Height;
            presentParameters.BackBufferFormat = displayMode.Format;
            g_hr = pD3D->CreateDevice(pCurObject->adapter, D3DDEVTYPE_HAL, (HWND)PlatformNativeWindow(), field_7f0, &presentParameters, &pDevice);
            if (g_hr != D3D_OK) {
                SetStartError("DirectX 8 cannot switch to full screen (errors %08lx and %08lx). Try /windowed.", (unsigned long)first, (unsigned long)g_hr);
                return 0;
            }
        }
        SetScreenMode(g_screenSize, (int)displayMode.Width, (int)displayMode.Height, BPP, windowed == 0);
    }

    field_814 = MemorySize(pDevice->GetAvailableTextureMem());
    fmemclear(&transforms.storedWorld, sizeof(transforms.storedWorld));
    transforms.storedWorld._11 = 1.0f;
    transforms.storedWorld._22 = 1.0f;
    transforms.storedWorld._33 = 1.0f;
    transforms.storedWorld._44 = 1.0f;
    DetectNVidia();
    if (InitialiseTextureFormats() == 0) {
        SetStartError("The graphics card has no texture format that the game can use.");
        return 0;
    }

    defaultViewport = CreateViewport(cRect(0, 0, (int)displayMode.Width, (int)displayMode.Height));
    if (defaultViewport == ~0u)
        return 0;
    SetCurrentViewport(defaultViewport);
    FlushRenderStates();
    cRGBA black;
    black.r = black.g = black.b = black.a = (unsigned char)FloatToInt(0.0f);
    SetBackgroundColour(black);
    renderSetupCache.Initialise();
    FlushRenderStates();
    pDevice->LightEnable(31, TRUE);
    pDevice->LightEnable(31, FALSE);
    for (int i = 0; i < 4; i++) {
        EraseBackSurface(7);
        DisplayBackSurface();
    }

    // Texture 0 is a white 4 x 4 bitmap.
    cBitmap bitmap;
    int hasAlpha;
    stageTexPool[0] = LoadTexture("", 0, -1, 0, 1);
    CreateTexture(BITMAP_TYPE_1, stageTexPool[0], 4, 4, 1, hasAlpha, 0);
    unsigned char pixels[4 * 4 * 4];
    bitmap.m_unk10 = 1;
    bitmap.m_numColours = 0;
    bitmap.m_width = 4;
    bitmap.m_height = 4;
    bitmap.bitsPerPixel = 32;
    bitmap.buf4 = pixels;
    fmemset(pixels, -1, sizeof(pixels));
    ((cPS2Texture *)GetTexture(stageTexPool[0]))->UploadBitmap(bitmap);

    field_c7eec = (cPS2VertexBuffer *)CreateVertexBuffer(1, 12000, 0, 1);
    field_c7eec->SetDirectAccess(1);
    field_c7ef0 = CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, 3000 * 6);
    if (field_c7ef0->Open(0, 3000 * 6, 1) == 1) {
        unsigned short *index = field_c7ef0->indexBase;
        for (int quad = 0; quad < 3000; quad++) {
            *index++ = (unsigned short)((quad << 2) + 0);
            *index++ = (unsigned short)((quad << 2) + 1);
            *index++ = (unsigned short)((quad << 2) + 2);
            *index++ = (unsigned short)((quad << 2) + 1);
            *index++ = (unsigned short)((quad << 2) + 3);
            *index++ = (unsigned short)((quad << 2) + 2);
        }
        field_c7ef0->Close(1, 1);
    }
    field_c7efc = CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, 512 * 6);
    if (field_c7efc->Open(0, 512 * 6, 1) == 1) {
        unsigned short *index = field_c7efc->indexBase;
        for (int quad = 0; quad < 512; quad++) {
            *index++ = (unsigned short)((quad << 2) + 0);
            *index++ = (unsigned short)((quad << 2) + 1);
            *index++ = (unsigned short)((quad << 2) + 2);
            *index++ = (unsigned short)((quad << 2) + 1);
            *index++ = (unsigned short)((quad << 2) + 3);
            *index++ = (unsigned short)((quad << 2) + 2);
        }
        field_c7efc->Close(1, 1);
    }
    FUN_004ec2c0(1);

    field_c7f04.m_mapTypes = 0;
    field_c7f04.m_count = 0;
    field_c7f04.m_b7 = 2;
    field_c7f04.AddBlend(0, -1, 0, 0);
    field_c7f04.AddBlend(4, -1, 1, 0);

    cRenderGroup group;
    group.m_textureBlends.Clear();
    group.m_textureBlends.AddBlend(0, 0, 0, 0);
    CreateRenderSetup(group);
    if (field_c7ed4 == 1)
        CreateDynamicBuffers();
    return 1;
}


// 0x004aec70. [inferred] PC device-capability query, no PAL twin.
int cPS2Renderer::IsMultiTextureAvailable()
{
    if (!(pCurObject->caps.DevCaps & D3DDEVCAPS_SEPARATETEXTUREMEMORIES) &&
        pCurObject->caps.MaxTextureBlendStages >= 2 &&
        pCurObject->caps.MaxSimultaneousTextures >= 2)
        return 1;
    return 0;
}


// cPS2Renderer::Shutdown()  (0x004ad060, slot 1; PS2 0x227450 is a void stub). Release every live vertex
// and index buffer, the 16 viewports, the D3D device and factory, restore the FPU and cursor, free the
// display-settings block.
void cPS2Renderer::Shutdown()
{
    int i;
    FUN_004ec2c0(0);
    for (i = 0; i < 5000; i++) {
        cVertexBuffer *vb = &vertexBuffers[i];
        if (vertexBuffers[i].m_storage != 0)
            vb->Delete();
    }
    for (i = 0; i < 5000; i++) {
        cPrimitiveBuffer *ib = &indexBuffers[i];
        if (indexBuffers[i].m_allocated)
            ib->Delete();
    }
    for (i = 0; i < 16; i++)
        DeleteViewport((unsigned int)i);
    if (pDevice != 0) {
        pDevice->Release();
        pDevice = 0;
    }
    if (pD3D != 0) {
        pD3D->Release();
        pD3D = 0;
    }
    FPURestoreState();
    if (field_7f4 == 1)
        ShowCursor(1);
    if (g_screenSize != 0) {
        delete g_screenSize;
        g_screenSize = 0;
    }
}

int cPS2Renderer::IsSizeOfScreen(int width, int height) const { return width == sScreenWidth && height == sScreenHeight; }

// cPS2Renderer::SetScreenResolution(int, int, int, int)  (0x004ad640, slot 93; PS2 0x002253f0, PS2 Renderer Setup.cpp,
// just returns 1). Full screen only: switch to the display mode, reset the device, show the loading picture while the
// device objects are made again, and step the video memory scheme down until they fit. 0 when even the last one fails.
int cPS2Renderer::SetScreenResolution(int width, int height, int bitDepth, int refreshRate)
{
    if (g_screenSize->fullScreen == 1) {
        while (refreshRate != -1) {
            if (FindDisplayMode(&width, &height, &bitDepth, &refreshRate) == 1) {
                presentParameters.BackBufferWidth = displayMode.Width;
                presentParameters.BackBufferHeight = displayMode.Height;
                presentParameters.BackBufferFormat = displayMode.Format;
                ChooseDepthFormat();
                SetScreenMode(g_screenSize, (int)displayMode.Width, (int)displayMode.Height, field_808, g_screenSize->fullScreen);
                SetViewport(defaultViewport, cRect(0, 0, (int)displayMode.Width, (int)displayMode.Height));
                KeepPictureSize(width, height, sScreenWidth, sScreenHeight);
                break;
            }
            if (refreshRate == 0)
                refreshRate = -1;
            else if (refreshRate > 0)
                refreshRate = 0;
        }
        ReleaseDeviceResources();
        while (1) {
            if (pDevice->TestCooperativeLevel() == D3DERR_DEVICELOST)
                return 1;
            pDevice->Reset(&presentParameters);
            pDevice->TestCooperativeLevel();
            FlushRenderStates();
            sOverlayProps props;
            cTextureBlends blends;
            props.texture = sOverlayTexture(field_810, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
            props.corner[0] = sPoint(0.375f, 0.47f);
            props.corner[1] = sPoint(0.625f, 0.53f);
            blends.Clear();
            blends.AddBlend(0, field_810, 0, 0);
            if (field_810 != -1 && resourcePool[field_810].m_inUse) {
                CreateVideoTexture(&resourcePool[field_810]);
                resourcePool[field_810].UpdateVideoTexture();
            }
            for (int i = 0; i < 4; i++) {
                EraseBackSurface(7);
                if (field_810 != -1) {
                    SetRenderPipeline((eRenderPipeline)9);
                    RenderOverlay(props, blends);
                    SetRenderPipeline((eRenderPipeline)10);
                }
                DisplayBackSurface();
            }
            if (field_810 != -1 && resourcePool[field_810].m_inUse)
                resourcePool[field_810].ReleaseVideoTexture();
            RestoreLights();
            CreateDynamicBuffers();
            if (CreateDeviceResources() == 1)
                break;
            ReleaseDeviceResources();
            if (DegradeVideoRAMScheme() == 0)
                break;
        }
        FlushRenderStates();
        if (GetVideoRAMScheme() == 8)
            return 0;
    }
    return 1;
}

// 0x004ada60 [inferred name]. The display mode of the wanted depth and refresh rate (0 = any) that comes
// closest to the wanted size without passing it; the size found goes back to the caller.
int cPS2Renderer::FindDisplayMode(int *width, int *height, int *bitDepth, int *refreshRate)
{
    D3DDISPLAYMODE best;
    D3DDISPLAYMODE mode;
    const UINT count = pD3D->GetAdapterModeCount(pCurObject->adapter);
    int smallest = 0x7fffffff;
    for (UINT i = 0; i < count; i++) {
        fmemclear(&mode, sizeof(mode));
        pD3D->EnumAdapterModes(pCurObject->adapter, i, &mode);
        if (*bitDepth == GetFormatBitDepth(mode.Format) && (int)mode.Width <= *width && (int)mode.Height <= *height &&
            (*refreshRate == 0 || (int)mode.RefreshRate == *refreshRate)) {
            int difference = (*width - (int)mode.Width) + (*height - (int)mode.Height);
            if (smallest > difference) {
                smallest = difference;
                best = mode;
            }
        }
    }
    if (smallest == 0x7fffffff)
        return 0;
    *width = (int)best.Width;
    *height = (int)best.Height;
    field_808 = *bitDepth;
    displayMode = best;
    return 1;
}
