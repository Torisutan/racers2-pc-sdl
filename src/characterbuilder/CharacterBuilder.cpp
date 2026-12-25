// Character Builder.cpp — cCharacterBuilderManager (front-end minifig-customisation manager). PS2 twin
// Character Builder.cpp / cCharacterBuilderManager. Backend base. See include/CharacterBuilder.h.

#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include "CharacterBuilder.h"
#include "Camera.h"          // cCamera (SetDimensions/SetCameraActive/PointAtThereFromHere) + cRect + g_screenSize
#include "Maths.h"           // Vector
#include "Minifigs.h"       // cLegoMiniFig (Pick*/ChangeMiniFigMode)
#include "Bodyparts.h"      // gBodypartMgr (unlocked-part counts)
#include "GameData.h"       // gpGameData (saved per-world part choices)
#include "NPCText.h"        // g_npcTextMgr + StartNPCText
#include "Point.h"          // sPoint
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "Lighting.h"      // sBuilderLightDesc + cAmbientLight/cDirectionalLight SetLightInfo, cLight::SwitchLight
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "SecondaryControls.h"
#include "SoundEffect.h"
#include "BuilderOverlays.h"            // CharBuilderProps
#include "CharacterBuilderMenuTest.h"   // the menu tables

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_tenth532724 = 0.1f;   // 0x00532724
static const float g_pt009_532728 = 0.009f;   // 0x00532728
static const float g_pt055_53272c = 0.055f;   // 0x0053272c

// [inferred names] Named in the source: retail loads them from memory where a plain number is folded or stored directly.
const float RightColumnX = 0.9f;   // 0x00532730
const float MinimumColumnGap = 0.5f;   // 0x00532734
const float ShadowOffset = 0.005f;   // 0x00532738

// The descriptor of the builder's own minifig.
static sInitLegoMiniFig fig_init(0, 5, 0, 0, 0, NoName);   // 0x00570d00

// The builder's lights: the ambient colour, a light grey, and the two directional lights.
static const cRGBA CharacterBuilderAmbLightCol(150, 150, 150, 255);   // 0x00570cf8
static sBuilderLightDesc CharacterBuilderDirLightInit[2] = {   // 0x00570d88
    sBuilderLightDesc(sColour(0.5f, 0.5f, 0.5f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
                      sColour(1.0f, 1.0f, 1.0f, 1.0f), Vector(1.0f, -1.0f, 0.0f)),
    sBuilderLightDesc(sColour(0.7f, 0.7f, 0.7f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
                      sColour(1.0f, 1.0f, 1.0f, 1.0f), Vector(-1.0f, 1.0f, -1.0f))
};

// Furthest right a part label may start: just short of the right-hand column.
float g_pt85_570d80 = RightColumnX - 0.05f;   // 0x00570d80
// placement new: provided by include/CollisionSystem.h (reached via Minifigs.h). Defining it here too
// is a redefinition (C2084), so this TU relies on that one.

// The cSecondaryManager singleton the builder borrows its minifig/camera/lights from (same slot 0x554470
// as Select Racer/Select Car). Loaded as `mov ecx,[0x554470]`.
// g_secondaryManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cCharacterBuilderManager::ReturnMiniFig()  (OG 0x00464a60, 0x35 bytes; PS2 0x00271b30) — hand the borrowed
// 3D minifig (@+0x271c, id @+0x2720) back to the secondary manager (guarded !=-1), clear the ptr, mark free.
// Body-confirmed vs PS2 0x271b30 (twin of cMiniFigSelect::ShutDown's minifig return).
void cCharacterBuilderManager::ReturnMiniFig()
{
    if (m_miniFigId != -1) {
        gTheGameManager.m_secondaryMgr->ReturnMiniFig(m_miniFig, m_miniFigId);
        m_miniFig = 0;
        m_miniFigId = -1;
    }
}

// cCharacterBuilderManager::ReturnCamera()  (OG 0x00464d30, 0x35 bytes; PS2 0x00271ff0) — return the borrowed
// 3D camera (@+0x2724, id @+0x2728). Body-confirmed vs PS2 0x271ff0.
void cCharacterBuilderManager::ReturnCamera()
{
    if (m_cameraId != -1) {
        gTheGameManager.m_secondaryMgr->ReturnCamera3D(m_camera, m_cameraId);
        m_camera = 0;
        m_cameraId = -1;
    }
}


// cCharacterBuilderManager::SetUpLights()  (OG 0x00464aa0, 0x107; PS2 0x00271b80) -- the 2-light twin of
// cCarBuilderManager::SetUpLights: borrow the ambient light (+0x272c/+0x2730) and two directional lights
// (+0x2734.., ids +0x273c..) from the secondary manager and load each with its preset.
void cCharacterBuilderManager::SetUpLights()
{
    if (m_ambientId == -1)
        m_ambientId = gTheGameManager.m_secondaryMgr->GetAmbientLight(m_ambient);

    m_ambient->m_init.m_colour = CharacterBuilderAmbLightCol;
    m_ambient->SetLightInfo();

    for (int i = 0; i < 2; i++) {
        if (m_lightIds[i] == -1) {
            m_lightIds[i] = gTheGameManager.m_secondaryMgr->GetDirectionalLight(m_lights[i]);
            sBuilderLightDesc &d = CharacterBuilderDirLightInit[i];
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

// cCharacterBuilderManager::ReturnLights()  (OG 0x00464bb0, 0x6d bytes; PS2 0x00271cf0) — return the 2 borrowed
// directional lights (ids walked DOWN from @+0x2740, out ptrs at p[-2] @+0x2738/+0x2734) then the ambient light
// (@+0x272c, id @+0x2730). Body-confirmed vs PS2 0x271cf0.
// PS2 shape: indexed loop i = 1 down to 0 over the real member arrays (byte-identical; the old
// walking-pointer version was a false strength-reduction floor).
void cCharacterBuilderManager::ReturnLights()
{
    for (int i = 1; i >= 0; i--) {
        if (m_lightIds[i] != -1) {
            gTheGameManager.m_secondaryMgr->ReturnDirectionalLight(m_lights[i], m_lightIds[i]);
            m_lightIds[i] = -1;
            m_lights[i] = 0;
        }
    }
    if (m_ambientId != -1) {
        gTheGameManager.m_secondaryMgr->ReturnAmbientLight(m_ambient, m_ambientId);
        m_ambientId = -1;
        m_ambient = 0;
    }
}

// cCharacterBuilderManager::InitScrollingState(int, float)  (OG 0x00465210, 0x2c bytes; PS2 0x002725a0) —
// seed the body-part scroll-animation state: @+0x2758 = 0.1f (from the float pool @0x532724), @+0x2748 = a,
// @+0x2750 = b, @+0x27ac = 1. Body-confirmed vs PS2 0x2725a0 (field roles per the oracle sig; the raw dword
// moves are what the byte-match pins).
void cCharacterBuilderManager::InitScrollingState(int a, float b)
{
    m_scrollDelay = g_tenth532724;
    m_nextScrollDir = a;
    m_scrollDuration = b;
    m_dirty = 1;
}

// cCharacterBuilderManager::cCharacterBuilderManager()  (OG 0x00463ec0, 0x5b bytes; PS2 0x00270c60) — build the
// embedded static-overlay manager (@+0xc) and the scrolling body-part menu (@+0x410, 0x28 items), then reset the
// borrowed-resource id slots to -1 (minifig/camera/ambient @+0x2720/+0x2728/+0x2730, 2 light ids @+0x273c/+0x2740)
// and clear the figure (+0x2798..+0x27a4, its own constructor). First word (@+0) = -1 (no active mode).
cCharacterBuilderManager::cCharacterBuilderManager()
    : m_mode(-1), m_menu(0x28), m_miniFigId(-1), m_cameraId(-1), m_ambientId(-1)
{
    for (int i = 0; i < 2; i++)
        m_lightIds[i] = -1;
}

// cCharacterBuilderManager::~cCharacterBuilderManager()  (OG 0x00463f20, 0x18 bytes; PS2
// `~cCharacterBuilderManager` 0x270cf0, 100B) — tear down the two embedded members the ctor above built,
// in REVERSE construction order: the cScrollingMenu @+0x410 first, then the cStaticOverlayManager @+0xc.
//
// ANCHOR: PS2 Character Builder.cpp runs cCharacterBuilderManager() 0x270c60 -> **~cCharacterBuilderManager
// 0x270cf0** -> Initialise(cFont*) 0x270d60, and the PC runs 0x00463ec0 -> THIS -> 0x00463f40. Both rowed
// neighbours are this file and nothing is rowed between them; no existing row claims the name.
//
// **THE MEMBER TYPES WERE NOT GUESSED — THE CTOR ABOVE ALREADY DOCUMENTS BOTH** (`new (base + 0xc)
// cStaticOverlayManager()` and `new (base + 0x410) cScrollingMenu(0x28)`).
//
// The two calls resolve to 0x00460a50 (~cScrollingMenu, byte-matched in tick 40d) and 0x00479030
// (cStaticOverlayManager::ShutDown). **0x00479030 IS AN ICF-FOLDED EMPTY STUB — one `c3` — SHARED WITH
// cMenuItem::ShutDown**, which is why the same address is reached here and from ~cScrollingMenu's tail
// jump on a different class's instance. Two classes, one folded no-op; not a mis-attribution.
//
// EXTENT: 5 bytes of 0x90 leading filler (the ctor ends 0x00463f1b); ends `c3` at +0x17.
cCharacterBuilderManager::~cCharacterBuilderManager()
{
    // m_menu then m_overlays are destroyed implicitly (reverse declaration order).
}

// cCharacterBuilderManager::End()  (OG 0x00464700, 0xbc bytes; PS2 0x00271710) — leave the character
// builder. Clear the active-mode word @+0x0, drop any NPC prompt still showing (only when the NPC text
// manager @0x00554490 is idle, +0x5c == 0), hide the embedded static-overlay manager (@+0xc) and
// scrolling menu (@+0x410), return every borrowed resource (minifig, lights, camera), hide the two
// borrowed overlays (@+0x275c/+0x2760) and blank the five text strings (@+0x2774..+0x2784), then clear
// the mode word again — the OG really does write it twice. Body-confirmed vs PS2 0x271710.
void cCharacterBuilderManager::End()
{
    m_mode = -1;

    if (gTheGameManager.m_npcTextMgr->npcType == 0)
        gTheGameManager.m_npcTextMgr->RemoveNPCText(0);

    m_overlays.Hide();
    m_menu.Hide();

    ReturnMiniFig();
    ReturnLights();
    ReturnCamera();

    m_partOverlays[0]->SetVisibility(0);
    m_partOverlays[1]->SetVisibility(0);

    m_texts[0]->SetText(-1, 0, 0.0f);
    m_texts[1]->SetText(-1, 0, 0.0f);
    m_texts[2]->SetText(-1, 0, 0.0f);
    m_texts[3]->SetText(-1, 0, 0.0f);
    m_texts[4]->SetText(-1, 0, 0.0f);

    m_mode = -1;
}

// ---------------------------------------------------------------------------------------------
// cCharacterBuilderManager::SetUpCamera()  (OG 0x00464c20, 0x107 bytes; PS2
// SetUpCamera__24cCharacterBuilderManagerFv @0x271d90) -- body-confirmed against the twin.
//
// Borrow the 3D camera from the secondary manager, give it a viewport sized as fractions of the
// screen, set a 47.5-degree FOV, make it active, and aim it at the minifig.
//
// FLOAT->INT: the OG rounds with a bare 32-bit `fistp` and no __ftol call, via one SHARED float
// temp that is stored and reloaded four times (fstp [ebp-12] / fld [ebp-12] / fistp). That
// store-reload pair is the inlined parameter of the dev helper FloatToInt (include/FloatToInt.h,
// LR2.MAP FloatToInt__Ff), whose PC body is fld/fistp.
//
// The screen w/h are INTS in the OG (`fild [eax]` / `fild [eax+4]`), converted once each into two
// named float locals -- the height is kept live on the FPU stack (`fst`, not `fstp`) because it is
// consumed immediately by the first multiply.
void cCharacterBuilderManager::SetUpCamera()
{
    cCamera **cam = &m_camera;
    m_cameraId = gTheGameManager.m_secondaryMgr->GetCamera3D(*cam);

    float fw = (float)g_screenSize->w;
    float fh = (float)g_screenSize->h;
    int rh = FloatToInt(fh * 0.634f);
    int rw = FloatToInt(fw * 0.34f);
    int ry = FloatToInt(fh * 0.338f);
    int rx = FloatToInt(fw * 0.055f);

    // Built straight into the outgoing argument area (sub esp,16 + four stores), which is what a
    // temporary constructed in the call expression looks like -- not a named local copied in.
    (*cam)->SetDimensions(cRect(rx, ry, rw, rh));
    (*cam)->m_fov = 47.5f;
    (*cam)->SetCameraActive();

    Vector up;
    up.x = 0.0f;  up.y = 1.0f;  up.z = 0.0f;
    Vector at;
    at.x = 0.0f;  at.y = 0.5f;  at.z = 0.0f;
    Vector eye;
    eye.x = -0.8f;  eye.y = 1.3f;  eye.z = 2.4f;
    (*cam)->PointAtThereFromHere(eye, at, up);
}

// cCharacterBuilderManager::SetUpMiniFig()  (OG 0x004648c0, 0x193; PS2 0x00271950) -- borrow a minifig, take the last
// eight parts of each kind as the choices on offer, and start the menus on the player's saved parts (the first choice
// when a saved part is not among them). The figure ends up in builder mode (3).
void cCharacterBuilderManager::SetUpMiniFig()
{
    if (m_miniFigId == -1)
        m_miniFigId = gTheGameManager.m_secondaryMgr->GetMiniFig(m_miniFig);

    cBodypartManager *bp = gTheGameManager.m_bodypartMgr;
    m_torsoBase = bp->m_numTorsos - 8;
    m_legsBase = bp->m_numLegs - 8;
    m_headBase = bp->m_numHeads - 8;
    m_faceBase = bp->m_numFaceRows - 8;

    sCharacterInfo info = gpGameData->m_characters[m_world];
    int head = info.head - m_headBase;
    int face = info.face - m_faceBase;
    int torso = info.torso - m_torsoBase;
    int legs = info.legs - m_legsBase;
    if (head < 0 || head >= 8)
        head = 0;
    if (face < 0 || face >= 8)
        face = 0;
    if (torso < 0 || torso >= 8)
        torso = 0;
    if (legs < 0 || legs >= 8)
        legs = 0;

    m_miniFig->PickHead(m_headBase - 1);
    m_miniFig->PickFace(m_faceBase + face);
    m_miniFig->PickExpression(0);
    m_miniFig->PickTorso(m_torsoBase - 1, 0);
    m_miniFig->PickLegs(m_legsBase - 1);

    m_menu.SetDefaultSelection(0, face, 0);
    m_menu.SetDefaultSelection(1, head, 0);
    m_menu.SetDefaultSelection(2, torso, 0);
    m_menu.SetDefaultSelection(3, legs, 0);
    m_miniFig->ChangeMiniFigMode(3);
}

// ---------------------------------------------------------------------------------------------
// cCharacterBuilderManager::Begin(int world)  (OG 0x004644d0, 0x22d bytes; PS2
// Begin__24cCharacterBuilderManagerFi @0x2714b0) -- body-confirmed against the twin.
//
// Enter the character builder: reset the state machine, kick off the NPC intro line, show the static
// overlays and the scrolling menu, set up camera/lights/minifig, then lay out the four part labels.
//
// The label X is derived, not fixed: it starts from half the first label's width plus the slack left by the
// third, is capped at 0.85, and is then floored at the first label's width plus 0.5 -- so the pair stays
// on-screen and never overlaps. The second and fourth labels are drop shadows, offset by a constant 0.005.
void cCharacterBuilderManager::Begin(int world)
{
    m_mode = 0;
    m_world = world;
    gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)2, -1.0f, m_world);
    m_overlays.Show();
    SetUpCamera();
    SetUpLights();
    SetUpMiniFig();
    m_menu.Show(m_iconTex, 0);
    m_partOverlays[0]->SetVisibility(1);
    m_scrollTime = 0;

    sScrollingMenuItem sel;
    m_menu.GetCurrentSelection(sel);
    m_texPage = sel.texPage;
    m_prevTexPage = -1;
    m_partOverlays[0]->SetTexturePage(sel.texPage);
    DrawPartOverlays(0.0f);

    m_texts[0]->SetText(0x396, 10, 0.0f);
    m_texts[1]->SetText(0x396, 10, 0.0f);
    m_texts[2]->SetText(0x397, 10, 0.0f);
    m_texts[3]->SetText(0x397, 10, 0.0f);

    // Both widths are NAMED LOCALS: the OG keeps the first one live on the FPU stack across the whole
    // computation (fld st(1)) and reuses it for the floor below, which is what a local looks like -- a
    // re-read from the object would reload it.
    float w0 = m_texts[0]->cachedWidth;
    float w2 = m_texts[2]->cachedWidth;
    float x = (RightColumnX - w2) + w0 * 0.5f;
    if (x > g_pt85_570d80)
        x = g_pt85_570d80;
    if (x < w0 + MinimumColumnGap)
        x = w0 + MinimumColumnGap;

    m_texts[0]->SetPosition(sPoint(x, g_pt009_532728), -1);
    m_texts[1]->SetPosition(sPoint(x + ShadowOffset, g_pt009_532728 + ShadowOffset), -1);
    m_texts[2]->SetPosition(sPoint(RightColumnX, g_pt055_53272c), -1);
    m_texts[3]->SetPosition(sPoint(RightColumnX + ShadowOffset, g_pt055_53272c + ShadowOffset), -1);

    m_texts[4]->SetText(
        gpGameData->m_names[m_world].name, 9, 0.0f);
    m_dirty = 1;
}

// ---------------------------------------------------------------------------------------------
// cCharacterBuilderManager::DrawPartOverlays(float dt)  (OG 0x00464d70, 0x265 bytes; PS2
// DrawPartOverlays__24cCharacterBuilderManagerFf @0x272040) -- body-confirmed against the twin.
//
// Position the two part-preview overlays and run the slide animation between them. While the slide timer
// at +0x274c is still ahead of dt, the direction code at +0x2744 picks one of four slides -- 1/2 slide
// HORIZONTALLY by 0.245, 3/4 slide VERTICALLY by a gap derived from the menu's aspect ratio -- with the
// outgoing overlay moving out as the incoming one moves in. Once the timer expires the second overlay
// parks at 0.825. Then a separate timer at +0x2758 latches the next selection.
//
// ALL the numeric constants here are LITERALS, not externs: none is ever folded with another (every
// expression mixes them with a variable), and 0.58f shows both materialisations -- an integer immediate
// for the plain store and a pool constant when it is an FP operand. cScrollingMenu::ASPECT_RATIO is the
// one real global (LR2.MAP: ASPECT_RATIO__14cScrollingMenu, .rodata, Builder Common.cpp).
void cCharacterBuilderManager::DrawPartOverlays(float dt)
{
    sPoint a, b;
    sScrollingMenuItem sel;
    a.x = 0.58f;
    // The OG emits TWO multiplies here (fmul 0.25 / fmul 0.5); written as one expression MSVC
    // reassociates and folds 0.25f*0.5f into 0.125f. A block-scoped intermediate keeps both.
    { float q = cScrollingMenu::ASPECT_RATIO * 0.25f;
      a.y = 0.55f - q * 0.5f; }
    b = a;

    if (m_scrollTime > dt) {
        float f = m_scrollTime - dt;
        m_scrollTime = f;
        f = f * m_scrollRate;
        switch (m_scrollDir) {
        case 1:
            a.x = 0.58f - f * 0.245f;
            b.x = (1.0f - f) * 0.245f + b.x;
            break;
        case 2:
            a.x = f * 0.245f + 0.58f;
            b.x = b.x - (1.0f - f) * 0.245f;
            break;
        case 4: {
            float s = cScrollingMenu::ASPECT_RATIO * 0.25f;
            s = ((0.762f - s) - (0.55f - s * 0.5f)) + s;
            a.y = f * s + b.y;
            b.y = b.y - (1.0f - f) * s;
            break;
        }
        case 3: {
            float s = cScrollingMenu::ASPECT_RATIO * 0.25f;
            s = ((0.762f - s) - (0.55f - s * 0.5f)) + s;
            a.y = b.y - f * s;
            b.y = (1.0f - f) * s + b.y;
            break;
        }
        }
    } else {
        b.x = 0.825f;
    }

    m_partOverlays[0]->SetPosition(a);
    m_partOverlays[1]->SetPosition(b);
    m_partOverlays[0]->SetTexturePage(m_texPage);
    m_partOverlays[1]->SetTexturePage(m_prevTexPage);
    ClipOverlayToViewport(m_partOverlays[0]);
    ClipOverlayToViewport(m_partOverlays[1]);

    if (m_scrollDelay > dt) {
        float g = m_scrollDelay - dt;
        m_scrollDelay = g;
        if (g < dt) {
            m_scrollDir = m_nextScrollDir;
            m_scrollRate = 1.0f / m_scrollDuration;
            m_scrollTime = m_scrollDuration;
            m_prevTexPage = m_texPage;
            m_menu.GetCurrentSelection(sel);
            m_texPage = sel.texPage;
        }
    }
}

// cCharacterBuilderManager::ClipOverlayToViewport(cOverlay*)  (OG 0x00464ff0, 0x214; PS2 0x00272320) -- a sliding part
// picture shows only inside the preview window: cut off what sticks out on one side in each direction, texture and
// all, and hide a picture that is outside altogether. The literals are the window's left, right, top and bottom.
void cCharacterBuilderManager::ClipOverlayToViewport(cOverlay *ov)
{
    cTextureUV topLeft(0.0f, 1.0f);
    cTextureUV bottomRight(1.0f, 0.0f);
    sPoint pos = ov->props.corner[0];
    sPoint size(0.25f, cScrollingMenu::ASPECT_RATIO * 0.25f);

    float cut;
    if (pos.x < 0.585f) {
        cut = 0.585f - pos.x;
        if (cut > 0.25f) {
            ov->SetVisibility(0);
            return;
        }
        topLeft.u = cut * 4.0f;
        size.x = (1.0f - topLeft.u) * 0.25f;
        pos.x += cut;
    } else if (pos.x > 0.575f) {
        cut = pos.x - 0.575f;
        if (cut > 0.25f) {
            ov->SetVisibility(0);
            return;
        }
        bottomRight.u = 1.0f - cut * 4.0f;
        size.x = bottomRight.u * 0.25f;
    }

    if (pos.y < 0.338f) {
        cut = 0.338f - pos.y;
        if (cut > cScrollingMenu::ASPECT_RATIO * 0.25f) {
            ov->SetVisibility(0);
            return;
        }
        topLeft.v = 1.0f - 1.0f / (cScrollingMenu::ASPECT_RATIO * 0.25f) * cut;
        size.y *= topLeft.v;
        pos.y += cut;
    } else if (pos.y > 0.762f - cScrollingMenu::ASPECT_RATIO * 0.25f) {
        cut = pos.y - (0.762f - cScrollingMenu::ASPECT_RATIO * 0.25f);
        if (cut > cScrollingMenu::ASPECT_RATIO * 0.25f) {
            ov->SetVisibility(0);
            return;
        }
        bottomRight.v = 1.0f / (cScrollingMenu::ASPECT_RATIO * 0.25f) * cut;
        size.y *= 1.0f - bottomRight.v;
    }

    ov->SetPosition(pos);
    ov->SetSize(size);
    ov->SetTexture(topLeft, bottomRight, -1);
    ov->SetVisibility(1);
}

// Initialise() collaborators: the shared array-construct helper 0x00401020 (ArrayConstruct) and its trivial
// element ctor 0x00409190 (TrivialElementCtor), used here to build the two 8-byte UV-pair members inside a
// local sOverlayProps.
#include "ArrayConstruct.h"
// The static-overlay descriptor table this manager hands to cStaticOverlayManager::Build, and its count.
// 0x00543f50 is the TABLE ITSELF, not a pointer to it: the OG's Build call site emits
// `push 543f50h` (an immediate address), which only an array/object declarable at link time gives.
// Declaring it as a pointer made us emit `mov edx,[543f50h]; push edx` (one extra instruction).
// (declared in CharacterBuilder.h)

// ---------------------------------------------------------------------------------------------
// Frame tiling (measured from the retail disassembly of 0x00463f40): the OG's 144-byte frame is
// ONE 8-byte scratch (B+00) + sTextStringProps (B+08, 52) + sOverlayProps (B+3c, 84) = 144 exactly.
// The pair-temp, the drop-shadow cBGRA and the name sPoint are the SAME 8 bytes, reused in turn: they are
// temporaries, so VC6 gives them one slot.

// cCharacterBuilderManager::Initialise(cFont *font)  (OG 0x00463f40, 0x2f8 bytes; PS2
// Initialise__24cCharacterBuilderManagerFP5cFont @0x270d60) -- body-confirmed against the twin.
//
// Build the static overlays and the scrolling menu, then create the five text strings (a label and its
// drop shadow for each of the two counters, plus the name string) and the two part-preview overlays,
// load the builder's background texture, and finish by tearing straight back down through End().
//
// The two drop shadows get colour 0,0,0,0x80 (black at half alpha) and sit one layer BELOW their label
// (5 vs 6), which is what makes them read as shadows.
void cCharacterBuilderManager::Initialise(cFont *font)
{
    m_font = font;
    m_overlays.Build(CharBuilderProps, NumCharBuilderProps);
    BuildScrollingMenu();

    m_2770 = m_font;
    sTextStringProps tsp;
    tsp.font = m_2770;
    tsp.scale = 0.71428573f;

    m_texts[0] = gOverlayManager.GetTextString(tsp, -1);
    m_texts[0]->SetLayer(6);
    m_texts[1] = gOverlayManager.GetTextString(tsp, -1);
    m_texts[1]->SetLayer(5);
    m_texts[1]->SetColour(cBGRA(0, 0, 0, 0x80));

    m_texts[2] = gOverlayManager.GetTextString(tsp, -1);
    m_texts[2]->SetLayer(6);
    m_texts[3] = gOverlayManager.GetTextString(tsp, -1);
    m_texts[3]->SetLayer(5);
    m_texts[3]->SetColour(cBGRA(0, 0, 0, 0x80));

    tsp.scale = 0.6857143f;
    m_texts[4] = gOverlayManager.GetTextString(tsp, -1);
    m_texts[4]->SetPosition(sPoint(0.225f, 0.9f), -1);
    m_texts[4]->SetLayer(6);
    m_texts[4]->SetScale(0.6857143f);

    sOverlayProps op;
    op.flags = 0;
    op.i44 = 0;
    op.colour = cBGRA(255, 255, 255, 255);
    op.texture.m_handle = -1;
    op.corner[0] = sPoint(0.0f, 0.0f);
    op.corner[1] = sPoint(0.25f, (0.25f * cScrollingMenu::ASPECT_RATIO));

    m_partOverlays[0] = gOverlayManager.GetOverlay(op);
    m_partOverlays[1] = gOverlayManager.GetOverlay(op);
    m_partOverlays[0]->SetLayer(6);
    m_partOverlays[1]->SetLayer(6);

    m_iconTex = gpRenderer->LoadTexture(
        "Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga", 0, -1, 1, 1);
    End();
}

// cCharacterBuilderManager::BuildScrollingMenu()  (OG 0x00464840, 0x76 bytes, `ret` at 0x004648b5 then TEN
// `90`) -- populate the embedded cScrollingMenu @+0x410 from the two static tables: open the build, add
// every tier, add every item in column 1, hand it the manager's font (@+8), close the build.
// ORACLE-ATTESTED: `BuildScrollingMenu__24cCharacterBuilderManagerFv`. Called by Initialise above.
//
// **BOTH COUNTS ARE RE-READ FROM THE GLOBAL EVERY ITERATION** -- the OG reloads [0x544be8] / [0x5454f8] at
// the bottom of each loop rather than hoisting into a register, which is exactly what a bare
// `i < NumCharacterBuilderMenuTiers` condition emits. Hoisting either into a local would DIVERGE.
//
// `AddItem`'s two pushes are `push 1` then `push ebx`: right-to-left, so the descriptor is arg1 and the
// column is arg2.
void cCharacterBuilderManager::BuildScrollingMenu()
{
    cScrollingMenu *menu = &m_menu;
    menu->BeginBuild();
    for (int i = 0; i < NumCharacterBuilderMenuTiers; i++)
        menu->AddTier(CharacterBuilderMenuTiers[i]);
    for (int j = 0; j < NumCharacterBuilderMenuItems; j++)
        menu->AddItem(CharacterBuilderMenuItems[j], 1);
    menu->SetFont(m_font);
    menu->EndBuild();
}

// cCharacterBuilderManager::ApplyBodyPart(sScrollingMenuItem&)  (OG 0x004653b0, 0xe4; PS2 0x00272860, LR2.MAP
// `Character Builder.cpp`) -- put the picked part on the borrowed minifig and remember the choice in the
// head/face/torso/legs words @+0x2798..+0x27a4. item.type selects the tier, item.value is the row offset from
// that tier's first unlocked part. PC dispatches through a 4-entry jump table, i.e. a switch (the PS2's
// descending 3/2/1/0 if-chain is GCC's lowering of the same switch). Moved here 08.12.2026 from the orphan
// placeholder src/unknown/tu_004653b0.cpp, whose __stdcall stand-ins were these cLegoMiniFig::Pick* methods on
// m_miniFig (+0x271c, loaded into ecx before every call).
void cCharacterBuilderManager::ApplyBodyPart(sScrollingMenuItem &item)
{
    int id;
    switch (item.type) {
    case 0:
        id = m_faceBase + item.value;
        m_miniFig->PickFace(id);
        m_miniFig->PickExpression(0);
        m_character.face = id;
        m_characterId = (item.value < 5);
        break;
    case 1:
        id = m_headBase + item.value;
        m_miniFig->PickHead(id);
        m_miniFig->PickFace(m_character.face);
        m_miniFig->PickExpression(0);
        m_character.head = id;
        break;
    case 2:
        id = m_torsoBase + item.value;
        m_miniFig->PickTorso(id, 0);
        m_character.torso = id;
        break;
    case 3:
        id = m_legsBase + item.value;
        m_miniFig->PickLegs(id);
        m_character.legs = id;
        break;
    }
}

// cCharacterBuilderManager::Destroy()  (OG 0x004647c0, 0x79 bytes)
void cCharacterBuilderManager::Destroy()
{
    m_texts[4]->Free();
    m_texts[3]->Free();
    m_texts[2]->Free();
    m_texts[1]->Free();
    m_texts[0]->Free();
    m_overlays.Destroy();
    m_menu.Destroy();
    m_partOverlays[0]->Free();
    m_partOverlays[1]->Free();
    gpRenderer->UnloadTexture(m_iconTex, 1);
}

// cCharacterBuilderManager::SelectBodyPart(sScrollingMenuItem &)  (OG 0x00465240, 0x159 bytes) -- the player has
// chosen a head, hat, torso or pair of legs: the figure shows it off and the menu goes one tier down. The last
// tier either ends the builder or starts again at the heads.
int cCharacterBuilderManager::SelectBodyPart(sScrollingMenuItem &item)
{
    int result = 5;

    switch (item.type) {
    case 0:
        m_miniFig->SetNextBuilderAnim("CB_HEAD", 1.0f, 0);
        m_menu.MoveDown(-1);
        InitScrollingState(4, cScrollingMenu::UP_DOWN_TIME);
        m_mode++;
        break;
    case 1:
        m_miniFig->SetNextBuilderAnim("CB_HAT", 1.0f, 0);
        m_menu.MoveDown(-1);
        InitScrollingState(4, cScrollingMenu::UP_DOWN_TIME);
        m_mode++;
        break;
    case 2:
        m_miniFig->SetNextBuilderAnim("CB_TORSO", 1.0f, 0);
        m_menu.MoveDown(-1);
        InitScrollingState(4, cScrollingMenu::UP_DOWN_TIME);
        m_mode++;
        break;
    case 3:
        m_miniFig->SetNextBuilderAnim("CB_LEGS", 0.66f, 0);
        m_menu.MoveDown(-1);
        InitScrollingState(4, cScrollingMenu::UP_DOWN_TIME);
        m_mode++;
        break;
    case 4:
        switch (item.value) {
        case 1:
            result = 2;
            m_menu.MoveDown(-1);
            InitScrollingState(4, cScrollingMenu::UP_DOWN_TIME);
            m_menu.SetDefaultSelection(4, 0, 0);
            m_mode = 0;
            break;
        case 0:
            result = 0;
            m_miniFig->SetNextBuilderAnim("CB_FINISHED", 1.0f, 0);
            m_finishTime = 0.0f;
            m_mode++;
            break;
        }
        break;
    }
    gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)2, -1.0f, m_world);
    return result;
}

// cCharacterBuilderManager::Update(float, cSecondaryControls *)  (OG 0x00464240, 0x28f bytes; PS2 0x00271100) -- one
// frame of the character builder: move through the menu or take a part, and once every part is picked (mode 5) store the
// figure for the race and the game data. Returns 1 when the figure is done, -1 to leave, otherwise 0.
int cCharacterBuilderManager::Update(float dt, cSecondaryControls *controls)
{
    int result = 0;
    int sound = -1;
    sEdgeControlData edge;
    edge.analogEdge = 0;
    edge.analog = 0;
    edge.buttonEdge = 0;
    edge.buttons = 0;
    if (controls) {
        for (int i = 0; i <= 2; i++) {
            if (controls->IsControllerActive(i))
                edge.MergeControlData(*(sEdgeControlData *)controls->GetEdgeControlData(i));
        }
    }

    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    if (mouse)
        mouse->SetCursorActive(0);
    DrawPartOverlays(dt);

    if (m_mode != 5) {
        if (m_menu.Update(dt)) {
            sScrollingMenuItem item;
            m_menu.GetCurrentSelection(item);
            if (m_dirty) {
                m_dirty = 0;
                ApplyBodyPart(item);
            }

            int accept = edge.buttonEdge & 1;
            int move = 0;
            if (!accept) {
                if (edge.analog & 1) {
                    move = -1;
                } else if (edge.analog & 2) {
                    move = 1;
                } else if (mouse && mouse->m_active) {
                    switch (m_menu.CheckMouseActivation(mouse)) {
                    case 1: move = -1;  break;
                    case 2: move = 1;   break;
                    case 3: accept = 1; break;
                    }
                }
            }

            if (move == -1) {
                if (m_menu.MoveLeft()) {
                    InitScrollingState(1, cScrollingMenu::LEFT_RIGHT_TIME);
                    sound = 3;
                }
            } else if (move == 1) {
                if (m_menu.MoveRight()) {
                    InitScrollingState(2, cScrollingMenu::LEFT_RIGHT_TIME);
                    sound = 3;
                }
            } else if (accept) {
                sound = SelectBodyPart(item);
            } else if (edge.buttonEdge & 0x202) {
                sound = 2;
                if (item.type) {
                    m_menu.MoveUp();
                    InitScrollingState(3, cScrollingMenu::UP_DOWN_TIME);
                    m_mode--;
                    gTheGameManager.m_npcTextMgr->StartNPCText((eNPCType)0, (eNPCTextType)2, -1.0f, m_world);
                } else {
                    result = -1;
                }
            }
        }
    } else {
        m_finishTime += dt;
        if (m_finishTime > 5.0f || (edge.buttonEdge & 1)) {
            result = 1;
            sRacePlayerRecord &player = gpRaceData->m_players[m_world];
            player.m_character = m_character;
            player.m_characterId = m_characterId;
            int miniFig = m_world;
            gpGameData->m_characters[miniFig] = m_character;
            miniFig += 8;
            gpGameData->m_curMiniFig[m_world] = miniFig;
        }
    }
    if (sound != -1 && gTheGameManager.m_secondaryMgr->m_sounds[sound])
        gTheGameManager.m_secondaryMgr->m_sounds[sound]->StartSound();
    return result;
}
