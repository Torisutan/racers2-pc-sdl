// Builder Common.cpp — cScrollingTextString (PC reconstruction).
// PS2 oracle: Builder Common.cpp. See include/BuilderCommon.h for layout/anchors. Backend: base.

#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include "PortableMaths.h"
#include "BuilderCommon.h"
#include "Maths.h"        // Quaternion + the extern const PI (CalculateRotationQuat)
#include "RenderObject.h"   // cRenderObject::m_model (Destroy)
#include <string.h>       // strcmp -> inlined by /O2 /Oi to the 2-byte-at-a-time compare (FindOverlayByName)
#include "Secondaries.h"   // cSecondaryManager::ReturnCamera3D (called by ReturnCamera); canonical spine home
#include "MemorySystem.h"  // cMemorySystem::GetMemorySys/GetMemoryHigh (BeginBuild's pool alloc); canonical spine home
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "BuilderOverlays.h"   // ScrollingMenuProps
#include <iterator>      // std::size

// The menu constants in retail order. The cScrollingMenu:: names are from LR2.MAP, the file-local ones [inferred].
static const float IconObjectScreenScale = 13.5f;   // 0x00532698
static const float EnlargedIconObjectScale = 1.5f;   // 0x0053269c
static const float IconObjectCamFov = 80.0f;   // 0x005326a0
static const float NormalIconSize = 0.08f;   // 0x005326a4
const float cScrollingMenu::ENLARGED_ICON_SIZE = 0.115f;   // 0x005326a8
static const float IconEnlargeRange = 0.03f;   // 0x005326ac
static const float IconGap = 0.07f;   // 0x005326b0
static const float VerticalIconGap = 0.025f;   // 0x005326b4
const float cScrollingMenu::ASPECT_RATIO = 4.0f / 3.0f;   // 0x005326b8
const float cScrollingMenu::ICON_Y_POSITION = 0.19f;   // 0x005326bc
const float cScrollingMenu::LEFT_RIGHT_TIME = 0.3f;   // 0x005326c0
const float cScrollingMenu::UP_DOWN_TIME = 0.4f;   // 0x005326c4
const float cScrollingMenu::FADE_TEXT_TIME = 0.2f;   // 0x005326c8
const float cScrollingMenu::TEXT_Y_POSITION = 0.252f;   // 0x005326cc
const float cScrollingMenu::TEXT_SCALE = 0.4f;   // 0x005326d0
static const float TextScrollSpeed = -0.125f;   // 0x005326d4
const char *cScrollingMenu::DISABLED_ICON_NAME = "Game Data\\Frontend\\Ch Builder Bits\\cross2.tga";   // 0x00543e48
const char *cScrollingMenu::ARROW_INACTIVE_NAME = "Game Data\\Frontend\\Ch Builder Bits\\Arrows Inactive.tga";   // 0x00543e4c
const char *cScrollingMenu::ARROW_ACTIVE_NAME = "Game Data\\Frontend\\Ch Builder Bits\\Arrows Active.tga";   // 0x00543e50

// Where the menus' icon object sits and how its camera looks at it.
static const Vector IconObjectCentrePos(100.0f, -100.0f, 0.0f);       // 0x00570cc8
static const Vector IconObjectCamOffset(-6.25f, 5.0f, 0.0f);          // 0x00570cd8
static const Vector IconObjectCamTargetOffset(0.0f, 0.0f, 0.0f);      // 0x00570c98
static const Vector IconObjectCamUpDir(0.0f, 1.0f, 0.0f);             // 0x00570c70
static const sPoint IconObjectCamViewPortPos(0.0f, 0.13f);            // 0x00570c88
static const sPoint IconObjectCamViewPortSize(1.0f, 0.12f);           // 0x00570c58

// ---- cStaticOverlayManager (a fixed 128-slot bank of static cOverlay sprites) ----

// cStaticOverlayManager::cStaticOverlayManager()  (OG 0x00460680, 0x2 bytes) — empty; slots/count are
// (re)initialised by Build. Returns this (mov eax,ecx / ret). Not declared inline, so cScrollingMenu's ctor
// (which embeds one @+0x1ef8) emits a real CALL here instead of inlining this empty body away.
cStaticOverlayManager::cStaticOverlayManager() {}

// cScrollingMenu::Show(int page, int flags)  (OG 0x00460e20, 0xea bytes; PS2 0x2735B0-adjacent) — bring the menu
// on screen: point the "icon_background" overlay at texture `page`, show the static-overlay bank, and (unless
// flags != 0) reveal both captions + the 2 arrow icons, reset the selection to tier 0's current item, seed the
// caption text (item id @+0x38, or the fallback @+0x6c when -1), clear the fade state (rate @+0x1ee0 = 1.0f), and
// set up the 3D camera. m_iconsHidden @+0x2308 is set 1 then cleared to 0 in the flags==0 path.
// REIMPLEMENTED — 90.8% skeleton, control-flow 92.3%, 65/65 insns, behaviorally exact. The receiver-first temp
// (bg) and the two-call SetText (tail-merged to push the textId in-branches like the OG) fixed the bulk; the
// residual is pure instruction scheduling: the OG interleaves the SetText constant-arg pushes (`push ebp` for the
// 0/0.0f args) into the item-read/m_currentItem-store gaps, whereas VC6 emits them adjacent to the call. Not
// source-steerable (5 source forms tried).
void cScrollingMenu::Show(int page, int flags)
{
    cOverlay* bg = m_bank.FindOverlayByName("icon_background");
    bg->SetTexturePage(page);
    m_bank.Show();
    m_iconsHidden = 1;
    if (flags == 0) {
        m_text[0]->m_textString->SetVisibility(1);
        m_text[1]->m_textString->SetVisibility(1);
        cOverlay** ic = m_arrows;
        int n = 2;
        do { (*ic)->SetVisibility(1); ic++; n--; } while (n != 0);
        m_iconsHidden = 0;
        m_curTier = 0;
        m_f1ee8 = -1;
        // Indexed by the current tier (m_curTier, just reset to 0). Evidence is the OG schedule only:
        // with a literal [0] VC6 hoists the item load above the three stores; the OG loads after them.
        sMenuItemInternal* item = m_tiers[m_curTier].curItem[m_tiers[m_curTier].curCol];
        m_curItem = item;
        int id = item->textId;
        if (id != -1)
            m_text[0]->SetText(id, 0, 0.0f);
        else
            m_text[0]->SetText(m_tiers[m_curTier].textId, 0, 0.0f);
        m_curText = 0;
        m_moveTime = 0.0f;
        m_moveSpeed = 1.0f;
        m_activeMove = 0;
        m_pendingMove = 0;
        SetUpCamera();
    }
}

// Empty (LR2.MAP); the linker folded it into 0x00479030.
cStaticOverlayManager::~cStaticOverlayManager()
{
}

// cScrollingMenu::Hide()  (OG 0x00460f10, 0xbe bytes; PS2 0x2735B0) — hide the whole scrolling menu: hide the
// static-overlay bank, both caption text-strings, the 0x20 tier-icon overlays (@+0x1d0c), mark every live item in
// m_poolA (@+0x1d90) hidden (flag bit 3 @item+8), destroy the 8 icon car-displays (@m_poolB +0x1e60), hide the 2
// arrow icons (@+0x1eac), and return the borrowed 3D camera. Each array is a walking-ptr down-count loop.
void cScrollingMenu::Hide()
{
    m_bank.Hide();
    m_text[0]->m_textString->SetVisibility(0);
    m_text[1]->m_textString->SetVisibility(0);

    cOverlay** ov = m_tierIcons;
    int n = 0x20;
    do { (*ov)->SetVisibility(0); ov++; n--; } while (n != 0);

    for (n = 0; n < 0x32; n++)
        if (m_poolA[n] != 0)
            m_poolA[n]->m_State.SetSleepingRender(1);

    for (n = 0; n < 8; n++)
        if (m_poolB[n] != 0)
            m_poolB[n]->DestroyCar();

    cOverlay** ic = m_arrows;
    n = 2;
    do { (*ic)->SetVisibility(0); ic++; n--; } while (n != 0);

    ReturnCamera();
}

// cScrollingMenu::AddItem(sInitScrollingMenuItem& init, int col)  (OG 0x00460b60, 0x16c bytes; PS2 0x273030) —
// allocate a fresh menu item (GetNewItem), link it into the tier's column lists (NewLinkedListEntry), then populate
// it from the descriptor: load the item texture (@it+0x28, -1 if none) and model (@it+0x2c, 0 if none, running
// FindModelParams + a scale/offset seed when present), seed the icon-spin state when a spin model is given
// (@it+0x30..+0x5c), and copy the flat config fields (@it+0x34..+0x50) + the 5-entry per-column id table (@it+0x60).
// Scale reciprocals are `1.0f / init.scale` guarded against 0 / <=0.001. Byte-identical (07.12.2026) once the
// descriptor was typed (cScrollingMenu::sInitScrollingMenuItem), spinAngle became the Vector the OG builds as a
// stack temp, and each if puts its non-null / `> eps` arm first (the OG's fall-through; PS2 agrees on the eps test).
void cScrollingMenu::AddItem(sInitScrollingMenuItem& init, int col)
{
    int tier = init.tier;
    int f04 = init.f04;
    sMenuItemInternal* item = GetNewItem();
    NewLinkedListEntry(tier, item, col);

    if (init.texture != 0)
        item->texPage = gpRenderer->LoadTexture(init.texture, 0, -1, 1, 1);
    else
        item->texPage = -1;

    if (init.model != 0) {
        item->model = cModel::Read(init.model, 0, 0, 1);
        FindModelParams(item->model, item);
        float f = 1.0f;
        if (init.scale != 0.0f)
            f = 1.0f / init.scale;
        item->scale = item->scale * f;
        item->spinAngle.y = item->spinAngle.y + init.yOffset;
        m_f1e5c = 1;
    } else {
        item->model = 0;
    }

    if (init.car != 0) {
        item->car = init.car;
        if (init.scale > 0.001f)
            item->scale = 1.0f / init.scale;
        else
            item->scale = 1.0f;
        item->spinAngle = Vector(0.0f, init.yOffset, 0.0f);
        m_f1e84 = 1;
    } else {
        item->car = 0;
    }

    item->f48 = init.f20;
    item->f50 = init.f28;
    item->f34 = init.f18;
    item->textId = init.textId;
    item->id = init.id;
    item->f40 = f04;
    item->enableMask = (unsigned int)col;
    for (int i = 0; i < 5; i++)
        item->colIds[i] = init.colIds[i];
}

// cScrollingMenu::BeginBuild()  (OG 0x00460a60, 0xa8 bytes; PS2 0x272EA0) — start a menu (re)build: allocate the
// item pool (m_f1d08 records * 0x74 bytes) from the engine high heap, reset the pool cursor + two flags, create
// and Initialise the 2 caption text-strings (@+0x1eec), then reset every tier row's 5 current-selection fields
// (@row+4..+0x14, stride 0x74) to -1 for all 0x40 rows.
// Byte-identical (07.12.2026) written plainly on the members: two-pass new+Initialise loop and a nested
// tier x column loop -- VC6 itself produces the OG's flattened 5-store body. The earlier hand-flattened row-pointer
// form was the source of the old 'register permutation floor'.
void cScrollingMenu::BeginBuild()
{
    cMemorySystem* sys = cMemorySystem::GetMemorySys();
    m_itemPool = (sMenuItemInternal*)sys->GetMemoryHigh((size_t)m_param * sizeof(sMenuItemInternal), "Memory for cScrollingMenu");
    m_itemCursor = 0;
    m_f1e5c = 0;
    m_f1e84 = 0;
    for (int i = 0; i < 2; i++) {
        m_text[i] = new cScrollingTextString();
        m_text[i]->Initialise();
    }
    for (int t = 0; t < 0x40; t++)
        for (int c = 0; c < 5; c++)
            m_tiers[t].count[c] = -1;
}

// cScrollingMenu::AddTier(sInitScrollingMenuTier&)  (OG 0x00460b10, 0x4e bytes; PS2 0x272FC0) — initialise tier
// row `tier.idx` (stride 0x74): zero the 5 per-column list fields (@row+{4,0x18,0x30,0x44,0x58}+col*4) for all 5
// columns via a walking-pointer down-count loop, then clear the tier's current-count (@row+0x2c) and copy 3 config
// ints (@row+0, +0x6c, +0x70) from the descriptor. Down-count reproduces the OG's induction-variable form.
void cScrollingMenu::AddTier(sInitScrollingMenuTier& tier)
{
    sScrollingMenuTier* row = &m_tiers[tier.idx];
    int c = 0;
    do {
        row->head[c] = 0;
        row->tail[c] = 0;
        row->curItem[c] = 0;
        row->count[c] = 0;
        row->enabled[c] = 0;
        c++;
    } while (c < 5);
    row->curCol = 0;
    row->id = tier.id;
    row->textId = tier.textId;
    row->f70 = tier.f70;
}

// cScrollingMenu::cScrollingMenu(int)  (OG 0x004609e0, 0x6d bytes) — seed the menu's scalar state via
// member-init, construct the embedded 128-slot cStaticOverlayManager (m_bank @+0x1ef8, member ctor runs
// after the scalar inits), then zero the three item-record pools. Non-polymorphic (no vptr). PS2 0x272dc0.
cScrollingMenu::cScrollingMenu(int a)
    : m_param(a), m_f1e5c(0), m_f1e84(0), m_f1ebc(0), m_camera(0), m_f1ec4(-1), m_curItem(0), m_curTier(0), m_activeMove(0), m_pendingMove(0), m_moveTime(0.0f), m_moveRate(0.0f),
      m_moveSpeed(1.0f), m_f1ee4(0), m_f1ee8(-1), m_curText(0), m_iconsHidden(1)
{
    // The original left the last ones as the memory was. The car builder shows the menu first without the camera for its bricks, and a waiting move that never was then used that camera.
    cObject** pa = m_poolA; int na = 0x32; do { *pa++ = 0; } while (--na);
    cCarDisplay** pb = m_poolB; int nb = 8;    do { *pb++ = 0; } while (--nb);
    cTextString** pc = m_poolC; int nc = 8;    do { *pc++ = 0; } while (--nc);
}

// cScrollingMenu::~cScrollingMenu()  (OG 0x00460a50, 0xb bytes; PS2 `~cScrollingMenu` 0x272e50, 68B) --
// tear the menu down by shutting down the embedded overlay bank. The whole body is ONE call, and VC6
// TAIL-CALLS it: `add ecx,0x1ef8` (this -> &m_bank) then `jmp 0x00479030`, with no prologue and no `ret`.
//
// ANCHOR: PS2 Builder Common.cpp runs cScrollingMenu(int) 0x272dc0 -> **~cScrollingMenu 0x272e50** ->
// BeginBuild 0x272ea0, and the PC runs 0x004609e0 -> THIS -> 0x00460a60. Containment holds and no existing
// row claims the name. The +0x1ef8 target is m_bank, ALREADY a declared member of this struct, and the
// ctor above already documents it.
//
// **0x00479030 IS AN ICF-FOLDED EMPTY STUB (one `c3`) SHARED WITH cMenuItem::ShutDown.** That is why tick
// 40c saw the same address reached from cCharacterBuilderManager's dtor on a DIFFERENT class's instance.
// Two classes, one folded no-op -- not a mis-attribution.
//
// EXTENT: 3 bytes of 0x90 leading filler (the ctor ends 0x00460a4d); the body is 11 bytes and there is NO
// terminator byte of its own -- it ends on the `e9` tail jump.
cScrollingMenu::~cScrollingMenu()
{
    // m_bank is destroyed implicitly: ~cStaticOverlayManager (0x00479030) is the tail call.
}

// cScrollingMenu::InitIconOverlays()  (OG 0x00462350, 0x16e bytes; PS2 0x2755f0) -- create the 32 tier-icon
// overlays: one icon-sized white sprite each, layer 2, hidden, no texture page yet.
void cScrollingMenu::InitIconOverlays()
{
    sOverlayProps props;
    props.clip[0] = sPoint(0.0f, 0.0f);
    props.clip[1] = sPoint(1.0f, 1.0f);
    props.corner[0] = sPoint(0.0f, 0.0f);
    props.corner[1] = sPoint(NormalIconSize, NormalIconSize * ASPECT_RATIO);
    props.colour = cBGRA(0xff, 0xff, 0xff, 0xff);
    props.flags = 1;
    props.texture.m_handle = -1;
    props.texture.m_uv[0] = cTextureUV(0.0f, 1.0f);
    props.texture.m_uv[1] = cTextureUV(1.0f, 0.0f);
    props.i44 = 7;

    for (int i = 0; i < 0x20; i++) {
        cOverlay *ov = gOverlayManager.GetOverlay(props);
        ov->SetLayer(2);
        ov->SetVisibility(0);
        ov->SetTexturePage(-1);
        m_tierIcons[i] = ov;
    }
}

#include "InitGeneralStatic.h"
#include "LegoBricks.h"   // cGeneralStatic

// cScrollingMenu::InitIconObjects()  (OG 0x004624c0, 0x1ba bytes; PS2 0x00275430) -- when enabled, make the 50
// icon objects (plain 1x1 bricks, hidden) and remember the brick model they start with.
void cScrollingMenu::InitIconObjects()
{
    if (m_f1e5c != 0) {
        sInitGeneralStatic init(sInitCObject(0xe),
                                sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
                                                 0.0f, 0.0f, 0),
                                sFileName("Game Data\\Objects\\bricks\\square\\1X1 red.MD2"));
        for (int i = 0; i < 0x32; i++) {
            m_poolA[i] = new cGeneralStatic(9, &init);
            m_poolA[i]->InitialiseObject();
            m_poolA[i]->m_State.SetFlag22(1);
        }
        m_f1ebc = m_poolA[0]->m_renderObject->m_model;
    }
}

// cScrollingMenu::InitIconCarDisplays()  (OG 0x00462680, 0x54 bytes; PS2 0x275780) — when enabled
// (m_f1e84 != 0), allocate 8 cCarDisplay objects (0xa0 each) into m_poolB, seed each (+4 from the menu-mgr
// singleton @0x554470 +0x74, +8/+0xc = 0), and Initialise it. Body-confirmed = PS2 InitIconCarDisplays.
void cScrollingMenu::InitIconCarDisplays()
{
    if (m_f1e84 != 0) {
        for (int i = 0; i < 8; i++) {
            m_poolB[i] = new cCarDisplay(gTheGameManager.m_secondaryMgr->m_uniqueBlocks);
            m_poolB[i]->Initialise();
        }
    }
}

// cStaticOverlayManager::Show()  (OG 0x004608a0, 0x2e bytes) — make every built overlay visible.
// Walking pointer over m_overlays + index vs m_count (re-read each iter; the vcall may alias it).
void cStaticOverlayManager::Show()
{
    for (int i = 0; i < m_count; i++)
        m_overlays[i]->SetVisibility(1);
}

// cStaticOverlayManager::Hide()  (OG 0x004608d0, 0x2e bytes) — hide every built overlay.
void cStaticOverlayManager::Hide()
{
    for (int i = 0; i < m_count; i++)
        m_overlays[i]->SetVisibility(0);
}

// cStaticOverlayManager::Destroy()  (OG 0x00460900, 0x63 bytes) — tear the bank down: clear each id,
// hide + unload its texture + free the overlay, null the slot, then reset the count.
void cStaticOverlayManager::Destroy()
{
    for (int i = 0; i < m_count; i++) {
        m_names[i] = 0;
        m_overlays[i]->SetVisibility(0);
        gpRenderer->UnloadTexture(m_overlays[i]->props.texture.m_handle, 1);
        m_overlays[i]->Free();
        m_overlays[i] = 0;
    }
    m_count = 0;
}

// cStaticOverlayManager::FindOverlayByName(char*)  (OG 0x00460970, 0x6f bytes) — return the built overlay whose
// name (m_names[i] @+0x200) matches `name`, or 0. PC-outlined helper (no PS2 twin: PS2 inlined this
// search into Show/EndBuild). `this` is spilled to the stack across the strcmp (which clobbers ecx) and reloaded
// to index m_overlays on the hit; m_count is hoisted (loop-invariant); strcmp inlines to the 2-byte compare.
cOverlay* cStaticOverlayManager::FindOverlayByName(const char *name)
{
    for (int i = 0; i < m_count; i++) {
        if (strcmp(name, m_names[i]) == 0)
            return m_overlays[i];
    }
    return 0;
}

// ---- cScrollingMenu (small accessors) ----

// cScrollingMenu::ShowText()  (OG 0x00461150, 0x68 bytes; PS2 0x273A20) — start the caption fade-in: unless a
// fade is already running (m_fadeTimer @+0x1ed0 != 0), flip the shown flag (@+0x1ef4), arm the 5-step timer,
// seed the per-step time (@+0x1ed8 = FADE_TEXT_TIME) and rate (@+0x1edc = 1/FADE_TEXT_TIME), and make both
// caption text-strings (@+0x1eec/+0x1ef0, each a cScrollingTextString wrapping a cTextString) visible.
// The +0x1ed8 float is copied by an int MOV (plain assignment); +0x1edc is FLD 1.0 / FDIV FADE_TEXT_TIME / FSTP.
void cScrollingMenu::ShowText()
{
    if (m_activeMove == 0) {
        m_curText = (m_curText == 0);
        m_activeMove = 5;
        cScrollingTextString* t0 = m_text[0];
        m_moveTime = FADE_TEXT_TIME;
        m_moveRate = 1.0f / FADE_TEXT_TIME;
        t0->m_textString->SetVisibility(1);
        m_text[1]->m_textString->SetVisibility(1);
    }
}

// cScrollingMenu::HideText()  (OG 0x004611c0, 0x68 bytes; PS2 0x273AB0) — start the caption fade-out: flip the
// shown flag (@+0x1ef4), then on the now-selected caption clear its text (SetText(-1,0,0)) and (re-reading the
// flag, since the SetText call clobbers the index) make its cTextString visible, and arm the same 5-step /
// FADE_TEXT_TIME fade as ShowText. The +0x1edc rate FLD is hoisted above the +0x1ed0/+0x1ed8 int stores by MSVC.
void cScrollingMenu::HideText()
{
    int flag = (m_curText == 0);
    m_curText = flag;
    m_text[flag]->SetText(-1, 0, 0.0f);
    m_text[m_curText]->m_textString->SetVisibility(1);
    m_activeMove = 5;
    m_moveTime = FADE_TEXT_TIME;
    m_moveRate = 1.0f / FADE_TEXT_TIME;
}

// cScrollingMenu::SetFont(cFont*)  (OG 0x00461260, 0x30 bytes) — push the font + the fixed TEXT_SCALE into
// both caption text-strings (@+0x1eec / +0x1ef0).
void cScrollingMenu::SetFont(cFont* font)
{
    cScrollingTextString** text = m_text;
    text[0]->SetFontAndSize(font, TEXT_SCALE);
    text[1]->SetFontAndSize(font, TEXT_SCALE);
}

// cScrollingMenu::DoMoveLeft()  (OG 0x00463060, 0x56 bytes; PS2 0x2764C0) — step the icon carousel one notch left:
// slide the current tier's icons by a negative x-offset and advance the caption cross-fade. offset =
// -((0.07+0.08) * m_f1ee0 * (m_f1edc*m_f1ed8)); the product m_f1edc*m_f1ed8 is computed once, spilled, and reused
// as the DoTextCrossFade argument. SetTierIconPositions(tier@+0x1ecc, item@+0x1ec8, offset, 0).
void cScrollingMenu::DoMoveLeft()
{
    float fVar1 = m_moveRate * m_moveTime;
    SetTierIconPositions(m_curTier,
                         m_curItem,
                         -((NormalIconSize + IconGap) * m_moveSpeed * fVar1),
                         0.0f);
    DoTextCrossFade(fVar1);
}

// cScrollingMenu::DoMoveRight()  (OG 0x004630c0, 0x54 bytes; PS2 0x276530) — mirror of DoMoveLeft with a positive
// x-offset (no FCHS).
void cScrollingMenu::DoMoveRight()
{
    float fVar1 = m_moveRate * m_moveTime;
    SetTierIconPositions(m_curTier,
                         m_curItem,
                         (NormalIconSize + IconGap) * m_moveSpeed * fVar1,
                         0.0f);
    DoTextCrossFade(fVar1);
}

// cScrollingMenu::ReturnCamera()  (OG 0x00461110, 0x35 bytes; PS2 0x2739D0) — if a 3D camera is checked out
// (m_cameraSlot @+0x1ec4 != -1), return it to the secondary manager (singleton @0x554470) and clear the slot.
// The slot value read by the guard is reused as the ReturnCamera3D arg (no re-read).
void cScrollingMenu::ReturnCamera()
{
    if (m_f1ec4 != -1) {
        gTheGameManager.m_secondaryMgr->ReturnCamera3D(m_camera, m_f1ec4);
        m_camera = 0;
        m_f1ec4 = -1;
    }
}

// cScrollingMenu::HideIcons()  (OG 0x00461230, 0x2d bytes; PS2 0x273B50) — hide the 2 menu icon overlays (@+0x1eac)
// and set the icons-hidden flag (@+0x2308). Walking pointer + down-count do-while reproduces the OG's ESI-walk /
// EDI-- loop calling cOverlay::SetVisibility(0) on each.
void cScrollingMenu::HideIcons()
{
    for (int i = 0; i < 2; i++)
        m_arrows[i]->SetVisibility(0);
    m_iconsHidden = 1;
}

// cScrollingMenu::DoFadeText()  (OG 0x004632f0, 0x16 bytes; PS2 0x276800) — drive the caption cross-fade by the
// current fade progress: DoTextCrossFade(m_fadeTime@+0x1ed8 * m_fadeRate@+0x1edc). The float product is built by
// FLD/FMUL and passed on the stack via the push/fstp idiom; `this` stays in ECX for the thiscall.
void cScrollingMenu::DoFadeText()
{
    DoTextCrossFade(m_moveRate * m_moveTime);
}

// cScrollingMenu::DoTextCrossFade(float)  (OG 0x00463310, 0x7c bytes) — cross-fade the two caption
// strings: the OUTGOING one gets alpha, the INCOMING one gets 255-alpha, both at full white.
//
// The two slots are selected by OPPOSITE expressions off the same field: the first uses
// `(m_cur == 0)` (the `xor eax,eax / test ecx,ecx / setz al` idiom) and the second uses `m_cur`
// itself, so whichever is current gets the complement. Reading m_cur twice is what the OG does --
// it reloads +0x1ef4 before the second index.
//
// Guard: bit 1 of the cTextString flag byte at +0x204. Both SetColour calls go through
// cTextString (m_textString is at offset 0 of cScrollingTextString, hence the OG's `mov ecx,[edi]`).
void cScrollingMenu::DoTextCrossFade(float alpha)
{
    if ((m_text[m_curText == 0]->m_textString->stateFlags & 2) != 0) {
        cBGRA c;
        c.b = 0xff;
        c.g = 0xff;
        c.r = 0xff;
        c.a = (unsigned char)(alpha * 255.0f);
        m_text[m_curText == 0]->m_textString->SetColour(c);
        c.a = (unsigned char)(0xff - c.a);
        m_text[m_curText]->m_textString->SetColour(c);
    }
}

// cScrollingMenu::MakeSureCurrentItemIsEnabled()  (OG 0x00461aa0, 0x6b bytes; PS2 0x2747A0) — if the current
// item (@+0x1ec8) is disabled, retarget it to the nearest enabled+active item along the current column's list.
// col = the current tier's column (@[this + tier*0x74 + 0x2c]); an item is a candidate when its flag bit
// (1<<col in +0x44) is set AND its per-col value (@+0x60+col*4) is negative. Loop 1 scans forward (next @
// +0x14+col*4) from the current item; if that runs off the end, loop 2 scans backward (prev @ +0x00+col*4).
// `col` is kept in one reg (ECX) and scaled in the address (col*4), so index the item fields inline by col*4.
// The mask is written as `1 << col` in both tests (VC6 hoists it); a cached `mask` local swapped the registers.
void cScrollingMenu::MakeSureCurrentItemIsEnabled()
{
    int col = m_tiers[m_curTier].curCol;
    sMenuItemInternal *start = m_curItem;
    sMenuItemInternal *item = start;
    do {
        if ((item->enableMask & (1 << col)) != 0 && item->colIds[col] < 0)
            break;
        item = item->next[col];
    } while (item != 0);
    if (item == 0) {
        item = start;
        do {
            if ((item->enableMask & (1 << col)) != 0 && item->colIds[col] < 0)
                break;
            item = item->prev[col];
        } while (item != 0);
    }
    if (item != 0)
        m_curItem = item;
}

// cScrollingMenu::GetCurrentSelection(sScrollingMenuItem&)  (OG 0x00461b10, 0x63 bytes) — copy the current
// item's fields into the caller's record; return 0 if there's no current item. The item ptr @+0x1ec8 is
// re-read from memory for each field (writing through `out` may alias it); the first field reuses the
// null-check load. Field/store order is the OG's: out[2],out[1],out[0],out[3],out[4],out[5],out[6].
int cScrollingMenu::GetCurrentSelection(sScrollingMenuItem& out)
{
    if (m_curItem == 0)
        return 0;
    out.value = m_curItem->id;
    out.f04 = m_curItem->f40;
    out.type = m_curTier;
    out.texPage = m_curItem->texPage;
    out.model = m_curItem->model;
    out.car = m_curItem->car;
    out.scale = m_curItem->scale;
    return 1;
}

// cScrollingMenu::SetCurrList(int list, int col)  (OG 0x00461be0, 0x36 bytes) — if the item at tier[list]
// column[col] exists (per-tier row stride 0x1d ints), record col as the current column of that tier (@+0x2c).
void cScrollingMenu::SetCurrList(int list, int col)
{
    if (m_tiers[list].count[col] != 0)
        m_tiers[list].curCol = col;
}

// cScrollingMenu::NewLinkedListEntry(int tier, sMenuItemInternal* item, int colMask)  (OG 0x004621e0, 0x129 bytes;
// PS2 0x275110) — append `item` to the tail of each column-list named in colMask (5 columns) for tier row `tier`
// (stride 0x74): per column, if the list is empty set head/tail (@row+0x44 / +0x58) to item and seed its self
// links; otherwise link the old tail's next (@tail+0x14+col*4) to item, item's prev (@item+col*4) to the tail,
// and (when the row is circular, @row+0x70 != 0) close the ring through the head; then bump count (@row+4) and
// enabled-count (@row+0x18). item's per-column prev @item+0+col*4, next @item+0x14+col*4.
// Byte-identical (07.12.2026): written on the members with m_tiers[tier] re-indexed at every access (that is the
// OG's per-access LEA of tier*0x1d+col, not a spill artefact), each f70 test with its non-zero (circular) arm
// first, and head read before tail.
void cScrollingMenu::NewLinkedListEntry(int tier, sMenuItemInternal* item, int colMask)
{
    for (int col = 0; col < 5; col++) {
        if ((colMask & (1 << col)) != 0) {
            if (m_tiers[tier].count[col] == 0) {
                m_tiers[tier].head[col] = item;
                m_tiers[tier].tail[col] = item;
                if (m_tiers[tier].f70 != 0) {
                    item->next[col] = item;
                    item->prev[col] = item;
                } else {
                    item->next[col] = 0;
                    item->prev[col] = 0;
                }
            } else {
                sMenuItemInternal *head = m_tiers[tier].head[col];
                sMenuItemInternal *tail = m_tiers[tier].tail[col];
                tail->next[col] = item;
                item->prev[col] = tail;
                if (m_tiers[tier].f70 != 0) {
                    head->prev[col] = item;
                    item->next[col] = head;
                } else {
                    item->next[col] = 0;
                }
                m_tiers[tier].tail[col] = item;
            }
            m_tiers[tier].count[col]++;
            m_tiers[tier].enabled[col]++;
        }
    }
}

// cScrollingMenu::SetItemEnabled(int tier, int id, int enable, int col)  (OG 0x00461c20, 0x98 bytes; PS2 0x2749f0)
// Walk the list of column `col` in the tier; the item with this id gets its enable bit set or cleared, and the tier's count of
// enabled items in that column moves by one when the state really changes. As in SetTierIconPositions, the PS2 makes the item's
// 0/1 answer first and compares it afterwards: IsEnabled.
void cScrollingMenu::SetItemEnabled(int tier, int id, int enable, int col)
{
    sMenuItemInternal *item = m_tiers[tier].head[col];
    int delta = enable ? 1 : -1;
    for (int i = 0; i < m_tiers[tier].count[col]; i++) {
        if (item->id == id) {
            if (enable != item->IsEnabled(col))
                m_tiers[tier].enabled[col] += delta;
            if (enable)
                item->enableMask |= 1 << col;
            else
                item->enableMask &= ~(1u << col);
        }
        item = item->next[col];
    }
}

// cScrollingMenu::GetNewItem()  (OG 0x004621b0, 0x25 bytes) — bump-allocate the next item from the pool:
// index @+0x1d04, base @+0x1d00, stride 0x74 (idx*0x74 strength-reduces to an LEA chain).
// The old "register-allocation floor" (20%) was the raw `int idx` / store / add form: the natural
// `&m_itemPool[m_itemCursor++]` is byte-identical (2026-12-06).
sMenuItemInternal* cScrollingMenu::GetNewItem()
{
    return &m_itemPool[m_itemCursor++];
}

// cScrollingMenu::FindTierItemWithId(int tier, int id, int col)  (OG 0x00462310, 0x3f bytes; PS2 0x275200)
// Walk the (tier,col) row's item list (head @[this+0x44+idx*4], length @[this+4+idx*4], next @[item+0x14+col*4]),
// returning the first item whose id (@+0x3c) matches; 0 if none / empty. `col` lives in one reg (EDI) reused by
// the row-index calc and the next-pointer stride; the count-guarded do-while reproduces the OG's TEST/JLE + JL loop.
sMenuItemInternal* cScrollingMenu::FindTierItemWithId(int tier, int id, int col)
{
    sMenuItemInternal* item = m_tiers[tier].head[col];
    int count = m_tiers[tier].count[col];
    for (int i = 0; i < count; i++) {
        if (item->id == id)
            return item;
        item = item->next[col];
    }
    return 0;
}

// cScrollingMenu::SetDefaultSelection(int tier, int id, int col)  (OG 0x00461b80, 0x5b bytes; PS2 0x274900)
// If a menu item exists at (tier,col) (per-tier row stride 0x1d ints, guard @+4), resolve the item to make
// current: id==-1 picks the item recorded at [ [this+0x30+idx*4] + 0x14 + col*4 ], otherwise
// FindTierItemWithId searches the tier list; store it at [this+0x30+idx*4] and, if this tier is the current
// one (@+0x1ecc), also set the current-item ptr (@+0x1ec8). `idx` is a single local so MSVC keeps it in one
// reg (EBX) reused by the guard/load/store, matching the OG's [ESI+EBX*4+disp] addressing.
void cScrollingMenu::SetDefaultSelection(int tier, int id, int col)
{
    if (m_tiers[tier].count[col] != 0) {
        sMenuItemInternal* item;
        if (id == -1)
            item = m_tiers[tier].curItem[col]->next[col];
        else
            item = FindTierItemWithId(tier, id, col);
        m_tiers[tier].curItem[col] = item;
        if (m_curTier == tier)
            m_curItem = item;
    }
}

// cScrollingTextString::cScrollingTextString()  (OG 0x00463870, 0x10 bytes)
cScrollingTextString::cScrollingTextString()
{
    m_textString = 0;
    m_scale = 1.0f;
}

// Empty (LR2.MAP); the linker folded it into 0x00479030.
cScrollingTextString::~cScrollingTextString()
{
}

// cScrollingTextString::Initialise()  (OG 0x00463880, 0x7d bytes; bare `ret` at 0x004638fc, three `90`,
// next function 0x00463900) -- build this string's cTextString through the overlay manager.
//
// The props are the inline sTextStringProps defaults, unchanged.
void cScrollingTextString::Initialise()
{
    sTextStringProps props;
    m_textString = gOverlayManager.GetTextString(props, -1);
    m_width = 0.0f;
}

// cScrollingTextString::ShutDown()  (OG 0x00463900, 0x15 bytes)
void cScrollingTextString::ShutDown()
{
    if (m_textString != 0) {
        m_textString->Free();
        m_textString = 0;
    }
}

// cScrollingTextString::SetFontAndSize(cFont*, float)  (OG 0x004639a0, 0x25 bytes)
void cScrollingTextString::SetFontAndSize(cFont* font, float size)
{
    m_textString->SetFont(*font);
    m_textString->SetScale(size);
    m_scale = size;
}

// cScrollingTextString::ScrollBy(float*)  (OG 0x00463920, 0x73 bytes) — Update's outlined scroll-step:
// advance the text position by `delta`, clamp x against +/- m_width, push to cTextString.
void cScrollingTextString::ScrollBy(float* delta)
{
    sPoint p = m_textString->props.position;
    p.x += delta[0];
    p.y += delta[1];
    if (-m_width >= p.x)
        p.x = 0.0f;
    if (p.x >= m_width)
        p.x = 0.0f;
    m_textString->SetPosition(p, -1);
}

// cScrollingTextString::Update(float)  (OG 0x00463af0, 0x28 bytes)
void cScrollingTextString::Update(float dt)
{
    float delta[2];
    delta[0] = TextScrollSpeed * dt;
    delta[1] = 0.0f;
    ScrollBy(delta);
}

// cScrollingTextString::RepeatString(unsigned short*, int, float)  (OG 0x00463a60, 0x82 bytes)
// Set the string, then append it enough times to fill the scroll width.
// PS2 0x277240: a counted loop, and the three constants are literals; with named externs the store of m_width
// is scheduled before the compare. The conversion is the FloatToInt header inline.
void cScrollingTextString::RepeatString(unsigned short* str, int arg, float f)
{
    m_textString->SetText(str, arg, f);
    m_textString->SetScale(m_scale);
    int count = 0;
    m_width = m_textString->cachedWidth;
    if (m_width > 0.0001f)
        count = FloatToInt(1.0f / m_width + 0.49999f);
    for (int i = 0; i < count; i++) {
        m_textString->CatText(str, 0);
        m_textString->SetScale(m_scale);
    }
}

// cScrollingTextString::SetText(int, int, float)  (OG 0x004639d0, 0x83 bytes)
// -1 clears; otherwise look the id up in the string table and repeat it. Then home x to 0.
// The GetString out-pointer is a real local (PS2 0x277180's uStack_4); VC6 parks it in the dead textId slot,
// as the OG does. The string manager is read into a named local first (the OG loads it before forming &str) --
// the same habit as cTextString::CatText(int,int) 0x4b3cc0 (Overlay.cpp); journal overlay-loc-local-lever.
void cScrollingTextString::SetText(int textId, int arg, float f)
{
    if (textId == -1) {
        m_textString->SetText(textId, 0, 0);
    } else {
        unsigned short *str;
        cLocalisationStringsManager *loc = gOverlayManager.locMgr;
        if (loc->GetString(textId, str) == 0)
            return;
        RepeatString(str, arg, f);
    }
    sPoint p = m_textString->props.position;
    p.x = 0.0f;
    m_textString->SetPosition(p, -1);
    m_textString->SetScale(m_scale);
}

// cScrollingMenu::EndBuild()  (OG 0x00460cd0, 0x144 bytes; PS2 EndBuild__14cScrollingMenuFv 0x00273220)
// -- finish building the scrolling icon menu. First COMPACT the 64 item rows: each row (stride 0x74) has
// its 5-dword header at +0x30 overwritten from +0x44, i.e. the rows shift up by one 5-dword slot. Then
// load the icon sheet, run the four icon/arrow builders in the twin's order, build the static overlay
// bank from the props table, cache the "icon_background" overlay's texture page, and finally reset both
// caption strings (white, the standard position, layer 6, hidden).
// Body-confirmed 1:1 vs PS2 0x273220 -- that twin NAMES all six callees. NOTE the twin INLINES the
// strcmp search for "icon_background" that the PC build outlines into cStaticOverlayManager::
// FindOverlayByName (0x00460970); the PC therefore contains no scan loop of its own.
void cScrollingMenu::EndBuild()
{
    for (int t = 0; t < 0x40; t++)
        for (int c = 0; c < 5; c++)
            m_tiers[t].curItem[c] = m_tiers[t].head[c];

    m_iconTex = gpRenderer->LoadTexture(DISABLED_ICON_NAME, 0, -1, 1, 1);

    InitIconOverlays();
    InitIconObjects();
    InitIconCarDisplays();
    InitArrows();

    m_bank.Build(ScrollingMenuProps, NumScrollingMenuProps);
    cOverlay *bg = m_bank.FindOverlayByName("icon_background");
    m_iconBgPage = bg->props.texture.m_handle;

    cBGRA white(0xff, 0xff, 0xff, 0xff);
    sPoint pos(0.0f, TEXT_Y_POSITION);

    m_text[0]->m_textString->SetColour(white);
    m_text[1]->m_textString->SetColour(white);
    m_text[0]->m_textString->SetPosition(pos, -1);
    m_text[1]->m_textString->SetPosition(pos, -1);
    m_text[0]->m_textString->SetLayer(6);
    m_text[1]->m_textString->SetLayer(6);
    m_text[0]->m_textString->SetVisibility(0);
    m_text[1]->m_textString->SetVisibility(0);
}

// cScrollingMenu::CalculateRotationQuat(Quaternion&, int)  (OG 0x004637f0, 0x74 bytes; PS2 0x276f20
// CalculateRotationQuat__14cScrollingMenuFR10Quaternioni) -- build the quaternion for a rotation of `deg`
// degrees about the Y axis. DEAD-THIS on PC: the OG takes (out, deg) with no `this` in ecx, so it is
// modelled as a free function here (the cLegoUniqueBlocks::FindStringInString precedent).
// BODY-CONFIRMED vs the PS2 twin, which is what revealed the SOURCE SHAPE: this is the generic axis-angle
// construction with the axis hardcoded to (0,1,0) -- the twin still shows `0.0f * s`, `1.0f * s` and
// `s * 0.0f` as real multiplies, and MSVC folds them on PC into "store 0, store s, store the same 0".
// Constants read out of the exe: 0x00532688 = PI (a second instance alongside Maths.h's extern @0x0053708c;
// reloc operands are masked, so referencing either matches), 0x005326f4 = 1/360, 0x0052f408 = 0.5f.
// PI is an EXTERN CONST, which is exactly why the OG computes 2*PI as a RUNTIME `PI + PI` instead of
// folding it -- the same reason Maths.h records for scPartitioner.cpp's `gTwoPi = PI + PI`.
#include <math.h>

void cScrollingMenu::CalculateRotationQuat(Quaternion &out, int deg)
{
    // Axis-angle construction, as in cGoldenBrick::CalculateRotationQuat with the axis fixed to +Y.
    Vector v(0.0f, 1.0f, 0.0f);
    float angle = (float)(deg % 360) / 360.0f;
    angle = angle * (2.0f * PI) * 0.5f;
    float s = (float)Sin(angle);
    v.x *= s;
    v.y *= s;
    v.z *= s;
    out = Quaternion(v, (float)Cos(angle));
}

// cScrollingMenu::Update(float)  (OG 0x00461de0, 0x315; PS2 Update__14cScrollingMenuFf 0x274c40)
// -- body-confirmed. One frame of the scrolling-menu animation. Returns 0 while a move is still running,
// 1 on the frame it completes.
//
// Always ticks the two scrolling text strings (+0x1eec) and resets the four per-frame "high-water" cursors
// the draw pass fills in: overlays (+0x1d8c -> array +0x1d0c, 0x20 slots), icons (+0x1e58 -> +0x1d90, 0x32),
// car displays (+0x1e80 -> +0x1e60, 8) and text strings (+0x1ea8 -> +0x1e88, 8).
//
// While the timer at +0x1ed8 still has time left it runs the active move's per-frame animator (the code at
// +0x1ed0 picks one of five DoX) and then, UNLESS that move is the text cross-fade (5), releases everything
// the draw pass did not claim. When the timer expires it re-lays the tier icons, releases the unclaimed
// objects again, restores the text visibility and texture pages, clears the active move, and commits any
// pending move queued at +0x1ed4.
//
// THE FOUR RELEASE LOOPS ARE WRITTEN TWICE, once per branch -- the twin duplicates them identically, so this
// is the source's own shape rather than MSVC tail-duplication.
// Byte-identical 07.12.2026 on members: the icon release is the inlined cObjectControl::SetSleepingRender(1)
// idiom (the bit-25 re-test, as in Skeleton.cpp / Hud.cpp); m_poolC holds cTextString* (Free() on each).
int cScrollingMenu::Update(float dt)
{
    int i;
    for (i = 0; i < 2; i++)
        m_text[i]->Update(dt);

    m_numTierIcons = 0;
    m_numIcons = 0;
    m_numCarDisplays = 0;
    m_numTexts = 0;

    int n;
    // Timer on the LEFT: the OG emits fld [esi+7896] then fcomp against dt.
    if (m_moveTime > dt) {
        m_moveTime = m_moveTime - dt;
        switch (m_activeMove) {
        case 1: DoMoveLeft();  break;
        case 2: DoMoveRight(); break;
        case 3: DoMoveUp();    break;
        case 4: DoMoveDown();  break;
        case 5: DoFadeText();  break;
        }
        if (m_activeMove != 5) {
        for (n = m_numTierIcons; n < 0x20; n++)
            m_tierIcons[n]->SetVisibility(0);
        for (n = m_numIcons; n < 0x32; n++) {
            cObject *ic = m_poolA[n];
            if (ic != 0)
                ic->m_State.SetSleepingRender(1);
        }
        for (n = m_numCarDisplays; n < 8; n++)
            if (m_poolB[n] != 0)
                m_poolB[n]->DestroyCar();
        for (n = m_numTexts; n < 8; n++)
            if (m_poolC[n] != 0) {
                m_poolC[n]->Free();
                m_poolC[n] = 0;
            }
        }
        return 0;
    }

    if (m_iconsHidden == 0)
        SetTierIconPositions(m_curTier, m_curItem, 0.0f, 0.0f);

    for (n = m_numTierIcons; n < 0x20; n++)
        m_tierIcons[n]->SetVisibility(0);
    for (n = m_numIcons; n < 0x32; n++) {
        cObject *ic = m_poolA[n];
        if (ic != 0)
            ic->m_State.SetSleepingRender(1);
    }
    for (n = m_numCarDisplays; n < 8; n++)
        if (m_poolB[n] != 0)
            m_poolB[n]->DestroyCar();
    for (n = m_numTexts; n < 8; n++)
        if (m_poolC[n] != 0) {
            m_poolC[n]->Free();
            m_poolC[n] = 0;
        }

    m_text[m_curText == 0]->m_textString->SetVisibility(0);
    m_activeMove = 0;
    for (i = 0; i < 2; i++)
        m_arrows[i]->SetTexturePage(m_arrowPage[0]);

    switch (m_pendingMove) {
    case 1:
        MoveLeft();
        m_pendingMove = 0;
        return 1;
    case 2:
        MoveRight();
        m_pendingMove = 0;
        return 1;
    case 3:
        MoveUp();
        m_pendingMove = 0;
        return 1;
    case 4:
        MoveDown(-1);
    }
    m_pendingMove = 0;
    return 1;
}

// ---------------------------------------------------------------------------------------------
#include "Camera.h"   // cRect / cCamera / g_screenSize -- SetUpCamera's viewport + aim calls

// [inferred names] Named in the source: retail loads them from memory where a plain number is folded or stored directly.

// 0x005326a0 = 80.0f. It MUST be an extern float, not a literal: the OG copies it with
// `fld [0x5326a0]` + `fstp [ecx+0x1a4]`, and a literal compiles to `mov dword ptr [ecx+0x1a4],imm`
// instead (the 15g lever). The sibling at 0x00464c20 folds its FOV into a literal -- per-call-site
// choices do not transfer (Rule 6).

// cScrollingMenu::SetUpCamera()  (OG 0x00460fd0, 0x131; PS2 SetUpCamera__14cScrollingMenuFv @0x273740)
//
// Check out the 3D camera if we are not already holding one, size its viewport as fractions of the
// screen, set a 80-degree FOV, make it active, and aim it at the icon carousel.
//
// SIZE 0x131 CONFIRMED: bare `ret` at 0x00461100, FIFTEEN `90` bytes, next function at 0x00461110.
// **BARE `ret` = ZERO stack args**, `this` in ECX.
//
// *** THE ROW'S "TRIAGE FLOOR" VERDICT DID NOT SURVIVE READING THE BODY ON THE NARROW RULE. There is
// NO FXCH, NO FLD STn and NO argument reduction anywhere here -- every FP sequence holds exactly ONE
// live ST slot (`fld const / fmul mem / fstp temp`, then `fld temp / fistp int`). It was rejected for
// being "conversion-dense", which 14q retired and 15f settled with a byte match. ***
//
// *** ALSO CORRECTED: the row's notes claim the source rounds with
// `if (0.0f < v) v += 0.49999f; else v -= 0.49999f`. THE PC LISTING CONTAINS NO FCOM, NO BRANCH AND NO
// 0.49999f -- it is a plain truncating `fistp`. That is a PS2-twin detail; the PC listing drives
// (Rule 5). Following the note would have produced four bogus compare/branch pairs. ***
//
// Shape taken from the BYTE-MATCHED sibling cCharacterBuilderManager::SetUpCamera (0x00464c20): the same
// shared float temp stored and reloaded four times, the same `cRect(rx, ry, rw, rh)` temporary built
// straight into the outgoing argument area, and the same rh/rw/ry/rx computation order. The inline
// fld/fistp is the established 32-bit-fistp lever in this tree, not a shortcut.
//
// Unlike the sibling, this one GUARDS the checkout (`cmp [this+0x1ec4],-1`), takes its viewport
// fractions from globals rather than literals, and passes the up-vector as a GLOBAL by const-ref --
// which is why the OG pushes its address (`push 0x570c70`) instead of a local's.
void cScrollingMenu::SetUpCamera()
{
    // NOT cached in a local: the OG re-reads the camera pointer at ALL FOUR dispatches
    // (`mov ecx,[esi+0x1ec0]` four separate times) and computes its address INSIDE the guard. Caching
    // it hoists the `lea` out of the `if` and forces the handle through a register before the compare
    // (the OG compares memory directly). Rule 6 / the 14v lever.
    if (m_f1ec4 == -1)
        m_f1ec4 = gTheGameManager.m_secondaryMgr->GetCamera3D(m_camera);

    float fw = (float)g_screenSize->w;
    float fh = (float)g_screenSize->h;
    int rh = FloatToInt(IconObjectCamViewPortSize.y * fh);
    int rw = FloatToInt(IconObjectCamViewPortSize.x * fw);
    int ry = FloatToInt(IconObjectCamViewPortPos.y * fh);
    int rx = FloatToInt(IconObjectCamViewPortPos.x * fw);

    m_camera->SetDimensions(cRect(rx, ry, rw, rh));
    m_camera->SetFov(IconObjectCamFov);
    m_camera->SetCameraActive();

    Vector eye = IconObjectCentrePos;
    eye += IconObjectCamOffset;
    Vector at = IconObjectCentrePos;
    m_camera->PointAtThereFromHere(eye, at, IconObjectCamUpDir);
}

// ---------------------------------------------------------------------------------------------
// The sub-object at sOverlayProps+0x2c. The OG runs 0x0040b840 on it with `lea ecx,[props+0x2c]`
// before the loop. A real constructor cannot be bound to a fixed address, and the matcher masks call
// reloc operands, so it is modelled as a declared-only Init() -- that emits the same
// `lea ecx,<addr>; call <masked reloc>` shape the OG has.

// cStaticOverlayManager::Build(sInitOverlayProps*, int)  (0x00460690, PS2 0x2729e0) -- make one hidden overlay per
// descriptor.
void cStaticOverlayManager::Build(sInitOverlayProps *init, int count)
{
    m_count = 0;

    sOverlayProps props;
    for (int i = 0; i < count; i++, init++) {
        props.colour = cBGRA(init->b, init->g, init->r, init->a);
        props.texture.m_uv[0] = cTextureUV(init->u0, init->v0);
        props.texture.m_uv[1] = cTextureUV(init->u1, init->v1);
        props.texture.m_handle = gpRenderer->LoadTexture(init->texName, 0, -1, 1, 1);
        props.angle = init->angle;
        props.i44 = init->mode;
        props.corner[0] = sPoint(init->left, init->top);
        props.corner[1] = sPoint(init->right, init->bottom);
        props.tileSize = sPoint(init->tileX, init->tileY);
        props.flags = init->flags;

        m_overlays[m_count] = gOverlayManager.GetOverlay(props);
        m_overlays[m_count]->SetLayer(init->layer);
        m_names[m_count] = init->name;
        m_overlays[m_count]->SetVisibility(0);
        m_count++;
    }
}

// ---------------------------------------------------------------------------------------------
// Two file-scope reciprocals, each emitted as its OWN load-time initialiser. They run at load time
// for the same reason the 2*PI family does: every operand is an extern `float` OBJECT, not a
// literal, so the expression is not a constant-expression and VC6 cannot fold it into .data. Both
// destinations live in .bss (the PE has no raw bytes for them), which is consistent.
//
// ATTRIBUTION -- two independent signals, as the standing rule requires. The oracle-owner signal is
// NOT available here (these are anonymous file-scope floats; there is no class name to look up), so
// the second signal is the CONSUMER: both destinations are read by cScrollingMenu::SetTierIconPositions
// 0x00462890, a rowed function of THIS TU (0x00570cc0 at 0x00462978 and 0x00462f07, 0x00570c7c at
// 0x004627e5). Signal one is the sandwich: nearest rowed non-initialiser on both sides is this file.
//
// Names are ADDRESS-ANCHORED PLACEHOLDERS [INFERRED]. The OG objects are anonymous, and a role name
// taken from the single consumer would be a fiction -- the same reasoning already applied to
// g_half52f408 / g_one52f2d0 in PoolConstants.h.
//
// Declared TU-locally rather than in PoolConstants.h, following this file's own precedent for the
// 0x00570cxx block: "nothing else in the tree reads them yet". DEFERRED: promote if a second
// consumer appears.

// 0x00462130 (0x19): fld [5326a8]; fsub [5326a4]; fdivr [52f2d0]; fstp [570cc0]
// `fdivr m32` computes m32/st, so the dividend is the 1.0f and the divisor is the difference.
float gBuilderRecip_570cc0 = 1.0f / (cScrollingMenu::ENLARGED_ICON_SIZE - NormalIconSize);

// 0x00462160 (0x13): fld [52f2d0]; fdiv [5326ac]; fstp [570c7c]
float gBuilderRecip_570c7c = 1.0f / IconEnlargeRange;
// =============================================================================================
// cScrollingMenu -- the four navigation/initialisation bodies queued 2026-10-21 (row band
// 0x00461410..0x004635c0). Evidence packet:
// docs/evidence/buildercommon/evidence-00461410-004615a0-004618d0-004624c0-00463390-004635c0-scrollingmenu-2026-10-21-ev-readonly-46.md
//
// EVERY offset below is read out of the retail listing; the field NAMES are offset-honest because
// LR2.MAP attests no field names for cScrollingMenu (it attests the method names only). The style is
// the one this file already uses for this class -- raw byte-offset casts, sMenuItemInternal stays opaque.
//
// Pool scalars this band needs and the tree did not yet name. Value+address names only -- the MAP
// candidates: 0x005326c0 is now the confirmed sibling cScrollingMenu::LEFT_RIGHT_TIME; UP_DOWN_TIME stays TODO.
// The pool scalars are declared in PoolConstants.h.

const sPoint cScrollingMenu::ARROW_SIZE(0.0537f, 0.1224f);   // 0x00570c60

// cScrollingMenu::MoveLeft()  (OG 0x00461410, 0x187; PS2 0x00273e70) -- start a move to the next enabled item on the left, or queue it
// while another move is running. Items with a column of their own are stepped over, and the menu then moves at double
// speed. The caption that is not on screen takes the new item's text, or the tier's text when the item has none.
int cScrollingMenu::MoveLeft()
{
    if (m_activeMove != 0) {
        if (m_pendingMove == 0)
            m_pendingMove = 1;
        return 0;
    }

    sMenuItemInternal *from = m_curItem;
    int moved = 0;
    int col = m_tiers[m_curTier].curCol;
    sMenuItemInternal *item = from;
    int found = 0;
    do {
        item = item->prev[col];
        if (item == 0)
            break;
        int v = item->colIds[col];
        if (v >= 0)
            moved = 1;
        if ((item->enableMask & (1 << col)) && v < 0)
            found = 1;
    } while (!found);

    if (item != 0) {
        m_curItem = item;
        if (m_curItem->textId != -1) {
            m_curText = (m_curText == 0);
            m_text[m_curText]->SetText(m_curItem->textId, 0, 0.0f);
            m_text[m_curText]->m_textString->SetVisibility(1);
        } else if (from->textId != -1) {
            m_curText = (m_curText == 0);
            m_text[m_curText]->SetText(m_tiers[m_curTier].textId, 0, 0.0f);
            m_text[m_curText]->m_textString->SetVisibility(1);
        }
        m_arrows[0]->SetTexturePage(m_arrowPage[1]);
        m_activeMove = 1;
        m_moveTime = LEFT_RIGHT_TIME;
        m_moveRate = 1.0f / LEFT_RIGHT_TIME;
        if (moved)
            m_moveSpeed = 2.0f;
        else
            m_moveSpeed = 1.0f;
        return 1;
    }
    return 0;
}

// cScrollingMenu::MoveRight()  (OG 0x004615a0, 0x192; PS2 0x002740b0) -- start a move to the next enabled item on the right, or queue it
// while another move is running. Items with a column of their own are stepped over, and the menu then moves at double
// speed. The caption that is not on screen takes the new item's text, or the tier's text when the item has none.
int cScrollingMenu::MoveRight()
{
    if (m_activeMove != 0) {
        if (m_pendingMove == 0)
            m_pendingMove = 2;
        return 0;
    }

    sMenuItemInternal *from = m_curItem;
    int moved = 0;
    int col = m_tiers[m_curTier].curCol;
    sMenuItemInternal *item = from;
    int found = 0;
    do {
        item = item->next[col];
        if (item == 0)
            break;
        int v = item->colIds[col];
        if (v >= 0)
            moved = 1;
        if ((item->enableMask & (1 << col)) && v < 0)
            found = 1;
    } while (!found);

    if (item != 0) {
        m_curItem = item;
        if (m_curItem->textId != -1) {
            m_curText = (m_curText == 0);
            m_text[m_curText]->SetText(m_curItem->textId, 0, 0.0f);
            m_text[m_curText]->m_textString->SetVisibility(1);
        } else if (from->textId != -1) {
            m_curText = (m_curText == 0);
            m_text[m_curText]->SetText(m_tiers[m_curTier].textId, 0, 0.0f);
            m_text[m_curText]->m_textString->SetVisibility(1);
        }
        m_arrows[1]->SetTexturePage(m_arrowPage[1]);
        m_activeMove = 2;
        m_moveTime = LEFT_RIGHT_TIME;
        m_moveRate = 1.0f / LEFT_RIGHT_TIME;
        if (moved)
            m_moveSpeed = 2.0f;
        else
            m_moveSpeed = 1.0f;
        return 1;
    }
    return 0;
}

// cScrollingMenu::MoveDown(int)  (OG 0x004618d0, 0x1c5 bytes; PS2 MAP:6758 name AND address block 0x00274510
// size 0x00000290, Builder Common.cpp) -- step the selection DOWN one tier-row (or to the row the current
// item names, when step == -1).
//
// FRAME TRAP: there is NO `sub esp` -- the frame is exactly push ebp / push esi / push edi, so the caller's
// int sits at [esp+0x10] and is read EXACTLY ONCE into edi (0x004618fd); every later use is register-based.
// BOTH exits are `ret 4`, i.e. the arg is callee-cleaned: the signature must keep exactly one int arg.
//
// The guard has NO zeroing epilogue (unlike its left/right siblings): the busy case jumps straight to the
// shared epilogue at 0x00461a8f, and eax at the `ret` is whatever the last load left. The declaration is
// void and no caller reads it, so do NOT add a return value -- and do not "clean up" eax either.
//
// WALK: with step == -1 the current item must be enabled in the current column AND must name a next row
// (@item+0x40 != -1); then the (index,item) pair is snapshotted at +0x1ee8/+0x1ee4 and the item is filed in
// its row's per-column saved slot (row(index)+0x30 + col*4). The loop then retargets +0x1ecc/+0x1ec8 from
// that saved array while the row's enabled-count (row+0x18 + col*4) is <= 1, and -- only when the secondary
// manager's +0x58 is not 6 and step == -1 -- writes the OLD index into row(newIndex)+0x00 first.
// The column is RE-READ from row+0x2c twice (once for the saved item, once for the counter), which is what
// the listing does at 0x004619d6 and again through the pointer at 0x004619ea.
//
// DIFFERENCE FROM THE LEFT/RIGHT TWINS: the speed scale @+0x1ee0 is 1.0f UNCONDITIONALLY (0x00461a7f), and
// the duration pair comes from slot 0x005326c4 (0.4f), NOT the left/right slot 0x005326c0 (0.3f) --
// different addresses, different values, so the constant must not be borrowed between the two paths.
void cScrollingMenu::MoveDown(int step)
{
    if (m_activeMove != 0) {
        if (m_pendingMove == 0)
            m_pendingMove = 4;
        return;
    }
    if (step == -1) {
        unsigned mask = 1u << m_tiers[m_curTier].curCol;
        sMenuItemInternal *item = m_curItem;
        if ((item->enableMask & mask) == 0)
            return;
        if (item->f40 == step)
            return;
    }
    m_f1ee8 = m_curTier;
    m_f1ee4 = m_curItem;
    m_tiers[m_curTier].curItem[m_tiers[m_curTier].curCol] = m_curItem;
    for (;;) {
        int next = (step == -1) ? m_curItem->f40 : step;
        if (next == -1)
            break;
        if (gTheGameManager.m_secondaryMgr->m_state != 6) {
            if (step == -1)
                m_tiers[next].id = m_curTier;
        }
        m_curTier = next;
        m_curItem = m_tiers[next].curItem[m_tiers[next].curCol];
        if (m_tiers[next].enabled[m_tiers[next].curCol] > 1)
            break;
    }
    MakeSureCurrentItemIsEnabled();
    m_curText = (m_curText == 0);
    {
        int id = m_curItem->textId;
        if (id != -1) {
            m_text[m_curText]->SetText(id, 0, 0.0f);
        } else {
            m_text[m_curText]->SetText(m_tiers[m_curTier].textId, 0, 0.0f);
        }
    }
    m_text[m_curText]->m_textString->SetVisibility(1);
    m_activeMove = 4;
    m_moveTime = UP_DOWN_TIME;
    m_moveRate = 1.0f / UP_DOWN_TIME;
    m_moveSpeed = 1.0f;
}

// cScrollingMenu::FindModelParams(cModel*, sMenuItemInternal*)  (OG 0x00463390, 0x1bf bytes;
// PS2 MAP:6532 name only, address block ABSENT; PS2 0x002768F0 size 0x2B0 comes from the row, not the
// address block) -- fit an icon box around a loaded model: walk every child render object's vertices,
// keep the componentwise MIN/MAX, and hand the caller back the negated AABB centre plus a y-size scale.
//
// FRAME TRAP (the byte-critical fact): the prologue is ONLY `sub esp,0x1c`. The four callee-saved pushes
// happen LATER, INSIDE the `count > 0` guard (0x004633d5-0x004633d8) and are popped at 0x004634bd-0x004634c0.
// So the same six accumulator slots carry TWO esp numbering schemes, and the `count <= 0` path reaches the
// tail with the PRE-PUSH numbering. If the pushes hoist, every displacement from the first tail read
// (0x004634c1) shifts by 0x10 -- which is this function's predicted first divergence.
//
// The six accumulators are initialised by INLINE imm32 stores: +FLT_MAX (0x7f7fffff) into the three MIN
// slots and -FLT_MAX (0xff7fffff) into the three MAX slots -- not pool reads. The MIN update is the
// `test ah,1 / je skip` form and the MAX update is `test ah,0x41 / jne skip`; the two masks must stay
// distinct and each component is FLD'd twice (once per compare).
//
// ZERO direct calls, FIVE vtable slots -- the only member of the batch like that, so byte identity here
// rests on the five DISPLACEMENTS (+0x30 / +0x04 / +0x4c / +0x58 / +0x08, each validated by its pushed
// arity), never on call targets. The class owning them is NOT attested (Ghidra was down for the evidence
// run), so the view below is a placeholder-virtual whose slot NAMES are offsets, per the AISystem.h
// precedent. Do not read the names as attestations.
// TYPED 10.12.2026: the "child list" is the model's detail level (cModel::m_detailLevels, groupCount @+8,
// cRenderGroup array @+0x10, stride 0x3c) and each "child" is the group's cVertexBuffer (cRenderGroup::fc
// @+0xc). The five slots are cVertexBuffer's: GetNumVertices +0x30, Open +0x04, SetVertex +0x4c,
// GetVector() +0x58 (MSVC reverses the overload pair), Close +0x08 -- displacements and arities unchanged.
#include "VertexBuffer.h"
#include "Models.h"
#include "RenderGroup.h"
#include <float.h>

void cScrollingMenu::FindModelParams(cModel *model, sMenuItemInternal *item)
{
    Vector lo(FLT_MAX, FLT_MAX, FLT_MAX);
    Vector hi(-FLT_MAX, -FLT_MAX, -FLT_MAX);

    int groups = model->m_detailLevels->groupCount;
    for (int i = 0; i < groups; i++) {
        cVertexBuffer *vb = model->m_detailLevels->groups[i].fc;
        int count = vb->GetNumVertices();
        vb->Open(0, count, 0, 0);
        for (int j = 0; j < count; j++) {
            vb->SetVertex(j);
            const Vector *v = vb->GetVector();
            if (v->x > hi.x) hi.x = v->x;
            if (v->x < lo.x) lo.x = v->x;
            if (v->y > hi.y) hi.y = v->y;
            if (v->y < lo.y) lo.y = v->y;
            if (v->z > hi.z) hi.z = v->z;
            if (v->z < lo.z) lo.z = v->z;
        }
        vb->Close(0);
    }

    float height = hi.y - lo.y;
    if (height > 0.24f)
        item->scale = height / 0.24f;
    else
        item->scale = 1.0f;

    item->spinAngle = lo;
    item->spinAngle += hi;
    item->spinAngle *= -0.5f;
}

// cScrollingMenu::FindCarDisplayOffset(sBrickCreationWrapper *, Vector &)  (OG 0x00463550, 0x61 bytes) -- what moves
// a car's middle onto its icon: half the sum of the bounds, upside down in y.
void cScrollingMenu::FindCarDisplayOffset(sBrickCreationWrapper *car, Vector &offset)
{
    offset = car->m_boundsMin;
    offset += car->m_boundsMax;
    offset.x *= 0.5f;
    offset.z *= 0.5f;
    offset.y *= -0.5f;
}

// cScrollingMenu::InitArrows()  (OG 0x004635c0, 0x1da bytes; PS2 0x00276c30) -- load the two arrow pictures and put
// one arrow on either side of the enlarged icon, hidden. Both arrows are in one 128 pixel wide picture.
void cScrollingMenu::InitArrows()
{
    m_arrowPage[0] = gpRenderer->LoadTexture(ARROW_INACTIVE_NAME, 0, -1, 1, 1);
    m_arrowPage[1] = gpRenderer->LoadTexture(ARROW_ACTIVE_NAME, 0, -1, 1, 1);

    sOverlayProps props;
    props.clip[0] = sPoint(0.0f, 0.0f);
    props.clip[1] = sPoint(1.0f, 1.0f);
    props.corner[1] = props.corner[0] = sPoint(0.0f, 0.0f);
    props.corner[1] += ARROW_SIZE;
    props.flags = 1;
    props.texture.m_handle = m_arrowPage[0];

    for (int i = 0; i < 2; i++) {
        float left = i == 0 ? 3.0f : 69.0f;
        props.texture.m_uv[0] = cTextureUV(left / 128.0f, 17.0f / 128.0f);
        props.texture.m_uv[1] = cTextureUV((left + 55.0f) / 128.0f, 111.0f / 128.0f);
        m_arrows[i] = gOverlayManager.GetOverlay(props);
        m_arrows[i]->SetLayer(14);
        m_arrows[i]->SetVisibility(0);

        sPoint pos;
        float offset = ((NormalIconSize + ENLARGED_ICON_SIZE) * 0.5f + IconGap) * 0.5f;
        if (i == 0)
            pos.x = 0.5f - offset;
        else
            pos.x = offset + 0.5f;
        pos.y = ICON_Y_POSITION + 0.002f;
        m_arrows[i]->SetPosition(pos);
    }
}

// cScrollingMenu::ShutDownArrows()  (OG 0x004637a0, 0x4f bytes)
void cScrollingMenu::ShutDownArrows()
{
    for (int i = 1; i >= 0; i--) {
        m_arrows[i]->Free();
        m_arrows[i] = 0;
    }
    gpRenderer->UnloadTexture(m_arrowPage[1], 1);
    gpRenderer->UnloadTexture(m_arrowPage[0], 1);
}

// cScrollingMenu::MoveUp()  (OG 0x00461740, 0x18c bytes) -- MoveDown's counterpart: back to the nearest tier above
// that still has something to choose from.
void cScrollingMenu::MoveUp()
{
    if (m_activeMove != 0) {
        if (m_pendingMove == 0)
            m_pendingMove = 3;
        return;
    }
    int next = m_tiers[m_curTier].id;
    if (next == -1)
        return;
    m_f1ee8 = m_curTier;
    m_f1ee4 = m_curItem;
    m_tiers[m_curTier].curItem[m_tiers[m_curTier].curCol] = m_curItem;
    for (next = m_tiers[m_curTier].id; next != -1; next = m_tiers[next].id) {
        m_curTier = next;
        if (m_tiers[next].enabled[m_tiers[next].curCol] > 1)
            break;
    }
    m_curItem = m_tiers[m_curTier].curItem[m_tiers[m_curTier].curCol];
    MakeSureCurrentItemIsEnabled();
    m_curText = (m_curText == 0);
    {
        int id = m_curItem->textId;
        if (id != -1) {
            m_text[m_curText]->SetText(id, 0, 0.0f);
        } else {
            m_text[m_curText]->SetText(m_tiers[m_curTier].textId, 0, 0.0f);
        }
    }
    m_text[m_curText]->m_textString->SetVisibility(1);
    m_activeMove = 3;
    m_moveTime = UP_DOWN_TIME;
    m_moveRate = 1.0f / UP_DOWN_TIME;
    m_moveSpeed = 1.0f;
}

// cScrollingMenu::DoMoveUp()  (OG 0x00463120, 0xdd bytes) and cScrollingMenu::DoMoveDown()  (OG 0x00463200, 0xeb
// bytes) -- the two tiers pass each other. For the first 65% of the move they swing against it, then the old one
// leaves by the height of one icon and a third while the new one comes in.
void cScrollingMenu::DoMoveUp()
{
    float t = m_moveRate * m_moveTime;
    float fade;
    float in;
    float out;

    if (t > 0.65f) {
        fade = (t - 0.65f) * (1.0f / (1.0f - 0.65f));
        in = (NormalIconSize + VerticalIconGap) * ASPECT_RATIO * fade;
        out = (1.0f - fade) * (NormalIconSize + VerticalIconGap) * ASPECT_RATIO;
    } else {
        fade = (float)Sin(t * PI * (1.0f / 0.65f)) * 0.03f;
        in = -fade;
        out = (NormalIconSize + VerticalIconGap) * ASPECT_RATIO + fade;
    }
    SetTierIconPositions(m_curTier, m_curItem, 0.0f, -in);
    SetTierIconPositions(m_f1ee8, m_f1ee4, 0.0f, out);
    DoTextCrossFade(fade);
}

void cScrollingMenu::DoMoveDown()
{
    float t = m_moveRate * m_moveTime;
    float fade;
    float in;
    float out;

    if (t > 0.65f) {
        fade = (t - 0.65f) * (1.0f / (1.0f - 0.65f));
        in = (NormalIconSize + VerticalIconGap) * ASPECT_RATIO * fade;
        out = (1.0f - fade) * (NormalIconSize + VerticalIconGap) * ASPECT_RATIO;
    } else {
        fade = (float)Sin(t * PI * (1.0f / 0.65f)) * 0.03f;
        in = -fade;
        out = (NormalIconSize + VerticalIconGap) * ASPECT_RATIO + fade;
    }
    SetTierIconPositions(m_curTier, m_curItem, 0.0f, in);
    SetTierIconPositions(m_f1ee8, m_f1ee4, 0.0f, -out);
    DoTextCrossFade(fade);
}

// cScrollingMenu::CheckMouseActivation(cMouseControl*)  (OG 0x00461cc0, 0x11d; PS2 twin) -- which hot spot the
// cursor is on: 1 = left arrow, 2 = right arrow, 3 = the enlarged centre icon (only when clicked), else 0.
int cScrollingMenu::CheckMouseActivation(cMouseControl *mouse)
{
    int ret;
    if (mouse == 0 || mouse->m_active == 0)
        return 0;
    if (mouse != 0)
        mouse->SetCursorActive(0);
    ret = 0;
    int i = 0;
    unsigned int clicked = mouse->m_buttonsPressed & 1;
    cOverlay **arrow = m_arrows;
    do {
        if (mouse->IsCursorWithinOverlayBounds(*arrow)) {
            mouse->SetCursorActive(1);
            if (clicked != 0)
                ret = (i != 0) + 1;
        }
        i++;
        arrow++;
    } while (i < 2);
    float left = 0.5f - ENLARGED_ICON_SIZE * 0.5f;
    float right = left + ENLARGED_ICON_SIZE;
    float top = ICON_Y_POSITION - ENLARGED_ICON_SIZE * 0.5f;
    float bottom = top + ENLARGED_ICON_SIZE;
    sPoint cursor;
    mouse->GetCursorPosition(cursor);
    if (cursor.x >= left && cursor.x <= right && cursor.y >= top && cursor.y <= bottom) {
        mouse->SetCursorActive(1);
        if (clicked != 0)
            ret = 3;
    }
    return ret;
}

// cScrollingMenu::Destroy()  (OG 0x004612a0, 0x169; PS2 Destroy__14cScrollingMenuFv 0x00273c00) -- tear the menu
// down: restore the icon background page, empty the overlay bank, then free the car displays, icon objects,
// tier icons, item models/textures and caption strings, and release the item pool. The PC calls
// cStaticOverlayManager::FindOverlayByName / Destroy where PS2 inlines them.
void cScrollingMenu::Destroy()
{
    cOverlay *bg = m_bank.FindOverlayByName("icon_background");
    bg->SetTexturePage(m_iconBgPage);
    m_bank.Destroy();
    ShutDownArrows();
    int i;
    for (i = 7; i >= 0; i--) {
        if (m_poolB[i] != 0) {
            m_poolB[i]->ShutDown();
            delete m_poolB[i];
            m_poolB[i] = 0;
        }
    }
    for (i = 0x31; i >= 0; i--) {
        if (m_poolA[i] != 0) {
            m_poolA[i]->m_renderObject->m_model = m_f1ebc;
            m_poolA[i]->ShutDownObject();
            delete m_poolA[i];
            m_poolA[i] = 0;
        }
    }
    for (i = 0; i < 0x20; i++)
        m_tierIcons[i]->Free();
    gpRenderer->UnloadTexture(m_iconTex, 1);
    sMenuItemInternal *pool = m_itemPool;
    for (i = m_itemCursor - 1; i >= 0; i--) {
        sMenuItemInternal *item = &pool[i];
        cModel *model = item->model;
        if (model != 0 && gModelTracker.DeleteModel(model))
            item->model = 0;
        if (item->texPage > -1)
            gpRenderer->UnloadTexture(item->texPage, 1);
    }
    for (i = 1; i >= 0; i--) {
        m_text[i]->ShutDown();
        delete m_text[i];
    }
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    memory->FreeMemory(m_itemPool);
}

#include "CarBuilderManager.h"   // cCarBuilderManager::GetStoredWheelModel
#include "WheelData.h"
#include "String24.h"
#include <stdio.h>               // sprintf

// cScrollingMenu::SetTierIconPositions(int, sMenuItemInternal *, float, float)  (OG 0x004626e0, 0x97a bytes; PS2
// 0x00275800) -- lay out one tier's icons around `item`, moved by the offsets: a picture, a model (a chassis with its four
// wheels) or a whole car, each with its number under it. It takes them from the icon pools in order.
void cScrollingMenu::SetTierIconPositions(int tier, sMenuItemInternal *item, float xOffset, float yOffset)
{
    int column = m_tiers[tier].curCol;
    float y = yOffset + ICON_Y_POSITION;
    float x = xOffset + 0.5f;
    float startX = x;
    sMenuItemInternal *first = item;
    float spacing = NormalIconSize + IconGap;
    int left = 0;
    int done = 0;
    do {
        // Only what is on the screen, or just off it.
        if (x > -0.1f && x < 1.1f) {
            // The icon in the middle is drawn larger; it grows over the last 0.03 on either side.
            float size = NormalIconSize;
            if (x >= 0.5f - IconEnlargeRange && x <= 0.5f + IconEnlargeRange) {
                size = (ENLARGED_ICON_SIZE - NormalIconSize) * ((IconEnlargeRange - PointAbs(x - 0.5f)) * gBuilderRecip_570c7c)
                    + NormalIconSize;
            }
            if (item->f34 == 0) {
                cOverlay *icon = m_tierIcons[m_numTierIcons++];
                icon->SetPosition(sPoint(x, y));
                icon->SetTexturePage(item->texPage);
                icon->SetSize(sPoint(size, size * ASPECT_RATIO));
                icon->SetVisibility(1);
            } else if (item->f34 == 1) {
                cGeneralStatic *object = (cGeneralStatic *)m_poolA[m_numIcons++];
                object->m_renderObject->m_model = item->model;
                Vector position = IconObjectCentrePos;
                position.z -= (x - 0.5f) * IconObjectScreenScale;
                position.y -= yOffset * IconObjectScreenScale;
                Vector direction = position;
                direction -= *m_camera->GetPosition();
                // Moved along the line of sight, so it looks as large as the picture icons.
                float scale = (1.0f - (1.0f - 1.0f / EnlargedIconObjectScale) * (size - NormalIconSize) * gBuilderRecip_570cc0);
                scale *= item->scale;
                scale -= 1.0f;
                Vector move = direction;
                move *= scale;
                position += move;
                position += item->spinAngle;
                object->SetPosition(position);
                Quaternion rotation;
                CalculateRotationQuat(rotation, item->f50);
                object->SetOrientation(rotation);
                object->m_State.SetSleepingRender(0);
                if (item->f48 != -1) {
                    sWheelData *wheel = &WheelData[item->f48];
                    cCarBuilderManager *builder = gTheGameManager.m_secondaryMgr->m_carBuilder;
                    cModel *model = builder->GetStoredWheelModel(wheel->m_kind);
                    if (model != 0) {
                        Quaternion turned(Vector(0.0f, 1.0f, 0.0f), 0.0f);
                        turned *= rotation;
                        for (int i = 0; i < 4; i++) {
                            cGeneralStatic *wheelObject = (cGeneralStatic *)m_poolA[m_numIcons++];
                            wheelObject->m_renderObject->m_model = model;
                            Vector wheelPosition;
                            wheel->GetWheelOffset(i, wheelPosition);
                            Matrix matrix;
                            matrix = rotation;
                            wheelPosition *= matrix;
                            wheelPosition += position;
                            wheelObject->SetPosition(wheelPosition);
                            if (i & 1)
                                wheelObject->SetOrientation(rotation);
                            else
                                wheelObject->SetOrientation(turned);
                            if (wheel->m_kind <= 8)
                                wheelObject->m_State.SetSleepingRender(0);
                            else
                                wheelObject->m_State.SetSleepingRender(1);
                        }
                    }
                }
            } else if (item->f34 == 2) {
                cCarDisplay *display = m_poolB[m_numCarDisplays++];
                Vector position = IconObjectCentrePos;
                position.z -= (x - 0.5f) * IconObjectScreenScale;
                position.y -= yOffset * IconObjectScreenScale;
                Vector direction = position;
                direction -= *m_camera->GetPosition();
                Vector carOffset;
                FindCarDisplayOffset(item->car, carOffset);
                // Moved along the line of sight, so it looks as large as the picture icons.
                float scale = (1.0f - (1.0f - 1.0f / EnlargedIconObjectScale) * (size - NormalIconSize) * gBuilderRecip_570cc0);
                scale *= 8.0f;
                scale *= item->scale;
                scale -= 1.0f;
                Vector move = direction;
                move *= scale;
                position += move;
                position += carOffset;
                position += item->spinAngle;
                Quaternion rotation;
                CalculateRotationQuat(rotation, item->f50);
                display->SetNewCar(item->car, position, rotation, 0);
            }
            if (item->colIds[column] >= 0) {
                if (m_poolC[m_numTexts] == 0) {
                    sTextStringProps props;
                    props.font = gTheGameManager.m_fontMgr->m_fonts[1];
                    props.layer = 3;
                    m_poolC[m_numTexts] = gOverlayManager.GetTextString(props, -1);
                }
                cTextString *text = m_poolC[m_numTexts++];
                String24 number;
                snprintf(number.d, std::size(number.d), "%d", item->colIds[column]);
                text->SetScale(0.7f);
                text->SetPosition(sPoint(x, y - 0.04f), -1);
                text->SetText((const unsigned char *)number.d, 9, 0.0f);
            }
        }
        // The next enabled item: to the right first, then from the first item to the left.
        int found = 0;
        do {
            if (x > 1.1f - spacing || (left == 0 && item == 0)) {
                left = 1;
                item = first;
                x = startX;
            }
            if (item == 0 && left != 0) {
                done = 1;
                break;
            }
            if (left != 0) {
                item = item->prev[column];
                x -= spacing;
            } else {
                item = item->next[column];
                x += spacing;
            }
            while (item != 0 && !item->IsEnabled(column)) {
                if (left != 0)
                    item = item->prev[column];
                else
                    item = item->next[column];
            }
            if (item != 0 && item->IsEnabled(column))
                found = 1;
        } while (found == 0);
        if (x < -0.1f)
            done = 1;
    } while (done == 0);
}
