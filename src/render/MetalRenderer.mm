// MetalRenderer.mm -- draws with Metal on macOS ("/renderer metal"), with the look of 2001 like OpenGL and Vulkan. Port only.
// See docs/renderers/METAL.md.
//
// The game draws into a picture of its own with the size it wants; showing it copies that to the window.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "KeyDelay.h"
#include "Log.h"
#include "MovieFile.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "PlatformWindow.h"
#include "PortOptions.h"
#include "QualityTest.h"
#include "RenderBackends.h"
#include "RenderGroup.h"
#include "ScreenPace.h"
#include "ModernScene.h"
#include "IcePattern.h"
#include "Terrain2.h"
#include "Texture.h"
#include "Times.h"
#include "VulkanLooks.h"        // the same looks and the same list of those that the game needs; nothing of Vulkan itself
#include "shaders/MetalShaders.h"
#include <algorithm>
#include <atomic>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#import <Metal/Metal.h>         // after the game's, as Apple has an enum with values called cFile and cObject
#import <QuartzCore/CAMetalLayer.h>
#include "MetalObjects.h"

// Where the shaders find things: 0 to 2 as in tools/shaders.py
enum { PUSHED_SLOT = 0, VALUES_SLOT = 1, LIGHTS_SLOT = 2, MISSING_SLOT = 29, VERTEX_SLOT = 30, NUM_TEXTURE_SLOTS = 4 };

// A rectangle with a texture: the picture in the window, and movies
static const char sPlacedText[] = R"(
#include <metal_stdlib>
using namespace metal;
struct sCorner { float4 position [[position]]; float2 place; };
vertex sCorner PlacedVertex(uint number [[vertex_id]])
{
    const float2 corner = float2(number & 1, number >> 1);
    return { float4(corner.x * 2.0 - 1.0, 1.0 - corner.y * 2.0, 0.0, 1.0), corner };
}
fragment float4 PlacedPixel(sCorner in [[stage_in]], texture2d<float> picture [[texture(0)]], sampler smooth [[sampler(0)]])
{
    return float4(picture.sample(smooth, in.place).rgb, 1.0);
}
)";

static const MTLPixelFormat PICTURE_FORMAT = MTLPixelFormatRGBA8Unorm, WINDOW_FORMAT = MTLPixelFormatBGRA8Unorm;

// ---- memory for what changes with each picture

struct sMetalPlace {
    id<MTLBuffer> buffer;       // nil = there was no memory left
    NSUInteger    offset;
};

// Memory of buffers that is used again when the graphics card is done with it.
struct cMetalStream {
    // `number` belongs to the commands that read it, `done` is the last one that is done.
    void *Take(id<MTLDevice> card, size_t size, uint64_t number, uint64_t done, sMetalPlace &place)
    {
        place = {};
        size = (size + 255) & ~(size_t)255;
        sBlock *found = 0;
        for (sBlock &block : m_blocks) {
            if (block.number <= done && block.number != number)
                block.used = 0;
            if (block.size - block.used >= size && (found == 0 || (block.number == number && found->number != number)))
                found = &block;
        }
        if (found == 0) {
            const size_t room = std::max(size, (size_t)2 << 20);
            const id<MTLBuffer> made = [card newBufferWithLength:room options:MTLResourceStorageModeShared | MTLResourceCPUCacheModeWriteCombined];
            if (made == nil)
                return 0;
            m_blocks.push_back({ made, room, 0, 0 });
            found = &m_blocks.back();
        }
        place.buffer = found->buffer;
        place.offset = found->used;
        found->used += size;
        found->number = number;
        return (char *)found->buffer.contents + place.offset;
    }
    // Loading needs far more than a picture does.
    void ForgetUnused(uint64_t done)
    {
        m_blocks.erase(std::remove_if(m_blocks.begin(), m_blocks.end(), [done](const sBlock &block) { return block.number + 200 < done; }), m_blocks.end());
    }
    void Clear() { m_blocks.clear(); }

private:
    struct sBlock {
        id<MTLBuffer> buffer;
        size_t        size, used;
        uint64_t      number;       // of the last commands that read it
    };
    std::vector<sBlock> m_blocks;
};

// The vertices or indices of a model on the graphics card.
struct sMetalCopy {
    unsigned      revision = 0;     // of what it holds
    id<MTLBuffer> lasting;          // it stays there, or:
    uint64_t      number = 0;       // it is only there for these commands, as it changes often
    sMetalPlace   place = {};
};

// ---- pipelines

// Making one can take longer than a picture may. So a thread makes all that the game is known to use from the start on.
struct cMetalPipelines {
    int  Start(id<MTLDevice> card, MTLPixelFormat depthFormat);         // 0 = failed
    void Stop();
    id<MTLRenderPipelineState> Get(const sVulkanLook &wanted);          // nil = failed

private:
    struct sPipeline {
        sVulkanLook look;
        id<MTLRenderPipelineState> pipeline;
    };
    enum { NUM_VERTEX = 6, NUM_PIXEL = 7 };
    static sVulkanLook Simplify(const sVulkanLook &look);
    static void MakeKnown(void *pipelines);     // the thread
    const sPipeline *Find(const sVulkanLook &look) const;
    id<MTLLibrary>  Compile(const char *text) const;
    id<MTLFunction> Specialise(id<MTLLibrary> library, int first, int second) const;
    id<MTLRenderPipelineState> Make(const sVulkanLook &look) const;

    id<MTLDevice>    m_card;
    MTLPixelFormat   m_depthFormat = MTLPixelFormatInvalid;
    id<MTLLibrary>   m_vertex[NUM_VERTEX], m_second, m_pixel[NUM_PIXEL];       // m_second: for models with a second texture
    std::vector<sPipeline> m_pipelines;
    sPipeline        m_last = {};
    cPlatformLock   *m_lock = 0;                // for m_pipelines
    cPlatformThread *m_thread = 0;
    std::atomic<int> m_stop { 0 };
};

id<MTLLibrary> cMetalPipelines::Compile(const char *text) const
{
    const char *const parts[2] = { text, 0 };
    return CompileMetal(m_card, parts);
}

int cMetalPipelines::Start(id<MTLDevice> card, MTLPixelFormat depthFormat)
{
    m_card = card;
    m_depthFormat = depthFormat;
    static const char *const vertexTexts[NUM_VERTEX] = { sFlatVertexText, sModelVertexText0, sTerrainVertexText, sVolumeVertexText, sModelBumpsVertexText,
                                                         sTerrainBumpsVertexText };     // as in eVulkanShader
    static const char *const pixelTexts[NUM_PIXEL] = { sFlatFragmentText, sModelFragmentText0, sTerrainFragmentText, sModelFragmentText1, sModelBumpsFragmentText,
                                                       sTerrainBumpsFragmentText, sModelFragmentText2 };
    for (int i = 0; i < NUM_VERTEX; i++)
        if ((m_vertex[i] = Compile(vertexTexts[i])) == nil)
            return 0;
    for (int i = 0; i < NUM_PIXEL; i++)
        if ((m_pixel[i] = Compile(pixelTexts[i])) == nil)
            return 0;
    if ((m_second = Compile(sModelVertexText1)) == nil)
        return 0;
    m_stop = 0;
    m_lock = PlatformCreateLock();
    m_thread = PlatformStartThread(MakeKnown, this, "Pipelines", PRIORITY_NORMAL);      // without it each is made when it is needed
    return 1;
}

void cMetalPipelines::Stop()
{
    m_stop = 1;
    PlatformJoinThread(m_thread);
    PlatformDestroyLock(m_lock);
    m_thread = 0;
    m_lock = 0;
    m_pipelines.clear();
    m_last = {};
    for (id<MTLLibrary> __strong &library : m_vertex)
        library = nil;
    for (id<MTLLibrary> __strong &library : m_pixel)
        library = nil;
    m_second = nil;
    m_card = nil;
}

// Without what makes no difference here, so that there are fewer. Depth, stencil and the sides are no part of it.
sVulkanLook cMetalPipelines::Simplify(const sVulkanLook &from)
{
    sVulkanLook look = from;
    look.shape = 0;
    look.state = {};
    look.state.colourWrite = from.state.colourWrite;
    if (from.state.colourWrite && from.state.blend) {
        look.state.blend = 1;
        look.state.blendSource = from.state.blendSource;
        look.state.blendThere = from.state.blendThere;
    }
    return look;
}

const cMetalPipelines::sPipeline *cMetalPipelines::Find(const sVulkanLook &look) const
{
    for (const sPipeline &made : m_pipelines)
        if (memcmp(&made.look, &look, sizeof(look)) == 0)
            return &made;
    return 0;
}

void cMetalPipelines::MakeKnown(void *pipelines)
{
    cMetalPipelines &self = *(cMetalPipelines *)pipelines;
    for (const sVulkanLook &known : sKnownLooks) {
        if (self.m_stop)
            return;
        const sVulkanLook look = Simplify(known);
        PlatformLock(self.m_lock);
        const bool isThere = self.Find(look) != 0;
        PlatformUnlock(self.m_lock);
        if (isThere)
            continue;
        @autoreleasepool {
            const sPipeline made = { look, self.Make(look) };
            PlatformLock(self.m_lock);
            if (made.pipeline != nil && self.Find(look) == 0)
                self.m_pipelines.push_back(made);
            PlatformUnlock(self.m_lock);
        }
    }
}

id<MTLRenderPipelineState> cMetalPipelines::Get(const sVulkanLook &wanted)
{
    const sVulkanLook look = Simplify(wanted);
    if (m_card == nil)                  // not started
        return nil;
    if (m_last.pipeline != nil && memcmp(&m_last.look, &look, sizeof(look)) == 0)
        return m_last.pipeline;
    PlatformLock(m_lock);
    const sPipeline *const found = Find(look);
    if (found)
        m_last = *found;
    PlatformUnlock(m_lock);
    if (found)
        return m_last.pipeline;
    m_last = { look, Make(look) };
    if (m_last.pipeline != nil) {
        PlatformLock(m_lock);
        m_pipelines.push_back(m_last);          // twice, if the thread has just made it: no harm
        PlatformUnlock(m_lock);
    }
    return m_last.pipeline;
}

id<MTLFunction> cMetalPipelines::Specialise(id<MTLLibrary> library, int first, int second) const
{
    const bool isOn = first != 0;
    MTLFunctionConstantValues *const values = [MTLFunctionConstantValues new];
    [values setConstantValue:&isOn type:MTLDataTypeBool atIndex:0];
    [values setConstantValue:&second type:MTLDataTypeInt atIndex:1];
    NSError *error = nil;
    const id<MTLFunction> function = [library newFunctionWithName:@"main0" constantValues:values error:&error];
    if (function == nil)
        LogError("Metal: a shader does not work: %s", error.localizedDescription.UTF8String);
    return function;
}

// Also called by the thread: only reads what Start has made.
id<MTLRenderPipelineState> cMetalPipelines::Make(const sVulkanLook &look) const
{
    const unsigned long long start = PlatformTicks();
    const bool flat = look.shader == VULKAN_FLAT, volume = look.shader == VULKAN_VOLUME, model = look.shader == VULKAN_MODEL;
    MTLRenderPipelineDescriptor *const wanted = [MTLRenderPipelineDescriptor new];
    wanted.vertexFunction = Specialise(model && look.second ? m_second : m_vertex[look.shader], look.lit, look.secondFrom);
    if (!volume)            // nothing of a volume is seen
        wanted.fragmentFunction = Specialise(m_pixel[!model || look.second == 0 ? look.shader : look.second == 1 ? 3 : 6], look.holes, look.combine);
    if (wanted.vertexFunction == nil || (!volume && wanted.fragmentFunction == nil))
        return nil;

    MTLVertexDescriptor *const vertices = [MTLVertexDescriptor vertexDescriptor];
    const auto Part = [vertices](NSUInteger place, MTLVertexFormat format, int offset, size_t missing) {
        vertices.attributes[place].format = format;
        vertices.attributes[place].offset = offset < 0 ? missing : (NSUInteger)offset;
        vertices.attributes[place].bufferIndex = offset < 0 ? (NSUInteger)MISSING_SLOT : (NSUInteger)VERTEX_SLOT;
    };
    bool isMissing = false;
    if (flat) {
        Part(0, MTLVertexFormatFloat4, offsetof(sFlatVertex, x), 0);
        Part(1, MTLVertexFormatUChar4Normalized, offsetof(sFlatVertex, colour), 0);
        Part(2, MTLVertexFormatFloat2, offsetof(sFlatVertex, uv), 0);
    } else {
        Part(0, MTLVertexFormatFloat3, look.position, 0);
        if (!volume) {
            Part(1, MTLVertexFormatFloat3, look.normal, offsetof(sVulkanMissing, normal));
            Part(2, MTLVertexFormatUChar4Normalized, look.colour, offsetof(sVulkanMissing, colour));
            Part(3, MTLVertexFormatFloat2, look.place, offsetof(sVulkanMissing, normal));
            isMissing = look.normal < 0 || look.colour < 0 || look.place < 0;
        }
    }
    vertices.layouts[VERTEX_SLOT].stride = flat ? sizeof(sFlatVertex) : (NSUInteger)look.size;
    if (isMissing) {
        vertices.layouts[MISSING_SLOT].stride = sizeof(sVulkanMissing);
        vertices.layouts[MISSING_SLOT].stepFunction = MTLVertexStepFunctionConstant;
        vertices.layouts[MISSING_SLOT].stepRate = 0;
    }
    wanted.vertexDescriptor = vertices;

    MTLRenderPipelineColorAttachmentDescriptor *const colour = wanted.colorAttachments[0];
    colour.pixelFormat = PICTURE_FORMAT;
    colour.writeMask = look.state.colourWrite ? MTLColorWriteMaskAll : MTLColorWriteMaskNone;
    colour.blendingEnabled = look.state.blend != 0;
    colour.sourceRGBBlendFactor = colour.sourceAlphaBlendFactor = GetMetalBlend(look.state.blendSource);
    colour.destinationRGBBlendFactor = colour.destinationAlphaBlendFactor = GetMetalBlend(look.state.blendThere);
    wanted.depthAttachmentPixelFormat = wanted.stencilAttachmentPixelFormat = m_depthFormat;
    NSError *error = nil;
    const id<MTLRenderPipelineState> pipeline = [m_card newRenderPipelineStateWithDescriptor:wanted error:&error];
    Times_Made("a pipeline", start);
    if (pipeline == nil)
        LogError("Metal: the graphics card does not take a pipeline: %s", error.localizedDescription.UTF8String);
    return pipeline;
}

// ---- the renderer

struct cMetalRenderer : cModernScene {
    // `isModern`: with the light and the materials of the modern renderer, so far those of its low level
    explicit cMetalRenderer(int isModern) : cModernScene(0), m_isModern(isModern) {}
    void Shutdown() override;
    int  SetLoadingState(int state) override;
    int  DisplayBackSurface() override;
    int  BeginMovie(int width, int height) override;
    void ShowMoviePicture(const sMoviePicture &picture) override;
    void EndMovie() override;
    int  ReadTexture(int texture, int side, int level, unsigned char *pixels) override;

protected:
    int  OpenOutput() override;
    int  ResizeOutput() override;
    int  CanUseOption(int option) const override { return option == OPTION_VSYNC || (m_isModern && (option == OPTION_QUALITY || option == OPTION_SURFACE_DEPTH)); }
    void WaitForTurn() override;
    void UseOptions(unsigned changed) override
    {
        m_makesAnew = (changed >> OPTION_QUALITY) & 1;
        g_screenSize->vSync = PortOption_Get(OPTION_VSYNC);
        SetVSync();
    }
    void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const override { GetWindowScreen(width, height, roomWidth, roomHeight); }
    void ClearPicture(unsigned int what, const float (&colour)[4]) override;
    unsigned char *ReadPicture(unsigned char *pixels, int &pitch) override;
    int  MostTextureSize(int) const override { return 16384; }         // all families for macOS
    void MakeTexture(cCardTexture &texture) override;
    void DeleteTexture(cCardTexture &texture) override { m_images[texture.m_number] = nil; }        // commands that use it keep it
    void SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels) override;
    void CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level) override;
    void UseTexture(unsigned int unit, const cCardTexture *shown, int right, int down) override;
    sMatrix4 ToCard(const sMatrix4 &toClipSpace) const override
    {
        sMatrix4 matrix = ShiftPixels(toClipSpace);             // Metal has the clip space of Direct3D
        if (m_isModern)                 // what it has in common with Vulkan has the top at -1, and the shaders turn it again
            for (float (&row)[4] : matrix.m)
                row[1] = -row[1];
        return matrix;
    }
    int  NeedsWholeScene() const override { return m_isModern; }
    int  DrawWholeScene(const cScene &scene) override;
    int  CanDrawScene() const override { return 1; }
    void DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace) override;
    void DrawModel(const sModelPoints &points, const sModelDraw &draw) override;
    void DrawVolume(const void *vertices, int numVertices, const sMatrix4 &toClipSpace) override;
    void SendTerrainPoints(const sTerrainPoint *points, int count) override;
    void DrawTerrainStrips(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips) override;

private:
    enum { NUM_UNITS = 5, WHITE = MAX_TEXTURES, WHITE_CUBE, MOVIE, ICE, NUM_IMAGES };
    // What is the same for many draw calls, as the commands have it so far
    struct sSent {
        __unsafe_unretained id<MTLRenderPipelineState> pipeline;        // these three are only compared
        __unsafe_unretained id<MTLTexture> textures[NUM_TEXTURE_SLOTS];
        int           samplers[NUM_TEXTURE_SLOTS];
        sDrawState    state;
        cRect         area;
        sModelBlock   block;
        unsigned      lightsNumber;
        bool          hasState, hasBlock, hasLights, hasMissing;

        sSent() : pipeline(nil), textures(), samplers(), state(), area(0, 0, 0, 0), block(), lightsNumber(0), hasState(false), hasBlock(false), hasLights(false),
                  hasMissing(false) {}
    };

    // Of the modern one
    cSceneObjects &Objects() override { return m_objects; }
    float GetPreparedPart() const override { return m_objects.GetPreparedPart(); }
    void MakeIcePattern() override;
    int  HasLampShadows() const override { return 0; }
    void TestLevel();
    int  MovesPixels() const override { return HasSteady(); }
    // "/quality": low, or middle for all above it, as this has no more yet. Both effects also alone, as in cModernRenderer
    int IsMiddle() const { return (PortOption_Get(OPTION_QUALITY) ? PortOption_Get(OPTION_QUALITY) : m_testedQuality) >= QUALITY_MIDDLE; }
    int HasOcclusion() const { return !CmdLine_HasArg("/noocclusion") && (IsMiddle() || CmdLine_HasArg("/occlusion")); }
    int HasSteady() const { return !CmdLine_HasArg("/noantialias") && (IsMiddle() || CmdLine_HasArg("/antialias")); }
    int  NeedsTerrainTextures() const override { return 0; }
    void BeginObjects();                // before anything is done for the picture
    void DrawModern();                  // the whole picture, once
    int  ResizeModern();
    int  StartModern();
    void MakeModernAnew();

    int  MakeWhite();
    id<MTLCommandBuffer> Commands();
    id<MTLBlitCommandEncoder> Sending();            // for textures, before everything of these commands
    void BeginPass();
    void EndPass();
    void Commit(bool wait);
    void SendEarly();                               // before a draw call takes anything
    void *Take(size_t size, sMetalPlace &place) { return m_stream.Take(m_card, size, m_number, m_done, place); }
    int  ReadImage(id<MTLTexture> image, int side, int level, int width, int height, unsigned char *pixels);
    bool PrepareDrawing(sVulkanLook &look);         // with m_state. false = nothing can be drawn
    void SetTexture(NSUInteger slot, unsigned int unit);
    void SetValues(const sMatrix4 &transform);
    void SetBlock(const sModelDraw &draw, const float *heights);
    sMetalPlace GetCopy(sMetalCopy &copy, unsigned revision, const void *data, size_t size, bool lasting);
    void SendEverything();
    void ForgetUnusedCopies(int all);
    void SetVSync();
    void ShowInWindow();
    bool WaitForScreen(uint64_t left);              // until it took all pictures but so many. false = it does not tell
    void DrawPlaced(id<MTLRenderCommandEncoder> drawing, id<MTLRenderPipelineState> pipeline, id<MTLTexture> picture) const;

    const int           m_isModern;
    int                 m_makesAnew = 0;            // another quality was chosen in the menu
    int                 m_testedQuality = 0;        // 0 = there was no test, which means low
    unsigned            m_loadedTerrain = cTerrain2::s_revision;        // another one: a world was loaded, and not the menus
    cMetalObjects       m_objects;
    cIcePattern         m_icePattern;
    int                 m_sky = -1;                 // the texture with all of it in this picture, -1 = it is not needed
    int                 m_isDrawn = 0, m_newWorld = 1;          // the picture is there; the eye need not get used to it slowly
    unsigned int        m_measured = 0;             // when its light was last measured
    uint64_t            m_picture = 1, m_begunPicture = 0, m_donePicture = 0;
    struct sSentPicture { uint64_t picture, number; };          // with the last commands that it needs
    std::vector<sSentPicture> m_sentPictures;

    id<MTLDevice>       m_card;
    id<MTLCommandQueue> m_queue;
    CAMetalLayer       *m_layer;                    // nil = a window nobody can see, for tests
    id<MTLTexture>      m_colour, m_depth;          // the game's picture
    MTLPixelFormat      m_depthFormat = MTLPixelFormatInvalid;
    id<MTLRenderPipelineState> m_toWindow, m_intoPicture;
    id<MTLSamplerState> m_edgeSampler;              // linear, without smaller pictures
    id<MTLSamplerState> m_samplers[9];              // for each way the texture goes on: down * 3 + right
    cMetalPipelines     m_pipelines;
    cMetalDepthStates   m_depthStates;

    id<MTLCommandBuffer> m_commands, m_sendCommands;
    id<MTLCommandBuffer> m_lastCommands, m_commandsBefore;      // those that were sent: the last, and of the picture before
    id<MTLRenderCommandEncoder> m_drawing;          // nil = not drawing into the picture
    id<MTLBlitCommandEncoder> m_sending;
    unsigned int        m_clear = 0;                // what the next pass begins with, as in ClearPicture
    float               m_clearColour[4] = {};
    uint64_t            m_number = 1;               // of the commands that are being written
    std::atomic<uint64_t> m_done { 0 };             // the last ones the graphics card is done with
    int                 m_numDrawn = 0;             // draw calls in these commands
    size_t              m_sentBytes = 0;            // of textures, in these commands
    cMetalStream        m_stream;
    sSent               m_sent;

    id<MTLTexture>      m_images[NUM_IMAGES];
    __unsafe_unretained id<MTLTexture> m_shown[NUM_UNITS] = {};     // for what is drawn next. They belong to m_images
    int                 m_shownSamplers[NUM_UNITS] = {};
    sMetalCopy          m_vertexCopies[MAX_BUFFERS], m_indexCopies[MAX_BUFFERS];
    id<MTLBuffer>       m_terrainPoints, m_volumeIndices;
    std::vector<unsigned short> m_fan;
    std::vector<unsigned char>  m_moviePixels;
    int                 m_movieWidth = 0, m_movieHeight = 0;

    cScreenPace         m_pace;                     // when to read the keys
    cKeyDelay           m_keyDelay;
    unsigned long long  m_keysRead = 0, m_keysReadBefore = 0;       // when; 0 = not for this picture. Before: for the one that was sent
    unsigned long long  m_shownBefore = 0;          // when the screen took the last one it told about, 0 = not known
    uint64_t            m_numberBefore = 0;         // its number
    std::atomic<unsigned long long> m_finished { 0 };       // when the graphics card was done with the last one
    std::atomic<unsigned long long> m_onScreen { 0 };       // when the screen took it, 0 = it did not
    std::atomic<int>    m_isCovered { 0 };          // the system did not show the last one it told about
    float               m_period = 0.0f;            // milliseconds between two pictures of the screen, 0 = not known or not waited for
    cPlatformSignal    *m_screenTook = 0;
    uint64_t            m_numAsked = 0;             // the number of the last picture that the system is to tell about
    std::atomic<uint64_t> m_numTold { 0 };          // and of the last one it told about
    bool                m_isSilent = false;         // it did not for long, so nobody waits for it until it does again
    bool                m_isWaiting = false;        // it is to tell about the last picture
};

int cMetalRenderer::ResizeOutput()
{
    const int width = g_screenSize->w, height = g_screenSize->h;
    FitWindowToPicture();
    if (width < 1 || height < 1 || width > 16384 || height > 16384)
        return 0;
    EndPass();
    MTLTextureDescriptor *const wanted = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:PICTURE_FORMAT width:(NSUInteger)width height:(NSUInteger)height
                                                                                        mipmapped:NO];
    wanted.storageMode = MTLStorageModePrivate;
    wanted.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    const id<MTLTexture> colour = [m_card newTextureWithDescriptor:wanted];
    wanted.pixelFormat = m_depthFormat;
    wanted.usage = m_isModern ? MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead : MTLTextureUsageRenderTarget;
    const id<MTLTexture> depth = [m_card newTextureWithDescriptor:wanted];
    if (colour == nil || depth == nil)
        return 0;
    m_colour = colour;
    m_depth = depth;
    m_clear = 7;
    return m_isModern ? ResizeModern() : 1;
}

int cMetalRenderer::OpenOutput()
{
    @autoreleasepool {
        if (!OpenPictureWindow(DRAWING_METAL))
            return 0;
        m_card = MTLCreateSystemDefaultDevice();
        m_queue = [m_card newCommandQueue];
        void *layer = 0;
        if (m_queue == nil || !PlatformMetalLayer(layer)) {
            SetStartError("This computer has no graphics card for Metal.");
            return 0;
        }
        Log("Metal: %s%s", m_card.name.UTF8String, layer ? "" : ", without a window");
        m_layer = (__bridge CAMetalLayer *)layer;
        m_layer.device = m_card;
        m_layer.pixelFormat = WINDOW_FORMAT;
        m_layer.opaque = YES;
        m_layer.framebufferOnly = YES;
        m_screenTook = PlatformCreateSignal();
        SetVSync();
        m_keyDelay.Start(VK_NULL_HANDLE, VK_NULL_HANDLE);

        m_depthFormat = !m_isModern && m_card.depth24Stencil8PixelFormatSupported ? MTLPixelFormatDepth24Unorm_Stencil8 : MTLPixelFormatDepth32Float_Stencil8;
        if (!ResizeOutput()) {
            SetStartError("Metal cannot draw a picture with %d x %d pixels.", g_screenSize->w, g_screenSize->h);
            return 0;
        }
        NSError *error = nil;
        const id<MTLLibrary> placed = [m_card newLibraryWithSource:@(sPlacedText) options:nil error:&error];
        MTLRenderPipelineDescriptor *const wanted = [MTLRenderPipelineDescriptor new];
        wanted.vertexFunction = [placed newFunctionWithName:@"PlacedVertex"];
        wanted.fragmentFunction = [placed newFunctionWithName:@"PlacedPixel"];
        if (placed != nil) {
            wanted.colorAttachments[0].pixelFormat = WINDOW_FORMAT;
            m_toWindow = [m_card newRenderPipelineStateWithDescriptor:wanted error:&error];
            wanted.colorAttachments[0].pixelFormat = PICTURE_FORMAT;
            wanted.depthAttachmentPixelFormat = wanted.stencilAttachmentPixelFormat = m_depthFormat;
            m_intoPicture = [m_card newRenderPipelineStateWithDescriptor:wanted error:&error];
        }
        if (m_toWindow == nil || m_intoPicture == nil || (!m_isModern && !m_pipelines.Start(m_card, m_depthFormat))) {       // the modern one draws nothing with them
            SetStartError("The graphics driver does not accept the shaders of the game.");
            return 0;
        }

        static const MTLSamplerAddressMode edges[3] = { MTLSamplerAddressModeClampToEdge, MTLSamplerAddressModeRepeat, MTLSamplerAddressModeMirrorRepeat };
        MTLSamplerDescriptor *const sampler = [MTLSamplerDescriptor new];
        sampler.minFilter = sampler.magFilter = MTLSamplerMinMagFilterLinear;
        m_edgeSampler = [m_card newSamplerStateWithDescriptor:sampler];
        sampler.mipFilter = MTLSamplerMipFilterLinear;
        for (int i = 0; i < 9; i++) {
            sampler.sAddressMode = edges[i % 3];
            sampler.tAddressMode = edges[i / 3];
            m_samplers[i] = [m_card newSamplerStateWithDescriptor:sampler];
        }

        static const unsigned short corners[6] = { 0, 1, 2, 1, 3, 2 };
        std::vector<unsigned short> indices(MAX_SHADOW_VERTICES / 4 * 6);
        for (size_t i = 0; i < indices.size(); i++)
            indices[i] = (unsigned short)(i / 6 * 4 + corners[i % 6]);
        m_volumeIndices = [m_card newBufferWithBytes:indices.data() length:indices.size() * sizeof(unsigned short) options:MTLResourceStorageModeShared];
        if (!MakeWhite() || m_volumeIndices == nil) {
            SetStartError("The graphics card has no memory left.");
            return 0;
        }
        if (m_isModern) {
            m_icePattern.Start();
            if (!StartModern()) {
                SetStartError("The graphics driver does not accept the shaders of the modern renderer.");
                return 0;
            }
        }
        ResetStates();
        EraseBackSurface(7);
    }
    return 1;
}

int cMetalRenderer::StartModern()
{
    TestLevel();
    const cMetalObjects::sOptions options = { IsMiddle() ? cMetalObjects::MIDDLE : cMetalObjects::LOW, HasOcclusion(), HasSteady() };
    return m_objects.Start(m_card, m_images, WHITE, WHITE_CUBE, m_samplers, m_depthStates, PICTURE_FORMAT, m_depthFormat, options) && ResizeModern();
}

// Between two pictures, as which images and shaders there are depends on the quality. The textures stay.
void cMetalRenderer::MakeModernAnew()
{
    Log("The modern renderer is made anew with other options");
    [m_lastCommands waitUntilCompleted];
    m_objects.Stop();
    SendTerrainAgain();
    m_sentTerrain = 0;
    if (!StartModern())
        Fatal("The graphics card has no memory left for this quality.");
}

// See QualityTest.h
void cMetalRenderer::TestLevel()
{
    static const float SPEED_TO_LOW = 2.2f;     // on an Intel Iris Pro, twice as much as with Vulkan: there the vertices and the draw calls count for more
    m_testedQuality = 0;
    if (PortOption_Get(OPTION_QUALITY) && !CmdLine_HasArg("/speedtest"))
        return;
    unsigned name = 1;
    for (const char *letter = m_card.name.UTF8String; *letter; letter++)
        name = name * 16777619u + (unsigned char)*letter;
    const int width = g_screenSize->w, height = g_screenSize->h;
    m_testedQuality = TestQuality({ name, 0, (unsigned)width, (unsigned)height }, QUALITY_MIDDLE, SPEED_TO_LOW,
                                  [&] { return cMetalObjects::MeasureSpeed(m_card, m_queue, m_edgeSampler, width, height); });
}

int cMetalRenderer::MakeWhite()
{
    static const unsigned char white[4] = { 255, 255, 255, 255 };
    for (const int number : { WHITE, WHITE_CUBE }) {
        cCardTexture texture;
        texture.m_number = number;
        texture.m_width = texture.m_height = 1;
        texture.m_mipLevels = 1;
        texture.m_sides = number == WHITE_CUBE ? 6 : 1;
        MakeTexture(texture);
        if (m_images[number] == nil)
            return 0;
        for (int side = 0; side < texture.m_sides; side++)
            SendTexture(texture, side, 0, white);
    }
    for (unsigned int unit = 0; unit < NUM_UNITS; unit++)
        UseTexture(unit, 0, 0, 0);
    return 1;
}

void cMetalRenderer::Shutdown()
{
    @autoreleasepool {
        if (m_queue != nil)
            Commit(true);
        m_keyDelay.Stop();
        m_objects.Stop();
        m_icePattern.Stop();
        m_sentPictures.clear();
        m_sentTerrain = 0;
        m_worldViews.ice = -1;
        m_pipelines.Stop();
        EndMovie();
        DeleteAllTextures();
        ForgetUnusedCopies(1);
        m_stream.Clear();
        m_depthStates.Clear();
        for (id<MTLTexture> __strong &image : m_images)
            image = nil;
        for (id<MTLTexture> __unsafe_unretained &shown : m_shown)
            shown = nil;
        for (id<MTLSamplerState> __strong &sampler : m_samplers)
            sampler = nil;
        m_edgeSampler = nil;
        m_terrainPoints = m_volumeIndices = nil;
        m_toWindow = m_intoPicture = nil;
        m_colour = m_depth = nil;
        m_commands = m_sendCommands = m_lastCommands = m_commandsBefore = nil;
        m_drawing = nil;
        m_sending = nil;
        m_layer = nil;
        m_queue = nil;
        m_card = nil;
        // m_screenTook stays: the system may still call the handler of the last picture.
    }
    cShaderRenderer::Shutdown();
}

// ---- commands

id<MTLCommandBuffer> cMetalRenderer::Commands()
{
    if (m_commands == nil) {
        @autoreleasepool {
            m_commands = [m_queue commandBuffer];
        }
    }
    return m_commands;
}

id<MTLBlitCommandEncoder> cMetalRenderer::Sending()
{
    if (m_sending == nil) {
        @autoreleasepool {
            m_sendCommands = [m_queue commandBuffer];
            m_sending = [m_sendCommands blitCommandEncoder];
        }
    }
    return m_sending;
}

void cMetalRenderer::BeginPass()
{
    if (m_drawing != nil)
        return;
    @autoreleasepool {
        MTLRenderPassDescriptor *const pass = [MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture = m_colour;
        pass.colorAttachments[0].loadAction = m_clear & 1 ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.colorAttachments[0].storeAction = MTLStoreActionStore;
        pass.colorAttachments[0].clearColor = MTLClearColorMake((double)m_clearColour[0], (double)m_clearColour[1], (double)m_clearColour[2], (double)m_clearColour[3]);
        pass.depthAttachment.texture = m_depth;
        pass.depthAttachment.loadAction = m_clear & 2 ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.depthAttachment.storeAction = MTLStoreActionStore;
        pass.depthAttachment.clearDepth = 1.0;
        pass.stencilAttachment.texture = m_depth;
        pass.stencilAttachment.loadAction = m_clear & 4 ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.stencilAttachment.storeAction = MTLStoreActionStore;
        pass.stencilAttachment.clearStencil = 0;
        m_drawing = [Commands() renderCommandEncoderWithDescriptor:pass];
        [m_drawing setFrontFacingWinding:MTLWindingClockwise];
    }
    m_clear = 0;
    m_sent = sSent();
}

void cMetalRenderer::EndPass()
{
    if (m_clear)            // what was cleared is there even if nothing is drawn
        BeginPass();
    [m_drawing endEncoding];
    m_drawing = nil;
}

void cMetalRenderer::ClearPicture(unsigned int what, const float (&colour)[4])
{
    if (what & 1)
        memcpy(m_clearColour, colour, sizeof(m_clearColour));
    if (m_isModern)                 // it clears by itself
        return;
    if (m_drawing != nil)
        EndPass();
    m_clear |= what & 7;
}

// Sends all that was written down so far.
void cMetalRenderer::Commit(bool wait)
{
    @autoreleasepool {
        EndPass();
        [m_sending endEncoding];
        [m_sendCommands commit];
        m_sending = nil;
        m_sendCommands = nil;
        m_sentBytes = 0;
        m_numDrawn = 0;
        const id<MTLCommandBuffer> commands = Commands();
        const uint64_t number = m_number++;
        std::atomic<uint64_t> *const done = &m_done;            // they live as long as the program
        std::atomic<unsigned long long> *const finished = &m_finished;
        [commands addCompletedHandler:^(id<MTLCommandBuffer> ended) {
            if (ended.status == MTLCommandBufferStatusError)
                LogError("Metal: error while drawing: %s", ended.error.localizedDescription.UTF8String);
            *finished = PlatformTicks();
            *done = number;
        }];
        [commands commit];
        m_lastCommands = commands;
        m_commands = nil;
        if (wait)
            [commands waitUntilCompleted];
    }
}

// The graphics card begins with a picture while the rest of it is still being written down.
void cMetalRenderer::SendEarly()
{
    const int MOST = 200;       // measured on an Intel Iris Pro. Each time costs it about 0.3 ms, as it has to get the picture and the depth again
    if (++m_numDrawn > MOST)
        Commit(false);
}

int cMetalRenderer::ReadImage(id<MTLTexture> image, int side, int level, int width, int height, unsigned char *pixels)
{
    @autoreleasepool {
        const size_t row = (size_t)width * 4, size = row * (size_t)height;
        const id<MTLBuffer> buffer = [m_card newBufferWithLength:size options:MTLResourceStorageModeShared];
        if (buffer == nil)
            return 0;
        EndPass();
        const id<MTLBlitCommandEncoder> reading = [Commands() blitCommandEncoder];
        [reading copyFromTexture:image sourceSlice:(NSUInteger)side sourceLevel:(NSUInteger)level sourceOrigin:MTLOriginMake(0, 0, 0)
                      sourceSize:MTLSizeMake((NSUInteger)width, (NSUInteger)height, 1) toBuffer:buffer destinationOffset:0 destinationBytesPerRow:row
          destinationBytesPerImage:size];
        [reading endEncoding];
        Commit(true);
        if (m_lastCommands.status != MTLCommandBufferStatusCompleted)
            return 0;
        memcpy(pixels, buffer.contents, size);
    }
    return 1;
}

unsigned char *cMetalRenderer::ReadPicture(unsigned char *pixels, int &pitch)
{
    DrawModern();
    pitch = g_screenSize->w * 4;
    return ReadImage(m_colour, 0, 0, g_screenSize->w, g_screenSize->h, pixels) ? pixels : 0;
}

// ---- the window, and the keys as late as the screen allows, see ScreenPace.h

static float Milliseconds(unsigned long long from, unsigned long long to)
{
    return to > from ? (float)((double)(to - from) * 1000.0 / (double)PlatformTicksPerSecond()) : 0.0f;
}

// For tests, "/ahead": 9 = pictures may wait for the screen; 0 = no pause before the keys. -1: as it is best
static int TestedPace()
{
    static const int wanted = CmdLine_HasArg("/ahead") ? CmdLine_GetArgInt("/ahead") : -1;
    return wanted;
}

void cMetalRenderer::SetVSync()
{
    const int waits = WaitsForScreen();
    m_layer.displaySyncEnabled = waits ? YES : NO;
    const float rate = PlatformScreenRate();
    m_period = waits && rate > 0.0f ? 1000.0f / rate : 0.0f;
    m_pace.Start(m_period);
    m_keysRead = m_shownBefore = 0;
    m_isWaiting = m_isSilent = false;
}

void cMetalRenderer::DrawPlaced(id<MTLRenderCommandEncoder> drawing, id<MTLRenderPipelineState> pipeline, id<MTLTexture> picture) const
{
    [drawing setRenderPipelineState:pipeline];
    [drawing setFragmentTexture:picture atIndex:0];
    [drawing setFragmentSamplerState:m_edgeSampler atIndex:0];
    [drawing drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
}

// The picture is drawn before one of the window is asked for, as there are only three of those.
void cMetalRenderer::ShowInWindow()
{
    m_isWaiting = false;
    cRect area;
    if (m_layer == nil || !PlacePicture(area))
        return;
    int width, height;
    PlatformWindowSize(width, height);
    const CGSize size = CGSizeMake((CGFloat)width, (CGFloat)height);
    if (!CGSizeEqualToSize(m_layer.drawableSize, size))
        m_layer.drawableSize = size;
    const id<CAMetalDrawable> window = [m_layer nextDrawable];
    if (window == nil)
        return;
    MTLRenderPassDescriptor *const pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = window.texture;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;          // what is beside it stays black
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    pass.colorAttachments[0].clearColor = MTLClearColorMake(0.0, 0.0, 0.0, 1.0);
    const id<MTLRenderCommandEncoder> drawing = [Commands() renderCommandEncoderWithDescriptor:pass];
    [drawing setViewport:{ (double)area.x, (double)area.y, (double)area.w, (double)area.h, 0.0, 1.0 }];
    DrawPlaced(drawing, m_toWindow, m_colour);
    [drawing endEncoding];
    if (WaitsForScreen() && m_keysRead) {
        const uint64_t number = ++m_numAsked;
        std::atomic<uint64_t> *const told = &m_numTold;
        std::atomic<unsigned long long> *const onScreen = &m_onScreen;
        std::atomic<int> *const isCovered = &m_isCovered;
        cPlatformSignal *const took = m_screenTook;
        cKeyDelay *const delay = &m_keyDelay;
        const unsigned long long keys = m_keysRead;
        [window addPresentedHandler:^(id<MTLDrawable> shown) {
            *isCovered = shown.presentedTime <= 0.0;
            if (shown.presentedTime > 0.0)
                *onScreen = PlatformTicks() - (unsigned long long)(std::max(CACurrentMediaTime() - shown.presentedTime, 0.0) * (double)PlatformTicksPerSecond());
            if (shown.presentedTime > 0.0)
                delay->Seen(keys, *onScreen);
            *told = number;
            PlatformSignal(took);
        }];
        m_isWaiting = true;
    }
    [Commands() presentDrawable:window];
}

bool cMetalRenderer::WaitForScreen(uint64_t left)
{
    if (m_isSilent && m_numTold + 2 < m_numAsked)
        return false;
    m_isSilent = false;
    while (m_numTold + left < m_numAsked)
        if (!PlatformWaitFor(m_screenTook, 50)) {
            m_isSilent = true;
            return false;
        }
    return true;
}

void cMetalRenderer::WaitForTurn()
{
    @autoreleasepool {
        if (TestedPace() < 9) {
            const int waiting = m_pace.MostWaiting();
            const bool isQueuing = m_pace.IsQueuing();
            // The graphics card may still draw the last one if it cannot be done in time anyway, but no other.
            [isQueuing ? m_commandsBefore : m_lastCommands waitUntilCompleted];
            const bool isTold = m_isWaiting && WaitForScreen((uint64_t)waiting) && !m_isCovered;
            const unsigned long long now = m_onScreen;
            const uint64_t number = m_numTold;
            if (isQueuing) {
                m_pace.Count(0.0f, 0.0f);
                m_shownBefore = 0;
            } else if (isTold) {
                const bool isHeld = waiting == 0 && m_pace.CountHeld(Milliseconds(m_finished, now));
                if (!isHeld && m_shownBefore && number > m_numberBefore)
                    m_pace.Count(Milliseconds(m_shownBefore, now) / (float)(number - m_numberBefore), Milliseconds(m_keysReadBefore, m_finished));
                m_shownBefore = now;
                m_numberBefore = number;
                const float pause = TestedPace() == 0 ? 0.0f : m_pace.GetPause();
                if (pause > 0.0f && m_pace.MostWaiting() == waiting)
                    PlatformSleepUntil(now + (unsigned long long)((double)pause * (double)PlatformTicksPerSecond() / 1000.0));
            } else {
                m_shownBefore = 0;
            }
            // Nobody waits for the screen if the window is covered or the screen asleep. That is no reason to draw without a pause.
            if (m_isWaiting && (m_isCovered || m_isSilent) && m_period > 0.0f)
                PlatformSleepUntil(m_keysReadBefore + (unsigned long long)((double)m_period * (double)PlatformTicksPerSecond() / 1000.0));
            m_isWaiting = false;
            m_commandsBefore = m_lastCommands;
        }
    }
    m_keysRead = PlatformTicks();
    m_keyDelay.ReadKeys();
}

int cMetalRenderer::DisplayBackSurface()
{
    @autoreleasepool {
        CompleteScene();
        FinishScene();
        char name[32];
        if (StateHash_PictureDue(name)) {
            WriteScene(name);
            SavePicture(name);
        }
        SaveWantedPhoto();
        DrawModern();
        EndPass();
        ShowInWindow();
        Commit(false);
        m_sentPictures.push_back({ m_picture++, m_number - 1 });
        m_isDrawn = 0;
        m_keysReadBefore = m_keysRead;
        m_keysRead = 0;             // a movie or a picture while loading comes without WaitForTurn
        m_keyDelay.Shown(0);
        m_stream.ForgetUnused(m_done);
        if (gTimesActive) {         // otherwise its time would be lost in whichever call has to wait for it
            cTimed timed("Waiting for the graphics chip");
            [m_lastCommands waitUntilCompleted];
            if (m_isModern)
                m_objects.TellMemory();
        }
        if (m_makesAnew)
            MakeModernAnew();
        m_makesAnew = 0;
    }
    return 1;
}

// ---- movies

int cMetalRenderer::BeginMovie(int width, int height)
{
    EndMovie();
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384)
        return 0;
    @autoreleasepool {
        m_images[MOVIE] = [m_card newTextureWithDescriptor:[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                                             width:(NSUInteger)width height:(NSUInteger)height mipmapped:NO]];
    }
    if (m_images[MOVIE] == nil)
        return 0;
    m_moviePixels.resize((size_t)width * (size_t)height * 4);
    m_movieWidth = width;
    m_movieHeight = height;
    return 1;
}

void cMetalRenderer::EndMovie()
{
    m_images[MOVIE] = nil;
    std::vector<unsigned char>().swap(m_moviePixels);
    ResetStates();
}

void cMetalRenderer::ShowMoviePicture(const sMoviePicture &picture)
{
    if (m_moviePixels.empty() || picture.width != m_movieWidth || picture.height != m_movieHeight)
        return;
    cMovieFile::ToPixels(picture, m_moviePixels.data(), m_movieWidth * 4);
    cCardTexture movie;
    movie.m_number = MOVIE;
    movie.m_width = (short)m_movieWidth;
    movie.m_height = (short)m_movieHeight;
    SendTexture(movie, 0, 0, m_moviePixels.data());
    FinishScene();
    BeginPass();
    DrawPlaced(m_drawing, m_intoPicture, m_images[MOVIE]);
    EndPass();                  // the next one sets everything anew
    m_isDrawn = 1;
    FinishRendering();
    DisplayBackSurface();
}

// ---- textures

void cMetalRenderer::MakeTexture(cCardTexture &texture)
{
    ForgetSurface(texture);
    @autoreleasepool {
        MTLTextureDescriptor *const wanted = [MTLTextureDescriptor new];
        wanted.textureType = texture.m_sides == 6 ? MTLTextureTypeCube : MTLTextureType2D;
        wanted.pixelFormat = m_isModern ? MTLPixelFormatRGBA8Unorm_sRGB : MTLPixelFormatRGBA8Unorm;       // the modern shaders want linear light
        wanted.width = (NSUInteger)texture.m_width;
        wanted.height = (NSUInteger)texture.m_height;
        wanted.mipmapLevelCount = (NSUInteger)texture.m_mipLevels;
        wanted.storageMode = MTLStorageModePrivate;
        wanted.usage = MTLTextureUsageShaderRead;
        m_images[texture.m_number] = [m_card newTextureWithDescriptor:wanted];
    }
}

void cMetalRenderer::SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels)
{
    const id<MTLTexture> image = m_images[texture.m_number];
    const int width = texture.m_width >> level, height = texture.m_height >> level;
    const size_t row = (size_t)width * 4, size = row * (size_t)height;
    if (m_isModern)
        KeepSmall(texture, side, level, pixels);
    sMetalPlace place;
    void *const room = image != nil ? Take(size, place) : 0;
    if (room == 0)
        return;
    memcpy(room, pixels, size);
    [Sending() copyFromBuffer:place.buffer sourceOffset:place.offset sourceBytesPerRow:row sourceBytesPerImage:size
                   sourceSize:MTLSizeMake((NSUInteger)width, (NSUInteger)height, 1) toTexture:image destinationSlice:(NSUInteger)side destinationLevel:(NSUInteger)level
            destinationOrigin:MTLOriginMake(0, 0, 0)];
    m_sentBytes += size;
    if (m_sentBytes > (size_t)32 << 20 && m_drawing == nil && m_clear == 0)        // while loading: so its memory can be used again
        Commit(false);
}

void cMetalRenderer::CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level)
{
    const id<MTLTexture> from = m_images[source.m_number], to = m_images[texture.m_number];
    if (from == nil || to == nil)
        return;
    for (int i = 0; i < texture.m_mipLevels && level + i < source.m_mipLevels; i++) {
        const int width = std::min(source.m_width >> (level + i), texture.m_width >> i), height = std::min(source.m_height >> (level + i), texture.m_height >> i);
        [Sending() copyFromTexture:from sourceSlice:0 sourceLevel:(NSUInteger)(level + i) sourceOrigin:MTLOriginMake(0, 0, 0)
                        sourceSize:MTLSizeMake((NSUInteger)width, (NSUInteger)height, 1) toTexture:to destinationSlice:(NSUInteger)side destinationLevel:(NSUInteger)i
                 destinationOrigin:MTLOriginMake(0, 0, 0)];
    }
}

int cMetalRenderer::ReadTexture(int texture, int side, int level, unsigned char *pixels)
{
    const cCardTexture &source = m_textures[texture];
    if (m_images[texture] == nil || side >= source.m_sides || level >= source.m_mipLevels)
        return 0;
    return ReadImage(m_images[texture], side, level, source.m_width >> level, source.m_height >> level, pixels);
}

void cMetalRenderer::UseTexture(unsigned int unit, const cCardTexture *shown, int right, int down)
{
    const id<MTLTexture> image = shown ? m_images[shown->m_number] : nil;
    m_shown[unit] = image != nil ? image : m_images[unit == 2 ? WHITE_CUBE : WHITE];
    m_shownSamplers[unit] = down * 3 + right;
}

// ---- drawing

bool cMetalRenderer::PrepareDrawing(sVulkanLook &look)
{
    const cRect &area = m_viewports[m_currentViewport].area;
    if (area.w <= 0 || area.h <= 0)
        return false;
    look.state = m_state;
    const id<MTLRenderPipelineState> pipeline = m_pipelines.Get(look);
    if (pipeline == nil)
        return false;
    BeginPass();
    if (pipeline != m_sent.pipeline)
        [m_drawing setRenderPipelineState:pipeline];
    m_sent.pipeline = pipeline;
    if (area.x != m_sent.area.x || area.y != m_sent.area.y || area.w != m_sent.area.w || area.h != m_sent.area.h)
        [m_drawing setViewport:{ (double)area.x, (double)area.y, (double)area.w, (double)area.h, 0.0, 1.0 }];
    m_sent.area = area;
    if (!m_sent.hasState || memcmp(&m_state, &m_sent.state, sizeof(m_state)) != 0) {
        [m_drawing setDepthStencilState:m_depthStates.Get(m_card, m_state)];
        [m_drawing setStencilReferenceValue:(uint32_t)m_state.stencilValue & 0xff];
        [m_drawing setDepthBias:(float)m_state.depthBias * -256.0f slopeScale:0.0f clamp:0.0f];        // the depth has 24 bits
        [m_drawing setCullMode:!m_state.cull ? MTLCullModeNone : m_state.cullFront ? MTLCullModeFront : MTLCullModeBack];
        m_sent.state = m_state;
        m_sent.hasState = true;
    }
    return true;
}

void cMetalRenderer::SetTexture(NSUInteger slot, unsigned int unit)
{
    if (m_sent.textures[slot] != m_shown[unit])
        [m_drawing setFragmentTexture:m_shown[unit] atIndex:slot];
    if (m_sent.textures[slot] == nil || m_sent.samplers[slot] != m_shownSamplers[unit])
        [m_drawing setFragmentSamplerState:m_samplers[m_shownSamplers[unit]] atIndex:slot];
    m_sent.textures[slot] = m_shown[unit];
    m_sent.samplers[slot] = m_shownSamplers[unit];
}

void cMetalRenderer::SetValues(const sMatrix4 &transform)
{
    cVulkanPipelines::sPushed pushed;
    memcpy(pushed.transform, transform.m, sizeof(pushed.transform));
    pushed.leastAlpha = m_leastAlpha;
    [m_drawing setVertexBytes:&pushed length:sizeof(pushed) atIndex:PUSHED_SLOT];
    [m_drawing setFragmentBytes:&pushed length:sizeof(pushed) atIndex:PUSHED_SLOT];
}

// Material, matrices and lights, and what stands for the parts that vertices do not have
void cMetalRenderer::SetBlock(const sModelDraw &draw, const float *heights)
{
    sModelBlock block;
    MakeBlock(block, draw, heights);
    if (!m_sent.hasBlock || memcmp(&block, &m_sent.block, sizeof(block)) != 0) {
        [m_drawing setVertexBytes:&block length:sizeof(block) atIndex:VALUES_SLOT];
        [m_drawing setFragmentBytes:&block length:sizeof(block) atIndex:VALUES_SLOT];
        m_sent.block = block;
        m_sent.hasBlock = true;
    }
    if (!m_sent.hasLights || (m_model.numLights > 0 && m_sent.lightsNumber != m_lightsNumber)) {
        [m_drawing setVertexBytes:m_shaderLights length:sizeof(m_shaderLights) atIndex:LIGHTS_SLOT];
        m_sent.lightsNumber = m_lightsNumber;
        m_sent.hasLights = true;
    }
    if (!m_sent.hasMissing) {
        static const sVulkanMissing missing = { { 0.0f, 0.0f, 0.0f }, { 255, 255, 255, 255 } };
        [m_drawing setVertexBytes:&missing length:sizeof(missing) atIndex:MISSING_SLOT];
        m_sent.hasMissing = true;
    }
}

void cMetalRenderer::DrawFlat(const sFlatVertex *vertices, int count, const sMatrix4 &toClipSpace)
{
    SendEarly();
    sVulkanLook look = {};
    look.shader = VULKAN_FLAT;
    look.holes = m_leastAlpha > 0.0f;
    const size_t size = (size_t)count * sizeof(sFlatVertex);
    sMetalPlace place;
    void *const room = count > 0 ? Take(size, place) : 0;
    if (room == 0 || !PrepareDrawing(look))
        return;
    memcpy(room, vertices, size);
    [m_drawing setVertexBuffer:place.buffer offset:place.offset atIndex:VERTEX_SLOT];
    SetTexture(0, 0);
    SetValues(ToCard(toClipSpace));
    [m_drawing drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:(NSUInteger)count];
}

// `lasting`: to stay on the graphics card. The buffer is nil if there is no memory left
sMetalPlace cMetalRenderer::GetCopy(sMetalCopy &copy, unsigned revision, const void *data, size_t size, bool lasting)
{
    if (size == 0)
        return {};
    if (lasting) {
        if (copy.lasting == nil || copy.revision != revision) {        // never into the old one, a picture may still use it
            cTimed timed("Sending points");
            copy.lasting = [m_card newBufferWithBytes:data length:size options:MTLResourceStorageModeShared];
            copy.revision = revision;
        }
        return { copy.lasting, 0 };
    }
    copy.lasting = nil;
    if (copy.number != m_number || copy.revision != revision) {
        void *const room = Take(size, copy.place);
        copy.number = room ? m_number : 0;
        if (room == 0)
            return {};
        memcpy(room, data, size);
        copy.revision = revision;
    }
    return copy.place;
}

// Copies of vertices and indices the game has given back, or all.
void cMetalRenderer::ForgetUnusedCopies(int all)
{
    for (int i = 0; i < MAX_BUFFERS; i++) {
        if (all || !m_vertexBuffers[i].m_inUse)
            m_vertexCopies[i] = sMetalCopy();
        if (all || !m_primitiveBuffers[i].m_inUse)
            m_indexCopies[i] = sMetalCopy();
    }
}

// Everything that is loaded and does not change, so that no picture of a race has to wait for it when it comes into sight.
void cMetalRenderer::SendEverything()
{
    cTimed timed("Sending everything");
    for (int i = 0; i < MAX_BUFFERS; i++) {
        cMemoryVertexBuffer &vertices = m_vertexBuffers[i];
        const cMemoryPrimitiveBuffer &indices = m_primitiveBuffers[i];
        if (vertices.m_inUse && !vertices.m_modifiable)
            GetCopy(m_vertexCopies[i], vertices.m_revision, vertices.GetVertexOffset(0), (size_t)vertices.GetNumVertices() * (size_t)vertices.GetVertexSize(), true);
        if (indices.m_inUse)
            GetCopy(m_indexCopies[i], indices.m_revision, indices.GetIndices(), (size_t)indices.GetNumIndices() * sizeof(unsigned short), true);
    }
}

int cMetalRenderer::SetLoadingState(int state)
{
    @autoreleasepool {
        FinishScene();
        if (m_isModern) {
            BeginObjects();
            m_newWorld = 1;
            KeepLoaded(state);
            // The first time on a computer macOS needs seconds to make them: rather behind the loading screen than in the race. Not before a
            // menu, which can be used at once, and not for long, as other players may wait
            if (state == 2 && m_loadedTerrain != cTerrain2::s_revision) {
                m_objects.WaitForPrepared(15.0f);
                m_loadedTerrain = cTerrain2::s_revision;
            }
        } else {
            ForgetUnusedCopies(0);
            if (state == 2)
                SendEverything();
        }
    }
    return cShaderRenderer::SetLoadingState(state);
}

void cMetalRenderer::DrawModel(const sModelPoints &model, const sModelDraw &draw)
{
    static const MTLPrimitiveType shapes[6] = { MTLPrimitiveTypeTriangle, MTLPrimitiveTypeTriangleStrip, MTLPrimitiveTypeTriangle, MTLPrimitiveTypeLine,
                                                MTLPrimitiveTypeLineStrip, MTLPrimitiveTypePoint };
    cMemoryVertexBuffer &vertices = *model.vertices;
    const cMemoryPrimitiveBuffer &indices = *model.indices;
    const ePrimitiveType type = indices.GetType();
    const unsigned short *lines = model.lines;
    int count = model.count;
    if (count <= 0)
        return;
    SendEarly();
    if (!lines && type == PRIMITIVE_TYPE_2) {       // a fan, which Metal does not have
        const unsigned short *const from = model.order;
        m_fan.clear();
        for (int i = 2; i < count; i++)
            m_fan.insert(m_fan.end(), { from[0], from[i - 1], from[i] });
        lines = m_fan.data();
        count = (int)m_fan.size();
        if (count == 0)
            return;
    }

    const int flags = vertices.GetFlags(), numCoordinates = (flags & 8) ? vertices.GetNumTextureCoords() : 0;
    const bool bumps = (draw.shader & MODEL_BUMPS) != 0;
    sVulkanLook look = {};
    look.shader = bumps ? VULKAN_MODEL_BUMPS : VULKAN_MODEL;
    look.holes = (draw.shader & MODEL_HOLES) != 0;
    look.second = !(draw.shader & MODEL_SECOND) ? 0 : draw.secondIsCube ? 2 : 1;
    look.secondFrom = look.second ? draw.secondFrom : 0;
    look.combine = draw.combine;
    look.lit = m_model.numLights >= 0;
    look.size = vertices.GetVertexSize();
    look.position = vertices.GetVectorOffset();
    look.normal = (flags & 2) ? vertices.GetNormalOffset() : -1;
    look.colour = (flags & 0x14) ? vertices.GetColourOffset() : -1;
    look.place = draw.coordinates < numCoordinates ? vertices.GetTextureCoordsOffset() + draw.coordinates * (int)sizeof(cTextureUV) : -1;

    const sMetalPlace points = GetCopy(m_vertexCopies[&vertices - m_vertexBuffers], model.pointsRevision, model.points,
                                       (size_t)vertices.GetNumVertices() * (size_t)look.size, model.lasting);
    sMetalPlace order = {};
    if (lines) {
        if (void *const room = Take((size_t)count * sizeof(unsigned short), order))
            memcpy(room, lines, (size_t)count * sizeof(unsigned short));
    } else {
        order = GetCopy(m_indexCopies[&indices - m_primitiveBuffers], model.orderRevision, model.order, (size_t)indices.GetNumIndices() * sizeof(unsigned short), true);
    }
    if (points.buffer == nil || order.buffer == nil || !PrepareDrawing(look))
        return;
    const float heights[4] = { draw.bump, 0.0f, 0.0f, 0.0f };
    SetBlock(draw, bumps ? heights : 0);
    [m_drawing setVertexBuffer:points.buffer offset:points.offset atIndex:VERTEX_SLOT];
    SetTexture(0, 0);
    if (look.second || bumps)
        SetTexture(1, draw.secondIsCube ? 2 : 1);
    SetValues(m_model.transform);
    [m_drawing drawIndexedPrimitives:model.lines ? MTLPrimitiveTypeLine : shapes[type] indexCount:(NSUInteger)count indexType:MTLIndexTypeUInt16 indexBuffer:order.buffer
                   indexBufferOffset:order.offset];
}

// The volume that lies in the shadow of an object.
void cMetalRenderer::DrawVolume(const void *vertices, int numVertices, const sMatrix4 &toClipSpace)
{
    SendEarly();
    cVertexBuffer &buffer = *GetShadowBuffer();
    const size_t size = (size_t)numVertices * (size_t)buffer.GetVertexSize();
    sVulkanLook look = {};
    look.shader = VULKAN_VOLUME;
    look.size = buffer.GetVertexSize();
    look.position = buffer.GetVectorOffset();
    sMetalPlace place;
    void *const room = numVertices >= 4 ? Take(size, place) : 0;
    if (room == 0 || !PrepareDrawing(look))
        return;
    memcpy(room, vertices, size);
    [m_drawing setVertexBuffer:place.buffer offset:place.offset atIndex:VERTEX_SLOT];
    SetValues(ToCard(toClipSpace));
    [m_drawing drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:(NSUInteger)(numVertices / 4 * 6) indexType:MTLIndexTypeUInt16 indexBuffer:m_volumeIndices
                   indexBufferOffset:0];
}

// ---- terrain

void cMetalRenderer::SendTerrainPoints(const sTerrainPoint *points, int count)
{
    if (m_isModern) {
        BeginObjects();
        m_objects.SetTerrain(points, count);
        m_sentTerrain = 0;              // its triangles went with the old points
        return;
    }
    m_terrainPoints = count > 0 ? [m_card newBufferWithBytes:points length:(NSUInteger)count * sizeof(sTerrainPoint) options:MTLResourceStorageModeShared] : nil;
}

void cMetalRenderer::DrawTerrainStrips(const unsigned int *indices, int numIndices, const sTerrainStrip *strips, int numStrips)
{
    SendEarly();
    const size_t size = (size_t)numIndices * sizeof(unsigned int);
    sMetalPlace order;
    void *const room = m_terrainPoints != nil && size > 0 ? Take(size, order) : 0;
    if (room == 0)
        return;
    memcpy(room, indices, size);
    sVulkanLook look = {};
    look.size = (int)sizeof(sTerrainPoint);
    look.position = (int)offsetof(sTerrainPoint, position);
    look.normal = (int)offsetof(sTerrainPoint, normal);
    look.colour = (int)offsetof(sTerrainPoint, weights);
    look.place = (int)offsetof(sTerrainPoint, uv);
    const sModelDraw draw = {};
    bool isFirst = true;
    for (int i = 0; i < numStrips; i++) {
        const sTerrainStrip &strip = strips[i];
        if (strip.numIndices == 0 || strip.numLayers == 0)
            continue;
        float heights[4];
        const int bumps = GetBumps(strip, heights);
        look.shader = bumps ? VULKAN_TERRAIN_BUMPS : VULKAN_TERRAIN;
        look.combine = strip.numLayers;
        if (!PrepareDrawing(look))
            return;
        if (isFirst) {
            [m_drawing setVertexBuffer:m_terrainPoints offset:0 atIndex:VERTEX_SLOT];
            SetValues(m_model.transform);
            isFirst = false;
        }
        SetBlock(draw, bumps ? heights : 0);
        for (int layer = 0; layer < strip.numLayers; layer++) {
            UseSeenTexture(s_layerUnits[layer], { strip.textures[layer], 1, 1 });
            SetTexture((NSUInteger)layer, s_layerUnits[layer]);
        }
        for (int layer = strip.numLayers; layer < 4; layer++)          // there must be something, though it is not looked at
            SetTexture((NSUInteger)layer, s_layerUnits[0]);
        [m_drawing drawIndexedPrimitives:MTLPrimitiveTypeTriangleStrip indexCount:(NSUInteger)strip.numIndices indexType:MTLIndexTypeUInt32 indexBuffer:order.buffer
                       indexBufferOffset:order.offset + (NSUInteger)strip.first * sizeof(unsigned int)];
    }
}

// ---- the modern one

int cMetalRenderer::ResizeModern()
{
    if (m_samplers[0] == nil)           // at the start it is called again when everything is there
        return 1;
    m_width = g_screenSize->w;
    m_height = g_screenSize->h;
    m_shadowSize = 2048;
    m_views.clear();
    m_sun.m_tiles.clear();
    m_objects.Clear();
    m_hasLast = 0;
    ClearViews();
    m_worldViews.occlusion = m_worldViews.solid = -1;
    if (HasOcclusion()) {
        m_worldViews.occlusion = cMetalObjects::SLOT_FREE;
        m_worldViews.solid = cMetalObjects::SLOT_SOLID;
    }
    return m_objects.Resize(m_width, m_height, m_shadowSize, cSunShadows::GetHeight(m_shadowSize));
}

void cMetalRenderer::MakeIcePattern()
{
    cCardTexture pattern;
    pattern.m_number = ICE;
    pattern.m_width = pattern.m_height = cIcePattern::SIZE;
    pattern.m_mipLevels = cIcePattern::LEVELS;
    pattern.m_sides = 1;
    MakeTexture(pattern);
    if (m_images[ICE] == nil)
        return;                         // no memory left: ice stays as it is
    const cSystemVector<cSystemVector<unsigned char>> &levels = m_icePattern.Get();
    for (int i = 0; i < cIcePattern::LEVELS; i++)
        SendTexture(pattern, 0, i, levels[(size_t)i].data());
    m_worldViews.ice = cMetalObjects::SLOT_ICE;
}

void cMetalRenderer::BeginObjects()
{
    if (m_begunPicture == m_picture)
        return;
    const uint64_t done = m_done;
    size_t count = 0;
    while (count < m_sentPictures.size() && m_sentPictures[count].number <= done)
        m_donePicture = m_sentPictures[count++].picture;
    m_sentPictures.erase(m_sentPictures.begin(), m_sentPictures.begin() + (ptrdiff_t)count);
    m_objects.BeginPicture(m_picture, m_donePicture);
    m_begunPicture = m_picture;
}

// As cModernRenderer::DrawWholeScene, for what the low and the middle level need
int cMetalRenderer::DrawWholeScene(const cScene &scene)
{
    if (!m_isModern)
        return 0;
    if (m_isDrawn)
        return 1;
    BeginObjects();
    FindMatrices(scene);
    FindSurfaces(scene);
    FindViews(scene);
    PlaceSunShadows(scene);
    FindWorldViews(scene);
    FindWeather();
    m_sky = m_worldViews.rain ? FindSkyTexture() : -1;
    m_worldViews.skyCube = m_sky >= 0 ? (int)cMetalObjects::SLOT_SKY : -1;
    m_objects.Add(scene, m_toPicture, *GetShadowBuffer(), m_surfaces, m_sun, m_cameraShadows, cMetalObjects::SLOT_SHADOWS, FindSky(scene), m_worldViews, GetSceneBefore());
    m_objects.NoteAdded();
    return 1;
}

void cMetalRenderer::DrawModern()
{
    if (!m_isModern || m_isDrawn)
        return;
    @autoreleasepool {
        m_clear = 0;
        EndPass();
        float step = 0.0f, fixedAt = 0.0f;
        if (!m_views.empty()) {         // as cModernRenderer::MeasureLight
            const unsigned int now = PlatformMilliseconds();
            const float seconds = (float)std::min(now - m_measured, 1000u) / 1000.0f;
            step = m_newWorld ? 1.0f : 1.0f - expf(seconds * -2.0f);
            m_measured = now;
            m_newWorld = 0;
            fixedAt = CmdLine_HasArg("/exposure") ? (float)std::max(CmdLine_GetArgInt("/exposure"), 1) / 100.0f : 0.0f;
        }
        cSystemVector<sLiquidView> liquids;
        for (size_t i = 0; i < m_views.size(); i++)
            liquids.push_back(FindLiquidsAbout(i));
        m_objects.DrawPicture(Commands(), m_colour, m_depth, m_views, m_clearColour, step, fixedAt, m_worldViews.ice >= 0 ? (int)ICE : -1, m_sky,
                              { m_worldViews, m_steadyViews, m_enclosedViews, liquids });
        m_hasLast = HasSteady() && !m_steadyViews.empty();
        m_numPictures += m_hasLast ? 1u : 0u;
    }
    m_views.clear();
    m_sun.m_tiles.clear();
    ClearViews();
    m_isDrawn = 1;
}

cRenderer *GetMetalRenderer()
{
    static cMetalRenderer renderer(0);
    return &renderer;
}

cRenderer *GetModernMetalRenderer()
{
    static cMetalRenderer renderer(1);
    return &renderer;
}
