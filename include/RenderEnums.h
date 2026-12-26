#ifndef LR2_RENDERENUMS_H
#define LR2_RENDERENUMS_H

// LR2.MAP names both enum types. Enumerator spellings are [inferred].
// The PC and PAL race-light draw select 5 before particle setup and 6 after the last submission.
enum eRenderPipeline {
    // cPS2Renderer::SetRenderPipeline 0x004e0560 handles 0..14; an odd value opens a pipeline, the next one closes it.
    RENDER_PIPELINE_0 = 0,   // cParticleManager::Render resets the pipeline first [inferred spelling]
    RENDER_PIPELINE_1,
    RENDER_PIPELINE_2,
    RENDER_PIPELINE_3,
    RENDER_PIPELINE_4,
    RENDER_PIPELINE_BEGIN_PARTICLES = 5,
    RENDER_PIPELINE_END_PARTICLES = 6,
    RENDER_PIPELINE_BEGIN_POLYGONS = 7,   // RenderPolygon
    RENDER_PIPELINE_END_POLYGONS = 8,
    RENDER_PIPELINE_BEGIN_OVERLAYS = 9,   // RenderOverlay
    RENDER_PIPELINE_END_OVERLAYS = 10,
    RENDER_PIPELINE_11,
    RENDER_PIPELINE_12,
    RENDER_PIPELINE_13,
    // PAL SetRenderPipeline maps 14 to the closing phase for the currently open pipeline.
    RENDER_PIPELINE_END_CURRENT = 14
};

// cPS2Renderer::SetTransparency on PC disables blending for 0 and
// selects D3DBLEND_ONE for both source and destination for 4. Its switch 0x004dccc0 handles 0..7.
enum eTransparencyType {
    TRANSPARENCY_OPAQUE = 0,
    TRANSPARENCY_1,
    TRANSPARENCY_2,
    TRANSPARENCY_3,
    TRANSPARENCY_ADDITIVE = 4,
    TRANSPARENCY_5,
    TRANSPARENCY_6,
    TRANSPARENCY_7
};

// LR2.MAP attests the type; numeric enumerator spelling is [inferred]. The renderer keeps one transform for each of ten types.
enum eMapType {
    MAP_TYPE_0 = 0, MAP_TYPE_1, MAP_TYPE_2, MAP_TYPE_3, MAP_TYPE_4,
    MAP_TYPE_5, MAP_TYPE_6, MAP_TYPE_7, MAP_TYPE_8, MAP_TYPE_9
};

// LR2.MAP names the type (cPS2Renderer::CreateTexture). PC 0x004d9f20 maps 0 and 1 to texture format 7 and
// 2 to format 3; enumerator spelling is [inferred].
enum eBitmapType { BITMAP_TYPE_0 = 0, BITMAP_TYPE_1 = 1, BITMAP_TYPE_2 = 2 };

// Type attested by the render-cache Add methods. Enumerator spelling [inferred].
// What an entry of a render cache draws (cRenderer::RenderLink 0x004bda20). Spellings [inferred].
enum eRenderType {
    RENDER_TYPE_0 = 0,   // a render group of an object
    RENDER_TYPE_1 = 1,   // an object's whole model
    RENDER_TYPE_2 = 2,   // a particle
    RENDER_TYPE_3 = 3,   // a polygon
    RENDER_TYPE_4 = 4,   // an effect renderer
    RENDER_TYPE_5 = 5    // an effect object
};

// How far the renderer has gone to save video memory. LR2.MAP names the type (cRenderer::SetVideoRAMScheme); the nine steps are
// those of DegradeVideoRAMScheme 0x004dc250. Enumerator spellings are [inferred].
enum eVideoRAMScheme {
    VIDEO_RAM_SCHEME_FULL,
    VIDEO_RAM_SCHEME_1,
    VIDEO_RAM_SCHEME_NO_ANTIALIASING,
    VIDEO_RAM_SCHEME_ONE_BACK_BUFFER,
    VIDEO_RAM_SCHEME_4,
    VIDEO_RAM_SCHEME_SMALL_FORMATS,
    VIDEO_RAM_SCHEME_LOW_RESOLUTION,
    VIDEO_RAM_SCHEME_HALF_TEXTURES,
    VIDEO_RAM_SCHEME_FAILED
};

// LR2.MAP names the type; zero clears the modifier in CreateRenderSetup.
// SetTextureCoordModifier 0x004dfd10 tests for 1. Enumerator spelling is inferred.
enum eTextureModifier { TEXTURE_MODIFIER_NONE = 0, TEXTURE_MODIFIER_1 = 1 };

// LR2.MAP names the type (cPS2Renderer::SetStencilTestOp(eStencilTestOp)). PC 0x004deed0 accepts 0..7 and
// maps value i to D3DCMPFUNC i + 1, so the order is NEVER..ALWAYS; enumerator spellings are [inferred].
enum eStencilTestOp {
    STENCIL_TEST_NEVER = 0,
    STENCIL_TEST_LESS = 1,
    STENCIL_TEST_EQUAL = 2,
    STENCIL_TEST_LESSEQUAL = 3,
    STENCIL_TEST_GREATER = 4,
    STENCIL_TEST_NOTEQUAL = 5,
    STENCIL_TEST_GREATEREQUAL = 6,
    STENCIL_TEST_ALWAYS = 7
};

// LR2.MAP names the type (second parameter of cPS2Renderer::SetStencilWriteOp). PC 0x004deff0 accepts 0..7 and maps value i to
// D3DSTENCILOP i + 1; enumerator spellings are [inferred].
enum eStencilWriteOp {
    STENCIL_WRITE_KEEP = 0,
    STENCIL_WRITE_ZERO = 1,
    STENCIL_WRITE_REPLACE = 2,
    STENCIL_WRITE_INCRSAT = 3,
    STENCIL_WRITE_DECRSAT = 4,
    STENCIL_WRITE_INVERT = 5,
    STENCIL_WRITE_INCR = 6,
    STENCIL_WRITE_DECR = 7
};

// LR2.MAP names the primitive-type enum; the PS2 GetNumIndices switch accepts
// six values (0..5). The original enumerator spellings are not in the map.
enum ePrimitiveType {
    PRIMITIVE_TYPE_0 = 0,
    PRIMITIVE_TYPE_1 = 1,
    PRIMITIVE_TYPE_2 = 2,
    PRIMITIVE_TYPE_3 = 3,
    PRIMITIVE_TYPE_4 = 4,
    PRIMITIVE_TYPE_5 = 5
};

#endif
