// Menu.cpp, OBJECT-SIDE HEAD — cMenuManager's ctor / destructor / ??_G / InitialiseObject /
// ShutDownObject / GetObjectSize (OG 0x0041c310..0x0041c4d0). PS2 twin Menu.cpp / cMenuManager.
// Backend base.
//
// MOVED HERE FROM src/bonusgame/BonusgameAI.cpp AT t1233, WITH THE CLASS RENAMED. The bodies were
// reconstructed as cBonusAIObject and four of them were byte-DONE with green goldens; they are
// cMenuManager's. include/MenuCtor.h carries the three anchors that settle it — the other class's
// vtable does not point at any of them (only GetObjectSize is genuinely shared, an ICF fold of two
// classes that both measure 0x2b4), an eight-long order-preserving run against LR2.MAP's Menu.cpp
// .text order, and the field layout.
//
// ⛔ A GREEN GOLDEN COULD NOT SEE THIS. The codegen was right the whole time; only the class on it
// was wrong (t539: a golden validates the COMPOSITION of your names, not any one of them).
//
// WHY A SECOND FILE FOR ONE COMPILAND: src/menu/Menu.cpp declares a flat, non-polymorphic TU-local
// `struct cMenuManager`, and making it polymorphic to host these five virtual bodies would move
// every offset in that 1991-line file. Same split convention as FoyerCtor.cpp / NPCTextCtor.cpp /
// RaceControlCtor.cpp / WeaponsManagerCtor.cpp / LayerManagerCtor.cpp — and these five are the HEAD
// of Menu.cpp's .obj, so the split is at the right end.

#include "MenuCtor.h"
#include "Overlay.h"   // sTextStringProps + cOverlayManager::GetTextString (0x004b3470) + cTextString

// cMenuManager::cMenuManager(sInitMenuManager*)  (OG 0x0041c310, 0xd6; PS2 @0x00296580, 0x124) -- cObject base
// with eObjType(9), every menu-state field to its idle default (no menu, nothing pending, all 3 players'
// worth of active-player bits = 3, highlight -1), then the 14 owned text strings and 18 item slots cleared.
cMenuManager::cMenuManager(sInitMenuManager *init)
    : cObject(9, init, 0), m_depth(0), m_currentMenu(-1), m_nextMenu(-1), m_selection(0),
      m_fadePhase(0), m_pendingAction(0), m_unk1dc(0), m_controlFlags(0), m_canCancel(0), m_unk1ec(0),
      m_saveLoadState(0), m_yesNoActive(0), m_yesNo(0), m_lastYesNoResult(0), m_unk214(-1), m_activePlayers(3),
      m_nextActivePlayers(0), m_cursor(-1.0f, -1.0f), m_highlight(-1), m_numMenuOptions(0),
      m_overlay(0), m_moreLines(0), m_moreDisabled(), m_hasNewBounds(0)
{
    m_yesNoDirty = 0;   // the port: unset in retail
    int i;
    for (i = 0; i < 14; i++)
        m_text[i] = 0;
    for (i = 0; i < 18; i++)
        m_items[i] = 0;
}

// cMenuManager::~cMenuManager()  (OG 0x0041c420; PS2 __dt__12cMenuManagerFv @0x002966b0, 0x60) -- trivial:
// reinstate this class's vtable then chain to the cObject base dtor (tail call). The scalar deleting
// destructor ??_G (slot 0, 0x0041c400) wraps it.
cMenuManager::~cMenuManager()
{
}

// cMenuManager::ShutDownObject()  (slot 7; OG 0x0041c4d0; PS2 ShutDownObject__12cMenuManagerFv @0x002967e0,
// 0x5c) -- release the 14 owned text-string handles at handles[] (+0x230), highest index first, then run
// the cObject base teardown.
void cMenuManager::ShutDownObject()   // = ShutDownObject (cObject vtable slot 7)
{
    m_preparing->Free();                // port
    for (int i = 13; i >= 0; i--)
        handles[i]->Free();
    cObject::ShutDownObject();
}


// The overlay/text-string manager is an OBJECT AT 0x00655228, not a pointer to one -- the OG sets the
// receiver with `mov ecx,0x655228` (the immediate itself). Declared locally, as BuilderCommon.h /
// DemoMode.h / MenuItems.h each do.

// cMenuManager::InitialiseObject()  (slot 4; OG 0x0041c430, 0x94; PS2 InitialiseObject__12cMenuManagerFv
// @0x00296710, 0xc8) -- run the cObject base init, build one sTextStringProps on the stack, and fill all 14
// owned handles at +0x230 with text strings created from it.
//
// SIZE 0x94 CONFIRMED: `ret` at 0x0041c4c3, twelve `90` bytes, ShutDownObject at 0x0041c4d0.
//
// The props are the inline sTextStringProps defaults plus font and layer (font = 0 is stored after the
// default block, so it is a statement of its own here).
//
// ⭐ AND FOURTEEN TEXT STRINGS IS ITSELF EVIDENCE OF THE CLASS: src/menu/Menu.cpp's own view names five
// text lines at +0x254 and an overlay at +0x268. A bonus-game AI chaser owning fourteen text strings was
// the tell nobody read.
void cMenuManager::InitialiseObject()   // = InitialiseObject (cObject vtable slot 4)
{
    cObject::InitialiseObject();

    sTextStringProps props;
    props.font = 0;
    props.layer = 9;

    for (int i = 0; i < 14; i++)
        handles[i] = gOverlayManager.GetTextString(props, -1);
    props.position = sPoint(0.97f, 0.88f);          // port
    props.styleFlags = 2 | 8;                       // at the right end, with `scale`
    props.scale = 0.6f;
    m_preparing = gOverlayManager.GetTextString(props, -1);
    m_preparedPercent = 100;
}
