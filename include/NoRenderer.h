#ifndef LR2_NORENDERER_H
#define LR2_NORENDERER_H

// Draws nothing and opens no window ("/renderer none"): for tests, and for builds that have no renderer. The race runs as with a picture.
// Port only. cOpenGLRenderer takes from here what it cannot draw yet.
#include "BasicRenderer.h"
#include "RenderPerformance.h"
#include "StateHash.h"

struct cNoRenderer : cBasicRenderer {
    cTexture *GetTexture(int texture) override { return &m_textures[texture]; }
    int  SetLoadingState(int) override { return 1; }
    int  BeginRendering() override { return 1; }
    int  FinishRendering() override { return 0; }
    void SetBackgroundColour(cRGBA) override {}
    int  EraseBackSurface(unsigned int) override { return 1; }
    int  DisplayBackSurface() override
    {
        char name[32];
        StateHash_PictureDue(name);      // "/pictures": there is none to save
        return 1;
    }
    void FinaliseRenderGroup(cRenderGroup &) override {}
    void ProcessAndRenderGeometry(cRenderGroup &) override {}
    void ProcessAndRenderGeometryNoSetup(cRenderGroup &) override {}
    int  IsEffectAvailable(eMapType) override { return 1; }
    int  IsStencilBufferPresent() override { return 1; }
    int  UsingHardwareTransformation() override { return 1; }
    int  UsesShadowVolumes() override { return m_detailLevel > 9 && field_4d4 > 8; }
    int  UseHighResolutionTextures() override { return field_4d8 < 4; }
    int  GetTextureMemory() override { return 256; }
    void CreateRenderSetup(cRenderGroup &) override {}
    void CreateBumpMapDirections(cRenderGroup &) override {}
    void SetStencilBuffer(int) override {}
    void SetStencilWrites(int) override {}
    void SetStencilTestOp(eStencilTestOp) override {}
    void SetStencilWriteOp(int, int, int) override {}
    void SetZBuffer(int) override {}
    void SetZBufferBias(unsigned int) override {}
    void SetZBufferWriteOnly() override {}
    void SetMaterialColourOverride(cRGBA) override {}
    void RemoveMaterialColourOverride() override {}
    void SetTransparency(int) override {}
    void SetTransparencyOverride(int) override {}
    void RemoveTransparencyOverride() override {}
    int  AreCubeTexturesAvailable() override { return 1; }
    void SetRenderTarget(cTexture *) override {}
    void RenderOverlay(sOverlayProps &, cTextureBlends &) override {}
    void RenderTerrain(cTerrain2 *terrain) override { ChooseTerrainDetail(*terrain); }
    void SetFog(int) override {}
    void SetFogColour(cRGBA) override {}
    void SetFogRange(float, float) override {}
    void SetRenderPipeline(eRenderPipeline) override {}
    void GetPerformanceStats(sGraphicsPerformance &stats) override { stats = sGraphicsPerformance(); }
    void RenderLineList(Vector *, int) override {}
    void RenderTriangleList(Vector *, int) override {}
    void RenderPolygon(cPolygon &) override {}
    void SetupParticleRendering(int, eTransparencyType, float, float) override {}
    void RenderParticle(cParticle &) override {}
    void RenderParticleSetup(cParticle &) override {}
    void RenderShadowVolume(int) override {}
    void RenderShadow() override {}
    void SetMapTypeTransform(eMapType, Matrix &, Vector &) override {}
    int  GetNumScreenResolutions() override { return 1; }
    void GetScreenResolution(int, int &width, int &height, int &depth, int &refresh) override
    {
        width = g_screenSize->w;
        height = g_screenSize->h;
        depth = 32;
        refresh = 60;
    }
    int  SetScreenResolution(int, int, int, int) override { return 1; }

private:
    cTexture m_textures[MAX_TEXTURES];
};

#endif // LR2_NORENDERER_H
