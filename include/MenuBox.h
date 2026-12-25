#ifndef LR2_MENUBOX_H
#define LR2_MENUBOX_H

// Menu Box.cpp — the front-end menu-box widget (cMenuBox) + its manager (cMenuBoxManager, a fixed bank of
// 6 boxes). PS2 oracle: Menu Box.cpp. PC cluster: cMenuBox ~0x00417d10, cMenuBoxManager ~0x00419410.
// Located via the distinctive cMenuBox allocation size 0x108 (cMenuBoxManager::Initialise news 6 of them).
// Backend base.

#include "Point.h"   // sPoint — GetMenuBoxPosAndSize's four out-params

struct cOverlay;   // pointer-only here (Overlay.h owns it); the 4 overlay banks below

// What a menu box frames, and which way it is growing or shrinking. Types from LR2.MAP (12eMenuBoxMode, 16eMenuBoxFadeMode), values
// from the switches of Begin 0x00417e40 and SetUpShrinkGrow 0x00418a10; value names [inferred].
enum eMenuBoxMode {
    eMenuBoxModeMenu,
    eMenuBoxModeItem,
    eMenuBoxModeYesNo,
    eMenuBoxModeMessage
};

enum eMenuBoxFadeMode {
    eMenuBoxFadeNone,
    eMenuBoxFadeShrinkTab,
    eMenuBoxFadeShrinkBox,
    eMenuBoxFadeGrowBox,
    eMenuBoxFadeGrowTab
};

// cMenuBox — opaque 0x108-byte box widget; ctor + methods declared-only so callers emit clean relocs.
struct cMenuBox {
    // LAYOUT APPLIED 2026-10-17 from the lay2 doc. sizeof == 0x108 CONFIRMED FROM RETAIL:
    // cMenuBoxManager::Initialise 0x00419431 `push 0x108; call 0x004a4190` (operator new), 6x.
    // NO VPTR and no base class -- the ctor stores the INTEGER 6 at +0x00 (0x00417d19) and no cMenuBox
    // method makes an indirect call. PC offsets are IDENTICAL to PS2 for this class (verified insn by
    // insn in Initialise + SetUpShrinkGrow): unlike cTextString, there is NO vptr-placement shift here.
    // Tiles 0x00..0x108 with ZERO padding. Nothing holds a cMenuBox by value (measured), so adding these
    // members changes no allocation size and no stack frame.
    int   overlayLayerForBankA;      // +0x000 int CONFIRMED (ctor 6; Begin 6/7/10), NAME INFERRED
    cOverlay *overlaysA[9];          // +0x004 36 B [CONFIRMED 0x00417d24]
    cOverlay *shadowsA[9];           // +0x028 36 B [CONFIRMED 0x00417d27]
    int   boxMode;                   // +0x04c eMenuBoxMode, -1 = unused [CONFIRMED]
    void *owner;                     // +0x050 typed by +0x04c; POINTEE TODO
    int   fadeMode;                  // +0x054 eMenuBoxFadeMode 0..4 [CONFIRMED]
    sPoint rate;                     // +0x058 shrink/grow rate, NAME INFERRED. sPoint (was rateX/rateY, 17.12.2026):
                                     // PS2 SetUpShrinkGrow 0x319790 does +58/+5c = (a,b); -= (c,d); *= k pairwise, and
                                     // PC Initialise 0x417d40 builds a 9th {0,0} temp for it (sPoint(0,0) assignment).
    float timer;                     // +0x060 [CONFIRMED float]
    int   cachedMenuType;            // +0x064 int CONFIRMED, NAME INFERRED
    int   activeStyle;               // +0x068 -1 = none; 2 pause, 3 viewport/tab, else standard
    int   pendingStyle;              // +0x06c
    sPoint posCur;                   // +0x070 [CONFIRMED]
    sPoint posTarget;                // +0x078 [CONFIRMED]
    sPoint sizeCur;                  // +0x080 [CONFIRMED]
    sPoint sizeTarget;               // +0x088 [CONFIRMED]
    int   intCur;                    // +0x090 exists/int CONFIRMED; MEANING TODO (do not name a
    int   intTarget;                 // +0x094       behaviour from one promotion site)
    cOverlay *overlaysB[9];          // +0x098 36 B [CONFIRMED 0x00417d29]
    cOverlay *shadowsB[9];           // +0x0bc 36 B [CONFIRMED 0x00417d2c]
    int   tabEnabled;                // +0x0e0 [CONFIRMED]
    int   tabEnabledTarget;          // +0x0e4 [CONFIRMED]
    sPoint tabOriginCur;             // +0x0e8 [CONFIRMED]
    sPoint tabOriginTarget;          // +0x0f0 [CONFIRMED]
    sPoint tabSizeCur;               // +0x0f8 x +0x0f8, y +0x0fc [CONFIRMED]
    sPoint tabSizeTarget;            // +0x100 x +0x100, y +0x104 [CONFIRMED]
    // +0x108 == sizeof, exactly the `push 0x108` above.
    cMenuBox();          // 0x00417d10
    void Initialise();   // 0x00417d40
    void ClearMenuBox(); // 0x004189a0
    void GrabOverlays(int a, int b);  // 0x00417fd0 (PS2 GrabOverlays__8cMenuBoxFii) -- lazily create the two overlay banks
    void ReturnOverlays();  // 0x004181c0 [DONE base]
    // REFUTED 2026-10-17 (docs/evidence/_audit/layout-cmenubox-ctextstring-lay2-2026-10-17.md, HEADLINE):
    // this line used to say the two 9-slot overlay banks sit "@+0x24/+0xb8". They do NOT. +0x24 and +0xb8
    // are the LAST SLOT of each primary bank, i.e. the DESCENDING WALK START inside ReturnOverlays, not a
    // base. Retail: 0x004181cb `lea ESI,[EBP+0xb8]` then frees [ESI+0x24] and [ESI], `sub ESI,4`, 9x; the
    // second loop 0x004181f5 `lea ESI,[EBP+0x24]` has the same shape. The real bank BASES are
    // +0x04 / +0x28 / +0x98 / +0xbc, proven by the ctor's own zeroing loop (0x00417d24/-0x24, 0x00417d27,
    // 0x00417d29/+0x70, 0x00417d2c/+0x94, 9 iterations, EDX += 4) and matched by the PS2 twins
    // (ctor 0x00318970, ReturnOverlays 0x00318E70 -> +4/+0x28 and +0x98/+0xbc; LR2.MAP:18185/18186).
    // src/menu_box/MenuBox.cpp:15-16 carries the SUPPORTED offsets. The same +0xb8 artifact is also in
    // the ledger row for ReturnOverlays (status.json:6581) -- reported, not edited.
    void ShutDown();     // 0x00417e30 [DONE base — tail-call to ReturnOverlays]
    // NAME ATTESTED 2026-07-29 (was the placeholder `Fn417e40`): the PS2 twin of
    // cMenuBoxManager::Update (0x0031a4e0) calls Begin__8cMenuBoxF12eMenuBoxModePv here.
    void Begin(eMenuBoxMode mode, void *arg);  // 0x00417e40  (PS2 cMenuBox::Begin(eMenuBoxMode, void*))
    void Update(float dt);            // 0x00418280  (PS2 cMenuBox::Update(float))
    void SetUpMenuBoxOverlays(int style, const sPoint &centre, const sPoint &size, int tab);   // 0x00418ba0 (PS2 0x003199a0)
    void SetUpShrinkGrow(eMenuBoxFadeMode mode);   // 0x00418a10  (PS2 cMenuBox::SetUpShrinkGrow(eMenuBoxFadeMode))
    int  GetNextMenuType(int &type, int &arg);   // 0x00418fd0  (PS2 GetNextMenuType__8cMenuBoxFRiRi 0x00319df0)
                                                 // returns the next menu type: Update 0x004182a3 compares eax with +0x64
    void End();          // 0x00418260 (LR2.MAP; PS2 inlines it) +0x4c=-1, +0x54=0, tail-call ClearMenuBox
    void Fade();         // 0x00418230 (LR2.MAP; PS2 inlines it) guard + SetUpShrinkGrow(1)
    // ATTESTED 2026-08-08 from the PS2 twin of Begin (0x00318a30), which names both callees outright.
    void SetClipWindow();  // 0x004187f0 (PS2 cMenuBox::SetClipWindow() @0x00319520) [declared-only] 0x196
                           // Attested by the twin's tail: Begin ends GrabOverlays(...) then SetClipWindow(),
                           // exactly as the PC ends CALL 0x00417fd0 then CALL 0x004187f0. NOT corroborated
                           // by size -- ClearMenuBox (0x004189a0) sits between this and SetUpShrinkGrow, so
                           // the PC body is 0x196 (406B), not the 544 a next-rowed-address guess would give.
    // The five out-params are filled from the style index; Begin passes its own +0x78/+0x88/+0xf0/+0x100
    // sPoint fields and its +0x94 int. PS2 GetMenuBoxPosAndSize__8cMenuBoxFiR6sPointR6sPointR6sPointR6sPointRi.
    int  GetMenuBoxPosAndSize(int style, sPoint &pos, sPoint &size, sPoint &pos2, sPoint &size2,
                              int &out);   // 0x00419090 [declared-only]
};

// g_menuManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// The global singleton (*0x00554488) that acquires/releases the manager's +0x1c handle (adjacent methods).
#include "OverlayTextures.h"   // cOverlayTextureManager + g_overlayTexMgr @0x00554488

void operator delete(void *p);   // 0x004a41b0

// Which set of menu box textures is loaded. Type from LR2.MAP (8eMBMMode), values from LoadMenuBoxTextures 0x004360d0; value names [inferred].
enum eMBMMode {
    eMBMModeNone,
    eMBMModeFrontEnd,
    eMBMModePause
};

// cMenuBoxManager — owns a fixed array of 6 cMenuBox*, plus a few scalar state fields.
struct cMenuBoxManager {
    cMenuBox *m_boxes[6];   // +0x00
    int       m_field18;    // +0x18
    int       m_field1c;    // +0x1c
    int       m_field20;    // +0x20
    int       m_field24;    // +0x24

    cMenuBoxManager();      // 0x004a2170 [declared-only]: clears m_boxes, ICF-folded with String24::String24()
    ~cMenuBoxManager();     // 0x00479030 [declared-only]: empty, ICF-folded (cSecondaryManager::ShutDownObject 0x004275c1)
    void Initialise();      // 0x00419410
    void ShutDown();        // 0x00419470
    void Begin(eMBMMode mode);   // 0x004194c0
    void End();             // 0x004194f0
    void SwitchOnOff(int on);  // 0x00419680
    void Update(float dt);     // 0x00419520  (PS2 cMenuBoxManager::Update(float) 0x0031a4e0)
};

// The secondary manager; Update reads the object at its +0x8c.
#include "Secondaries.h"   // cSecondaryManager + g_secondaryManager @0x00554470

#endif // LR2_MENUBOX_H
