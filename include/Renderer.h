#ifndef LR2_RENDERER_H
#define LR2_RENDERER_H
#include "LayoutCheck.h"

// cRenderer — the render/resource-manager god-object singleton (*(cRenderer**)0x00549dfc). PS2 oracle:
// cRenderer (42 methods across PS2 Rendering.cpp/Textures.cpp/Shadows.cpp/Renderer.cpp). The NAMES are
// PS2-attested and transfer to PC by behaviour; only the BODIES are DirectX 8 (PS2 uses the GS). PC
// method cluster spans 0x004ac000-0x004c1xxx.
//
// SPINE HEADER (the tractable 11/12 view). cRenderer had TWELVE definitions — 8 thin consumer views
// (effect headers + BonusGames.h/BonusVortex.h/BuilderCommon.h/engine InitEngine.cpp), plus 4 owner
// .obj slices. This header unifies the 8 thin views AND the three owner slices that use only
// pointer/scalar fields or raw-offset bodies: Textures.h (texture-manager fields @0x88-0xb0),
// render/Renderer.cpp (InitialiseGeneric, renderer-cache/member setup), shadows/Shadows.cpp (terrainShadowList
// @0x4c4). The FOURTH owner slice — render/Rendering.cpp — is DEFERRED (owner-kept, like the cObject
// owner): it carries the DirectX 8 device fields (IDirect3DDevice8* @0x7b0, viewports @0x24360, the
// ~816KB render-state shadow arrays) and embeds helper types BY VALUE (sViewportRec[16]) that this
// header would otherwise have to define. Merging it is a separate dedicated pass.
//
// All field OFFSETS are exact (each owner's method bodies depend on them). Helper types are
// FORWARD-DECLARED (only ever used as pointers here).
#include "RenderEnums.h"
#include "RGBA.h"          // cRGBA, by value in slot 7 SetBackgroundColour
#include "RenderCache.h"

struct cParticle;
struct cRect;          // Camera.h; CreateViewport(cRect) is PS2-attested (0x00226f60)
struct cRenderGroup;
struct cPrimitiveBuffer;
struct cTextureBlend;
struct cActiveLights;
struct cVertexBuffer;
struct sGraphicsPerformance;
struct cMaterial;
// A registered material-animator entry (0xc bytes): the callback plus the material NAME it drives.
struct cMaterial;
typedef int (*cMaterialAnimator)(cMaterial *m, int mode);
struct sMatAnimEntry {
    cMaterialAnimator animator;      // +0x00
    unsigned char     name[8];       // +0x04  passed straight to GetMaterial(unsigned char*)
};
struct sTextureBind;
struct cSimpleList {
    char *data;             // +0x00
    int   stride;          // +0x04
    int   count;           // +0x08
    int   capacity;        // +0x0c [inferred from allocation size]

    // [inferred] Expanded in InitialiseGeneric (0x004be297).
    cSimpleList(int elementSize) : data(0), stride(elementSize), count(0), capacity(0) {}

    ~cSimpleList();   // [inferred] inline in Renderer.cpp, the only file that deletes a list
    void CopyElements(const cSimpleList &list);   // LR2.MAP, unused; return type [inferred]

    // [inferred] names and inline form. cRenderer::RemoveTerrainFromShadowList 0x004be5e0 is byte-identical with these two
    // expanded in it (it re-reads data and stride per element, where hand-written indexing hoists both); PS2 0x2f7650 has
    // the same steps: drop the count, then slide the tail down one element a byte at a time.
    void *GetElement(int i) { return data + stride * i; }
    void RemoveElement(int i)
    {
        count--;
        if (i < count) {
            int bytes = (count - i) * stride;
            char *dst = (char *)GetElement(i);
            char *src = dst + stride;
            for (int k = 0; k < bytes; k++)
                *dst++ = *src++;
        }
    }
};
LR2_CHECK(sizeof(cSimpleList) == 0x10);
struct cBaseTexture;
struct cMultiFrameTexture;

#include "BGRA.h"   // cBGRA -- what ConvertHSVToBGR returns through a hidden pointer (it has constructors)

struct Vector;
struct Matrix;      // emitted slot 12 SetWorldMatrix overload (LR2.MAP:14135)
struct Quaternion;  // emitted slot 11 SetWorldMatrix overload (LR2.MAP:14136)

struct cRenderer {
    // ---- cRenderer VTABLE VIEW -- 103 slots, PC table 0x00535728 ------------------------------
    // PROVEN (docs/evidence/_audit/crenderer-0x535554-owning-class-cls2-2026-10-17.md): the PC object
    // carries a vptr at +0x00; cRenderer's OWN table is 0x00535728 (103 dwords, extent ends exactly at
    // 0x005358C4 where the next ctor-stored vptr begins), and 90 of its 103 slots hold the MSVC purecall
    // body 0x0051A08F -> the class is ABSTRACT on PC. 0x00535554 is the DERIVED cPS2Renderer table
    // (103 slots, 0 pure) and is NOT modelled here. Sole xref to 0x00535728: mov [esi],0x535728 @0x004ABA1F.
    // The 90 pure slots are therefore declared `= 0`, which is what MSVC 6 needs to fill the slot with
    // __purecall WITHOUT requiring an out-of-line definition (probe: docs/evidence/_audit/, 2026-10-17).
    // SLOT ORDER and COUNT are load-bearing and attested. The names of the 90 pure slots are TRANSFERRED
    // from the cPS2Renderer overrides (LR2.MAP via crenderer-vtable-full-table-vtb1-2026-10-17.md); the
    // 13 non-pure names are attested as cRenderer:: directly (MAP:13632..13644).
    // Entries marked "PC arg types TODO" retain the argument count from the vtb1 ret-N census.
    // For slots 73, 81 and 82, the PC race-light draw and the PAL override signatures establish
    // the pipeline type, the particle setup arguments and the particle reference.
    virtual int Initialise() = 0;   // slot   0  -> PC 0x004ac130
    virtual void Shutdown() = 0;   // slot   1  -> PC 0x004ad060
    virtual int SetLoadingState(int) = 0;   // slot   2  -> PC 0x004dbab0; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual int BeginRendering() = 0;   // slot   3  -> PC 0x004dd130
    virtual int FinishRendering() = 0;   // slot   4  -> PC 0x004dd230
    virtual void SyncDraw() {}   // slot   5  -> PC 0x004038d0
    virtual void FilterScreen() {}   // slot   6  -> PC 0x004038d0
    virtual void SetBackgroundColour(cRGBA) = 0;   // slot   7  -> PC 0x004ae5c0 (LR2.MAP signature; PS2 0x227460 void stub)
    virtual int EraseBackSurface(unsigned int) = 0;   // slot   8  -> PC 0x004dc9b0; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual int DisplayBackSurface() = 0;   // slot   9  -> PC 0x004dfb20
    virtual void SetProjectionMatrix(float, float, float, float, float, int) = 0;  // slot  10  -> PC 0x004de2e0 [naming: PS2 cPS2Renderer override; arg types from the PC body, which sets no return value]
    virtual void SetWorldMatrix(const Matrix *, const Vector *) = 0;   // emitted slot 12 -> PC 0x004de080 (MSVC reverses overload group; PS2 0x226560 void)
    virtual void SetWorldMatrix(const Quaternion *, const Vector *) = 0;   // emitted slot 11 -> PC 0x004ddf30 (PS2 0x2266c0 void)
    virtual void SetNoWorldMatrix() = 0;   // slot  13  -> PC 0x004de110
    virtual void SetViewMatrix(const Matrix *, const Vector *) = 0;   // slot  14  -> PC 0x004de160 [naming: PS2 cPS2Renderer override; argument types from the PS2 signature]
    virtual void SetupLights(const Vector *, float, int, cActiveLights &) = 0; // slot 15 -> PC 0x004bf150; PAL 0x223560
    virtual Vector *GetGlobalLightDirection() = 0;   // slot  16  -> PC 0x004abef0; PAL 0x002274a0
    virtual cVertexBuffer *CreateVertexBuffer(unsigned, int, int, int) = 0; // slot 17; PAL 0x223bf0
    virtual void FinaliseRenderGroup(cRenderGroup &) = 0; // slot 18 -> PC 0x004e9db0
    virtual void ProcessAndRenderGeometry(cRenderGroup &) = 0; // slot 19 -> PC 0x004dd460; PAL 0x2040b0
    virtual void ProcessAndRenderGeometryNoSetup(cRenderGroup &) = 0;   // slot  20  -> PC 0x004dd900 (LR2.MAP signature)
    virtual int ProcessPoint(const Vector &, Vector &) = 0;   // slot  21  -> PC 0x004dd9f0 (PS2 cPS2Renderer::ProcessPoint(const Vector&,Vector&), int)
    virtual float GetProjectedSize(float, float) = 0; // slot 22 -> PC 0x004ddb30; PAL cPS2Renderer::GetProjectedSize(float,float)
    virtual void TransformVector(const Vector &, Vector &) = 0;   // slot  23  -> PC 0x004ddb70 (PS2 TransformVector__12cPS2RendererFRC6VectorR6Vector 0x311e70; ret 8, eax unset)
    virtual float TransformAndProject(const Vector &, Vector &) = 0;   // slot  24  -> PC 0x004ddc00 (PS2 cPS2Renderer::TransformAndProject(const Vector&,Vector&); ret 8; result left in ST0)
    virtual float TransformProjectAndScale(const Vector &, Vector &) = 0;   // slot  25  -> PC 0x004ddce0 (PS2 0x311fe0; ProcessPoint fcomps its ST0 result)
    virtual void CalculateMatrices() = 0;   // slot  26  -> PC 0x004abf00 (PS2 void; PC body ends in a bare ret)
    virtual int DoesMapTypeUseAlphaChannel(int) = 0;   // slot  27  -> PC 0x004e1f20; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual int DoesMapTypeHaveCoordSet(int) = 0;   // slot  28  -> PC 0x004e1f50; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual int DoesMapTypeModifyVertices(int) = 0;   // slot  29  -> PC 0x004e1f80; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual int IsEffectAvailable(eMapType) = 0;   // slot  30  -> PC 0x00406cd0; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual int IsStencilBufferPresent() { return 0; }   // slot  31  -> PC 0x004ac030
    virtual void CreateRenderSetup(cRenderGroup &) = 0; // slot 32 -> PC 0x004e24f0
    virtual void CreateBumpMapDirections(cRenderGroup &) = 0; // slot 33 -> PC 0x004de460
    virtual void SetStencilBuffer(int mode) = 0;   // slot  34  -> PC 0x004dee20; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void SetStencilWrites(int) = 0;   // slot  35  -> PC 0x004dee90; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void SetStencilTestOp(eStencilTestOp) = 0;   // slot  36  -> PC 0x004deed0 (LR2.MAP signature; PS2 0x2275b0 void stub)
    virtual void SetStencilWriteOp(int which, int mode, int ref) = 0;   // slot  37  -> PC 0x004deff0 [naming: PS2 cPS2Renderer override; PC arg types TODO -- only the arg COUNT (3) is measured]
    virtual void SetZBuffer(int enable) = 0;   // slot  38  -> PC 0x004dc7f0; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void SetZBufferBias(unsigned int bias) = 0;   // slot  39  -> PC 0x004dc8c0; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void SetZBufferWriteOnly() = 0;   // slot  40  -> PC 0x004dc900
    virtual void SetSkyBoxClearsZBuffer(unsigned int enable) = 0;   // slot  41  -> PC 0x004dc960; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual int SkyBoxClearsZBuffer() = 0;   // slot  42  -> PC 0x004dc990
    virtual int SunIsVisibleAt(float /*x*/, float /*y*/, int &/*visible*/) { return 0; }   // slot  43  -> PC 0x004abdd0 (PS2 SunIsVisibleAt__9cRendererFffRi)
    virtual unsigned int CreateViewport(cRect) = 0;   // slot  44  -> PC 0x004ae360 (PS2 CreateViewport__12cPS2RendererG5cRect: a viewport index)
    virtual void SetViewport(unsigned int viewport, cRect r) = 0;   // slot  45  -> PC 0x004ae3d0 (PS2 SetViewport(unsigned int,cRect))
    virtual void SetCurrentViewport(unsigned int viewport) = 0;   // slot  46  -> PC 0x004ae430; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void DeleteViewport(unsigned int viewport) = 0;   // slot  47  -> PC 0x004ae5a0 (PS2 DeleteViewport(unsigned int))
    virtual void SetMaterialColourOverride(cRGBA colour) = 0;   // slot  48  -> PC 0x004df190; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void RemoveMaterialColourOverride() = 0;   // slot  49  -> PC 0x004df220
    virtual void SetTransparency(int mode) = 0;   // slot  50  -> PC 0x004dccc0; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void SetTransparencyOverride(int mode) = 0;   // slot  51  -> PC 0x004df230; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void RemoveTransparencyOverride() = 0;   // slot  52  -> PC 0x004df250
    virtual int CreateTexture(eBitmapType, int, int, int, int, int &, int) = 0;   // slot  53  -> PC 0x004d9f20 [naming: PS2 cPS2Renderer override; PC arg types TODO -- only the arg COUNT (7) is measured]
    virtual int CreateMipMaps(const char *, const char *, struct cTGABitmap &);   // slot  54  -> PC 0x004da5e0 [types: PS2 CreateMipMaps__12cPS2RendererFPCcPCcR10cTGABitmap; PC caller cTexture::LoadMIPFile pushes (name, ".MIP", bitmap)]
    virtual int CreateNormalMap(const char *, struct cTGABitmap &);   // slot  55  -> PC 0x004db650 [naming: PS2 cPS2Renderer override; argument types from the PS2 signature]
    virtual int UploadTexture(int, struct cTGABitmap &, eMapType, const char *) = 0;   // slot  56  -> PC 0x004d9cb0 [naming: PS2 cPS2Renderer override; PC arg types TODO -- only the arg COUNT (4) is measured]
    virtual void RemoveTexture(int) = 0;   // slot  57  -> PC 0x004da1e0 (LR2.MAP; PC/PS2 both return nothing)
    virtual int AreCubeTexturesAvailable() = 0;   // slot  58  -> PC 0x004aeb30
    virtual int UploadCubeTexture(int, struct cTGABitmap &, const char *, int) = 0;   // slot  59  -> PC 0x004d9dc0 [naming: PS2 cPS2Renderer override; argument types from the PS2 signature]
    virtual void SetRenderTarget(struct cTexture *) = 0;   // slot  60  -> PC 0x004dfd80 [naming: PS2 cPS2Renderer override; argument types from the PS2 signature]
    virtual void RenderOverlay(struct sOverlayProps &, struct cTextureBlends &) = 0;   // slot  61  -> PC 0x004df260 (PS2 cPS2Renderer::RenderOverlay(sOverlayProps&,cTextureBlends&); caller 0x004b4361/74 pushes both)
    virtual void RenderTerrain(struct cTerrain2 *terrain) = 0;   // slot  62  -> PC 0x004ea690; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void GetTerrainGeometry(struct cTerrain2 &, Vector *, const Vector *, int, struct cRenderGroup &, int);   // slot  63  -> PC 0x004eb9d0 (LR2.MAP signature)
    virtual cPrimitiveBuffer *CreatePrimitiveBuffer(ePrimitiveType, int) = 0; // slot 64; PAL 0x226850
    virtual void SetFog(int enable) = 0;   // slot  65  -> PC 0x004dc6e0; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void SetFogColour(cRGBA colour) = 0;   // slot  66  -> PC 0x004dc740; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void SetFogRange(float start, float end) = 0;   // slot  67  -> PC 0x004dc790 [naming: PS2 cPS2Renderer override; PC arg types TODO -- only the arg COUNT (2) is measured]
    virtual int GetAdditionalVertexFlags(unsigned int mapTypes) = 0;   // slot  68  -> PC 0x004aeb50; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual struct cTexture *GetTexture(int texture) = 0;   // slot  69 (returns the texture record: SetDefaultEnvironmentMap strlen()s its name at +8)  -> PC 0x004ac040; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual struct cBaseTexture *CreateAVIVideoFile(char *, int) = 0;   // slot  70  -> PC 0x004ea460 [naming: PS2 cPS2Renderer override; argument types from the PS2 signature]
    virtual void SetupTextureRedirection(int from, int to) = 0;   // slot  71  -> PC 0x004db900 [naming: PS2 cPS2Renderer override; PC arg types TODO -- only the arg COUNT (2) is measured]
    virtual void SetTextureCoordModifier(cTextureBlend *, eTextureModifier) = 0; // slot 72 -> PC 0x004dfd10; PAL 0x227700
    virtual void SetRenderPipeline(eRenderPipeline) = 0;   // slot 73, PC 0x004e0560
    virtual float GetCustomAlpha() = 0;   // slot  74  -> PC 0x004ac060
    virtual void SetCustomAlpha(float alpha) = 0;   // slot  75  -> PC 0x004ac070; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual void GetPerformanceStats(sGraphicsPerformance &) = 0; // slot 76, PC 0x004ac080; PAL 0x227710
    virtual int GetMaxTextureSize() = 0;   // slot  77  -> PC 0x004ac0a0
    virtual void RenderLineList(Vector *, int) = 0;   // slot  78  -> PC 0x004e02d0 (LR2.MAP signature; PS2 0x227740 void stub)
    virtual void RenderTriangleList(Vector *, int) = 0;   // slot  79  -> PC 0x004e03d0 [naming: PS2 cPS2Renderer override; argument types from the PS2 signature]
    virtual void RenderPolygon(struct cPolygon &) = 0;   // slot  80  -> PC 0x004e0db0
    virtual void SetupParticleRendering(int, eTransparencyType, float, float) = 0; // slot 81, PC 0x004df6b0
    virtual void RenderParticle(cParticle &) = 0;   // slot 82, PC 0x004df7d0
    virtual void RenderParticleSetup(cParticle &) = 0;   // slot 83, PC 0x004df6e0; PAL 0x002ca180
    virtual void RenderShadowVolume(int) = 0;   // slot  84  -> PC 0x004dffb0 (LR2.MAP signature; PS2 0x227780 void stub)
    virtual void RenderShadow() = 0;   // slot  85  -> PC 0x004e00d0
    virtual cVertexBuffer *GetShadowBuffer() = 0;   // slot  86  -> PC 0x004ac0d0
    virtual int InitialisePlatformSpecificGeometry(struct cFile *, struct cModel *, unsigned int, int, int, int) = 0;   // slot  87  -> PC 0x004ac0e0 [naming: PS2 cPS2Renderer override; PC arg types TODO -- only the arg COUNT (6) is measured]
    virtual void DeletePlatformSpecificGeometry(struct cModel *) = 0;   // slot  88  -> PC 0x00403930; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual unsigned short *GetPlatformSpecificGeometry(int, int, int) = 0;   // slot  89  -> PC 0x004abdd0 [naming: PS2 cPS2Renderer override; PC arg types TODO -- only the arg COUNT (3) is measured]
    virtual void SetMapTypeTransform(eMapType, Matrix &, Vector &) = 0;   // slot 90, PC 0x004e18a0; PAL 0x00207260
    virtual int GetNumScreenResolutions() = 0;   // slot  91  -> PC 0x004ad5a0
    virtual void GetScreenResolution(int, int &, int &, int &, int &) = 0;   // slot  92  -> PC 0x004ad5c0 (LR2.MAP signature; PS2 0x2253c0 void)
    virtual int SetScreenResolution(int, int, int, int) = 0;   // slot  93  -> PC 0x004ad640 [naming: PS2 cPS2Renderer override; PC arg types TODO -- only the arg COUNT (4) is measured]
    virtual int UseHighResolutionTextures() { return 0; }   // slot  94  -> PC 0x004dc4c0
    virtual void SetMirrored(int /*mirrored*/) {}   // slot  95, empty inline in LR2.MAP and in the base table 0x00535728
    virtual void SetLoadingTexture(int /*texture*/) {}   // slot  96, the same
    virtual eVideoRAMScheme GetVideoRAMScheme() { return VIDEO_RAM_SCHEME_1; }   // slot  97  -> PC 0x004ac110
    virtual void SetVideoRAMScheme(eVideoRAMScheme) {}   // slot  98  -> PC 0x004dc510; PS2 EraseBackSurface__12cPS2RendererFUi
    virtual int DegradeVideoRAMScheme() { return 0; }   // slot  99  -> PC 0x004dc250
    virtual int UsesShadowVolumes() { return 0; }   // slot 100  -> PC 0x004aeb70
    virtual int GetTextureMemory() { return 0; }   // slot 101  -> PC 0x004aec60
    virtual int UsingHardwareTransformation() { return 0; }   // slot 102  -> PC 0x004ac120

    // Port: what the game did with the DirectX renderer directly. A light keeps the number it got from CreateLight.
    virtual int  CreateLight() = 0;
    virtual void DeleteLight(int light) = 0;
    virtual void SetLight(int light, const struct sLightSettings &settings) = 0;
    virtual void SwitchLight(int light, int on) = 0;
    virtual void SetAmbientLight(const struct sColour &colour) = 0;
    virtual void SaveScreenshot() {}      // F10: saves the picture in the folder for photos (Screenshot.h)
    // For tests ("/texturesums"): the pixels of a texture as red, green, blue, alpha. `side` of a cube. 0 = there is nothing.
    virtual int  ReadTexture(int /*texture*/, int /*side*/, int /*level*/, unsigned char * /*pixels*/) { return 0; }
    // A movie takes over the screen. 0 = this renderer shows none, the movie is skipped.
    virtual int  BeginMovie(int /*width*/, int /*height*/) { return 0; }
    virtual void ShowMoviePicture(const struct sMoviePicture &/*picture*/) {}       // over the whole screen, at once (MovieFile.h)
    virtual void EndMovie() {}
    virtual ~cRenderer() = default;
    // 0x004be460 (PS2 ConvertHSVToBGR__9cRendererFiii) -- 10-bit fixed-point HSV -> packed BGRA.
    cBGRA ConvertHSVToBGR(int h, int s, int v);
    // 0x004be8d0 (LR2.MAP signature). Parameter names and the void return [inferred] from
    // cBonusPickupRenderer::Initialise 0x00491220.
    void        MakeSphere(cRenderGroup *&group, int material, int texture, int detail, float radius, float tiling);
    // 0x004bdf00. **NAME NOW ORACLE-ATTESTED** (2026-08-13): the PS2 twin of cWeaponCorkScrew::Render calls
    // it as `GetZOrder__9cRendererFPC6Vector`, which also fixes the parameter type (`PC6Vector` = const
    // Vector *). It had been carried as the invented placeholder `PrepareBatch4bdf00` -- a name containing
    // its own address -- in TU-local views in src/firework/FireWorks.cpp and src/geyser/Geyser.cpp; both
    // are noted there. Returns the depth-sort key the effect batch is drawn with.
    int         GetZOrder(const Vector *pos);
    // [inferred] Queue an effect for the depth-sorted pass. Expanded in cEffectFlameTrails::Render 0x004761e0, which works
    // the order out first and keeps a second copy of `device` for the call (0x004761f5); 0x00479a9e, 0x0047a8f7, 0x004fe458
    // and 0x00501251 have the same copy.
    void        AddSorted(eRenderType type, void *object, void *effect, int zOrder) { sortedCache->Add(type, object, effect, zOrder); }
    int         GetZOrder(float depth); // PC 0x004bdf30 / PAL 0x002f6cd0
    void        RenderLink(cRenderLink &);          // PC 0x4bda20, PAL 0x2f6650
    void        RenderShadowTexture(struct cRenderObject &); // PC 0x4c6fe0, PAL 0x267c40
    cSortedRenderCache sortedRenderCache;   // +0x04, PC vtable 0x5358d4
    cGroupedRenderCache groupedRenderCache; // +0x2c, PC vtable 0x5358cc
    cShadowRenderCache shadowRenderCache;   // +0x54, PC vtable 0x5358c4
    cSortedRenderCache *sortedCache;   // +0x7c, InitialiseGeneric assigns &sortedRenderCache
    cRenderCache *groupedCache;         // +0x80, InitialiseGeneric assigns &groupedRenderCache
    cRenderCache *shadowCache;          // +0x84, InitialiseGeneric assigns &shadowRenderCache
    void ClearCaches()
    {
        sortedCache->Clear();
        groupedCache->Clear();
        shadowCache->Clear();
    }
    void RenderCache(int cache)
    {
        SetRenderPipeline(RENDER_PIPELINE_0);
        _unk4c8 = 0;
        currentObject = 0;
        if (cache == 0)
            sortedCache->Render();
        else if (cache == 1)
            groupedCache->Render();
        else
            shadowCache->Render();
        if (_unk4c8 != 0)
            SetRenderPipeline(RENDER_PIPELINE_END_CURRENT);
    }
    cMaterial      *materials;             // +0x88   material heap array (stride 0x5c)
    sTextureBind   *binds;                 // +0x8c   texture-bind handle array (stride 8)
    int             bindCount;             // +0x90
    cMultiFrameTexture *multiFrameTextures; // +0x94, 32 animated texture records
    sTextureBind  **releaseList;           // +0x98   binds whose tex needs release/reset
    int             releaseCount;          // +0x9c
    cMaterial     **resourceList;          // +0xa0   materials with animator callbacks @+0x54
    int             resourceCount;         // +0xa4
    sMatAnimEntry  *animators;             // +0xa8   registered material animators (stride 0xc)
    int             animatorCount;         // +0xac
    int             delayedFlag;           // +0xb0   delayed-texture-loading enabled
    struct cTexture *m_textureHash[0x100]; // +0xb4  textures by name hash (cBaseTexture::m_hash): cleared by InitialiseGeneric,
                                           // filled by CreateTGATexture, emptied by UnloadTexture (PS2 +0xb0). [name inferred]
    // Projected-shadow resources (Initialise/ShutdownProjectedShadows, Renderer.cpp). Names [inferred]:
    // PS2 twin uses the same four slots 4 bytes lower (+0x4b0 group, +0x4b4 LoadMaterial result,
    // +0x4b8 LoadTexture result, +0x4bc refcount bumped on every Initialise, dropped by Shutdown).
    struct cRenderGroup *m_shadowGroup;    // +0x4b4  new'd 0x3c render group
    int             m_shadowMaterial;      // +0x4b8  material handle
    int             m_shadowTexture;       // +0x4bc  texture handle
    int             m_shadowRefCount;      // +0x4c0
    cSimpleList    *terrainShadowList;     // +0x4c4  projected-shadow terrain growable array
    int             _unk4c8;               // +0x4c8
    cRenderObject  *currentObject;          // +0x4cc, Model::RenderDirectly [inferred]
    // +0x4d0 effects DETAIL LEVEL (ctor 8, Renderer.cpp). [name inferred] from its consumers' thresholds:
    // Skidmark AddSkidmark > 5, Sparkles > 3, cFlare < 7 / (n + 3) scaling, BoulderSpitter rate scale,
    // Snow three-arm interpolation. Fields +0x4d4..+0x4dc are initialized by InitialiseGeneric.
    int             m_detailLevel;         // +0x4d0
    int             field_4d4;             // +0x4d4  initialized by InitialiseGeneric
    int             field_4d8;             // +0x4d8  initialized by InitialiseGeneric
    int             field_4dc;             // +0x4dc  initialized by InitialiseGeneric; SetDefaultEnvironmentMap sets it 1 when all six cube faces were found, else 0
    // +0x4e0..+0x4f8 (Textures.cpp): the default environment cube map. SetDefaultEnvironmentMap 0x004c1540 stores one
    // texture id per face suffix (_FR/_BK/_UP/_DN/_LF/_RT) and its int argument; PS2 twin 0x4dc/0x4f4 (vptr last there).
    // The class ends here: cPS2Renderer's first member is at +0x4fc.  [names inferred]
    int             m_envMapTextures[6];   // +0x4e0
    int             m_envMapFlag;          // +0x4f8

    // --- Textures.cpp (texture/material manager) ---
    struct cTexture *CreateTGATexture(const char *name, int type, int c, int inUse, int e, int load); // 0x004bfb50 (PS2 0x0020dc80)
    void UpdateResources();                              // 0x004c0910 (PS2 0x0020f0e0)
    void SetDefaultEnvironmentMap(const struct cModelResources &res, int flag);   // 0x004c1540 (PS2 SetDefaultEnvironmentMap__9cRendererFRC15cModelResourcesi)
// Find-or-claim an animated-texture slot in the 32 x 0x194 table @+0x94.
struct cMultiFrameTexture *CreateMultiFrameTexture(const char *name, int flush);  // 0x004c09a0 (PS2 0x0020f1f0)
    void RegisterMaterialAnimator(const unsigned char *name, cMaterialAnimator fn); // 0x004c10d0 (PS2 0x0020ff40)
    void UnregisterMaterialAnimator(cMaterialAnimator fn);  // 0x004c1150 (PS2 0x00210070)
    cMaterial *GetMaterial(int index);                   // 0x004c06d0
    cMaterial *GetMaterial(const unsigned char *name);         // 0x004c06f0
    sTextureBind *GetTextureBind(void *tex);             // 0x004c0b30 (linear search; DONE pack — loop-rotation crack)
    sTextureBind *GetTextureBind(int idx, int maptype);  // 0x004c0ae0 (LR2.MAP Textures.cpp; two-key overload)
    int   AddTexture(cBaseTexture *tex, unsigned short maptype);   // 0x004c0a60
    // PS2 attests the 2nd param as `eMapType`, not int: cRenderer::LoadTexture(const char*,eMapType,
    // int,int,int) @0x0020F400. Kept as `int` because the enumerator NAMES are not attested anywhere and
    // inventing them would be a guess; it is one dword by value either way, so this is a naming TODO, not
    // a layout risk. There is also an attested 1-arg overload cRenderer::LoadTexture(int) @0x0020FAF0.
    int   LoadTexture(const char *name, int mapType, int c, int d, int e); // 0x004c0b70  [param2 TODO: eMapType]
    void  LoadTexture(int idx);   // 0x004c0ec0 (PS2 LoadTexture__9cRendererFi 0x20faf0): bump a bind's refcount
    // 0x004c0770 -- takes a filled cMaterialProps and returns a material handle (stored straight into
    // cLegoMiniFig +0x17c, which cLegoMiniFig::ShutdownShield frees with UnloadMaterial).
    // [NAME UNATTESTED -- deliberately address-based. NO row and NO oracle line; the call is a masked
    //  reloc, so a wrong-but-plausible name would be invisible to the matcher.]
    // 0x004c0770 -- ORACLE-ATTESTED (t240): `LoadMaterial__9cRendererFRC14cMaterialPropsi`.
    // The old `LoadMaterial` was an address-suffixed placeholder, absent from LR2.MAP. The row
    // signature is (const cMaterialProps&, int); the declared pointer spelling is left as-is --
    // a separate param-type question, and both call sites pass a pointer.
    int   LoadMaterial(struct cMaterialProps *props, int flag);            // 0x004c0770
    int   LoadMaterial(const struct cShadeProps &props, int flag);         // 0x004be050 (PS2 LoadMaterial__9cRendererFRC11cShadePropsi)
    void  LoadMaterial(int material);                     // LR2.MAP, unused; return type [inferred]
    void  UnloadTexture(int idx, int maptype);           // 0x004c0ee0 (PS2 UnloadTexture__9cRendererFii)
    void  UnloadAllTextures();                           // LR2.MAP, unused; return type [inferred]
    int   GetTextureIndex(const char *name, int mapType); // LR2.MAP, unused; return type [inferred]
    void  UnloadMaterial(int mat);                         // 0x004c1050
    void  SetDelayedTextureLoading(int flag);            // 0x004c14f0

    // Port: whether the renderer draws a picture of its own that is fitted into the window. Then each size it offers can be used, also in a
    // window. Otherwise the sizes are the modes of the screen, of which the game takes only some.
    virtual int HasOwnPicture() const { return 0; }
    virtual int IsSizeOfScreen(int /*width*/, int /*height*/) const { return 0; }

    // Port: an object that the camera does not see, called in the place of cRenderObject::Render. For shadows and reflections.
    virtual void RenderUnseen(cRenderObject & /*object*/) {}

    // Port, see PortOptions.h: can this ePortOption be changed while the game runs, and do so (one bit for each)
    virtual int  CanUseOption(int) const { return 0; }
    virtual void UseOptions(unsigned) {}
    // Before the keys for the next picture are read: waits for whatever would otherwise hold the game between them and the picture.
    virtual void WaitForTurn() {}
    // How much is made of what it makes beside the game, so that nothing is missing in a race: 0 to 1
    virtual float GetPreparedPart() const { return 1.0f; }

    // --- Renderer.cpp / Shadows.cpp ---
    int   InitialiseGeneric();                           // 0x004be0a0 (PS2 0x2f6f80)
    void  InitialiseTextures();                          // [inferred] inline in Renderer.cpp, expanded in InitialiseGeneric
    void  ShutdownGeneric();                             // 0x004be330 [inferred] unloads every texture and material
    // NAME RECOVERED 2026-08-01 from cModel::ProduceShadowInfo's twin, which calls it as
    // InitialiseProjectedShadows__9cRendererFv -- `Fv` (this only, void), and the PC function is likewise
    // __thiscall with no arguments. Models.h had it as the unnamed "FUN_004be650 shadow-resource init".
    // REFCOUNTED: guards on the counter at +0x130 (this[0x130]) and does the work only on the 0->1 edge,
    // but bumps the counter on EVERY call. Builds the projected-shadow render object (0x3c bytes, fn-ptr
    // callback 0x0043b860), loads "game data\common\effects\shadow*" via LoadTexture, and registers it.
    int   GetRaceDetailLevel() const;       // port: for what changes the race itself and not only the picture
    void  SetOptions(int detailLevel, int option4d4, int option4d8);  // 0x004bec30 (PS2 0x2f7f00)
    void  InitialiseProjectedShadows();                  // 0x004be650 (PS2 InitialiseProjectedShadows__9cRendererFv)
    void  ShutdownProjectedShadows();                    // 0x004be860 (PS2 0x2f7930 ShutdownProjectedShadows__9cRendererFv)
    // PS2 attests both params as cTerrain2* (Renderer.cpp). Declared void* here so existing callers that
    // already hold a void* keep compiling; the attested type is recorded rather than guessed at.
    void  AddTerrainToShadowList(void *terrain);         // 0x004be5b0 (PS2 0x2f7620 cTerrain2*; FLOOR)
    void  RemoveTerrainFromShadowList(void *terrain);    // 0x004be5e0 (PS2 0x2f7650 cTerrain2*)
};
LR2_CHECK((unsigned)&((cRenderer *)0)->m_detailLevel == 0x4d0);
LR2_CHECK((unsigned)&((cRenderer *)0)->field_4dc == 0x4dc);

// The singleton pointer itself. NAME IS ORACLE-ATTESTED: LR2.MAP carries `gpRenderer` in .sdata, owned
// by "PS2 Rendering.cpp"; the definition lives in this TU's PC twin, src/render/Rendering.cpp. Every
// consumer should reach the renderer through THIS declaration -- the tree previously carried ~28 invented
// per-TU names (gRenderer / g_renderer / gAIQuadRenderer / gSkyRenderer / ...) for this one global.
extern cRenderer *gpRenderer;                            // 0x00549dfc; set by SelectRenderer (RenderBackends.h)


#endif // LR2_RENDERER_H
