// Tests src/render/shaders/MetalShaders.h without the game and without a window: the graphics card takes every shader with every constant the
// game uses, the shaders for vertices fit to those for pixels, and a flat thing is drawn with the texture, colour and place it should have.
// The same for MetalModernShaders.h, without the constants. "metaltest times" says how long each of those takes.
#include "DrawValues.h"
#include "shaders/MetalModernShaders.h"
#include "shaders/MetalShaders.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#import <Metal/Metal.h>      // after the game's, as Apple has an enum with values called cFile and cObject

static int sFailed = 0;
#define CHECK(condition) do { if (!(condition)) { printf("FAILED in line %d: %s\n", __LINE__, #condition); sFailed++; } } while (0)

struct sPushed {        // slot 0, as in the shaders
    float transform[4][4];
    float leastAlpha;
};
enum { PUSHED_SLOT = 0, VERTEX_SLOT = 30, SIZE = 16 };

static id<MTLDevice> sCard;

static id<MTLLibrary> Compile(const char *name, NSString *text)
{
    MTLCompileOptions *const options = [MTLCompileOptions new];
    options.languageVersion = MTLLanguageVersion2_3;
    options.preserveInvariance = YES;
    NSError *error = nil;
    const id<MTLLibrary> library = [sCard newLibraryWithSource:text options:options error:&error];
    if (library == nil) {
        printf("FAILED: %s: %s\n", name, error.localizedDescription.UTF8String);
        sFailed++;
    }
    return library;
}

static id<MTLLibrary> Compile(const char *name, const char *text) { return Compile(name, @(text)); }

static id<MTLLibrary> Compile(const char *name, const char *const *parts)
{
    NSMutableString *const text = [NSMutableString new];
    for (; *parts; parts++)
        [text appendString:@(*parts)];
    return Compile(name, text);
}

static id<MTLFunction> Specialise(id<MTLLibrary> library, bool first, int second)
{
    if (library == nil)
        return nil;
    MTLFunctionConstantValues *const values = [MTLFunctionConstantValues new];
    [values setConstantValue:&first type:MTLDataTypeBool atIndex:0];
    [values setConstantValue:&second type:MTLDataTypeInt atIndex:1];
    NSError *error = nil;
    const id<MTLFunction> function = [library newFunctionWithName:@"main0" constantValues:values error:&error];
    if (function == nil) {
        printf("FAILED: constants %d, %d: %s\n", first, second, error.localizedDescription.UTF8String);
        sFailed++;
    }
    return function;
}

// Everything the vertices of a model can have, one after the other
static MTLVertexDescriptor *ModelVertices()
{
    static const MTLVertexFormat formats[4] = { MTLVertexFormatFloat3, MTLVertexFormatFloat3, MTLVertexFormatUChar4Normalized, MTLVertexFormatFloat2 };
    static const NSUInteger offsets[4] = { 0, 12, 24, 28 };
    MTLVertexDescriptor *const vertices = [MTLVertexDescriptor vertexDescriptor];
    for (NSUInteger i = 0; i < 4; i++) {
        vertices.attributes[i].format = formats[i];
        vertices.attributes[i].offset = offsets[i];
        vertices.attributes[i].bufferIndex = VERTEX_SLOT;
    }
    vertices.layouts[VERTEX_SLOT].stride = 36;
    return vertices;
}

static MTLVertexDescriptor *FlatVertices()
{
    MTLVertexDescriptor *const vertices = [MTLVertexDescriptor vertexDescriptor];
    vertices.attributes[0].format = MTLVertexFormatFloat4;
    vertices.attributes[0].offset = offsetof(sFlatVertex, x);
    vertices.attributes[1].format = MTLVertexFormatUChar4Normalized;
    vertices.attributes[1].offset = offsetof(sFlatVertex, colour);
    vertices.attributes[2].format = MTLVertexFormatFloat2;
    vertices.attributes[2].offset = offsetof(sFlatVertex, uv);
    for (NSUInteger i = 0; i < 3; i++)
        vertices.attributes[i].bufferIndex = VERTEX_SLOT;
    vertices.layouts[VERTEX_SLOT].stride = sizeof(sFlatVertex);
    return vertices;
}

static id<MTLRenderPipelineState> MakePipeline(const char *name, id<MTLFunction> vertex, id<MTLFunction> pixel, MTLVertexDescriptor *vertices)
{
    if (vertex == nil)
        return nil;
    MTLRenderPipelineDescriptor *const wanted = [MTLRenderPipelineDescriptor new];
    wanted.vertexFunction = vertex;
    wanted.fragmentFunction = pixel;
    wanted.vertexDescriptor = vertices;
    wanted.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
    NSError *error = nil;
    const id<MTLRenderPipelineState> pipeline = [sCard newRenderPipelineStateWithDescriptor:wanted error:&error];
    if (pipeline == nil) {
        printf("FAILED: pipeline %s: %s\n", name, error.localizedDescription.UTF8String);
        sFailed++;
    }
    return pipeline;
}

static int sPipelines = 0;

// All constants: lit and where the second texture comes from for the vertices, holes and how textures are combined for the pixels
static void TestPair(const char *name, const char *vertexText, const char *pixelText, int lastFrom, int firstCombine, int lastCombine)
{
    const id<MTLLibrary> vertexLibrary = Compile(name, vertexText), pixelLibrary = Compile(name, pixelText);
    for (int lit = 0; lit < 2; lit++)
        for (int from = 0; from <= lastFrom; from++)
            for (int holes = 0; holes < 2; holes++)
                for (int combine = firstCombine; combine <= lastCombine; combine++) {
                    MakePipeline(name, Specialise(vertexLibrary, lit != 0, from), Specialise(pixelLibrary, holes != 0, combine), ModelVertices());
                    sPipelines++;
                }
}

// A rectangle over the left half, half red and opaque, through a texture of two pixels: the left one is white, the right one blue and transparent
static void TestPicture()
{
    const id<MTLLibrary> vertexLibrary = Compile("flat.vert", sFlatVertexText), pixelLibrary = Compile("flat.frag", sFlatFragmentText);
    MTLTextureDescriptor *const size = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:SIZE height:SIZE mipmapped:NO];
    size.usage = MTLTextureUsageRenderTarget;
    size.storageMode = MTLStorageModePrivate;
    const id<MTLTexture> target = [sCard newTextureWithDescriptor:size];
    const id<MTLTexture> picture = [sCard newTextureWithDescriptor:[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                                                       width:2 height:1 mipmapped:NO]];
    const unsigned char pixels[8] = { 255, 255, 255, 255, 0, 0, 255, 0 };
    [picture replaceRegion:MTLRegionMake2D(0, 0, 2, 1) mipmapLevel:0 withBytes:pixels bytesPerRow:8];
    const id<MTLSamplerState> sampler = [sCard newSamplerStateWithDescriptor:[MTLSamplerDescriptor new]];
    const id<MTLBuffer> seen = [sCard newBufferWithLength:SIZE * SIZE * 4 options:MTLResourceStorageModeShared];

    sFlatVertex corners[4] = {};
    for (int i = 0; i < 4; i++) {
        corners[i].x = i & 1 ? 0.0f : -1.0f;
        corners[i].y = i & 2 ? -1.0f : 1.0f;
        corners[i].w = 1.0f;
        const unsigned char colour[4] = { 255, 255, 128, 255 };       // blue, green, red, alpha
        memcpy(&corners[i].colour, colour, sizeof(colour));
        const float place[2] = { i & 1 ? 1.0f : 0.0f, 0.5f };
        memcpy(&corners[i].uv, place, sizeof(place));
    }
    const sPushed pushed = { { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } }, 0.5f };
    const id<MTLCommandQueue> queue = [sCard newCommandQueue];
    for (int holes = 0; holes < 2; holes++) {
        const id<MTLRenderPipelineState> pipeline = MakePipeline("flat", Specialise(vertexLibrary, false, 0), Specialise(pixelLibrary, holes != 0, 0), FlatVertices());
        if (pipeline == nil)
            return;
        MTLRenderPassDescriptor *const pass = [MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture = target;
        pass.colorAttachments[0].loadAction = MTLLoadActionClear;
        pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 1, 0, 1);
        const id<MTLCommandBuffer> commands = [queue commandBuffer];
        const id<MTLRenderCommandEncoder> drawing = [commands renderCommandEncoderWithDescriptor:pass];
        [drawing setRenderPipelineState:pipeline];
        [drawing setVertexBytes:corners length:sizeof(corners) atIndex:VERTEX_SLOT];
        [drawing setVertexBytes:&pushed length:sizeof(pushed) atIndex:PUSHED_SLOT];
        [drawing setFragmentBytes:&pushed length:sizeof(pushed) atIndex:PUSHED_SLOT];
        [drawing setFragmentTexture:picture atIndex:0];
        [drawing setFragmentSamplerState:sampler atIndex:0];
        [drawing drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
        [drawing endEncoding];
        const id<MTLBlitCommandEncoder> copying = [commands blitCommandEncoder];
        [copying copyFromTexture:target sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(SIZE, SIZE, 1)
                        toBuffer:seen destinationOffset:0 destinationBytesPerRow:SIZE * 4 destinationBytesPerImage:0];
        [copying endEncoding];
        [commands commit];
        [commands waitUntilCompleted];
        CHECK(commands.status == MTLCommandBufferStatusCompleted);
        const unsigned char *const row = (const unsigned char *)seen.contents + SIZE * 4 * 3;
        const unsigned char halfRed[4] = { 128, 255, 255, 255 }, blue[4] = { 0, 0, 255, 0 }, nothing[4] = { 0, 255, 0, 255 };
        CHECK(memcmp(row + 1 * 4, halfRed, 4) == 0);
        CHECK(memcmp(row + 6 * 4, holes ? nothing : blue, 4) == 0);
        CHECK(memcmp(row + 12 * 4, nothing, 4) == 0);
    }
}

// As in cVulkanPipelines::Make. What the pixels get in the second constant: eTextureCombine, for the terrain the number of its textures
static void TestAll()
{
    TestPair("model", sModelVertexText0, sModelFragmentText0, 0, 0, 5);
    TestPair("model, second texture", sModelVertexText1, sModelFragmentText1, 2, 0, 5);
    TestPair("model, cube", sModelVertexText1, sModelFragmentText2, 2, 0, 5);
    TestPair("model, bumps", sModelBumpsVertexText, sModelBumpsFragmentText, 0, 0, 5);
    TestPair("terrain", sTerrainVertexText, sTerrainFragmentText, 0, 1, 4);
    TestPair("terrain, bumps", sTerrainBumpsVertexText, sTerrainBumpsFragmentText, 0, 1, 4);
    MakePipeline("volume", Specialise(Compile("volume.vert", sVolumeVertexText), false, 0), nil, ModelVertices());
    sPipelines++;
}

// Those of the modern renderer. They read the vertices from a buffer themselves. 0 for pixels = only the depth
static void TestModern(bool printsTimes)
{
    static const struct { const char *name, *const *vertex, *const *pixel; MTLPixelFormat format = MTLPixelFormatRGBA16Float; } pairs[] = {
        { "object", sObjectVertexText, sObjectFragmentText }, { "ground", sGroundVertexText, sGroundFragmentText }, { "object, depth", sObjectDepthText, 0 },
        { "ground, depth", sGroundDepthText, 0 }, { "shadow", sShadowVertexText, sShadowFragmentText }, { "moved", sMovedVertexText, sMovedFragmentText, MTLPixelFormatRG16Float },
        { "finish", sScreenVertexText, sFinishFragmentText }, { "output", sScreenVertexText, sOutputFragmentText }, { "occlusion", sScreenVertexText, sOcclusionFragmentText },
        { "smooth", sScreenVertexText, sSmoothFragmentText }, { "steady", sScreenVertexText, sSteadyFragmentText }, { "enlarge", sScreenVertexText, sEnlargeFragmentText },
        { "beams", sScreenVertexText, sBeamsFragmentText }, { "shine", sScreenVertexText, sShineFragmentText }, { "glow", sScreenVertexText, sGlowFragmentText },
        { "bloom", sScreenVertexText, sBloomFragmentText }, { "fastest", sScreenVertexText, sFastestFragmentText, MTLPixelFormatRG16Float }, { "motion", sScreenVertexText, sMotionFragmentText },
        { "focus", sScreenVertexText, sFocusFragmentText }, { "speed", sScreenVertexText, sSpeedFragmentText },
    };
    MTLFunctionConstantValues *const none = [MTLFunctionConstantValues new];        // each has a value of its own then
    NSError *error = nil;
    for (const auto &pair : pairs) {
        const CFAbsoluteTime start = CFAbsoluteTimeGetCurrent();
        const id<MTLLibrary> vertex = Compile(pair.name, pair.vertex), pixel = pair.pixel ? Compile(pair.name, pair.pixel) : nil;
        const CFAbsoluteTime between = CFAbsoluteTimeGetCurrent();
        MTLRenderPipelineDescriptor *const wanted = [MTLRenderPipelineDescriptor new];
        wanted.vertexFunction = [vertex newFunctionWithName:@"main0" constantValues:none error:&error];
        wanted.fragmentFunction = [pixel newFunctionWithName:@"main0" constantValues:none error:&error];
        if (pair.pixel)
            wanted.colorAttachments[0].pixelFormat = pair.format;
        wanted.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
        if (wanted.vertexFunction == nil || (pair.pixel && wanted.fragmentFunction == nil) || [sCard newRenderPipelineStateWithDescriptor:wanted error:&error] == nil) {
            printf("FAILED: pipeline %s: %s\n", pair.name, error.localizedDescription.UTF8String);
            sFailed++;
        }
        sPipelines++;
        if (printsTimes)
            printf("  %-14s %5.0f ms from text, %5.0f ms the pipeline\n", pair.name, (between - start) * 1000.0, (CFAbsoluteTimeGetCurrent() - between) * 1000.0);
    }
    const id<MTLFunction> measure = [Compile("exposure", sExposureComputeText) newFunctionWithName:@"main0" constantValues:none error:&error];
    CHECK(measure != nil && [sCard newComputePipelineStateWithFunction:measure error:&error] != nil);
    sPipelines++;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        sCard = MTLCreateSystemDefaultDevice();
        if (sCard == nil) {
            printf("metal: this computer has no graphics card for Metal\n");
            return 2;
        }
        const CFAbsoluteTime start = CFAbsoluteTimeGetCurrent();
        TestAll();
        TestPicture();
        TestModern(argc > 1 && strcmp(argv[1], "times") == 0);
        printf("%s: %d pipelines in %.1f s\n", sCard.name.UTF8String, sPipelines + 2, CFAbsoluteTimeGetCurrent() - start);
    }
    printf("metal: %s\n", sFailed ? "FAILED" : "ok");
    return sFailed != 0;
}
