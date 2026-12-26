// MouseControl.cpp — cMouseControl, the PC mouse-cursor input handler. PS2 oracle: Mouse Control.cpp. Backend base.
// See include/MouseControl.h.

#include "MouseControl.h"
#include <string.h>
#include "MathsConstants.h"
#include "Camera.h"          // g_screenSize
#include "PlatformInput.h"
#include "PlatformWindow.h"
#include "Point.h"

static const sPoint CursorStartPos(0.9f, 0.1f);                     // 0x005619c8
static const sPoint CursorOverlaySize(0.048828125f, 0.0833333358f); // 0x005619c0

// The input-binding record table (each entry 0x14 bytes); the cursor picks one of two "active/inactive" binding
// rows and copies its 5-dword body into the cursor object.
// 0x00554488 is ONE object; the `((char *)g_overlayTexMgr)` view is kept as a CAST (a cast-only view adds no symbol).
#include "OverlayTextures.h"   // g_overlayTexMgr @0x00554488
// cTextString::GetStringBounds 0x004b3f30 and cOverlay::GetOverlayBounds 0x004b2fd0 -- both already
// byte-DONE rows of src/overlay/Overlay.cpp, and both declared (sPoint &mn, sPoint &mx) const, which is
// exactly the two-out-param shape the two hit tests below push.
#include "Overlay.h"
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// cMouseControl::Initialise()  (PS2 0x003338b0, 8 bytes = bare return). No PC address of its own: ICF
// folds it into the shared `c3` at 0x00479030 (owned by the cMenuItem::ShutDown row), which is where
// cSecondaryManager's init calls it. Defined here so a standalone link resolves the call.
void cMouseControl::Initialise()
{
}

// cMouseControl::SetCursorActive(int)  (OG 0x00424160, 0x33 bytes) — if the mouse is live (m_active), copy the
// overlay-texture record for state `active` (0x10c when active, else 0x10d) into the cursor overlay's texture.
void cMouseControl::SetCursorActive(int active)
{
    if (m_active != 0)
        m_cursor->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[active ? 0x10c : 0x10d];
}

// The two cursor hit tests. THE OG BODIES ARE BYTE-FOR-BYTE THE SAME EXCEPT FOR ONE CALL TARGET
// (0x004b3f30 vs 0x004b2fd0) -- same 0x75 extent, same stack frame, same four compares -- so one
// reading settles both. Frame (E = esp on entry): the bounds pair lands at E-0x10 / E-8 and the
// cursor position at E-0x18; the four compares are min.x <= pos.x, max.x >= pos.x, min.y <= pos.y,
// max.y >= pos.y, each falling through to the shared `xor eax,eax` on failure.

// cMouseControl::IsCursorWithinStringBounds(const cTextString *) const  (OG 0x004241a0, 0x75 bytes;
// PS2 IsCursorWithinStringBounds__13cMouseControlCFPC11cTextString, Mouse Control.cpp).
int cMouseControl::IsCursorWithinStringBounds(const cTextString *s) const
{
    sPoint mn, mx, pos;

    s->GetStringBounds(mn, mx);
    GetCursorPosition(pos);
    if (mn.x <= pos.x && mx.x >= pos.x && mn.y <= pos.y && mx.y >= pos.y)
        return 1;
    return 0;
}

// cMouseControl::IsCursorWithinOverlayBounds(const cOverlay *) const  (OG 0x00424220, 0x75 bytes;
// PS2 IsCursorWithinOverlayBounds__13cMouseControlCFPC8cOverlay, Mouse Control.cpp).
int cMouseControl::IsCursorWithinOverlayBounds(const cOverlay *o) const
{
    sPoint mn, mx, pos;

    o->GetOverlayBounds(mn, mx);
    GetCursorPosition(pos);
    if (mn.x <= pos.x && mx.x >= pos.x && mn.y <= pos.y && mx.y >= pos.y)
        return 1;
    return 0;
}

// The pointer's tip, measured from the corner of its picture. Written at load time by 0x00423ea0.
static const sPoint CursorActivePointOffset(0.005859375f, 0.00520833349f);   // 0x005619d0

// cMouseControl::GetCursorPosition(sPoint &out) const  (OG 0x00424130, 0x2b bytes; PS2 0x00333CA0
// GetCursorPosition__13cMouseControlCFR6sPoint -- LR2.MAP:18540; PC 43 / PS2 64 B. The `C` in the
// mangled name is the `const`, `FR6sPoint` is a non-const sPoint&; `ret 4` at 0x00424158 confirms ONE
// stack dword, then five 0x90 pads up to SetCursorActive @0x00424160.)
// THE OUT-PARAM IS MEMORY-RESIDENT -- the two floats are stored RAW through the reference, then
// read-modify-written IN MEMORY (`fld [off] / fadd [eax] / fstp [eax]`; `out.x`/`out.y` never live in
// a register). That is why this body is deliberately FOUR statements -- two raw copies, then two `+=`.
// Folding either pair into `out.x = raw + off` shortens the body and diverges at 0x00424142.
// STATEMENT ORDER MATTERS TOO: the OG loads the cursor-state pointer at this+0x4 BEFORE the argument
// slot (`mov ecx,[ecx+0x4]` then `mov eax,[esp+0x4]`), and the y term re-reads THROUGH that same
// pointer (`mov ecx,[ecx+0x8]`) without reloading it -- hence one `cur` variable, two reads.
// this+0x4 is m_cursor, the cOverlay Begin 0x00423ec0 creates (2026-12-04; was a cast view); its
// pos (+0x4/+0x8) is what the PC body FP-adds out of and the PS2 twin reads as floats.
void cMouseControl::GetCursorPosition(sPoint &out) const
{
    const cOverlay *cur = m_cursor;

    out.x = cur->props.corner[0].x;
    out.y = cur->props.corner[0].y;
    out.x += CursorActivePointOffset.x;
    out.y += CursorActivePointOffset.y;
}

// cMouseControl::Begin()  (OG 0x00423ec0, 0x103 bytes; PS2 0x003338d0) -- the cursor is live when controller 3
// (the mouse) is active, see Update; create its overlay at the start position from the cursor texture record, shown only
// while live.
void cMouseControl::Begin()
{
    if (m_cursor != 0)      // port: a menu in a race begins it, too
        return;
    sPlatformMouse before;
    PlatformReadMouse(before);      // port: what was done before the menu is no click in it
    m_active = 0;           // port: until the mouse moves
    m_buttons = m_buttonsPressed = 0;
    PlatformHideCursorHere(1);
    cOverlayTextureManager *texMgr = gTheGameManager.m_overlayTextureMgr;

    sOverlayProps props;
    props.clip[0] = sPoint(-2.0f, 0.0f);        // port: also beside the menu, on a wide screen
    props.clip[1] = sPoint(3.0f, 1.0f);
    props.corner[0] = CursorStartPos;
    props.corner[1] = CursorStartPos;
    props.corner[1] += CursorOverlaySize;
    props.texture = texMgr->m_tex[0x10d];
    props.layer = 15;

    m_cursor = gOverlayManager.GetOverlay(props);
    m_cursor->SetVisibility(m_active);
}

// cMouseControl::End()  (OG 0x00423fd0, 0x1e bytes; PS2 0x00333aa0) -- give the cursor overlay back.
void cMouseControl::End()
{
    if (m_cursor != 0) {
        m_cursor->Free();
        m_cursor = 0;
        PlatformHideCursorHere(0);
    }
    m_active = 0;
}

// cMouseControl::Update(const cControlData &)  (OG 0x00423ff0, 0xea bytes; PS2 0x00333ae0) -- put the cursor where the mouse
// is, keep it on the screen, and record the buttons with their fresh presses.
// Port: retail never switches the mouse on. It would have been controller 3 of cSecondaryControls, whose axes push the cursor on by
// up to a quarter of the screen. That one is recorded and sent over the network like the controls of a player, so here the mouse
// is read directly, and the cursor is where the hand is. It shows from the first movement on until a key or a controller is used.
// Returns 1 if the mouse was used.
int cMouseControl::Update(int otherUsed)
{
    sPlatformMouse mouse;
    PlatformReadMouse(mouse);
    if (m_cursor == 0)
        return 0;

    const unsigned oldButtons = m_buttons;
    if (mouse.moved) {
        sPoint pos(mouse.x, mouse.y);
        PlatformWindowToPicture(pos.x, pos.y);
        pos.x = pos.x < 0.0f ? 0.0f : pos.x > 1.0f ? 1.0f : pos.x;
        pos.x = 0.5f + (pos.x - 0.5f) * g_screenSize->Widening();       // on a wide screen the menu, from 0 to 1, is only the middle
        pos.y = pos.y < 0.0f ? 0.0f : pos.y > 1.0f ? 1.0f : pos.y;
        SetCursorPosition(pos);
        m_active = 1;
    } else if (otherUsed && oldButtons == 0 && mouse.buttons == 0) {    // not while a slider is dragged
        m_active = 0;
    }
    m_cursor->SetVisibility(m_active);
    m_buttons = m_active ? mouse.buttons : 0;       // nobody clicks with a cursor that cannot be seen
    m_buttonsPressed = ~oldButtons & m_buttons;
    return mouse.moved || mouse.buttons != 0;
}

// cMouseControl::SetCursorPosition(const sPoint &)  (OG 0x004240e0, 0x43 bytes; PS2 0x00333c40) -- put the
// pointer's tip at `position`.
void cMouseControl::SetCursorPosition(const sPoint &position)
{
    sPoint pos = position;
    pos.x -= CursorActivePointOffset.x;
    pos.y -= CursorActivePointOffset.y;
    m_cursor->SetPosition(pos);
    m_cursor->Jump();       // port: the pointer must not lag behind the hand
}

// Empty (LR2.MAP); the linker folded it into 0x00479030.
void cMouseControl::ShutDown()
{
}
