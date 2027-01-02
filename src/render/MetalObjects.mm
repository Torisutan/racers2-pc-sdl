// MetalObjects.mm -- the objects of a scene with Metal, and the picture that becomes of them (MetalObjects.h). Port only. See docs/renderers/METAL.md, part B.
#include "CmdLine.h"
#include "Log.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "ShaderRenderer.h"
#include "Times.h"
#include "ModernLooks.h"
#include "shaders/MetalModernShaders.h"
#include <algorithm>
#include <math.h>
#include <string.h>
#import <Metal/Metal.h>         // after the game's, as Apple has an enum with values called cFile and cObject
#include "MetalObjects.h"

static const MTLPixelFormat LIGHT_FORMAT = MTLPixelFormatRGBA16Float, FREE_FORMAT = MTLPixelFormatR8Unorm, MOVEMENT_FORMAT = MTLPixelFormatRG16Float;
enum { PUSHED_SLOT = 0, MAX_CAMERAS = 4 };

// ---- what both renderers need

MTLBlendFactor GetMetalBlend(int factor)
{
    static const MTLBlendFactor factors[] = { MTLBlendFactorZero, MTLBlendFactorOne, MTLBlendFactorSourceColor, MTLBlendFactorOneMinusSourceColor,
                                              MTLBlendFactorSourceAlpha, MTLBlendFactorOneMinusSourceAlpha };
    return factors[factor];
}

id<MTLLibrary> CompileMetal(id<MTLDevice> card, const char *const *parts)
{
    NSMutableString *const text = [NSMutableString new];
    for (; *parts; parts++)
        [text appendString:@(*parts)];
    MTLCompileOptions *const options = [MTLCompileOptions new];
    options.languageVersion = MTLLanguageVersion2_3;
    options.preserveInvariance = YES;           // what is drawn a second time has the same depth, and volumes of shadows begin on the models that throw them
    NSError *error = nil;
    const id<MTLLibrary> library = [card newLibraryWithSource:text options:options error:&error];
    if (library == nil)
        LogError("Metal: a shader is not accepted: %s", error.localizedDescription.UTF8String);
    return library;
}

id<MTLDepthStencilState> cMetalDepthStates::Get(id<MTLDevice> card, const sDrawState &state)
{
    int key[10] = { state.depthTest && !state.depthAlways, state.depthTest && state.depthWrite, state.stencil, 0 };
    if (state.stencil) {
        key[3] = state.stencilTest;
        memcpy(key + 4, state.stencilOps, sizeof(state.stencilOps));
    }
    for (const sMade &made : m_states)
        if (memcmp(made.key, key, sizeof(key)) == 0)
            return made.state;
    static const MTLCompareFunction tests[8] = { MTLCompareFunctionNever, MTLCompareFunctionLess, MTLCompareFunctionEqual, MTLCompareFunctionLessEqual,
                                                 MTLCompareFunctionGreater, MTLCompareFunctionNotEqual, MTLCompareFunctionGreaterEqual, MTLCompareFunctionAlways };
    static const MTLStencilOperation ops[8] = { MTLStencilOperationKeep, MTLStencilOperationZero, MTLStencilOperationReplace, MTLStencilOperationIncrementClamp,
                                                MTLStencilOperationDecrementClamp, MTLStencilOperationInvert, MTLStencilOperationIncrementWrap,
                                                MTLStencilOperationDecrementWrap };
    MTLDepthStencilDescriptor *const wanted = [MTLDepthStencilDescriptor new];
    wanted.depthCompareFunction = key[0] ? MTLCompareFunctionLessEqual : MTLCompareFunctionAlways;
    wanted.depthWriteEnabled = key[1] != 0;
    for (int back = 0; state.stencil && back < 2; back++) {
        MTLStencilDescriptor *const side = [MTLStencilDescriptor new];
        side.stencilCompareFunction = tests[state.stencilTest];
        side.stencilFailureOperation = ops[state.stencilOps[back][0]];
        side.depthFailureOperation = ops[state.stencilOps[back][1]];
        side.depthStencilPassOperation = ops[state.stencilOps[back][2]];
        side.readMask = side.writeMask = 0xff;
        if (back)
            wanted.backFaceStencil = side;
        else
            wanted.frontFaceStencil = side;
    }
    sMade made = {};
    memcpy(made.key, key, sizeof(key));
    made.state = [card newDepthStencilStateWithDescriptor:wanted];
    m_states.push_back(made);
    return made.state;
}

// ---- memory

void cMetalMemory::Stop()
{
    m_kept.clear();
    m_stream.clear();
    m_card = nil;
}

int cMetalMemory::Keep(const void *data, uint64_t size, sCardPart &part)
{
    const uint64_t BLOCK = (uint64_t)16 << 20, wanted = (std::max<uint64_t>(size, 1) + 15) & ~(uint64_t)15;
    size_t number = 0;
    std::vector<sRange>::iterator found;
    for (; number < m_kept.size(); number++) {
        std::vector<sRange> &ranges = m_kept[number].free;
        found = std::find_if(ranges.begin(), ranges.end(), [wanted](const sRange &range) { return range.size >= wanted; });
        if (found != ranges.end())
            break;
    }
    if (number == m_kept.size()) {
        const uint64_t room = std::max(wanted, BLOCK);
        const id<MTLBuffer> made = number + 1 < STREAM ? [m_card newBufferWithLength:(NSUInteger)room options:MTLResourceStorageModeShared] : nil;
        if (made == nil)
            return 0;
        m_kept.push_back({ made, { { 0, room } } });
        found = m_kept.back().free.begin();
    }
    part.block = (int)number;
    part.offset = found->offset;
    part.size = wanted;
    found->offset += wanted;
    found->size -= wanted;
    if (found->size == 0)
        m_kept[number].free.erase(found);
    memcpy((char *)m_kept[number].buffer.contents + part.offset, data, (size_t)size);
    return 1;
}

void cMetalMemory::Free(sCardPart &part)
{
    if (part.block >= 0 && (size_t)part.block < m_kept.size()) {
        std::vector<sRange> &ranges = m_kept[(size_t)part.block].free;
        const auto after = std::find_if(ranges.begin(), ranges.end(), [&part](const sRange &range) { return range.offset > part.offset; });
        auto here = ranges.insert(after, { part.offset, part.size });
        if (here + 1 != ranges.end() && here->offset + here->size == (here + 1)->offset) {
            here->size += (here + 1)->size;
            ranges.erase(here + 1);
        }
        if (here != ranges.begin() && (here - 1)->offset + (here - 1)->size == here->offset) {
            (here - 1)->size += here->size;
            ranges.erase(here);
        }
    }
    part = sCardPart();
}

void cMetalMemory::BeginPicture(uint64_t picture, uint64_t done)
{
    m_picture = picture;
    for (sStreamBlock &block : m_stream)
        if (block.picture <= done)
            block.used = 0;
}

void *cMetalMemory::Take(uint64_t size, sCardPlace &place)
{
    const uint64_t BLOCK = (uint64_t)2 << 20, wanted = (size + 15) & ~(uint64_t)15;
    place = {};
    size_t number = 0;
    while (number < m_stream.size() && ((m_stream[number].used > 0 && m_stream[number].picture != m_picture) || m_stream[number].buffer.length - m_stream[number].used < wanted))
        number++;
    if (number == m_stream.size()) {
        const id<MTLBuffer> made = number + 1 < STREAM ? [m_card newBufferWithLength:(NSUInteger)std::max(wanted, BLOCK) options:MTLResourceStorageModeShared] : nil;
        if (made == nil)
            return 0;
        m_stream.push_back({ made, 0, 0 });
    }
    sStreamBlock &block = m_stream[number];
    place.buffer = (number + 1) | STREAM;
    place.offset = block.used;
    place.address = place.buffer << OFFSET_BITS | place.offset;
    block.used += wanted;
    block.picture = m_picture;
    return (char *)block.buffer.contents + place.offset;
}

id<MTLBuffer> cMetalMemory::GetBuffer(uint64_t number) const
{
    const size_t place = (size_t)(number & (STREAM - 1));
    if (number & STREAM)
        return place > 0 && place <= m_stream.size() ? m_stream[place - 1].buffer : nil;
    return place > 0 && place <= m_kept.size() ? m_kept[place - 1].buffer : nil;
}

const void *cMetalMemory::Read(uint64_t address) const
{
    NSUInteger offset;
    const id<MTLBuffer> buffer = Find(address, offset);
    return buffer != nil ? (const char *)buffer.contents + offset : 0;
}

uint64_t cMetalMemory::GetTaken(int stream) const
{
    uint64_t sum = 0;
    if (stream)
        for (const sStreamBlock &block : m_stream)
            sum += block.buffer.length;
    else
        for (const sKeptBlock &block : m_kept)
            sum += block.buffer.length;
    return sum;
}

// ---- start and stop

int cMetalObjects::Start(id<MTLDevice> card, const id<MTLTexture> __strong *images, int white, int whiteCube, const id<MTLSamplerState> __strong *samplers,
                         cMetalDepthStates &states, MTLPixelFormat shown, MTLPixelFormat depth, const sOptions &options)
{
    m_options = options;
    m_card = card;
    m_images = images;
    m_white = white;
    m_whiteCube = whiteCube;
    m_samplers = samplers;
    m_states = &states;
    m_shownFormat = shown;
    m_depthFormat = depth;
    m_memory.Start(card);
    sDrawState tested = {};
    m_noDepth = states.Get(card, tested);
    tested.depthTest = tested.depthWrite = 1;
    m_shadowState = states.Get(card, tested);
    MTLDepthStencilDescriptor *const same = [MTLDepthStencilDescriptor new];
    same.depthCompareFunction = MTLCompareFunctionEqual;
    m_sameDepth = [card newDepthStencilStateWithDescriptor:same];
    MTLSamplerDescriptor *const compare = [MTLSamplerDescriptor new];
    compare.minFilter = compare.magFilter = MTLSamplerMinMagFilterLinear;
    compare.compareFunction = MTLCompareFunctionLessEqual;
    m_compare = [card newSamplerStateWithDescriptor:compare];
    static const float none[MAX_CAMERAS] = {};
    m_exposures = [card newBufferWithBytes:none length:sizeof(none) options:MTLResourceStorageModeShared];
    static const unsigned char nothing[1024] = {};
    static_assert(sizeof(sCardCamera) <= sizeof(nothing) && sizeof(sCardMaterial) <= sizeof(nothing), "room for one of each");
    m_nothing = [card newBufferWithBytes:nothing length:sizeof(nothing) options:MTLResourceStorageModeShared];
    if (m_exposures == nil || m_nothing == nil || !MakeShaders() || !StartTables(0, 0, 0))
        return 0;
    Prepare();
    return 1;
}

void cMetalObjects::Stop()
{
    m_stopThreads = 1;
    for (cPlatformThread *&thread : m_threads) {
        PlatformJoinThread(thread);
        thread = 0;
    }
    if (m_card == nil)
        return;
    StopTables();
    std::vector<sPipeline>().swap(m_prepared);
    for (const sPipeline *other : m_others)
        delete other;
    m_others.clear();
    for (id<MTLRenderPipelineState> __strong &pipeline : m_shadowPipelines)
        pipeline = nil;
    for (id<MTLLibrary> __strong &shader : m_shaders)
        shader = nil;
    m_finish = m_enclose = m_smooth = m_stay = nil;
    m_measure = nil;
    m_shadowState = m_noDepth = m_sameDepth = nil;
    m_compare = nil;
    m_light = m_shadowMap = m_solid = m_raw = m_free = m_moved = m_steady = m_last = nil;
    m_exposures = m_nothing = nil;
    m_fitted.clear();
    m_sets.clear();
    m_memory.Stop();
    m_card = nil;
}

int cMetalObjects::Resize(int width, int height, int shadowWidth, int shadowHeight)
{
    const auto Make = [this](MTLPixelFormat format, int across, int down) {
        MTLTextureDescriptor *const wanted = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:(NSUInteger)across height:(NSUInteger)down mipmapped:NO];
        wanted.storageMode = MTLStorageModePrivate;
        wanted.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        return [m_card newTextureWithDescriptor:wanted];
    };
    m_light = Make(LIGHT_FORMAT, width, height);
    if (m_shadowMap == nil || (int)m_shadowMap.width != shadowWidth)
        m_shadowMap = Make(MTLPixelFormatDepth32Float, shadowWidth, shadowHeight);
    const int halfWidth = (width + 1) / 2, halfHeight = (height + 1) / 2;
    if (m_options.occlusion) {
        m_solid = Make(MTLPixelFormatDepth32Float, halfWidth, halfHeight);
        m_raw = Make(FREE_FORMAT, halfWidth, halfHeight);
        m_free = Make(FREE_FORMAT, halfWidth, halfHeight);
    }
    if (m_options.steady) {
        m_moved = Make(MOVEMENT_FORMAT, width, height);
        m_steady = Make(LIGHT_FORMAT, width, height);
        m_last = Make(LIGHT_FORMAT, width, height);
    }
    m_width = width;
    m_height = height;
    return m_light != nil && m_shadowMap != nil && (!m_options.occlusion || (m_solid != nil && m_raw != nil && m_free != nil)) &&
           (!m_options.steady || (m_moved != nil && m_steady != nil && m_last != nil));
}

int cMetalObjects::MakeShaders()
{
    static const char *const *const texts[NUM_SHADERS] = { sObjectVertexText, sObjectFragmentText, sGroundVertexText, sGroundFragmentText, sObjectDepthText, sGroundDepthText,
                                                           sShadowVertexText, sShadowFragmentText, sScreenVertexText, sFinishFragmentText, sExposureComputeText,
                                                           sMovedVertexText, sMovedFragmentText, sOcclusionFragmentText, sSmoothFragmentText, sSteadyFragmentText };
    const unsigned long long start = PlatformTicks();
    const id<MTLDevice> card = m_card;
    id<MTLLibrary> __strong *const shaders = m_shaders;
    // The first time on a computer it takes seconds, later macOS has kept them.
    dispatch_apply((size_t)NUM_SHADERS, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(size_t i) {
        @autoreleasepool {
            shaders[i] = CompileMetal(card, texts[i]);
        }
    });
    for (const id<MTLLibrary> __strong &shader : m_shaders)
        if (shader == nil)
            return 0;
    MTLFunctionConstantValues *const none = [MTLFunctionConstantValues new];        // each has a value of its own then
    NSError *error = nil;
    const id<MTLFunction> measure = Specialise(MEASURE, none);
    if (measure == nil)
        return 0;
    m_finish = MakeScreenPipeline(FINISH_PIXEL, m_shownFormat, m_depthFormat);
    if (m_options.occlusion) {
        m_enclose = MakeScreenPipeline(OCCLUSION_PIXEL, FREE_FORMAT, MTLPixelFormatInvalid);
        m_smooth = MakeScreenPipeline(SMOOTH_PIXEL, FREE_FORMAT, MTLPixelFormatInvalid);
    }
    if (m_options.steady)
        m_stay = MakeScreenPipeline(STEADY_PIXEL, LIGHT_FORMAT, MTLPixelFormatInvalid);
    m_measure = [m_card newComputePipelineStateWithFunction:measure error:&error];
    for (int holes = 0; holes < NUM_SHADOW_PIPELINES; holes++)
        m_shadowPipelines[holes] = MakeShadowPipeline(holes);
    if (m_finish == nil || m_measure == nil || m_shadowPipelines[0] == nil || m_shadowPipelines[1] == nil || (m_options.occlusion && (m_enclose == nil || m_smooth == nil)) ||
        (m_options.steady && m_stay == nil)) {
        LogError("Metal: the graphics card does not take a pipeline of the modern renderer");
        return 0;
    }
    Log("Metal: the modern shaders took %.0f ms", (double)(PlatformTicks() - start) * 1000.0 / (double)PlatformTicksPerSecond());
    return 1;
}

id<MTLFunction> cMetalObjects::Specialise(eShader shader, MTLFunctionConstantValues *values) const
{
    NSError *error = nil;
    const id<MTLFunction> function = [m_shaders[shader] newFunctionWithName:@"main0" constantValues:values error:&error];
    if (function == nil)
        LogError("Metal: a shader does not work: %s", error.localizedDescription.UTF8String);
    return function;
}

// ---- pipelines. Threads make those the game is known to use (ModernLooks.h), as in VulkanObjects.cpp

void cMetalObjects::Prepare()
{
    static_assert(sizeof(sLook) == sizeof(sModernLook::look), "after a change of sLook: tools/modernlooks.py --new");
    size_t count = 0;
    for (const sModernLook &known : sModernLooks)
        count += (known.levels >> m_options.level) & 1;
    std::vector<sPipeline> all(count);
    size_t next = 0;
    for (const sModernLook &known : sModernLooks)
        if ((known.levels >> m_options.level) & 1)
            memcpy(&all[next++].look, known.look, sizeof(sLook));
    m_prepared.swap(all);
    m_nextPrepared = 0;
    m_stopThreads = 0;
    for (cPlatformThread *&thread : m_threads)
        thread = PlatformStartThread(PrepareThread, this, "Pipelines", PRIORITY_NORMAL);        // without it each is made when it is needed
}

void cMetalObjects::PrepareThread(void *objects)
{
    cMetalObjects &self = *(cMetalObjects *)objects;
    while (!self.m_stopThreads) {
        const size_t i = self.m_nextPrepared++;
        if (i >= self.m_prepared.size())
            return;
        @autoreleasepool {
            self.MakePrepared(self.m_prepared[i]);
        }
    }
}

void cMetalObjects::MakePrepared(sPipeline &prepared) const
{
    int state = NOT_MADE;
    if (!prepared.state.compare_exchange_strong(state, IN_WORK))
        return;
    prepared.pipeline = MakePipeline(prepared.look);
    prepared.state = MADE;
}

float cMetalObjects::GetPreparedPart() const
{
    const auto IsMade = [](const sPipeline &prepared) { return prepared.state == MADE; };
    return m_prepared.empty() || !m_threads[0] ? 1.0f : (float)std::count_if(m_prepared.begin(), m_prepared.end(), IsMade) / (float)m_prepared.size();
}

void cMetalObjects::WaitForPrepared(float seconds) const
{
    const unsigned long long start = PlatformTicks(), last = start + (unsigned long long)(seconds * (float)PlatformTicksPerSecond());
    const auto IsMade = [](const sPipeline &prepared) { return prepared.state == MADE; };
    while (!std::all_of(m_prepared.begin(), m_prepared.end(), IsMade) && PlatformTicks() < last)
        PlatformSleepUntil(PlatformTicks() + PlatformTicksPerSecond() / 200);
    Log("Metal: waited %.0f ms for pipelines, %u of %u are ready", (double)(PlatformTicks() - start) * 1000.0 / (double)PlatformTicksPerSecond(),
        (unsigned)std::count_if(m_prepared.begin(), m_prepared.end(), IsMade), (unsigned)m_prepared.size());
}

id<MTLRenderPipelineState> cMetalObjects::GetPipeline(const sLook &look)
{
    sPipeline *found = 0;
    for (sPipeline &known : m_prepared)
        if (memcmp(&known.look, &look, sizeof(look)) == 0) {
            found = &known;
            break;
        }
    for (size_t i = 0; i < m_others.size() && !found; i++)
        if (memcmp(&m_others[i]->look, &look, sizeof(look)) == 0)
            found = m_others[i];
    if (!found) {
        if (CmdLine_HasArg("/evenness")) {
            int values[sizeof(look) / sizeof(int)];
            memcpy(values, &look, sizeof(look));
            fprintf(stderr, "Modern look:");
            for (const int value : values)
                fprintf(stderr, " %d", value);
            fprintf(stderr, "\n");
        }
        found = new sPipeline;
        found->look = look;
        m_others.push_back(found);
    }
    if (found->state != MADE) {
        const unsigned long long start = PlatformTicks();
        MakePrepared(*found);
        while (found->state != MADE)
            PlatformSleepUntil(PlatformTicks() + PlatformTicksPerSecond() / 5000);
        Times_Made("a pipeline of the world", start);
    }
    return found->pipeline;
}

// Also called by the threads: only reads what Start has made.
id<MTLRenderPipelineState> cMetalObjects::MakePipeline(const sLook &look) const
{
    MTLFunctionConstantValues *const values = [MTLFunctionConstantValues new];
    const auto Switch = [values](NSUInteger number, int value) {
        const bool isOn = value != 0;
        [values setConstantValue:&isOn type:MTLDataTypeBool atIndex:number];
    };
    const auto Number = [values](NSUInteger number, int value) { [values setConstantValue:&value type:MTLDataTypeInt atIndex:number]; };
    Switch(0, look.holes);              // as in cVulkanObjects::MakePipeline, without what only the high levels have
    Switch(1, look.over);
    Switch(2, look.shines);
    Switch(3, 0);
    Switch(4, look.byLamp);
    Switch(5, m_options.occlusion);
    const float finer = m_options.steady && !look.over ? -0.5f : 0.0f;
    [values setConstantValue:&finer type:MTLDataTypeFloat atIndex:6];
    Switch(7, 0);
    Number(8, look.over ? 0 : m_shown);
    Switch(9, look.mirrors);
    Switch(10, look.water);
    Number(11, look.ice ? 3 : 0);
    Number(12, look.bumps == 1 ? 1 : 0);
    Number(13, look.effect);
    Number(14, look.wet ? 1 : 0);
    Switch(15, 0);
    Number(16, 0);
    Switch(17, 1);
    Number(18, look.bumps > 1 ? look.bumps - 1 : 0);
    MTLRenderPipelineDescriptor *const wanted = [MTLRenderPipelineDescriptor new];
    const bool small = look.onlyDepth == SMALL_DEPTH, moves = look.onlyDepth == MOVEMENT;
    wanted.vertexFunction = Specialise(moves ? MOVED_VERTEX : look.onlyDepth ? look.ground ? GROUND_DEPTH : OBJECT_DEPTH : look.ground ? GROUND_VERTEX : OBJECT_VERTEX, values);
    const bool hasPixels = moves || (!look.onlyDepth && (look.colourWrite || look.holes));          // the volumes of shadows only count
    if (hasPixels)
        wanted.fragmentFunction = Specialise(moves ? MOVED_PIXEL : look.ground ? GROUND_PIXEL : OBJECT_PIXEL, values);
    if (wanted.vertexFunction == nil || (hasPixels && wanted.fragmentFunction == nil))
        return nil;
    MTLRenderPipelineColorAttachmentDescriptor *const colour = wanted.colorAttachments[0];
    colour.pixelFormat = small ? MTLPixelFormatInvalid : moves ? MOVEMENT_FORMAT : look.over ? m_shownFormat : LIGHT_FORMAT;
    colour.writeMask = moves || (look.colourWrite && !look.onlyDepth) ? MTLColorWriteMaskAll : MTLColorWriteMaskNone;
    colour.blendingEnabled = look.blend != 0 && !moves && !small;
    colour.sourceRGBBlendFactor = colour.sourceAlphaBlendFactor = GetMetalBlend(look.blendSource);
    colour.destinationRGBBlendFactor = colour.destinationAlphaBlendFactor = GetMetalBlend(look.blendThere);
    wanted.depthAttachmentPixelFormat = small ? MTLPixelFormatDepth32Float : m_depthFormat;
    wanted.stencilAttachmentPixelFormat = small ? MTLPixelFormatInvalid : m_depthFormat;
    NSError *error = nil;
    const id<MTLRenderPipelineState> pipeline = [m_card newRenderPipelineStateWithDescriptor:wanted error:&error];
    if (pipeline == nil)
        LogError("Metal: the graphics card does not take a pipeline: %s", error.localizedDescription.UTF8String);
    return pipeline;
}

id<MTLRenderPipelineState> cMetalObjects::MakeShadowPipeline(int holes) const
{
    MTLFunctionConstantValues *const none = [MTLFunctionConstantValues new];
    MTLRenderPipelineDescriptor *const wanted = [MTLRenderPipelineDescriptor new];
    wanted.vertexFunction = Specialise(SHADOW_VERTEX, none);
    if (holes)
        wanted.fragmentFunction = Specialise(SHADOW_PIXEL, none);
    if (wanted.vertexFunction == nil || (holes && wanted.fragmentFunction == nil))
        return nil;
    wanted.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    return [m_card newRenderPipelineStateWithDescriptor:wanted error:nil];
}

id<MTLRenderPipelineState> cMetalObjects::MakeScreenPipeline(eShader pixels, MTLPixelFormat to, MTLPixelFormat depth) const
{
    MTLFunctionConstantValues *const none = [MTLFunctionConstantValues new];
    MTLRenderPipelineDescriptor *const wanted = [MTLRenderPipelineDescriptor new];
    wanted.vertexFunction = Specialise(SCREEN_VERTEX, none);
    wanted.fragmentFunction = Specialise(pixels, none);
    if (wanted.vertexFunction == nil || wanted.fragmentFunction == nil)
        return nil;
    wanted.colorAttachments[0].pixelFormat = to;
    wanted.depthAttachmentPixelFormat = wanted.stencilAttachmentPixelFormat = depth;
    return [m_card newRenderPipelineStateWithDescriptor:wanted error:nil];
}

// ---- how fast the graphics card is

// As SpeedTest.cpp, but by the times of the chip. One that rests runs slowly, so the first half does not count.
float cMetalObjects::MeasureSpeed(id<MTLDevice> card, id<MTLCommandQueue> queue, id<MTLSamplerState> sampler, int width, int height)
{
    enum { TURNS = 4, FEWEST = 6, MOST = 400 };
    MTLRenderPipelineDescriptor *const wanted = [MTLRenderPipelineDescriptor new];
    wanted.vertexFunction = [CompileMetal(card, sScreenVertexText) newFunctionWithName:@"main0"];
    wanted.fragmentFunction = [CompileMetal(card, sSpeedFragmentText) newFunctionWithName:@"main0"];
    if (wanted.vertexFunction == nil || wanted.fragmentFunction == nil)
        return 0.0f;
    wanted.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
    const id<MTLRenderPipelineState> work = [card newRenderPipelineStateWithDescriptor:wanted error:nil];
    MTLTextureDescriptor *const picture = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:(NSUInteger)width height:(NSUInteger)height mipmapped:NO];
    picture.storageMode = MTLStorageModePrivate;
    picture.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    const id<MTLTexture> images[2] = { [card newTextureWithDescriptor:picture], [card newTextureWithDescriptor:picture] };
    if (work == nil || images[0] == nil || images[1] == nil)
        return 0.0f;
    std::vector<float> times;
    const unsigned long long end = PlatformTicks() + PlatformTicksPerSecond() / 4;
    while (times.size() < MOST && (PlatformTicks() < end || times.size() < FEWEST)) {
        @autoreleasepool {
            const id<MTLCommandBuffer> commands = [queue commandBuffer];
            for (int i = 0; i <= TURNS; i++) {
                MTLRenderPassDescriptor *const pass = [MTLRenderPassDescriptor renderPassDescriptor];
                pass.colorAttachments[0].texture = images[i & 1];
                pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
                pass.colorAttachments[0].storeAction = MTLStoreActionStore;
                const id<MTLRenderCommandEncoder> drawing = [commands renderCommandEncoderWithDescriptor:pass];
                const int from[4] = { i > 0 ? 0 : -1, 0, 0, 0 };
                [drawing setRenderPipelineState:work];
                [drawing setFragmentBytes:from length:sizeof(from) atIndex:PUSHED_SLOT];
                for (NSUInteger j = 0; j < METAL_PICTURES; j++)         // there must be something, though only the first is looked at
                    [drawing setFragmentTexture:images[1 - (i & 1)] atIndex:j];
                for (NSUInteger j = 0; j < NUM_FIXED_SAMPLERS; j++)
                    [drawing setFragmentSamplerState:sampler atIndex:j];
                [drawing drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
                [drawing endEncoding];
            }
            [commands commit];
            [commands waitUntilCompleted];
            if (commands.status != MTLCommandBufferStatusCompleted)
                return 0.0f;
            times.push_back((float)((commands.GPUEndTime - commands.GPUStartTime) * 1000.0));
        }
    }
    times.erase(times.begin(), times.begin() + (std::ptrdiff_t)(times.size() / 2));
    const auto middle = times.begin() + (std::ptrdiff_t)(times.size() / 2);
    std::nth_element(times.begin(), middle, times.end());
    return *middle;
}

// ---- the textures of each material

int cMetalObjects::GetPicture(int number, int cube) const
{
    const id<MTLTexture> image = number >= 0 && number < cBasicRenderer::MAX_TEXTURES ? m_images[number] : nil;
    return image != nil && (image.textureType == MTLTextureTypeCube) == (cube != 0) ? number : cube ? m_whiteCube : m_white;
}

// So far the materials have the numbers of textures. From now on those of the slots that DrawCommands puts them in.
void cMetalObjects::FitMaterials(cSystemVector<sCardMaterial> &materials)
{
    m_firstFitted = m_fitted.size();
    for (sCardMaterial &material : materials) {
        sTextures textures = { { -1, -1, -1, -1 }, -1, { -1, -1 } };
        if (material.numLayers > 0) {
            for (int i = 0; i < 4; i++) {
                textures.pictures[i] = (int)material.layers[i];
                material.layers[i] = (uint32_t)i;
            }
        } else {
            textures.pictures[0] = (int)material.picture;
            textures.samplers[0] = (int)material.pictureSampler;
            textures.samplers[1] = (int)material.secondSampler;
            material.picture = 0;
            if (material.secondIsCube)
                textures.cube = (int)material.second;
            else
                textures.pictures[1] = (int)material.second;
            material.second = material.secondIsCube ? 0 : 1;
            if (material.bumpPicture != 0xffffffffu) {
                textures.pictures[2] = (int)material.bumpPicture;
                material.bumpPicture = 2;
            }
        }
        m_fitted.push_back(textures);
    }
}

void cMetalObjects::NoteAdded() { m_sets.push_back({ GetRayTables().materials, m_firstFitted }); }

void cMetalObjects::BeginPicture(uint64_t picture, uint64_t done)
{
    m_memory.BeginPicture(picture, done);
    Begin(picture, 0, done);
}

// ---- drawing

// The values that Vulkan pushes. Metal wants the size its own structure has, which may be a few bytes more.
template <class T> static void Push(id<MTLRenderCommandEncoder> drawing, const T &values, bool vertices)
{
    alignas(16) unsigned char data[(sizeof(T) + 15) / 16 * 16] = {};
    memcpy(data, &values, sizeof(values));
    if (vertices)
        [drawing setVertexBytes:data length:sizeof(data) atIndex:PUSHED_SLOT];
    [drawing setFragmentBytes:data length:sizeof(data) atIndex:PUSHED_SLOT];
}

void cMetalObjects::BeginPass(unsigned clear, const float (&colour)[4])
{
    MTLRenderPassDescriptor *const pass = [MTLRenderPassDescriptor renderPassDescriptor];
    if (m_to != nil) {
        pass.colorAttachments[0].texture = m_to;
        pass.colorAttachments[0].loadAction = clear & 1 ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.colorAttachments[0].storeAction = MTLStoreActionStore;
        pass.colorAttachments[0].clearColor = MTLClearColorMake((double)colour[0], (double)colour[1], (double)colour[2], (double)colour[3]);
        pass.stencilAttachment.texture = m_toDepth;
        pass.stencilAttachment.loadAction = clear & 4 ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.stencilAttachment.storeAction = MTLStoreActionStore;
        pass.stencilAttachment.clearStencil = 0;
    }
    pass.depthAttachment.texture = m_toDepth;
    pass.depthAttachment.loadAction = clear & 2 ? MTLLoadActionClear : MTLLoadActionLoad;
    pass.depthAttachment.storeAction = MTLStoreActionStore;
    pass.depthAttachment.clearDepth = 1.0;
    m_drawing = [m_commands renderCommandEncoderWithDescriptor:pass];
    [m_drawing setFrontFacingWinding:MTLWindingClockwise];
    m_bound = sBound();
    for (NSUInteger i = 0; i < NUM_FIXED_SAMPLERS + NUM_OWN_SAMPLERS; i++)
        [m_drawing setFragmentSamplerState:m_samplers[i < NUM_FIXED_SAMPLERS ? i : 0] atIndex:i];
    for (NSUInteger i = 0; i < NUM_PICTURES; i++)               // there must be something, though it is not looked at
        BindPicture(i, 0, m_images[m_white]);
    for (NSUInteger i = 0; i < NUM_CUBES; i++)
        BindPicture(i, 1, m_images[m_whiteCube]);
}

void cMetalObjects::EndPass()
{
    [m_drawing endEncoding];
    m_drawing = nil;
}

void cMetalObjects::BindPicture(NSUInteger slot, int cube, id<MTLTexture> picture)
{
    __unsafe_unretained id<MTLTexture> &bound = cube ? m_bound.cubes[slot] : m_bound.pictures[slot];
    if (bound == picture)
        return;
    bound = picture;
    [m_drawing setFragmentTexture:picture atIndex:slot + (cube ? (NSUInteger)METAL_PICTURES : 0)];
}

void cMetalObjects::BindTable(uint64_t address, NSUInteger slot)
{
    NSUInteger offset;
    id<MTLBuffer> buffer = m_memory.Find(address, offset);
    if (buffer == nil) {            // an empty table, which nothing reads
        buffer = m_nothing;
        offset = 0;
    }
    [m_drawing setVertexBuffer:buffer offset:offset atIndex:slot];
    [m_drawing setFragmentBuffer:buffer offset:offset atIndex:slot];
}

void cMetalObjects::BindTables(const sTables &tables, uint32_t tile)
{
    const struct { sTables tables; uint32_t tile; } pushed = { tables, tile };
    Push(m_drawing, pushed, true);
    if (m_bound.hasTables && memcmp(&m_bound.tables, &tables, sizeof(tables)) == 0)
        return;
    m_bound.tables = tables;
    m_bound.hasTables = true;
    BindTable(tables.cameras, METAL_CAMERAS);
    BindTable(tables.objects, METAL_OBJECTS);
    BindTable(tables.materials, METAL_MATERIALS);
    BindTable(tables.lights, METAL_LIGHTS);
    BindTable(tables.shadows, METAL_TILES);
    BindTable(tables.moves, METAL_MOVES);
    BindTable(tables.movements, METAL_MOVEMENTS);
}

void cMetalObjects::SetState(const sDrawState &state)
{
    if (m_bound.hasState && memcmp(&m_bound.state, &state, sizeof(state)) == 0)
        return;
    m_bound.state = state;
    m_bound.hasState = true;
    [m_drawing setDepthStencilState:m_states->Get(m_card, state)];
    [m_drawing setStencilReferenceValue:(uint32_t)state.stencilValue & 0xff];
    [m_drawing setDepthBias:(float)state.depthBias * -256.0f slopeScale:0.0f clamp:0.0f];       // near 1 the depth has steps of 24 bits
    [m_drawing setCullMode:!state.cull ? MTLCullModeNone : state.cullFront ? MTLCullModeFront : MTLCullModeBack];
}

// What one command does with Vulkan
void cMetalObjects::DrawCommands(const sTables &tables, uint64_t order, const sCardPlace &commands, uint32_t count, MTLPrimitiveType shape, bool isLong, eNeed need)
{
    const id<MTLBuffer> indices = m_memory.GetBuffer(order);
    const unsigned char *const list = (const unsigned char *)m_memory.Read(commands.buffer << cMetalMemory::OFFSET_BITS | commands.offset);
    const sCardObject *const objects = (const sCardObject *)m_memory.Read(tables.objects);
    const sCardMove *const moves = need == NEED_OLD_POINTS ? (const sCardMove *)m_memory.Read(tables.moves) : 0;
    if (indices == nil || list == 0 || objects == 0 || (need == NEED_OLD_POINTS && moves == 0))
        return;
    size_t first = 0;
    for (const sTextureSet &set : m_sets)
        if (set.materials == tables.materials)
            first = set.first;
    for (uint32_t i = 0; i < count; i++) {
        sCardCommand command;
        memcpy(&command, list + i * sizeof(command), sizeof(command));
        const sCardObject &object = objects[std::min(command.object, tables.lastObject)];
        NSUInteger place;
        const id<MTLBuffer> points = m_memory.Find((uint64_t)object.points[0] | (uint64_t)object.points[1] << 32, place);
        if (points == nil || command.count == 0)
            continue;
        if (points != m_bound.points)
            [m_drawing setVertexBuffer:points offset:place atIndex:METAL_POINTS];
        else if (place != m_bound.pointsPlace)
            [m_drawing setVertexBufferOffset:place atIndex:METAL_POINTS];
        m_bound.points = points;
        m_bound.pointsPlace = place;
        if (moves != 0) {
            NSUInteger oldPlace;
            const sCardMove &move = moves[object.moved];
            const id<MTLBuffer> old = m_memory.Find((uint64_t)move.points[0] | (uint64_t)move.points[1] << 32, oldPlace);
            if (old == nil)
                continue;
            [m_drawing setVertexBuffer:old offset:oldPlace atIndex:METAL_OLD_POINTS];
        }
        const size_t fitted = first + std::min(object.material, tables.lastMaterial);
        if (need == NEED_PICTURES && fitted < m_fitted.size()) {
            const sTextures &textures = m_fitted[fitted];
            for (NSUInteger j = 0; j < 4; j++)
                if (textures.pictures[j] >= 0)
                    BindPicture(j, 0, m_images[textures.pictures[j]]);
            if (textures.cube >= 0)
                BindPicture(0, 1, m_images[textures.cube]);
            for (int j = 0; j < NUM_OWN_SAMPLERS; j++)
                if (textures.samplers[j] >= 0 && textures.samplers[j] != m_bound.samplers[j]) {
                    m_bound.samplers[j] = textures.samplers[j];
                    [m_drawing setFragmentSamplerState:m_samplers[textures.samplers[j]] atIndex:(NSUInteger)(NUM_FIXED_SAMPLERS + j)];
                }
        }
        [m_drawing drawIndexedPrimitives:shape indexCount:command.count indexType:isLong ? MTLIndexTypeUInt32 : MTLIndexTypeUInt16 indexBuffer:indices
                       indexBufferOffset:(NSUInteger)command.first * (isLong ? 4u : 2u) instanceCount:1 baseVertex:0 baseInstance:command.object];
    }
}

void cMetalObjects::DrawShadows()
{
    static const float nothing[4] = {};
    m_to = nil;
    m_toDepth = m_shadowMap;
    BeginPass(2, nothing);
    [m_drawing setDepthStencilState:m_shadowState];
    [m_drawing setCullMode:MTLCullModeNone];            // many models have only one side
    [m_drawing setDepthBias:0.0f slopeScale:2.0f clamp:0.0f];
    for (const sShadowStep &step : m_shadowSteps) {
        const sShadowTile &tile = step.tile;
        const id<MTLRenderPipelineState> pipeline = m_shadowPipelines[step.holes ? 1 : 0];
        if (pipeline != m_bound.pipeline)
            [m_drawing setRenderPipelineState:pipeline];
        m_bound.pipeline = pipeline;
        [m_drawing setViewport:{ (double)tile.corner[0], (double)tile.corner[1], (double)tile.size, (double)tile.size, 0.0, 1.0 }];
        [m_drawing setScissorRect:{ (NSUInteger)tile.corner[0], (NSUInteger)tile.corner[1], (NSUInteger)tile.size, (NSUInteger)tile.size }];
        BindTables(step.tables, step.number);
        DrawCommands(step.tables, step.order, step.commands, step.count, step.ground ? MTLPrimitiveTypeTriangleStrip : MTLPrimitiveTypeTriangle, step.ground != 0, step.holes ? NEED_PICTURES : ONLY_POINTS);
    }
    EndPass();
}

void cMetalObjects::DrawStep(const sStep &step, eKind kind)
{
    static const MTLPrimitiveType shapes[NUM_SHAPES] = { MTLPrimitiveTypeTriangle, MTLPrimitiveTypeLine, MTLPrimitiveTypePoint, MTLPrimitiveTypeTriangleStrip };
    const cRect &area = step.area;
    const int size = kind == SMALL_DEPTH ? 2 : 1;       // so many pixels of the picture are one
    const int left = std::max(area.x, 0) / size, top = std::max(area.y, 0) / size;
    const int right = std::min((area.x + area.w + size - 1) / size, (m_width + size - 1) / size), bottom = std::min((area.y + area.h + size - 1) / size, (m_height + size - 1) / size);
    sLook look = step.way.look;
    if (kind != ALL) {
        look.onlyDepth = kind;
        look.shines = look.byLamp = look.mirrors = look.water = look.rays = look.ice = look.bumps = look.effect = look.wet = look.probed = 0;
    }
    look.halved = 0;
    if (kind == MOVEMENT)
        look.holes = 0;                 // the depth knows where they are
    const id<MTLRenderPipelineState> pipeline = left < right && top < bottom ? GetPipeline(look) : nil;
    if (pipeline == nil)
        return;
    if (pipeline != m_bound.pipeline)
        [m_drawing setRenderPipelineState:pipeline];
    m_bound.pipeline = pipeline;
    if (!m_bound.hasArea || memcmp(&m_bound.area, &area, sizeof(area)) != 0) {
        const double scale = 1.0 / size;
        [m_drawing setViewport:{ area.x * scale, area.y * scale, area.w * scale, area.h * scale, 0.0, 1.0 }];
        [m_drawing setScissorRect:{ (NSUInteger)left, (NSUInteger)top, (NSUInteger)(right - left), (NSUInteger)(bottom - top) }];
        m_bound.area = area;
        m_bound.hasArea = true;
    }
    SetState(step.way.state);
    if (kind == MOVEMENT)               // exactly what is seen in the end
        [m_drawing setDepthStencilState:m_sameDepth];
    BindTables(step.tables, 0);
    DrawCommands(step.tables, step.order, step.commands, step.count, shapes[look.shape], look.ground != 0,
                 kind == ALL ? NEED_PICTURES : kind == MOVEMENT ? NEED_OLD_POINTS : ONLY_POINTS);
    if (kind == MOVEMENT)
        m_bound.hasState = false;
}

void cMetalObjects::DrawSome(eKind kind)
{
    for (const sStep &step : m_steps)
        if (kind == SMALL_DEPTH ? step.solid : step.way.moves)
            DrawStep(step, kind);
}

static float ToLinear(float seen) { return seen <= 0.04045f ? seen / 12.92f : powf((seen + 0.055f) / 1.055f, 2.4f); }

void cMetalObjects::BindWorldPictures()
{
    BindPicture(SLOT_SHADOWS, 0, m_shadowMap);
    [m_drawing setFragmentTexture:m_shadowMap atIndex:METAL_SHADOW_MAP];
    [m_drawing setFragmentSamplerState:m_compare atIndex:METAL_COMPARE];
    BindPicture(SLOT_ICE, 0, m_ice);
    BindPicture(SLOT_SKY, 1, m_sky);
    if (m_options.occlusion) {
        BindPicture(SLOT_SOLID, 0, m_solid);
        BindPicture(SLOT_FREE, 0, m_free);
    }
}

// As cVulkanObjects::Draw. To clear something takes a new pass, so `clear` and `first` are what the first one begins with. 0 = it is already begun.
void cMetalObjects::DrawObjects(int over, unsigned clear, const float (&first)[4])
{
    const bool depthFirst = !over && !CmdLine_HasArg("/nodepthfirst");
    size_t known = 0;                   // up to here the depth is there
    float colour[4] = { first[0], first[1], first[2], first[3] };
    const auto Clear = [this, &clear, &colour] {
        if (clear == 0)
            return;
        if (m_drawing != nil)
            EndPass();
        BeginPass(clear, colour);
        BindWorldPictures();
        clear = 0;
    };
    if (m_drawing != nil) {
        BindWorldPictures();
    }
    for (size_t i = 0; i < m_steps.size(); i++) {
        const sStep &step = m_steps[i];
        if (step.way.look.over != over)
            continue;
        if (step.clear) {
            clear |= step.clear;
            if (step.clear & 1)
                for (int j = 0; j < 4; j++)
                    colour[j] = over || j == 3 ? step.colour[j] : ToLinear(step.colour[j]);
            continue;
        }
        Clear();
        if (depthFirst && i >= known)
            for (known = i; known < m_steps.size() && IsSolid(m_steps[known]) && m_steps[known].way.look.over == over; known++) {
                const sLook &look = m_steps[known].way.look;
                if (!look.holes && (look.shape == TRIANGLES || look.shape == STRIP))
                    DrawStep(m_steps[known], DEPTH);
            }
        DrawStep(step, ALL);
    }
    Clear();
}

struct sMetalExposureValues { uint64_t exposures; uint32_t light, camera; int32_t area[4]; float step, fixedAt; };       // exposure.comp
struct sMetalFinishValues { uint64_t exposures; uint32_t light; int32_t camera; float sharpness, glow; int32_t area[4]; uint32_t bloom; float peak; sLiquidView about; };      // finish.frag
struct sMetalOcclusionValues { sScreenRays rays; int32_t area[4]; sPixelPlaces places; uint32_t depths, raw, movements[2]; int32_t camera; uint32_t before; };     // rays.glsl
struct sMetalSteadyValues { uint32_t movements[2]; int32_t area[4], camera; uint32_t light, depth, moved, before; };      // steady.frag
static_assert(sizeof(sMetalOcclusionValues) == 100 && sizeof(sMetalSteadyValues) == 44, "as in the shaders");
static_assert(sizeof(sMetalExposureValues) == 40 && sizeof(sMetalFinishValues) == 72, "as in the shaders");

void cMetalObjects::DrawArea(const cRect &area)
{
    [m_drawing setScissorRect:{ (NSUInteger)area.x, (NSUInteger)area.y, (NSUInteger)area.w, (NSUInteger)area.h }];
    [m_drawing drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

// How free each place of the world is, before it is drawn. As in cModernRenderer
void cMetalObjects::DrawOcclusion(const sCameraAreas &cameras)
{
    static const float nothing[4] = {};
    m_to = nil;
    m_toDepth = m_solid;
    BeginPass(2, nothing);
    DrawSome(SMALL_DEPTH);
    EndPass();
    m_toDepth = nil;
    for (int smooth = 0; smooth < 2; smooth++) {
        m_to = smooth ? m_free : m_raw;
        BeginPass(1, nothing);
        [m_drawing setRenderPipelineState:smooth ? m_smooth : m_enclose];
        [m_drawing setFragmentBuffer:m_nothing offset:0 atIndex:METAL_MOVEMENTS];       // only for light that is thrown back, which this level has not
        BindPicture(0, 0, m_solid);
        if (smooth)
            BindPicture(1, 0, m_raw);
        for (size_t i = 0; i < cameras.half.size(); i++) {
            const cRect &area = cameras.half[i];
            const sMetalOcclusionValues values = { cameras.world.rays[i], { area.x, area.y, area.w, area.h }, cameras.world.places[i], 0, 0, {}, -1, 0 };
            Push(m_drawing, values, false);
            DrawArea(area);
        }
        EndPass();
    }
}

// Smooth edges from many pictures, as in cModernRenderer
void cMetalObjects::DrawSteady(const sCameraAreas &cameras)
{
    static const float stands[4] = { 100.0f, 100.0f, 0.0f, 0.0f }, nothing[4] = {};       // STANDS in moved.glsl
    m_to = m_moved;
    BeginPass(1, stands);               // m_toDepth still is the depth of the world
    DrawSome(MOVEMENT);
    EndPass();
    const id<MTLTexture> depth = m_toDepth;
    m_to = m_steady;
    m_toDepth = nil;
    BeginPass(1, nothing);
    [m_drawing setRenderPipelineState:m_stay];
    NSUInteger place;
    const id<MTLBuffer> movements = m_memory.Find(GetMovements(), place);
    [m_drawing setFragmentBuffer:movements != nil ? movements : m_nothing offset:movements != nil ? place : 0 atIndex:METAL_MOVEMENTS];
    BindPicture(0, 0, m_light);
    BindPicture(1, 0, depth);
    BindPicture(2, 0, m_moved);
    BindPicture(3, 0, m_last);
    const auto Part = [this](const cRect &area, int camera) {
        const sMetalSteadyValues values = { {}, { area.x, area.y, area.w, area.h }, camera, 0, 0, 0, 0 };
        Push(m_drawing, values, false);
        DrawArea(area);
    };
    const auto IsWhole = [this, &cameras](size_t i) { return cameras.world.known[i] && cameras.whole[i].w == m_width && cameras.whole[i].h == m_height; };
    if (!IsWhole(0))
        Part(cRect(0, 0, m_width, m_height), -1);
    for (size_t i = 0; i < cameras.whole.size(); i++)
        if (cameras.world.known[i])
            Part(cameras.whole[i], (int)i);
    EndPass();
    m_toDepth = depth;
    m_seen = m_steady;
}

void cMetalObjects::MeasureLight(const cSystemVector<cRect> &views, float step, float fixedAt)
{
    if (views.empty())
        return;
    const id<MTLComputeCommandEncoder> measuring = [m_commands computeCommandEncoder];
    [measuring setComputePipelineState:m_measure];
    [measuring setBuffer:m_exposures offset:0 atIndex:METAL_EXPOSURES];
    [measuring setTexture:m_seen atIndex:0];
    for (size_t i = 0; i < views.size() && i < MAX_CAMERAS; i++) {
        const cRect &view = views[i];
        alignas(16) unsigned char data[48] = {};
        const sMetalExposureValues values = { 0, 0, (uint32_t)i, { view.x, view.y, view.w, view.h }, step, fixedAt };
        memcpy(data, &values, sizeof(values));
        [measuring setBytes:data length:sizeof(data) atIndex:PUSHED_SLOT];
        [measuring dispatchThreadgroups:MTLSizeMake(1, 1, 1) threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
    }
    [measuring endEncoding];
}

// From light to the finished picture. The pass is begun, and what lies over the picture follows in the same one.
void cMetalObjects::FinishLight(const cSystemVector<cRect> &views, const cSystemVector<sLiquidView> &liquids)
{
    [m_drawing setRenderPipelineState:m_finish];
    [m_drawing setDepthStencilState:m_noDepth];
    [m_drawing setViewport:{ 0.0, 0.0, (double)m_width, (double)m_height, 0.0, 1.0 }];
    [m_drawing setFragmentBuffer:m_exposures offset:0 atIndex:METAL_EXPOSURES];
    BindPicture(0, 0, m_seen);
    const auto Part = [&](const cRect &area, int camera) {
        const sLiquidView about = camera >= 0 && (size_t)camera < liquids.size() ? liquids[(size_t)camera] : sLiquidView {};
        const sMetalFinishValues values = { 0, 0, camera, m_options.steady ? 0.5f : 0.0f, 0.0f, { area.x / 2, area.y / 2, area.w / 2, area.h / 2 }, 0, 1.0f, about };
        Push(m_drawing, values, false);
        DrawArea(area);
    };
    if (views.empty() || views[0].w != m_width || views[0].h != m_height)
        Part(cRect(0, 0, m_width, m_height), -1);
    for (size_t i = 0; i < views.size(); i++)
        Part(views[i], (int)i);
}

void cMetalObjects::DrawPicture(id<MTLCommandBuffer> commands, id<MTLTexture> shown, id<MTLTexture> depth, const cSystemVector<cRect> &views, const float (&clearColour)[4],
                                float step, float fixedAt, int ice, int sky, const sCameraAreas &cameras)
{
    m_commands = commands;
    m_ice = m_images[ice >= 0 ? ice : m_white];
    m_sky = m_images[sky >= 0 ? sky : m_whiteCube];
    if (!m_shadowSteps.empty() || !views.empty())
        DrawShadows();
    const bool showsWorld = !cameras.whole.empty();
    if (m_options.occlusion && showsWorld)
        DrawOcclusion(cameras);
    m_to = m_seen = m_light;
    m_toDepth = depth;
    DrawObjects(0, 7, clearColour);
    EndPass();
    if (m_options.steady && showsWorld)
        DrawSteady(cameras);
    MeasureLight(views, step, fixedAt);
    m_to = shown;
    BeginPass(0, clearColour);
    FinishLight(views, cameras.liquids);
    DrawObjects(1, 0, clearColour);
    EndPass();
    Clear();
    m_sets.clear();
    m_fitted.clear();
    if (m_seen == m_steady)
        std::swap(m_steady, m_last);
    m_to = m_toDepth = m_ice = m_sky = m_seen = nil;
    m_commands = nil;
}

void cMetalObjects::TellMemory() const
{
    Times_Memory("Models", m_memory.GetTaken(0), m_memory.GetTaken(0));
    Times_Memory("Each picture", m_memory.GetTaken(1), m_memory.GetTaken(1));
}
