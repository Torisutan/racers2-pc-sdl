#ifndef LR2_METALOBJECTS_H
#define LR2_METALOBJECTS_H

// Draws everything of a scene (SceneObjects.h) with Metal, and makes the finished picture of it. Port only, for Objective-C++ after Metal/Metal.h.
//
// Cards for Metal 2 have no addresses of buffers for shaders and no large table of textures. So each object is drawn by itself: its vertices are put
// into a slot, and the textures of its material into the first ones. The materials are given those numbers instead of places in a table.
#include "SceneObjects.h"
#include <atomic>
#include <vector>

// Depth and stencil as the game sets them, made once each.
struct cMetalDepthStates {
    id<MTLDepthStencilState> Get(id<MTLDevice> card, const sDrawState &state);
    void Clear() { m_states.clear(); }

private:
    struct sMade { int key[10]; id<MTLDepthStencilState> state; };
    std::vector<sMade> m_states;
};
MTLBlendFactor GetMetalBlend(int factor);       // eBlendFactor
// `parts` ends with 0. nil = not accepted, which is logged
id<MTLLibrary> CompileMetal(id<MTLDevice> card, const char *const *parts);

// What the objects of a scene take on the graphics card. Both it and the processor reach all of it.
// An address is the number of a buffer, from 1 on, above the lowest 40 bits, and the place in it: it can be counted on from.
struct cMetalMemory {
    enum { OFFSET_BITS = 40, STREAM = 0x8000 };         // STREAM: added to the numbers of those that are for one picture

    void Start(id<MTLDevice> card) { m_card = card; }
    void Stop();
    int   Keep(const void *data, uint64_t size, sCardPart &part);
    void  Free(sCardPart &part);
    void  BeginPicture(uint64_t picture, uint64_t done);
    void *Take(uint64_t size, sCardPlace &place);
    id<MTLBuffer> GetBuffer(uint64_t number) const;     // nil = there is none
    id<MTLBuffer> Find(uint64_t address, NSUInteger &offset) const
    {
        offset = (NSUInteger)(address & (((uint64_t)1 << OFFSET_BITS) - 1));
        return GetBuffer(address >> OFFSET_BITS);
    }
    const void *Read(uint64_t address) const;           // 0 = there is nothing
    uint64_t GetTaken(int stream) const;

private:
    struct sRange { uint64_t offset, size; };
    struct sKeptBlock { id<MTLBuffer> buffer; std::vector<sRange> free; };      // in their order, never two that touch each other
    struct sStreamBlock { id<MTLBuffer> buffer; uint64_t used, picture; };

    id<MTLDevice> m_card;
    std::vector<sKeptBlock>   m_kept;
    std::vector<sStreamBlock> m_stream;
    uint64_t m_picture = 0;
};

struct cMetalObjects : cSceneObjects {
    enum { SLOT_SHADOWS = 4, SLOT_ICE = 5, SLOT_SOLID = 6, SLOT_FREE = 7, SLOT_SKY = 1 };          // for cSceneObjects::Add and sWorldViews. SLOT_SKY is one of the cubes
    enum { LOW = 1, MIDDLE = 2 };                                   // the level of the picture, as in ModernLooks.h
    // What the world needs besides its own pass
    struct sOptions { int level, occlusion, steady; };
    // The cameras that show a world, in their order in sWorldViews, and the same in pixels of half the size
    struct sCameraAreas { const sWorldViews &world; const cSystemVector<cRect> &whole, &half; const cSystemVector<sLiquidView> &liquids; };

    // `images`: by the number of the texture, `white` and `whiteCube` are two of them. `samplers`: down * 3 + right
    int  Start(id<MTLDevice> card, const id<MTLTexture> __strong *images, int white, int whiteCube, const id<MTLSamplerState> __strong *samplers,
               cMetalDepthStates &states, MTLPixelFormat shown, MTLPixelFormat depth, const sOptions &options);          // 0 = failed
    void Stop();
    int  Resize(int width, int height, int shadowWidth, int shadowHeight);          // 0 = there is no memory left
    void BeginPicture(uint64_t picture, uint64_t done);     // the first time that something is done for it
    static float MeasureSpeed(id<MTLDevice> card, id<MTLCommandQueue> queue, id<MTLSamplerState> sampler, int width, int height);      // as in SpeedTest.h
    float GetPreparedPart() const;
    void WaitForPrepared(float seconds) const;              // until all pipelines that are known from the start on are made, but no longer than that
    void NoteAdded();                                       // after each Add
    // All of it into `shown` and `depth`, which has the same size. `views`: where it shows a world. `step`, `fixedAt`: see exposure.comp
    void DrawPicture(id<MTLCommandBuffer> commands, id<MTLTexture> shown, id<MTLTexture> depth, const cSystemVector<cRect> &views, const float (&clearColour)[4],
                     float step, float fixedAt, int ice, int sky, const sCameraAreas &cameras);          // `ice` and `sky`: numbers of textures, -1 = none
    void TellMemory() const;

protected:
    int      Keep(const void *data, uint64_t size, sCardPart &part) override { return m_memory.Keep(data, size, part); }
    void     Free(sCardPart &part) override { m_memory.Free(part); }
    uint64_t GetBuffer(const sCardPart &part) const override { return (uint64_t)part.block + 1; }
    uint64_t GetAddress(const sCardPart &part) const override { return ((uint64_t)part.block + 1) << cMetalMemory::OFFSET_BITS | part.offset; }
    void     BeginPicture(int) override {}
    void    *Take(uint64_t size, uint64_t, sCardPlace &place) override { return m_memory.Take(size, place); }
    int      GetPicture(int number, int cube) const override;
    int      GetWhite() const override { return m_white; }
    uint64_t FinishRays(cRayScene &) override { return 0; }
    void     FitMaterials(cSystemVector<sCardMaterial> &materials) override;

private:
    enum { NUM_PICTURES = 8, NUM_CUBES = 2, NUM_FIXED_SAMPLERS = 9, NUM_OWN_SAMPLERS = 2, NUM_THREADS = 2, NUM_SHADOW_PIPELINES = 2 };
    enum eShader { OBJECT_VERTEX, OBJECT_PIXEL, GROUND_VERTEX, GROUND_PIXEL, OBJECT_DEPTH, GROUND_DEPTH, SHADOW_VERTEX, SHADOW_PIXEL, SCREEN_VERTEX, FINISH_PIXEL,
                   MEASURE, MOVED_VERTEX, MOVED_PIXEL, OCCLUSION_PIXEL, SMOOTH_PIXEL, STEADY_PIXEL, NUM_SHADERS };
    enum { NOT_MADE, IN_WORK, MADE };
    struct sPipeline {
        sLook look;
        id<MTLRenderPipelineState> pipeline;
        std::atomic<int> state { NOT_MADE };

        sPipeline() : look(), pipeline(nil) {}
    };
    struct sTextures { int pictures[4], cube, samplers[2]; };       // of one material, -1 = it needs none there
    struct sTextureSet { uint64_t materials; size_t first; };       // for which table, and where its first one is in m_fitted
    // What the commands have so far. A new pass knows nothing.
    struct sBound {
        __unsafe_unretained id<MTLRenderPipelineState> pipeline;
        __unsafe_unretained id<MTLTexture> pictures[NUM_PICTURES], cubes[NUM_CUBES];
        __unsafe_unretained id<MTLBuffer> points;
        int        samplers[NUM_OWN_SAMPLERS];
        NSUInteger pointsPlace;
        sTables    tables;
        sDrawState state;
        cRect      area;
        bool       hasTables, hasState, hasArea;

        sBound() : pipeline(nil), pictures(), cubes(), points(nil), samplers{ -1, -1 }, pointsPlace(0), tables(), state(), area(0, 0, 0, 0), hasTables(false), hasState(false), hasArea(false) {}
    };

    int  MakeShaders();
    void Prepare();
    static void PrepareThread(void *objects);
    void MakePrepared(sPipeline &pipeline) const;
    id<MTLFunction> Specialise(eShader shader, MTLFunctionConstantValues *values) const;
    id<MTLRenderPipelineState> MakePipeline(const sLook &look) const;
    id<MTLRenderPipelineState> MakeShadowPipeline(int holes) const;
    id<MTLRenderPipelineState> MakeScreenPipeline(eShader pixels, MTLPixelFormat to, MTLPixelFormat depth) const;      // for a pass over a whole image
    id<MTLRenderPipelineState> GetPipeline(const sLook &look);

    void BeginPass(unsigned clear, const float (&colour)[4]);
    void EndPass();
    void DrawShadows();
    void DrawObjects(int over, unsigned clear, const float (&first)[4]);
    void DrawStep(const sStep &step, eKind kind);
    enum eNeed { ONLY_POINTS, NEED_PICTURES, NEED_OLD_POINTS };
    void DrawCommands(const sTables &tables, uint64_t order, const sCardPlace &commands, uint32_t count, MTLPrimitiveType shape, bool isLong, eNeed need);
    void DrawSome(eKind kind);          // SMALL_DEPTH or MOVEMENT of what has it
    void DrawArea(const cRect &area);   // the whole image, cut off there
    void DrawOcclusion(const sCameraAreas &cameras);
    void DrawSteady(const sCameraAreas &cameras);
    void MeasureLight(const cSystemVector<cRect> &views, float step, float fixedAt);
    void FinishLight(const cSystemVector<cRect> &views, const cSystemVector<sLiquidView> &liquids);
    void BindWorldPictures();
    void BindTables(const sTables &tables, uint32_t tile);
    void BindTable(uint64_t address, NSUInteger slot);
    void BindPicture(NSUInteger slot, int cube, id<MTLTexture> picture);
    void SetState(const sDrawState &state);

    id<MTLDevice>     m_card;
    cMetalMemory      m_memory;
    const id<MTLTexture> __strong *m_images = 0;
    const id<MTLSamplerState> __strong *m_samplers = 0;
    int               m_white = 0, m_whiteCube = 0;
    cMetalDepthStates *m_states = 0;
    MTLPixelFormat    m_shownFormat = MTLPixelFormatInvalid, m_depthFormat = MTLPixelFormatInvalid;
    id<MTLLibrary>    m_shaders[NUM_SHADERS];
    id<MTLRenderPipelineState>  m_finish, m_shadowPipelines[NUM_SHADOW_PIPELINES];
    id<MTLRenderPipelineState>  m_enclose, m_smooth, m_stay;        // occlusion.frag, smooth.frag, steady.frag
    id<MTLComputePipelineState> m_measure;
    id<MTLSamplerState>         m_compare;                                  // for the map of shadows
    id<MTLDepthStencilState>    m_shadowState, m_noDepth, m_sameDepth;      // the last: exactly what is there
    std::vector<sPipeline>      m_prepared;         // known from the start on
    std::vector<sPipeline *>    m_others;           // the rest
    std::atomic<size_t>         m_nextPrepared { 0 };
    std::atomic<int>            m_stopThreads { 0 };
    struct cPlatformThread     *m_threads[NUM_THREADS] = {};
    sOptions          m_options = { LOW, 0, 0 };
    id<MTLTexture>    m_light, m_shadowMap;
    id<MTLTexture>    m_solid, m_raw, m_free;       // half the size: the depth of what is solid, how free each place is, and that without its pattern
    id<MTLTexture>    m_moved, m_steady, m_last;    // what moves itself, the light with steady edges, and that of the picture before
    id<MTLBuffer>     m_exposures;                  // exposure.glsl
    id<MTLBuffer>     m_nothing;                    // for tables that are empty: one of each has room in it
    int               m_width = 0, m_height = 0;
    std::vector<sTextures>   m_fitted;
    std::vector<sTextureSet> m_sets;
    size_t            m_firstFitted = 0;

    // While DrawPicture works
    id<MTLCommandBuffer>        m_commands;
    id<MTLRenderCommandEncoder> m_drawing;
    __unsafe_unretained id<MTLTexture> m_to, m_toDepth, m_ice, m_sky, m_seen;     // m_seen: the finished light
    sBound            m_bound;
};

#endif // LR2_METALOBJECTS_H
