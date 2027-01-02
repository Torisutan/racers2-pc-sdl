#ifndef LR2_CARBUILDERMANAGER_H
#define LR2_CARBUILDERMANAGER_H
#include "LayoutCheck.h"

// Car Builder Manager.cpp — cCarBuilderManager: assembled-car build state. Owns a stored-wheel-model
// table pointer @+0x27e0. PS2 oracle: cCarBuilderManager (GetStoredWheelModel 0x26d870).
// PC GetStoredWheelModel 0x00467ea0 (`(*(cModel***)(this+0x27e0))[idx]`).

#include "Secondaries.h"                 // cSecondaryManager::ReturnMiniFig (0x004291e0)
#include "MemorySystem.h"                // cMemorySystem::GetMemorySys / GetMemoryHigh
#include "Models.h"                      // cModel::Read (0x004a7d40)
struct cLegoMiniFig;
class cLegoUniqueBlocks;
// g_secondaryManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

#include "FileName.h"                    // sFileName (the table's element type)

// gLegoWheelModelFileNames (LoadWheelModels' table) is declared in LegoCar.h, its PS2 compiland's header.


struct sBrickCreationWrapper;   // opaque (passed through into the menu-item descriptor)
// Per-world pre-built-car index tables walked by LoadPreBuiltCars. NAMES ARE ATTESTED — the PS2 twin
// renders them as FirstCarsPerWorld / NumCarsPerWorld.
extern int FirstCarsPerWorld[];   // 0x0053ee48  index of the world's first car in the secondary manager's list
extern int NumCarsPerWorld[];     // 0x0053ee34  how many cars that world contributes

// Per-pre-built-car label table (name + subtitle handles), 8 bytes/entry, index clamped to 0x25. The two
// columns are addressed as separate base symbols (the OG folds each field offset into its own reloc disp).

// Ctor views for the two EMBEDDED sub-objects cCarBuilderManager builds in place. Uniquely named
// (cCBM* not cCB*) so they cannot collide with CharacterBuilder.h's identical pair — cCharacterBuilder-
// Manager is this class's twin and builds the same two sub-objects at different offsets.
// cStaticOverlayManager::cStaticOverlayManager() 0x00460680 is include/BuilderCommon.h's own ctor
// (defined in BuilderCommon.cpp). A local cCBMStaticOverlayCtor/cCBStaticOverlayCtor view named it
// `Ctor` -- a duplicate mangled name for it. The call site now uses PLACEMENT NEW, which is how this
// tree already spells construct-on-existing-storage (~40 TUs); collapse 2026-07-30.      // cStaticOverlayManager::cStaticOverlayManager 0x00460680 (@+0x8c)
// cScrollingMenu::cScrollingMenu(int) 0x004609e0 -- same story, same fix (was cCBMScrollingMenuCtor /
// cCBScrollingMenuCtor::Ctor). // cScrollingMenu::cScrollingMenu(int) 0x004609e0 (@+0x490)

// Car Builder.cpp keeps its camera and car placement vectors and CarDisplayInfo as file constants (LR2.MAP: local, .rodata).
#include "Maths.h"   // Vector

// The two fit bounds and their reciprocals -- the OG multiplies by the reciprocal rather than dividing,
// so both objects are real and both are needed. Values attested by the twin's folded literals.
extern float g_2p2_53298c;    // 0x0053298c  (= 2.2f)   width bound
extern float g_recip2p2_532988;   // 0x00532988  (= 1/2.2f)
extern float g_6_532984;      // 0x00532984  (= 6.0f)   height bound
extern float g_recip6_530f94; // 0x00530f94  (= 1/6.0f)

// cCamera::PointAtThereFromHere 0x004bb120 is declared on the REAL cCamera in Camera.h (included
// below) -- NOT as a free function here, which would mint a wrong mangled name.
#include "Camera.h"   // cCamera::PointAtThereFromHere

struct cSecondaryControls;   // fwd -- Update() takes one; real definition in SecondaryControls.h
#include "BuilderCommon.h"   // cStaticOverlayManager + cScrollingMenu, embedded by value below
struct cBrickManager;        // BrickBuilder.h
struct cCarDisplay;
struct cTextString;
struct cAmbientLight;
struct cDirectionalLight;

// cCarBuilderManager LAYOUT (02.12.2026, CarBuilderManager.cpp raw cleanup). Offsets are read off the PC
// bodies (ctor 0x00467af0, End, LoadPreBuiltCars, the Return* trio, SetUpLights, LoadWheelModels); the PS2
// twins use the same offsets. sizeof 0x27e4 = the Secondaries.cpp allocation. Names [inferred] unless noted.
class cCarBuilderManager {
public:
    void KeepUnfinished();          // port: into a free place of the garage, when the race of a network game begins
    int           m_mode;                   // +0x0000 zeroed by the ctor
    int           m_world;                  // +0x0004 indexes FirstCarsPerWorld / the saved-car bank (-1 = none)
    int           m_state;                  // +0x0008 builder FSM state (GetState; End sets -1; GoBack sets 1)
    int           m_player;                 // +0x000c player record index (SetUpMiniFig's appearance)
    int           m_subState;               // +0x0010 GetState's out-param
    int           m_i14;                    // +0x0014 zeroed by the ctor
    float         m_timer;                  // +0x0018 seconds in state 0 or 3 (Update adds dt at 0x468422) [inferred]
    struct cFont *m_font;                   // +0x001c Initialise's font
    cBrickManager *m_brickMgr;              // +0x0020 the brick manager being built into
    cCarDisplay  *m_carDisplay;             // +0x0024
    int           m_numPreBuiltCars;        // +0x0028 LoadPreBuiltCars: per-world pre-built car ids...
    int           m_numGarageCars;          // +0x002c ...then the occupied saved-car records
    int           m_i30;                    // +0x0030
    sBrickCreationWrapper *m_cars[16];      // +0x0034 the world's pre-built cars, then the non-empty saved ones (LoadPreBuiltCars;
                                            //         GetDriverPos reads m_cars[m_i30]->m_bricks[m_lead-1])
    cTextString  *m_texts[6];               // +0x0074 [5] = the bricks-left counter (SetBricksLeftText)
    cStaticOverlayManager m_overlays;       // +0x008c (0x404)
    cScrollingMenu m_menu;                  // +0x0490 the scrolling brick menu (ctor arg 800)
    int           m_iconTexture;            // +0x279c the blue peg tile loaded by Initialise [inferred]
    int           m_cameraSlot[2];          // +0x27a0 borrowed 3D camera slots (-1 = none)
    cCamera      *m_cameras[2];             // +0x27a8
    float         m_orbitAngle;             // +0x27b0 orbit camera angle (UpdateCameras: cos/sin, += rate*dt) [inferred]
    float         m_orbitRate;              // +0x27b4 orbit angular speed [inferred]
    cAmbientLight *m_ambient;               // +0x27b8
    int           m_ambientSlot;            // +0x27bc
    cDirectionalLight *m_lights[3];         // +0x27c0
    int           m_lightSlots[3];          // +0x27cc
    cLegoMiniFig *m_minifig;                // +0x27d8 the borrowed builder minifig
    int           m_minifigSlot;            // +0x27dc
    cModel      **m_wheelModels;            // +0x27e0 14 stored wheel models (LoadWheelModels)

    cCarBuilderManager();                   // 0x00467af0 (PS2 0x0026d220)
    ~cCarBuilderManager();                  // 0x00467b80 (PS2 0x0026d340)
    void    Destroy();                      // 0x00468ee0 (PS2 0x0026ee40)
    void    SetUpCameras();                 // 0x00469aa0 (PS2 0x0026ffc0)
    void    GoBackToScrollingMenu();        // 0x00469630 (PS2 0x0026f9c0)
    void    DisableMenuItems();             // 0x004696e0 (PS2 0x0026fac0)
    void    Begin(int a, int b, int c);     // 0x00467ff0 (PS2 Begin__18cCarBuilderManagerFiii @0x26da20)
    void    Initialise(struct cFont *font, int world);   // 0x00467ba0 (PS2 0x0026d3b0)
    void    LoadWheelModels();              // 0x00467de0 (PS2 LoadWheelModels__18cCarBuilderManagerFv @0x26d7c0)
    // 0x00467e50 -- the exact teardown complement of LoadWheelModels above: release the 14 stored wheel
    // models and free the table itself. **NAME IS OURS**: LR2.MAP has NO row here (the PS2 inlined this
    // into Destroy(), whose PC copy at 0x00468ee0 is its only caller), and all 29 cCarBuilderManager
    // symbols in tools/ps2_symbols.json carry addresses, so no address-less entry names it either.
    // Non-virtual; cCarBuilderManager has no base, so nothing can be hidden.
    void    FreeWheelModels();              // 0x00467e50 [name OURS]
    void    LoadPreBuiltCars();             // 0x00467eb0 (PS2 LoadPreBuiltCars__18cCarBuilderManagerFv @0x26d890)
    void    End();                          // 0x00468e30 (PS2 End__18cCarBuilderManagerFv @0x26ed10)
    void    SetUpMiniFig();                 // 0x004697a0 (PS2 SetUpMiniFig__18cCarBuilderManagerFv @0x26fc00)
    // PC-ONLY outlined helper: clears the (+0x28 + +0x2c) car-list slots at +0x30 backward and zeroes both
    // counts. PS2 INLINES this as End's trailing loop, so there is no PS2 symbol — the name is [inferred].
    void    ClearPreBuiltCars();            // 0x00467f50
    void    BuildScrollingMenu();           // 0x00468f40 (PS2 0x0026ef90)
    void    MakeTickMenuItem(int a, cScrollingMenu::sInitScrollingMenuItem &out);   // 0x00469450 (fill the tick-icon menu item)
    void    MakePreBuiltCarMenuItem(int a, int b, sBrickCreationWrapper *wrap, cScrollingMenu::sInitScrollingMenuItem &out);  // 0x004694b0
    void    MakeGarageCarMenuItem(int a, sBrickCreationWrapper *wrap, cScrollingMenu::sInitScrollingMenuItem &out);           // 0x00469530
    void    MakeBrickMenuItem(cLegoUniqueBlocks *blocks, char *name, int type, int idx, cScrollingMenu::sInitScrollingMenuItem &out);  // 0x00469590
    // 0x00469c50 (PS2 UpdateCameras__18cCarBuilderManagerFf) -- reposition both builder cameras.
    void    UpdateCameras(float dt);
    cModel* GetStoredWheelModel(int idx);   // 0x00467ea0
    void    ReturnMiniFig();                // 0x004698e0 — hand the built minifig (@+0x27d8/idx @+0x27dc) back
    void    SetBricksLeftText();            // 0x00469fc0 — format the remaining brick count into the counter text

    // 0x00468350 (PS2 Update__18cCarBuilderManagerFfP18cSecondaryControls) -- the car-builder MAIN
    // FSM. Decoded 2026-08-01; not reconstructed (2784B, large-fn class).
    int     Update(float dt, cSecondaryControls *ctrl);

    // 0x00467f80 -- PC-ONLY FACTORED HELPER: copy the current build into the 8-slot saved-car bank
    // (slot -1 = first free). The PS2 twin INLINES this at both of its call sites, so the oracle has
    // no name for it. TODO: name is LOCAL/low-confidence -- the oracle cannot attest it.
    void    SaveCarToGarage(int slot);
    int     GetState(int &out);             // 0x0046a000 — map internal state@+8 to an external state code
    int     GetChooseBrickState();          // 0x0046a040 (jump-table state map; called by GetState) DONE
    void    SetUpLights();                  // 0x00469920 — borrow 1 ambient + 3 directional lights and load them
    void    ReturnLights();                 // 0x00469a30 — return the 3 directional lights + 1 ambient light
    void    ReturnCameras();                // 0x00469c10 — return the 2 checked-out 3D cameras
    int     GetChassisIndexFromChassisName(char *name);  // 0x0046a200 — index of `name` in the chassis table
    void    GetDriverPos(Vector &pos);                   // 0x0046a100 (PS2 GetDriverPos__18cCarBuilderManagerFR6Vector, `ret 4`)
    void DestroyPreBuiltCars();                                         // LR2.MAP, unused; return type [inferred]
    void DestroyWheelModels();                                          // LR2.MAP, unused; return type [inferred]
    void GetBrickRootName(char *, char *);                              // LR2.MAP, unused; return type [inferred]
    void GetCarBuilderWorldDir(int, char *);                            // LR2.MAP, unused; return type [inferred]
    void MakeDividerMenuItem(int, int *, cScrollingMenu::sInitScrollingMenuItem &);  // LR2.MAP, unused; return type [inferred]
};
LR2_CHECK(offsetof(cCarBuilderManager, m_menu) == 0x490);
LR2_CHECK(offsetof(cCarBuilderManager, m_cameraSlot) == 0x27a0);
LR2_CHECK(sizeof(cCarBuilderManager) == 0x27e4);

// The 41-entry chassis-name table GetChassisIndexFromChassisName scans (0x00546b94 .. 0x00546c38).
extern const char *g_chassisNames[41];   // 0x00546b94


#endif // LR2_CARBUILDERMANAGER_H
