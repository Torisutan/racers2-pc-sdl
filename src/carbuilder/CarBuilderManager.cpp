// Car Builder Manager.cpp — cCarBuilderManager::GetStoredWheelModel (PC reconstruction).
// PS2 oracle: Car Builder Manager.cpp. See include/CarBuilderManager.h. Backend: base.

#include "CarBuilderManager.h"
#include "PortableMaths.h"
#include "LegoCar.h"   // gLegoWheelModelFileNames (0x0056d998, Lego Car.cpp)
#include "MathsConstants.h"
#include "Lighting.h"   // cLight::SwitchLight 0x004bed30 plus cAmbientLight/cDirectionalLight::SetLightInfo (all PS2-attested)
#include "MiniFigConstants.h"
#include "RGBA.h"
#include "FloatToInt.h"
// ----------------------------------------------------------------------------------------------
// DATA OWNED BY THE `Car Builder.cpp` COMPILAND (LR2.MAP names all eight below in that TU). No src file
// exists for Car Builder.cpp yet -- cCarBuilderManager methods from BOTH Car Builder.cpp and
// Car Builder Manager.cpp already live in this file (see the SaveCarToGarage note below), so the data
// goes here too. TODO: move with those methods if a Car Builder.cpp TU is ever opened.
//
// CarDisplayInfo is a genuine constant: .rdata on PC (0x005327d0) as well as .rodata on PS2 (304 bytes
// = 76 floats), no WRITE xref. The values below are read straight out of the image, 8 per line; the
// consumer indexes pairs (CarDisplayInfo[k*2], the leading float is the display scale) with k <= 0x25,
// so 76 entries is exactly the extent the map attests.
static const float CarDisplayInfo[76] = {
    1.2f, 0.0f, 1.0f, 0.5f, 1.0f, 0.7f, 1.4f, 0.2f,
    0.9f, 0.0f, 1.0f, 0.0f, 0.9f, 1.2f, 1.3f, 0.5f,
    1.3f, 0.2f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.6f,
    1.0f, 0.6f, 0.9f, 0.0f, 0.9f, 1.8f, 1.3f, 0.2f,
    1.3f, 0.3f, 1.3f, 0.4f, 1.0f, 0.4f, 1.0f, 0.0f,
    1.1f, 0.5f, 1.1f, 1.0f, 1.0f, 0.0f, 1.4f, 0.2f,
    1.5f, 0.5f, 1.2f, 0.2f, 1.2f, 0.0f, 1.1f, -0.3f,
    1.5f, 0.0f, 1.2f, 0.3f, 1.2f, 0.4f, 1.3f, 0.8f,
    1.2f, 0.5f, 1.1f, -0.1f, 1.1f, 0.2f, 1.1f, 0.1f,
    1.0f, 0.3f, 0.8f, -0.4f
};   // 0x005327d0  (LR2.MAP .rodata 0x38a170, 304 bytes)

// The seven camera/car placement Vectors are ORACLE-NAMED in the same TU and PS2 keeps them in .rodata,
// but on PC they sit in .data (0x00571470..0x005715e8) and every one reads 0x00000000 in the image:
// they are written by MSVC static-initialiser stubs in the run at 0x004674e0..0x0046779f -- one stub per
// object, e.g. 0x004674f0 stores {0.0, -10.0, 10.0} into CarBuilderCarPosition and 0x00467760 stores
// {0.0, 1000.0, -2000.0} (0xc4fa0000) into CarDisplayCarPosition. Zero is therefore the load-time value and a
// literal initialiser would be a fabrication; the stubs are an un-reconstructed function tranche.
// TODO: implement the stub run. Full evidence: docs/evidence/carbuilder/evidence-sinit-stubs.md --
// 16 stubs, one _initterm group, array 0x0053d740..0x0053d77c, each stub a 0x20-aligned jmp thunk with
// the body at +0x10. Runtime values: TopDownCameraLookOffsetDisplay {0,0,0}, TopDownCameraOffset
// {0,34,0}, CarBuilderCarPosition {0,-10,10}, ThreeDCameraTargetOffset {0,2,0}, ThreeDCameraCircleCentre
// {0,5,0}, TopDownCameraLookOffsetBuild {-0.2,0,0.4}, CarDisplayCarPosition {0,1000,-2000}.
// The same run also fills 0x005714b8 {-1,0,0} and 0x005715d0 {0,1,0}, which stay undefined. LR2.MAP DOES
// name two 12-byte .rodata objects TopDownCameraUpDir @0x38a310 and ThreeDCameraUpDir @0x38a340, and the
// PS2 order [...UpDir 0x38a340][CarDisplayCarPosition 0x38a350] matches the PC order
// [...0x005715d0][CarDisplayCarPosition 0x005715e8], and both are unit vectors used as the `up` argument
// of PointAtThereFromHere in UpdateCameras 0x00469c50 -- so those two PC slots are almost certainly the
// UpDir twins. Binding is still [inferred] (no PC names exist), so no rename here: see queue
// rename-updir-candidates.
//
// 2026-12-09 (Shank-Mods/port1): the seven camera stubs 0x00467580..0x00467670 + 0x00467730 are now
// reconstructed as the ctor-initialised Vectors below (each body: three `mov dword [obj+k],imm32` + ret,
// 0x1f bytes, with its 5-byte jmp thunk 0x10 below). DEFINITION ORDER = STUB ORDER: VC6 emits one
// initializer per object in definition order. The two byte grids 0x00467520/0x00467550
// stand in the run in stub order. The two UpDir names follow the ledger rows and
// the MAP order argument above; binding stays [inferred]. Values match Shank-Mods/racers2 (reference only).
#include "UniqueBlocks.h"   // sBCDGridVector
#include "WheelData.h"

const char *g_chassisNames[41] = {   // 0x00546b94
    "sandy police chassis",
    "Chassis beach bug",
    "Chassis CG4x4",
    "Chassis digger",
    "Chassis dumptruck",
    "Chassis firetruck",
    "Chassis postvan",
    "Sandy Bonus Car",
    "arctic utility chassis",
    "arctic skidoo chassis",
    "arctic buggy chassis",
    "arctic arm vehicle chassis",
    "arctic outpost chassis",
    "arctic small skidoo chassis",
    "arctic surfer",
    "arctic snow plough chassis",
    "adventures brown pickup chassis",
    "Chassis Bugatti",
    "Chassis Cattruck",
    "Chassis dino catcher",
    "chassis dino chasecar",
    "Chassis Jeep",
    "Chassis Tritruck",
    "Chassis Truck",
    "LOM buggy chassis",
    "LOM buggy2 chassis",
    "LOM buggy3 chassis",
    "LOM buggy4 chassis",
    "lom_hover chassis",
    "lom_hover2 chassis",
    "lom_hover3 chassis",
    "lom ATV chassis",
    "chill_chassis",
    "duster_chassis",
    "freeze_chassis",
    "ghost chassis",
    "lightor_chassis",
    "snake_chassis",
    "warrior_chassis",
    "Rocket Racer Chassis",
    0
};

// One record per chassis; the last one has no data of its own.
sWheelData WheelData[41] = {   // 0x00570e08
    sWheelData( 0, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.2f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, -0.05f, 0.0f), Vector(0.8f, 0.0f, 0.8f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, -0.05f, 0.0f), Vector(0.8f, 0.0f, 1.2f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.2f, 0.0f), Vector(0.8f, 0.0f, 1.2f), Vector(0.0f, -0.1f, 0.0f)),
    sWheelData( 0, Vector(0.0f, -0.05f, 0.0f), Vector(0.8f, 0.0f, 0.8f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.1f, 0.0f), Vector(0.8f, 0.0f, 2.0f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, -0.05f, 0.0f), Vector(0.8f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.0f, 0.0f), Vector(1.4f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 9, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
    sWheelData(11, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.4f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.0f, 0.0f), Vector(0.9f, 0.0f, 1.0f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData(12, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
    sWheelData(12, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
    sWheelData(11, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.4f, 0.0f)),
    sWheelData(10, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.4f, 0.0f)),
    sWheelData(12, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
    sWheelData( 1, Vector(0.0f, 0.2f, 0.0f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 1, Vector(0.0f, 0.2f, 0.0f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData(12, Vector(0.0f, 0.0f, 0.0f), Vector(1.6f, 0.0f, 1.5f), Vector(0.0f, -0.3f, 0.0f)),
    sWheelData( 1, Vector(0.0f, 0.2f, 0.5f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 1, Vector(0.0f, 0.1f, 0.1f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 1, Vector(0.0f, 0.0f, 0.0f), Vector(1.0f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData(12, Vector(0.0f, 0.0f, 0.0f), Vector(1.6f, 0.0f, 1.5f), Vector(0.0f, -0.4f, 0.0f)),
    sWheelData( 1, Vector(0.0f, 0.1f, 0.0f), Vector(1.0f, 0.0f, 2.2f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, -0.05f, 0.2f), Vector(0.8f, 0.0f, 1.2f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.0f, 0.4f), Vector(0.8f, 0.0f, 1.1f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.0f, 0.0f), Vector(0.8f, 0.0f, 1.5f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData(13, Vector(0.0f, 0.0f, 0.0f), Vector(1.2f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData(13, Vector(0.0f, 0.0f, 0.0f), Vector(1.2f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData(13, Vector(0.0f, 0.0f, 0.0f), Vector(1.2f, 0.0f, 1.6f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.1f, 0.0f), Vector(0.8f, 0.0f, 0.8f), Vector(0.0f, 0.0f, 0.0f)),
    sWheelData( 2, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
    sWheelData( 6, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
    sWheelData( 3, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
    sWheelData( 7, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
    sWheelData( 4, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
    sWheelData( 8, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, -0.1f, 0.0f)),
    sWheelData( 5, Vector(0.0f, -0.1f, 0.0f), Vector(0.7f, 0.0f, 0.8f), Vector(0.0f, 0.1f, 0.0f)),
    sWheelData( 0, Vector(0.0f, 0.0f, -0.825f), Vector(1.1f, 0.0f, 1.275f), Vector(0.0f, 0.0f, 0.0f)),
};

// sWheelData::sWheelData()  (OG 0x004673e0, 0x22 bytes)
sWheelData::sWheelData()
    : m_kind(0), m_offset(0.0f, 0.0f, 0.0f), m_spread(0.0f, 0.0f, 0.0f), m_seat(0.0f, 0.0f, 0.0f)
{
}

// Car heading slider: right end of its travel, and the limit just short of it. Names [inferred].
static const float CarHeadingY1 = 0.009f;                        // 0x00532900
static const float CarHeadingY2 = 0.055f;                        // 0x00532904
const float CarHeadingRight = 0.9f;                              // 0x00532908
static const float CarHeadingRoom = 0.5f;                        // 0x0053290c
static const float CarHeadingShadow = 0.005f;                    // 0x00532910
static const float CarHeadingScale = 0.71428573f;                // 0x00532914
static const float BricksLeftScale = 0.3f;                       // 0x00532918
static const float CarHeadingLimit = CarHeadingRight - 0.05f;    // 0x00571480
// The two camera windows in fractions of the screen: the top-down view of the car and the 3D view beside it. The
// text stands at the right-hand edge of the 3D window. Names [inferred].
static const float CarBuilderTopDownLeft = 0.015f;               // 0x005327b0
static const float CarBuilderTopDownTop = 0.315f;                // 0x005327b4
static const float CarBuilderTopDownWidth = 0.585f;              // 0x005327b8
static const float CarBuilderTopDownHeight = 0.5f;               // 0x005327bc
static const float CarBuilder3DLeft = 0.615f;                    // 0x005327c0
static const float CarBuilder3DTop = 0.36f;                      // 0x005327c4
static const float CarBuilder3DWidth = 0.365f;                   // 0x005327c8
static const float CarBuilder3DHeight = 0.455f;                  // 0x005327cc
static const float CarBuilderTopDownFov = 15.0f;                 // 0x0053291c
static const float CarBuilder3DFov = 15.0f;                      // 0x00532920
static const float CarBuilderHintTime = 20.0f;                   // 0x00532928  [inferred]
static const float CarBuilderLeaveTime = 5.0f;                   // 0x0053292c  [inferred]
static const sPoint CarBuilderString3DPos(CarBuilder3DLeft + CarBuilder3DWidth, CarBuilder3DTop - 0.08f);   // 0x005715e0
static const sPoint CarBuilderStringBricksLeftPos(0.08f, 0.845f);  // 0x00571608

static const Vector NowhereVec(10000.0f, 10000.0f, 10000.0f);           // 0x005715f8  <- stub 0x004674c0
static const Vector CarBuilderCarPosition(0.0f, -10.0f, 10.0f);         // 0x00571498  <- stub 0x004674f0
// The build grid in cells and its centre cell (Car Builder.cpp).
static const sBCDGridVector CarBuilderGridSize(10, 27, 17);             // 0x005714a8  <- stub 0x00467520
static const sBCDGridVector CarBuilderGridCentre(5, 0, 8);              // 0x00571610  <- stub 0x00467550
static const Vector TopDownCameraOffset(0.0f, 34.0f, 0.0f);             // 0x00571488  <- stub 0x00467580
static const Vector TopDownCameraLookOffsetBuild(-0.2f, 0.0f, 0.4f);    // 0x005715c0  <- stub 0x004675b0
static const Vector TopDownCameraLookOffsetDisplay(0.0f, 0.0f, 0.0f);   // 0x00571470  <- stub 0x004675e0
static const Vector TopDownCameraUpDir(-1.0f, 0.0f, 0.0f);              // 0x005714b8  <- stub 0x00467610 [inferred binding]
static const Vector ThreeDCameraCircleCentre(0.0f, 5.0f, 0.0f);         // 0x005714d8  <- stub 0x00467640
static const Vector ThreeDCameraTargetOffset(0.0f, 2.0f, 0.0f);         // 0x005714c8  <- stub 0x00467670
// Turning angles of the 3D camera. Names [inferred].
static const float ThreeDCameraTurnRate = PI * 0.2f;             // 0x005715b8
static const Vector ThreeDCameraUpDir(0.0f, 1.0f, 0.0f);                // 0x005715d0  <- stub 0x00467730 [inferred binding]
static const Vector CarDisplayCarPosition(0.0f, 1000.0f, -2000.0f);     // 0x005715e8  <- stub 0x00467760
static const cRGBA CarBuilderAmbLightCol(100, 100, 100, 255);   // 0x005714b0  the builder's grey ambient light
static sBuilderLightDesc CarBuilderDirLightInit[3] = {   // 0x005714e8  its three directional lights
    sBuilderLightDesc(sColour(0.5f, 0.5f, 0.5f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
                      sColour(0.5f, 0.5f, 0.5f, 1.0f), Vector(0.0f, -1.0f, 0.0f)),
    sBuilderLightDesc(sColour(0.7f, 0.7f, 0.7f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
                      sColour(1.0f, 1.0f, 1.0f, 1.0f), Vector(3.0f, -1.0f, 1.0f)),
    sBuilderLightDesc(sColour(0.5f, 0.5f, 0.5f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
                      sColour(0.2f, 0.2f, 0.3f, 1.0f), Vector(-1.0f, -1.0f, 0.0f))
};

#include "UniqueBlocks.h"   // cLegoUniqueBlocks::GetBrickScale/GetBrickOriIndex/GetBrickOffset
#include "BuilderCommon.h"  // cScrollingMenu (the menu @+0x490) + sScrollingMenuItem
#include "BrickBuilder.h"   // cBrickManager::DeselectCurrentBrick (the held brick @+0x20)
#include "CarBuilderOverlays.h"   // CarBuilderProps, NumCarBuilderProps
#include "NPCText.h"        // cNPCTextManager::StartNPCText (0x0045faf0)
#include "GameData.h"       // gpGameData @0x0053e3bc — LoadPreBuiltCars reads the saved-car records
                            // + gpRaceData @0x0053e3c0 — SetUpMiniFig reads the saved appearance record
#include "Minifigs.h"       // cLegoMiniFig part setters + gBodypartMgr @0x00554494
#include "Secondaries.h"    // cSecondaryManager::GetMiniFig (0x00429180)
#include "CharacterInfo.h" // sCharacterInfo — the 4-int appearance record SetUpMiniFig copies
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "PortOptions.h"
// placement new comes from include/CollisionSystem.h (included below); do not redefine it here.
// 0x00554490: was `g_npcTextMgr` here, a second symbol on NPCText.h's g_npcTextMgr (included above).

// cCarBuilderManager::Initialise(cFont*, int)  (OG 0x00467ba0, 0x1f8 bytes; PS2 0x0026d3b0) -- make the brick manager
// and the car display, then build the screen graphics and the scrolling menu.
void cCarBuilderManager::Initialise(cFont *font, int world)
{
    if (world == -1)
        m_mode = -1;
    else
        m_mode = 1 << world;
    m_font = font;
    LoadWheelModels();

    sInitBrickManager init(2, m_mode, CarBuilderCarPosition, CarBuilderGridSize, CarBuilderGridCentre);
    m_brickMgr = new cBrickManager(init);
    m_brickMgr->InitialiseObject();
    m_carDisplay = new cCarDisplay(m_brickMgr->uniqueBlocks);
    m_carDisplay->Initialise();
    m_overlays.Build(CarBuilderProps, NumCarBuilderProps);
    BuildScrollingMenu();
    m_iconTexture = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga", 0, -1, 1, 1);
}

// cCarBuilderManager::LoadWheelModels()  (OG 0x00467de0, 0x66; PS2 LoadWheelModels__18cCarBuilderManagerFv
// @0x26d7c0) -- allocate the 0x38-byte stored-wheel-model table (@+0x27e0) from the high heap, then walk the
// 14 fixed-width name slots: load a cModel for each non-empty name (null handle for empty ones).
void cCarBuilderManager::LoadWheelModels()
{
    void *buf = cMemorySystem::GetMemorySys()->GetMemoryHigh(14 * sizeof(cModel *), "Stored wheel models for car builder");
    m_wheelModels = (cModel **)buf;
    for (int i = 0; i < 14; i++) {
        if (gLegoWheelModelFileNames[i].name[0] != '\0')
            m_wheelModels[i] = cModel::Read(gLegoWheelModelFileNames[i].name, 0, 0, 0);
        else
            m_wheelModels[i] = 0;
    }
}

// cCarBuilderManager::FreeWheelModels()  (OG 0x00467e50, 0x4d) -- the exact teardown complement of
// LoadWheelModels above: walk the 14 stored wheel models BACKWARD, hand each non-null one to
// cModelTracker::DeleteModel and null the slot if the tracker actually released it, then free the table.
//
// **THE NAME IS OURS, AND THE SEARCH THAT FAILED IS RECORDED.** LR2.MAP's Car Builder.cpp (31 rows) has NO
// row between LoadWheelModels and GetStoredWheelModel, which is exactly where this address sits -- the PC
// order matches the oracle order on both sides of it. All 29 cCarBuilderManager entries in
// tools/ps2_symbols.json carry addresses, so the address-less-symbol route (which names functions the PS2
// inlined) offers nothing either. Its ONLY caller is 0x00468ee0, the function immediately after
// cCarBuilderManager::End() -- i.e. Destroy() by oracle order -- so the PS2 build inlined this teardown
// into Destroy() (PS2 0xf0) and the PC outlined it. FreeWheelModels is a repo name chosen to mirror
// LoadWheelModels.
//
// THE SLOT COUNT IS PINNED THREE WAYS, none of them this body alone: LoadWheelModels allocates 0x38 bytes
// (= 14 pointers) and fills slots 0,4,..,0x34 going UP; this loop runs 0x34 down to 0 (`sub esi,4` / `jns`);
// and CarBuilderManager.h already documents "14 fixed-width (0x80) name slots".
//
// SIZE 0x4d RE-DERIVED: `c3` at 0x00467e9c, then three 0x90 up to GetStoredWheelModel at 0x00467ea0.
//
// BYTE-IDENTICAL 08.12.2026: a plain `for (i = 13..0)` over the m_wheelModels member array. The old
// 88.0% "SIB operand role" residual came from walking a raw byte offset (slot -= 4) off a re-read
// `this+0x27e0`; indexing the member array gives the OG's base = table, index = slot encoding.
void cCarBuilderManager::FreeWheelModels()
{
    for (int i = 13; i >= 0; i--) {
        if (m_wheelModels[i] != 0 && gModelTracker.DeleteModel(m_wheelModels[i]))
            m_wheelModels[i] = 0;
    }

    // The RECEIVER is hoisted: the OG calls GetMemorySys FIRST and only then loads the table pointer for
    // the argument. Written as one expression, VC6 evaluates the argument first and the two swap.
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(m_wheelModels);
}

// cCarBuilderManager::MakeTickMenuItem(int, cScrollingMenu::sInitScrollingMenuItem&)  (OG 0x00469450, 0x58; `this` dead) --
// populate the "tick" scrolling-menu-item descriptor: value + fixed layout constants + the tick.tga icon path,
// with the unused slots zeroed and the disabled/handle slots set to -1.
void cCarBuilderManager::MakeTickMenuItem(int a, cScrollingMenu::sInitScrollingMenuItem &out)
{
    out.tier = a;
    out.f04 = 9;
    out.id = 999;
    out.texture = "Game Data\\Frontend\\Ch Builder Bits\\tick.tga";
    out.model = 0;
    out.car = 0;
    out.f18 = 0;
    out.textId = 0x57;
    out.f20 = -1;
    out.scale = 0;
    out.f28 = 0;
    out.yOffset = 0;
    int *q = out.colIds;
    for (int i = 5; i != 0; i--) *q++ = -1;
}

// cCarBuilderManager::MakePreBuiltCarMenuItem(int, int, sBrickCreationWrapper*, cScrollingMenu::sInitScrollingMenuItem&)
// (OG 0x004694b0, 0x76; `this` dead) -- populate a pre-built-car scrolling-menu item: value + wrapper +
// fixed layout constants + the clamped table's name/subtitle handles, with the disabled slots set to -1.
void cCarBuilderManager::MakePreBuiltCarMenuItem(int a, int b, sBrickCreationWrapper *wrap, cScrollingMenu::sInitScrollingMenuItem &out)
{
    if (b > 0x25)
        b = 0x25;
    out.tier = 1;
    out.f04 = 9;
    out.id = a;
    out.textId = -1;
    out.texture = 0;
    out.model = 0;
    out.car = wrap;
    out.f18 = 2;
    out.scale = CarDisplayInfo[b * 2];
    out.f28 = 0xe1;
    out.yOffset = CarDisplayInfo[b * 2 + 1];
    out.f20 = -1;
    for (int i = 0; i < 5; i++)
        out.colIds[i] = -1;
}

// cCarBuilderManager::MakeGarageCarMenuItem(int, sBrickCreationWrapper*, cScrollingMenu::sInitScrollingMenuItem&)
// (OG 0x00469530, 0x60; `this` dead) -- populate the "garage car" scrolling-menu item with fixed layout
// constants + the (non-indexed) garage-car name/subtitle handles; disabled slots set to -1.
void cCarBuilderManager::MakeGarageCarMenuItem(int a, sBrickCreationWrapper *wrap, cScrollingMenu::sInitScrollingMenuItem &out)
{
    out.tier = 0xb;
    out.f04 = -1;
    out.id = a;
    out.textId = -1;
    out.texture = 0;
    out.model = 0;
    out.car = wrap;
    out.f18 = 2;
    out.scale = CarDisplayInfo[0x4a];
    out.f28 = 0xe1;
    out.yOffset = CarDisplayInfo[0x4b];
    out.f20 = -1;
    for (int i = 0; i < 5; i++)
        out.colIds[i] = -1;
}

// cCarBuilderManager::MakeBrickMenuItem(cLegoUniqueBlocks*, char*, tBrickType, int, cScrollingMenu::sInitScrollingMenuItem&)
// (OG 0x00469590, 0xa0; `this` dead) -- populate a brick scrolling-menu item with the block's scale/ori/offset
// (from the unique-blocks table) + name + type; the chassis-index slot resolves the name only for type 0.
void cCarBuilderManager::MakeBrickMenuItem(cLegoUniqueBlocks *blocks, char *name, int type, int idx, cScrollingMenu::sInitScrollingMenuItem &out)
{
    out.tier = type + 3;
    out.f04 = 9;
    out.id = idx;
    out.textId = -1;
    out.texture = 0;
    out.model = name;
    out.car = 0;
    out.f18 = 1;
    out.scale = blocks->GetBrickScale(idx);
    out.f28 = blocks->GetBrickOriIndex(idx);
    out.yOffset = blocks->GetBrickOffset(idx);
    if (type == 0)
        out.f20 = GetChassisIndexFromChassisName(name);
    else
        out.f20 = -1;
    for (int i = 0; i < 5; i++)
        out.colIds[i] = -1;
}

// cCarBuilderManager::SetUpMiniFig()  (OG 0x004697a0, 0x132 bytes; PS2 0x0026fc00, 344B) — check out a
// minifig if we do not hold one (@+0x27dc == -1), then dress it from this player's saved appearance record
// (gpRaceData + this->f0c*0x344 + 0x370, four ints: head/face/torso/legs). Each index is CLAMPED to the
// last valid slot: gBodypartMgr (@0x554494) holds a count per category at +0x458/+0x470/+0x460/+0x468, and
// anything outside [count-8, count) is forced to count-8. Body-confirmed 1:1 against the twin, which names
// every callee. The head/face setters are now correctly named (RESOLVED 2026-08-01 in include/Minifigs.h
// via the PS2 map: 0x0044f570 == PickHead, 0x0044f690 == PickFace); the twin's argument order — head
// index to PickHead, face index to PickFace — is exactly what this code passes.
void cCarBuilderManager::SetUpMiniFig()
{
    if (m_minifigSlot == -1)
        m_minifigSlot = gTheGameManager.m_secondaryMgr->GetMiniFig(m_minifig);

    // The appearance record is COPIED into a local sCharacterInfo, not read field-by-field through a
    // pointer: the OG stores all four values into stack slots (and `legs` into TWO, the tell of a struct
    // copy plus a named variable). CharacterInfo.h documents this exact 4-int record as the one feeding
    // PickHead/PickFace/PickTorso/PickLegs.
    sCharacterInfo info = gpRaceData->m_players[m_player].m_character;
    int head = info.head;
    int face = info.face;
    int torso = info.torso;
    int legs = info.legs;

    // All four counts are read UP FRONT, not inline at each clamp: the OG loads +0x470/+0x458/+0x460/+0x468
    // in one block and spills them, which together with the four record values is what makes its frame 40
    // bytes. Reading them at the point of use keeps everything in registers and loses the whole shape.
    int nHead = gTheGameManager.m_bodypartMgr->m_numHeads;
    int nFace = gTheGameManager.m_bodypartMgr->m_numFaceRows;
    int nTorso = gTheGameManager.m_bodypartMgr->m_numTorsos;
    int nLegs = gTheGameManager.m_bodypartMgr->m_numLegs;

    if (head < nHead - 8 || head >= nHead)
        head = nHead - 8;
    if (face < nFace - 8 || face >= nFace)
        face = nFace - 8;
    if (torso < nTorso - 8 || torso >= nTorso)
        torso = nTorso - 8;
    if (legs < nLegs - 8 || legs >= nLegs)
        legs = nLegs - 8;

    m_minifig->PickHead(head);
    m_minifig->PickFace(face);
    m_minifig->PickExpression(0);
    m_minifig->PickTorso(torso, 0);
    m_minifig->PickLegs(legs);
    m_minifig->ChangeMiniFigMode(4);
}

// cCarBuilderManager::End()  (OG 0x00468e30, 0xaa bytes; PS2 0x0026ed10, 296B) — tear the car builder down.
// Body-confirmed 1:1 against the twin, which names every callee. Mark the state dead (+8 = -1); drop the
// NPC text unless the manager is busy (@+0x5c); clear the brick manager (@+0x20) and destroy the displayed
// car (@+0x24); hide the embedded static-overlay (@+0x8c) and scrolling menu (@+0x490); free the two
// text-string banks BACKWARD (2 slots ending at +0x88, then 4 ending at +0x80), nulling each as it goes;
// return the minifig, lights and cameras; finally clear the pre-built car list. That last step is INLINED
// on PS2 but OUTLINED on PC into 0x00467f50, so it is a call here.
void cCarBuilderManager::End()
{
    m_state = -1;
    if (gTheGameManager.m_npcTextMgr->npcType == 0)
        gTheGameManager.m_npcTextMgr->RemoveNPCText(0);
    m_brickMgr->ClearBrickManager();
    m_carDisplay->DestroyCar();
    m_overlays.Hide();
    m_menu.Hide();
    for (int i = 1; i >= 0; i--) {
        if (m_texts[i + 4] != 0) {
            m_texts[i + 4]->Free();
            m_texts[i + 4] = 0;
        }
    }
    for (int i = 3; i >= 0; i--) {
        if (m_texts[i] != 0) {
            m_texts[i]->Free();
            m_texts[i] = 0;
        }
    }
    ReturnMiniFig();
    ReturnLights();
    ReturnCameras();
    ClearPreBuiltCars();
}

// cCarBuilderManager::LoadPreBuiltCars()  (OG 0x00467eb0, 0x99 bytes; PS2 0x0026d890, 256B) — build this
// world's pre-built-car pointer list at this+0x34. Two sources, two counts: first copy the world's slice of
// the secondary manager's global car list (@+0x180, slice given by FirstCarsPerWorld/NumCarsPerWorld indexed
// by the world @+0x04), counting into +0x28; then append any of the 8 SAVED car records that are non-empty
// (game-data block, stride 0x2f4 = 0xbd dwords, base +0x94c within the world's 0x17a0-byte region), counting
// into +0x2c. Body-confirmed 1:1 against the twin, which names both index tables.
void cCarBuilderManager::LoadPreBuiltCars()
{
    m_numPreBuiltCars = 0;
    m_numGarageCars = 0;
    int first = FirstCarsPerWorld[m_world];
    int last = first + NumCarsPerWorld[m_world] - 1;
    int n = 0;
    if (first <= last) {
        sBrickCreationWrapper **src = &gTheGameManager.m_secondaryMgr->m_carCreationData[first];
        for (int c = first; c <= last; c++, src++) {
            m_cars[n] = *src;
            n++;
            m_numPreBuiltCars++;
        }
    }
    sCarCreationData *rec = gpGameData->m_savedCars[m_world];
    for (int i = 0; i < 8; i++, rec++) {
        if (rec->m_lead != 0) {
            m_cars[n] = rec;
            n++;
            m_numGarageCars++;
        }
    }
}

// cCarBuilderManager::Begin(int, int, int)  (OG 0x00467ff0, 0x35c bytes; PS2 0x0026da20) -- open the builder for one
// player: enable the car entries of the menu, show the screen, borrow cameras, lights and minifig, then lay out the
// two headings (label and drop shadow each), the 3D caption and the bricks-left counter.
void cCarBuilderManager::Begin(int player, int world, int c)
{
    m_world = world;
    m_i14 = c;
    m_state = 0;
    m_player = player;
    m_subState = 0;
    m_i30 = -1;
    m_timer = 0.0f;
    int list = (m_mode == -1) ? m_world : 0;
    LoadPreBuiltCars();

    int i;
    int numSlots = m_numPreBuiltCars + 8;
    int numCars = m_numPreBuiltCars + m_numGarageCars;
    for (i = 0; i < numSlots; i++)
        m_menu.SetItemEnabled(1, i, i < numCars, list);
    for (i = 1; i <= 8; i++) {
        if (i != 2)
            m_menu.SetCurrList(i, list);
    }
    m_menu.SetCurrList(0xb, list);
    m_overlays.Show();
    m_menu.Show(m_iconTexture, 1);
    m_menu.HideText();
    m_menu.HideIcons();
    DisableMenuItems();
    SetUpCameras();
    SetUpLights();
    SetUpMiniFig();

    sTextStringProps props;
    props.font = m_font;
    props.scale = CarHeadingScale;
    for (i = 0; i < 4; i++) {
        int text = 0x394;
        if (i > 1)
            text = 0x395;
        m_texts[i] = gOverlayManager.GetTextString(props, -1);
        m_texts[i]->SetText(text, 10, 0.0f);
        m_texts[i]->SetLayer((i & 1) ? 5 : 6);
        if (i & 1)
            m_texts[i]->SetColour(cBGRA(0, 0, 0, 0x80));
    }

    float width = m_texts[0]->cachedWidth;
    float width2 = m_texts[2]->cachedWidth;
    float x = (CarHeadingRight - width2) + width * 0.5f;
    if (x > CarHeadingLimit)
        x = CarHeadingLimit;
    if (x < width + CarHeadingRoom)
        x = width + CarHeadingRoom;

    m_texts[0]->SetPosition(sPoint(x, CarHeadingY1), -1);
    m_texts[1]->SetPosition(sPoint(x + CarHeadingShadow, CarHeadingY1 + CarHeadingShadow), -1);
    m_texts[2]->SetPosition(sPoint(CarHeadingRight, CarHeadingY2), -1);
    m_texts[3]->SetPosition(sPoint(CarHeadingRight + CarHeadingShadow, CarHeadingY2 + CarHeadingShadow), -1);

    props.scale = 1.0f;
    m_texts[4] = gOverlayManager.GetTextString(props, -1);
    m_texts[4]->SetPosition(CarBuilderString3DPos, -1);
    m_texts[4]->SetLayer(6);
    m_texts[4]->SetText(0x61, 2, 0.0f);
    m_texts[5] = gOverlayManager.GetTextString(props, -1);
    m_texts[5]->SetPosition(CarBuilderStringBricksLeftPos, -1);
    m_texts[5]->SetLayer(6);
    m_texts[5]->SetScale(BricksLeftScale);
    SetBricksLeftText();
}

// cCarBuilderManager::ClearPreBuiltCars()  (OG 0x00467f50, 0x23 bytes, `ret` at 0x00467f72 then THIRTEEN
// `90`) -- tear down the list LoadPreBuiltCars built: zero the (+0x28 + +0x2c) used slots, then zero both
// counts. Nullary __thiscall (bare `ret`, ecx = this, nothing pushed).
//
// **THE ARRAY IS AT +0x34, NOT +0x30.** The OG does `lea edx,[ecx+eax*4+0x34]` then `sub edx,4`, and the
// header comment reads that post-subtraction value as the base. It is not: with the array at +0x34,
// `this + n*4 + 0x30` is exactly `&arr[n-1]`, which is where a backward walk starts. **LoadPreBuiltCars
// (right above) writes the same list at +0x34, so the two agree once the `lea` is read correctly.**
//
// SHAPES PINNED FROM THE BYTES:
//  (1) THE LOOP RUNS BACKWARD and the pointer and counter step together -- `sub edx,4` / `dec eax` /
//      `mov [edx],esi` / `jnz`. It is a do-while over a hoisted guard (`cmp eax,esi` / `jle`), not a
//      forward `for`.
//  (2) **ZERO IS CSE'd INTO A REGISTER (34b/34c).** `xor esi,esi` happens BEFORE the guard, and that esi
//      is then the compare operand, the stored value, and both final count stores -- four uses, so MSVC
//      parks it. Writing the literal 0 at each site is what produces that.
void cCarBuilderManager::ClearPreBuiltCars()
{
    int n = m_numPreBuiltCars + m_numGarageCars;
    sBrickCreationWrapper **arr = m_cars;
    while (n > 0) {
        --n;
        arr[n] = 0;
    }
    m_numPreBuiltCars = 0;
    m_numGarageCars = 0;
}

// One saved-car record in the game-data garage bank. SIZE-ONLY (33b): 0x2f4 is forced by the OG's
// `mov ecx,0xbd` + `rep movsd` (0xbd dwords), and NO fields are claimed. LoadPreBuiltCars walks the same
// records with the same 0x2f4 stride.

// cCarBuilderManager::SaveCarToGarage(int)  (OG 0x00467f80, 0x66 bytes, `ret 4` at 0x00467fe3 then
// TEN `90`) -- copy the current build into the world's 8-slot saved-car bank. `slot == -1` means "first
// free slot"; any other value indexes directly.
//
// Named by LR2.MAP (expanded in place on PS2, so it has no PS2 address there).
//
// SHAPES PINNED FROM THE BYTES:
//  (1) The world-region arithmetic is the SAME strength-reduced `* 0x17a0` LoadPreBuiltCars uses
//      (`shl 6` / `sub` / `lea *3` / `shl 5`), and the `slot * 0x2f4` index reduces the same way with
//      the final `* 4` folded into `lea [edi+eax*4]`. Both come from writing the plain multiply.
//  (2) **THE FREE-SLOT SEARCH TESTS `i >= 8` TWICE IN SOURCE AND MSVC FOLDS ONE OF THEM.** The loop's
//      own exhaust jumps straight to the return, while the break path falls into a second `cmp eax,8`
//      that is provably false there. Writing the redundant post-loop check is what produces both.
//  (3) The copy is a STRUCT ASSIGNMENT, not a memcpy call: `rep movsd` with a literal count and no
//      call, which is the size-forced codegen of a 0x2f4-byte type (33b).
void cCarBuilderManager::SaveCarToGarage(int slot)
{
    sCarCreationData *rec = gpGameData->m_savedCars[m_world];
    if (slot == -1) {
        int i = 0;
        while (1) {
            if (rec->m_lead == 0)
                break;
            ++i;
            rec++;
            if (i >= 8)
                break;
        }
        if (i >= 8)
            return;
    } else {
        rec += slot;
    }
    *rec = m_brickMgr->m_creation[0];
}

void cCarBuilderManager::KeepUnfinished()
{
    const int OWN_CAR = 4, FINISHED = 8;        // m_subState
    if (!(m_subState & OWN_CAR) || (m_subState & FINISHED))
        return;
    if (m_state == 2)
        m_brickMgr->DeactivateCurrentBrick();   // not placed yet, as when the player goes back
    if (m_brickMgr->numActiveBricks < 2)        // the chassis alone
        return;
    m_brickMgr->CreateEscapeList();
    m_brickMgr->StoreOutCarCreationData(0);
    SaveCarToGarage(-1);
    MyPrintf("The unfinished car of %d bricks is in the garage\n", m_brickMgr->m_creation[0].m_lead);
}

// cCarBuilderManager::GetStoredWheelModel(int)  (OG 0x00467ea0, 0x10 bytes)
cModel* cCarBuilderManager::GetStoredWheelModel(int idx)
{
    return m_wheelModels[idx];
}

// cCarBuilderManager::GetState(int&)  (OG 0x0046a000, 0x40 bytes) — write the sub-state (@+0x10) into `out`,
// then map the main state (@+8) to an external code: 1 -> GetChooseBrickState(), 3 -> 10, 2 -> 6, 0 -> 0,
// anything else -> -1.
int cCarBuilderManager::GetState(int &out)
{
    out = m_subState;
    int s = m_state;
    if (s == 1)
        return GetChooseBrickState();
    int r = -1;
    switch (s) {
    case 0: r = 0; break;
    case 2: r = 6; break;
    case 3: r = 10; break;
    }
    return r;
}


// A 16-byte light parameter block (the OG copies three of them per light as whole-struct dword pairs).
struct sLightBlock16 { int d[4]; };

// The light preset table is CarBuilderDirLightInit above. NOTE the OG's loop induction variable is `&rec.dir`
// (it walks 0x00571518 -> 0x005715cc, i.e. the dir field of each record), so the three blocks are read at
// -0x30/-0x20/-0x10 from it -- strength reduction, not a different layout.


// cCarBuilderManager::SetUpLights()  (OG 0x00469920, 0x107 bytes) -- the MIRROR of ReturnLights below:
// borrow one ambient light (out-ptr @+0x27b8, slot @+0x27bc) and three directional lights (out-ptrs
// @+0x27c0.., slots @+0x27cc..) from the secondary manager, and load each with its preset.
//
// The two parallel arrays are exactly the layout ReturnLights already documents from the other side: it
// walks the SLOT array down from +0x27d4 and reaches the light pointer at `slot-3`; this function walks the
// POINTER array up from +0x27c0 and reaches the slot at `+0xc`. Same 3 pairs, opposite direction.
//
// `this->ambient` (+0x27b8) is RE-READ for the SetLightInfo call -- the OG reloads it rather than keeping it.
// The loop is an INT-indexed `for`: its strength-reduced bound is a SIGNED `cmp edi,&table[3].dir; jl`. A
// record-pointer do/while gives an unsigned `jb` instead (94.4%); the index form is byte-identical.
void cCarBuilderManager::SetUpLights()
{
    if (m_ambientSlot == -1)
        m_ambientSlot = gTheGameManager.m_secondaryMgr->GetAmbientLight(m_ambient);

    m_ambient->m_init.m_colour = CarBuilderAmbLightCol;
    m_ambient->SetLightInfo();

    for (int i = 0; i < 3; i++) {
        if (m_lightSlots[i] == -1) {
            m_lightSlots[i] = gTheGameManager.m_secondaryMgr->GetDirectionalLight(m_lights[i]);
            sBuilderLightDesc &d = CarBuilderDirLightInit[i];
            d.dir.Normalise();                        // return value (the length) deliberately discarded
            cDirectionalLight *L = m_lights[i];
            L->m_ambient = d.ambient;
            L->m_diffuse = d.diffuse;
            L->m_specular = d.specular;
            L->m_direction = d.dir;
            L->SwitchLight(1);
            L->SetLightInfo();
        }
    }
}

// cCarBuilderManager::ReturnLights()  (OG 0x00469a30, 0x6d bytes) — hand back to the secondary manager the 3
// checked-out directional lights (slots @+0x27d4 walked down, out-ptrs @+0x27c8 down) and the ambient light
// (slot @+0x27bc, out-ptr @+0x27b8), clearing each slot/pointer.
// REIMPLEMENTED STRENGTH-REDUCTION FLOOR: 94.3% (pack) / 88.2% (base), behaviorally exact. Sole residual =
// the directional-loop out-pointer: OG recomputes `lea edi,[esi-0xc]` inside the if each iteration, but MSVC
// strength-reduces our `slot-3` into a parallel walking pointer (`sub edi,4`) regardless of source shape
// (tried out-local scoped in the if, int-indexing, char* arithmetic — invariant across all 5 backends). No golden.
void cCarBuilderManager::ReturnLights()
{
    for (int i = 2; i >= 0; i--) {
        if (m_lightSlots[i] != -1) {
            gTheGameManager.m_secondaryMgr->ReturnDirectionalLight(m_lights[i], m_lightSlots[i]);
            m_lightSlots[i] = -1;
            m_lights[i] = 0;
        }
    }
    if (m_ambientSlot != -1) {
        gTheGameManager.m_secondaryMgr->ReturnAmbientLight(m_ambient, m_ambientSlot);
        m_ambientSlot = -1;
        m_ambient = 0;
    }
}

// cCarBuilderManager::GetChassisIndexFromChassisName(char*)  (OG 0x0046a200, 0x3b bytes; `this` dead) — return
// the index of the chassis whose name matches `name` (FindStringInString over the 41-entry g_chassisNames
// table), or -1 if none.
int cCarBuilderManager::GetChassisIndexFromChassisName(char *name)
{
    int i = 0;
    const char **p = g_chassisNames;
    const char **end = g_chassisNames + 41;
    do {
        if (cLegoUniqueBlocks::FindStringInString(*p, name))
            return i;
        p++;
        i++;
    } while (p < end);
    return -1;
}

// cCarBuilderManager::ReturnCameras()  (OG 0x00469c10, 0x3b bytes) — hand back the 2 checked-out 3D cameras
// (slots @+0x27a4 walked down, out-ptrs @+0x27ac), clearing each slot/pointer.
// REIMPLEMENTED STRENGTH-REDUCTION FLOOR (81% base), same class as ReturnLights: the OG recomputes
// `lea edi,[esi+8]` inside the if each iteration, but MSVC strength-reduces our `slot+2` into a parallel
// walking pointer. Behaviorally exact; no golden.
void cCarBuilderManager::ReturnCameras()
{
    int i = 1;
    do {
        if (m_cameraSlot[i] != -1) {
            gTheGameManager.m_secondaryMgr->ReturnCamera3D(m_cameras[i], m_cameraSlot[i]);
            m_cameraSlot[i] = -1;
            m_cameras[i] = 0;
        }
        i--;
    } while (i >= 0);
}

// cCarBuilderManager::ReturnMiniFig()  (OG 0x004698e0, 0x34 bytes) — if a minifig is checked out (its index
// @+0x27dc != -1), hand it back to the secondary manager (out-ptr @+0x27d8, index @+0x27dc), then clear both.
void cCarBuilderManager::ReturnMiniFig()
{
    int i = m_minifigSlot;
    if (i != -1) {
        gTheGameManager.m_secondaryMgr->ReturnMiniFig(m_minifig, i);
        m_minifig = 0;
        m_minifigSlot = -1;
    }
}

// The scrolling menu lives @cCarBuilderManager+0x490. This file used to carry its OWN view of the
// selection record and of GetCurrentSelection 0x00461b10 (sScrollMenuSel / cScrollMenuSelView) -- a second
// mangled name for a method include/BuilderCommon.h already owns. That view existed only because
// sScrollingMenuItem was forward-declared and could not be instantiated as a local. It is now DEFINED
// there, so the local view is gone. Collapsed 2026-08-01.

// cCarBuilderManager::GetChooseBrickState()  (OG 0x0046a040, 0x87 bytes) — read the current scrolling-menu
// selection (@+0x490) and map its type to the external "choose brick" state via a jump table: 0..3 -> 1..4,
// 4..8 -> 5, 9 -> 7, 10 -> 8, 11 -> 9, otherwise -1. Body-confirmed == PS2 GetChooseBrickState.
int cCarBuilderManager::GetChooseBrickState()
{
    sScrollingMenuItem sel;
    int result = -1;
    m_menu.GetCurrentSelection(sel);
    switch (sel.type) {
    case 0:  result = 1; break;
    case 1:  result = 2; break;
    case 2:  result = 3; break;
    case 3:  result = 4; break;
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:  result = 5; break;
    case 9:  result = 7; break;
    case 10: result = 8; break;
    case 11: result = 9; break;
    }
    return result;
}

#include <algorithm>
#include <stdio.h>

// Port: how many bricks a car from the builder may have, with the chassis. In retail 20, though a car, a saved game and a network message hold 36 and
// the Outpost Vehicle has as many. "CarBricks" in settings.ini, 20 to 36.
static int GetMostBricks()
{
    enum { RETAIL = 20, ROOM = sizeof(sBrickCreationWrapper::m_bricks) / sizeof(sBrickCreationBrick) };
    static_assert(ROOM == 36, "cBrickManager and cCarDisplay have room for 36");
    return std::clamp(PortOption_Get(OPTION_CAR_BRICKS), (int)RETAIL, (int)ROOM);
}
struct cBricksLeftText { void SetText(const char *s, int a, int b); };   // cTextString::SetText (@this+0x88)

// cCarBuilderManager::SetBricksLeftText()  (OG 0x00469fc0, 0x3f bytes) — format the remaining brick count
// (20 - the brick manager's active-brick count @brickMgr+0x68) into a scratch buffer and push it into the
// bricks-left counter text string (@+0x88). Body-confirmed == PS2.
void cCarBuilderManager::SetBricksLeftText()
{
    char buf[16];
    snprintf(buf, sizeof(buf), "x%d", GetMostBricks() - m_brickMgr->numActiveBricks);
    m_texts[5]->SetText((const unsigned char *)buf, 8, 0.0f);
}

// cCarBuilderManager::cCarBuilderManager()  (OG 0x00467af0, 0x85 bytes; PS2 0x0026d220) — build the two
// embedded sub-objects in place (the static-overlay manager @+0x8c and the scrolling brick menu @+0x490,
// 800 items), then reset the borrowed-resource id slots to -1 (@+0x27bc/+0x27dc/+0x27a0/+0x27a4 and the
// three light/camera ids @+0x27cc/+0x27d0/+0x27d4) and clear the six scroll-state words @+0x74..+0x88.
// Head: mode@+0 = 0, two handles @+4/+8 = -1, @+0x14 = 0. Twin of cCharacterBuilderManager's ctor
// (0x00463ec0), same shape at different offsets. Body-confirmed vs PS2 0x26d220.
// The two embedded members are constructed by the member-initialiser list (m_overlays default, m_menu(800)).
// The OG stores the four head words BEFORE constructing m_overlays/m_menu: they are mem-initialisers of the
// earlier-declared members, which C++ runs in declaration order. The array resets are counted loops as in the PS2
// twin (3 light slots, then 4 words and 2 words at +0x74 / +0x84); the camera-slot loop is from the PC bytes.
cCarBuilderManager::cCarBuilderManager()
    : m_mode(0), m_world(-1), m_state(-1), m_i14(0), m_menu(800)
{
    m_ambientSlot = -1;
    m_minifigSlot = -1;
    int i;
    for (i = 0; i < 2; i++)
        m_cameraSlot[i] = -1;
    for (i = 0; i < 3; i++)
        m_lightSlots[i] = -1;
    for (i = 0; i < 4; i++)
        m_texts[i] = 0;
    for (i = 4; i < 6; i++)
        m_texts[i] = 0;
}

// cCarBuilderManager::GoBackToScrollingMenu()  (OG 0x00469630, 0xa1 bytes; PS2 0x0026f9c0) — leave the
// brick-placement mode and hand control back to the scrolling menu (@+0x490). Read the current selection,
// disable the menu items that are no longer valid, then reposition the cursor based on the selected item
// type and how many bricks are already placed (@+0x20 -> +0x68): step up when a chassis-type item is
// selected with bricks placed (or a brick-type item with none), show the descriptive text when the car is
// still small or the item is not a brick type, otherwise step down one. Re-enable the landing item,
// deselect whatever brick was held, flag the mode change (@+8 = 1) and prompt the NPC text.
// Body-confirmed vs PS2 0x26f9c0.
void cCarBuilderManager::GoBackToScrollingMenu()
{
    sScrollingMenuItem item;
    m_menu.GetCurrentSelection(item);
    DisableMenuItems();

    int placed = m_brickMgr->numActiveBricks;
    if ((item.type == 3 && placed > 0) || (item.type >= 2 && item.type <= 8 && placed == 0)) {
        m_menu.MoveUp();
    } else if (placed < GetMostBricks() || item.type < 3 || item.type > 8) {
        m_menu.ShowText();
    } else {
        m_menu.MoveDown(-1);
    }

    m_menu.MakeSureCurrentItemIsEnabled();
    m_brickMgr->DeselectCurrentBrick();
    m_state = 1;
    gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
}

// cCarBuilderManager::DisableMenuItems()  (OG 0x004696e0, 0xb5 bytes; PS2
// DisableMenuItems__18cCarBuilderManagerFv 0x0026fac0) -- enable/disable the car-builder menu rows from
// the held-brick count (the brick manager @+0x20, its count @+0x68). Row 0 of tier 2 is enabled only when
// the count is ZERO; rows 1..5 only when the count is in 1..0x13. The default selection follows
// "count != 0". Then tiers 2 and 4..8 (tier 3 skipped) get their catch-all item 999 enabled when the
// count exceeds 1, with a column that is the +0x04 field only when +0x00 is -1, and always 0 for tier 2.
// The cScrollingMenu is EMBEDDED at this+0x490 and its pointer is computed AFTER the flag block, as the
// OG does (`lea edi,[ecx+0x490]` sits below the compares).
void cCarBuilderManager::DisableMenuItems()
{
    int count = m_brickMgr->numActiveBricks;
    int none = 0;
    int some = 0;
    if (count == 0)
        none = 1;
    else if (count > 0 && count < GetMostBricks())
        some = 1;

    for (int i = 0; i < 6; i++)
        m_menu.SetItemEnabled(2, i, i == 0 ? none : some, 0);

    if (none)
        m_menu.SetDefaultSelection(2, 0, 0);
    else
        m_menu.SetDefaultSelection(2, 1, 0);

    int many = 0;
    if (count >= 2)
        many = 1;
    for (int tier = 2; tier < 9; tier++) {
        if (tier != 3) {
            int col = (m_mode == -1) ? m_world : 0;
            if (tier == 2)
                col = 0;
            m_menu.SetItemEnabled(tier, 999, many, col);
        }
    }
}
#include <math.h>
#include "SecondaryControls.h"
#include "SoundEffect.h"

#define MAX(a, b)   (((a) > (b)) ? (a) : (b))   // [inferred], as in FlameTrail.cpp

// cCarBuilderManager::UpdateCameras(float)  (OG 0x00469c50, 0x36c; PS2
// UpdateCameras__18cCarBuilderManagerFf 0x270450) -- body-confirmed. Reposition both builder cameras.
//
// Mode is the bit 4 flag at +0x10: BUILD mode uses a fixed car position and look-offset with a 1.2 pull-back;
// DISPLAY mode reads the car's bounding box (from the display object at +0x24 -> +0x0c) and derives TWO
// independent pull-back scales -- one from the wider of its X extents against 2.2, one from its Z depth
// against 6.0 -- each further scaled by the reciprocal of the car's display scale (CarDisplayInfo, stride 8,
// indexed via FirstCarsPerWorld). Both scales are then clamped up to a minimum of 1.0. The look-at also
// rises to the box's Z midpoint plus 0.2.
//
// NOTE the OG multiplies by the RECIPROCAL bounds (1/2.2, 1/6.0) rather than dividing, so both the bound and
// its reciprocal are real pooled objects and both are declared.
//
// The top-down camera is then aimed from (car + look-offset + TopDownCameraOffset * scale) at
// (car + look-offset); the orbit camera walks a 30-unit circle around ThreeDCameraCircleCentre using the
// angle at +0x27b0, aimed at car + ThreeDCameraTargetOffset. Finally the orbit angle advances by
// +0x27b4 * dt.
// The parentheses round the circle's two products only round them to float; retail's instruction order needs both [inferred].
void cCarBuilderManager::UpdateCameras(float dt)
{
    float xScale = 1.0f;
    float zScale = 1.0f;
    float height = 0.0f;
    Vector car;
    Vector look;
    if (m_subState & 4) {
        car = CarBuilderCarPosition;
        look = TopDownCameraLookOffsetBuild;
        zScale = 1.2f;
    } else {
        car = CarDisplayCarPosition;
        look = TopDownCameraLookOffsetDisplay;
        sBrickCreationWrapper *display = m_carDisplay->m_car;
        if (display) {
            if (m_i30 > -1) {
                int index;
                if (m_i30 >= m_numPreBuiltCars)
                    index = 37;
                else
                    index = FirstCarsPerWorld[m_world] + m_i30;
                float size = CarDisplayInfo[index * 2];
                if (size > 0.001f)
                    xScale *= 1.0f / size;
            }
            zScale = xScale;
            float x = MAX(display->m_boundsMax.x, -display->m_boundsMin.x);
            if (x > 2.2f) {
                x *= 1.0f / 2.2f;
                xScale *= x;
            }
            float depth = display->m_boundsMax.z - display->m_boundsMin.z;
            if (depth > 6.0f) {
                depth /= 6.0f;
                zScale *= depth;
            }
            height = (display->m_boundsMin.z + display->m_boundsMax.z) * 0.5f + 0.2f;
        }
    }
    if (xScale < 1.0f)
        xScale = 1.0f;
    if (zScale < 1.0f)
        zScale = 1.0f;
    Vector offset = TopDownCameraOffset;
    offset *= xScale;
    Vector eye = car;
    eye += offset;
    Vector lookAt = look;
    lookAt.z += height;
    eye += lookAt;
    Vector at = car;
    at += lookAt;
    m_cameras[0]->PointAtThereFromHere(eye, at, TopDownCameraUpDir);

    Vector circle(((float)Cos(m_orbitAngle) * 30.0f), 0.0f, ((float)Sin(m_orbitAngle) * 30.0f));
    circle.x += ThreeDCameraCircleCentre.x;
    circle.y += ThreeDCameraCircleCentre.y;
    circle.z += ThreeDCameraCircleCentre.z;
    circle *= zScale;
    Vector orbit = car;
    orbit += circle;
    Vector target = car;
    target += ThreeDCameraTargetOffset;
    m_cameras[1]->PointAtThereFromHere(orbit, target, ThreeDCameraUpDir);

    m_orbitAngle += m_orbitRate * dt;
}

// cCarBuilderManager::~cCarBuilderManager()  (OG 0x00467b80, 0x1b bytes; PS2 0x0026d340)
cCarBuilderManager::~cCarBuilderManager()
{
}

// cCarBuilderManager::Destroy()  (OG 0x00468ee0, 0x5f bytes; PS2 0x0026ee40)
void cCarBuilderManager::Destroy()
{
    gpRenderer->UnloadTexture(m_iconTexture, 1);
    m_menu.Destroy();
    m_overlays.Destroy();
    m_carDisplay->ShutDown();
    delete m_carDisplay;
    m_brickMgr->ShutDownObject();
    delete m_brickMgr;
    FreeWheelModels();
}

// cCarBuilderManager::SetUpCameras()  (OG 0x00469aa0, 0x16b bytes; PS2 0x0026ffc0) -- borrow the top-down and the 3D
// camera and give each its window.
void cCarBuilderManager::SetUpCameras()
{
    for (int i = 0; i < 2; i++)
        m_cameraSlot[i] = gTheGameManager.m_secondaryMgr->GetCamera3D(m_cameras[i]);

    float w = (float)g_screenSize->w;
    float h = (float)g_screenSize->h;

    cCamera *cam = m_cameras[0];
    cam->SetDimensions(cRect(FloatToInt(CarBuilderTopDownLeft * w), FloatToInt(CarBuilderTopDownTop * h),
                             FloatToInt(CarBuilderTopDownWidth * w), FloatToInt(CarBuilderTopDownHeight * h)));
    cam->SetFov(CarBuilderTopDownFov);
    cam->SetCameraActive();

    cam = m_cameras[1];
    cam->SetDimensions(cRect(FloatToInt(CarBuilder3DLeft * w), FloatToInt(CarBuilder3DTop * h),
                             FloatToInt(CarBuilder3DWidth * w), FloatToInt(CarBuilder3DHeight * h)));
    cam->SetFov(CarBuilder3DFov);
    cam->SetCameraActive();

    m_orbitAngle = 0.0f;
    m_orbitRate = ThreeDCameraTurnRate;
    UpdateCameras(0.0f);
}

// cCarBuilderManager::GetDriverPos(Vector&)  (OG 0x0046a100, 0xf6; PS2 GetDriverPos__18cCarBuilderManagerFR6Vector)
// -- where the minifig driver sits: the chassis seat of the car being built (the menu's selected pre-built car,
// else the brick manager's current chassis), or of the car on display, offset to the scene's car position;
// NowhereVec when there is no seat.
void cCarBuilderManager::GetDriverPos(Vector &pos)
{
    int found = 0;
    if (m_subState & 4) {
        sScrollingMenuItem item;
        m_menu.GetCurrentSelection(item);
        if (item.type == 0xb && item.car != 0) {
            sBrickCreationBrick &chassis = item.car->m_bricks[item.car->m_lead - 1];
            cLegoUniqueBlocks *blocks = m_brickMgr->uniqueBlocks;
            int block = chassis.uniqueId;
            int rotation = chassis.rotation;
            found = blocks->FindSeatPosition(block, rotation, pos, 1);
        } else {
            found = m_brickMgr->GetCurrentChassisSeatPos(pos, 1);
        }
        pos.x += CarBuilderCarPosition.x;
        pos.y += CarBuilderCarPosition.y;
        pos.z += CarBuilderCarPosition.z;
    } else if (m_i30 > -1) {
        sBrickCreationWrapper *car = m_cars[m_i30];
        if (car != 0) {
            sBrickCreationBrick &chassis = car->m_bricks[car->m_lead - 1];
            cLegoUniqueBlocks *blocks = m_brickMgr->uniqueBlocks;
            int block = chassis.uniqueId;
            int rotation = chassis.rotation;
            found = blocks->FindSeatPosition(block, rotation, pos, 1);
            pos.x += CarDisplayCarPosition.x;
            pos.y += CarDisplayCarPosition.y;
            pos.z += CarDisplayCarPosition.z;
        }
    }
    if (found == 0)
        pos = NowhereVec;
}

// cCarBuilderManager::Update(float, cSecondaryControls *)  (OG 0x00468350, 0xab0 bytes; PS2 0x0026de50) -- one frame of
// the car builder. State 0 is the introduction, 1 the menu, 2 a brick being placed, 3 the end. Returns 1 when the car is
// done, 2 to go back, otherwise 0.
int cCarBuilderManager::Update(float dt, cSecondaryControls *controls)
{
    sEdgeControlData edge;
    edge.buttons = edge.buttonEdge = edge.analog = edge.analogEdge = 0;
    if (controls != 0) {
        for (int i = 0; i <= 2; i++) {
            if (controls->IsControllerActive(i))
                edge.MergeControlData(*controls->GetEdgeControlData(i));
        }
    }
    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    if (mouse != 0)
        mouse->SetCursorActive(0);

    int result = 0;
    int sound = -1;
    int ready = m_menu.Update(dt);
    switch (m_state) {
    case 0:
        if (!(m_subState & 1)) {
            m_subState |= 1;
            gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
            m_timer = 0.0f;
        } else {
            m_timer += dt;
            if (m_timer > CarBuilderHintTime || (edge.buttonEdge & 1)) {
                m_timer = 0.0f;
                m_state = 1;
                m_menu.Show(m_iconTexture, 0);
                gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
                m_subState |= 0x10;
                sound = 0;
            } else if ((edge.buttonEdge & 0x202) && m_i14) {
                result = 2;
            }
        }
        break;

    case 1: {
        int selectCar = 0;
        int selectBrick = 0;
        int selectSaved = 0;
        if (ready) {
            sScrollingMenuItem item;
            m_menu.GetCurrentSelection(item);
            if (item.type == 3 && m_brickMgr->numActiveBricks == 0)
                selectBrick = 1;

            int accept = (int)(edge.buttonEdge & 1);
            int direction = 0;
            if (!accept) {
                if (edge.analog & 1) {
                    direction = -1;
                } else if (edge.analog & 2) {
                    direction = 1;
                } else if (mouse != 0 && mouse->m_active) {
                    switch (m_menu.CheckMouseActivation(mouse)) {
                    case 1:
                        direction = -1;
                        break;
                    case 2:
                        direction = 1;
                        break;
                    case 3:
                        accept = 1;
                        break;
                    }
                }
            }

            if (direction) {
                if (direction == -1) {
                    if (m_menu.MoveLeft())
                        sound = 3;
                } else {
                    if (m_menu.MoveRight())
                        sound = 3;
                }
                if (item.type == 1)
                    selectCar = 1;
                else if (item.type == 3)
                    selectBrick = 1;
                else if (item.type == 11)
                    selectSaved = 1;
            } else if (accept) {
                if (item.type > 2 && item.value != 999) {
                    if (item.type == 9) {
                        if (item.value == 0) {
                            sound = 0;
                            if (m_subState & 4) {
                                m_subState |= 8;
                                m_brickMgr->CreateEscapeList();
                                m_brickMgr->StoreOutCarCreationData(0);
                                gpRaceData->m_players[m_player].m_carData = m_brickMgr->m_creation[0];
                                m_carDisplay->SetNewCar(&gpRaceData->m_players[m_player].m_carData, CarBuilderCarPosition,
                                                        Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0);
                                m_menu.MoveDown(10);
                            } else {
                                gpRaceData->m_players[m_player].m_carData = *m_cars[m_i30];
                                m_state = 3;
                            }
                            sBrickCreationWrapper &car = gpRaceData->m_players[m_player].m_carData;
                            sBrickCreationBrick &chassis = car.m_bricks[car.m_lead - 1];
                            m_brickMgr->uniqueBlocks->FindSeatPosition(chassis.uniqueId, chassis.rotation,
                                                                       gpRaceData->m_players[m_player].m_seat, 0);
                            gpRaceData->m_players[m_player].m_wheelData = &WheelData[gpRaceData->m_players[m_player].m_carData.m_f08];
                        } else {
                            sound = 2;
                            m_menu.MoveUp();
                            if ((m_subState & 4) && m_brickMgr->numActiveBricks == GetMostBricks()) {
                                m_brickMgr->CycleThruActiveBricks(-1);
                                m_brickMgr->RemoveCurrentBrick();
                                m_state = 2;
                                m_menu.HideText();
                            }
                        }
                        gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
                    } else if (item.type == 10) {
                        sound = 0;
                        if (item.value == 0) {
                            sCarCreationData *car = gpGameData->m_savedCars[m_world];
                            int i;
                            for (i = 0; i < 8; i++, car++) {
                                if (car->m_lead == 0)
                                    break;
                            }
                            if (i == 8) {
                                m_menu.MoveDown(11);
                                selectSaved = 1;
                            } else {
                                SaveCarToGarage(i);
                                m_state = 3;
                            }
                        } else {
                            m_state = 3;
                        }
                        gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
                    } else if (item.type == 11) {
                        sound = 0;
                        SaveCarToGarage(item.value);
                        m_carDisplay->SetNewCar(&gpGameData->m_savedCars[m_world][item.value], CarBuilderCarPosition,
                                                Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0);
                        m_state = 3;
                        gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
                    } else {
                        if (item.type == 3) {
                            sound = 5;
                            m_brickMgr->PlaceCurrentBrick();
                            DisableMenuItems();
                            m_menu.MoveUp();
                            m_brickMgr->DeselectCurrentBrick();
                            gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
                        } else {
                            sound = 7;
                            m_brickMgr->ActivateANewBrick(item.value, 0);
                            m_brickMgr->PositionCurrentBrickInBestPos(Vector(CarBuilderCarPosition), 0);
                            m_state = 2;
                            m_menu.HideText();
                        }
                        gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
                        if (m_brickMgr->numActiveBricks == 1)
                            m_subState |= 0x400;
                        else if (m_brickMgr->numActiveBricks == 2)
                            m_subState |= 0x800;
                        else
                            m_subState |= 0x1000;
                    }
                } else {
                    sound = 5;
                    m_menu.MoveDown(-1);
                    gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
                    switch (item.f04) {
                    case 1:
                        selectCar = 1;
                        m_subState &= ~4;
                        m_subState |= 0x20;
                        break;
                    case 2:
                        m_subState |= 4;
                        if (m_brickMgr->numActiveBricks == 0)
                            m_subState |= 0x40;
                        else
                            m_subState |= 0x80;
                        break;
                    case 3:
                        selectBrick = 1;
                        m_subState |= 0x100;
                        break;
                    case 4:
                    case 5:
                    case 6:
                    case 7:
                    case 8:
                        m_subState |= 0x200;
                        break;
                    }
                }
            } else if (edge.buttonEdge & 0x202) {
                sound = 2;
                if (item.type == 0) {
                    if (m_i14)
                        result = 2;
                } else {
                    if (item.type == 3) {
                        m_brickMgr->DeactivateCurrentBrick();
                        selectBrick = 0;
                        DisableMenuItems();
                    }
                    m_menu.MoveUp();
                    gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
                    if (item.type == 9 && (m_subState & 4) && m_brickMgr->numActiveBricks == GetMostBricks()) {
                        m_brickMgr->CycleThruActiveBricks(-1);
                        m_brickMgr->RemoveCurrentBrick();
                        m_state = 2;
                        m_menu.HideText();
                    }
                }
            } else if ((edge.buttonEdge & 0xc) && (m_subState & 4) && m_brickMgr->numActiveBricks > 0
                       && item.type != 3 && item.type != 9) {
                sound = 9;
                int step;
                if (edge.buttonEdge & 8)
                    step = 1;
                else
                    step = -1;
                m_brickMgr->CycleThruActiveBricks(step);
                m_brickMgr->RemoveCurrentBrick();
                if (m_brickMgr->numActiveBricks == 1) {
                    m_menu.MoveDown(3);
                } else {
                    m_state = 2;
                    m_menu.HideText();
                }
                gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
            }

            if (selectCar || selectBrick || selectSaved) {
                sScrollingMenuItem selected;
                m_menu.GetCurrentSelection(selected);
                if (selectCar) {
                    m_i30 = selected.value;
                    m_carDisplay->SetNewCar(m_cars[m_i30], CarDisplayCarPosition,
                                            Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0);
                } else if (selectSaved) {
                    m_carDisplay->SetNewCar(&gpGameData->m_savedCars[m_world][selected.value], CarBuilderCarPosition,
                                            Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0);
                } else {
                    if (m_brickMgr->numActiveBricks != 0)
                        m_brickMgr->DeactivateCurrentBrick();
                    m_brickMgr->ActivateANewBrick(selected.value, 0);
                    m_brickMgr->PositionCurrentBrickInBestPos(Vector(CarBuilderCarPosition), 0);
                }
            }
        }
        break;

    }
    case 2:
        m_brickMgr->Update(dt, edge);
        if (edge.buttonEdge & 1) {
            int id = m_brickMgr->GetCurrentBrickUniqueID();
            if (m_brickMgr->PlaceCurrentBrick()) {
                sound = 7;
                if (m_brickMgr->numActiveBricks >= GetMostBricks()) {
                    GoBackToScrollingMenu();
                } else {
                    m_brickMgr->ActivateANewBrick(id, 0);
                    m_brickMgr->PositionCurrentBrickInBestPos(Vector(CarBuilderCarPosition), 0);
                    m_subState |= 0x1000;
                }
            } else {
                sound = 2;
            }
        } else if (edge.buttonEdge & 0x202) {
            sound = 8;
            m_brickMgr->DeactivateCurrentBrick();
            GoBackToScrollingMenu();
        } else if (edge.buttonEdge & 0xc) {
            if (m_brickMgr->PlaceCurrentBrick()) {
                sound = 9;
                int step;
                if (edge.buttonEdge & 8)
                    step = 1;
                else
                    step = -1;
                m_brickMgr->CycleThruActiveBricks(step);
                m_brickMgr->RemoveCurrentBrick();
            } else {
                sound = 2;
            }
        }
        break;

    case 3:
        if (!(m_subState & 2)) {
            m_subState |= 2;
            gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)3, -1.0f, m_player);
            m_menu.HideText();
            m_timer = 0.0f;
        } else {
            m_timer += dt;
            if (m_timer > CarBuilderLeaveTime || (edge.buttonEdge & 1))
                result = 1;
        }
        break;
    }

    if (sound != -1 && gTheGameManager.m_secondaryMgr->m_sounds[sound])
        gTheGameManager.m_secondaryMgr->m_sounds[sound]->StartSound();
    UpdateCameras(dt);
    if (!(m_subState & 8))
        SetBricksLeftText();
    return result;
}

#include "CarBuilderMenu.h"   // CarBuilderMenuTiers, CarBuilderMenuItems
// cCarBuilderManager::BuildScrollingMenu()  (OG 0x00468f40, 0x50d bytes; PS2 0x0026ef90) -- fill the scrolling menu: the
// fixed items, the cars of each world, the saved cars, then the bricks by type with a tick item after every few of them.
void cCarBuilderManager::BuildScrollingMenu()
{
    cScrollingMenu *menu = &m_menu;
    int i;
    menu->BeginBuild();
    for (i = 0; i < NumCarBuilderMenuTiers; i++)
        menu->AddTier(CarBuilderMenuTiers[i]);
    for (i = 0; i < NumCarBuilderMenuItems; i++)
        menu->AddItem(CarBuilderMenuItems[i], 1);

    cScrollingMenu::sInitScrollingMenuItem item;
    int world;
    for (world = 0; world < 5; world++) {
        int bit = 1 << world;
        if (bit & m_mode) {
            int column = m_mode == -1 ? bit : 1;
            int first = FirstCarsPerWorld[world];
            int last = first + NumCarsPerWorld[world] - 1;
            sBrickCreationWrapper **cars = gTheGameManager.m_secondaryMgr->m_carCreationData;
            for (i = first; i <= last; i++) {
                MakePreBuiltCarMenuItem(i - first, i, cars[i], item);
                menu->AddItem(item, column);
            }
            int lastId = last - first;
            for (i = 0; i < 8; i++) {
                sCarCreationData *savedCar = &gpGameData->m_savedCars[world][i];
                MakePreBuiltCarMenuItem(lastId + 1, i + 0x25, savedCar, item);
                menu->AddItem(item, column);
                MakeGarageCarMenuItem(i, savedCar, item);
                menu->AddItem(item, column);
                lastId++;
            }
        }
    }

    cLegoUniqueBlocks *blocks = m_brickMgr->uniqueBlocks;
    int numBlocks = blocks->m_numBlocks;
    sFileName name;
    int brickType;
    for (int type = 0; type <= 5; type++) {
        int numBricks[5] = { 0, 0, 0, 0, 0 };
        for (i = 0; i < numBlocks; i++) {
            int worlds = blocks->GetWorldMask(i) & m_mode;
            if (worlds) {
                name = *(sFileName *)blocks->GetName(i, brickType);
                if (brickType == type) {
                    for (world = 0; world < 5; world++) {
                        if (worlds & (1 << world))
                            numBricks[world]++;
                    }
                }
            }
        }

        int numGroups[5] = { 1, 1, 1, 1, 1 };
        int groupSize[5];
        int remainder[5];
        for (world = 0; world < 5; world++) {
            if (numBricks[world] > 0)
                numGroups[world] = (numBricks[world] - 1) / 6 + 1;
            groupSize[world] = numBricks[world] / numGroups[world];
            remainder[world] = numBricks[world] - groupSize[world] * numGroups[world];
        }

        int left[5];
        int error[5];
        for (world = 0; world < 5; world++) {
            left[world] = groupSize[world];
            error[world] = remainder[world];
            if (error[world] >= numGroups[world]) {
                left[world]++;
                error[world] -= numGroups[world];
            }
        }

        for (i = 0; i < numBlocks; i++) {
            int worlds = blocks->GetWorldMask(i) & m_mode;
            if (worlds) {
                name = *(sFileName *)blocks->GetName(i, brickType);
                if (brickType == type) {
                    MakeBrickMenuItem(blocks, name.name, brickType, i, item);
                    int column = 1;
                    if (m_mode == -1)
                        column = worlds;
                    menu->AddItem(item, column);

                    int ticks = 0;
                    for (world = 0; world < 5; world++) {
                        if (worlds & (1 << world)) {
                            left[world]--;
                            if (left[world] == 0) {
                                if (m_mode == -1)
                                    ticks |= 1 << world;
                                else
                                    ticks |= 1;
                                left[world] = groupSize[world];
                                error[world] += remainder[world];
                                if (error[world] >= numGroups[world]) {
                                    left[world]++;
                                    error[world] -= numGroups[world];
                                }
                            }
                        }
                    }

                    if (ticks != 0 && type != 0) {
                        MakeTickMenuItem(brickType + 3, item);
                        menu->AddItem(item, ticks);
                    }
                }
            }
        }
    }
    menu->SetFont(m_font);
    menu->EndBuild();
}
