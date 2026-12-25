#ifndef LR2_PS2RENDERER_H
#define LR2_PS2RENDERER_H
#include "LayoutCheck.h"

// cPS2Renderer: concrete PC DX8 renderer, derived vtable 0x00535554.
// Shared by the Rendering.cpp owner, lighting, movie and render-setup consumers.
// gpRenderer (0x00549dfc) points to the object at 0x0058b140. PAL gpRenderer points
// to the LR2.MAP-named gMDRenderer at 0x003a7740; sibling #4413 records the identity.
// The former sLightTable/cVidRenderV and local renderer layouts are retired.
// Inferred PC member names retain their addressing evidence below.
//
// The 90 overrides of cRenderer's pure slots are declared so the class is not abstract (MSVC6 C2259 refuses
// even an `extern` object of an abstract class). Renderer.h records the evidence for each slot.
#include "Renderer.h"

#include <windows.h>
#include <d3d8.h>      // IDirect3DDevice8 / D3DLIGHT8 (docs/reference/dx8)
#include "PrimitiveBuffer.h"
#include "Point.h"     // sPoint
#include "Lighting.h"  // sColour
#include "RenderGroup.h" // sRenderGroupFlags

struct cRenderGroup;
struct sRenderSetup;
struct Vector;

// One record of the PC D3D8 light pool (stride 0x70). PS2's counterpart is sPS2Light (0xf0 in `PS2Lights`).
// Name [inferred]. Field roles from the PC bodies in src/lighting/PS2Lighting.cpp.
struct sPCLight {
    union {
        unsigned short flags;   // +0x00  the packed word used by SwitchLight and the pool reset
        struct {
            unsigned short inUse:1;          // bit 0, AllocateLight's free-slot scan
            unsigned short switchedOn:1;     // bit 1, SwitchLight's requested state
            unsigned short unknown2:1;
            unsigned short deviceEnabled:1;  // bit 3, LightEnable state
            unsigned short unknown4To15:12;
        } flagBits;
    };
    unsigned short slot;    // +0x02  device light index LightEnable gets (zero-extended)
    float          range;   // +0x04  CommitLight's range (point range / 2^31 for directional) [inferred]
    D3DLIGHT8      light;   // +0x08  handed to IDirect3DDevice8::SetLight (0x68 bytes)

    sPCLight() : flags(0) {}
    void EnableDevice(int on);   // 0x004bf680  header inline, body below gMDRenderer [inferred]
};

#include "Texture.h"
#include "VertexBuffer.h"
#include "TextureBlends.h"
#include "RenderSetupCache.h"
#include "RenderPerformance.h"

typedef unsigned long DWord;


// One viewport slot in cRenderer::viewports[] (stride 0x1c): a 4-byte header then the
// D3DVIEWPORT8 the device is handed.
struct sViewportRec {
    int          header;    // +0x00
    D3DVIEWPORT8 vp;        // +0x04  (0x18 bytes)  -> sizeof 0x1c
    sViewportRec() : header(0) {}
};

// [inferred] One PC adapter record, stride 0x4d8 (1240) in Initialise.
// D3DCAPS8 starts at +0x404: DevCaps +0x420, TextureCaps +0x440,
// TextureFilterCaps +0x444, MaxTextureWidth/Height +0x45c/+0x460,
// TextureOpCaps +0x494, blend-stage/texture counts +0x498/+0x49c.
struct sPCAdapterInfo {
    unsigned int adapter;
    char driver[MAX_DEVICE_IDENTIFIER_STRING];      // +0x004  copied from D3DADAPTER_IDENTIFIER8 by 0x004ad2c0
    char description[MAX_DEVICE_IDENTIFIER_STRING]; // +0x204
    D3DCAPS8 caps;
};
LR2_CHECK(sizeof(sPCAdapterInfo) == 1240);
LR2_CHECK(offsetof(sPCAdapterInfo, caps) == 0x404);

// The 0xa0-stride pool at cRenderer+0x38d8 (slot 69 returns &pool[idx]) is the TEXTURE array: the renderer
// ctor 0x004ab9e0 constructs it by calling cPS2Texture::cPS2Texture (0x004abe50) 800 times, stride 0xa0
// (include/Texture.h).

// One PC map-transform slot at +0xc70a4: active flag followed by the DX8 matrix.
// PAL SetMapTypeTransform (0x207260) transposes a 3x3 into the same conceptual record.
union uXformWord { float f; int i; uXformWord(float value) : f(value) {} }; // retained for the unrelated scalar field_c7a2c
struct sXformSlot { int active; D3DMATRIX matrix; sXformSlot() : active(0) {} };

// [inferred] PC-only transform block embedded at cPS2Renderer+0x53c (no PS2 twin: PS2 keeps its VU0 matrices
// loose at +0x830..+0x9f0 with the dirty flag at +0xab8). Evidence it is ONE object: ProcessPoint (0x004dd9f0)
// and SetRenderPipeline (0x004e0560) take `lea reg,[this+0x53c]`, pass it as ECX to Multiply, address the
// three matrices AND the valid flag off that same register (+0x40.. / +0x24c). Field names [inferred].
struct sPCTransforms {
    D3DMATRIX envMapTransform;  // +0x000 (+0x53c) camera-rotation texture matrix, built by SetViewMatrix; 0x004dfb60 hands it to SetTransform(TEXTUREn)
    D3DMATRIX world;            // +0x040 (+0x57c) handed to SetTransform(WORLD) (slots 12/13)
    D3DMATRIX view;             // +0x080 (+0x5bc) handed to SetTransform(VIEW), SetViewMatrix
    D3DMATRIX projection;       // +0x0c0 (+0x5fc) handed to SetTransform(PROJECTION), slot 10
    D3DMATRIX viewport;         // +0x100 (+0x63c) clip space -> pixels, built by 0x004ae480
    D3DMATRIX worldView;        // +0x140 (+0x67c) world * view (TransformVector reads it)
    D3DMATRIX worldViewProjection; // +0x180 (+0x6bc) worldView * projection
    D3DMATRIX worldToScreen;    // +0x1c0 (+0x6fc) worldViewProjection * viewport
    D3DMATRIX storedWorld;      // +0x200 (+0x73c) the stored world matrix slot 13 commits
    float     nearClipDistance; // +0x240 (+0x77c) slot 10; slot 22 clamps its depth to it
    float     farClipDistance;  // +0x244 (+0x780) slot 10
    float     projectedPixelScale; // +0x248 (+0x784) screen width / 640 * 400 * projection._11
    int       valid;            // +0x24c (+0x788) the combined matrices are current; the world/view/projection setters clear it

    // 0x004ddad0 [inferred name]: out = a * b (row-major 4x4). Never reads `this` (thiscall, ret 0xc).
    // Inline, body in Rendering.h: CalculateMatrices (0x004abf00) expands it, ProcessPoint and SetRenderPipeline
    // (0x004e0560) call the copy, which VC6 emits right after ProcessPoint.
    void Multiply(D3DMATRIX *out, const D3DMATRIX *a, const D3DMATRIX *b);

    // [inferred name] Rebuilds the combined matrices when stale. A member of the block itself: ProcessPoint and
    // SetRenderPipeline hold `this+0x53c` in one register and address the matrix arguments off it (+0x40..+0x1c0),
    // which is the inlined `this` of this method; CalculateMatrices (0x004abf00) forwards here.
    void Calculate()
    {
        if (valid == 0) {
            Multiply(&worldView, &world, &view);
            Multiply(&worldViewProjection, &worldView, &projection);
            Multiply(&worldToScreen, &worldViewProjection, &viewport);
            valid = 1;
        }
    }
};
LR2_CHECK(sizeof(sPCTransforms) == 0x250);
LR2_CHECK(offsetof(sPCTransforms, world) == 0x40);
LR2_CHECK(offsetof(sPCTransforms, worldToScreen) == 0x1c0);
LR2_CHECK(offsetof(sPCTransforms, valid) == 0x24c);

// [inferred] The channel layout of a D3D texture format, 0x20 bytes, filled from the D3DFORMAT.
struct sPixelFormat {
    unsigned char redLoss, redShift;       // +0x00  bits short of eight, bits below the channel [inferred]
    unsigned char greenLoss, greenShift;   // +0x02
    unsigned char blueLoss, blueShift;     // +0x04
    unsigned char alphaLoss, alphaShift;   // +0x06
    DWord redMask;          // +0x08
    DWord greenMask;        // +0x0c
    DWord blueMask;         // +0x10
    DWord alphaMask;        // +0x14
    int   bitsPerPixel;     // +0x18
    int   bytesPerPixel;    // +0x1c [inferred]
    void Initialise(D3DFORMAT format);  // 0x004ae660 [inferred]
};

// [inferred] One texture format the device accepts, stride 0x28.
struct sTextureFormat {
    D3DFORMAT    format;     // +0x00
    int          compressed; // +0x04  set when 0x004da240 picks a DXT format
    sPixelFormat pixels;     // +0x08
};

// [inferred] One particle vertex, D3DFVF_XYZRHW | DIFFUSE | SPECULAR | TEX1 (0x004acfb0 creates particleVB so).
struct sParticleVertex {
    float x, y, z, rhw;
    DWord diffuse, specular;
    float u, v;
};

// [inferred] The two terrain vertices, spelled as the particle vertex above. CreateDynamicBuffers 0x004acfb0 makes terrainVB0
// with D3DFVF_XYZ | NORMAL | DIFFUSE | TEX1 (36 bytes) and, without hardware transformation, terrainVB1 with
// D3DFVF_XYZRHW | DIFFUSE | TEX1 (28 bytes). AddTerrainGrid 0x004eb530 writes the first.
struct sTerrainVertex {
    float x, y, z;
    float normalX, normalY, normalZ;
    DWord diffuse;
    float u, v;
};
struct sTerrainScreenVertex {
    float x, y, z, rhw;
    cBGRA diffuse;
    float u, v;
};

// [inferred] The particle vertex for drawings of a few rectangles in screen space, with colours of the game's own type. Both
// functions that have one on the stack (RenderShadow 0x004e00ec, RenderOverlay 0x004df26c) build it with this constructor.
struct sScreenVertex {
    float x, y, z, rhw;
    cBGRA diffuse, specular;
    cTextureUV uv;
    sScreenVertex() : z(0.0f), diffuse(0), specular(0) {}
};

// [inferred] What 0x004dd460 needs to bind a vertex buffer, filled by 0x004dd8d0.
struct sStreamInfo {
    IDirect3DVertexBuffer8 *buffer;
    int   firstVertex;
    int   stride;
    DWord fvf;
};

// Both constructors are header inlines: their copies 0x004abdb0 and 0x004abe50 follow the constructor of the renderer, which
// calls the first for two of its render caches and expands it for the third.
inline cRenderCache::cRenderCache() : lookupTable(0), orderTable(0), pool(0), capacity(0), tableSize(0) {}

// The flag-halfword clear is cBaseTexture's constructor (four bitfields, one `and word ptr [eax+6],0C000h`); the two dead
// base vtable stores are dropped.
inline cPS2Texture::cPS2Texture()
{
    m_bit1 = 0;
    m_bit2 = 0;
    m_bit3 = 0;
    m_d3dTextures[0] = 0;
    m_d3dTextures[1] = 0;
}

struct cPS2Renderer : cRenderer {
    cPS2Renderer();              // PC 0x004ab9e0
    virtual int Initialise();   // slot   0  -> PC 0x004ac130
    virtual void Shutdown();   // slot   1  -> PC 0x004ad060 (PC: OG `ret` leaves eax unset)
    virtual int SetLoadingState(int);   // slot   2  -> PC 0x004dbab0
    virtual int BeginRendering();   // slot   3  -> PC 0x004dd130
    virtual int FinishRendering();   // slot   4  -> PC 0x004dd230
    virtual void SetBackgroundColour(cRGBA);   // slot   7  -> PC 0x004ae5c0
    virtual int EraseBackSurface(unsigned int);   // slot   8  -> PC 0x004dc9b0
    virtual int DisplayBackSurface();   // slot   9  -> PC 0x004dfb20
    virtual void SetProjectionMatrix(float scale, float fovX, float fovY, float nearClip, float farClip, int perspective); // slot 10 -> PC 0x004de2e0; PAL 0x225cb0
    virtual void SetWorldMatrix(const Matrix *, const Vector *);   // emitted slot 12 -> PC 0x004de080 (MSVC reverses overload group)
    virtual void SetWorldMatrix(const Quaternion *, const Vector *);   // emitted slot 11 -> PC 0x004ddf30
    virtual void SetNoWorldMatrix();   // slot  13  -> PC 0x004de110
    virtual void SetViewMatrix(const Matrix *, const Vector *);   // slot  14  -> PC 0x004de160
    virtual void SetupLights(const Vector *, float, int, cActiveLights &); // slot 15 -> PC 0x004bf150; PAL 0x223560
    virtual Vector *GetGlobalLightDirection() { return &globalLightDirection; }   // slot 16 -> PC 0x004abef0; PAL 0x002274a0
    virtual cVertexBuffer *CreateVertexBuffer(unsigned, int, int, int); // slot 17 -> PC 0x004e94b0
    virtual void FinaliseRenderGroup(cRenderGroup &); // slot 18 -> PC 0x004e9db0
    virtual void ProcessAndRenderGeometry(cRenderGroup &); // slot 19 -> PC 0x004dd460; PAL 0x2040b0
    virtual void ProcessAndRenderGeometryNoSetup(cRenderGroup &);   // slot  20  -> PC 0x004dd900
    virtual int ProcessPoint(const Vector &, Vector &);   // slot  21  -> PC 0x004dd9f0; PS2 0x311d90
    virtual float GetProjectedSize(float, float); // slot 22 -> PC 0x004ddb30; PAL cPS2Renderer::GetProjectedSize(float,float)
    // slot 23 -> PC 0x004ddb70, not reconstructed: FLOOR-NEEDS-ASM (an EBP frame with no locals, the
    // world*view matrix read off gMDRenderer's absolute address instead of `this`, hand-paired fxch/faddp).
    virtual void TransformVector(const Vector &, Vector &);
    virtual float TransformAndProject(const Vector &, Vector &);   // slot  24  -> PC 0x004ddc00
    virtual float TransformProjectAndScale(const Vector &, Vector &);   // slot  25  -> PC 0x004ddce0
    // slot 26 -> PC 0x004abf00; PS2 0x312080 (PS2 Rendering Support.cpp). Header inline on PC: ProcessPoint
    // expands it in place (no virtual call) with Multiply left out of line. SetRenderPipeline calls
    // transforms.Calculate() itself: through this method VC6's inline budget would leave Calculate a call.
    virtual void CalculateMatrices()
    {
        transforms.Calculate();
    }
    virtual int DoesMapTypeUseAlphaChannel(int);   // slot  27  -> PC 0x004e1f20
    virtual int DoesMapTypeHaveCoordSet(int);   // slot  28  -> PC 0x004e1f50
    virtual int DoesMapTypeModifyVertices(int);   // slot  29  -> PC 0x004e1f80
    virtual int IsEffectAvailable(eMapType type) { return 1; }   // slot  30  -> PC 0x00406cd0
    virtual int IsStencilBufferPresent() { return field_24570; }   // slot  31  -> PC 0x004ac030
    virtual void CreateRenderSetup(cRenderGroup &); // slot 32 -> PC 0x004e24f0
    virtual void CreateBumpMapDirections(cRenderGroup &); // slot 33 -> PC 0x004de460
    virtual void SetStencilBuffer(int mode);   // slot  34  -> PC 0x004dee20
    virtual void SetStencilWrites(int);   // slot  35  -> PC 0x004dee90
    virtual void SetStencilTestOp(eStencilTestOp);   // slot  36  -> PC 0x004deed0
    virtual void SetStencilWriteOp(int which, int mode, int ref);   // slot  37  -> PC 0x004deff0
    virtual void SetZBuffer(int enable);   // slot  38  -> PC 0x004dc7f0
    virtual void SetZBufferBias(unsigned int bias);   // slot  39  -> PC 0x004dc8c0
    virtual void SetZBufferWriteOnly();   // slot  40  -> PC 0x004dc900
    virtual void SetSkyBoxClearsZBuffer(unsigned int enable);   // slot  41  -> PC 0x004dc960
    virtual int SkyBoxClearsZBuffer();   // slot  42  -> PC 0x004dc990
    virtual unsigned int CreateViewport(cRect);   // slot  44  -> PC 0x004ae360
    virtual void SetViewport(unsigned int viewport, cRect r);   // slot  45  -> PC 0x004ae3d0 (define viewports[viewport].vp)
    virtual void SetCurrentViewport(unsigned int viewport);   // slot  46  -> PC 0x004ae430
    virtual void DeleteViewport(unsigned int viewport);   // slot  47  -> PC 0x004ae5a0 (viewports[viewport].header = 0)
    virtual void SetMaterialColourOverride(cRGBA colour);   // slot  48  -> PC 0x004df190
    virtual void RemoveMaterialColourOverride();   // slot  49  -> PC 0x004df220
    virtual void SetTransparency(int mode);   // slot  50  -> PC 0x004dccc0
    virtual void SetTransparencyOverride(int mode);   // slot  51  -> PC 0x004df230
    virtual void RemoveTransparencyOverride();   // slot  52  -> PC 0x004df250
    virtual int CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels, int &hasAlpha, int noSystemCopy);   // slot  53  -> PC 0x004d9f20
    virtual int CreateMipMaps(const char *, const char *, struct cTGABitmap &);   // slot  54  -> PC 0x004da5e0
    virtual int CreateNormalMap(const char *, struct cTGABitmap &);   // slot  55  -> PC 0x004db650
    virtual int UploadTexture(int texture, struct cTGABitmap &bitmap, eMapType type, const char *name);   // slot  56  -> PC 0x004d9cb0
    virtual void RemoveTexture(int);   // slot  57  -> PC 0x004da1e0
    virtual int AreCubeTexturesAvailable();   // slot  58  -> PC 0x004aeb30
    virtual int UploadCubeTexture(int, struct cTGABitmap &, const char *, int);   // slot  59  -> PC 0x004d9dc0
    virtual void SetRenderTarget(struct cTexture *);   // slot  60  -> PC 0x004dfd80
    virtual void RenderOverlay(struct sOverlayProps &, struct cTextureBlends &);   // slot  61  -> PC 0x004df260
    virtual void RenderTerrain(struct cTerrain2 *terrain);   // slot  62  -> PC 0x004ea690
    virtual void GetTerrainGeometry(struct cTerrain2 &, Vector *, const Vector *, int, struct cRenderGroup &, int);   // slot  63  -> PC 0x004eb9d0
    virtual cPS2PrimitiveBuffer *CreatePrimitiveBuffer(ePrimitiveType, int); // slot 64 -> PC 0x004e9e10
    virtual void SetFog(int enable);   // slot  65  -> PC 0x004dc6e0
    virtual void SetFogColour(cRGBA colour);   // slot  66  -> PC 0x004dc740
    virtual void SetFogRange(float start, float end);   // slot  67  -> PC 0x004dc790
    virtual int GetAdditionalVertexFlags(unsigned int mapTypes);   // slot  68  -> PC 0x004aeb50
    virtual struct cTexture *GetTexture(int texture) { return &resourcePool[texture]; }   // slot  69  -> PC 0x004ac040
    virtual struct cAVIVideoFile *CreateAVIVideoFile(char *, int);   // slot  70  -> PC 0x004ea460
    virtual void SetupTextureRedirection(int from, int to);   // slot  71  -> PC 0x004db900
    virtual void SetTextureCoordModifier(cTextureBlend *, eTextureModifier); // slot 72 -> PC 0x004dfd10; PAL 0x227700
    virtual void SetRenderPipeline(eRenderPipeline);   // slot 73, PC 0x004e0560
    virtual float GetCustomAlpha() { return field_c7a2c.f; }   // slot  74  -> PC 0x004ac060
    virtual void SetCustomAlpha(float alpha) { field_c7a2c.f = alpha; }   // slot  75  -> PC 0x004ac070
    virtual void GetPerformanceStats(sGraphicsPerformance &stats) { performance.Read(stats); } // slot 76, PC 0x004ac080
    virtual int GetMaxTextureSize() { return __min(__min(pCurObject->caps.MaxTextureWidth, pCurObject->caps.MaxTextureHeight), 0x400); }   // slot  77  -> PC 0x004ac0a0
    virtual void RenderLineList(Vector *, int);   // slot  78  -> PC 0x004e02d0
    virtual void RenderTriangleList(Vector *, int);   // slot  79  -> PC 0x004e03d0
    virtual void RenderPolygon(struct cPolygon &);   // slot  80  -> PC 0x004e0db0
    virtual void SetupParticleRendering(int, eTransparencyType, float, float); // slot 81, PC 0x004df6b0
    void BeginParticleRendering();    // LR2.MAP, unused on PC; return types [inferred]
    void FinishParticleRendering();
    virtual void RenderParticle(cParticle &);   // slot 82, PC 0x004df7d0
    virtual void RenderParticleSetup(cParticle &);   // slot  83  -> PC 0x004df6e0
    virtual void RenderShadowVolume(int);   // slot  84  -> PC 0x004dffb0
    virtual void RenderShadow();   // slot  85  -> PC 0x004e00d0
    virtual struct cPS2VertexBuffer *GetShadowBuffer() { return field_c7eec; }   // slot  86  -> PC 0x004ac0d0
    virtual int InitialisePlatformSpecificGeometry(struct cFile *, struct cModel *, unsigned int, int, int, int) { return 0; }   // slot  87  -> PC 0x004ac0e0
    virtual void DeletePlatformSpecificGeometry(struct cModel *) {}   // slot  88  -> PC 0x00403930
    virtual unsigned short *GetPlatformSpecificGeometry(int, int, int) { return 0; }   // slot  89  -> PC 0x004abdd0
    virtual void SetMapTypeTransform(eMapType, Matrix &, Vector &);   // slot  90  -> PC 0x004e18a0
    virtual int GetNumScreenResolutions();   // slot  91  -> PC 0x004ad5a0
    virtual void GetScreenResolution(int, int &, int &, int &, int &);   // slot  92  -> PC 0x004ad5c0
    virtual int SetScreenResolution(int, int, int, int);   // slot  93  -> PC 0x004ad640
    virtual int UseHighResolutionTextures();   // slot  94  -> PC 0x004dc4c0
    virtual void SetMirrored(int mirrored) { field_80c = mirrored; }   // slot  95  -> PC 0x004ac0f0
    virtual void SetLoadingTexture(int texture) { field_810 = texture; }   // slot  96  -> PC 0x004ac100
    virtual eVideoRAMScheme GetVideoRAMScheme() { return field_7ec; }   // slot  97  -> PC 0x004ac110
    virtual void SetVideoRAMScheme(eVideoRAMScheme);   // slot  98  -> PC 0x004dc510
    virtual int DegradeVideoRAMScheme();   // slot  99  -> PC 0x004dc250
    virtual int UsesShadowVolumes();   // slot 100  -> PC 0x004aeb70
    virtual int GetTextureMemory();   // slot 101  -> PC 0x004aec60
    virtual int UsingHardwareTransformation() { return (~field_7f0 >> 5) & 1; }   // slot 102  -> PC 0x004ac120

    // ---- non-virtual PC/DX8 members reached directly on gMDRenderer ----
    // 0x004aec70 -- 1 when the device can multitexture: D3DCAPS8 (@+0x820 -> caps) DevCaps lacks 0x4000
    // (D3DDEVCAPS_SEPARATETEXTUREMEMORIES) and MaxTextureBlendStages / MaxSimultaneousTextures are both > 1.
    // [name inferred from the caps fields; no PS2 twin -- PC-only]
    int  IsMultiTextureAvailable();
    int  IsDotProduct3Available(); // 0x004e6380 [inferred], forwards to the setup cache
    // 0x004e5f90 -- try a freshly built render setup on the D3D8 device (+0x7b0); 0 = rejected.
    // [name inferred; PC-only, the PS2 CreateRenderSetup is an 8-byte stub]
    int  DrawCommitGeometry(sRenderSetup *setup, cRenderGroup *rg, int flag);

    // PC-only texture-stage setup used by movie playback (0x004e1e60).
    // [inferred] Body resets stages, binds a stage texture and selects clamped coordinates.
    void PrepareMovieTexture(int mode);
    // 0x004de990 [inferred name] LR2.MAP lists CreateBumpMapCoords next to CreateBumpMapDirections (PC 0x004de460); called
    // for groups with a bump map.
    void CreateBumpMapCoords(struct cRenderGroup &group);
    // [inferred name, inlining evidence only] Expanded in ProcessAndRenderGeometry (0x004dd528) and
    // ProcessAndRenderGeometryNoSetup (0x004dd90d): the first calls GetStreamInfo, the second expands it.
    void SetBuffers(cPS2VertexBuffer *vertices, cPrimitiveBuffer *primitives);
    void SetGroupFlags(struct sRenderGroupFlags flags);   // [inferred, inlining evidence only] both expanded in 0x004dd460
    void DrawPasses(struct cRenderGroup &group, struct cPrimitiveBuffer *primitives);
    void PrepareDefaultTexture(); // 0x004e1fa0 [inferred], reset two-stage modulation
    // [inferred] 0x004dfec0, float RGBA input cached as D3DRS_AMBIENT.
    void SetAmbientColour(const sColour &colour);

    // PC-only format helpers [inferred names]. Allocation 0x4ea080 calls both
    // with gMDRenderer in ECX, proving non-static renderer members.
    unsigned GetVertexFVF(unsigned flags, int uvCount); // 0x4e9fd0
    int TryAllocateVertexBuffer(unsigned flags, int vertices, int uvCount, int dynamic, cPS2VertexBuffer *); // PC 0x4e9420 [inferred]
    sPCVertexStorage *AllocateVertexStorage(unsigned flags, int vertices, int uvCount, int dynamic); // PC 0x4e9640 [inferred]
    int GetFVFVertexSize(unsigned fvf);                 // 0x4ea000

    // ---- PC D3D8 light pool (the PS2 Lighting.cpp TU, src/lighting/PS2Lighting.cpp) ----
    // PC-only helpers with no PS2 twin (PS2 writes its own `PS2Lights` pool inline); names [inferred].
    int AllocateLight();                                                   // 0x004bf0a0
    void ReleaseLight(unsigned int id);                                              // 0x004bf0f0
    sPCLight *LookupLight(int id);                                         // 0x004bf840
    void GetD3DLight(int id, D3DLIGHT8 **out);                             // 0x004bf7a0
    float GetDirectionalBrightness();                                       // 0x004bf860 [inferred]
    void CommitLight(int id, const Vector *pos, const Vector *dir, float range);  // 0x004bf7c0

    // DX8 data from Rendering.cpp; field roles remain inferred where noted.
    int               textureAddressModes[16];    // +0x4fc [inferred] a D3DTEXTUREADDRESS for each addressing number
    sPCTransforms     transforms;                  // +0x53c .. +0x78c  (see sPCTransforms above)
    // The current viewport in pixels, all written by 0x004ae480, which copies size to halfSize as one
    // two-float object. Names [inferred].
    sPoint            viewportMin;                 // +0x78c  left, top
    sPoint            viewportMax;                 // +0x794  right, bottom
    sPoint            viewportSize;                // +0x79c
    sPoint            viewportHalfSize;            // +0x7a4
    IDirect3D8       *pD3D;                        // +0x7ac  the IDirect3D8 factory (Direct3DCreate8)
    IDirect3DDevice8 *pDevice;                    // +0x7b0
    int               deviceOrdinal;               // +0x7b4 [inferred]
    D3DPRESENT_PARAMETERS presentParameters;       // +0x7b8 .. +0x7ec, given to IDirect3DDevice8::Reset
    eVideoRAMScheme   field_7ec;                   // +0x7ec  (slot 97 getter)
    DWord             field_7f0;                   // +0x7f0  caps word; slot 102 tests bit 5 (inverted)
    int               field_7f4;                   // +0x7f4 [inferred] 1 = full-screen device (Initialise 0x004ac663 sets it); Shutdown re-shows the cursor
    D3DDISPLAYMODE    displayMode;                 // +0x7f8  [inferred] chosen by FindDisplayMode 0x004ada60
    int               field_808;                   // +0x808  its bits per pixel (0x004adb72); compared < 0x11 in Flush
    DWord             field_80c;                   // +0x80c  != 0 -> depth-bias mode in Flush; slot 95 setter
    DWord             field_810;                   // +0x810  slot 96 setter
    int               field_814;                   // +0x814  compared >= 0x1000000 (16 M) for hi-res
    char              _pad1b1[0x81c - 0x818];     // +0x818
    int               field_81c;                   // +0x81c  video RAM bytes (>= 0x9600000 = 150 MB)
    sPCAdapterInfo *pCurObject;                // +0x820  current render object (its +0x444 = flags)
    sTextureFormat   *textureFormats[8];           // +0x824 [inferred], indexed by cPS2Texture::m_format
    sTextureFormat   *compressedFormats[8];        // +0x844 [inferred]
    sPCAdapterInfo    adapterInfo[10];             // +0x864  [inferred] the adapters EnumerateAdapters accepted
    int               adapterCount;                // +0x38d4 [inferred]
    // +0x38d8 -- 0xa0-stride resource pool. COUNT [inferred]: 800 records end at 0x22cd8, 4 bytes short of
    // the next attested field; only the base and stride are attested (slot 69).
    cPS2Texture       resourcePool[800];          // +0x38d8 .. 0x22cd8  the texture array (see above)

    // +0x22cd8 -- default texture followed by 800 texture redirections.
    // Constructor 0x4ab9e0 initializes entries 1..800 to their texture indices;
    // 0x4e1fa0 reads entry 0 and slot 71 writes texture+1.
    int               stageTexPool[801];           // +0x22cd8 .. 0x2395c
    int               formatCount;                 // +0x2395c [inferred]
    sTextureFormat    formatTable[64];             // +0x23960 .. 0x24360 [inferred]
    sViewportRec      viewports[16];              // +0x24360  (stride 0x1c, ends 0x24520)
    int               defaultViewport;            // +0x24520 [inferred] the whole screen, created by Initialise
    int               curViewportIdx;             // +0x24524
    D3DMATERIAL8      currentMaterial;             // +0x24528 [inferred]
    DWord             vertexBufferUsage;           // +0x2456c, D3DUSAGE_WRITEONLY selector [inferred]
    int               field_24570;                 // +0x24570  stencil/feature mode (== 1 gates slots 34/35/37)
    int               ambientUnknown;              // +0x24574 [inferred, role unknown]
    sColour           ambientColour;               // +0x24578
    char              _pad24588[0x24598 - 0x24588];
    cBGRA             ambientBGRA;                 // +0x24598 the same colour as given to D3DRS_AMBIENT
    DWord             stageFactorColour;           // +0x2459c [inferred]
    D3DMATERIAL8      backgroundMaterial;          // +0x245a0 [inferred name] slot 7 SetBackgroundColour fills it
    int               field_245e4;                // +0x245e4  cleared by the constructor [role unknown]
    cPCPerformanceCounters performance;            // +0x245e8 .. 0x25148
    cRenderSetupCache renderSetupCache;              // +0x25148 .. 0x28768
    cPS2VertexBuffer  vertexBuffers[5000];         // +0x28768 .. 0x8a1e8
    sPCVertexStorage  vertexStorage[128];          // +0x8a1e8 .. 0x8b3e8
    cPS2PrimitiveBuffer indexBuffers[5000];       // +0x8b3e8 .. 0xc5d68 (stride 0x30; ctor 0x004abe30)
    sPCBufferAllocation indexStorage[64];         // +0xc5d68 .. 0xc6268 [inferred], shared by indexBuffers
    int               counterC6268;                // +0xc6268  slot 41 inc/dec, slot 42 tests > 0 (unsigned)
    DWord             field_c626c;                 // +0xc626c  value written to D3DRS 8 in Flush
    int               specularEnabled;             // +0xc6270 [inferred] BeginRendering sets it, 0x004dd0b0 applies it
    int               colorOverrideOn;             // +0xc6274  slot 48 sets 1, slot 49 clears
    sColour           colorOverride;               // +0xc6278  slot 48: byte / 255 per channel
    int               blendOverrideOn;             // +0xc6288  slot 51 sets 1, slot 52 clears
    int               blendOverrideMode;           // +0xc628c  forced mode SetBlendMode uses when on
    sPCLight          lights[32];                  // +0xc6290
    int               lightPoolTail;               // +0xc7090  one past the highest light in use [inferred]
    Vector            globalLightDirection;         // +0xc7094  slot 16 returns this three-float vector
    int               xformDirty;                  // +0xc70a0  slot 90 sets 1
    sXformSlot        xformSlots[10];              // +0xc70a4  stride 0x44; 10 fill exactly to 0xc734c
    DWord             rsShadow[172];              // +0xc734c  renderStateShadow[]  (ends 0xc75fc)
    DWord             samplerDirty[8];            // +0xc75fc  per-stage sampler dirty markers
    IDirect3DVertexBuffer8 *cachedStreamVB;       // +0xc761c  cached SetStreamSource vertex buffer
    DWord             cachedVShader;              // +0xc7620  cached SetVertexShader/FVF handle
    DWord             tssShadow[8 * 32];          // +0xc7624  textureStageStateShadow[] (ends 0xc7a24)
    int               field_c7a24;                // +0xc7a24 [role unknown] SetRenderPipeline(8) resets it to -1
    sRenderGroupFlags groupFlags;                 // +0xc7a28 [inferred] draw flags of the group being drawn (0x004dd488)
    uXformWord        field_c7a2c;                 // +0xc7a2c  slot 74 reads it as float, slot 75 stores a DWord
    cAVIVideoFile     videoFiles[4];               // +0xc7a30  [inferred] name, see Texture.h
    int               field_c7ec0;                // +0xc7ec0  cleared by the constructor
    int               field_c7ec4;                // +0xc7ec4, render-setup cache mode
    int               field_c7ec8;                // +0xc7ec8 [role unknown] non-zero: slot 84 leaves D3DRS_STENCILPASS alone
    int               field_c7ecc;                // +0xc7ecc  SetLoadingState: 1 in states 0 and 1, 0 in state 2
    int               resourcesReady;             // +0xc7ed0 [inferred] SetLoadingState: 0 in state 0; BeginRendering needs it
    int               field_c7ed4;                // +0xc7ed4, gates immediate hardware-buffer creation
    int               field_c7ed8;                // +0xc7ed8 material handle made by 0x004ec2c0
    int               field_c7edc;                // +0xc7edc vertex count of the three buffers below [inferred]
    IDirect3DVertexBuffer8 *terrainVB0;           // +0xc7ee0 [inferred] created by 0x004acfb0. Two members, not an array: the
    IDirect3DVertexBuffer8 *terrainVB1;           // +0xc7ee4            constructor clears them amid its initializers (0x004abcb6)
    cPS2PrimitiveBuffer *field_c7ee8;             // +0xc7ee8 index buffer made by 0x004ec2c0
    cPS2VertexBuffer *field_c7eec;                 // +0xc7eec  slot 86 getter; Initialise creates it (12000 vertices);
                                                   //           SetRenderPipeline(3) binds its D3D buffer, size and m_storage->fvf
    cPS2PrimitiveBuffer *field_c7ef0;              // +0xc7ef0  Initialise: 3000-quad index list; SetRenderPipeline(3) binds it
    int               particleVertexCount;         // +0xc7ef4 [inferred]
    IDirect3DVertexBuffer8 *particleVB;              // +0xc7ef8
    cPS2PrimitiveBuffer *field_c7efc;              // +0xc7efc  Initialise: 512-quad index list; SetRenderPipeline(5) binds it
    BYTE             *particleData;                // +0xc7f00 Lock output
    cTextureBlends    field_c7f04;                 // +0xc7f04 .. 0xc7f2c, the end of the object (0x0065306c follows it)



    // Existing PC helper names [inferred]; shared ownership replaces the local class.
    // [inferred inline helper] Identical cached texture binding in 0x4e1e60/0x4e1fa0.
    void BindTextureHandle(int stage, int texture)
    {
        if (samplerDirty[stage] != texture) {
            samplerDirty[stage] = texture;
            pDevice->SetTexture(stage, resourcePool[texture].m_d3dTextures[1]);
        }
    }

    void FlushParticles(); // 0x004df760 [inferred]
    sParticleVertex *AllocateParticleVertices(); // 0x004df720 [inferred]
    // Texture and device-resource helpers, PC-only; names [inferred].
    void AddTextureFormat(D3DFORMAT format);              // 0x004d8800
    int  InitialiseTextureFormats();                      // 0x004d8840
    int  ChooseTextureFormat(int type, int compressed, int hasCompressed); // 0x004da240
    int  GetMipLevels(int width, int height);             // 0x004d9030
    int  CreateSystemTexture(cPS2Texture *texture, int useCompressed); // 0x004d9050
    int  CreateVideoTexture(cPS2Texture *texture);        // 0x004d9160
    void ScaleBitmap(struct cBitmap &source, struct cBitmap &destination); // 0x004d8950 [inferred], called at 0x004d9439
    int  UploadMipLevels(cPS2Texture *texture, struct cTGABitmap &bitmap, int face); // 0x004d92a0
    int  InitialiseTexture(cPS2Texture *texture, int width, int height, int mipLevels, int noSystemCopy, int bitsPerPixel, int cube); // 0x004d9970
    void ClampTextureSize(int *width, int *height, int cube); // 0x004d9ae0
    int CreateMipLevel(int level, struct cTGABitmap &bitmap); // 0x004dac90 [inferred]
    unsigned char FindNearestColour(const cBGRA *palette, cBGRA colour); // 0x004db5c0 [inferred]
    unsigned int GetChannelBits(unsigned int mask);       // 0x004ad130 [inferred]
    int  ChooseDepthFormat();                             // 0x004aebb0 [inferred]
    void DetectNVidia();                                  // 0x004acd00 [inferred] sets field_c7ec4 for some NVidia chips
    void PrepareBitmap(struct cTGABitmap &bitmap);        // 0x004d9b70
    // 0x004eb530 [inferred]; RenderTerrain 0x004ea690 calls it with the renderer in ecx (0x004eae16)
    void AddTerrainGrid(sTerrainVertex *&vertex, struct sMapGrid *map, int level, int &numIndices, int &numVertices, int kind);
    void InitTerrainRendering();   // LR2.MAP (PS2 Render Terrain.cpp), no code in the PC program; return type [inferred]
    void CopyBitmap(int level, struct cBitmap &bitmap, sTextureFormat *format, D3DLOCKED_RECT &rect); // 0x004d8c90
    int  LockSurface(const RECT *area, IDirect3DSurface8 *surface, D3DLOCKED_RECT *rect); // 0x004aeac0
    int  UnlockSurface(IDirect3DSurface8 *surface);       // 0x004aeaf0
    int  GetSurfaceDescription(D3DSURFACE_DESC *desc, IDirect3DSurface8 *surface); // 0x004aeb10
    void ReleaseDeviceResources();                        // 0x004db9c0
    int  ClipOverlay(struct sOverlayProps &props);        // 0x004fb880, PS2 0x00260ee0
    int  CreateDynamicBuffers();                          // 0x004acfb0
    int  CreateDeviceResources();                         // 0x004dc000
    void CopyDefaultSkyBox();                           // 0x004dbbe0 [inferred]
    void RestoreLights();                                 // 0x004bf6e0
    void SetActiveLightsToHardware(struct cActiveLights &active);   // inline in PS2 Lighting.cpp; a free function in the PS2 link map
    void ApplyTextureTransform(cTextureBlend *blend, int stage); // 0x004dfb60
    // [inferred] An inline read: DrawCommitGeometry 0x004e6063 has the device in a register before it works out the
    // arguments of CreateVertexBuffer, one of them a virtual call, and does not read the member again after it.
    IDirect3DDevice8 *GetDevice() const { return pDevice; }
    // [inferred] Owner-approved 2026-12-22. Which side to cull; the same expression stands at seven places in
    // Rendering.cpp, and only with it as an inline does FlushRenderStates 0x004adba0 run out of VC6's inline budget
    // at the call where retail does.
    DWord GetCullMode() const { return field_80c != 0 ? D3DCULL_CW : D3DCULL_CCW; }
    void  PrepareStageFactorColour();                     // 0x00479030 [inferred] empty body, folded with other empty ones
    // [inferred, one function] Read inline in sRenderSetupStage::Apply 0x004e2160. Reason: the load order. Command 5 loads the
    // material's alpha first (0x004e2259), command 6 the custom alpha (0x004e228d); with the plain member the first is turned round.
    float GetMaterialAlpha() const { return currentMaterial.Ambient.a; }
    DWord GetStageFactorColour();                         // 0x004dff90
    DWord GetInverseStageFactorColour();                  // 0x004dffa0
    void SetRenderState(DWord state, DWord value);
    void SetTextureStageState(DWord stage, DWord type, DWord value);
    void SetStreamSource(IDirect3DVertexBuffer8 *vb, UINT stride, DWord fvf); // 0x004e0d40 [inferred]
    void SetTexCoordTransformStages(int mode);
    void ResetTextureStages();
    void FlushRenderStates();
    int  IsTextureFormatSupported(DWord fmt);
    int  EnumerateAdapters();                     // 0x004ad2c0 [inferred]
    D3DFORMAT GetDisplayFormat() { return displayMode.Format; }  // [inferred]
    int  FindDisplayMode(int *width, int *height, int *bitDepth, int *refreshRate); // 0x004ada60 [inferred]
    void ApplyMaterial(int material);             // 0x004dd0b0 [inferred]
    void ApplyMaterial(cRenderGroup &group);      // 0x004dcf30 [inferred]
    void ApplyViewport(D3DVIEWPORT8 *vp);         // 0x004ae480 [inferred] (pixel rect + viewportMatrix)
    // tiny vtable accessors (0x4ac030..0x4ac090 cluster). Field meanings unconfirmed -> local names.
    // 0x004ad540 [inferred name, PC-only] D3DFORMAT -> bits per pixel. A non-virtual MEMBER: every PC caller
    // (GetScreenResolution 0x004ad5c0, Initialise 0x004ac130) loads ecx = this before the call; the body
    // never reads it.
    unsigned int GetFormatBitDepth(unsigned int fmt);
    void FUN_004ec2c0(int mode);   // 0x004ec2c0 [inferred] PC-only, no PS2 twin: 1 = Initialise builds a resource, 0 = Shutdown releases it
};
// FUN_004adfe0 -- write-through render-state cache: skip the device call when the shadow already
// holds `value`. D3DRS enum indexes rsShadow directly. `inline` so callers (SetFogRange /
// SetZBuffer) reproduce the OG's inlined store-then-load schedule. In the OG this method is
// ALSO emitted standalone (FUN_004adfe0) because non-inlined callers exist in other TUs; those are
// out of scope here, so g_keepSetRenderState in PCRendererSetup.cpp takes its address to force the same standalone
// emission and keep the FUN_004adfe0 golden regressible. Here and not in Rendering.h: sRenderSetupStage::Apply 0x004e2160 expands it too.
inline void cPS2Renderer::SetRenderState(DWord state, DWord value)
{
    if (rsShadow[state] != value) {
        rsShadow[state] = value;
        GetDevice()->SetRenderState((D3DRENDERSTATETYPE)state, value);
    }
}

// FUN_004ae310 -- write-through texture-stage-state cache, keyed by (stage<<5)|type. `inline` so the
// compiler treats it the way the OG's class-body member was treated: repeated calls in
// ResetTextureStages inline until the per-caller budget is spent, then emit as real calls.
inline void cPS2Renderer::SetTextureStageState(DWord stage, DWord type, DWord value)
{
    DWord *p = &tssShadow[(stage << 5) | type];
    if (*p != value) {
        *p = value;
        GetDevice()->SetTextureStageState(stage, (D3DTEXTURESTAGESTATETYPE)type, value);
    }
}
// 0x004e0d40 [inferred name] -- write-through cache for stream 0 and the FVF shader. Inline for the same reason:
// SetRenderPipeline expands it for pipeline 3 and calls the out-of-line copy (0x004e0d40, emitted right after it)
// for pipeline 5; ProcessAndRenderGeometry and RenderLineList (vb == 0) carry expansions too. A cached non-null
// buffer returns before the shader check.
inline void cPS2Renderer::SetStreamSource(IDirect3DVertexBuffer8 *vb, UINT stride, DWord fvf)
{
    if (vb == 0) {
        cachedStreamVB = vb;
        if (cachedVShader != fvf) {
            cachedVShader = fvf;
            GetDevice()->SetVertexShader(fvf);
        }
    } else if (cachedStreamVB != vb) {
        cachedStreamVB = vb;
        GetDevice()->SetStreamSource(0, vb, stride);
        if (cachedVShader != fvf) {
            cachedVShader = fvf;
            GetDevice()->SetVertexShader(fvf);
        }
    }
}

// [inferred name] Header inline, expanded in ReleaseDeviceResources 0x004db9c0, SetScreenResolution 0x004ad640 and
// DrawCommitGeometry 0x004e5f90. (Here, not in Texture.h, because it needs the D3D types.)
inline void cPS2Texture::ReleaseVideoTexture()
{
    if (m_d3dTextures[1] != 0) {
        if (m_bit3 == 1)
            ((IDirect3DCubeTexture8 *)m_d3dTextures[1])->Release();
        else
            ((IDirect3DTexture8 *)m_d3dTextures[1])->Release();
        m_d3dTextures[1] = 0;
    }
}

LR2_CHECK(offsetof(cPS2Renderer, renderSetupCache) == 0x25148);
LR2_CHECK(offsetof(cPS2Renderer, vertexBuffers) == 0x28768);
LR2_CHECK(offsetof(cPS2Renderer, vertexStorage) == 0x8a1e8);
LR2_CHECK(offsetof(cPS2Renderer, indexBuffers) == 0x8b3e8);
LR2_CHECK(offsetof(cPS2Renderer, pDevice) == 0x7b0);
LR2_CHECK(offsetof(cPS2Renderer, lights) == 0xc6290);
LR2_CHECK(sizeof(sPCLight) == 0x70);

extern cPS2Renderer gMDRenderer;   // 0x0058b140 (PS2 0x003a7740)

// Turns the Direct3D light on or off when that is a change. Out of line in SetupLights (0x004bf19c), expanded in
// SwitchLight (0x004bed4e), ReleaseLight (0x004bf10d) and RestoreLights (0x004bf748).
inline void sPCLight::EnableDevice(int on)
{
    if (on == 0) {
        if (flagBits.deviceEnabled) {
            gMDRenderer.GetDevice()->LightEnable(slot, 0);
            flagBits.deviceEnabled = 0;
        }
    } else {
        if (!flagBits.deviceEnabled) {
            gMDRenderer.GetDevice()->LightEnable(slot, 1);
            flagBits.deviceEnabled = 1;
        }
    }
}

#endif // LR2_PS2RENDERER_H
