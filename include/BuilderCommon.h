#ifndef LR2_BUILDERCOMMON_H
#define LR2_BUILDERCOMMON_H
#include "LayoutCheck.h"

// Builder Common.cpp — cScrollingTextString: a thin scrolling-text widget wrapping a cTextString
// (used by the character/car builder menus). PS2 oracle: Builder Common.cpp (0x276fe0-0x2773f0).
// PC cluster 0x00463870-0x00463b18 (right after cScrollingMenu::CalculateRotationQuat @0x4637f0).
// Stringless value class, no vtable (ctor sets no vptr). Anchored via its DONE cTextString callees.
//
// cScrollingTextString fields:
//   +0x00 cTextString* m_textString
//   +0x04 int          m_width      (set from the string width in RepeatString; Initialise = 0)
//   +0x08 float        m_scale      (ctor = 1.0f)

struct cFont;

#include "Point.h"   // sPoint (spine value type)
#include "MouseControl.h"   // cMouseControl (CheckMouseActivation)

// cTextString (Overlay.cpp) — DONE elsewhere; declared-only here so calls emit clean relocs.
// Position lives at +0x210 (x) / +0x214 (y); string width at +0x250.
// cTextString spine owner (Overlay.cpp). Attested names: SetString/AppendString/SetStringRaw here were
// invented aliases for SetText/CatText/SetText(int); the .cpp call sites use the attested names now.
// (m_position sPoint @ +0x210 ; m_stringWidth float @ +0x250, read by raw offset in BuilderCommon.cpp.)
#include "Overlay.h"
#include "Object.h"   // cObject (m_poolA icon objects; m_State.m_flags flag word)

// The text-id -> wide-string table is cLocalisationStringsManager (GetString 0x004b78c0), reached as
// gOverlayManager.locMgr (+0x24948 = 0x00679b70; LR2.MAP gOverlayManager 0x24950 B).
#include "Localisation.h"


// cOverlay is the spine definition in Overlay.h (included above). Texture page id at +0x30 (read by
// cStaticOverlayManager::Destroy via raw offset, since the spine cOverlay is method-only).

// cRenderer (Render subsystem) — declared-only; the single global renderer instance.
#include "Renderer.h"   // cRenderer spine (UnloadTexture)

// cOverlayManager is the spine definition in Overlay.h (included above; GetOverlay = 0x004b33b0).

// --- cScrollingMenu::EndBuild globals (declared-only) ---
// 0x00543e48 holds a POINTER to the icon-sheet path (the OG does `mov eax,[0x543e48]`, one deref).

// sInitOverlayProps -- one static overlay of a builder screen, as cStaticOverlayManager::Build 0x00460690 takes them
// (stride 0x44). The first 8 records of CarBuilderProps 0x005461b8 are static data and the rest have the colour
// stored byte by byte, so the corners are plain floats and the colour four plain bytes; Build makes the points and
// the colour from them. Member names [inferred].
struct sInitOverlayProps {
    const char   *name;               // +0x00  cStaticOverlayManager::FindOverlayByName
    float         left, top;          // +0x04
    float         right, bottom;      // +0x0c
    float         tileX, tileY;       // +0x14  sOverlayProps::tileSize
    unsigned char b, g, r, a;         // +0x1c
    const char   *texName;            // +0x20  cRenderer::LoadTexture
    float         u0, v0;             // +0x24
    float         u1, v1;             // +0x2c
    float         angle;              // +0x34
    int           mode;               // +0x38  sOverlayProps::i44
    int           flags;              // +0x3c
    int           layer;              // +0x40
};

// cStaticOverlayManager — a fixed 128-slot bank of static cOverlay sprites (used by the builder HUD).
// PS2 oracle: Builder Common.cpp (ctor 0x272980). No vtable. PC cluster ctor 0x460680 / Build 0x460690 /
// Show 0x4608a0 / Hide 0x4608d0 / Destroy 0x460900.
struct cStaticOverlayManager {
    cOverlay* m_overlays[128];   // +0x000
    const char *m_names[128];    // +0x200  the name of each built overlay
    int       m_count;           // +0x400
    cStaticOverlayManager();                         // 0x00460680 (empty; returns this)
    // 0x00479030 -- PS2-ATTESTED ~cStaticOverlayManager (0x00272990). On PC the body is empty and ICF-folds
    // with cMenuItem::ShutDown (the shared 1-byte `c3`), so it is DECLARED-ONLY here (masked reloc). Being a
    // real dtor is what makes ~cScrollingMenu (m_bank) and ~cCharacterBuilderManager (+0xc) emit the call as
    // implicit member destruction, in reverse declaration order, instead of a hand-written ShutDown().
    ~cStaticOverlayManager();
    void Build(sInitOverlayProps* props, int count); // 0x00460690
    void Show();                 // 0x004608a0
    void Hide();                 // 0x004608d0
    void Destroy();              // 0x00460900
    // Added 40d. The EMPTY (1-byte `c3`) teardown this class's cleanup folds onto -- 0x00479030 is shared
    // with cMenuItem::ShutDown (MenuItems.h) by ICF, which is why the same address turns up from two
    // different classes. ~cScrollingMenu tail-calls it on m_bank; cCharacterBuilderManager's dtor calls it
    // on its own +0xc instance.
    void ShutDown();             // 0x00479030 (ICF-folded empty stub)
    // FindOverlayByName [inferred] — PC-outlined (no PS2 twin; PS2 inlined this search into Show/EndBuild).
    // Linear inline-strcmp lookup: the overlay whose name (m_names[i]) equals `name`, else 0.
    cOverlay* FindOverlayByName(char* name);   // 0x00460970

    cOverlay *GetOverlay(char *);                                       // LR2.MAP, unused; return type [inferred]
};

// cScrollingMenu (Builder Common.cpp) — the big scrolling icon/text menu. Only the fields touched by the
// small accessors reconstructed so far are modelled (by offset); the full struct is left opaque.
//   +0x1eec cScrollingTextString* m_text[2]  (the two cross-fading caption strings; +0x1eec / +0x1ef0)
// Two cScrollingMenu rodata float constants summed by DoMoveLeft/DoMoveRight (0.07f + 0.08f = 0.15f, which the PS2
// compiler folded to the 0.15 literal — so no separate PS2 symbol survives). Named by address. TODO: confirm the
// The icon-object camera FOV SetUpCamera copies from memory (`fld [0x5326a0]`), this compiland's .rdata.
// 0x00530658 (= 0.001f, AddItem's scale <= eps test) is the shared pool float g_thousandth530658 (PoolConstants.h).
#include "Maths.h"   // Vector -- sMenuItemInternal::spinAngle
struct cModel;
struct cCarDisplay;   // defined below (needs cSecondaryManager complete)
struct sBrickCreationWrapper;   // BrickBuilder.h -- the car a car-builder menu item shows
// One scrolling-menu item record (0x74 bytes; bump-allocated by GetNewItem from m_itemPool). Per-column doubly
// linked lists (NewLinkedListEntry: prev @+0, next @+0x14). Field sources: AddItem's stores from the
// sInitScrollingMenuItem descriptor, GetCurrentSelection's copy-out. Names [inferred] unless noted.
struct sMenuItemInternal {
    sMenuItemInternal *prev[5];  // +0x00
    sMenuItemInternal *next[5];  // +0x14
    int      texPage;            // +0x28  LoadTexture handle, -1 = none
    cModel  *model;              // +0x2c  0 = none
    sBrickCreationWrapper *car;  // +0x30  displayed car (descriptor +0x14), 0 = none; seeds the icon spin
    int      f34;                // +0x34  (descriptor +0x18)
    int      textId;             // +0x38  caption text id, -1 = use the tier's textId
    int      id;                 // +0x3c  (descriptor +0x08)
    int      f40;                // +0x40  (descriptor +0x04)
    unsigned enableMask;         // +0x44  bit col = enabled in column col
    int      f48;                // +0x48  (descriptor +0x20)
    float    scale;              // +0x4c
    int      f50;                // +0x50  (descriptor +0x28)
    Vector   spinAngle;          // +0x54  (x, y = descriptor yOffset, z); AddItem builds it as a Vector temp
    int      colIds[5];          // +0x60  (descriptor +0x30)

    // [inferred] name. PS2 SetTierIconPositions makes the 0/1 answer first and tests it afterwards, both times
    // (0x002763f0, 0x00276410).
    int IsEnabled(int column) const
    {
        if (enableMask & (1 << column))
            return 1;
        return 0;
    }
};
// The caller-supplied out record for cScrollingMenu::GetCurrentSelection (0x00461b10): 0x1c bytes,
// seven ints. DEFINED 2026-08-01 (was forward-declared only, which forced every caller needing a
// LOCAL to invent its own view -- CarBuilderManager.cpp still carries one). Field sources are the
// OG store order in cScrollingMenu::GetCurrentSelection; only two have attested meanings, the rest
// keep offset names. TODO name f04/f10/f14/f18.
struct sScrollingMenuItem {
    int type;      // +0x00  <- menu+0x1ecc   (the selected item id; Car Builder tests 3/9/10/11)
    int f04;       // +0x04  <- item+0x40
    int value;     // +0x08  <- item+0x3c     (sub-id: saved-car slot, 999/-1 sentinels)
    int texPage;   // +0x0c  <- item+0x28     (fed to cOverlay::SetTexturePage by Begin)
    int f10;       // +0x10  <- item+0x2c
    sBrickCreationWrapper *car;  // +0x14  <- item+0x30
    float scale;   // +0x18  <- item+0x4c (sMenuItemInternal::scale; copied by an int MOV)
};
// Tier descriptor consumed by cScrollingMenu::AddTier (0x00460b10). Names [inferred] from the copy targets.
struct sInitScrollingMenuTier {
    int idx;      // +0x00  tier index into m_tiers
    int id;       // +0x04  -> sScrollingMenuTier::id
    int textId;   // +0x08  -> sScrollingMenuTier::textId
    int f70;      // +0x0c  -> sScrollingMenuTier::f70
};

#include "Models.h"   // cModel spine (cModel::Read model-load factory; AddItem loads each item's model)
// Only the ctor-touched fields + the embedded cStaticOverlayManager are laid out as real members (so the
// member ctor is called unconditionally, in decl order after the scalar inits); everything else the other
// methods touch is reached by offset cast, so the interior pads are opaque.
class cScrollingTextString;   // defined below; cScrollingMenu holds two of them by pointer

struct Quaternion;   // Maths.h -- only referenced (CalculateRotationQuat's out-parameter)
struct cCamera;      // Camera.h

// One cScrollingMenu tier (0x74 bytes = 0x1d ints): five parallel per-column (0..4) arrays plus scalars.
// Names [inferred] from AddTier (zeroes count/enabled/curItem/head/tail per column), BeginBuild (count = -1),
// SetCurrList (count[col] != 0 -> curCol = col), FindTierItemWithId (head + count walk),
// SetItemEnabled (enabled[col] += delta), AddTier (id/textId/f70 copied from the descriptor).
struct sScrollingMenuTier {
    int  id;                          // +0x00  (descriptor [1])
    int  count[5];                    // +0x04  items per column; -1 = column absent (BeginBuild)
    int  enabled[5];                  // +0x18  enabled items per column (SetItemEnabled +-1)
    int  curCol;                      // +0x2c
    sMenuItemInternal *curItem[5];    // +0x30  current item per column
    sMenuItemInternal *head[5];       // +0x44  list head per column
    sMenuItemInternal *tail[5];       // +0x58  list tail per column (AddTier zeroes it)
    int  textId;                      // +0x6c  fallback caption text id (descriptor [2])
    int  f70;                         // +0x70  (descriptor [3])
};

struct cScrollingMenu {
    // 0x00460a50 (PS2 `~cScrollingMenu` 0x272e50, 68B) -- added 40d. Tail-calls the ShutDown of the
    // sub-object at +0x1ef8 (`add ecx,0x1ef8; jmp 0x00479030`). SAFE TO DECLARE: every other TU reaches a
    // cScrollingMenu through a POINTER CAST or PLACEMENT NEW (CarBuilderManager +0x490, CharacterBuilder
    // +0x410) -- none holds one by value and none deletes one, so this declaration generates no new
    // destructor calls anywhere. Verified before adding.
    ~cScrollingMenu();
    static const sPoint ARROW_SIZE;     // 0x00570c60  size of an arrow icon (LR2.MAP, Builder Common.cpp)
    static const float LEFT_RIGHT_TIME; // 0x005326c0  0.3f, the sideways scroll time (LR2.MAP, PS2 .rodata)
    static const float ENLARGED_ICON_SIZE; // 0x005326a8  0.115f (LR2.MAP; PS2 .rodata 0x0038a458 holds 0x3deb851f)
    static const float UP_DOWN_TIME;       // 0x005326c4  0.4f   (LR2.MAP)
    static const float FADE_TEXT_TIME;     // 0x005326c8  0.2f   (LR2.MAP)
    static const float TEXT_Y_POSITION;    // 0x005326cc  0.252f (LR2.MAP)
    static const float TEXT_SCALE;         // 0x005326d0  0.4f   (LR2.MAP)
    static const char *DISABLED_ICON_NAME;    // 0x00543e48 (LR2.MAP)
    static const char *ARROW_INACTIVE_NAME;   // 0x00543e4c (LR2.MAP)
    static const char *ARROW_ACTIVE_NAME;     // 0x00543e50 (LR2.MAP)
    static const float ICON_Y_POSITION;    // 0x005326bc  0.19f  (LR2.MAP; PS2 .rodata 0x0038a468 holds 0x3e428f5c)
    int CheckMouseActivation(cMouseControl *mouse);   // 0x00461cc0 (PS2 CheckMouseActivation__14cScrollingMenuFP13cMouseControl)
    // Quaternion for a rotation of `deg` degrees about Y. DEAD-THIS on PC (never touches `this`,
    // but still __thiscall -- the OG emits `ret 8` for its two stack args).
    void CalculateRotationQuat(Quaternion &out, int deg);   // 0x004637f0
    // 64 tier records (0x74 = 0x1d ints each; BeginBuild walks 0x40 of them). Field names [inferred] from the
    // access pattern (AddTier/BeginBuild/SetCurrList/SetDefaultSelection/FindTierItemWithId/SetItemEnabled).
    sScrollingMenuTier m_tiers[0x40];   // +0x0000 .. +0x1d00
    sMenuItemInternal *m_itemPool;      // +0x1d00  GetMemoryHigh(m_param * 0x74) in BeginBuild
    int  m_itemCursor;                  // +0x1d04  next free record in m_itemPool (GetNewItem)
    int  m_param;                       // +0x1d08  (the ctor arg: item-pool capacity)
    cOverlay *m_tierIcons[0x20];        // +0x1d0c  tier-icon overlays (Hide: 0x20-slot loop)
    int  m_numTierIcons;                // +0x1d8c  [inferred] (Update draw pass resets/reads it)
    cObject *m_poolA[0x32];             // +0x1d90  icon objects (0xb4-byte cObject-derived, InitIconObjects)
    int  m_numIcons;                    // +0x1e58  [inferred] used prefix of m_poolA (Update draw pass)
    int  m_f1e5c;                       // +0x1e5c
    cCarDisplay *m_poolB[8];            // +0x1e60  the 8 icon car displays (InitIconCarDisplays)
    int  m_numCarDisplays;              // +0x1e80  [inferred] used prefix of m_poolB
    int  m_f1e84;                       // +0x1e84
    cTextString *m_poolC[8];            // +0x1e88  per-item caption strings (Update Free()s the unused tail)
    int  m_numTexts;                    // +0x1ea8  [inferred] used prefix of m_poolC
    cOverlay *m_arrows[2];              // +0x1eac  the two arrow icons (Show/Hide 2-slot loops)
    int  m_arrowPage[2];                // +0x1eb4  [inferred] arrow texture pages (+0x1eb4 / +0x1eb8)
    cModel *m_f1ebc;                    // +0x1ebc  model Destroy restores into each icon object's m_renderObject->m_model
    cCamera *m_camera;                  // +0x1ec0  borrowed 3D camera (SetUpCamera / ReturnCamera)
    int  m_f1ec4;                       // +0x1ec4  camera slot from GetCamera3D (-1 = none)
    sMenuItemInternal *m_curItem;       // +0x1ec8  current item (was m_f1ec8)
    int  m_curTier;                     // +0x1ecc  [inferred]
    int  m_activeMove;                  // +0x1ed0  [inferred] animator code dispatched by Update (5 = text fade)
    int  m_pendingMove;                 // +0x1ed4  [inferred] queued MoveX code
    float m_moveTime;                   // +0x1ed8  [inferred] remaining time of the active move
    float m_moveRate;                   // +0x1edc  [inferred] 1 / duration
    float m_moveSpeed;                  // +0x1ee0  [inferred] speed scale (1.0f / 2.0f)
    sMenuItemInternal *m_f1ee4;         // +0x1ee4  item saved by MoveDown (paired with m_f1ee8 = its tier)
    int  m_f1ee8;                       // +0x1ee8  (Show: -1)
    cScrollingTextString *m_text[2];    // +0x1eec / +0x1ef0  the two cross-fading caption strings
    int  m_curText;                     // +0x1ef4  [inferred] which of m_text[] is current (toggled 0/1)
    cStaticOverlayManager m_bank;       // +0x1ef8  (embedded 128-slot overlay bank, 0x404 bytes)
    int  m_f22fc;                       // +0x22fc  (m_bank is 0x404: cCharacterBuilder embeds it @+0xc, next member @+0x410)
    int  m_iconTex;                     // +0x2300  icon-sheet texture handle (OG EndBuild: mov [esi+0x2300],eax)
    int  m_iconBgPage;                  // +0x2304  texture page of the "icon_background" overlay (OG [esi+0x2304])
    int  m_iconsHidden;                 // +0x2308  [inferred] Show: 1, then 0 on the flags==0 path

    // cScrollingMenu::sInitScrollingMenuItem -- the 0x44-byte item descriptor AddItem consumes. NESTED: LR2.MAP
    // mangles AddItem / the cCarBuilderManager Make*MenuItem fillers as RQ214cScrollingMenu22sInitScrollingMenuItem.
    // Field types and roles from AddItem's reads and the fillers' stores; names [inferred].
    struct sInitScrollingMenuItem {
        int    tier;        // +0x00  tier the item is linked into (NewLinkedListEntry)
        int    f04;         // +0x04  -> item f40
        int    id;          // +0x08  -> item id
        char  *texture;     // +0x0c  icon texture path (LoadTexture), 0 = none
        char  *model;       // +0x10  model path (cModel::Read), 0 = none
        sBrickCreationWrapper *car;  // +0x14  displayed car (Make*CarMenuItem), 0 = none
        int    f18;         // +0x18  -> item f34
        int    textId;      // +0x1c  -> item textId
        int    f20;         // +0x20  -> item f48
        float  scale;       // +0x24  display scale (CarDisplayInfo / GetBrickScale)
        int    f28;         // +0x28  -> item f50
        float  yOffset;     // +0x2c  display y offset (CarDisplayInfo / GetBrickOffset)
        int    colIds[5];   // +0x30  per-column ids, -1 = none
    };

    cScrollingMenu(int a);                   // 0x004609e0
    void BeginBuild();                       // 0x00460a60
    void EndBuild();                         // 0x00460cd0 (PS2 EndBuild__14cScrollingMenuFv 0x00273220)
    void Destroy();                          // 0x004612a0 (PS2 0x00273c00)
    void ShutDownArrows();                   // 0x004637a0 (PS2 0x00276ea0)
    // 0x00463550 (PS2 FindCarDisplayOffset__14cScrollingMenuFP21sBrickCreationWrapperR6Vector)
    void FindCarDisplayOffset(sBrickCreationWrapper *car, Vector &offset);
    // The four icon/arrow builders EndBuild drives, in the twin's exact order. Declared-only.
    void InitIconOverlays();                 // 0x00462350
    void InitIconObjects();                  // 0x004624c0
    void InitArrows();                       // 0x004635c0
    void AddItem(sInitScrollingMenuItem& init, int col); // 0x00460b60
    void FindModelParams(cModel* model, sMenuItemInternal* item); // 0x00463390 (declared-only callee)
    void Show(int page, int flags);          // 0x00460e20
    void Hide();                             // 0x00460f10
    void SetUpCamera();                      // 0x00460fd0 (same-TU callee; declared-only)
    void AddTier(sInitScrollingMenuTier& tier); // 0x00460b10
    void ReturnCamera();                     // 0x00461110
    void ShowText();                         // 0x00461150
    void HideText();                         // 0x004611c0
    void HideIcons();                        // 0x00461230
    void MakeSureCurrentItemIsEnabled();     // 0x00461aa0
    // The four MoveX committers. MoveUp/MoveDown were already here; MoveLeft/MoveRight NAMED 2026-08-01
    // from the cScrollingMenu::Update twin (MoveLeft__14cScrollingMenuFv / MoveRight__14cScrollingMenuFv),
    // which dispatches all four off the pending-move code at +0x1ed4.
    int  MoveLeft();                         // 0x00461410  (PC returns 0/1: xor eax,eax guard epilogue + eax=1 tails)
    int  MoveRight();                        // 0x004615a0  (int return, same reason)
    void MoveUp();                           // 0x00461740
    void MoveDown(int step);                 // 0x004618d0
    // 0x00461de0 (PS2 Update__14cScrollingMenuFf) -- one frame of the scroll animation.
    int  Update(float dt);
    void SetFont(cFont* font);               // 0x00461260
    void SetCurrList(int list, int col);     // 0x00461be0
    void SetItemEnabled(int tier, int id, int enable, int col); // 0x00461c20
    void NewLinkedListEntry(int tier, sMenuItemInternal* item, int colMask); // 0x004621e0
    int  GetCurrentSelection(sScrollingMenuItem& out); // 0x00461b10
    sMenuItemInternal* GetNewItem();         // 0x004621b0 (bump-allocate from the item pool)
    void InitIconCarDisplays();              // 0x00462680 (alloc + init the 8 icon car-display slots @m_poolB)
    // FindTierItemWithId — same-TU callee (0x00462310); declared-only here, calls emit a clean reloc.
    sMenuItemInternal* FindTierItemWithId(int tier, int id, int col); // 0x00462310
    void DoFadeText();                       // 0x004632f0
    void DoTextCrossFade(float alpha);       // 0x00463310 (same-TU callee; declared-only)
    // The five DoX animators. DoMoveLeft/DoMoveRight/DoFadeText were already here; DoMoveUp/DoMoveDown
    // NAMED 2026-08-01 from the same twin, which dispatches all five off the active-move code at +0x1ed0.
    void DoMoveLeft();                       // 0x00463060
    void DoMoveRight();                      // 0x004630c0
    void DoMoveUp();                         // 0x00463120
    void DoMoveDown();                       // 0x00463200
    // Lay out one tier's icons around `item`.
    void SetTierIconPositions(int tier, sMenuItemInternal* item, float f1, float f2); // 0x004626e0
    void SetDefaultSelection(int tier, int id, int col); // 0x00461b80
    // 0x005326b8 -- ATTESTED as a STATIC MEMBER by LR2.MAP: ASPECT_RATIO__14cScrollingMenu
    // (object,global) found in Builder Common.cpp, .rodata. Screen aspect used to convert the
    // horizontal part-slide gap into a vertical one.
    static const float ASPECT_RATIO;
    void ShowIcons();                                                   // LR2.MAP, unused; return type [inferred]
};

// cCarDisplay (declared-only cross-TU view; Initialise = masked reloc). gSecMgr @0x554470 holds a pointer
// whose +0x74 field seeds each display's +0x4. Used by the builder menus AND by Select Car.cpp (cCarSelect
// borrows one to preview the selected car).
struct Vector;
struct Quaternion;
struct sBrickCreationWrapper;
struct cLegoBrickObject;
struct cGeneralStatic;
class cLegoUniqueBlocks;
struct cCarDisplay {
    // ---- DATA (03.12.2026, Select Car.cpp raw cleanup). Size 0xa0 = every `operator new(0xa0)` site.
    // Layout from PS2 Initialise__11cCarDisplayFv 0x003213b0 (36 bricks from cMemorySystem into +0x00; a
    // 9 x 4 grid of `new(0xb4)` cGeneralStatic wheel objects, one row per gLegoWheelModelFileNames entry,
    // into +0x10) and the PC DestroyCar (count at +0x08, both counters zeroed). The inline ctor below is
    // the one both PS2 and PC expand at every `new` site (cCarSelect::Initialise, cScrollingMenu::
    // InitIconCarDisplays, cCarBuilderManager::Initialise): +4 <- the caller's unique blocks, +8/+0xc = 0. Names
    // [inferred].
    cLegoBrickObject **m_bricks;       // +0x00  block of 36 brick pointers
    cLegoUniqueBlocks *m_blocks;       // +0x04  the unique-block models the car is built from
    int                m_numBricks;    // +0x08  bricks in use (DestroyCar deactivates them backwards)
    sBrickCreationWrapper *m_car;      // +0x0c  the displayed car's creation data (SetNewCar 0x0046a8e0 stores its arg here)
    cGeneralStatic    *m_wheels[9][4]; // +0x10..+0x9f
    cCarDisplay(cLegoUniqueBlocks *blocks) : m_blocks(blocks), m_numBricks(0), m_car(0) {}

    void Initialise();     // 0x0046a2e0
    void DestroyCar();     // 0x0046a880
    void ShutDown();       // 0x0046a4a0  (cCarSelect::ShutDown/End teardown)
    // 0x0046a8e0 — swap in a new car build at a position/orientation (Select Car.cpp passes identity rot).
    void SetNewCar(sBrickCreationWrapper *car, const Vector &pos, const Quaternion &rot, int flag);
    void BuildCar(sBrickCreationWrapper *car, const Vector &pos, const Quaternion &rot, int flag);   // 0x0046a500 (PS2 0x00321840)
};
#include "Secondaries.h"   // cSecondaryManager
#include "GameControl.h"   // gTheGameManager.m_secondaryMgr @0x00554470
void *operator new(unsigned int n);          // 0x004a4190
LR2_CHECK(sizeof(cCarDisplay) == 0xa0);

class cScrollingTextString {
    static const float TEXT_SCROLL_SPEED;   // LR2.MAP, unused; type [inferred]
public:
    cTextString* m_textString;   // +0x00
    float        m_width;        // +0x04  (string width; read via FLD in ScrollBy)
    float        m_scale;        // +0x08

    cScrollingTextString();                            // 0x00463870
    // PS2-ATTESTED __dt__20cScrollingTextStringFv (Destroy deletes both m_text[]). Empty on PC: ICF-folded
    // onto the shared 1-byte `c3` at 0x00479030, so DECLARED-ONLY (masked reloc), like ~cStaticOverlayManager.
    ~cScrollingTextString();
    void Initialise();                                 // 0x00463880 (same-TU callee; declared-only)
    void ShutDown();                                   // 0x00463900
    void SetFontAndSize(cFont* font, float size);      // 0x004639a0
    void ScrollBy(float* delta);                       // 0x00463920 (Update's outlined helper)
    void Update(float dt);                             // 0x00463af0
    void RepeatString(unsigned short* str, int arg, float f); // 0x00463a60
    void SetText(int textId, int arg, float f);        // 0x004639d0
    void MovePosition(sPoint &);                                        // LR2.MAP, unused; return type [inferred]
};

// Layout guards (compile-time; negative array size on mismatch).
#define LR2_BC_AT(T, m, off) LR2_CHECK(offsetof(T, m) == (off));
LR2_BC_AT(sScrollingMenuTier, count, 0x04)
LR2_BC_AT(sScrollingMenuTier, curCol, 0x2c)
LR2_BC_AT(sScrollingMenuTier, tail, 0x58)
LR2_BC_AT(sScrollingMenuTier, f70, 0x70)
LR2_CHECK(sizeof(sScrollingMenuTier) == 0x74);
LR2_BC_AT(sMenuItemInternal, texPage, 0x28)
LR2_BC_AT(sMenuItemInternal, id, 0x3c)
LR2_BC_AT(sMenuItemInternal, scale, 0x4c)
LR2_BC_AT(sMenuItemInternal, colIds, 0x60)
LR2_CHECK(sizeof(sMenuItemInternal) == 0x74);
LR2_BC_AT(cScrollingMenu, m_itemPool, 0x1d00)
LR2_BC_AT(cScrollingMenu, m_param, 0x1d08)
LR2_BC_AT(cScrollingMenu, m_numTierIcons, 0x1d8c)
LR2_BC_AT(cScrollingMenu, m_poolA, 0x1d90)
LR2_BC_AT(cScrollingMenu, m_f1e5c, 0x1e5c)
LR2_BC_AT(cScrollingMenu, m_numCarDisplays, 0x1e80)
LR2_BC_AT(cScrollingMenu, m_numTexts, 0x1ea8)
LR2_BC_AT(cScrollingMenu, m_arrows, 0x1eac)
LR2_BC_AT(cScrollingMenu, m_camera, 0x1ec0)
LR2_BC_AT(cScrollingMenu, m_curTier, 0x1ecc)
LR2_BC_AT(cScrollingMenu, m_moveSpeed, 0x1ee0)
LR2_BC_AT(cScrollingMenu, m_text, 0x1eec)
LR2_BC_AT(cScrollingMenu, m_bank, 0x1ef8)
LR2_BC_AT(cScrollingMenu, m_iconsHidden, 0x2308)
#undef LR2_BC_AT

#endif // LR2_BUILDERCOMMON_H
