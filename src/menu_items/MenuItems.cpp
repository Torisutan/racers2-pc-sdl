// MenuItems.cpp — cMenuItem widget base (PC reconstruction). PS2 oracle: Menu Items.cpp.
// See include/MenuItems.h for layout/anchors. Backend: base.

#include "MenuItems.h"
#include "MouseControl.h"     // cMouseControl hit-tests + SetCursorActive — cYesNo/cMenuItem mouse methods
#include "EdgeControlData.h"  // sEdgeControlData (cMenuItem::UpdateArrows analog/analogEdge masks)
#include "MathsConstants.h"

// The secondary-controls manager pointer @0x554470; its mouse-control helper lives at +0x7c.
// 0x00554470 is ONE object; the `((char *)g_secondaryManager)` view is kept as a CAST (a cast-only view adds no symbol).
#include "Secondaries.h"   // g_secondaryManager @0x00554470
#include "String24.h"      // 24-byte name buffer + ctor 0x004a2170 -- the sprintf scratch in
#include "MenuCtor.h"      // cMenuManager::m_activePlayers (+0x218)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
                           // cStringSelect::SetText (`sub esp,0x18` IS one String24)

// The CRT sprintf, declared-only (its call is a masked reloc) -- the src/gamecontrol/GameControl.cpp
// precedent. OG 0x00519f9f.
#include <stdio.h>

// fabs as an INTRINSIC (the single x87 fabs opcode, not a CRT call) -- cSlider::FindNearestNotchValue
// wants `d9 e1` inline on the value already in ST(0).
#include <math.h>
#pragma intrinsic(fabs)
// sin/cos as intrinsics -- cDial::SetDotPosition wants the inline `fsin` / `fcos` opcodes.
#pragma intrinsic(sin, cos)

#include "SoundInterface.h"
#include "Menu.h"   // NiceRedColour / NiceBlueColour
// g_menuManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cMenuItem::cMenuItem(int)  (OG 0x004196f0, 0x27 bytes) — zero the item's fields, store the id @+0x10,
// install the vtable @0 (mid-body, after the +0x24 clear, before +0x4/+0x8). Base class -> single vtable.
// The OG store order IS the C++ construction order: MEMBER INITIALIZERS (+0xc..+0x24, declaration order)
// run before the compiler's vptr store, BODY statements (+0x4/+0x8) after it. No hand vptr store.
cMenuItem::cMenuItem(int a)
    : enabled(0), selection(a), f14(0), f1c(0), f20(0), f24(0)
{
    arrows[0] = 0;
    arrows[1] = 0;
}

// cMenuItem::Begin()  (OG 0x00419740, 0x13 bytes) — arm the item: enabled flag @+0xc, clear the
// three transient fields.
void cMenuItem::Begin()
{
    enabled = 1;
    f1c = 0;
    f20 = 0;
    f24 = 0;
}

// cMenuItem::End()  (OG 0x00419760, 0x16 bytes) — retire the item: selection @+0x10 = -1, clear
// enabled + the three transient fields.
void cMenuItem::End()
{
    selection = -1;
    enabled = 0;
    f1c = 0;
    f20 = 0;
    f24 = 0;
}

// cMenuItem::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x00419a00, 0x2c bytes) — forward the
// clip rectangle to the item's two overlays (@+0x4, +0x8), skipping null slots.
void cMenuItem::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cOverlay **p = arrows;
    int i = 0;
    do {
        if (*p != 0)
            (*p)->SetClipWindow(a, b);
        i++;
        p++;
    } while (i < 2);
}

// cMenuItem::UpdateArrows(const sEdgeControlData &, int)  (OG 0x00419940, 0xb8 bytes; PS2 0x002a7e20) -- which way
// the item is to move, -1, 0 or +1: from the direction buttons, else from a mouse click on one of the two arrows.
// `flag` != 0 takes only newly pressed buttons.
int cMenuItem::UpdateArrows(const sEdgeControlData &ec, int flag)
{
    int i;
    for (i = 0; i < 2; i++) {
        if (arrows[i] == 0)
            return 0;
    }

    int result = 0;
    unsigned edge = flag ? ec.analogEdge : ec.analog;
    if (edge & 3) {
        result = (edge & 1) ? -1 : 1;
    } else {
        cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
        if (mouse != 0 && mouse->m_active != 0) {
            int found = 0;
            for (i = 0; i < 2; i++) {
                if (mouse->IsCursorWithinOverlayBounds(arrows[i]) != 0)
                    found = i * 2 - 1;
            }
            if (found != 0) {
                mouse->SetCursorActive(1);
                unsigned buttons = flag ? mouse->m_buttonsPressed : mouse->m_buttons;
                if (buttons & 1)
                    result = found;
            }
        }
    }
    return result;
}

// cMenuItem::Initialise(cFont*) (OG 0x00419720; PS2 0x296d30) and cMenuItem::ShutDown() (OG 0x00479030; PS2
// 0x296de0) are defined INLINE in include/MenuItems.h (2026-12-04): LR2.MAP places both, and Update, in
// Menu.cpp rather than Menu Items.cpp, i.e. out-of-line copies of header inlines. This TU still emits them
// (the cMenuItem vtable is instantiated here), so the rows keep their labels.

// cMenuItem::SetUpArrowOverlays(const sPoint&, float, int, float)  (0x00419780, PS2 0x002a7a70) -- put the left and
// right arrows on both sides of a point. Layer -1 stands for the usual one.
void cMenuItem::SetUpArrowOverlays(const sPoint &p, float halfWidth, int layer, float scale)
{
    if (layer == -1)
        layer = 9;
    halfWidth += 0.03f;

    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    sOverlayProps props;
    props.clip[0] = sPoint(0.0f, 0.0f);
    props.clip[1] = sPoint(1.0f, 1.0f);
    props.flags = 1;
    props.corner[0] = sPoint(0.0f, 0.0f);
    props.corner[1] = sPoint(0.0f, 0.0f);
    sPoint size(scale * 0.029296875f, scale * 0.0494791679f);

    for (int i = 0; i < 2; i++) {
        cOverlay *arrow = gOverlayManager.GetOverlay(props);
        arrows[i] = arrow;
        sPoint position = p;
        if (i == 0)
            position.x -= halfWidth;
        else
            position.x += halfWidth;
        arrow->SetPosition(position);
        arrow->SetSize(size);
        arrow->props.texture = textures->m_tex[0xa8 + i];
        arrow->SetLayer(layer);
        arrow->SetVisibility(1);
    }
}

// cMenuItem::RemoveArrowOverlays()  (OG 0x00419910, 0x24 bytes) — free the item's two arrow overlays
// (@+0x8, @+0x4 walked backward), nulling each slot. Keystone called by every subclass End(). Kept
// out-of-line so the already-blessed End goldens still emit a CALL here, not an inline.
void cMenuItem::RemoveArrowOverlays()
{
    for (int i = 1; i >= 0; i--) {
        if (arrows[i] != 0) {
            arrows[i]->Free();
            arrows[i] = 0;
        }
    }
}

// cSlider::cSlider()  (OG 0x0041a2f0, 0x4b bytes) -- base cMenuItem(-1), then everything empty.
cSlider::cSlider()
    : cMenuItem(-1), m_position(0.0f, 0.0f), f50(0), f54(0), f58(0), f5c(0), f64(0), f68(0)
{
    int i;
    for (i = 0; i < 3; i++)
        texts[i] = 0;
    for (i = 0; i < 4; i++)
        overlay[i] = 0;
}

// cYesNo::cYesNo()  (OG 0x0041b080, 0x37 bytes) -- the cursor starts off the screen, no answer under it.
cYesNo::cYesNo()
    : cMenuItem(-1), m_cursor(-1.0f, -1.0f), m_activeOption(-1)
{
    for (int i = 0; i < 5; i++)
        texts[i] = 0;
}

// cYesNo::~cYesNo()  (OG 0x0041b0c0, 0xb bytes; PS2 __dt__6cYesNoFv 0x002a9a60, out-of-line in Menu Items.cpp)
// -- empty body: the compiler restores vtable 0x0053025c and chains the non-virtual ~cMenuItem 0x00419730.
cYesNo::~cYesNo()
{
}

// cSlider::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x002a8b10), ShutDown() (folded onto 0x00479030; PS2 0x002a8b20)
void cSlider::Initialise(cFont *f)
{
    font = f;
}

void cSlider::ShutDown()
{
}

// cSlider::End()  (OG 0x0041a760, 0x56 bytes) — retire the slider: drop the base arrow overlays, free
// its 3 text strings (from @+0x74 backward) and 4 overlays (from @+0x84 backward), then the base.
void cSlider::End()
{
    cMenuItem::RemoveArrowOverlays();
    for (int i = 2; i >= 0; i--) {
        if (texts[i] != 0) {
            texts[i]->Free();
            texts[i] = 0;
        }
    }
    for (int j = 3; j >= 0; j--) {
        if (overlay[j] != 0) {
            overlay[j]->Free();
            overlay[j] = 0;
        }
    }
    cMenuItem::End();
}

// cSlider::FindMenuItemBounds()  (OG 0x0041aab0, 0xaa bytes) -- extend the item's bounding box to cover
// all seven of the slider's sub-objects. Base-call-then-extend, the family template.
//
// SIZE 0xaa: 6 bytes of leading `90` padding, bare `ret` (no args) at 0x0041ab59, 6 trailing.
// Calls resolved from the OG: 0x00419a30 = cMenuItem::FindMenuItemBounds, 0x004b3f30 =
// cTextString::GetStringBounds, 0x004b2fd0 = cOverlay::GetOverlayBounds.
//
// ONE loop over SEVEN slots from +0x6c stepping 4 -- the 3 text strings then the 4 overlays, exactly the
// layout MenuItems.h records for cSlider. The index is compared against 3 to pick which bounds call to
// make, and empty text strings (word at +4 == 0) are SKIPPED rather than measured. Only the pointer and
// the index are live across the body, which is why the OG needs just ebx/esi/edi.
void cSlider::FindMenuItemBounds()
{
    cMenuItem::FindMenuItemBounds();
    sPoint mn, mx;
    // INDEX INITIALISED FIRST: the OG emits `xor edi,edi` before `lea ebx,[esi+0x6c]`, so the counter
    // must be declared ahead of the walking pointer.
    int i = 0;
    void **slot = subObjects;   // texts[3] then overlay[4], walked as one 7-slot run
    for (; i < 7; i++, slot++) {
        if (i < 3) {
            cTextString *t = (cTextString *)*slot;
            if (t->text[0] == 0)
                continue;
            t->GetStringBounds(mn, mx);
        } else {
            ((cOverlay *)*slot)->GetOverlayBounds(mn, mx);
        }
        if (mn.x < boundsMin.x)
            boundsMin.x = mn.x;
        if (mn.y < boundsMin.y)
            boundsMin.y = mn.y;
        if (mx.x > boundsMax.x)
            boundsMax.x = mx.x;
        if (mx.y > boundsMax.y)
            boundsMax.y = mx.y;
    }
}

// cSlider::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x0041aa50, 0x5a bytes) — clip the base
// item, then the slider's 3 text strings (@+0x6c) and 4 overlays (@+0x78).
void cSlider::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    for (int i = 0; i < 3; i++)
        if (texts[i] != 0)
            texts[i]->SetClipWindow(a, b);
    for (int j = 0; j < 4; j++)
        if (overlay[j] != 0)
            overlay[j]->SetClipWindow(a, b);
}

// cYesNo::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x002a9ac0), ShutDown() (folded onto 0x00479030; PS2 0x002a9ad0)
void cYesNo::Initialise(cFont *f)
{
    font = f;
}

void cYesNo::ShutDown()
{
}

// cYesNo::Begin(int,const sPoint&,int,int,int,int,int,float,int,int)  (OG 0x0041b0d0, 0x440 bytes; PS2 0x2a9ae0)
// -- build the five strings (yes, "/", no and two labels), shrink a label that is wider than maxWidth, colour and
// wobble the current answer, put the labels above the centred yes / no line and the arrows around it.
void cYesNo::Begin(int id, const sPoint &pos, int t3, int t4, int t5, int t6, int t7,
                   float maxWidth, int layerSelect, int t10)
{
    cMenuItem::Begin();
    selection = id;
    f14 = t10;
    m_value = t3;

    sTextStringProps props;
    props.font = font;
    int layer = layerSelect ? 11 : 9;
    props.layer = layer;
    int i;
    for (i = 0; i < 5; i++)
        texts[i] = gOverlayManager.GetTextString(props, -1);

    texts[3]->SetScale(1.0f);
    texts[3]->SetText(t6, 8, 0.0f);
    float labelWidth = texts[3]->cachedWidth;
    if (labelWidth > maxWidth) {
        texts[3]->SetScale(maxWidth / labelWidth);
        texts[3]->SetText(t6, 8, 0.0f);
    }
    texts[4]->SetScale(1.0f);
    texts[4]->SetText(t7, 8, 0.0f);
    labelWidth = texts[4]->cachedWidth;
    if (labelWidth > maxWidth) {
        texts[4]->SetScale(maxWidth / labelWidth);
        texts[4]->SetText(t7, 8, 0.0f);
    }

    if (t5 == -1)
        texts[0]->SetText(2, 0, 0.0f);
    else
        texts[0]->SetText(t5, 0, 0.0f);
    texts[1]->SetText((unsigned char *)"/", 0, 0.0f);
    if (t4 == -1)
        texts[2]->SetText(3, 0, 0.0f);
    else
        texts[2]->SetText(t4, 0, 0.0f);

    cBGRA colour;
    if ((~gTheGameManager.m_menuMgr->m_activePlayers & 1) == 0)
        colour = NiceRedColour;
    else
        colour = NiceBlueColour;
    if (t3 != 0) {
        texts[0]->SetColour(colour);
        texts[2]->SetColour(cBGRA(0xffffffff));
        texts[0]->props.styleFlags = 0x40;
        texts[2]->props.styleFlags = 0;
    } else {
        texts[0]->SetColour(cBGRA(0xffffffff));
        texts[2]->SetColour(colour);
        texts[2]->props.styleFlags = 0x40;
        texts[0]->props.styleFlags = 0;
    }

    float widths[3];
    float total = 0.0f;
    for (i = 0; i < 3; i++) {
        widths[i] = texts[i]->cachedWidth;
        total += widths[i];
    }

    sPoint p = pos;
    if (t6 != -1) {
        texts[3]->SetPosition(p, 9);
        p.y += 0.05f;
    }
    if (t7 != -1) {
        texts[4]->SetPosition(p, 9);
        p.y += 0.05f;
    }
    p.x -= total * 0.5f;
    for (i = 0; i < 3; i++) {
        texts[i]->SetPosition(p, -1);
        p.x += widths[i];
    }

    // The arrows go around the yes / no pair.
    sPoint mn, mx;
    texts[0]->GetStringBounds(mn, mx);
    float left = mn.x;
    texts[2]->GetStringBounds(mn, mx);
    float right = mx.x;
    sPoint centre((left + right) * 0.5f, texts[0]->GetStringHeight() * 0.5f + mn.y);
    SetUpArrowOverlays(centre, centre.x - left, layer, 1.0f);

    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    if (mouse != 0 && mouse->m_active != 0) {
        mouse->GetCursorPosition(m_cursor);
        GetMouseActiveOption(m_activeOption, mouse);
    }
    FindMenuItemBounds();
}

// cYesNo::End()  (OG 0x0041b510, 0x34 bytes) — drop base arrow overlays, free the 5 text strings
// (@+0x5c backward), then the base.
void cYesNo::End()
{
    cMenuItem::RemoveArrowOverlays();
    for (int i = 4; i >= 0; i--) {
        if (texts[i] != 0) {
            texts[i]->Free();
            texts[i] = 0;
        }
    }
    cMenuItem::End();
}

// cYesNo::GetMouseActiveOption(int&, const cMouseControl*)  (OG 0x0041b6f0, 0x49 bytes; PS2 0x2aa3a0) —
// report (via out) which button the mouse cursor overlaps: the "yes" string (@+0x4c) -> 1, the "no" string
// (@+0x54) -> 0, or -1 when neither. Body-confirmed == PS2.
void cYesNo::GetMouseActiveOption(int &out, const cMouseControl *mouse)
{
    out = -1;
    if (mouse->IsCursorWithinStringBounds(texts[0]) != 0) {
        out = 1;
        return;
    }
    if (mouse->IsCursorWithinStringBounds(texts[2]) != 0) {
        out = 0;
    }
}

// cYesNo::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x0041b740, 0x37 bytes) — clip the base
// item, then the 5 text strings (@+0x4c).
void cYesNo::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    for (int i = 0; i < 5; i++)
        if (texts[i] != 0)
            texts[i]->SetClipWindow(a, b);
}

// cOnOff::End()  (OG 0x0041ae40, 0x24 bytes) — drop base arrows, free the single text string (@+0x4c),
// then the base.
void cOnOff::End()
{
    cMenuItem::RemoveArrowOverlays();
    cTextString *&t = m_text;
    if (t != 0) {
        t->Free();
        t = 0;
    }
    cMenuItem::End();
}

// cOnOff::FindMaxOnOffStringBounds(sPoint &, sPoint &)  (OG 0x0041aee0, 0xed bytes) -- the box that holds both
// captions: measure each in turn, then put the current one back.
void cOnOff::FindMaxOnOffStringBounds(sPoint &mn, sPoint &mx)
{
    mn = sPoint(1.0f, 1.0f);
    mx = sPoint(0.0f, 0.0f);
    for (int i = 0; i < 2; i++) {
        sPoint a, b;
        // `test ebx,ebx; sete cl` -- the caption id is (i == 0), so caption 1 is measured first.
        m_text->SetText(i == 0, 1, 0.0f);
        m_text->GetStringBounds(a, b);
        if (a.x < mn.x) mn.x = a.x;
        if (a.y < mn.y) mn.y = a.y;
        if (b.x > mx.x) mx.x = b.x;
        if (b.y > mx.y) mx.y = b.y;
    }
    m_text->SetText(m_state == 0, 1, 0.0f);
}

// cOnOff::FindMenuItemBounds()  (OG 0x0041b000, 0x75 bytes) -- extend the item's bounding box so it
// covers the widest of the on/off strings. Base-call-then-extend, the same shape cOnOff::End and
// cOnOff::SetClipWindow already use.
//
// SIZE 0x75, not the 136-byte gap: 8 bytes of leading `90` padding, and 11 after the `c3` at 0x0041b074.
// Both callees were resolved from the OG and then pinned by ARITY against the oracle: 0x00419a30 takes
// no args and is the only 0-arg unrowed cMenuItem method, and 0x0041aee0 takes the two lea'd 8-byte
// locals and is the only 2-arg unrowed cOnOff method.
//
// Four float compares in the `fcomp` / `fnstsw ax` / `test ah,1` idiom against +0x28..+0x34. The first
// two branch `jz` (store when the local is SMALLER -- the min corner) and the last two `jnz` (store when
// it is not smaller -- the max corner), which is why the comparison flips direction halfway.
void cOnOff::FindMenuItemBounds()
{
    cMenuItem::FindMenuItemBounds();
    sPoint mn, mx;
    FindMaxOnOffStringBounds(mn, mx);
    if (mn.x < boundsMin.x)
        boundsMin.x = mn.x;
    if (mn.y < boundsMin.y)
        boundsMin.y = mn.y;
    if (mx.x > boundsMax.x)
        boundsMax.x = mx.x;
    if (mx.y > boundsMax.y)
        boundsMax.y = mx.y;
}

// cOnOff::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x0041afd0, 0x28 bytes) — clip base + the
// single text string (@+0x4c).
void cOnOff::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    cTextString *t = m_text;
    if (t != 0)
        t->SetClipWindow(a, b);
}

// cOnOff::Update(int &result, const sEdgeControlData &ec)  (OG 0x0041ae70, 0x64 bytes; PS2 0x002a9680)
//   Flip the on/off state on an arrow press: with f14 set any press toggles, otherwise left (-1) selects
//   state 1 and right selects state 0. When the state actually changed, re-caption and report 3.
//   PC reads the selector at +0x14 (PS2 +0x10: the PS2 cMenuItem layout sits 4 bytes lower).
int cOnOff::Update(int &result, const sEdgeControlData &ec)
{
    result = -1;
    int delta = UpdateArrows(ec, 1);
    if (delta == 0)
        return 0;
    int old = m_state;
    // Assign m_state in each arm and re-read it (PS2 shape): a separate local/the delta variable puts the
    // first arm's setne in eax instead of the OG's edx.
    if (f14 != 0)
        m_state = (old != 1);
    else
        m_state = (delta == -1);
    if (m_state != old) {
        m_text->SetText(m_state == 0, 1, 0.0f);
        result = 3;
    }
    return 0;
}

// ---- cDial (ctor 0x00419c80 / vtable 0x00530220 / size 0x70) -------------------------------------
// The dial's sweep, +pi/4 .. -pi/4. Two .rdata floats in the OG (0x005301e8 / 0x005301ec) that are
// loaded and SUBTRACTED at run time (`fld end; fsub start`), i.e. named consts VC6 did not fold.
// Names are role-descriptive; the PS2 build folded them into the literal -1.5708 / 0.7854.
static const float kDialAngleStart = 0.7854f;    // 0x005301e8 (bits 0x3f490ff9 -- NOT pi/4 0x3f490fdb)
static const float kDialAngleEnd   = -0.7854f;   // 0x005301ec (bits 0xbf490ff9)

// The dial's four pictures and its text, measured from the dial's centre.
// SetDotPosition reads [1].y as the dot's orbit radius.
static const sPoint DialOverlayPositions[4] = {    // 0x005611e8
    sPoint(0.0f, 0.0f),
    sPoint(0.0f, -0.0651041642f),
    sPoint(-0.08594f, -0.1149f),
    sPoint(0.08594f, -0.1149f)
};
static const sPoint DialOverlaySizes[4] = {        // 0x00561218
    sPoint(0.25f, 0.333333343f),
    sPoint(0.03125f, 0.0416666679f),
    sPoint(0.0625f, 0.0833333358f),
    sPoint(0.0625f, 0.0833333358f)
};
static const sPoint DialStringPosition(0.0f, 0.127f);    // 0x005611e0

// cDial::cDial()  (OG 0x00419c80, 0x2b bytes; PS2 __ct__5cDialFv 0x002a80f0) -- base cMenuItem(-1), then zero
// the value, step and caption and the four overlays. Shape from the PS2 twin: three plain stores, then an
// INDEX-counted loop over m_overlay (body statements: on PC they follow the compiler's vtable store
// 0x00530220, which is where the OG has them; MSVC unrolls the 4-trip loop into four stores).
cDial::cDial() : cMenuItem(-1)
{
    m_value = 0;
    m_step = 0;
    m_text = 0;
    for (int i = 0; i < 4; i++)
        m_overlay[i] = 0;
}

// cDial::End()  (OG 0x00419fa0, 0x47 bytes; PS2 0x002a8560) -- drop the base arrows, free the caption and
// the four overlays, then the base.
void cDial::End()
{
    cMenuItem::RemoveArrowOverlays();
    if (m_text != 0) {
        m_text->Free();
        m_text = 0;
    }
    for (int i = 0; i < 4; i++) {
        if (m_overlay[i] != 0) {
            m_overlay[i]->Free();
            m_overlay[i] = 0;
        }
    }
    cMenuItem::End();
}

// cDial::SetDotPosition()  (OG 0x0041a0c0, 0x57 bytes; PS2 0x002a8760) -- angle = lerp(start,end,value);
// the dot (overlay[1]) goes to centre + R*(0.75*sin, cos), R = DialOverlayPositions[1].y.
void cDial::SetDotPosition()
{
    float a = (kDialAngleEnd - kDialAngleStart) * m_value + kDialAngleStart;
    sPoint p;
    // Offset first, centre added after (PS2 order): the OG stores the bare x offset, computes the cos
    // term, then reloads x to add the centre.
    p.x = (float)sin(a) * DialOverlayPositions[1].y * 0.75f;
    p.y = (float)cos(a) * DialOverlayPositions[1].y;
    p.x += m_centre.x;
    p.y += m_centre.y;
    m_overlay[1]->SetPosition(p);
}

// cDial::FindMenuItemBounds()  (OG 0x0041a170, 0x142 bytes) -- extend the item's box by the caption and the
// four overlays.
void cDial::FindMenuItemBounds()
{
    cMenuItem::FindMenuItemBounds();

    // (width, height) size pair, as in cNumberSelect::FindMenuItemBounds. [inferred]
    sPoint mn = m_text->props.position;
    sPoint sz;
    sz.x = m_text->cachedWidth;
    sPoint mx = mn;
    mx.x += sz.x;
    sz.y = m_text->GetStringHeight();
    mx.y += sz.y;

    if (mn.x < boundsMin.x)
        boundsMin.x = mn.x;
    if (mn.y < boundsMin.y)
        boundsMin.y = mn.y;
    if (mx.x > boundsMax.x)
        boundsMax.x = mx.x;
    if (mx.y > boundsMax.y)
        boundsMax.y = mx.y;

    for (int i = 0; i < 4; i++) {
        sPoint size;
        sPoint topLeft = m_overlay[i]->props.corner[0];
        m_overlay[i]->GetSize(size);
        sPoint bottomRight = topLeft;
        bottomRight += size;
        if (topLeft.x < boundsMin.x)
            boundsMin.x = topLeft.x;
        if (topLeft.y < boundsMin.y)
            boundsMin.y = topLeft.y;
        if (bottomRight.x > boundsMax.x)
            boundsMax.x = bottomRight.x;
        if (bottomRight.y > boundsMax.y)
            boundsMax.y = bottomRight.y;
    }
}

// cDial::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x0041a120, 0x45 bytes; PS2 0x002a8820) -- clip
// the base, the caption and the four overlays.
void cDial::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    if (m_text != 0)
        m_text->SetClipWindow(a, b);
    for (int i = 0; i < 4; i++)
        if (m_overlay[i] != 0)
            m_overlay[i]->SetClipWindow(a, b);
}

// cNumberSelect::End()  (OG 0x0041ba00, 0x24 bytes) — free the single text string (@+0x58).
void cNumberSelect::End()
{
    cMenuItem::RemoveArrowOverlays();
    cTextString *&t = m_text;
    if (t != 0) {
        t->Free();
        t = 0;
    }
    cMenuItem::End();
}

// cNumberSelect::Update(int &result, const sEdgeControlData &ec)  (OG 0x0041ba30, 0x7f bytes)
//   Step the selected number by the arrow input, wrapping or clamping at the bounds, and refresh the
//   displayed text only when the value actually changed.
//
// SIZE 0x7f, not the 140-byte gap: 12 bytes of `90` padding precede it and one follows the `c2 08 00`.
// cNumberSelect::ConvertValueToText()  (OG 0x0041b840, 0x53 bytes) -- render the current value at +0x50 as a
// NUL-terminated decimal string into the small char buffer at +0x54, for Update to hand to SetText.
//
// SIZE 0x53 TWO-SIDED: 0x0041b840 .. 0x0041b893, two `ret` exits (0x0041b863 and 0x0041b892), then `90`
// padding. BARE `ret` with ecx live = NULLARY __thiscall, matching the header's declaration.
//
// NAME: LR2.MAP `ConvertValueToText__13cNumberSelectFv` (Menu Items.cpp, address-less block: the PS2
// inlines it, the PC outlines it).
//
// **+0x54 IS THE TEXT BUFFER, AND THAT IS CORROBORATED FROM THE OTHER SIDE**: the already-written
// cNumberSelect::Update calls this and then passes `(unsigned char *)m_buf` straight to
// cTextString::SetText. The buffer runs +0x54..+0x57, immediately before the cTextString at +0x58.
//
// Statement shape from the PS2 inlined copies (FindMenuItemBounds__13cNumberSelectFv 0x2aaa70, twice):
// `v % 10` computed once before the test; the high arm writes buf[0] (tens), buf[1], buf[2] in order.
// The ones digit is an int local (the OG copies it with a 32-bit `mov ebx,edx`). No three-digit path.
void cNumberSelect::ConvertValueToText()
{
    int  v = m_value;
    int  c = v % 10;
    if (v < 10) {
        m_buf[0] = (char)(c + '0');
        m_buf[1] = 0;
    } else {
        m_buf[0] = (char)(v / 10 % 10) + '0';
        m_buf[1] = (char)(c + '0');
        m_buf[2] = 0;
    }
}

// Both early exits (the `jz` after UpdateArrows and the unchanged-value `jz`) converge on the SAME
// `pop esi`, which is why `result = 3` sits INSIDE the changed branch rather than after it.
//
// Call targets resolved from the OG, not guessed: 0x00419940 = cMenuItem::UpdateArrows(ec, 1), and
// 0x004b3b70 = the cTextString::SetText(unsigned char*, int, float) ASCII overload. The third,
// 0x0041b840, is cNumberSelect::ConvertValueToText (LR2.MAP).
//
// Statement shape from the PS2 twin (0x002aa890): past either limit the value wraps to the other one when f14 is
// set, else it stays at the limit it passed.
int cNumberSelect::Update(int &result, const sEdgeControlData &ec)
{
    result = -1;
    int delta = UpdateArrows(ec, 1);
    if (delta != 0) {
        int oldValue = m_value;
        m_value += delta;
        if (m_value < m_lo) {
            if (f14)
                m_value = m_hi;
            else
                m_value = m_lo;
        } else if (m_value > m_hi) {
            if (f14)
                m_value = m_lo;
            else
                m_value = m_hi;
        }
        if (m_value != oldValue) {
            ConvertValueToText();
            m_text->SetText((unsigned char *)m_buf, 1, 0.0f);
            result = 3;
        }
    }
    return 0;
}

// cNumberSelect::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x0041bab0, 0x28 bytes) — clip base +
// the single text string (@+0x58).
void cNumberSelect::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    cTextString *t = m_text;
    if (t != 0)
        t->SetClipWindow(a, b);
}

// cStringSelect::SetText(int index)  (OG 0x0041bbc0, 0x5d bytes) — push the selected entry into
// the widget's single cTextString: set it from the entry's text id, and when that entry also carries a
// numeric value (>= 0) sprintf the number on as a suffix.
//
// SIZE 0x5d TWO-SIDED: 0x0041bbc0 .. 0x0041bc1d, `ret 4` at 0x0041bc1a, then three `90` to Begin at
// 0x0041bc20. `ret 4` = one pushed argument under __thiscall (`mov esi,ecx`).
//
// NAME: LR2.MAP `SetText__13cStringSelectFi` (Menu Items.cpp, address-less block -- the only
// one-int-arg cStringSelect method in the map; the PS2 inlines it, the PC outlines it).
//
// **NO LAYOUT IS GUESSED HERE -- every offset is already attested on cStringSelect::Begin's row**: text
// ids @+0x48, per-entry numeric values @+0x70 (-1 = none), entry count @+0x98, selected index @+0x9c,
// the cTextString @+0xa0. The body indexes the first two by the argument and reads the fifth twice.
//
// **THE cTextString POINTER AT +0xa0 IS RE-READ, NOT HOISTED**: the OG loads `[esi+0xa0]` into ecx once
// for SetText and AGAIN after the sprintf for CatText. Read where the OG re-reads (34e and on).
//
// `sub esp,0x18` is the whole local map and 0x18 is exactly sizeof(String24) -- the scratch buffer is
// one String24, constructed INSIDE the guarded arm (its ctor 0x004a2170 is called after the `jl`).
// The format string at 0x0053ecd0 is "%d", read from the bytes.
void cStringSelect::SetText(int index)
{
    m_text
        ->SetText(m_textIds[index], 0xd, 0.0f);

    int value = m_values[index];
    if (value >= 0) {
        String24 buf;
        sprintf(buf.d, "%d", value);
        m_text->CatText((unsigned char *)buf.d, 1);
    }
}

// cStringSelect::End()  (OG 0x0041be00, 0x2a bytes; PS2 0x002aaf00) — free the single text string
// (@+0xa0). Identical to the cNumberSelect twin; +0xa0 needs a disp32, so each of the two accesses
// costs 3 bytes more than the +0x58 form (0x24 -> 0x2a).
void cStringSelect::End()
{
    cMenuItem::RemoveArrowOverlays();
    cTextString *&t = m_text;
    if (t != 0) {
        t->Free();
        t = 0;
    }
    cMenuItem::End();
}

// cStringSelect::Update(int &, const sEdgeControlData &)  (OG 0x0041be30, 0x8f bytes) -- step the selection, wrapping
// when f14 is set.
int cStringSelect::Update(int &result, const sEdgeControlData &ec)
{
    result = -1;
    int delta = UpdateArrows(ec, 1);
    if (delta != 0) {
        int oldv = m_selected;
        m_selected += delta;
        if (m_selected < 0) {
            if (f14)
                m_selected = m_count - 1;
            else
                m_selected = 0;
        } else {
            int last = m_count - 1;
            if (m_selected > last)
                m_selected = f14 ? 0 : last;
        }
        if (m_selected != oldv) {
            SetText(m_selected);
            result = 3;
        }
    }
    return 0;
}

// cStringSelect::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x0041bec0, 0x2b bytes; PS2
// 0x002ab0c0) — clip base + the single text string (@+0xa0).
void cStringSelect::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    cTextString *t = m_text;
    if (t != 0)
        t->SetClipWindow(a, b);
}

// float pool constants for cSlider::SetMessageText (declared-only; masked-reloc memory loads).
// SliderSize -- the slider's notch size, DEFINED here (it used to be a declared-only
// `extern float g_slider56120c` naming only the +4 half).
//
// ORACLE: LR2.MAP names it outright -- "SliderSize (object,local) found in Menu Items.cpp" and
// "0038B2D8 00000008 .rodata SliderSize (Menu Items.cpp)". So the NAME, the OWNING FILE and the
// SIZE (8 bytes = two floats) are all attested, not inferred. PS2 puts it in .rodata; the PC build
// initialises it at load time instead, which is why 0x0041a2d0 exists.
//
// The initialiser is `1.0f/32.0f, 1.0f/24.0f` -- both divisions fold to the exact stored immediates
// (0x3d000000 and 0x3d2aaaab), but a float division is not a constant-expression to VC6, so the
// object gets a dynamic initialiser that stores the two folded values. That is the whole reason a
// POD `sPoint` with literal-looking values needs an initialiser function at all.
static const sPoint SliderSize(1.0f / 32.0f, 1.0f / 24.0f);   // 0x00561208 (.x) / 0x0056120c (.y)
static const float SliderEndWidth = 0.009765625f;   // 0x005301f0  [inferred] each end picture of the track
static const float SliderTextScale = 0.35f;   // 0x005301f4
static const float SliderTextOffset = 0.0f;   // 0x005301f8
static const float SliderMoveTime = 2.0f;           // 0x005301fc  [inferred] Updates the knob needs for one notch

// cSlider::SetMessageText()  (OG 0x0041ac50, 0x7e bytes; PS2 0x002a92b0) -- when the slider owns a text-
// element array (@+0x68), pick the notch nearest the current value (@+0x54) via FindNearestNotchValue,
// set that element's text on the message string (@+0x74), scale it, and
// re-anchor it to (@+0x48, @+0x4c + SliderSize.y*0.5). Body-confirmed == PS2 SetMessageText.
//   [2026-09-02 tick 215] The callee was named FindClosestNotch here, and the out-param was spelled
//   `char out[4]`. Both wrong: the oracle name is FindNearestNotchValue and the parameter is a float&.
//   `char[4]` decayed to the declared `void *` and pushed the same address, so this function stayed
//   byte-identical while carrying an invented name and a wrong type -- the call reloc is masked.
void cSlider::SetMessageText()
{
    if (f68 != 0) {
        float out;
        int idx = FindNearestNotchValue(f54, out);
        texts[2]->SetText((unsigned char *)f68[idx].d, 1, 0);
        texts[2]->SetScale(SliderTextScale);
        sPoint p = m_position;
        p.y += SliderSize.y * 0.5f + SliderTextOffset;   // ORDER LOAD-BEARING: VC6 emits FLD <right> / FMUL <left>; the OG fld's SliderSize.y (0x0056120c) and fmuls g_half52f408 (0x0052f408)
        texts[2]->SetPosition(p, -1);
    }
}


// The two pool constants the notch walk runs between. Both are MEMORY operands in the OG (`fld` from
// 0x0052f2f0, `fcom` against 0x00530258), which per the src/ai/AISystem.cpp precedent means the source
// names extern const floats rather than writing literals.
                               // returns it as a MEMORY operand, not an immediate; sibling 0x0041a810
                               // spells the same value as an immediate)

// cSlider::FindNearestNotchValue(float, float&)  (OG 0x0041abf0, 0x55 bytes; PS2 0x002a91d0) -- walk the
// notch positions from 0.0 upwards in steps of the notch step (@+0x58) while the position stays <= 1.001,
// and keep the one whose distance from the target is smallest. Returns that notch's INDEX and writes its
// VALUE through the reference. The initial best distance is 1000.0f, larger than any distance the walk can
// produce, so the first notch always wins the first comparison.
int cSlider::FindNearestNotchValue(float target, float &out)
{
    float v = 0.0f;
    int i = 0;
    int besti = 0;
    out = 0.0f;
    float best = 1000.0f;
    while (v <= 1.001f) {
        float d = (float)fabs(v - target);
        if (d < best) {
            besti = i;
            out = v;
            best = d;
        }
        v += f58;
        i++;
    }
    return besti;
}


// cSlider::Begin(int, const sPoint &, float, float, String24 *, int, int, float)  (OG 0x0041a340, 0x414 bytes) -- show
// the slider: both ends, the track between them and the knob, a text on either side, the message text and the arrows.
void cSlider::Begin(int id, const sPoint &pos, float value, float step, String24 *messages, int leftText, int rightText, float width)
{
    cMenuItem::Begin();
    selection = id;
    f54 = value;
    f58 = step;
    f50 = width;
    m_position = pos;
    m_position.x += width * 0.5f;
    m_position.y += SliderSize.y * 0.5f;
    f5c = value;
    f60 = 1.0f / SliderMoveTime * step;
    f64 = 0;
    f68 = messages;

    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    sOverlayProps props;
    props.flags = 1;
    int i;
    for (i = 0; i < 4; i++) {
        overlay[i] = gOverlayManager.GetOverlay(props);
        overlay[i]->SetTexture(textures->m_tex[0xab + i]);
        overlay[i]->SetLayer(9 + (i == 3));
        overlay[i]->SetVisibility(1);
    }

    overlay[1]->SetPosition(m_position);
    sPoint position = m_position;
    position.x -= (f50 - SliderEndWidth) * 0.5f;
    overlay[0]->SetPosition(position);
    position.x += f50 - SliderEndWidth;
    overlay[2]->SetPosition(position);
    overlay[3]->SetPosition(position);
    sPoint size(f50 - SliderEndWidth * 2.0f, SliderSize.y);
    overlay[1]->SetSize(size);
    size.x = SliderEndWidth;
    overlay[0]->SetSize(size);
    overlay[2]->SetSize(size);
    overlay[3]->SetSize(SliderSize);
    SetSliderPosition();

    sTextStringProps textProps;
    textProps.font = font;
    textProps.layer = 9;
    for (i = 0; i < 3; i++)
        texts[i] = gOverlayManager.GetTextString(textProps, -1);
    texts[0]->SetText(leftText, 0, 0.0f);
    texts[0]->SetScale(SliderTextScale);
    sPoint textPosition = m_position;
    textPosition.y += SliderSize.y * 0.5f + SliderTextOffset;
    textPosition.x -= f50 * 0.5f;
    texts[0]->SetPosition(textPosition, -1);
    texts[1]->SetText(rightText, 2, 0.0f);
    texts[1]->SetScale(SliderTextScale);
    textPosition.x += f50;
    texts[1]->SetPosition(textPosition, -1);
    SetMessageText();

    float halfWidth = (f50 * 0.5f);   // brackets known only from the bytes
    sPoint arrows = m_position;
    SetUpArrowOverlays(arrows, halfWidth, -1, 1.0f);
    FindMenuItemBounds();
}

// cSlider::SetSliderPosition()  (OG 0x0041a7c0, 0x41 bytes; 18 insns, ZERO branches, bare `ret`) -- put the
// knob overlay where the current value says it belongs: x = (SPAN @+0x50 - SliderSize.x) * (VALUE @+0x5c -
// 0.5) + anchor x @+0x48, y = anchor @+0x4c copied verbatim, handed to overlay[3] (@+0x84)->SetPosition.
// NAME: LR2.MAP:10396 `SetSliderPosition__7cSliderFv (Menu Items.cpp)` is ADDRESSLESS in the oracle, so the
// row keeps ps2_addr empty BY DESIGN. Called from cSlider::Begin 0x0041a5d3 once and cSlider::Update
// 0x0041a9d1/0x0041aa01/0x0041aa31 three times -- setup then every change. Not a vtable slot.
//   SHAPES the bytes force (all measured, evidence-0041a7c0-SetSliderPosition-2026-10-16.md s.3/s.8):
//   * p.x is RE-READ from its own stack slot (`fadd dword ptr [esp]`), so the source adds `+ p.x` and NOT
//     `+ f48` -- the latter makes VC6 emit `fadd dword ptr [ecx+48h]`, a strict-skeleton byte failure.
//   * both halves of the point land as dword copies (VC6 folds an address-taken float copy to mov/mov --
//     the byte-DONE SetMessageText 0x0041ac50 golden shows the same fold at [esi+72h]/[esi+76h]).
//   * the @+0x50 factor must be computed FIRST (the OG fld/fsub pair at 0x0041a7c2 comes before the
//     @+0x5c pair). MEASURED on this box: VC6 /O2 evaluates the RIGHT operand of `*` first, so the
//     @+0x5c factor is written LEFTMOST to get the OG's emission order. Commutative, bit-identical.
void cSlider::SetSliderPosition()
{
    sPoint p = m_position;
    p.x = (f5c - 0.5f) * (f50 - SliderSize.x) + p.x;
    overlay[3]->SetPosition(p);
}

// cSlider::FindMouseSliderVal()  (OG 0x0041ab60, 0x82 bytes; 41 insns, 2 jcc, THREE exits, each with its
// own `add esp,10h; ret`; returns a FLOAT) -- which fraction of the slider's span the cursor sits at.
// PS2 FindMouseSliderVal__7cSliderFv 0x002A9130 (LR2.MAP:16712) agrees field for field. Private helper:
// its only two callers are 0x0041a8b5 and 0x0041a8f5, both inside cSlider::Update.
//   NO null guard on the mouse pointer: PC retail dereferences [[g_secondaryManager]+0x7c] directly here,
//   unlike sibling 0x0041a810 which checks both the pointer and its first dword. PC retail wins -- adding a
//   defensive check would change the control flow. 0x00424130 cMouseControl::GetCursorPosition is a
//   PRE-EXISTING link gap (IDENTIFIED, no body in src; already called from two byte-DONE bodies in
//   src/mousecontrol/MouseControl.cpp); this row neither creates nor fixes that.
//   SHAPES the bytes force (evidence-0041ab60-FindMouseSliderVal-2026-10-16.md s.3/s.8):
//   * the span is DUPLICATED on the x87 stack (`fld st(0)`), so `span` is computed once and reused;
//   FLOOR (MEASURED 2026-10-16, 39/41 insns, skeleton 95.1, register-normalized 95.1, CONTROL FLOW 100):
//   the ONE residual pair is the shape of that multiply. OG: `fld st(0); fmul dword ptr [g_half52f408]`
//   (duplicate the stack temp, fold the constant). Ours: `fld dword ptr [g_half52f408]; fmul st,st(1)`
//   (load the constant, multiply by the temp). Same operands, same result, same stack afterwards -- an
//   x87 OPERAND-SELECTION choice, not logic. It is INVARIANT under 15 source spellings (either operand
//   order, a hoisted product local, a const float alias, redundant (float) casts, split `lo`/`hi`
//   statements) and under ALL SIX backends (sp5/base/pack/pack5/rtm AND the mixed sp5fe-pack, which stays
//   diverged) -- so by the mixed-backend test the divergence is in the C1 front-end's tree, not c2:
//   source-shaping cannot fix it. Class: `x87-operandsel`. NO golden blessed (bless needs 100).
//   A literal `0.5f` instead of the extern was NOT tried as a fix: it would mint a second .rdata slot for
//   0.5 instead of citing the existing home g_half52f408 (0x0052f408), which is forbidden.
//   * `min` is stored-and-kept (`fst [esp]`), `max = min + span` (`fadd st,st(1)`), and the then-dead `span`
//     local dies with a whole `fstp st(0)` instruction;
//   * the divide uses the RECOMPUTED denominator (hi - lo), read back from both slots -- not `span`;
//   * three `return` statements (three epilogues), not one result local with a single exit.
float cSlider::FindMouseSliderVal()
{
    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    sPoint cursor;
    mouse->GetCursorPosition(cursor);
    float span = f50 - SliderSize.x;
    float lo = m_position.x - span * 0.5f;
    float hi = lo + span;
    if (cursor.x <= lo)
        return 0.0f;
    if (cursor.x >= hi)
        return 1.0f;
    return (cursor.x - lo) / (hi - lo);
}



// cMenuItem::~cMenuItem()  (OG FUN_00419730, 7 bytes) -- the base destructor is just the vtable restore:
// store cMenuItem's own vtable (0x00530200) at +0 and return. Subclass destructors chain here after
// restoring their own vtable.
//
// OUT OF LINE: this is CALLED (cStringSelect/cNumberSelect teardown chains to it),
// and an inline body would be inlined at those sites, deleting the call the OG makes -- the iter-49 lesson.
cMenuItem::~cMenuItem()
{
}

// cStringSelect::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x002aac50), ShutDown() (folded onto 0x00479030; PS2 0x002aac60)
void cStringSelect::Initialise(cFont *f)
{
    font = f;
}

void cStringSelect::ShutDown()
{
}
// cStringSelect::Begin(...)  (OG 0x0041bc20, 0x1d4; PS2 Begin__13cStringSelectFiRC6sPointPiiiPiiffi
// @0x2aac70) -- arm a string-select widget: copy the caller's entry table in, build its cTextString, place
// it, and (for multi-entry widgets) put the up/down arrows either side.
//
// The PC build is materially simpler than the twin here: the twin INLINES "set the text, and if this entry
// has a value >= 0 sprintf it on as a suffix", while the PC OUTLINES that whole block into
// cStringSelect::SetText 0x0041bbc0 -- so this function contains no sprintf at all.
void cStringSelect::Begin(int a, const sPoint &pos, int *texts, int count, int b, int *values,
                          int centred, float c, float d, int e)
{
    cMenuItem::Begin();
    selection = a;
    f14 = e;
    m_selected = b;
    m_count = count;
    for (int i = 0; i < m_count; i++) {
        m_textIds[i] = texts[i];
        if (values != 0)
            m_values[i] = values[i];
        else
            m_values[i] = -1;
    }
    m_scale = c;
    m_refWidth = d;

    sTextStringProps props;
    props.font = font;
    props.layer = 9;
    m_text = gOverlayManager.GetTextString(props, -1);
    m_text->SetScale(m_scale);
    SetText(m_selected);
    m_text->SetPosition(pos, -1);
    FindMenuItemBounds();

    float width = boundsMax.x - boundsMin.x;
    sPoint p = pos;
    if (centred == 0) {
        p.x += width * 0.5f;
        m_text->SetPosition(p, -1);
    }
    if (m_count > 1) {
        sPoint q = p;
        q.y += m_text->GetStringHeight() * 0.5f;
        SetUpArrowOverlays(q, width * 0.5f, -1, m_scale);
    }
    FindMenuItemBounds();
}

// cNumberSelect::FindMenuItemBounds()  (OG 0x0041bae0, 0xd5 bytes) -- measure the widget at its WIDEST
// possible number, not its current one: save the value at +0x50, force it to the upper bound at +0x4c,
// re-render, measure THAT, then restore and re-render. Base-call-then-extend, the family template.
//
// SIZE 0xd5 re-derived from the bytes: bare `c3` (zero args) at 0x0041bbb4, 11 `90` to 0x0041bbc0.
// Calls resolved from the OG: 0x00419a30 = cMenuItem::FindMenuItemBounds, 0x0041b840 = ConvertValueToText,
// 0x004b3b70 = cTextString::SetText(unsigned char*,int,float), 0x004b3ec0 = GetStringHeight (byte-DONE).
//
// TWO SHAPES THE BYTES DICTATE, both counter-intuitive -- do not "clean up":
//   * the text string at +0x58 is RE-READ at all three use sites (`mov ecx,[esi+0x58]` x3). Caching it
//     in a local is wrong here, even though that is the tidier spelling.
//   * both points are assigned from the position at +0x210 FIRST, and the width at +0x250 is added to
//     mx.x IN PLACE afterwards -- the OG loads x/y once each and stores four times, then reloads mx.x.
// Only +0x54 (the formatted-digits buffer fed to SetText) is hoisted, matching the single `lea edi`.
void cNumberSelect::FindMenuItemBounds()
{
    cMenuItem::FindMenuItemBounds();

    int saved = m_value;
    m_value = m_hi;
    ConvertValueToText();
    unsigned char *buf = m_buf;
    m_text->SetText(buf, 1, 0.0f);

    // (width, height) size pair: same width-in-st(1)-then-popped residue as cYesNo (08.12.2026). [inferred]
    sPoint mn = m_text->props.position;
    sPoint sz;
    sz.x = m_text->cachedWidth;
    sPoint mx = mn;
    mx.x += sz.x;
    sz.y = m_text->GetStringHeight();
    mx.y += sz.y;

    if (mn.x < boundsMin.x)
        boundsMin.x = mn.x;
    if (mn.y < boundsMin.y)
        boundsMin.y = mn.y;
    if (mx.x > boundsMax.x)
        boundsMax.x = mx.x;
    if (mx.y > boundsMax.y)
        boundsMax.y = mx.y;

    m_value = saved;
    ConvertValueToText();
    m_text->SetText(buf, 1, 0.0f);
}

// cMenuItem::FindMenuItemBounds()  (OG 0x00419a30, 0x133 bytes) -- the FAMILY BASE: reset the item's two
// bounding boxes to inverted extremes, then widen the first one over the item's own two overlays.
//
// **SIZE 0x133, RE-DERIVED FROM THE BYTES.** tu_gaps reports 264 -- that is the PS2 size. The PC body ends
// on a bare `ret` at 0x00419b62 (`pop edi/esi/ebp/ebx; add esp,0x1c`), followed by 13 bytes of `90`.
//
// ANCHORED: three derived overrides already reconstructed in this file open with a literal
// `cMenuItem::FindMenuItemBounds();` -- cSlider (0x0041aab0, DONE), cOnOff (0x0041b000, DONE) and
// cNumberSelect (0x0041bae0, REIMPLEMENTED). The call site is byte-verified from three directions, and
// arity pins the symbol (it is the only 0-arg unrowed cMenuItem method).
//
// TWO BOXES, NOT ONE. The OG writes +0x28/+0x2c = 1.0f, +0x30/+0x34 = 0.0f, then +0x38/+0x3c = 1.0f,
// +0x40/+0x44 = 0.0f -- min corners set to 1 and max corners to 0, i.e. an EMPTY/INVERTED box that any
// subsequent measurement widens. That is exactly why every derived override then compare-and-replaces
// against +0x28..+0x34. The store order is INTERLEAVED (+0x40 lands before +0x3c) because the values come
// through two reused scratch slots -- the constructed-temporary dance -- not because the fields are out of
// order.
//
// The compare block is the same idiom byte-DONE cOnOff::FindMenuItemBounds uses: `fcomp` + `fnstsw ax`,
// with `test ah,1` + jz for the two MIN corners and `test ah,0x41` + jnz for the two MAX corners, which is
// why the sense flips halfway. The not-taken max arm pops the live value with a bare `fstp st0`.
//
// 0x004b2fb0 is cOverlay::GetSize(sPoint&) (include/Overlay.h; LR2.MAP-attested). It used to be called
// through an address-named TU-local view `cMenuItemOv::GetBounds_4b2fb0`; replaced 2026-11-30.

// 0x004b3ec0 is cTextString::GetStringHeight() (include/Overlay.h); the address-named view cTextStringH was
// replaced 2026-11-30.

void cMenuItem::FindMenuItemBounds()
{
    boundsMin = sPoint(1.0f, 1.0f);
    boundsMax = sPoint(0.0f, 0.0f);
    bounds2Min = sPoint(1.0f, 1.0f);
    bounds2Max = sPoint(0.0f, 0.0f);

    for (int i = 0; i < 2; i++) {
        cOverlay *ov = arrows[i];
        if (ov != 0) {
            sPoint pos = ov->props.corner[0];
            sPoint size;
            ov->GetSize(size);
            sPoint end = pos;
            end += size;
            if (pos.x < boundsMin.x)
                boundsMin.x = pos.x;
            if (pos.y < boundsMin.y)
                boundsMin.y = pos.y;
            if (end.x > boundsMax.x)
                boundsMax.x = end.x;
            if (end.y > boundsMax.y)
                boundsMax.y = end.y;
        }
    }
}

// cYesNo::FindMenuItemBounds()  (OG 0x0041b780) -- extend the item's bounding box over all FIVE of the
// yes/no text strings. Base-call-then-extend, the family template, and the closest analogue is cSlider's
// version above: same empty-string skip, same four-compare block, minus the overlay branch (cYesNo has
// 5 text strings @+0x4c and no overlays, per include/MenuItems.h).
//
// Calls resolved from the OG: 0x00419a30 = cMenuItem::FindMenuItemBounds (reconstructed above this tick
// series), 0x004b3ec0 = a cTextString float getter -- **NOT GetStringBounds 0x004b3f30**, which is 0x70
// further on and takes two out-params; this one takes none and returns in st(0).
//
// The per-string geometry uses the fields tick 16h already established on cTextString: the sPoint pair at
// +0x210/+0x214 and the width float at +0x250. The OG loads x and y, folds the width into x with
// `fadd st,st(1)`, calls the getter, and folds ITS result into y -- so the max corner is
// (x + width, y + <getter>) while the min corner is the raw (x, y).
//
// 08.12.2026 BYTE-IDENTICAL. Loop is the PS2 twin's (0x2aa4d0) `for (i < 5)` over texts[i], width read
// before the height call. The far corner is a copied sPoint grown by a (width, height) sPoint: the OG
// loads the width FIRST, adds it from st(1) and then pops it (`fadd st,st(1)` / `fstp st(0)`), the
// residue of the width being stored into its own size slot -- every flat-float spelling (9 tried) gave
// a folded `fadd [t+0x250]` at 96.6. Local names [inferred].
void cYesNo::FindMenuItemBounds()
{
    cMenuItem::FindMenuItemBounds();

    for (int i = 0; i < 5; i++) {
        cTextString *t = texts[i];
        if (t->text[0] != 0) {
            sPoint p = t->props.position;
            sPoint sz;
            sz.x = t->cachedWidth;
            sPoint q = p;
            q.x += sz.x;
            sz.y = t->GetStringHeight();
            q.y += sz.y;
            if (p.x < boundsMin.x)
                boundsMin.x = p.x;
            if (p.y < boundsMin.y)
                boundsMin.y = p.y;
            if (q.x > boundsMax.x)
                boundsMax.x = q.x;
            if (q.y > boundsMax.y)
                boundsMax.y = q.y;
        }
    }
}

// cStringSelect::FindMenuItemBounds()  (OG 0x0041bef0) -- measure the widget at its WIDEST: step every
// entry, let the helper install that entry's text, and extend the box over each. Base-call-then-extend,
// the family template; the closest analogue is cNumberSelect::FindMenuItemBounds above (same
// widest-of-all-entries idea) rather than cYesNo's fixed five-string walk.
//
// Calls resolved from the OG: 0x00419a30 = cMenuItem::FindMenuItemBounds (the base, reconstructed this
// tick series and CALLED FIRST, before the count is even loaded); 0x0041bbc0 = cStringSelect::SetText,
// already declared in include/MenuItems.h as taking the new index; 0x004b3ec0 = the same no-arg
// float getter cYesNo::FindMenuItemBounds uses (NOT GetStringBounds 0x004b3f30).
//
// Fields are the ones the header already records: entry count @+0x98, the cTextString @+0xa0. The
// reference width at **+0xa8** is read only here.
//
// CENTRING: when the entry's own width ([t+0x250]) is LESS than the reference width at +0xa8, the OG
// folds half the slack into x -- `fld [this+0xa8]; fsub st,st(1); fld st(0); fmul [0x0052f408]` with
// 0x0052f408 = 0.5f, the already-resolved constant. Wider entries are used as-is. That is why the whole
// block sits behind a `fcom`/`test ah,1` guard rather than running unconditionally.
// 2026-12-07: the loop ENDS with SetText(m_selected) (PS2 0x2ab150 and the OG's 4th call) -- the old body
// omitted it, leaving the last entry's text installed. The far corner is a copied sPoint (q = p; q += w,h):
// the OG keeps that copy in its own two stack slots [unevidenced on PS2, which flattens it].
void cStringSelect::FindMenuItemBounds()
{
    cMenuItem::FindMenuItemBounds();

    for (int i = 0; i < m_count; i++) {
        SetText(i);
        sPoint p = m_text->props.position;
        float h = m_text->GetStringHeight();
        float w = m_text->cachedWidth;
        if (w < m_refWidth) {
            float d = m_refWidth - w;
            p.x = p.x - d * 0.5f;
            w = w + d;
        }
        sPoint q = p;
        q.x += w;
        q.y += h;
        if (p.x < boundsMin.x)
            boundsMin.x = p.x;
        if (p.y < boundsMin.y)
            boundsMin.y = p.y;
        if (q.x > boundsMax.x)
            boundsMax.x = q.x;
        if (q.y > boundsMax.y)
            boundsMax.y = q.y;
    }
    SetText(m_selected);
}

// cNumberSelect::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x002aa5c0), ShutDown() (folded onto 0x00479030; PS2 0x002aa5d0)
void cNumberSelect::Initialise(cFont *f)
{
    font = f;
}

void cNumberSelect::ShutDown()
{
}

// cNumberSelect::Begin(int, const sPoint &, int, int, int, int)  (OG 0x0041b8a0, 0x152 bytes; PS2 0x002aa5e0)
// The arrows appear only when there is more than one value to choose from.
void cNumberSelect::Begin(int item, const sPoint &position, int value, int lo, int hi, int wrap)
{
    cMenuItem::Begin();
    selection = item;
    f14 = wrap;
    m_value = value;
    m_lo = lo;
    m_hi = hi;

    sTextStringProps props;
    props.font = font;
    props.layer = 9;
    m_text = gOverlayManager.GetTextString(props, -1);
    ConvertValueToText();
    m_text->SetPosition(position, -1);
    m_text->SetText(m_buf, 1, 0.0f);
    if (m_lo < m_hi) {
        FindMenuItemBounds();
        sPoint centre = boundsMin;
        centre += boundsMax;
        centre *= 0.5f;
        SetUpArrowOverlays(centre, centre.x - boundsMin.x, -1, 1.0f);
    }
    FindMenuItemBounds();
}

// cOnOff::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x002a93f0), ShutDown() (folded onto 0x00479030; PS2 0x002a9400)
void cOnOff::Initialise(cFont *f)
{
    font = f;
}

void cOnOff::ShutDown()
{
}

// cOnOff::Begin(int, const sPoint &, int, int, int)  (OG 0x0041acd0, 0x16b bytes; PS2 0x002a9410) -- `centred`
// tells whether the position is the middle of the text or its left edge.
void cOnOff::Begin(int item, const sPoint &position, int state, int centred, int wrap)
{
    cMenuItem::Begin();
    selection = item;
    f14 = wrap;
    m_state = state;
    int textId = m_state == 0;

    sTextStringProps props;
    props.font = font;
    props.layer = 9;
    m_text = gOverlayManager.GetTextString(props, -1);
    m_text->SetPosition(position, -1);
    m_text->SetText(textId, 1, 0.0f);
    FindMenuItemBounds();

    float width = boundsMax.x - boundsMin.x;
    sPoint p = position;
    if (centred == 0) {
        p.x += width * 0.5f;
        m_text->SetPosition(p, -1);
    }
    sPoint centre = p;
    centre.y += m_text->GetStringHeight() * 0.5f;
    SetUpArrowOverlays(centre, width * 0.5f, -1, 1.0f);
    FindMenuItemBounds();
}

// cDial::Update(int &, const sEdgeControlData &)  (OG 0x00419ff0, 0xd0 bytes; PS2 0x002a8620) -- turn the dial,
// and set the music and the sound volume it controls.
int cDial::Update(int &result, const sEdgeControlData &ec)
{
    result = -1;
    float old = m_value;
    int delta = UpdateArrows(ec, 0);
    if (delta != 0)
        m_value += delta * m_step;
    if (m_value < 0.0f)
        m_value = 0.0f;
    else if (m_value > 1.0f)
        m_value = 1.0f;
    if (m_value != old) {
        SetDotPosition();
        if (m_soundFlags & 1)
            cSoundInterface::GetSoundSystem(1)->CdSetVol(m_value, m_value);
        if (m_soundFlags & 2)
            cSoundInterface::GetSoundSystem(1)->MasterSetVolume(m_value, m_value);
        result = 3;
    }
    return 0;
}

// cYesNo::Update(int &, const sEdgeControlData &)  (OG 0x0041b550, 0x19c bytes; PS2 0x002aa120) -- answer with the
// arrows or the mouse; returns 2 when the mouse has clicked on an answer.
int cYesNo::Update(int &result, const sEdgeControlData &ec)
{
    int status = 0;
    result = -1;
    int old = m_value;
    int direction = UpdateArrows(ec, 1);
    if (direction == -1)
        m_value = 1;
    else if (direction == 1)
        m_value = 0;

    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    if (mouse != 0 && mouse->m_active != 0) {
        GetMouseActiveOption(m_activeOption, mouse);
        if (m_activeOption != -1)
            mouse->SetCursorActive(1);
        sPoint cursor;
        mouse->GetCursorPosition(cursor);
        if (!(m_cursor == cursor)) {
            if (m_activeOption != -1)
                m_value = m_activeOption;
            m_cursor = cursor;
        }
        if ((mouse->m_buttonsPressed & 1) && m_activeOption != -1) {
            m_value = m_activeOption;
            status = 2;
        }
    }

    if (m_value != old) {
        int on = m_value ? 0 : 2;
        cBGRA colour;
        if ((~gTheGameManager.m_menuMgr->m_activePlayers & 1) == 0)
            colour = NiceRedColour;
        else
            colour = NiceBlueColour;
        texts[on]->SetColour(colour);
        texts[2 - on]->SetColour(cBGRA(0xffffffff));
        texts[on]->props.styleFlags = 0x40;
        texts[2 - on]->props.styleFlags = 0;
        result = 3;
    }
    return status;
}

// cDial::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x002a8160), ShutDown() (folded onto 0x00479030; PS2 0x002a8170)
void cDial::Initialise(cFont *f)
{
    font = f;
}

void cDial::ShutDown()
{
}

// cDial::Begin(int, const sPoint &, float, int, float)  (OG 0x00419cb0, 0x2ee; PS2 0x002a8180) -- the caption, the four
// pictures with the dot on top, and the arrows below them. Without a step the dial turns in 31 steps.
void cDial::Begin(int item, const sPoint &position, float value, int soundFlags, float step)
{
    cMenuItem::Begin();
    if (step <= 0.0f)
        step = 1.0f / 31.0f;
    selection = item;
    m_value = value;
    m_step = step;
    m_soundFlags = soundFlags;
    m_centre = position;
    // halfHeight, and halfWidth below, are known only from the bytes (owner OK 24.12.2026).
    float halfHeight = DialOverlaySizes[0].y * 0.5f;
    m_centre.y += halfHeight;

    sTextStringProps textProps;
    textProps.font = font;
    textProps.layer = 9;
    m_text = gOverlayManager.GetTextString(textProps, -1);
    m_text->SetText(26, 1, 0.0f);
    sPoint p = m_centre;
    p += DialStringPosition;
    m_text->SetPosition(p, -1);

    sOverlayProps props;
    props.layer = 9;
    props.flags = 1;
    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    for (int i = 0; i < 4; i++) {
        m_overlay[i] = gOverlayManager.GetOverlay(props);
        sPoint q;
        q = m_centre;
        q += DialOverlayPositions[i];
        m_overlay[i]->SetPosition(q);
        m_overlay[i]->SetSize(DialOverlaySizes[i]);
        m_overlay[i]->SetTexture(textures->GetTexture(0xa4 + i));
        m_overlay[i]->SetVisibility(1);
    }
    m_overlay[1]->SetLayer(10);
    SetDotPosition();

    sPoint arrows = m_centre;
    arrows.y += 0.145f;
    float halfWidth = m_text->GetStringWidth() * 0.5f;
    SetUpArrowOverlays(arrows, halfWidth, -1, 1.0f);
    FindMenuItemBounds();
}

// cSlider::Update(int &, const sEdgeControlData &)  (OG 0x0041a810, 0x231; PS2 0x002a8c10) -- a click on the track goes to
// the nearest notch, a click on the knob drags it until the button is let go, and the arrows go a notch at a time. The
// knob then moves to the new value a little in every call.
int cSlider::Update(int &result, const sEdgeControlData &ec)
{
    result = -1;
    float value = f54;
    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    if (mouse != 0 && mouse->m_active != 0) {
        int over[4];
        int overAny = 0;
        for (int i = 0; i < 4; i++) {
            if (mouse->IsCursorWithinOverlayBounds(overlay[i])) {
                over[i] = 1;
                overAny = 1;
            } else {
                over[i] = 0;
            }
        }
        if (overAny != 0)
            mouse->SetCursorActive(1);
        if (f64 != 0) {
            mouse->SetCursorActive(1);
            float mouseValue = FindMouseSliderVal();
            if (mouse->m_buttons & 1) {
                value = mouseValue;
            } else {
                FindNearestNotchValue(mouseValue, value);
                f64 = 0;
            }
        } else if (overAny != 0 && (mouse->m_buttonsPressed & 1)) {
            float mouseValue = FindMouseSliderVal();
            if (over[3] != 0) {
                f64 = 1;
                value = mouseValue;
            } else {
                FindNearestNotchValue(mouseValue, value);
            }
        }
    }

    if (f64 == 0) {
        int delta = UpdateArrows(ec, 1);
        if (delta != 0)
            value += delta * f58;
    }
    if (value < 0.0f)
        value = 0.0f;
    else if (value > 1.0f)
        value = 1.0f;

    if (value != f54) {
        f54 = value;
        if (f64 == 0)
            result = 3;
        SetMessageText();
    }
    if (f5c != f54) {
        if (f64 != 0) {
            f5c = f54;
            SetSliderPosition();
        } else {
            float gap = f54 - f5c;
            if (fabs(gap) <= f60) {
                f5c = f54;
                SetSliderPosition();
            } else if (f54 - f5c >= 0.0f) {
                f5c += f60;
                SetSliderPosition();
            } else {
                f5c -= f60;
                SetSliderPosition();
            }
        }
    }
    return 0;
}
