// ModernRenderer.cpp -- the renderer with modern light and materials ("/renderer modern"), docs/renderers/RASTER.md. Port only.
// It draws each picture from its scene, when that is complete. So far with the materials and the light of 2001.
#include "Camera.h"      // g_screenSize
#include "CmdLine.h"
#include "PortOptions.h"
#include "Log.h"
#include "DebugHandling.h"
#include "Fsr.h"
#include "IcePattern.h"
#include "MaterialRules.h"
#include "MovieFile.h"
#include "PlatformTime.h"
#include "PlatformWindow.h"
#include "LightProbes.h"
#include "SoftRays.h"
#include "Reference.h"
#include "RenderBackends.h"
#include "ShaderRenderer.h"
#include "SkyLight.h"
#include "SpeedTest.h"
#include "GameControl.h"
#include "StateHash.h"
#include "SubFrame.h"
#include "Times.h"
#include "VulkanComputePass.h"
#include "VulkanGraph.h"
#include "VulkanMemory.h"
#include "VulkanObjects.h"
#include "VulkanScreen.h"
#include "VulkanScreenPass.h"
#include "VulkanTextures.h"
#include "shaders/PassShaders.h"
#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { HIT_SIZE = 16 };                 // sHit in hit.glsl

struct sGlowValues {                    // glow.frag
    sScreenRays  rays;
    sPixelPlaces places;
    float        lamp[3], range, light[3], direction[3], cone[3];
    uint32_t     depth, turn;
};
static_assert(sizeof(sGlowValues) == 120, "as in the shader, and no card has to take more than 128");

struct cModernRenderer : cShaderRenderer {
    // `followsRays`: the path tracer. What it does not know yet is drawn.
    explicit cModernRenderer(int followsRays)
        : m_followsRays(followsRays), m_window(m_device), m_sender(m_device, 1), m_textureTable(m_device, m_sender), m_objects(m_device, m_sender, m_textureTable),
          m_graph(m_device), m_finish(m_device), m_output(m_device), m_enclose(m_device), m_smooth(m_device), m_stay(m_device), m_beams(m_device), m_shine(m_device), m_glow(m_device), m_dim(m_device), m_spread(m_device), m_fastest(m_device), m_motion(m_device), m_focus(m_device), m_tiles(-1), m_tilesPlace(-1), m_tileSize(1), m_clearPlace(-1), m_enlarge(m_device), m_fsr(m_device), m_usesFsr(0), m_part(1.0f), m_rays(m_device), m_softRays(m_device, m_sender), m_checkRays(m_device), m_numChecked(0), m_findHits(m_device), m_showHits(m_device), m_hitMemory(m_device, 1 << 20, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT),
          m_reference(m_device), m_probes(m_device), m_newProbes(1), m_sceneSum(0), m_placesSum(0), m_samePlaces(0), m_sameScenes(0), m_showsPaths(0), m_hidesOver(0), m_isSaved(0), m_textureChanges(0),
          m_measure(m_device), m_lavaNumber(~0u), m_sunWay(), m_sunLight(), m_beamsMap(-1), m_beamsPlace(-1), m_newWorld(1), m_measured(0), m_begun(0), m_light(-1), m_depth(-1), m_shown(-1), m_isHdr(0), m_showsPlain(0), m_shownPlace(-1), m_still(-1), m_sent(-1), m_white(203.0f), m_peak(1.0f), m_shadowMap(-1), m_lightPlace(-1), m_shadowPlace(-1), m_solid(-1), m_raw(-1), m_free(-1), m_rawPlace(-1), m_moved(-1), m_steady(-1), m_last(-1), m_large(-1), m_depthPlace(-1), m_movedPlace(-1), m_lightNowPlace(-1), m_lastPlace(-1), m_smallPlace(-1), m_hasLast(0), m_numPictures(0), m_rainBegan(0), m_worldViews{ -1, -1, -1, -1, 0.0f, 0, 0, -1, 0, 0.0f, 0, {}, {}, 0, {}, {}, {}, {} }, m_skyLight(cSkyLight::Nothing()), m_shadowSize(0), m_smallVersion(0), m_sentTerrain(0), m_worldCamera(0), m_width(0), m_height(0), m_clearColour(), m_drawn(0), m_restarts(0), m_goodPictures(0), m_restartTime(0), m_testedLevel(-1), m_makesAnew(0)
    {
    }

    void Shutdown() override;
    int  SetLoadingState(int state) override;
    int  DisplayBackSurface() override;
    int  ReadTexture(int texture, int side, int level, unsigned char *pixels) override;

protected:
    int  OpenOutput() override;
    int  CanLoseTextures() const override { return 1; }
    int  ResizeOutput() override;
    void GetScreen(int &width, int &height, int &roomWidth, int &roomHeight) const override { GetWindowScreen(width, height, roomWidth, roomHeight); }
    void ClearPicture(unsigned int what, const float (&colour)[4]) override;
    unsigned char *ReadPicture(unsigned char *pixels, int &pitch) override;
    int  MostTextureSize(int sides) const override;
    int  CanDrawScene() const override { return 1; }
    int  NeedsWholeScene() const override { return 1; }
    int  DrawWholeScene(const cScene &scene) override;

    void MakeTexture(cCardTexture &texture) override;
    void WaitForTurn() override { m_window.WaitForTurn(); }
    void DeleteTexture(cCardTexture &texture) override { m_textureTable.Delete(texture.m_number, m_window.Number()); }
    void SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels) override;
    void CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level) override;

    sMatrix4 ToCard(const sMatrix4 &toClipSpace) const override;

    void SendTerrainPoints(const sTerrainPoint *points, int count) override
    {
        if (Commands() != VK_NULL_HANDLE)
            m_objects.SetTerrain(points, count);
        m_sentTerrain = 0;              // its triangles went with the old points
    }
    int  BeginMovie(int width, int height) override;
    void ShowMoviePicture(const sMoviePicture &picture) override;
    void EndMovie() override;

    // DrawWholeScene takes their place.
    void DrawTerrainStrips(const unsigned int *, int, const sTerrainStrip *, int) override {}
    void DrawVolume(const void *, int, const sMatrix4 &) override {}
    void UseTexture(unsigned int, const cCardTexture *, int, int) override {}
    void DrawFlat(const sFlatVertex *, int, const sMatrix4 &) override {}
    void DrawModel(const sModelPoints &, const sModelDraw &) override {}

private:
    // "/quality low", "middle", "high" or "highest": how much the picture may cost. What single options say comes first. RASTER.md E3 has what each part costs.
    enum eLevel { LEVEL_LOW, LEVEL_MIDDLE, LEVEL_HIGH, LEVEL_HIGHEST, NUM_LEVELS };
    static int WantedLevel();           // -1 = nobody said
    // Without a wish what the test has found, or, if there was none: for a card of its own highest if it can follow rays, else high, and low for a part of the processor
    int  GetLevel() const
    {
        return WantedLevel() >= 0 ? WantedLevel() : m_testedLevel >= 0 ? m_testedLevel : m_device.m_properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? LEVEL_LOW : m_device.m_hasRays ? LEVEL_HIGHEST : LEVEL_HIGH;
    }
    int  IsFine() const { return GetLevel() >= LEVEL_HIGH; }          // soft and large shadows, light of the lava, all effects
    // What needs both the occlusion and the picture before
    int  HasNearLight() const { return HasOcclusion() && HasSteady() && (IsFine() || (CmdLine_HasArg("/occlusion") && CmdLine_HasArg("/antialias"))); }
    // It costs a chip in the processor a sixth of the picture.
    int  HasOcclusion() const { return !m_followsRays && !CmdLine_HasArg("/noocclusion") && (GetLevel() >= LEVEL_MIDDLE || CmdLine_HasArg("/occlusion")); }
    // A third of the picture there.
    int  HasSteady() const { return !m_followsRays && !CmdLine_HasArg("/noantialias") && !ChecksRays() && (GetLevel() >= LEVEL_MIDDLE || CmdLine_HasArg("/antialias") || HasFsr() || PortOption_Get(OPTION_MOTION_BLUR) || PortOption_Get(OPTION_DEPTH_OF_FIELD)); }
    // "/fsr": FSR 3.1 makes smooth edges and all the pixels of the screen, also with "/upscale", instead of steady.frag and enlarge.frag. It flickers less, but
    // costs more than it saves as long as the world is drawn so fast.
    int  WantsFsr() const { return !m_followsRays && PortOption_Get(OPTION_FSR) && !CmdLine_HasArg("/noantialias") && !ChecksRays(); }
    int  HasFsr() const { return WantsFsr() && cFsr::CanUse(m_device); }
    // "/rays": the structures for rays are made, though nothing follows any yet. "/checkrays": some do, and are compared with what was drawn.
    static int ChecksRays() { return CmdLine_HasArg("/checkrays"); }
    // "/probes": the light from everywhere is found with rays, by points that stand in the world
    int  WantsProbes() const { return !m_followsRays && !CmdLine_HasArg("/surfaces") && !CmdLine_HasArg("/noprobes") && (GetLevel() == LEVEL_HIGHEST || CmdLine_HasArg("/probes")); }
    int  HasProbes() const { return WantsProbes(); }
    // Without the help of the graphics card, or with "/softrays", the rays of the probes go through trees of our own
    int  HasSoftRays() const { return !m_device.m_hasRays && !m_followsRays && (WantsProbes() || ChecksRays()); }
    // So many times fewer probes look around in each picture. With trees of our own rays are dear, and a quarter of them is nearly as good
    int  GetSlowerProbes() const { return CmdLine_HasArg("/slowprobes") ? CmdLine_GetArgInt("/slowprobes") : HasSoftRays() && !CmdLine_HasArg("/probes") ? 4 : 1; }
    int  HalvesProbes() const { return HasProbes() && !CmdLine_HasArg("/wholeprobes"); }
    int  HasSmallDepth() const { return HasOcclusion() || HalvesProbes(); }
    int  WantsRays() const { return WantsProbes() || m_followsRays || CmdLine_HasArg("/rays") || ChecksRays() || WantsRayMirrors(); }
    // "/surfaces N", see surfaces.glsl. The path tracer knows nothing else yet.
    int  Shown() const { return CmdLine_HasArg("/surfaces") ? CmdLine_GetArgInt("/surfaces") : m_followsRays && !WantsReference() ? 4 : 0; }
    // "/reference N": N paths for each pixel, however long that takes. As long as nothing moves, each picture adds as many.
    int  CanReference() const { return m_followsRays && !CmdLine_HasArg("/surfaces"); }
    // While nothing moves, as in the pause, there is time for many paths of light. They are shown once they look better than the first hits.
    enum { STANDS_STILL = 8, FEWEST_SHOWN = 16, ENOUGH_FOR_PHOTO = 512 };
    int  StandsStill() const { return m_reference.IsOn() && !WantsReference() && m_sameScenes >= STANDS_STILL; }
    int  ChangesInPlace() const { return m_samePlaces > STANDS_STILL && m_sameScenes == 0; }        // like water: the light never gets the time
    int  IsPhotoReady() const override { return !m_reference.IsOn() || WantsReference() || m_samePlaces == 0 || ChangesInPlace() || m_reference.GetNumber() >= ENOUGH_FOR_PHOTO; }
    int  WantsReference() const { return m_followsRays && CmdLine_HasArg("/reference") && !CmdLine_HasArg("/surfaces"); }
    void FindLamps(const cScene &scene);
    void AddOwnLamps(cScene &scene) override;       // lava shines on what is around it
    void FindLava();
    void FollowPaths();
    // The light one thing throws onto the next, which is taken from the picture before.
    int  HasBounces() const { return HasNearLight() && !CmdLine_HasArg("/nobounces"); }
    // What is smooth mirrors its surroundings: what the picture before shows of them, else the sky.
    int  HasMirrors() const { return HasNearLight() && !CmdLine_HasArg("/noreflections"); }
    // The sun shines through the haze, and what throws a shadow does so there as well.
    int  HasBeams() const { return HasNearLight() && !CmdLine_HasArg("/nobeams"); }
    // What shines glows around itself.
    // As the lens of a camera shows it. Both need to know how deep the picture is, and what has moved.
    int  HasMotionBlur() const { return HasSteady() && !Shown() && PortOption_Get(OPTION_MOTION_BLUR); }
    int  HasFocus() const { return HasSteady() && !Shown() && PortOption_Get(OPTION_DEPTH_OF_FIELD); }
    int  HasBloom() const { return !m_followsRays && !Shown() && !CmdLine_HasArg("/nobloom") && (IsFine() || CmdLine_HasArg("/bloom")); }
    // "/rayreflections": and rays find what that picture does not show, if the card can.
    int  WantsRayMirrors() const { return !m_followsRays && PortOption_Get(OPTION_RAY_REFLECTIONS) && !CmdLine_HasArg("/noreflections"); }
    int  IsRaining() const;             // is there rain in this level?
    int  FindSkyCube() const;           // in the table of cubes. -1 = there is none
    // "/upscale quality": the world is drawn with fewer pixels than the screen has, so many of them each way. 1 = with all
    float GetWantedPart() const;
    // Only a picture that shows a world: menus and the car builder stay sharp.
    float GetPart() const { return m_views.empty() ? 1.0f : m_part; }
    int  DrawnWidth() const { return GetDrawnArea(cRect(0, 0, m_width, m_height), GetPart()).w; }
    int  DrawnHeight() const { return GetDrawnArea(cRect(0, 0, m_width, m_height), GetPart()).h; }
    unsigned CountPlaces() const { return (unsigned)lroundf(8.0f / (GetPart() * GetPart())); }      // eight for each pixel of the screen, see FindPixelPlace
    int  StartOutput();         // all but the window. 0 = failed
    void StopOutput();
    int  MakePicture(int width, int height);        // nothing may be in use by the graphics card any more. 0 = failed
    void DrawPicture(VkCommandBuffer commands);     // m_shown can be copied then, or with HDR m_sent and m_still
    void FindBrightness();                          // of the screen
    void DrawOutput(VkCommandBuffer commands);
    int  WriteOutput(const char *name);             // m_sent as it is, for tests
    void DrawSunShadows(VkCommandBuffer commands);
    void DrawWorld(VkCommandBuffer commands);
    void PlaceSunShadows(const cScene &scene);
    int  GetLamp() const;               // one that throws shadows in this picture, in cScene::m_allLights. -1 = none
    void PlaceLampShadows(const cScene &scene, const sSceneCamera &camera, sCameraShadows &shadows);
    void FindViews(const cScene &scene);
    void FindWorldViews(const cScene &scene);
    void ClearViews();
    void DrawMoved(VkCommandBuffer commands);
    void DrawSteady(VkCommandBuffer commands);
    void Enlarge(VkCommandBuffer commands);
    void FindFsrViews();                // those that FSR draws. None if it has no memory: then all is just enlarged
    void DrawFsr(VkCommandBuffer commands);
    void CheckRays(VkCommandBuffer commands);
    void TellRays() const;
    void TellMemory() const;            // for "/times"
    void FindHits(VkCommandBuffer commands);
    void ShowHits(VkCommandBuffer commands);
    sRayValues GetRayValues(size_t view) const;
    sMatrix4 GetToPicture(const sSceneCamera &camera);
    void DrawSolid(VkCommandBuffer commands);
    void DrawOcclusion(VkCommandBuffer commands, int smooth);
    void DrawBeams(VkCommandBuffer commands);
    void AddBeams(VkCommandBuffer commands);
    void FindGlows(const cScene &scene);            // lamps in the haze
    void AddGlows(VkCommandBuffer commands);
    void DrawBloom(VkCommandBuffer commands, size_t to, int isLarger);
    void DrawLens(VkCommandBuffer commands, int number);        // of m_lenses. -1 = m_fastest
    sSkyLight FindSky(const cScene &scene);
    void FindSurfaces(const cScene &scene);
    void MakeIcePattern();              // for sWorldViews::ice
    cIcePattern       m_icePattern;
    void MeasureLight(VkCommandBuffer commands);
    void FinishLight(VkCommandBuffer commands);
    void DrawOver(VkCommandBuffer commands);        // what lies over the finished picture
    void CopyWhole(VkCommandBuffer commands, int from, int to);
    void Restart();
    void TestLevel();           // once for each graphics card and size of the picture
    int  MakeAnew();            // the whole output, as after a loss of the graphics card. 0 = failed
    int  CanUseOption(int option) const override;
    void UseOptions(unsigned changed) override;
    VkCommandBuffer Commands();         // for the picture that is being drawn. VK_NULL_HANDLE if the graphics card is lost
    int  Finish();                      // sends all and waits until it is done. 0 = failed
    float GetPeak() const { return m_isHdr && !m_showsPlain ? m_peak : 1.0f; }
    int  ReadImage(VkImage image, int side, int level, int width, int height, unsigned char *pixels, size_t pixelSize = 4);     // in TRANSFER_SRC_OPTIMAL. The same

    const int      m_followsRays;
    cVulkanDevice  m_device;
    cVulkanScreen  m_window;
    cVulkanSender  m_sender;
    cVulkanTextures m_textureTable;
    cVulkanObjects m_objects;
    cVulkanGraph   m_graph;
    cVulkanScreenPass m_finish;         // from light to m_shown
    cVulkanScreenPass m_output;         // from m_shown to m_sent
    cVulkanScreenPass m_enclose, m_smooth;      // how free each place is, see sWorldViews
    cVulkanScreenPass m_stay;           // smooth edges from many pictures (steady.frag)
    cVulkanScreenPass m_beams, m_shine; // sunlight in the haze, and how it gets into the picture
    cVulkanScreenPass m_glow;           // light of a lamp in the haze
    cVulkanScreenPass m_dim, m_spread;  // what shines, half as large, and added to the next larger picture again (bloom.frag)
    cVulkanScreenPass m_fastest, m_motion, m_focus;     // the fastest in each tile of the picture, what moves gets smeared, what is far away gets soft
    struct sLens { cVulkanScreenPass *pass; int image, place; };
    std::vector<sLens> m_lenses;        // those that are used, in their order
    int               m_tiles, m_tilesPlace, m_tileSize;   // the image of m_fastest, and so many drawn pixels each way are one of it
    int               m_clearPlace;     // of what the first of them reads
    cVulkanScreenPass m_enlarge;        // from the pixels that were drawn to those of the screen
    cFsr              m_fsr;            // or both at once
    int               m_usesFsr;        // HasFsr, for this size of the picture
    std::vector<cFsr::sView> m_fsrViews;
    float             m_part;           // GetWantedPart
    cVulkanRays       m_rays;           // only with cVulkanDevice::m_hasRays
    cSoftRays         m_softRays;       // only with HasSoftRays
    cVulkanComputePass m_checkRays;
    int                m_numChecked;    // pictures
    cVulkanComputePass m_findHits;
    cVulkanScreenPass  m_showHits;
    cVulkanMemory      m_hitMemory;
    cReference         m_reference;
    cLightProbes   m_probes;
    int            m_newProbes;         // it is another world
    std::vector<cReference::sLamp> m_lamps;      // for paths of light: the sun and all lamps
    uint64_t           m_sceneSum;      // cScene::GetSum
    uint64_t           m_placesSum;     // cScene::GetPlacesSum
    int                m_samePlaces;    // as m_sameScenes, but only by m_placesSum
    int                m_sameScenes;    // so many pictures in a row look the same as the one before
    int                m_showsPaths;    // this picture shows m_reference, and not only what the first rays hit
    int                m_hidesOver;     // this picture becomes a photo without menu and display
    int                m_isSaved;       // this picture is one of "/pictures", so it gets all paths. The others only one then, to get there soon
    unsigned           m_textureChanges;        // what is in the textures counts as well
    sVulkanPart        m_hits;          // what the first ray of each pixel has met, sHit in hit.glsl
    sVulkanMapped      m_rayCounts;     // what it has found, see raycheck.comp
    struct sEye { float place[3]; };
    cSystemVector<sEye> m_eyes;         // for each of m_worldViews.rays
    cVulkanComputePass m_measure;       // how bright it is
    sVulkanMapped  m_exposures;         // exposure.glsl
    cMaterialRules m_rules;
    cSystemVector<sLightSettings> m_lava;       // lamps in its place
    unsigned       m_lavaNumber;        // cMemoryVertexBuffer::s_waters that they belong to
    cSystemVector<sSurface> m_surfaces; // for each texture,
    cSystemVector<char> m_knownSurfaces;        // and if its name has been looked up
    std::vector<VkRect2D> m_views;      // where the picture shows a world, one for each player
    cSystemVector<int> m_firstTiles;    // sCameraShadows::first for each of m_worldViews.rays
    float          m_sunWay[3], m_sunLight[3];  // to the sun, and its light
    int            m_beamsMap, m_beamsPlace;    // the image of m_beams, and where it is in the table
    struct sGlow { VkRect2D area; sGlowValues values; };
    std::vector<sGlow> m_glows;         // lamps in the haze, where they are on the picture
    struct sBloom { int image, place, width, height; };
    std::vector<sBloom> m_bloom;        // each half as large as the one before, the first half as large as the picture. place: in the table of textures
    int            m_newWorld;          // it need not get used to the light slowly
    unsigned int   m_measured;          // the time of that
    uint64_t       m_begun;             // the number of the picture that Commands was last called for
    int            m_light, m_depth;    // its images: the light that reaches the camera, and how far away it comes from
    int            m_shown;             // the finished picture
    // With a window for HDR: m_shown has half floats and may be brighter than white, m_sent is what the window gets, and m_still what photos are made of, as without HDR.
    int            m_isHdr;
    int            m_showsPlain;        // this picture is for m_still, so nothing is brighter than white
    int            m_shownPlace;        // of m_shown in the table of textures
    int            m_still, m_sent;
    float          m_white, m_peak;     // PlatformWindowHdr
    int            m_shadowMap;         // what the sun sees
    int            m_lightPlace, m_shadowPlace;         // of the light and of m_shadowMap in the table of textures
    int            m_solid, m_raw, m_free;      // of half the size: the depth of what is solid, how free it is, and the same smoothed
    int            m_rawPlace;
    int            m_moved;             // what has moved itself, and to where
    int            m_steady, m_last;    // the light with smooth edges, and the same of the picture before. They change places with every picture. With FSR
                                        // there is no m_steady, and m_last is m_light of the picture before
    int            m_large;             // the light in the size of the screen. -1 = it is drawn in that
    int            m_depthPlace, m_movedPlace, m_lightNowPlace, m_lastPlace;    // of m_depth, m_moved, m_light and m_last. m_lightPlace is that of m_steady
    int            m_smallPlace;        // of what is enlarged: m_lightPlace is that of m_large then. With FSR it is m_lightNowPlace
    int            m_hasLast;           // there is a view of a world in m_last
    unsigned int   m_numPictures;       // with such a view
    unsigned       m_rainBegan;         // gStepNumber then
    sWorldViews    m_worldViews;         // for each of its rays
    cSystemVector<VkRect2D> m_steadyViews;              // the part of the picture, as it is drawn,
    cSystemVector<VkRect2D> m_seenViews;                // and on the screen
    cSystemVector<VkRect2D> m_enclosedViews;            // the part of the small picture
    sSkyLight      m_skyLight;          // the last one, for "/checkvulkan"
    int            m_shadowSize;        // pixels of m_shadowMap each way
    cSunShadows    m_sun;               // of this picture
    struct sSmall { unsigned version; unsigned char pixels[cSkyLight::SMALL * cSkyLight::SMALL * 4]; };
    cSystemVector<sSmall> m_small;      // each texture in this size. version: 0 = not known, else another number each time
    unsigned       m_smallVersion;
    // What the light of the sky depends on. It is only worked out again if any of it is different.
    struct sSkyPart {
        cMemoryVertexBuffer    *points;
        cMemoryPrimitiveBuffer *order;
        unsigned pointsRevision, orderRevision, pictureVersion;
        int      texture, count, coordinates;
        float    world[3][3];
    };
    static bool IsSamePart(const sSkyPart &a, const sSkyPart &b);
    cSystemVector<sSkyPart> m_skyParts, m_skyKnown;
    cSystemVector<sCameraShadows> m_cameraShadows;     // for each camera of the scene
    unsigned       m_sentTerrain;       // m_wholeRevision that the graphics card has
    const cCamera *m_worldCamera;       // that last showed ground. Only to compare it
    cCardTexture   m_movie;             // its picture
    std::vector<unsigned char> m_moviePixels;       // empty = there is no movie
    int            m_width, m_height;
    float          m_clearColour[4];
    cSystemVector<sMatrix4> m_toPicture, m_fromPixels;        // for each camera of the scene
    int            m_drawn;             // it is in m_shown, and has not been shown
    int            m_restarts;          // so many times without 100 pictures in between
    int            m_goodPictures;      // since the last one
    unsigned int   m_restartTime;
    int            m_testedLevel;       // -1 = there was no test
    int            m_makesAnew;         // other options were chosen in the menu
};

static const VkFormat LIGHT_FORMAT = VK_FORMAT_R16G16B16A16_SFLOAT, DEPTH_FORMAT = VK_FORMAT_D32_SFLOAT_S8_UINT,
                      SHOWN_FORMAT = VK_FORMAT_R8G8B8A8_UNORM, BEAMS_FORMAT = VK_FORMAT_R16_SFLOAT;
enum { MOVIE = cBasicRenderer::MAX_TEXTURES, ICE_PATTERN, NUM_TEXTURES };       // their numbers in the table of textures
enum { MAX_VIEWS = 4 };

struct sExposureValues {                // exposure.comp
    VkDeviceAddress exposures;
    uint32_t        light, camera;
    VkRect2D        area;
    float           step, fixedAt;
};
struct sOcclusionValues { sScreenRays rays; int32_t area[4]; sPixelPlaces places; uint32_t depths, raw, movements[2]; int32_t camera; uint32_t before; };     // rays.glsl
static_assert(sizeof(sOcclusionValues) == 100, "as in the shader");
struct sSteadyValues {                  // steady.frag
    VkDeviceAddress movements;
    int32_t         area[4], camera;
    uint32_t        light, depth, moved, before;
};
struct sBeamsValues {                   // beams.frag
    sScreenRays  rays;
    int32_t      area[4];
    sPixelPlaces places;
    uint32_t     depths, tiles[2];
    float        eye[3], toSun[3];
    uint32_t     map, first;
    float        thick;
    uint32_t     turn;
};
struct sShineValues { int32_t area[4]; float nearness[2], light[3]; uint32_t depth, depths, beams; };      // shine.frag
static_assert(sizeof(sBeamsValues) == 128 && sizeof(sShineValues) == 48, "as in the shaders, and no card has to take more");
struct sEnlargeValues { int32_t from[4], to[4]; uint32_t light; };      // enlarge.frag
struct sRayCheckValues {                // raycheck.comp
    VkDeviceAddress scene, counts;
    sScreenRays     rays;
    float           eye[3];
    int32_t         area[4];
    uint32_t        depths;
};
struct sFinishValues {                  // finish.frag
    VkDeviceAddress exposures;
    uint32_t        light;
    int32_t         camera;
    float           sharpness, glow;
    int32_t         area[4];
    uint32_t        bloom;
    float           peak;
};
struct sOutputValues {                  // output.frag
    uint32_t        picture;
    int32_t         kind;
    float           white, peak;
};
struct sLensValues {                    // lens.glsl
    VkDeviceAddress movements;
    int32_t         drawn[4], shown[4], camera, tile;
    uint32_t        light, depth, moved, fastest;
    float           nearness[2];
};
struct sBloomValues {                   // bloom.frag
    VkDeviceAddress exposures;
    int32_t         area[4];
    uint32_t        from;
    int32_t         camera;
};
static_assert(sizeof(sExposureValues) == 40 && sizeof(sFinishValues) == 48 && sizeof(sBloomValues) == 32 && sizeof(sLensValues) == 72, "as in the shaders");

// A light of the game as a part of what is white, linear. ToLight in light.glsl
static float ToLight(float seen)
{
    seen = std::min(std::max(seen, 0.0f), 1.5f);
    return seen * (seen * (seen * 0.305306011f + 0.682171111f) + 0.012522878f);
}

int cModernRenderer::OpenOutput()
{
    if (!OpenPictureWindow(DRAWING_VULKAN) || !StartOutput())
        return 0;
    FitWindowToPicture();
    ResetStates();
    EraseBackSurface(7);
    return 1;
}

static const float SPEED_TO_LOW = 1.1f;         // milliseconds of the low level for each of the test: 0.8 to 1.5 on four chips
static const float MOST_TIME = 16.7f;           // milliseconds for a picture: 60 in a second

// "Quality: automatic": how long each level would take on this graphics card, as the parts of the picture cost nearly the same compared to each other on all of
// them (RASTER.md E3). It is asked once and kept in settings.ini. Not in tests, whose pictures must not depend on the clock; "/speedtest" asks there as well, and again.
void cModernRenderer::TestLevel()
{
    const int isTest = CmdLine_HasArg("/fast") || CmdLine_HasArg("/between") || CmdLine_HasArg("/statehash") || CmdLine_HasArg("/pictures") || CmdLine_HasArg("/times");
    m_testedLevel = -1;
    if (m_followsRays || (!CmdLine_HasArg("/speedtest") && (isTest || WantedLevel() >= 0)))
        return;
    const VkPhysicalDeviceProperties &card = m_device.m_properties;
    const int width = g_screenSize->w, height = g_screenSize->h;
    unsigned about = 1;                 // another number here makes everybody ask again
    for (const unsigned part : { card.vendorID, card.deviceID, (unsigned)width, (unsigned)height })
        about = about * 16777619u + part;
    const int thisCard = (int)(about & 0x7fffffffu);
    int level, forCard;
    if (!CmdLine_HasArg("/speedtest") && cGameManager::ReadSetting("Rendering", "TestedFor", &forCard) && forCard == thisCard &&
        cGameManager::ReadSetting("Rendering", "TestedQuality", &level) && level >= 1 && level <= NUM_LEVELS) {
        m_testedLevel = level - 1;
        return;
    }
    const float time = MeasureSpeed(m_device, m_window, m_textureTable, width, height);
    if (time <= 0.0f)
        return;
    static const float costs[NUM_LEVELS] = { 1.0f, 1.55f, 2.75f, 4.2f };       // compared to low
    const float low = time * SPEED_TO_LOW;
    m_testedLevel = LEVEL_LOW;
    for (int i = LEVEL_MIDDLE; i < (m_device.m_hasRays ? NUM_LEVELS : LEVEL_HIGHEST); i++)
        if (low * costs[i] <= MOST_TIME)
            m_testedLevel = i;
    Log("The graphics card needs %.2f ms for the test at %d x %d, so the quality is %d of 4", (double)time, width, height, m_testedLevel + 1);
    if (!isTest) {
        cGameManager::WriteSetting("Rendering", "TestedQuality", m_testedLevel + 1);
        cGameManager::WriteSetting("Rendering", "TestedFor", thisCard);
    }
}

int cModernRenderer::StartOutput()
{
    // Whether the card can follow rays decides about the level, so they are asked for if nobody has chosen one
    if (!m_device.Start(VULKAN_MODERN, (WantsRays() || (WantedLevel() < 0 && !m_followsRays)) && (m_followsRays || !CmdLine_HasArg("/softrays"))))
        return 0;
    if (!m_window.Start(WaitsForScreen()))
        return 0;
    if (!m_sender.Start() || !m_textureTable.Start(NUM_TEXTURES)) {
        SetStartError("The graphics card has no memory left for Vulkan.");
        return 0;
    }
    TestLevel();
    if (!m_followsRays && !WantsRays())
        m_device.m_hasRays = 0;         // it can, but this level has no use for them
    if (m_followsRays && !m_device.m_hasRays) {
        SetStartError("The graphics card \"%s\" cannot follow rays.", m_device.m_properties.deviceName);
        return 0;
    }
    m_objects.ShowOnly(m_followsRays ? cVulkanObjects::NO_WORLD : Shown() == 4 ? cVulkanObjects::NO_COATS : Shown() ? cVulkanObjects::SOLID_ONLY : cVulkanObjects::EVERYTHING,
                       CmdLine_HasArg("/surfaces") ? Shown() : 0);           // menus are drawn as ever
    if (m_followsRays && (!m_findHits.Start(sHitsComputeCode, sizeof(sHitsComputeCode), m_textureTable.m_layout, sizeof(sRayValues)) ||
        !m_showHits.Start(sSurfacesFragmentCode, sizeof(sSurfacesFragmentCode), m_textureTable.m_layout, sizeof(sRayValues), LIGHT_FORMAT, { 0, 0, 0, 0, 0, 0, 0, 0, (uint32_t)Shown() }))) {
        SetStartError("Vulkan cannot use the shaders of the path tracer.");
        return 0;
    }
    if (CanReference() && !m_reference.Start(m_textureTable.m_layout, LIGHT_FORMAT)) {
        SetStartError("Vulkan cannot use the shaders of the path tracer.");
        return 0;
    }
    if (m_device.m_hasRays || HasSoftRays()) {
        const int soft = HasSoftRays();
        if ((!soft && !m_rays.Start()) || (ChecksRays() && (!m_checkRays.Start(soft ? sSoftRayCheckComputeCode : sRayCheckComputeCode, soft ? sizeof(sSoftRayCheckComputeCode) : sizeof(sRayCheckComputeCode), m_textureTable.m_layout, sizeof(sRayCheckValues)) ||
            !m_rayCounts.Make(m_device, 6 * sizeof(uint32_t), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, 0)))) {
            SetStartError("Vulkan cannot follow rays.");
            return 0;
        }
        if (ChecksRays())
            memset(m_rayCounts.data, 0, 6 * sizeof(uint32_t));
    }
    if (!m_device.m_hasRays && (WantsRayMirrors() || (WantsRays() && !HasSoftRays()))) {
        LogError("The graphics card \"%s\" cannot follow rays.", m_device.m_properties.deviceName);
    }
    if (WantsFsr() && !HasFsr())
        LogError("The graphics card \"%s\" cannot use FSR 3.1.", m_device.m_properties.deviceName);
    m_isHdr = m_window.Colours() != cVulkanScreen::COLOURS_PLAIN;
    if (PortOption_Get(OPTION_HDR) && !m_isHdr)
        LogError("The window cannot have HDR, so the picture is as without it.");
    const VkFormat shown = m_isHdr ? LIGHT_FORMAT : SHOWN_FORMAT;
    if (HasProbes() && !m_probes.Start(m_textureTable.m_layout, HasSoftRays(), GetSlowerProbes())) {
        SetStartError("The graphics card has no memory left for Vulkan.");
        return 0;
    }
    Log("Making the shaders of the modern renderer");
    const VkFormat free = HasBounces() ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8_UNORM;
    if (!m_objects.Start(LIGHT_FORMAT, DEPTH_FORMAT, shown, IsFine(), HasOcclusion(), HasSteady(), HasBounces(), HasMirrors(), m_device.m_hasRays ? static_cast<cRayScene *>(&m_rays) : HasSoftRays() ? &m_softRays : 0) ||
        !m_finish.Start(sFinishFragmentCode, sizeof(sFinishFragmentCode), m_textureTable.m_layout, sizeof(sFinishValues), shown) ||
        (m_isHdr && !m_output.Start(sOutputFragmentCode, sizeof(sOutputFragmentCode), m_textureTable.m_layout, sizeof(sOutputValues), LIGHT_FORMAT)) ||
        !m_enclose.Start(sOcclusionFragmentCode, sizeof(sOcclusionFragmentCode), m_textureTable.m_layout, sizeof(sOcclusionValues), free,
                         { 2, 4, HasBounces() ? 1u : 0u }) ||
        !m_smooth.Start(sSmoothFragmentCode, sizeof(sSmoothFragmentCode), m_textureTable.m_layout, sizeof(sOcclusionValues), free) ||
        !m_stay.Start(sSteadyFragmentCode, sizeof(sSteadyFragmentCode), m_textureTable.m_layout, sizeof(sSteadyValues), LIGHT_FORMAT) ||
        !m_enlarge.Start(sEnlargeFragmentCode, sizeof(sEnlargeFragmentCode), m_textureTable.m_layout, sizeof(sEnlargeValues), LIGHT_FORMAT, { IsFine() ? 0u : 1u }) ||
        (HasBeams() && (!m_beams.Start(sBeamsFragmentCode, sizeof(sBeamsFragmentCode), m_textureTable.m_layout, sizeof(sBeamsValues), BEAMS_FORMAT) ||
                        !m_shine.Start(sShineFragmentCode, sizeof(sShineFragmentCode), m_textureTable.m_layout, sizeof(sShineValues), LIGHT_FORMAT, {}, true) ||
                        !m_glow.Start(sGlowFragmentCode, sizeof(sGlowFragmentCode), m_textureTable.m_layout, sizeof(sGlowValues), LIGHT_FORMAT, {}, true))) ||
        (HasBloom() && (!m_dim.Start(sBloomFragmentCode, sizeof(sBloomFragmentCode), m_textureTable.m_layout, sizeof(sBloomValues), LIGHT_FORMAT, { 0 }) ||
                        !m_spread.Start(sBloomFragmentCode, sizeof(sBloomFragmentCode), m_textureTable.m_layout, sizeof(sBloomValues), LIGHT_FORMAT, { 1 }, true))) ||
        (HasMotionBlur() && (!m_fastest.Start(sFastestFragmentCode, sizeof(sFastestFragmentCode), m_textureTable.m_layout, sizeof(sLensValues), MOVEMENT_FORMAT) ||
                             !m_motion.Start(sMotionFragmentCode, sizeof(sMotionFragmentCode), m_textureTable.m_layout, sizeof(sLensValues), LIGHT_FORMAT, { IsFine() ? 16u : 8u }))) ||
        (HasFocus() && !m_focus.Start(sFocusFragmentCode, sizeof(sFocusFragmentCode), m_textureTable.m_layout, sizeof(sLensValues), LIGHT_FORMAT, { IsFine() ? 32u : 16u })) ||
        (HasFsr() && !m_fsr.Start(m_textureTable.m_layout)) ||
        !m_measure.Start(sExposureComputeCode, sizeof(sExposureComputeCode), m_textureTable.m_layout, sizeof(sExposureValues))) {
        SetStartError("Vulkan cannot use the shaders of the modern renderer.");
        return 0;
    }
    if (!m_exposures.Make(m_device, MAX_VIEWS * sizeof(float), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                          VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) {
        SetStartError("The graphics card has no memory left for Vulkan.");
        return 0;
    }
    memset(m_exposures.data, 0, MAX_VIEWS * sizeof(float));
    if (!MakePicture(g_screenSize->w, g_screenSize->h)) {
        SetStartError("Vulkan cannot draw a picture with %d x %d pixels.", g_screenSize->w, g_screenSize->h);
        return 0;
    }
    m_icePattern.Start();
    m_objects.SetPart(m_part);
    m_objects.Prepare((m_device.m_hasRays ? LEVEL_HIGHEST : std::min(GetLevel(), (int)LEVEL_HIGH)) + 1);
    Log("The modern renderer is ready.");
    return 1;
}

void cModernRenderer::StopOutput()
{
    m_window.Stop();                    // waits until the graphics card is done
    m_graph.Stop();
    m_width = m_height = m_drawn = 0;
    if (m_device.m_device != VK_NULL_HANDLE) {
        m_exposures.Delete(m_device);
        m_measure.Stop();
        m_finish.Stop();
        m_output.Stop();
        m_enclose.Stop();
        m_smooth.Stop();
        m_stay.Stop();
        m_enlarge.Stop();
        m_beams.Stop();
        m_shine.Stop();
        m_glow.Stop();
        m_dim.Stop();
        m_spread.Stop();
        m_fastest.Stop();
        m_motion.Stop();
        m_focus.Stop();
        m_fsr.Stop();
        m_checkRays.Stop();
        m_findHits.Stop();
        m_probes.Stop();
        m_showHits.Stop();
        m_hits = sVulkanPart();
        m_hitMemory.Stop();
        m_reference.Stop();
        m_rayCounts.Delete(m_device);
        m_objects.Stop();
        m_rays.Stop();
        m_softRays.Stop();
        m_textureTable.Stop();
        m_lightPlace = m_shadowPlace = m_rawPlace = m_worldViews.occlusion = m_worldViews.solid = m_worldViews.ice = -1;
        m_depthPlace = m_movedPlace = m_lightNowPlace = m_lastPlace = m_smallPlace = -1;
        m_beamsPlace = m_tilesPlace = m_clearPlace = m_shownPlace = -1;
        m_bloom.clear();
        m_lenses.clear();
        m_hasLast = 0;
        m_sentTerrain = 0;
        m_sender.Stop();
    }
    m_begun = 0;
    m_device.Stop();
}

void cModernRenderer::Shutdown()
{
    DeleteAllTextures();
    StopOutput();
    cShaderRenderer::Shutdown();
}

int cModernRenderer::ResizeOutput()
{
    FinishScene();
    FitWindowToPicture();
    if (g_screenSize->w == m_width && g_screenSize->h == m_height)
        return 1;
    return (Finish() && m_device.WaitIdle() && MakePicture(g_screenSize->w, g_screenSize->h)) || m_device.IsLost();      // Restart makes it as large
}

// The driver was restarted, the graphics card is gone or has no memory left: everything is made anew. The game goes on without a picture if that
// fails, and it is tried again a second later.
void cModernRenderer::Restart()
{
    if (m_goodPictures >= 100)
        m_restarts = 0;
    else if (m_restarts > 0 && PlatformMilliseconds() - m_restartTime < 1000)
        return;
    if (m_restarts == 10)
        Fatal("The graphics card does not work with Vulkan any more.");
    m_restarts++;
    Log("The graphics card was lost. Starting Vulkan again, try %d", m_restarts);
    m_goodPictures = 0;
    if (MakeAnew())
        LogError("Vulkan: started again");
    m_restartTime = PlatformMilliseconds();
}

int cModernRenderer::MakeAnew()
{
    const VkPhysicalDeviceProperties properties = m_device.m_properties;
    StopOutput();
    if (!StartOutput()) {
        StopOutput();
        m_device.m_properties = properties;     // MostTextureSize is asked all the same
        m_device.Check(VK_ERROR_DEVICE_LOST, "starting again");
        return 0;
    }
    SendTexturesAgain();
    if (!m_moviePixels.empty())
        MakeTexture(m_movie);           // the next picture of the movie fills it
    return 1;
}

int cModernRenderer::CanUseOption(int option) const
{
    switch (option) {
    case OPTION_VSYNC:
        return 1;
    case OPTION_HDR:
        return m_window.CanHdr();
    case OPTION_QUALITY:
    case OPTION_UPSCALING:
    case OPTION_MOTION_BLUR:
    case OPTION_DEPTH_OF_FIELD:
        return !m_followsRays;
    case OPTION_FSR:
        return !m_followsRays && cFsr::CanUse(m_device);
    case OPTION_RAY_REFLECTIONS:
        return HasMirrors() && m_device.m_abilities.rays;
    default:
        return 0;
    }
}

// Which images, shaders and structures there are depends on nearly each of them.
void cModernRenderer::UseOptions(unsigned changed)
{
    g_screenSize->vSync = PortOption_Get(OPTION_VSYNC);
    if (changed == 1u << OPTION_VSYNC)
        m_window.SetVSync(WaitsForScreen());
    else
        m_makesAnew = 1;
}

int cModernRenderer::MostTextureSize(int sides) const
{
    const VkPhysicalDeviceLimits &limits = m_device.m_properties.limits;
    return (int)(sides == 6 ? limits.maxImageDimensionCube : limits.maxImageDimension2D);
}

VkCommandBuffer cModernRenderer::Commands()
{
    const VkCommandBuffer commands = m_window.Commands();
    if (commands != VK_NULL_HANDLE && m_begun != m_window.Number()) {
        m_begun = m_window.Number();
        m_textureTable.DeleteOld(m_window.Done());
        m_objects.Begin(m_begun, m_window.Turn(), m_window.Done());
        if (m_device.m_hasRays)
            m_rays.Begin(m_begun, m_window.Turn(), m_window.Done());
        else
            m_softRays.Begin(m_begun, m_window.Done());
        m_probes.Begin(m_window.Turn());
    }
    return commands;
}

int cModernRenderer::Finish()
{
    const VkCommandBuffer commands = Commands();
    if (commands != VK_NULL_HANDLE && !m_objects.IsEmpty() && m_graph.IsMade())
        DrawPicture(commands);          // what it needs is only there until these commands are done
    m_sender.Send();
    return commands != VK_NULL_HANDLE && m_window.Finish();
}

// ---- textures

void cModernRenderer::MakeTexture(cCardTexture &texture)
{
    m_textureChanges++;
    if ((size_t)texture.m_number < m_knownSurfaces.size())
        m_knownSurfaces[(size_t)texture.m_number] = 0;
    m_textureTable.Make(texture.m_number, texture.m_width, texture.m_height, texture.m_mipLevels, texture.m_sides, m_window.Number(),
                        texture.m_number == MOVIE);
}

void cModernRenderer::SendTexture(cCardTexture &texture, int side, int level, const unsigned char *pixels)
{
    m_textureChanges++;
    const VkImage image = m_textureTable.GetImage(texture.m_number);
    const int width = texture.m_width >> level, height = texture.m_height >> level;
    if (side == 0 && texture.m_number >= 0 && texture.m_number < MAX_TEXTURES) {
        if (m_small.empty())
            m_small.resize(MAX_TEXTURES);
        sSmall &small = m_small[(size_t)texture.m_number];
        if (level == 0)
            small.version = 0;
        if (width == cSkyLight::SMALL && height == cSkyLight::SMALL) {
            memcpy(small.pixels, pixels, sizeof(small.pixels));
            small.version = ++m_smallVersion;
        }
    }
    if (image != VK_NULL_HANDLE)
        m_sender.SendImage(image, side, level, width, height, pixels);
}

void cModernRenderer::CopyTexture(cCardTexture &texture, int side, const cCardTexture &source, int level)
{
    m_textureChanges++;
    const VkImage from = m_textureTable.GetImage(source.m_number), to = m_textureTable.GetImage(texture.m_number);
    if (from == VK_NULL_HANDLE || to == VK_NULL_HANDLE)
        return;
    for (int i = 0; i < texture.m_mipLevels && level + i < source.m_mipLevels; i++)
        m_sender.CopyImage({ from, 0, level + i, source.m_width >> (level + i), source.m_height >> (level + i) },
                           { to, side, i, texture.m_width >> i, texture.m_height >> i });
}

int cModernRenderer::ReadTexture(int texture, int side, int level, unsigned char *pixels)
{
    const cCardTexture &source = m_textures[texture];
    if (m_device.m_device == VK_NULL_HANDLE || side >= source.m_sides || level >= source.m_mipLevels || m_textureTable.GetImage(texture) == VK_NULL_HANDLE)
        return 0;
    m_sender.Send();
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE)
        return 0;
    VkImageMemoryBarrier2 barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = m_textureTable.GetImage(texture);
    barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)level, 1, (uint32_t)side, 1 };
    VkDependencyInfo order = {};
    order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    order.imageMemoryBarrierCount = 1;
    order.pImageMemoryBarriers = &barrier;
    vk.CmdPipelineBarrier2(commands, &order);
    const int good = ReadImage(barrier.image, side, level, source.m_width >> level, source.m_height >> level, pixels);
    const VkCommandBuffer after = Commands();
    if (after == VK_NULL_HANDLE)
        return 0;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    barrier.srcAccessMask = 0;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    vk.CmdPipelineBarrier2(after, &order);
    return good;
}

// ---- movies

int cModernRenderer::BeginMovie(int width, int height)
{
    EndMovie();
    const int most = std::min(MostTextureSize(1), (int)INT16_MAX);           // a texture has its size as short
    if (width <= 0 || height <= 0 || width > most || height > most)
        return 0;
    m_movie.m_number = MOVIE;
    m_movie.m_width = (short)width;
    m_movie.m_height = (short)height;
    m_movie.m_mipLevels = 1;
    MakeTexture(m_movie);
    if (m_textureTable.GetImage(MOVIE) == VK_NULL_HANDLE)
        return 0;
    m_moviePixels.resize((size_t)width * (size_t)height * 4);
    return 1;
}

void cModernRenderer::EndMovie()
{
    if (!m_moviePixels.empty())
        DeleteTexture(m_movie);
    std::vector<unsigned char>().swap(m_moviePixels);
    ResetStates();
}

void cModernRenderer::ShowMoviePicture(const sMoviePicture &picture)
{
    if (m_moviePixels.empty() || picture.width != m_movie.m_width || picture.height != m_movie.m_height)
        return;
    FinishScene();
    cMovieFile::ToPixels(picture, m_moviePixels.data(), picture.width * 4);
    SendTexture(m_movie, 0, 0, m_moviePixels.data());
    PutWholePicture(MOVIE);
    DisplayBackSurface();
}

// ---- the picture

int cModernRenderer::MakePicture(int width, int height)
{
    m_graph.Stop();
    m_width = m_height = m_drawn = 0;
    m_objects.Clear();
    m_views.clear();
    m_textureTable.RemoveView(m_lightPlace);
    m_textureTable.RemoveView(m_shadowPlace);
    m_textureTable.RemoveView(m_worldViews.occlusion);
    m_textureTable.RemoveView(m_worldViews.solid);
    for (const int place : { m_rawPlace, m_depthPlace, m_movedPlace, m_lightNowPlace, m_lastPlace, m_smallPlace, m_beamsPlace, m_tilesPlace, m_clearPlace, m_shownPlace })
        m_textureTable.RemoveView(place);
    m_lightPlace = m_shadowPlace = m_rawPlace = m_worldViews.occlusion = m_worldViews.solid = -1;
    m_depthPlace = m_movedPlace = m_lightNowPlace = m_lastPlace = m_smallPlace = -1;
    m_beamsPlace = m_beamsMap = m_tilesPlace = m_tiles = m_clearPlace = m_shownPlace = -1;
    for (const sLens &lens : m_lenses)
        m_textureTable.RemoveView(lens.place);
    m_lenses.clear();
    for (const sBloom &bloom : m_bloom)
        m_textureTable.RemoveView(bloom.place);
    m_bloom.clear();
    m_hasLast = 0;
    ClearViews();
    m_sun.m_tiles.clear();
    m_shadowSize = IsFine() ? 4096 : 2048;
    m_usesFsr = HasFsr();
    m_light = m_usesFsr ? m_graph.AddLasting("light", LIGHT_FORMAT, width, height, GRAPH_SAMPLED) : m_graph.AddImage("light", LIGHT_FORMAT, width, height);
    m_depth = m_graph.AddImage("depth", DEPTH_FORMAT, width, height);
    m_shown = m_isHdr ? m_graph.AddImage("shown", LIGHT_FORMAT, width, height) : m_graph.AddLasting("shown", SHOWN_FORMAT, width, height, GRAPH_COPY_FROM);
    m_still = m_isHdr ? m_graph.AddLasting("still", SHOWN_FORMAT, width, height, GRAPH_COPY_FROM) : m_shown;
    m_sent = m_isHdr ? m_graph.AddLasting("sent", LIGHT_FORMAT, width, height, GRAPH_COPY_FROM) : m_shown;
    m_shadowMap = m_graph.AddImage("sun shadows", VK_FORMAT_D32_SFLOAT, m_shadowSize, cSunShadows::GetHeight(m_shadowSize));
    if (m_device.m_hasRays)
        m_graph.AddPass("Structures for rays", {}, [this](VkCommandBuffer commands) { m_rays.Build(commands); });
    if (HasProbes())
        m_graph.AddPass("Probes", {}, [this](VkCommandBuffer commands) {
            const cVulkanObjects::sRayTables &tables = m_objects.GetRayTables();
            m_probes.Follow(commands, m_textureTable.m_set, m_objects.GetRayScene(), tables.things, tables.objects, tables.materials);
        });
    m_graph.AddPass("Sun shadows", { { m_shadowMap, GRAPH_DEPTH } }, [this](VkCommandBuffer commands) { DrawSunShadows(commands); });
    m_part = GetWantedPart();
    m_solid = m_raw = m_free = m_moved = m_steady = m_last = m_large = -1;
    if (HasSteady()) {
        m_moved = m_graph.AddImage("moved", MOVEMENT_FORMAT, width, height);
        if (!m_usesFsr)
            m_steady = m_graph.AddLasting("steady", LIGHT_FORMAT, width, height, GRAPH_SAMPLED);
        m_last = m_graph.AddLasting(m_usesFsr ? "last light" : "last steady", LIGHT_FORMAT, width, height, GRAPH_SAMPLED);
        m_graph.WillSwap(m_usesFsr ? m_light : m_steady, m_last);
    }
    std::vector<cVulkanGraph::sUse> used = { { m_shadowMap, GRAPH_SAMPLED }, { m_light, GRAPH_COLOUR }, { m_depth, GRAPH_DEPTH } };
    const int halfWidth = (width + 1) / 2, halfHeight = (height + 1) / 2;
    if (HasSmallDepth()) {
        m_solid = m_graph.AddImage("solid", VK_FORMAT_D32_SFLOAT, halfWidth, halfHeight);
        m_graph.AddPass("Solid", { { m_solid, GRAPH_DEPTH } }, [this](VkCommandBuffer commands) { DrawSolid(commands); });
        used.push_back({ m_solid, GRAPH_SAMPLED });
    }
    if (HasOcclusion()) {
        const VkFormat format = HasBounces() ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8_UNORM;
        m_raw = m_graph.AddImage("occlusion", format, halfWidth, halfHeight);
        m_free = m_graph.AddImage("smooth occlusion", format, halfWidth, halfHeight);
        std::vector<cVulkanGraph::sUse> seen = { { m_solid, GRAPH_SAMPLED }, { m_raw, GRAPH_COLOUR } };
        if (HasBounces())
            seen.push_back({ m_last, GRAPH_SAMPLED });
        m_graph.AddPass("Occlusion", seen, [this](VkCommandBuffer commands) { DrawOcclusion(commands, 0); });
        m_graph.AddPass("Smooth", { { m_solid, GRAPH_SAMPLED }, { m_raw, GRAPH_SAMPLED }, { m_free, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) { DrawOcclusion(commands, 1); });
        used.push_back({ m_free, GRAPH_SAMPLED });
        if (HasMirrors())
            used.push_back({ m_last, GRAPH_SAMPLED });
    }
    if (HalvesProbes()) {
        if (!m_probes.Resize(halfWidth, halfHeight))
            return 0;
        m_graph.AddPass("Probe light", { { m_solid, GRAPH_SAMPLED } }, [this](VkCommandBuffer commands) {
            std::vector<cLightProbes::sView> views;
            for (size_t i = 0; i < m_enclosedViews.size(); i++)
                views.push_back({ m_worldViews.rays[i], m_enclosedViews[i], m_worldViews.places[i], m_eyes[i].place });
            m_probes.Spread(commands, m_textureTable.m_set, m_worldViews.solid, views);
        });
    }
    m_graph.AddPass("World", used, [this](VkCommandBuffer commands) { DrawWorld(commands); });
    if (HasBeams()) {
        m_beamsMap = m_graph.AddImage("beams", BEAMS_FORMAT, (width + 1) / 2, (height + 1) / 2);
        m_graph.AddPass("Beams", { { m_shadowMap, GRAPH_SAMPLED }, { m_solid, GRAPH_SAMPLED }, { m_beamsMap, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) { DrawBeams(commands); });
        m_graph.AddPass("Shine", { { m_depth, GRAPH_SAMPLED }, { m_solid, GRAPH_SAMPLED }, { m_beamsMap, GRAPH_SAMPLED }, { m_light, GRAPH_COLOUR } },
                        [this](VkCommandBuffer commands) { AddBeams(commands); });
        m_graph.AddPass("Glow", { { m_depth, GRAPH_SAMPLED }, { m_light, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) { AddGlows(commands); });
    }
    if (m_reference.IsOn()) {
        if (!m_reference.Resize(width, height))
            return 0;
        m_graph.AddPass("Average", { { m_light, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) {
            if (m_showsPaths)
                m_reference.Draw(commands, m_graph.GetView(m_light), m_textureTable.m_set, std::vector<VkRect2D>(m_steadyViews.begin(), m_steadyViews.end()));
        });
    }
    if (m_followsRays && !WantsReference()) {
        m_hitMemory.Free(m_hits);
        m_hits = sVulkanPart();
        if (!m_hitMemory.TakeForBuffer((VkDeviceSize)width * (VkDeviceSize)height * HIT_SIZE, m_hits))
            return 0;
        m_graph.AddPass("First hits", {}, [this](VkCommandBuffer commands) { FindHits(commands); });
        m_graph.AddPass("Surfaces", { { m_light, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) { ShowHits(commands); });
    }
    const bool checks = ChecksRays();
    if (checks)
        m_graph.AddPass("Check rays", { { m_depth, GRAPH_SAMPLED } }, [this](VkCommandBuffer commands) { CheckRays(commands); });
    int last = m_light;
    if (m_moved >= 0)
        m_graph.AddPass("Moved", { { m_depth, GRAPH_DEPTH_TEST }, { m_moved, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) { DrawMoved(commands); });
    if (m_steady >= 0) {
        last = m_steady;
        m_graph.AddPass("Steady", { { m_light, GRAPH_SAMPLED }, { m_depth, GRAPH_SAMPLED }, { m_moved, GRAPH_SAMPLED }, { m_last, GRAPH_SAMPLED }, { m_steady, GRAPH_COLOUR } },
                        [this](VkCommandBuffer commands) { DrawSteady(commands); });
    }
    const int small = last;
    if (m_part < 1.0f || m_usesFsr) {
        last = m_large = m_graph.AddImage("large", LIGHT_FORMAT, width, height);
        m_graph.AddPass("Enlarge", { { small, GRAPH_SAMPLED }, { m_large, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) { Enlarge(commands); });
    }
    if (m_usesFsr)
        m_graph.AddPass("FSR 3.1", { { m_light, GRAPH_SAMPLED }, { m_depth, GRAPH_SAMPLED }, { m_moved, GRAPH_SAMPLED }, { m_large, GRAPH_STORAGE } },
                        [this](VkCommandBuffer commands) { DrawFsr(commands); });
    if (CmdLine_HasArg("/testgraph"))           // some more images, of which never more than two are needed at the same time
        for (const char *name : { "Test 1", "Test 2", "Test 3", "Test 4", "Test 5" }) {
            const int next = m_graph.AddImage("test", LIGHT_FORMAT, width, height), from = last;
            m_graph.AddPass(name, { { from, GRAPH_COPY_FROM }, { next, GRAPH_COPY_TO } }, [this, from, next](VkCommandBuffer commands) { CopyWhole(commands, from, next); });
            last = next;
        }
    const int clear = last;
    if (HasFocus())
        m_lenses.push_back({ &m_focus, m_graph.AddImage("focus", LIGHT_FORMAT, width, height), -1 });
    if (HasMotionBlur()) {
        m_tileSize = std::max(((int)((float)height * m_part) + 59) / 60, 8);
        m_tiles = m_graph.AddImage("fastest", MOVEMENT_FORMAT, (width + m_tileSize - 1) / m_tileSize, (height + m_tileSize - 1) / m_tileSize);
        m_graph.AddPass("Fastest", { { m_depth, GRAPH_SAMPLED }, { m_moved, GRAPH_SAMPLED }, { m_tiles, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) { DrawLens(commands, -1); });
        m_lenses.push_back({ &m_motion, m_graph.AddImage("motion", LIGHT_FORMAT, width, height), -1 });
    }
    for (size_t i = 0; i < m_lenses.size(); i++) {
        std::vector<cVulkanGraph::sUse> uses = { { last, GRAPH_SAMPLED }, { m_depth, GRAPH_SAMPLED }, { m_lenses[i].image, GRAPH_COLOUR } };
        if (m_lenses[i].pass == &m_motion) {
            uses.push_back({ m_moved, GRAPH_SAMPLED });
            uses.push_back({ m_tiles, GRAPH_SAMPLED });
        }
        m_graph.AddPass(m_lenses[i].pass == &m_motion ? "Motion" : "Focus", uses, [this, i](VkCommandBuffer commands) { DrawLens(commands, (int)i); });
        last = m_lenses[i].image;
    }
    m_graph.AddPass("Exposure", { { last, GRAPH_SAMPLED } }, [this](VkCommandBuffer commands) { MeasureLight(commands); });
    std::vector<cVulkanGraph::sUse> finished = { { last, GRAPH_SAMPLED }, { m_shown, GRAPH_COLOUR } };
    if (HasBloom()) {
        const int SMALLEST = 12;                // the glow is as wide as a part of the picture, however many pixels it has
        for (int w = (width + 1) / 2, h = (height + 1) / 2; m_bloom.empty() || std::min(w, h) >= SMALLEST; w = (w + 1) / 2, h = (h + 1) / 2)
            m_bloom.push_back({ m_graph.AddImage("bloom", LIGHT_FORMAT, w, h), -1, w, h });
        for (size_t i = 0; i < m_bloom.size(); i++)
            m_graph.AddPass("Bloom", { { i == 0 ? last : m_bloom[i - 1].image, GRAPH_SAMPLED }, { m_bloom[i].image, GRAPH_COLOUR } }, [this, i](VkCommandBuffer commands) { DrawBloom(commands, i, 0); });
        for (size_t i = m_bloom.size() - 1; i-- > 0;)
            m_graph.AddPass("Bloom", { { m_bloom[i + 1].image, GRAPH_SAMPLED }, { m_bloom[i].image, GRAPH_COLOUR } }, [this, i](VkCommandBuffer commands) { DrawBloom(commands, i, 1); });
        finished.push_back({ m_bloom[0].image, GRAPH_SAMPLED });
    }
    m_graph.AddPass("Finish", finished, [this](VkCommandBuffer commands) { FinishLight(commands); });
    m_graph.AddPass("Overlays", { { m_shown, GRAPH_COLOUR }, { m_depth, GRAPH_DEPTH } }, [this](VkCommandBuffer commands) { DrawOver(commands); });
    if (m_isHdr) {
        m_graph.AddPass("Output", { { m_shown, GRAPH_SAMPLED }, { m_sent, GRAPH_COLOUR } }, [this](VkCommandBuffer commands) { DrawOutput(commands); });
        m_graph.AddPass("Still", { { m_shown, GRAPH_COPY_FROM }, { m_still, GRAPH_COPY_TO } }, [this](VkCommandBuffer commands) {
            if (m_showsPlain)
                CopyWhole(commands, m_shown, m_still);
        });
    }
    m_fsr.SetOutput(VK_NULL_HANDLE);
    if (!m_graph.Make())
        return 0;
    if (m_usesFsr)
        m_fsr.SetOutput(m_graph.GetView(m_large));
    m_lightPlace = m_textureTable.AddView(m_graph.GetView(last));
    m_shadowPlace = m_textureTable.AddView(m_graph.GetView(m_shadowMap));
    if (m_lightPlace < 0 || m_shadowPlace < 0)
        return 0;
    if (m_isHdr) {
        m_shownPlace = m_textureTable.AddView(m_graph.GetView(m_shown));
        if (m_shownPlace < 0)
            return 0;
    }
    if (m_large >= 0 && !m_usesFsr) {
        m_smallPlace = m_textureTable.AddView(m_graph.GetView(small));
        if (m_smallPlace < 0)
            return 0;
    }
    if (m_solid >= 0) {
        m_worldViews.solid = m_textureTable.AddView(m_graph.GetView(m_solid));
        if (m_worldViews.solid < 0)
            return 0;
    }
    if (m_free >= 0) {
        m_worldViews.occlusion = m_textureTable.AddView(m_graph.GetView(m_free));
        m_rawPlace = m_textureTable.AddView(m_graph.GetView(m_raw));
        if (m_worldViews.occlusion < 0 || m_rawPlace < 0)
            return 0;
    }
    if (checks) {
        m_depthPlace = m_textureTable.AddView(m_graph.GetDepthView(m_depth));
        if (m_depthPlace < 0)
            return 0;
    }
    if (m_moved >= 0) {
        m_depthPlace = m_textureTable.AddView(m_graph.GetDepthView(m_depth));
        m_movedPlace = m_textureTable.AddView(m_graph.GetView(m_moved));
        m_lightNowPlace = m_textureTable.AddView(m_graph.GetView(m_light));
        m_lastPlace = m_textureTable.AddView(m_graph.GetView(m_last));
        if (m_depthPlace < 0 || m_movedPlace < 0 || m_lightNowPlace < 0 || m_lastPlace < 0)
            return 0;
    }
    if (!m_lenses.empty()) {
        m_clearPlace = m_textureTable.AddView(m_graph.GetView(clear));
        if (m_clearPlace < 0)
            return 0;
        for (sLens &lens : m_lenses) {
            lens.place = m_textureTable.AddView(m_graph.GetView(lens.image));
            if (lens.place < 0)
                return 0;
        }
    }
    if (m_tiles >= 0) {
        m_tilesPlace = m_textureTable.AddView(m_graph.GetView(m_tiles));
        if (m_tilesPlace < 0)
            return 0;
    }
    if (m_beamsMap >= 0) {
        m_beamsPlace = m_textureTable.AddView(m_graph.GetView(m_beamsMap));
        if (m_beamsPlace < 0)
            return 0;
    }
    for (sBloom &bloom : m_bloom) {
        bloom.place = m_textureTable.AddView(m_graph.GetView(bloom.image));
        if (bloom.place < 0)
            return 0;
    }
    m_width = width;
    m_height = height;
    return 1;
}

// Everything is cleared for each picture anyway, so only the colour is worth knowing.
void cModernRenderer::ClearPicture(unsigned int what, const float (&colour)[4])
{
    if (what & 1)
        memcpy(m_clearColour, colour, sizeof(m_clearColour));
}

void cModernRenderer::ClearViews()
{
    m_worldViews.rays.clear();
    m_worldViews.movements.clear();
    m_worldViews.known.clear();
    m_firstTiles.clear();
    m_eyes.clear();
    m_steadyViews.clear();
    m_seenViews.clear();
    m_enclosedViews.clear();
    m_worldViews.places.clear();
}

void cModernRenderer::DrawPicture(VkCommandBuffer commands)
{
    if (m_drawn)
        return;
    m_showsPaths = 0;
    if (WantsReference() || StandsStill())
        FollowPaths();
    FindFsrViews();
    m_graph.Run(commands);
    if (m_last >= 0) {
        m_hasLast = !m_enclosedViews.empty();
        m_numPictures += m_hasLast ? 1u : 0u;
        m_graph.Swap(m_usesFsr ? m_light : m_steady, m_last);
        std::swap(m_usesFsr ? m_lightNowPlace : m_large >= 0 ? m_smallPlace : m_lenses.empty() ? m_lightPlace : m_clearPlace, m_lastPlace);
    }
    m_objects.Clear();
    m_views.clear();
    m_sun.m_tiles.clear();
    ClearViews();
    m_drawn = 1;
}

sMatrix4 cModernRenderer::ToCard(const sMatrix4 &toClipSpace) const
{
    sMatrix4 matrix = ShiftPixels(toClipSpace);
    for (float (&row)[4] : matrix.m)
        row[1] = -row[1];
    return matrix;
}

sMatrix4 cModernRenderer::GetToPicture(const sSceneCamera &camera)
{
    sMatrix4 both;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            both.m[i][j] = 0.0f;
            for (int k = 0; k < 4; k++)
                both.m[i][j] += camera.view.m[i][k] * camera.projection.m[k][j];
        }
    m_viewports[m_currentViewport].area = camera.area;      // for ToCard
    return ToCard(both);
}

int cModernRenderer::DrawWholeScene(const cScene &scene)
{
    if (Commands() == VK_NULL_HANDLE || !m_graph.IsMade() || m_drawn)
        return 1;
    m_toPicture.clear();
    m_fromPixels.clear();
    for (const sSceneCamera &camera : scene.m_cameras) {
        m_toPicture.push_back(GetToPicture(camera));
        m_fromPixels.push_back(ToCard(FromPixels()));
    }
    m_toPicture.insert(m_toPicture.end(), m_fromPixels.begin(), m_fromPixels.end());
    FindSurfaces(scene);
    FindViews(scene);
    m_objects.SetPart(GetPart());
    PlaceSunShadows(scene);
    FindWorldViews(scene);
    FindGlows(scene);
    m_worldViews.last = m_lastPlace;
    m_worldViews.water = !CmdLine_HasArg("/nowater");
    m_worldViews.particles = !CmdLine_HasArg("/flatparticles");
    m_worldViews.time = InSubFramePerSecond((float)gStepNumber * cAtomPhysics::PhysicsDeltaTime, 1.0f);
    m_worldViews.raysMirror = m_device.m_hasRays && HasMirrors() && WantsRayMirrors();
    const int wasRaining = m_worldViews.rain;
    m_worldViews.rain = !m_followsRays && !CmdLine_HasArg("/norain") && IsRaining();
    if (!wasRaining || gStepNumber < m_rainBegan)       // another race, or the same from its start
        m_rainBegan = gStepNumber;
    const float FULL = 150.0f;                          // seconds, most of a race
    m_worldViews.puddles = std::min((float)(gStepNumber - m_rainBegan) * cAtomPhysics::PhysicsDeltaTime / FULL, 1.0f);
    if (CmdLine_HasArg("/puddles"))                     // percent, for tests
        m_worldViews.puddles = std::clamp((float)CmdLine_GetArgInt("/puddles") / 100.0f, 0.0f, 1.0f);
    m_worldViews.skyCube = HasMirrors() || m_worldViews.rain ? FindSkyCube() : -1;
    const sSkyLight sky = FindSky(scene);
    m_worldViews.probes.clear();
    m_worldViews.probeLights = HalvesProbes() ? m_probes.GetLights() : 0;
    if (HasProbes()) {
        FindLamps(scene);
        for (const sEye &eye : m_eyes)
            m_worldViews.probes.push_back(m_probes.AddCamera(eye.place, m_lamps, m_eyes[0].place, sky.horizon, m_newProbes));
        m_newProbes = 0;
    }
    m_objects.Add(scene, m_toPicture, *GetShadowBuffer(), m_surfaces, m_sun, m_cameraShadows, m_shadowPlace, sky, m_worldViews, GetSceneBefore());
    if (m_reference.IsOn()) {
        cTimed timed("Does it stand still");
        // To look at everything takes longer than most of the picture, so it is only done once all has been in its place for a while.
        const uint64_t places = scene.GetPlacesSum() + m_textureChanges;
        m_samePlaces = places == m_placesSum ? std::min(m_samePlaces + 1, STANDS_STILL + 1) : 0;
        m_placesSum = places;
        bool isSame = false;
        if (WantsReference() || m_samePlaces >= STANDS_STILL) {
            const uint64_t sum = scene.GetSum() + m_textureChanges * 0x9e3779b97f4a7c15u;
            isSame = sum == m_sceneSum && !m_steadyViews.empty();
            m_sceneSum = sum;
        }
        m_sameScenes = isSame ? std::min(m_sameScenes + 1, (int)STANDS_STILL) : 0;
        if (m_sameScenes == 0)
            m_reference.Forget();
        FindLamps(scene);
    }
    return 1;
}

// The rule of cSkyBox::InitialiseObject. More counts as sky for the game, also large things that move.
static bool IsSkySide(const char *name)
{
    static const char *const sides[6] = { "_RT.TGA", "_LF.TGA", "_DN.TGA", "_UP.TGA", "_BK.TGA", "_FR.TGA" };
    const size_t length = strlen(name);
    return length > 7 && std::any_of(sides, sides + 6, [name, length](const char *side) { return strcmp(name + length - 7, side) == 0; });
}

bool cModernRenderer::IsSamePart(const sSkyPart &a, const sSkyPart &b)
{
    return a.points == b.points && a.order == b.order && a.pointsRevision == b.pointsRevision && a.orderRevision == b.orderRevision &&
           a.pictureVersion == b.pictureVersion && a.texture == b.texture && a.count == b.count && a.coordinates == b.coordinates &&
           memcmp(a.world, b.world, sizeof(a.world)) == 0;
}

sSkyLight cModernRenderer::FindSky(const cScene &scene)
{
    m_skyParts.clear();
    int camera = -1;
    for (const sSceneItem &item : scene.m_items) {
        const int texture = item.textures[0].number;
        if (item.layer != SCENE_SKY || item.kind != SCENE_MODEL || texture < 0 || m_small.empty() || !m_small[(size_t)texture].version || !IsSkySide(m_textures[texture].m_name) || (camera >= 0 && item.camera != camera))
            continue;
        camera = item.camera;
        const sSceneModel &model = scene.m_models[(size_t)item.number];
        const sSceneVertices &vertices = scene.m_vertices[model.points];
        const sSceneIndices &indices = scene.m_indices[model.order];
        const ePrimitiveType type = indices.buffer->GetType();
        if (vertices.isCopy || indices.isCopy || model.lines >= 0 || type == PRIMITIVE_TYPE_3 || type == PRIMITIVE_TYPE_4 || type == PRIMITIVE_TYPE_5 ||
            model.draw.coordinates >= vertices.buffer->GetNumTextureCoords())
            continue;
        sSkyPart part = { vertices.buffer, indices.buffer, vertices.buffer->m_revision, indices.buffer->m_revision, m_small[(size_t)texture].version,
                          texture, model.count, model.draw.coordinates, {} };
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                part.world[i][j] = scene.m_worlds[(size_t)item.world].m[i][j];
        m_skyParts.push_back(part);
    }
    if (m_skyParts.size() == m_skyKnown.size() && std::equal(m_skyParts.begin(), m_skyParts.end(), m_skyKnown.begin(), IsSamePart))
        return m_skyLight;
    cTimed timed("Light of the sky");
    m_skyKnown = m_skyParts;
    cSkyLight sky;
    for (const sSkyPart &part : m_skyParts) {
        const float (&world)[3][3] = part.world;
        cMemoryVertexBuffer &points = *part.points;
        const ePrimitiveType type = part.order->GetType();
        const unsigned short *const order = part.order->GetIndices();
        const int numPoints = points.GetNumVertices(), step = type == PRIMITIVE_TYPE_1 || type == PRIMITIVE_TYPE_2 ? 1 : 3;
        for (int i = 0; i + 2 < part.count; i += step) {
            const int corners[3] = { order[type == PRIMITIVE_TYPE_2 ? 0 : i], order[i + 1], order[i + 2] };
            float places[3][3], uv[3][2];
            bool good = true;
            for (int j = 0; j < 3 && good; j++) {
                good = corners[j] < numPoints;
                if (!good)
                    break;
                const char *const point = points.GetVertexOffset(corners[j]);
                float own[3];
                memcpy(own, point + points.GetVectorOffset(), sizeof(own));
                memcpy(uv[j], point + points.GetTextureCoordsOffset() + 8 * part.coordinates, sizeof(uv[j]));
                for (int k = 0; k < 3; k++)         // only turned: the camera is always in the middle
                    places[j][k] = own[0] * world[0][k] + own[1] * world[1][k] + own[2] * world[2][k];
            }
            if (good)
                sky.AddTriangle(places, uv, m_small[(size_t)part.texture].pixels);
        }
    }
    m_skyLight = CmdLine_HasArg("/noskylight") ? cSkyLight::Nothing() : sky.Finish();
    if (CmdLine_HasArg("/nohaze"))
        m_skyLight.haze = 0.0f;
    return m_skyLight;
}

// The game puts the sky of the level into this texture (CopyDefaultSkyBox).
int cModernRenderer::FindSkyCube() const
{
    if (field_4dc != 1)
        return -1;
    for (int i = 0; i < MAX_TEXTURES; i++) {
        cCardTexture &texture = const_cast<cCardTexture &>(m_textures[i]);          // the functions of the original are not const
        if (texture.IsInUse() && texture.UsesDefaultSkyBox() && texture.m_made && texture.m_sides == 6) {
            const int place = m_textureTable.GetPlace(i, 1);
            return place == cVulkanTextures::WHITE_CUBE ? -1 : place;
        }
    }
    return -1;
}

// cWorldRain has this texture for as long as the level is there, also while the camera is in a cave.
int cModernRenderer::IsRaining() const
{
    static const char RAIN[] = "RAIN SCALE.TGA";
    for (int i = 0; i < MAX_TEXTURES; i++) {
        cCardTexture &texture = const_cast<cCardTexture &>(m_textures[i]);
        if (!texture.IsInUse())
            continue;
        const size_t length = strlen(texture.m_name), wanted = sizeof(RAIN) - 1;
        if (length < wanted)
            continue;
        size_t same = 0;
        while (same < wanted && toupper((unsigned char)texture.m_name[length - wanted + same]) == RAIN[same])
            same++;
        if (same == wanted)
            return 1;
    }
    return 0;
}

// The name of a texture is only certain once it is drawn.
void cModernRenderer::FindSurfaces(const cScene &scene)
{
    if (m_surfaces.empty()) {
        if (m_rules.IsEmpty())
            m_rules.AddOwn();
        m_surfaces.resize(MAX_TEXTURES);
        m_knownSurfaces.resize(MAX_TEXTURES);
    }
    // For paths of light ice is still like snow.
    const bool hasBumps = !m_followsRays && !CmdLine_HasArg("/nobumps");
    const bool isClear = !m_followsRays && !CmdLine_HasArg("/noice");
    const auto look = [this, isClear, hasBumps](int texture) {
        if (texture < 0 || m_knownSurfaces[(size_t)texture])
            return;
        sSurface &surface = m_surfaces[(size_t)texture];
        surface = m_rules.Find(m_textures[texture].m_name);
        if (!hasBumps)
            surface.bump = 0.0f;
        if (!isClear && surface.clear > 0.0f) {
            surface.clear = 0.0f;
            surface.roughness = -1.0f;
        }
        m_knownSurfaces[(size_t)texture] = 1;
        if (surface.clear > IS_ICE && m_worldViews.ice < 0)
            MakeIcePattern();
    };
    for (const sSceneItem &item : scene.m_items)
        if (item.kind == SCENE_MODEL || (item.kind == SCENE_FLAT && item.layer == SCENE_PARTICLES))
            look(item.textures[0].number);
    for (const sTerrainStrip &strip : scene.m_strips)
        for (int layer = 0; layer < strip.numLayers; layer++)
            look(strip.textures[layer]);
}

void cModernRenderer::MakeIcePattern()
{
    m_textureTable.Make(ICE_PATTERN, cIcePattern::SIZE, cIcePattern::SIZE, cIcePattern::LEVELS, 1, m_window.Number());
    const VkImage image = m_textureTable.GetImage(ICE_PATTERN);
    if (image == VK_NULL_HANDLE)
        return;                         // no memory left: ice stays as it is
    const cSystemVector<cSystemVector<unsigned char>> &levels = m_icePattern.Get();
    for (int i = 0; i < cIcePattern::LEVELS; i++)
        m_sender.SendImage(image, 0, i, cIcePattern::SIZE >> i, cIcePattern::SIZE >> i, levels[(size_t)i].data());
    m_worldViews.ice = m_textureTable.GetPlace(ICE_PATTERN, 0);
}

// A pool of lava becomes a few lamps close above it, two parts of a river one.
void cModernRenderer::FindLava()
{
    const float BETWEEN = 60.0f, REACH = 1.6f;          // from one lamp to the next, and how much further each shines
    const int   MOST = 3;                               // each way
    if (m_lavaNumber == cMemoryVertexBuffer::s_waters)
        return;
    m_lavaNumber = cMemoryVertexBuffer::s_waters;
    m_lava.clear();
    bool isAlone = false;                               // the last lamp stands for a single part
    if (m_rules.IsEmpty())
        m_rules.AddOwn();
    for (const cMemoryVertexBuffer &buffer : m_vertexBuffers) {
        if (buffer.m_isWater != 2 || buffer.m_waterTexture < 0 || !(buffer.m_waterWidth > 0.0f) || !(buffer.m_waterLength > 0.0f))
            continue;
        const float glow = m_rules.Find(m_textures[buffer.m_waterTexture].m_name).glow;
        if (glow <= 0.0f)
            continue;
        const float sizes[2] = { buffer.m_waterWidth, buffer.m_waterLength };
        int counts[2];
        for (int i = 0; i < 2; i++)
            counts[i] = std::clamp((int)(sizes[i] / BETWEEN + 0.5f), 1, MOST);
        float between = std::max(sizes[0] / (float)counts[0], sizes[1] / (float)counts[1]);
        Vector middle = buffer.m_waterMiddle;
        const bool isSmall = counts[0] * counts[1] == 1;
        if (isSmall && isAlone) {
            const Vector &last = m_lava.back().position;
            const float x = last.x - middle.x, z = last.z - middle.z, distance = sqrtf(x * x + z * z);
            if (distance < BETWEEN) {
                middle = Vector((last.x + middle.x) * 0.5f, middle.y, (last.z + middle.z) * 0.5f);
                between = std::max(between, distance) * 1.4f;
                m_lava.pop_back();
                isAlone = false;
            }
        } else {
            isAlone = isSmall;
        }
        sLightSettings lamp = {};
        lamp.type = LIGHT_POINT;
        lamp.ambient = lamp.specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        lamp.diffuse = sColour(1.0f * glow, 0.32f * glow, 0.07f * glow, 1.0f);
        lamp.range = between * REACH;
        lamp.attenuation = 1.0f / (between * 0.4f);     // so far away it is as bright as the lava says
        for (int i = 0; i < counts[0]; i++)
            for (int j = 0; j < counts[1]; j++) {
                lamp.position = middle;
                lamp.position.x += (((float)i + 0.5f) / (float)counts[0] - 0.5f) * sizes[0];
                lamp.position.y += between * 0.1f;
                lamp.position.z += (((float)j + 0.5f) / (float)counts[1] - 0.5f) * sizes[1];
                m_lava.push_back(lamp);
            }
    }
}

void cModernRenderer::AddOwnLamps(cScene &scene)
{
    // A path of light finds the lava itself, and so do the rays of the probes. A chip in the processor needs a sixth more time for it.
    if (m_followsRays || HasProbes() || CmdLine_HasArg("/nolava") || (!IsFine() && !CmdLine_HasArg("/lava")))
        return;
    FindLava();
    int number = MAX_LIGHTS + 1;                        // one more than "/testlamp"
    for (const sLightSettings &lamp : m_lava)
        scene.AddLight(number++, lamp);
}

static const float LEAST_LAMP = 0.1f;       // a lamp that is darker needs no shadows

// A camera that shows ground or sky. The cameras of menus and displays do not.
void cModernRenderer::FindViews(const cScene &scene)
{
    for (const sSceneItem &item : scene.m_items) {
        if (item.layer == SCENE_UNSEEN || item.layer == SCENE_OVERLAYS || (item.kind != SCENE_TERRAIN && item.layer != SCENE_SKY) || item.kind == SCENE_CLEAR)
            continue;
        const cRect &area = scene.m_cameras[(size_t)item.camera].area;
        const int left = std::max(area.x, 0), top = std::max(area.y, 0), right = std::min(area.x + area.w, m_width), bottom = std::min(area.y + area.h, m_height);
        if (left >= right || top >= bottom)
            continue;
        const VkRect2D view = { { left, top }, { (uint32_t)(right - left), (uint32_t)(bottom - top) } };
        bool known = false;
        for (const VkRect2D &other : m_views)
            known = known || memcmp(&other, &view, sizeof(view)) == 0;
        if (!known && m_views.size() < MAX_VIEWS)
            m_views.push_back(view);
    }
}

int cModernRenderer::GetLamp() const
{
    for (const sCameraShadows &shadows : m_cameraShadows)
        if (shadows.lamp >= 0)
            return shadows.light;
    return -1;
}

// The lamp that shines brightest on what the camera looks at gets a tile. On a small graphics chip that takes 3 to 4 ms of a picture, too much.
void cModernRenderer::PlaceLampShadows(const cScene &scene, const sSceneCamera &camera, sCameraShadows &shadows)
{
    if (CmdLine_HasArg("/nolampshadows") || (!IsFine() && !CmdLine_HasArg("/testlamp")))
        return;
    float most = LEAST_LAMP;
    for (size_t i = 0; i < scene.m_allLights.size(); i++) {
        const float strength = cSunShadows::GetStrength(camera.view, scene.m_allLights[i].settings);
        if (strength > most) {
            most = strength;
            shadows.light = (int)i;
        }
    }
    if (shadows.light >= 0)
        shadows.lamp = m_sun.AddLamp(camera.view, scene.m_allLights[(size_t)shadows.light].settings);
}

// Shadows for each camera that shows the world. In a cave there may be no ground in sight, then it is the one that showed some last.
void cModernRenderer::PlaceSunShadows(const cScene &scene)
{
    m_cameraShadows.assign(scene.m_cameras.size(), { -1, -1, -1, -1 });
    if (m_wholeRevision != m_sentTerrain) {
        m_objects.SetWholeTerrain(m_wholeStrips, m_wholeIndices, m_coarseStrips, m_coarseIndices);
        m_sentTerrain = m_wholeRevision;
    }
    if (m_device.m_hasRays || HasSoftRays()) {
        cSystemVector<int> textures;
        for (const sTerrainStrip &strip : m_wholeStrips)
            for (int layer = 0; layer < 4; layer++) {
                const cCardTexture *const shown = layer < strip.numLayers ? GetShownTexture(strip.textures[layer], 1) : 0;
                textures.push_back(shown ? shown->m_number : layer < strip.numLayers ? -1 : -2);
            }
        m_objects.SetTerrainTextures(textures);
    }
    if (scene.m_sun < 0 || m_views.empty() || CmdLine_HasArg("/nosunshadows"))
        return;
    if (m_sun.m_tiles.empty())
        m_sun.Begin(m_shadowSize, (int)m_views.size());
    const sLightSettings &sun = scene.m_allLights[(size_t)scene.m_sun].settings;
    const Vector &direction = sun.direction;
    const float way[3] = { -direction.x, -direction.y, -direction.z }, colours[3] = { sun.diffuse.r, sun.diffuse.g, sun.diffuse.b };
    memcpy(m_sunWay, way, sizeof(m_sunWay));
    for (int i = 0; i < 3; i++)
        m_sunLight[i] = ToLight(colours[i]);
    for (int pass = 0; pass < 2; pass++) {
        int found = 0;
        for (const sSceneItem &item : scene.m_items) {
            const sSceneCamera &camera = scene.m_cameras[(size_t)item.camera];
            const bool shows = pass == 0 ? item.kind == SCENE_TERRAIN : item.kind == SCENE_MODEL && item.layer == SCENE_WORLD && camera.camera == m_worldCamera;
            if (item.layer == SCENE_UNSEEN || !shows || camera.projection.m[3][3] != 0.0f)
                continue;
            sCameraShadows &shadows = m_cameraShadows[(size_t)item.camera];
            if (shadows.first < 0 && !m_followsRays) {
                shadows.first = m_sun.Add(camera.view, direction);
                if (shadows.first >= 0)
                    PlaceLampShadows(scene, camera, shadows);
            }
            m_worldCamera = camera.camera;
            found = 1;
        }
        if (found)
            break;
    }
}

// Not in the graph, which only knows images.
static void WaitForMemory(VkCommandBuffer commands, VkPipelineStageFlags2 before, VkAccessFlags2 written, VkPipelineStageFlags2 after, VkAccessFlags2 needed)
{
    VkMemoryBarrier2 barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = before;
    barrier.srcAccessMask = written;
    barrier.dstStageMask = after;
    barrier.dstAccessMask = needed;
    VkDependencyInfo order = {};
    order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    order.memoryBarrierCount = 1;
    order.pMemoryBarriers = &barrier;
    vk.CmdPipelineBarrier2(commands, &order);
}

void cModernRenderer::MeasureLight(VkCommandBuffer commands)
{
    if (m_views.empty())
        return;
    // The eye needs about half a second, whatever the number of pictures.
    const unsigned int now = PlatformMilliseconds();
    const float seconds = (float)std::min(now - m_measured, 1000u) / 1000.0f;
    const float step = m_newWorld ? 1.0f : 1.0f - expf(seconds * -2.0f);
    m_measured = now;
    m_newWorld = 0;
    const float fixedAt = Shown() ? 1.0f : CmdLine_HasArg("/exposure") ? (float)std::max(CmdLine_GetArgInt("/exposure"), 1) / 100.0f : 0.0f;
    WaitForMemory(commands, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    for (size_t i = 0; i < m_views.size(); i++) {
        const sExposureValues values = { m_exposures.address, (uint32_t)m_lightPlace, (uint32_t)i, m_views[i], step, fixedAt };
        m_measure.Run(commands, m_textureTable.m_set, &values, 1, 1);
    }
    WaitForMemory(commands, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_HOST_READ_BIT);
}

// A part of the picture in the one that was halved so many times. Neighbours stay neighbours, and the last pixel counts at the edge of the picture.
static VkRect2D GetSmallArea(const VkRect2D &area, int halved, int width, int height)
{
    const int from[2] = { area.offset.x, area.offset.y }, to[2] = { from[0] + (int)area.extent.width, from[1] + (int)area.extent.height }, sizes[2] = { width, height };
    int low[2], high[2];
    for (int i = 0; i < 2; i++) {
        low[i] = from[i] >> halved;
        high[i] = to[i] >= sizes[i] ? (sizes[i] + (1 << halved) - 1) >> halved : to[i] >> halved;
        low[i] = std::min(low[i], high[i]);
    }
    return { { low[0], low[1] }, { (uint32_t)(high[0] - low[0]), (uint32_t)(high[1] - low[1]) } };
}

void cModernRenderer::DrawBloom(VkCommandBuffer commands, size_t to, int isLarger)
{
    std::vector<sBloomValues> values;
    std::vector<cVulkanScreenPass::sPart> parts;
    values.reserve(m_views.size());             // `parts` points into it
    const bool isFirst = to == 0 && !isLarger;
    const int halved = (int)to + 1, before = isLarger ? halved + 1 : halved - 1;
    for (size_t i = 0; i < m_views.size(); i++) {
        const VkRect2D from = GetSmallArea(m_views[i], before, m_width, m_height), area = GetSmallArea(m_views[i], halved, m_width, m_height);
        if (from.extent.width == 0 || from.extent.height == 0 || area.extent.width == 0 || area.extent.height == 0)
            continue;
        values.push_back({ m_exposures.address, { from.offset.x, from.offset.y, (int32_t)from.extent.width, (int32_t)from.extent.height },
                           (uint32_t)(isFirst ? m_lightPlace : m_bloom[isLarger ? to + 1 : to - 1].place), isFirst ? (int32_t)i : -1 });
        parts.push_back({ area, &values.back() });
    }
    const sBloom &bloom = m_bloom[to];
    if (!parts.empty())
        (isLarger ? m_spread : m_dim).Draw(commands, m_graph.GetView(bloom.image), bloom.width, bloom.height, m_textureTable.m_set, parts, isLarger != 0);
}

void cModernRenderer::DrawLens(VkCommandBuffer commands, int number)
{
    const int isFastest = number < 0;
    const uint32_t from = (uint32_t)(number > 0 ? m_lenses[(size_t)number - 1].place : m_clearPlace);
    const sLensValues same = { m_objects.GetMovements(), {}, {}, -1, m_tileSize, from, (uint32_t)m_depthPlace, (uint32_t)m_movedPlace, (uint32_t)m_tilesPlace, {} };
    std::vector<sLensValues> values(m_seenViews.size(), same);
    std::vector<cVulkanScreenPass::sPart> parts;
    if (!isFastest)
        parts.push_back({ { { 0, 0 }, { (uint32_t)m_width, (uint32_t)m_height } }, &same });
    for (size_t i = 0; i < values.size(); i++) {
        if (!m_worldViews.known[i] && (isFastest || m_lenses[(size_t)number].pass == &m_motion))
            continue;
        const VkRect2D &drawn = m_steadyViews[i], &shown = m_seenViews[i];
        const sScreenRays &rays = m_worldViews.rays[i];
        const int32_t areas[8] = { drawn.offset.x, drawn.offset.y, (int32_t)drawn.extent.width, (int32_t)drawn.extent.height,
                                   shown.offset.x, shown.offset.y, (int32_t)shown.extent.width, (int32_t)shown.extent.height };
        memcpy(values[i].drawn, areas, sizeof(values[i].drawn));
        memcpy(values[i].shown, areas + 4, sizeof(values[i].shown));
        values[i].camera = (int32_t)i;
        const float ahead = sqrtf(rays.middle[0] * rays.middle[0] + rays.middle[1] * rays.middle[1] + rays.middle[2] * rays.middle[2]);
        for (int k = 0; k < 2; k++)
            values[i].nearness[k] = rays.nearness[k] / ahead;
        VkRect2D area = shown;
        if (isFastest) {
            const int left = areas[0] / m_tileSize, top = areas[1] / m_tileSize;
            area = { { left, top }, { (uint32_t)((areas[0] + areas[2] - 1) / m_tileSize + 1 - left), (uint32_t)((areas[1] + areas[3] - 1) / m_tileSize + 1 - top) } };
        }
        parts.push_back({ area, &values[i] });
    }
    if (isFastest && !parts.empty())
        m_fastest.Draw(commands, m_graph.GetView(m_tiles), (m_width + m_tileSize - 1) / m_tileSize, (m_height + m_tileSize - 1) / m_tileSize, m_textureTable.m_set, parts);
    else if (!isFastest)
        m_lenses[(size_t)number].pass->Draw(commands, m_graph.GetView(m_lenses[(size_t)number].image), m_width, m_height, m_textureTable.m_set, parts);
}

void cModernRenderer::FinishLight(VkCommandBuffer commands)
{
    const VkRect2D whole = { { 0, 0 }, { (uint32_t)m_width, (uint32_t)m_height } };
    std::vector<sFinishValues> values;
    std::vector<cVulkanScreenPass::sPart> parts;
    values.reserve(m_views.size() + 1);         // `parts` points into it
    if (m_views.empty() || memcmp(&m_views[0], &whole, sizeof(whole)) != 0) {
        values.push_back({ m_exposures.address, (uint32_t)m_lightPlace, -1, 0.0f, 0.0f, {}, 0, GetPeak() });
        parts.push_back({ whole, &values.back() });
    }
    for (size_t i = 0; i < m_views.size(); i++) {
        values.push_back({ m_exposures.address, (uint32_t)m_lightPlace, (int32_t)i, m_moved >= 0 ? 0.5f : 0.0f, 0.0f, {}, 0, GetPeak() });
        if (!m_bloom.empty()) {
            const float GLOW = 2.5f;
            const VkRect2D area = GetSmallArea(m_views[i], 1, m_width, m_height);
            values.back() = { m_exposures.address, (uint32_t)m_lightPlace, (int32_t)i, values.back().sharpness, GLOW / (float)m_bloom.size(),
                              { area.offset.x, area.offset.y, (int32_t)area.extent.width, (int32_t)area.extent.height }, (uint32_t)m_bloom[0].place, GetPeak() };
        }
        parts.push_back({ m_views[i], &values.back() });
    }
    m_finish.Draw(commands, m_graph.GetView(m_shown), m_width, m_height, m_textureTable.m_set, parts);
}

// What is not needed any more leaves the graphics card, and everything that is loaded goes there, so that no picture of a race has to wait for it.
int cModernRenderer::SetLoadingState(int state)
{
    FinishScene();
    m_newWorld = 1;
    m_newProbes = 1;
    if (Commands() != VK_NULL_HANDLE)
        for (size_t i = 0; i < MAX_BUFFERS; i++) {
            cMemoryVertexBuffer &vertices = m_vertexBuffers[i];
            const cMemoryPrimitiveBuffer &indices = m_primitiveBuffers[i];
            if (!vertices.m_inUse)
                m_objects.ForgetPoints(i);
            else if (state == 2 && !vertices.m_modifiable)
                m_objects.KeepPoints(i, vertices);
            if (!indices.m_inUse)
                m_objects.ForgetOrder(i);
            else if (state == 2)
                m_objects.KeepOrder(i, indices);
        }
    return cShaderRenderer::SetLoadingState(state);
}

// The cameras that show a world, like PlaceSunShadows.
void cModernRenderer::FindWorldViews(const cScene &scene)
{
    m_worldViews.jitters.assign(scene.m_cameras.size(), { 0.0f, 0.0f });
    if (m_views.empty())
        return;
    const cScene &before = GetSceneBefore();
    for (const sSceneItem &item : scene.m_items) {
        const sSceneCamera &camera = scene.m_cameras[(size_t)item.camera];
        sCameraShadows &found = m_cameraShadows[(size_t)item.camera];
        const bool shows = item.kind == SCENE_TERRAIN || (item.kind == SCENE_MODEL && item.layer == SCENE_WORLD && camera.camera == m_worldCamera);
        if (item.layer == SCENE_UNSEEN || item.layer == SCENE_OVERLAYS || !shows || found.rays >= 0 || m_worldViews.rays.size() >= MAX_VIEWS)
            continue;
        const cRect &shown = camera.area, area = GetDrawnArea(shown, GetPart());
        const int left = std::max(area.x, 0), top = std::max(area.y, 0), right = std::min(area.x + area.w, DrawnWidth()), bottom = std::min(area.y + area.h, DrawnHeight());
        const int shownLeft = std::max(shown.x, 0), shownTop = std::max(shown.y, 0);
        sScreenRays rays;
        if (left >= right || top >= bottom || !FindScreenRays(m_toPicture[(size_t)item.camera], rays))
            continue;
        // From the pixels of the small picture to -1 to 1 in this camera's part.
        const float x = 4.0f / (float)area.w, y = 4.0f / (float)area.h;
        const float startX = (float)(1 - area.x) * 0.5f * x - 1.0f, startY = (float)(1 - area.y) * 0.5f * y - 1.0f;
        found.rays = (int)m_worldViews.rays.size();
        m_worldViews.rays.push_back(rays);
        sEye eye = {};
        cVulkanObjects::FindEye(camera.view, eye.place);
        m_eyes.push_back(eye);
        m_firstTiles.push_back(found.first);
        m_steadyViews.push_back({ { left, top }, { (uint32_t)(right - left), (uint32_t)(bottom - top) } });
        m_seenViews.push_back({ { shownLeft, shownTop }, { (uint32_t)(std::min(shown.x + shown.w, m_width) - shownLeft), (uint32_t)(std::min(shown.y + shown.h, m_height) - shownTop) } });
        m_enclosedViews.push_back({ { left / 2, top / 2 }, { (uint32_t)((right + 1) / 2 - left / 2), (uint32_t)((bottom + 1) / 2 - top / 2) } });
        m_worldViews.places.push_back({ { startX, startY }, { x, y } });
        sScreenMovement movement = {};
        const sSceneCamera *const old = m_hasLast && camera.before >= 0 ? &before.m_cameras[(size_t)camera.before] : 0;
        const bool known = old && old->area.x == shown.x && old->area.y == shown.y && old->area.w == shown.w && old->area.h == shown.h &&
                           FindScreenMovement(m_toPicture[(size_t)item.camera], GetToPicture(*old), movement);
        m_worldViews.movements.push_back(movement);
        m_worldViews.known.push_back(known);
    }
    if (m_moved < 0)
        return;
    // The sky has a camera of its own, but the same part of the picture.
    float place[2];
    FindPixelPlace(m_numPictures % CountPlaces(), place);
    for (size_t i = 0; i < scene.m_cameras.size(); i++)
        for (size_t j = 0; j < scene.m_cameras.size(); j++) {
            const cRect &area = scene.m_cameras[i].area, &world = scene.m_cameras[j].area;
            if (m_cameraShadows[j].rays >= 0 && area.x == world.x && area.y == world.y && area.w == world.w && area.h == world.h) {
                const cRect drawn = GetDrawnArea(area, GetPart());
                m_worldViews.jitters[i] = { place[0] * 2.0f / (float)drawn.w, place[1] * 2.0f / (float)drawn.h };
            }
        }
}

void cModernRenderer::DrawMoved(VkCommandBuffer commands)
{
    VkRenderingAttachmentInfo moved = {}, depth = {};
    moved.sType = depth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    moved.imageView = m_graph.GetView(m_moved);
    moved.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
    moved.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    moved.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    moved.clearValue.color = { { 100.0f, 100.0f, 0.0f, 0.0f } };        // STANDS in moved.glsl
    depth.imageView = m_graph.GetView(m_depth);
    depth.imageLayout = VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL;
    depth.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_NONE;
    VkRenderingInfo drawing = {};
    drawing.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    drawing.renderArea = { { 0, 0 }, { (uint32_t)DrawnWidth(), (uint32_t)DrawnHeight() } };
    drawing.layerCount = 1;
    drawing.colorAttachmentCount = 1;
    drawing.pColorAttachments = &moved;
    drawing.pDepthAttachment = &depth;
    vk.CmdBeginRendering(commands, &drawing);
    m_objects.DrawMoved(commands, DrawnWidth(), DrawnHeight());
    vk.CmdEndRendering(commands);
}

void cModernRenderer::DrawSteady(VkCommandBuffer commands)
{
    const int width = DrawnWidth(), height = DrawnHeight();
    const sSteadyValues same = { 0, { 0, 0, width, height }, -1, (uint32_t)m_lightNowPlace, (uint32_t)m_depthPlace, (uint32_t)m_movedPlace, (uint32_t)m_lastPlace };
    std::vector<sSteadyValues> values(m_enclosedViews.size(), same);
    std::vector<cVulkanScreenPass::sPart> parts = { { { { 0, 0 }, { (uint32_t)width, (uint32_t)height } }, &same } };
    for (size_t i = 0; i < values.size(); i++) {
        const VkRect2D &view = m_steadyViews[i];
        if (!m_worldViews.known[i])
            continue;
        values[i].movements = m_objects.GetMovements();
        values[i].camera = (int32_t)i;
        const int32_t area[4] = { view.offset.x, view.offset.y, (int32_t)view.extent.width, (int32_t)view.extent.height };
        memcpy(values[i].area, area, sizeof(area));
        if (view.extent.width == (uint32_t)width && view.extent.height == (uint32_t)height)
            parts.clear();              // nothing is left for the first
        parts.push_back({ view, &values[i] });
    }
    m_stay.Draw(commands, m_graph.GetView(m_steady), m_width, m_height, m_textureTable.m_set, parts);
}

int cModernRenderer::WantedLevel()
{
    return PortOption_Get(OPTION_QUALITY) - 1;
}

float cModernRenderer::GetWantedPart() const
{
    static const float parts[] = { 1.0f, 1.0f / 1.5f, 1.0f / 1.7f, 0.5f };      // quality, balanced and performance as in FSR
    return m_followsRays || ChecksRays() ? 1.0f : parts[PortOption_Get(OPTION_UPSCALING)];
}

void cModernRenderer::FindFsrViews()
{
    m_fsrViews.clear();
    if (!m_usesFsr)
        return;
    float place[2];
    FindPixelPlace(m_numPictures % CountPlaces(), place);
    for (size_t i = 0; i < m_steadyViews.size(); i++)
        m_fsrViews.push_back({ m_steadyViews[i], m_seenViews[i], m_worldViews.rays[i], { place[0], place[1] }, (float)CountPlaces(), m_worldViews.known[i] ? (int)i : -1 });
    if (!m_fsr.Prepare(m_fsrViews))
        m_fsrViews.clear();
}

void cModernRenderer::DrawFsr(VkCommandBuffer commands)
{
    if (!m_fsrViews.empty())
        m_fsr.Draw(commands, m_textureTable.m_set, m_fsrViews, { m_objects.GetMovements(), m_lightNowPlace, m_depthPlace, m_movedPlace });
}

void cModernRenderer::Enlarge(VkCommandBuffer commands)
{
    if (!m_fsrViews.empty() && m_fsrViews[0].to.extent.width == (uint32_t)m_width && m_fsrViews[0].to.extent.height == (uint32_t)m_height)
        return;                         // nothing of it would be seen
    const uint32_t small = (uint32_t)(m_usesFsr ? m_lightNowPlace : m_smallPlace);
    std::vector<sEnlargeValues> values;
    std::vector<cVulkanScreenPass::sPart> parts;
    values.reserve(m_seenViews.size() + 1);     // `parts` points into it
    values.push_back({ { 0, 0, DrawnWidth(), DrawnHeight() }, { 0, 0, m_width, m_height }, small });
    parts.push_back({ { { 0, 0 }, { (uint32_t)m_width, (uint32_t)m_height } }, &values.back() });
    for (size_t i = 0; i < m_seenViews.size(); i++) {
        const VkRect2D &from = m_steadyViews[i], &to = m_seenViews[i];
        if (to.extent.width == (uint32_t)m_width && to.extent.height == (uint32_t)m_height)
            break;                      // the first one is the same
        values.push_back({ { from.offset.x, from.offset.y, (int32_t)from.extent.width, (int32_t)from.extent.height },
                           { to.offset.x, to.offset.y, (int32_t)to.extent.width, (int32_t)to.extent.height }, small });
        parts.push_back({ to, &values.back() });
    }
    m_enlarge.Draw(commands, m_graph.GetView(m_large), m_width, m_height, m_textureTable.m_set, parts);
}

void cModernRenderer::CheckRays(VkCommandBuffer commands)
{
    if (m_objects.GetRayScene() == 0)
        return;
    for (size_t i = 0; i < m_steadyViews.size(); i++) {
        const VkRect2D &view = m_steadyViews[i];
        const sEye &eye = m_eyes[i];
        const sRayCheckValues values = { m_objects.GetRayScene(), m_rayCounts.address, m_worldViews.rays[i], { eye.place[0], eye.place[1], eye.place[2] },
                                         { view.offset.x, view.offset.y, (int32_t)view.extent.width, (int32_t)view.extent.height }, (uint32_t)m_depthPlace };
        m_checkRays.Run(commands, m_textureTable.m_set, &values, (int)(view.extent.width + 7) / 8, (int)(view.extent.height + 7) / 8);
    }
    if (++m_numChecked % 60 == 0)
        TellRays();
}

sRayValues cModernRenderer::GetRayValues(size_t number) const
{
    const VkRect2D &view = m_steadyViews[number];
    const sEye &eye = m_eyes[number];
    const cVulkanObjects::sRayTables &tables = m_objects.GetRayTables();
    return { m_objects.GetRayScene(), tables.things, m_hits.block < 0 ? 0 : m_hitMemory.GetAddress(m_hits), tables.objects, tables.materials, m_worldViews.rays[number], { eye.place[0], eye.place[1], eye.place[2] },
             { view.offset.x, view.offset.y }, { (int32_t)view.extent.width, (int32_t)view.extent.height }, (uint32_t)m_width, (uint32_t)RAY_FLAT << std::min(number, (size_t)MOST_RAY_CAMERAS - 1), 0 };
}

// What a lamp sends at the distance 1, if its light gets weaker with the square of it. At half its range it is as bright as in 2001, see GetLamp in paths.comp.
static int GetLampLight(const sLightSettings &lamp, float (&light)[3])
{
    const float half = lamp.range * 0.5f, fade = (1.0f - 0.0625f) * (1.0f - 0.0625f), seen = fade / (half * lamp.attenuation), more = half * half / fade;
    const float colours[3] = { lamp.diffuse.r, lamp.diffuse.g, lamp.diffuse.b };
    for (int i = 0; i < 3; i++)
        light[i] = ToLight(colours[i] * seen) * more;
    return light[0] + light[1] + light[2] > 0.0f;
}

// Of the lights from far away only the brightest is the sun. The others stood for the light of the sky, which is found here.
void cModernRenderer::FindLamps(const cScene &scene)
{
    const float SUN_RADIUS = 0.025f, LAMP_RADIUS = 1.0f;        // the sun as wide as in shadow.glsl
    m_lamps.clear();
    for (size_t i = 0; i < scene.m_allLights.size(); i++) {
        const sLightSettings &light = scene.m_allLights[i].settings;
        const bool isSun = light.type == LIGHT_DIRECTIONAL;
        if (isSun ? (int)i != scene.m_sun : !(light.range > 0.0f) || !(light.attenuation > 0.0f))
            continue;
        cReference::sLamp lamp = { { light.position.x, light.position.y, light.position.z }, isSun ? SUN_RADIUS : LAMP_RADIUS, {}, isSun ? 0.0f : light.range, {}, { 0.0f, -2.0f, 1.0f } };
        if (light.type != LIGHT_POINT) {
            const Vector &way = light.direction;
            const float size = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
            if (!(size > 0.0f))
                continue;
            float (&to)[3] = isSun ? lamp.place : lamp.direction;
            const float part = (isSun ? -1.0f : 1.0f) / size;
            to[0] = way.x * part;
            to[1] = way.y * part;
            to[2] = way.z * part;
        }
        if (light.type == LIGHT_SPOT) {
            lamp.cone[0] = cosf(light.cone.theta * 0.5f);
            lamp.cone[1] = cosf(light.cone.phi * 0.5f);
            lamp.cone[2] = light.cone.falloff;
        }
        const float colours[3] = { light.diffuse.r, light.diffuse.g, light.diffuse.b };
        for (int k = 0; k < 3 && isSun; k++)
            lamp.light[k] = ToLight(colours[k]);
        if (isSun ? lamp.light[0] + lamp.light[1] + lamp.light[2] > 0.0f : GetLampLight(light, lamp.light))
            m_lamps.push_back(lamp);
    }
}

// Before the picture, as its commands would be too many for one go.
void cModernRenderer::FollowPaths()
{
    if (m_objects.GetRayScene() == 0 || m_steadyViews.empty())
        return;
    cTimed timed("Paths of light");
    std::vector<sRayValues> cameras;
    for (size_t i = 0; i < m_steadyViews.size(); i++)
        cameras.push_back(GetRayValues(i));
    m_sender.Send();
    m_reference.Follow(m_rays, m_textureTable.m_set, cameras, m_lamps, m_sceneSum, !WantsReference() ? 0 : CmdLine_HasArg("/pictures") && !m_isSaved ? 1 : std::max(CmdLine_GetArgInt("/reference"), 1));
    m_showsPaths = WantsReference() || m_reference.GetNumber() >= FEWEST_SHOWN;
}

void cModernRenderer::FindHits(VkCommandBuffer commands)
{
    if (m_objects.GetRayScene() == 0 || m_showsPaths)
        return;
    WaitForMemory(commands, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0);        // for the picture before
    for (size_t i = 0; i < m_steadyViews.size(); i++) {
        const sRayValues values = GetRayValues(i);
        m_findHits.Run(commands, m_textureTable.m_set, &values, (values.size[0] + 7) / 8, (values.size[1] + 7) / 8);
    }
    WaitForMemory(commands, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
}

void cModernRenderer::ShowHits(VkCommandBuffer commands)
{
    if (m_showsPaths)
        return;
    std::vector<sRayValues> values;
    std::vector<cVulkanScreenPass::sPart> parts;
    values.reserve(m_steadyViews.size());       // `parts` points into it
    for (size_t i = 0; i < m_steadyViews.size() && m_objects.GetRayScene() != 0; i++) {
        values.push_back(GetRayValues(i));
        parts.push_back({ m_steadyViews[i], &values.back() });
    }
    m_showHits.Draw(commands, m_graph.GetView(m_light), m_width, m_height, m_textureTable.m_set, parts, true);
}

// Of all pictures so far that the graphics card is done with, more or less. A test may end the game at once, so it cannot wait for that.
void cModernRenderer::TellRays() const
{
    static const char *const names[6] = { "the same", "only drawn", "only met", "met before", "met behind", "nothing" };
    uint32_t counts[6];
    memcpy(counts, m_rayCounts.data, sizeof(counts));
    double all = 0.0;
    for (const uint32_t count : counts)
        all += count;
    fprintf(stderr, "Rays:");
    for (int i = 0; i < 6 && all > 0.0; i++)
        fprintf(stderr, " %s %.3f%%%s", names[i], counts[i] * 100.0 / all, i < 5 ? "," : "");
    if (HasSoftRays()) {
        fprintf(stderr, ". %d things, %d meshes, %d built, %d adapted, by ourselves\n", m_softRays.m_numThings, m_softRays.m_numMeshes, m_softRays.m_numBuilt, m_softRays.m_numAdapted);
        return;
    }
    fprintf(stderr, ". %d things, %d meshes, %d built, %d adapted, %.1f MB\n", m_rays.m_numThings, m_rays.m_numMeshes, m_rays.m_numBuilt, m_rays.m_numAdapted,
            (double)m_rays.m_size / 1048576.0);
}

void cModernRenderer::TellMemory() const
{
    Times_Memory("Images", m_graph.GetTaken(), m_graph.GetTaken());
    m_textureTable.TellMemory();
    if (HasProbes())
        Times_Memory("Light probes", m_probes.GetTaken(), m_probes.GetTaken());
    if (m_reference.IsOn())
        Times_Memory("Sums", m_reference.GetTaken(), m_reference.GetTaken());
    m_objects.TellMemory();
    if (m_device.m_hasRays)
        m_rays.TellMemory();
    if (HasSoftRays())
        m_softRays.TellMemory();
    if (m_hitMemory.GetTaken() != 0)
        Times_Memory("What rays meet", m_hitMemory.GetUsed(), m_hitMemory.GetTaken());
}

void cModernRenderer::DrawSolid(VkCommandBuffer commands)
{
    VkRenderingAttachmentInfo depth = {};
    depth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    depth.imageView = m_graph.GetView(m_solid);
    depth.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
    depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    depth.clearValue.depthStencil = { 1.0f, 0 };
    const int width = (DrawnWidth() + 1) / 2, height = (DrawnHeight() + 1) / 2;
    VkRenderingInfo drawing = {};
    drawing.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    drawing.renderArea = { { 0, 0 }, { (uint32_t)width, (uint32_t)height } };
    drawing.layerCount = 1;
    drawing.pDepthAttachment = &depth;
    vk.CmdBeginRendering(commands, &drawing);
    m_objects.DrawSolid(commands, width, height);
    vk.CmdEndRendering(commands);
}

void cModernRenderer::DrawOcclusion(VkCommandBuffer commands, int smooth)
{
    std::vector<sOcclusionValues> values;
    std::vector<cVulkanScreenPass::sPart> parts;
    values.reserve(m_enclosedViews.size());     // `parts` points into it
    for (size_t i = 0; i < m_enclosedViews.size(); i++) {
        const VkRect2D &view = m_enclosedViews[i];
        values.push_back({ m_worldViews.rays[i], { view.offset.x, view.offset.y, (int32_t)view.extent.width, (int32_t)view.extent.height },
                           m_worldViews.places[i], (uint32_t)m_worldViews.solid, (uint32_t)m_rawPlace, {}, -1, 0 });
        if (HasBounces() && m_worldViews.known[i]) {
            const VkDeviceAddress movements = m_objects.GetMovements();
            values.back().movements[0] = (uint32_t)movements;
            values.back().movements[1] = (uint32_t)(movements >> 32);
            values.back().camera = (int32_t)i;
            values.back().before = (uint32_t)m_lastPlace;
        }
        parts.push_back({ view, &values.back() });
    }
    (smooth ? m_smooth : m_enclose).Draw(commands, m_graph.GetView(smooth ? m_free : m_raw), (m_width + 1) / 2, (m_height + 1) / 2, m_textureTable.m_set, parts);
}

void cModernRenderer::DrawBeams(VkCommandBuffer commands)
{
    const float THICK = 1.0f / 350.0f;
    std::vector<sBeamsValues> values;
    std::vector<cVulkanScreenPass::sPart> parts;
    values.reserve(m_enclosedViews.size());     // `parts` points into it
    const VkDeviceAddress tiles = m_objects.GetTiles();
    for (size_t i = 0; i < m_enclosedViews.size() && tiles != 0; i++) {
        if (m_firstTiles[i] < 0)
            continue;
        const VkRect2D &view = m_enclosedViews[i];
        const sEye &eye = m_eyes[i];
        values.push_back({ m_worldViews.rays[i], { view.offset.x, view.offset.y, (int32_t)view.extent.width, (int32_t)view.extent.height }, m_worldViews.places[i],
                           (uint32_t)m_worldViews.solid, { (uint32_t)tiles, (uint32_t)(tiles >> 32) }, { eye.place[0], eye.place[1], eye.place[2] }, { m_sunWay[0], m_sunWay[1], m_sunWay[2] },
                           (uint32_t)m_shadowPlace, (uint32_t)m_firstTiles[i], THICK, m_numPictures });
        parts.push_back({ view, &values.back() });
    }
    if (!parts.empty())
        m_beams.Draw(commands, m_graph.GetView(m_beamsMap), (m_width + 1) / 2, (m_height + 1) / 2, m_textureTable.m_set, parts);
}

void cModernRenderer::AddBeams(VkCommandBuffer commands)
{
    // The haze has the colour of the sky close to the horizon.
    const float STRONG = 0.8f, (&horizon)[3] = m_skyLight.horizon, most = std::max(horizon[0], std::max(horizon[1], horizon[2]));
    float light[3];
    for (int i = 0; i < 3; i++)
        light[i] = most > 0.0f ? m_sunLight[i] * STRONG * horizon[i] / most : 0.0f;
    std::vector<sShineValues> values;
    std::vector<cVulkanScreenPass::sPart> parts;
    values.reserve(m_enclosedViews.size());     // `parts` points into it
    for (size_t i = 0; i < m_enclosedViews.size() && m_objects.GetTiles() != 0; i++) {
        if (m_firstTiles[i] < 0)
            continue;
        const VkRect2D &view = m_enclosedViews[i];
        const sScreenRays &rays = m_worldViews.rays[i];
        values.push_back({ { view.offset.x, view.offset.y, (int32_t)view.extent.width, (int32_t)view.extent.height }, { rays.nearness[0], rays.nearness[1] },
                           { light[0], light[1], light[2] }, (uint32_t)m_depthPlace, (uint32_t)m_worldViews.solid, (uint32_t)m_beamsPlace });
        parts.push_back({ m_steadyViews[i], &values.back() });
    }
    if (!parts.empty())
        m_shine.Draw(commands, m_graph.GetView(m_light), m_width, m_height, m_textureTable.m_set, parts, true);
}

// The part of the picture where a ball is, `middle` counted from nowhere. 0 = nowhere. All of `view` if the camera is in it or it is partly behind.
static int FindBallOnPicture(const sMatrix4 &toPicture, const float (&middle)[3], float radius, const sPixelPlaces &pixels, const VkRect2D &view, VkRect2D &area)
{
    float low[2] = { 1.0e9f, 1.0e9f }, high[2] = { -1.0e9f, -1.0e9f };
    int numBehind = 0;
    for (int corner = 0; corner < 8; corner++) {
        float place[3], shown[4];
        for (int i = 0; i < 3; i++)
            place[i] = middle[i] + ((corner >> i) & 1 ? radius : -radius);
        for (int i = 0; i < 4; i++)
            shown[i] = place[0] * toPicture.m[0][i] + place[1] * toPicture.m[1][i] + place[2] * toPicture.m[2][i] + toPicture.m[3][i];
        if (shown[3] < 0.1f) {
            numBehind++;
            continue;
        }
        for (int i = 0; i < 2; i++) {
            const float pixel = (shown[i] / shown[3] - pixels.start[i]) / pixels.step[i];
            low[i] = std::min(low[i], pixel);
            high[i] = std::max(high[i], pixel);
        }
    }
    area = view;
    if (numBehind > 0)
        return numBehind < 8;
    const float sides[2][2] = { { (float)view.offset.x, (float)(view.offset.x + (int)view.extent.width) }, { (float)view.offset.y, (float)(view.offset.y + (int)view.extent.height) } };
    int from[2], to[2];
    for (int i = 0; i < 2; i++) {
        from[i] = (int)std::clamp(low[i] - 1.0f, sides[i][0], sides[i][1]);     // one more, as the picture trembles for smooth edges
        to[i] = (int)std::clamp(high[i] + 3.0f, sides[i][0], sides[i][1]);
        if (from[i] >= to[i])
            return 0;
    }
    area = { { from[0], from[1] }, { (uint32_t)(to[0] - from[0]), (uint32_t)(to[1] - from[1]) } };
    return 1;
}

void cModernRenderer::FindGlows(const cScene &scene)
{
    // Haze sends little light aside. The beams of searchlights are there to be seen, so they get more. Less than LEAST nobody sees.
    const float THICK = 1.0f / 8000.0f, SPOT = 8.0f, LEAST = 0.0005f;
    m_glows.clear();
    if (!HasBeams())
        return;
    for (size_t camera = 0; camera < m_cameraShadows.size(); camera++) {
        const int number = m_cameraShadows[camera].rays;
        if (number < 0)
            continue;
        const VkRect2D &view = m_steadyViews[(size_t)number];
        const sEye &eye = m_eyes[(size_t)number];
        // From the pixels of the small picture to those of the large one
        sPixelPlaces pixels = m_worldViews.places[(size_t)number];
        for (int i = 0; i < 2; i++) {
            pixels.start[i] -= pixels.step[i] * 0.25f;
            pixels.step[i] *= 0.5f;
        }
        for (const sSceneLight &light : scene.m_allLights) {
            const sLightSettings &lamp = light.settings;
            sGlow glow = { {}, { m_worldViews.rays[(size_t)number], pixels, {}, lamp.range, {}, {}, { -2.0f, -2.0f, 1.0f }, 0, m_numPictures } };
            sGlowValues &values = glow.values;
            if (lamp.type == LIGHT_DIRECTIONAL || !(lamp.range > 0.0f) || !(lamp.attenuation > 0.0f) || !GetLampLight(lamp, values.light))
                continue;
            for (float &part : values.light)
                part *= lamp.type == LIGHT_SPOT ? THICK * SPOT : THICK;
            if (std::max(values.light[0], std::max(values.light[1], values.light[2])) < LEAST)
                continue;
            const float place[3] = { lamp.position.x, lamp.position.y, lamp.position.z };
            if (!FindBallOnPicture(m_toPicture[camera], place, lamp.range, pixels, view, glow.area))
                continue;
            for (int i = 0; i < 3; i++)
                values.lamp[i] = place[i] - eye.place[i];
            if (lamp.type == LIGHT_SPOT) {
                const Vector &way = lamp.direction;
                const float size = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
                if (!(size > 0.0f))
                    continue;
                values.direction[0] = way.x / size;
                values.direction[1] = way.y / size;
                values.direction[2] = way.z / size;
                values.cone[0] = cosf(lamp.cone.theta * 0.5f);
                values.cone[1] = cosf(lamp.cone.phi * 0.5f);
                values.cone[2] = lamp.cone.falloff;
            }
            m_glows.push_back(glow);
        }
    }
}

void cModernRenderer::AddGlows(VkCommandBuffer commands)
{
    std::vector<cVulkanScreenPass::sPart> parts;
    for (sGlow &glow : m_glows) {
        glow.values.depth = (uint32_t)m_depthPlace;
        parts.push_back({ glow.area, &glow.values });
    }
    if (!parts.empty())
        m_glow.Draw(commands, m_graph.GetView(m_light), m_width, m_height, m_textureTable.m_set, parts, true);
}

void cModernRenderer::DrawSunShadows(VkCommandBuffer commands)
{
    VkRenderingAttachmentInfo depth = {};
    depth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    depth.imageView = m_graph.GetView(m_shadowMap);
    depth.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
    depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    depth.clearValue.depthStencil = { 1.0f, 0 };
    VkRenderingInfo drawing = {};
    drawing.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    drawing.renderArea = { { 0, 0 }, { (uint32_t)m_shadowSize, (uint32_t)cSunShadows::GetHeight(m_shadowSize) } };
    drawing.layerCount = 1;
    drawing.pDepthAttachment = &depth;
    vk.CmdBeginRendering(commands, &drawing);
    m_objects.DrawShadows(commands);
    vk.CmdEndRendering(commands);
}

void cModernRenderer::DrawWorld(VkCommandBuffer commands)
{
    VkRenderingAttachmentInfo light = {}, depth = {};
    light.sType = depth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    light.imageView = m_graph.GetView(m_light);
    depth.imageView = m_graph.GetView(m_depth);
    light.imageLayout = depth.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
    light.loadOp = depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    light.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;           // for the overlays
    memcpy(light.clearValue.color.float32, m_clearColour, sizeof(m_clearColour));        // hardly ever seen, the scene clears it itself
    if (CmdLine_HasArg("/testgraph"))           // the background of a race is black, and so is an image in which nothing has arrived
        light.clearValue.color = { { 0.25f, 0.5f, 0.75f, 1.0f } };
    depth.clearValue.depthStencil = { 1.0f, 0 };
    VkRenderingInfo drawing = {};
    drawing.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    drawing.renderArea = { { 0, 0 }, { (uint32_t)DrawnWidth(), (uint32_t)DrawnHeight() } };
    drawing.layerCount = 1;
    drawing.colorAttachmentCount = 1;
    drawing.pColorAttachments = &light;
    drawing.pDepthAttachment = drawing.pStencilAttachment = &depth;
    vk.CmdBeginRendering(commands, &drawing);
    if (!CmdLine_HasArg("/testgraph"))
        m_objects.Draw(commands, DrawnWidth(), DrawnHeight(), 0);
    vk.CmdEndRendering(commands);
}

void cModernRenderer::DrawOver(VkCommandBuffer commands)
{
    if (CmdLine_HasArg("/testgraph") || m_hidesOver)
        return;
    VkRenderingAttachmentInfo colour = {}, depth = {};
    colour.sType = depth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    colour.imageView = m_graph.GetView(m_shown);
    depth.imageView = m_graph.GetView(m_depth);
    colour.imageLayout = depth.imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
    colour.loadOp = depth.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    if (GetPart() < 1.0f) {             // of another size. Nothing that lies over a world is hidden by it
        depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depth.clearValue.depthStencil = { 1.0f, 0 };
    }
    VkRenderingInfo drawing = {};
    drawing.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    drawing.renderArea = { { 0, 0 }, { (uint32_t)m_width, (uint32_t)m_height } };
    drawing.layerCount = 1;
    drawing.colorAttachmentCount = 1;
    drawing.pColorAttachments = &colour;
    drawing.pDepthAttachment = drawing.pStencilAttachment = &depth;
    vk.CmdBeginRendering(commands, &drawing);
    m_objects.Draw(commands, m_width, m_height, 1);
    vk.CmdEndRendering(commands);
}

void cModernRenderer::CopyWhole(VkCommandBuffer commands, int from, int to)
{
    VkImageBlit copy = {};
    copy.srcSubresource = copy.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    copy.srcOffsets[1] = copy.dstOffsets[1] = { m_width, m_height, 1 };
    vk.CmdBlitImage(commands, m_graph.GetImage(from), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, m_graph.GetImage(to), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy,
                    VK_FILTER_NEAREST);
}

int cModernRenderer::ReadImage(VkImage image, int side, int level, int width, int height, unsigned char *pixels, size_t pixelSize)
{
    const VkCommandBuffer commands = Commands();
    const size_t size = (size_t)width * (size_t)height * pixelSize;
    sVulkanMapped buffer;
    if (commands == VK_NULL_HANDLE || !buffer.Make(m_device, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_CACHED_BIT))
        return 0;
    VkBufferImageCopy copy = {};
    copy.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)level, (uint32_t)side, 1 };
    copy.imageExtent = { (uint32_t)width, (uint32_t)height, 1 };
    vk.CmdCopyImageToBuffer(commands, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer.buffer, 1, &copy);
    VkMemoryBarrier2 barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
    VkDependencyInfo order = {};
    order.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    order.memoryBarrierCount = 1;
    order.pMemoryBarriers = &barrier;
    vk.CmdPipelineBarrier2(commands, &order);
    const int good = Finish();
    if (good)
        memcpy(pixels, buffer.data, size);
    buffer.Delete(m_device);
    return good;
}

unsigned char *cModernRenderer::ReadPicture(unsigned char *pixels, int &pitch)
{
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE || !m_graph.IsMade())
        return 0;
    m_showsPlain = m_isHdr;
    DrawPicture(commands);
    m_showsPlain = 0;
    pitch = m_width * 4;
    return ReadImage(m_graph.GetImage(m_still), 0, 0, m_width, m_height, pixels) ? pixels : 0;
}

// Asked for every picture: the owner of the screen can change it at any time, and move the window to another one.
void cModernRenderer::FindBrightness()
{
    const float MOST = 10.0f;           // of any use: nothing in the worlds is so much brighter than white
    const float before[2] = { m_white, m_peak };
    PlatformWindowHdr(m_white, m_peak);
    if (CmdLine_HasArg("/hdrwhite"))
        m_white = (float)CmdLine_GetArgInt("/hdrwhite");
    if (CmdLine_HasArg("/hdrpeak"))     // also in candela per square metre
        m_peak = (float)CmdLine_GetArgInt("/hdrpeak") / std::max(m_white, 1.0f);
    m_white = std::clamp(m_white, 40.0f, 1000.0f);
    m_peak = std::clamp(m_peak, 1.0f, MOST);
    if (m_white != before[0] || m_peak != before[1])
        Log("HDR: white has %.0f and the brightest light %.0f candela per square metre", (double)m_white, (double)(m_white * m_peak));
    m_window.TellBrightness(m_white * m_peak);
}

void cModernRenderer::DrawOutput(VkCommandBuffer commands)
{
    const sOutputValues values = { (uint32_t)m_shownPlace, (int32_t)m_window.Colours(), m_white, m_peak };
    m_output.Draw(commands, m_graph.GetView(m_sent), m_width, m_height, m_textureTable.m_set, { { { { 0, 0 }, { (uint32_t)m_width, (uint32_t)m_height } }, &values } });
}

int cModernRenderer::WriteOutput(const char *name)
{
    const VkCommandBuffer commands = Commands();
    if (commands == VK_NULL_HANDLE || !m_isHdr || !m_graph.IsMade())
        return 0;
    DrawPicture(commands);
    std::vector<unsigned char> pixels((size_t)m_width * (size_t)m_height * 8);
    if (!ReadImage(m_graph.GetImage(m_sent), 0, 0, m_width, m_height, pixels.data(), 8))
        return 0;
    FILE *const file = fopen(name, "wb");
    if (file == 0)
        return 0;
    const int good = fwrite(pixels.data(), 1, pixels.size(), file) == pixels.size();
    return fclose(file) == 0 && good;
}

int cModernRenderer::DisplayBackSurface()
{
    if (m_isHdr)
        FindBrightness();
    CompleteScene();
    FinishScene();
    m_hidesOver = IsPhotoWanted() && StandsStill() && IsPhotoReady();
    char name[32];
    if (StateHash_PictureDue(name)) {
        WriteScene(name);
        char output[256];
        if (CmdLine_GetArgValue("/hdrfile", output, (int)sizeof(output)) && !WriteOutput(output))
            fprintf(stderr, "HDR: \"%s\" could not be written\n", output);
        m_isSaved = 1;
        if (!CmdLine_HasArg("/hdrfile"))        // the scene is drawn once, for one of them
            SavePicture(name);
        m_isSaved = 0;
        char light[256];
        if (WantsReference() && CmdLine_GetArgValue("/light", light, (int)sizeof(light)) && !m_reference.Write(light))
            fprintf(stderr, "Reference: \"%s\" could not be written\n", light);
        if (CmdLine_HasArg("/checkvulkan")) {
            float exposures[2] = {};            // written by the graphics card
            if (m_exposures.data)
                memcpy(exposures, m_exposures.data, sizeof(exposures));
            fprintf(stderr, "Vulkan objects: %d drawn with %d commands, %d into the sun's shadows, lamp %d, exposure %.2f %.2f\n", m_objects.m_numDrawn, m_objects.m_numCommands, m_objects.m_numShadows, GetLamp(), (double)exposures[0],
                    (double)exposures[1]);
            fprintf(stderr, "Light of the sky:");
            for (const float (&way)[3] : m_skyLight.way)
                fprintf(stderr, " %.2f %.2f %.2f,", (double)way[0], (double)way[1], (double)way[2]);
            fprintf(stderr, " horizon %.2f %.2f %.2f\n", (double)m_skyLight.horizon[0], (double)m_skyLight.horizon[1], (double)m_skyLight.horizon[2]);
        }
    }
    SaveWantedPhoto();
    m_hidesOver = 0;
    const VkCommandBuffer commands = Commands();
    if (commands != VK_NULL_HANDLE && m_graph.IsMade()) {
        DrawPicture(commands);
        cRect area(0, 0, 0, 0);         // stays empty while the window is minimised
        PlacePicture(area);
        m_sender.Send();
        m_window.Show(m_graph.GetImage(m_sent), m_width, m_height, { area.x, area.y, area.w, area.h });
        m_drawn = 0;
        if (gTimesActive) {             // otherwise its time would be lost in whichever call has to wait for it
            cTimed timed("Waiting for the graphics chip");
            if (m_device.WaitIdle())
                m_graph.ReadTimes();
            TellMemory();
        }
    }
    if (m_device.IsLost()) {
        Restart();
    } else if (m_makesAnew) {           // between two pictures, nothing is begun
        Log("The modern renderer is made anew with other options");
        MakeAnew();
    } else if (m_goodPictures < 100) {
        m_goodPictures++;
    }
    m_makesAnew = 0;
    return 1;
}

cRenderer *GetModernRenderer()
{
    static cModernRenderer renderer(0);
    return &renderer;
}

cRenderer *GetPathRenderer()
{
    static cModernRenderer renderer(1);
    return &renderer;
}
