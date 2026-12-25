#ifndef LR2_CHARACTERBUILDER_H
#define LR2_CHARACTERBUILDER_H
#include "LayoutCheck.h"

// Character Builder.cpp — cCharacterBuilderManager, the front-end minifig-customisation manager (borrows a
// 3D minifig/camera/lights from the secondary manager, drives a scrolling body-part menu). PS2 oracle:
// Character Builder.cpp / cCharacterBuilderManager (LR2.MAP). PC cluster anchored 2026-07-20 via
// references_to cSecondaryManager::ReturnMiniFig (0x4291e0) -> ReturnMiniFig 0x464a60 (offsets +0x2720/
// +0x271c match PS2). Cluster ~0x464840-0x465xxx. A LARGE object (fields at +0x271c..+0x27ac+).
//
// Borrowed-resource slots (PS2=PC): minifig* @+0x271c / id @+0x2720; camera* @+0x2724 / id @+0x2728;
// ambient* @+0x272c / id @+0x2730; 2 directional lights out @+0x2734/+0x2738 / ids @+0x273c/+0x2740.

#include "Secondaries.h"   // cSecondaryManager (Return*/light-return callees) + cCamera/cLegoMiniFig/... fwd decls

// Embedded sub-object ctors run by the manager ctor (declared-only views; masked relocs).
// cStaticOverlayManager::cStaticOverlayManager() 0x00460680 is include/BuilderCommon.h's own ctor
// (defined in BuilderCommon.cpp). A local cCBMStaticOverlayCtor/cCBStaticOverlayCtor view named it
// `Ctor` -- a duplicate mangled name for it. The call site now uses PLACEMENT NEW, which is how this
// tree already spells construct-on-existing-storage (~40 TUs); collapse 2026-07-30.
#include "BuilderCommon.h"   // cStaticOverlayManager + cScrollingMenu spine      // cStaticOverlayManager::cStaticOverlayManager 0x00460680 (@+0xc)
// cScrollingMenu::cScrollingMenu(int) 0x004609e0 -- same story, same fix (was cCBMScrollingMenuCtor /
// cCBScrollingMenuCtor::Ctor). // cScrollingMenu::cScrollingMenu(int) 0x004609e0 (@+0x410)

#include "Overlay.h"   // cTextString and cOverlay
#include "CharacterInfo.h"   // sCharacterInfo
#include "NPCText.h"   // cNPCTextManager::RemoveNPCText

struct cDirectionalLight;
struct cAmbientLight;

// LAYOUT 03.12.2026 (raw cleanup): size 0x27b4 (cSecondaryManager::Initialise allocates it). The two
// sub-objects are ATTESTED by the ctor (placement-constructed at +0xc / +0x410) and by the PS2 dtor; the
// borrowed-resource slots are PS2=PC (header comment above). Other names [inferred] from the PC bodies.
struct cCharacterBuilderManager {
    static const float SCROLL_DELAY_TIME;   // LR2.MAP, unused; type [inferred]
    int                    m_mode;            // +0x0000  -1 = inactive (ctor/End)
    int                    m_world;           // +0x0004  Begin(world): saved-part row / NPC intro arg
    struct cFont          *m_font;            // +0x0008  Initialise(font)
    cStaticOverlayManager  m_overlays;        // +0x000c
    cScrollingMenu         m_menu;            // +0x0410  (0x28 items)
    cLegoMiniFig          *m_miniFig;         // +0x271c
    int                    m_miniFigId;       // +0x2720  -1 = not borrowed
    cCamera               *m_camera;          // +0x2724
    int                    m_cameraId;        // +0x2728
    cAmbientLight         *m_ambient;         // +0x272c
    int                    m_ambientId;       // +0x2730
    cDirectionalLight     *m_lights[2];       // +0x2734
    int                    m_lightIds[2];     // +0x273c
    int                    m_scrollDir;       // +0x2744  DrawPartOverlays switch
    int                    m_nextScrollDir;   // +0x2748  InitScrollingState `a`
    float                  m_scrollTime;      // +0x274c
    float                  m_scrollDuration;  // +0x2750  InitScrollingState `b`
    float                  m_scrollRate;      // +0x2754  1 / m_scrollDuration
    float                  m_scrollDelay;     // +0x2758  InitScrollingState: 0.1f
    cOverlay              *m_partOverlays[2]; // +0x275c
    int                    m_texPage;         // +0x2764  current part texture page
    int                    m_prevTexPage;     // +0x2768
    int                    m_iconTex;         // +0x276c  LoadTexture handle
    cFont                 *m_2770;            // +0x2770  (Initialise: copy of the text-props font)
    cTextString           *m_texts[5];        // +0x2774
    int                    m_torsoBase;       // +0x2788  first unlocked torso - 8
    int                    m_legsBase;        // +0x278c
    int                    m_headBase;        // +0x2790
    int                    m_faceBase;        // +0x2794
    sCharacterInfo         m_character;       // +0x2798  the parts picked so far (Update copies all four words)
    int                    m_characterId;     // +0x27a8  Update -> sRacePlayerRecord::m_characterId [inferred]
    int                    m_dirty;           // +0x27ac  InitScrollingState/Begin: 1
    float                  m_finishTime;      // +0x27b0  seconds since the last part was accepted (fadd 0x464415) [inferred]

    cCharacterBuilderManager();   // 0x00463ec0 (build 2 sub-objects + init borrowed-resource slots to -1/0)
    // 0x00463f20 (PS2 `~cCharacterBuilderManager` 0x270cf0, 100B) -- added 40e. Tears the two embedded
    // members down in REVERSE construction order: the cScrollingMenu @+0x410 first, then the
    // cStaticOverlayManager @+0xc. SAFE TO DECLARE: the only other TU that names this class
    // (src/secondaries/Secondaries.cpp) reaches it through a POINTER, never by value and never via
    // `delete` -- so no new destructor calls are generated anywhere. Verified before adding.
    ~cCharacterBuilderManager();
    void Begin(int a);      // 0x004644d0  enter the character builder (PS2 Begin__24cCharacterBuilderManagerFi
                            //             @0x2714b0; PC body uses the +0x274c..+0x27ac field band)
    void Destroy();         // 0x004647c0 (PS2 Destroy__24cCharacterBuilderManagerFv)
    void ReturnMiniFig();   // 0x00464a60  return borrowed minifig (@+0x271c/+0x2720)
    void ReturnCamera();    // 0x00464d30  return borrowed 3D camera (@+0x2724/+0x2728)
    void SetUpCamera();     // 0x00464c20 (PS2 SetUpCamera__24cCharacterBuilderManagerFv @0x271d90)
    void SetUpMiniFig();    // 0x004648c0 (PS2 SetUpMiniFig__24cCharacterBuilderManagerFv @0x271950)
    void SetUpLights();     // 0x00464aa0 (PS2 SetUpLights__24cCharacterBuilderManagerFv)
    void DrawPartOverlays(float dt);  // 0x00464d70 (PS2 DrawPartOverlays__24cCharacterBuilderManagerFf)
    void ClipOverlayToViewport(struct cOverlay *ov);  // 0x00464ff0 (PS2
    void Initialise(struct cFont *font);  // 0x00463f40 (PS2
                            //   Initialise__24cCharacterBuilderManagerFP5cFont @0x270d60)
    void BuildScrollingMenu();           // 0x00464840 (PS2
                            //   BuildScrollingMenu__24cCharacterBuilderManagerFv)
                            //   ClipOverlayToViewport__24cCharacterBuilderManagerFP8cOverlay)
                            //   borrow a minifig, map saved part choices onto the 4 menu tiers
                            //   borrow the 3D camera, set its viewport/FOV, aim it at the minifig
    void ReturnLights();    // 0x00464bb0  return 2 directional lights (@+0x2740 down) + ambient (@+0x272c/+0x2730)
    int  SelectBodyPart(sScrollingMenuItem &item);   // 0x00465240 (PS2 Fr18sScrollingMenuItem)
    void InitScrollingState(int a, float b);  // 0x00465210  seed the part-scroll animation state fields
    void ApplyBodyPart(struct sScrollingMenuItem &item);  // 0x004653b0 (PS2 ApplyBodyPart__24cCharacterBuilderManagerFR18sScrollingMenuItem @0x272860)
    void End();             // 0x00464700 (PS2 0x00271710)
    int  Update(float dt, struct cSecondaryControls *controls);   // 0x00464240 (PS2 0x00271100)
};
LR2_CHECK(sizeof(cCharacterBuilderManager) == 0x27b4);
LR2_CHECK((unsigned)&((cCharacterBuilderManager *)0)->m_miniFig == 0x271c);

#endif // LR2_CHARACTERBUILDER_H
