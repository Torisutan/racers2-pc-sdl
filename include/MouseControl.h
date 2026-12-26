#ifndef LR2_MOUSECONTROL_H
#define LR2_MOUSECONTROL_H

// cMouseControl (Mouse Control.cpp / Control.cpp region) — the mouse-cursor input helper. Declared-only
// cross-TU view; its const hit-test methods emit clean masked relocs. Canonical home for the type — it was
// duplicated in LeagueTracks.h + NameEntry.cpp before 2026-07-25; both now include this.
#include "Point.h"    // sPoint -- the out-parameter type of GetCursorPosition

struct cTextString;   // Overlay.cpp value type — opaque pointer here
struct cOverlay;      // Overlay.cpp value type — opaque pointer here

// DATA (2026-12-04, measured from PC Begin 0x00423ec0 / Update 0x00423ff0; names [inferred]):
//  +0x00 Begin stores (cSecondaryControls::IsControllerActive(3) != 0); Update/SetCursorActive gate on it.
//  +0x04 Begin stores the cursor overlay returned by the overlay manager; GetCursorPosition reads its pos,
//        SetCursorActive copies a sOverlayTexture record into its +0x30 texture.
//  +0x08 Update stores the 16-bit button word (bytes 0/1 of cControlData), +0x0c = ~old & new (pressed edges).
// Nothing embeds a cMouseControl or takes its sizeof, so size 0x10 is unobserved.
struct cMouseControl {
    int       m_active;           // +0x00
    cOverlay *m_cursor;           // +0x04
    unsigned  m_buttons;          // +0x08
    unsigned  m_buttonsPressed;   // +0x0c

    // Inline ctor: cSecondaryManager's init does `new(0x10)` then zeroes these four dwords in order.
    cMouseControl() { m_active = 0; m_cursor = 0; m_buttons = 0; m_buttonsPressed = 0; }
    // PS2 Initialise__13cMouseControlFv (0x003338b0, 8 bytes = empty). PC has no own address: ICF folds
    // it into the lone `c3` at 0x00479030 that cSecondaryManager calls right after the new.
    ~cMouseControl() {}   // inline and empty [inferred]: cSecondaryManager::ShutDownObject tests the pointer before each delete
    void Initialise();
    void ShutDown();                                  // 0x00479030 [declared-only] empty, ICF-folded as well; name [inferred]
    void Begin();                                     // 0x00423ec0 (PS2 0x003338d0)
    void End();                                       // 0x00423fd0 (PS2 0x00333aa0)
    int  Update(int otherUsed);                       // 0x00423ff0 (PS2 0x00333ae0); port: it gets the mouse itself, see there
    void SetCursorPosition(const sPoint &position);   // 0x004240e0 (PS2 0x00333c40)

    int  IsCursorWithinStringBounds(const cTextString *s) const;   // 0x004241a0
    int  IsCursorWithinOverlayBounds(const cOverlay *o) const;     // 0x00424220
    void SetCursorActive(int active);                              // 0x00424160
    // 0x00424130 -- ADDITIVE, non-virtual, so layout-inert. NAME AND SIGNATURE ARE ORACLE-ATTESTED:
    // LR2.MAP carries GetCursorPosition__13cMouseControlCFR6sPoint (Mouse Control.cpp), the class's
    // only sPoint& method that is const (SetCursorPosition takes const sPoint& and is non-const).
    // The body agrees from three directions: it writes two floats through the out-param, ends in
    // `ret 4` (one stack arg), and adds the pair of floats at 0x005619d0/0x005619d4 -- which the
    // oracle names CursorActivePointOffset in this same compiland.
    void GetCursorPosition(sPoint &out) const;                     // 0x00424130
};

#endif // LR2_MOUSECONTROL_H
