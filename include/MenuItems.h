#ifndef LR2_MENUITEMS_H
#define LR2_MENUITEMS_H
#include "LayoutCheck.h"

// Menu Items.cpp — the cMenuItem menu-widget base + subclasses (cDial/cSlider/cOnOff/cYesNo/
// cNumberSelect/cStringSelect). PS2 oracle: Menu Items.cpp. PC cluster ~0x004196f0-0x0041c400
// (interleaved with cMenuManager). cMenuItem vtable @0x00530200. Anchored via cMenuManager
// (Menu.cpp): the shared Begin prologue cMenuItem::Begin @0x00419740 was the keystone.
//
// sPoint is {float x, float y}; the coordinate-arithmetic methods (Begin/FindMenuItemBounds/
// SetUpArrowOverlays) are x87 floors. The clean vein is the field-init + ref-forwarding methods
// modelled here, which touch no float math.

#include "Point.h"   // sPoint (spine value type)

// Widget vtables (2026-12-04): cMenuItem is polymorphic, so every ctor/dtor of the family gets its vtable
// store from the compiler; the hand-declared `vt_c*` symbols and the F()/VPTR() raw macros are gone.
// Retail addresses, for reference: cMenuItem 0x00530200, cDial 0x00530220, cSlider 0x00530240 (sole .text
// store 0x0041a318, in ctor 0x0041a2f0), cYesNo 0x0053025c, cNumberSelect 0x00530350, cOnOff 0x00530368,
// cStringSelect 0x0052fafc (LR2.MAP __vt__13cStringSelect "found in Menu Items.cpp").

// cOverlay is the spine definition in Overlay.h (included below). The old local `Destroy()` was an
// invented alias for the attested Free() (both 0x004b2e00); the .cpp call site uses Free() now.

// cTextString spine owner (Overlay.cpp). The old local `Destroy()` was an invented alias for the
// attested Free() (both 0x004b3920); the .cpp call sites use Free() now. (cOverlay above keeps its own
// Destroy = cOverlay::Free 0x004b2e00 — a different function, untouched.)
#include "Overlay.h"

struct sEdgeControlData;   // EdgeControlData.h — one decoded control frame (UpdateArrows reads it)
struct cFont;              // Fonts.h — the menu font (stored by Initialise; opaque pointer here)
struct cOverlay;
struct cMenuItem {
    // BASE LAYOUT (2026-11-30), from the base bodies in src/menu_items/MenuItems.cpp. Before this the base
    // was EMPTY (sizeof 0 via EBO) and every subclass carried `char pad00[0x48]`; the fields below occupy
    // exactly those 0x48 bytes, so NO derived offset moves.
    // POLYMORPHIC since 2026-12-04 (was an explicit `void *vptr` member written by hand = raw): the compiler's
    // vfptr sits at +0x00. The six virtuals below are the slots of vt_cMenuItem 0x00530200, IN SLOT ORDER, as
    // read from the retail image: 0 0x00419a30 FindMenuItemBounds, 1 0x00419720 Initialise (`mov [ecx+0x18],
    // arg; ret 4`; the eleven items that override it with the same body share 0x00416b80), 2 0x004038d0 ShutDown
    // (shared bare-ret ICF stub),
    // 3 0x00419760 End, 4 0x004038f0 Update (shared `xor eax,eax; ret 8` stub), 5 0x00419a00 SetClipWindow.
    // cDial's 0x00530220 lists the same six. NO destructor slot -> ~cMenuItem is NOT virtual.
    // Slots 1, 2 and 4 are HEADER INLINES: LR2.MAP attributes cMenuItem::Initialise (0x296d30), ::ShutDown
    // (0x296de0) and ::Update (0x29f270) to Menu.cpp -- the first TU that needed an out-of-line copy --
    // while every other cMenuItem method is "found in Menu Items.cpp".
    virtual void FindMenuItemBounds();                              // slot 0  0x00419a30
    virtual void Initialise(cFont *f) { font = f; }                 // slot 1  0x00419720 store font @+0x18
    virtual void ShutDown() {}                                      // slot 2  0x00479030 empty
    virtual void End();                                             // slot 3  0x00419760
    virtual int  Update(int &, const sEdgeControlData &) { return 0; }  // slot 4  retail 0x004038f0 (shared stub)
    virtual void SetClipWindow(const sPoint &a, const sPoint &b);   // slot 5  0x00419a00
    cOverlay *arrows[2];         // +0x04  up/down arrow overlays (SetClipWindow, UpdateArrows, RemoveArrowOverlays)
    int       enabled;           // +0x0c  Begin sets 1, End clears
    int       selection;         // +0x10  ctor arg; End sets -1
    int       f14;               // +0x14  non-zero = toggle/wrap on any arrow (cOnOff/cNumberSelect::Update). Name unattested.
    cFont    *font;              // +0x18  Initialise
    int       f1c, f20, f24;     // +0x1c  transient; ctor/Begin/End clear all three. Roles unattested.
    sPoint    boundsMin;         // +0x28  item bounding box, grown by FindMenuItemBounds
    sPoint    boundsMax;         // +0x30
    sPoint    bounds2Min;        // +0x38  a SECOND bbox, reset to the same inverted {1,1}/{0,0} pair by
    sPoint    bounds2Max;        // +0x40  cMenuItem::FindMenuItemBounds 0x00419a30. Role [inferred]/TODO.
    cMenuItem(int a);                                       // 0x004196f0
    ~cMenuItem();                                           // 0x00419730  non-virtual; compiler restores vt_cMenuItem @+0
    // Where the item is drawn. Name [inferred]; expanded five times in cMenuManager::CreateMenu (0x00420103).
    void GetMenuItemBounds(sPoint &mn, sPoint &mx) const { mn = boundsMin; mx = boundsMax; }
    void Begin();                                           // 0x00419740
    void RemoveArrowOverlays();                             // 0x00419910
    int  UpdateArrows(const sEdgeControlData &ec, int flag);// 0x00419940 (PS2 0x2a7e20)
    // 0x00419780 (PS2 SetUpArrowOverlays__9cMenuItemFRC6sPointfif) -- place the up/down arrows.
    void SetUpArrowOverlays(const sPoint &p, float halfWidth, int layer, float scale);
    // FindMenuItemBounds 0x00419a30 (slot 0, above): sits immediately after SetClipWindow 0x00419a00 and is
    // called with NO args by cOnOff::FindMenuItemBounds; of cMenuItem's unrowed oracle methods only it takes
    // none, so arity pins it.
};

// The overlay/text-string manager singleton (spine owner Overlay.cpp; same object BuilderCommon.h
// declares) -- cStringSelect::Begin builds its cTextString through it.

// cSlider : cMenuItem -- the notch-slider widget. 3 text strings @+0x6c..+0x74, 4 overlays
// @+0x78..+0x84, notch value/step @+0x54/+0x58, anchor @+0x48/+0x4c, text-element array (0x18 stride)
// @+0x68, message cTextString @+0x74.
//
// IDENTITY (measured from the retail image 2026-10-16; this class was misnamed cDial here until then):
// ctor 0x0041a2f0, vtable 0x00530240, size 0x88. Proof: 0x00530240 has exactly ONE .text reference
// (0x0041a318, inside the ctor), that ctor has exactly ONE caller (0x0041c8bc), and the call is preceded
// by `push 0x88; call operator new 0x004a4190` at 0x0041c8aa in
// cMenuManager::CreateSecondaryOnlyMenuItems.
//
// ONE CLASS, PREVIOUSLY SPLIT ACROSS TWO STRUCTS: the virtuals sat on the cDial-named struct here and the
// non-virtual extras (FindNearestNotchValue / SetMessageText) on a bare non-derived `struct cSlider`
// further down, whose pad00[0x48] is the raw-offset map over cMenuItem's unmodeled fields (that base
// class itself is EMPTY in our model). Collapsed here -- the declared fields land on the same raw
// offsets the bodies already use, so NO OFFSET CHANGED in this rename.
struct cSlider : cMenuItem {
    // (pad00[0x48] removed 2026-11-30: cMenuItem now carries those 0x48 bytes as real fields.)
    sPoint m_position;            // +0x48  anchor: the middle of the track [name inferred]
    float f50;                    // +0x50  SPAN: the width the knob travels. Read ONCE by SetSliderPosition
                            // 0x0041a7c0 and ONCE by FindMouseSliderVal 0x0041ab60; zeroed by ctor 0x0041a2f0.
    float f54;                    // +0x54  current value (nearest-notch target)
    float f58;                    // +0x58  notch step (read inside FindNearestNotchValue)
    float f5c;                    // +0x5c  the knob position along the span. Read ONCE by SetSliderPosition
                            // 0x0041a7c0; zeroed by ctor 0x0041a2f0.
    float f60;                    // +0x60  how far the knob moves per Update towards the value
    int   f64;                    // +0x64  != 0 while the mouse drags the knob
    struct String24 *f68;         // +0x68  per-notch message texts (String24 array; SetMessageText indexes it by notch)
    // +0x6c..+0x87: three text strings then four overlays. FindMenuItemBounds 0x0041aab0 walks all SEVEN
    // as one pointer run from +0x6c, so the block is a UNION with a 7-slot view (2026-11-30). texts[2]
    // (+0x74) is the message string SetMessageText drives (was the lone `f74` member).
    union {
        struct {
            cTextString *texts[3];        // +0x6c..+0x77  [2] = the message text string
            cOverlay *overlay[4];         // +0x78..+0x87  the four overlays. Attested: ctor 0x0041a2f0 zeroes
                            // +0x78/+0x7c/+0x80/+0x84; sibling 0x0041a810 walks FOUR pointers from +0x78;
                            // SetSliderPosition 0x0041a7c0 calls overlay[3] (+0x84)->SetPosition.
                            // With this member the struct measures 0x88 == the attested size (the
                            // `push 0x88; call operator new 0x004a4190` operand at 0x0041c8aa).
        };
        void *subObjects[7];      // +0x6c  the same seven slots as one run
    };
    cSlider();                                           // 0x0041a2f0
    // 0x0041a340 (PS2 Begin__7cSliderFiRC6sPointffP8String24iif)
    void Begin(int id, const sPoint &pos, float value, float step, struct String24 *messages, int leftText, int rightText, float width);
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x002a8b10)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x002a8b20)
    void End();                                             // 0x0041a760
    void SetClipWindow(const sPoint &a, const sPoint &b);   // 0x0041aa50
    // 0x0041aab0, 0xaa bytes. Bare `ret` = no args, and its FIRST call resolves to 0x00419a30 =
    // cMenuItem::FindMenuItemBounds -- the base-then-extend tell shared by the whole family. Walks all
    // SEVEN sub-objects from +0x6c stepping 4: the 3 text strings then the 4 overlays, which is exactly
    // the layout recorded above.
    void FindMenuItemBounds();                              // 0x0041aab0
    void SetMessageText();                                  // 0x0041ac50
    // 0x0041abf0 (PS2 FindNearestNotchValue__7cSliderFfRf 0x002a91d0). Returns the notch INDEX in eax and
    // writes the notch VALUE through the reference. The reference is proved by the bytes: the OG stores it
    // with `fstp dword ptr [edi]`, a FLOAT store, and `ret 8` fixes the arity at two.
    int  FindNearestNotchValue(float target, float &out);
    // 0x0041a7c0, 0x41 bytes, 18 insns, ZERO branches, bare `ret` = NO args. Reposition the knob overlay:
    // x = (@+0x50 - SliderSize.x) * (@+0x5c - 0.5) + @+0x48, y = @+0x4c verbatim, then hand the point to
    // overlay[3]->SetPosition (0x004b2e40). NAME: LR2.MAP:10396 `SetSliderPosition__7cSliderFv (Menu
    // Items.cpp)` is ADDRESSLESS in the oracle (the cSlider block LR2.MAP:16705-16714 lists 10 methods,
    // not this one), so ps2_addr stays empty BY DESIGN. Callers measured: 4 sites -- 0x0041a5d3
    // (cSlider::Begin) and 0x0041a9d1/0x0041aa01/0x0041aa31 (cSlider::Update). NOT a vtable slot.
    void SetSliderPosition();
    // 0x0041ab60, 0x82 bytes, 41 insns, THREE exits (each with its own `add esp,10h; ret`), bare `ret`
    // = NO args, returns a FLOAT. Read the cursor, then span = @+0x50 - SliderSize.x,
    // lo = @+0x48 - span*0.5, hi = lo + span; x <= lo -> 0.0f, x >= hi -> 1.0f, else
    // (x - lo) / (hi - lo) -- the RECOMPUTED denominator, not span. PC has NO null guard on the mouse
    // pointer here (unlike 0x0041a810); PC retail wins, so the reconstruction must NOT add one.
    // PS2 FindMouseSliderVal__7cSliderFv 0x002A9130 (LR2.MAP:16712) agrees field for field.
    // Callers measured: 2 sites, 0x0041a8b5 and 0x0041a8f5, both inside cSlider::Update.
    float FindMouseSliderVal();
    int  Update(int &result, const sEdgeControlData &ec);   // 0x0041a810 (PS2 0x002a8c10)
};

// cDial is RESERVED for the real cDial, which this tree does NOT implement yet. ATTESTED from the retail
// image (measured 2026-10-16): ctor 0x00419c80, vtable 0x00530220 (its sole .text store is 0x00419c8e,
// inside that ctor), size 0x70 -- the single allocation site 0x0041c76c in
// cMenuManager::CreateUbiquitousMenuItems is preceded by `push 0x70; call operator new 0x004a4190`.
// ctor 0x00419c80 zeroes +0x48, +0x4c, +0x54, +0x60, +0x64, +0x68, +0x6c. Its vtable slots are
// 0x0041a170 / 0x00416b80 / 0x00479030 / 0x00419fa0 / 0x00419ff0 / 0x0041a120 = cDial::FindMenuItemBounds
// / cMenuItem::Initialise / cMenuItem::ShutDown / cDial::End / cDial::Update / cDial::SetClipWindow.
// Every row of that cluster is IDENTIFIED with empty src. TODO: the field names/types are UNATTESTED --
// derive them from those bodies, and declare `extern int vt_cDial;  // 0x00530220` when it is built.
// [2026-11-27 matcher-5] Fields now modelled from the bodies: Update (PS2 0x002a8620) steps +0x48 by
// +0x4c * delta and clamps it to [0,1], tests bits 0/1 of +0x50 for the two sound-volume pushes; End
// frees +0x54 (cTextString) and the 4 overlays @+0x60; SetDotPosition places overlay[1] (+0x64) around
// the centre point @+0x58/+0x5c. Member NAMES are role-descriptive (PS2 has no field names). The ctor
// 0x00419c80 is not reconstructed yet; cMenuItem is polymorphic since 2026-12-04, so it can now be written
// without a hand vptr store (then declare its overrides so the vtable is the retail 0x00530220).
struct cDial : cMenuItem {
    float     m_value;           // +0x48  dial value in [0,1] (zeroed by the ctor)
    float     m_step;             // +0x4c  per-arrow step (zeroed by the ctor)
    unsigned  m_soundFlags;       // +0x50  bit0/bit1 select which sound volume Update pushes
    cTextString *m_text;          // +0x54  caption string (zeroed by the ctor)
    sPoint    m_centre;           // +0x58  dial centre (dot orbits it)
    cOverlay *m_overlay[4];       // +0x60..+0x6f  four overlays; [1] (+0x64) is the dot. sizeof == 0x70 (attested)
    cDial();                                                // 0x00419c80 (PS2 __ct__5cDialFv 0x002a80f0)
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x002a8160)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x002a8170)
    void Begin(int item, const sPoint &position, float value, int soundFlags, float step);   // 0x00419cb0 (PS2 0x002a8180)
    // Overrides, in retail vtable 0x00530220 slot order: 0 FindMenuItemBounds 0x0041a170, 1/2 inherited
    // (Initialise/ShutDown), 3 End, 4 Update 0x00419ff0, 5 SetClipWindow.
    void FindMenuItemBounds();                              // 0x0041a170 [declared-only]
    int  Update(int &result, const sEdgeControlData &ec);   // 0x00419ff0 (PS2 0x002a8620)
    void End();                                             // 0x00419fa0 (PS2 0x002a8560)
    void SetClipWindow(const sPoint &a, const sPoint &b);   // 0x0041a120 (PS2 0x002a8820)
    void SetDotPosition();                                  // 0x0041a0c0 (PS2 0x002a8760)
};

// cYesNo : cMenuItem — 5 text strings @+0x4c, no overlays. vtable @0x0053025c.
struct cMouseControl;   // MouseControl.h — cursor hit-test helper (full view in the .cpp)
struct cYesNo : cMenuItem {
    // FIELDS (2026-11-30) from ctor 0x0041b080 / Begin 0x0041b0d0 / GetMouseActiveOption / End.
    int          m_value;         // +0x48  the current answer: Begin's a3 seeds it (picks which of yes/no gets
                                  //        the wobble+red colour); cMenuManager::GetYesNoValue 0x00423810 returns it
    cTextString *texts[5];        // +0x4c  yes, "/", no, option label 1, option label 2
    sPoint       m_cursor;        // +0x60  last cursor position (ctor: -1.0f, -1.0f)
    int          m_activeOption;  // +0x68  GetMouseActiveOption's out (ctor: -1)
    void FindMenuItemBounds();                             // 0x0041b780
    cYesNo();                                              // 0x0041b080
    // 0x0041b0c0 (PS2 __dt__6cYesNoFv 0x002a9a60, an OUT-OF-LINE dtor in Menu Items.cpp): restore vtable
    // 0x0053025c, chain ~cMenuItem. cMenuManager::DestroyUbiquitousMenuItems calls it for `delete m_yesNo`.
    ~cYesNo();
    // 0x0041b0d0, 0x440 bytes; PS2 Begin__6cYesNoFiRC6sPointiiiiifii @0x2a9ae0. __thiscall, this in ECX,
    // TEN stack dwords, callee-cleaned RET 0x28 (proven from the retail epilogue). The POSITIONS are
    // proven from callee+offset; the ROLE of a3..a7/a10 is [inferred] and kept neutral on purpose.
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x002a9ac0)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x002a9ad0)
    void Begin(int id, const sPoint &pos, int t3, int t4, int t5, int t6, int t7,
               float maxWidth, int layerSelect, int t10);   // 0x0041b0d0
    void End();                                             // 0x0041b510
    void SetClipWindow(const sPoint &a, const sPoint &b);   // 0x0041b740
    // return (via out) which button the cursor is over: yes (@+0x4c) -> 1, no (@+0x54) -> 0, else -1.
    int  Update(int &result, const sEdgeControlData &ec);   // 0x0041b550 (PS2 0x002aa120)
    void GetMouseActiveOption(int &out, const cMouseControl *mouse);   // 0x0041b6f0 (PS2 0x2aa3a0)
};

// cOnOff : cMenuItem — 1 text string @+0x4c, no overlays. vtable @0x00530368.
struct cOnOff : cMenuItem {
    // (+0x00..+0x47 incl. f14 are cMenuItem's: vfptr + fields.)
    int   m_state;               // +0x48  0 = caption 1, 1 = caption 0 (SetText id is m_state == 0)
    cTextString *m_text;          // +0x4c  the single caption string
    // INLINE ctor (no out-of-line __ct__6cOnOff in LR2.MAP): PS2 cMenuManager::CreateSecondaryOnlyMenuItems
    // 0x00296df0 expands it as __ct__9cMenuItemFi(-1) + vtable + `+0x4c = 0`; the PC copy (0x0041c890) stores
    // +0x4c BEFORE the vtable, which is where MSVC6 puts member-initializer stores.
    cOnOff() : cMenuItem(-1), m_text(0) {}
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x002a93f0)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x002a9400)
    void Begin(int item, const sPoint &position, int state, int centred, int wrap);   // 0x0041acd0 (PS2 0x002a9410)
    // 0x0041ae70, 0x64 bytes (PS2 Update__6cOnOffFRiRC16sEdgeControlData 0x002a9680). `ret 8`, eax = 0.
    int  Update(int &result, const sEdgeControlData &ec);
    void End();                                             // 0x0041ae40
    void SetClipWindow(const sPoint &a, const sPoint &b);   // 0x0041afd0
    // 0x0041aee0. Of cOnOff's unrowed oracle methods -- Begin [5 args], FindMaxOnOffStringBounds [2],
    // FindMenuItemBounds [0], Initialise [1], ShutDown [0], Update [2] -- this is the one the caller
    // passes two lea'd 8-byte stack locals to, so arity plus position (inside the cOnOff block, between
    // End and SetClipWindow) pins it. [declared-only; masked reloc]
    void FindMaxOnOffStringBounds(sPoint &mn, sPoint &mx);  // 0x0041aee0
    // 0x0041b000, 0x75 bytes. Extend the item's bounding box by the on/off strings' extent.
    void FindMenuItemBounds();                              // 0x0041b000
};

// cNumberSelect : cMenuItem — 1 text string @+0x58, no overlays. vtable @0x00530350.
struct cNumberSelect : cMenuItem {
    // FIELDS (2026-11-30) from Update 0x0041ba30 (clamp/wrap value against [lo, hi]), the sprintf helper
    // that formats the value into the inline buffer, and End/SetClipWindow (the text string).
    int          m_lo;            // +0x48
    int          m_hi;            // +0x4c
    int          m_value;         // +0x50
    unsigned char m_buf[4];       // +0x54  the formatted value, handed to SetText
    cTextString *m_text;          // +0x58
    // INLINE ctor (no __ct__13cNumberSelect in LR2.MAP); PS2 0x00296df0 expands it: base(-1), vtable, +0x58 = 0.
    cNumberSelect() : cMenuItem(-1), m_text(0) {}
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x002aa5c0)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x002aa5d0)
    void Begin(int item, const sPoint &position, int value, int lo, int hi, int wrap);   // 0x0041b8a0 (PS2 0x002aa5e0)
    void End();                                            // 0x0041ba00
    void SetClipWindow(const sPoint &a, const sPoint &b);   // 0x0041bab0
    // 0x0041bae0, 0xd5 bytes. Size RE-DERIVED from the bytes 16h: bare `c3` (zero args, matching the
    // 0-arity name) at 0x0041bbb4, 11 `90` to the next function at 0x0041bbc0, so 0xd5 is correct.
    void FindMenuItemBounds();                              // 0x0041bae0
    // 0x0041ba30, 0x7f bytes. NAME PINNED BY ARITY: LR2.MAP gives cNumberSelect exactly seven methods;
    // End and SetClipWindow are rowed, leaving Begin(6 args), FindMenuItemBounds(), Initialise(cFont*),
    // ShutDown() and Update(int&, const sEdgeControlData&). The terminator `c2 08 00` = TWO pushed args,
    // and Update is the only two-arg candidate. Corroborated by position (inside the cNumberSelect
    // block, between End and SetClipWindow) and by the body, which clamps or wraps the value at +0x50
    // against the bounds at +0x48 and +0x4c.
    int  Update(int &result, const sEdgeControlData &ec);   // 0x0041ba30
    // 0x0041b840 (LR2.MAP ConvertValueToText__13cNumberSelectFv, address-less: the PS2 inlines it into
    // FindMenuItemBounds/Update). Called by Update once the value has changed, before the text refresh.
    void ConvertValueToText();
};

// cStringSelect : cMenuItem — 1 text string @+0xa0, no overlays. vtable @0x0052fafc (attested by the
// inlined ~cStringSelect in Controller Config.cpp). Same widget template as cOnOff/cNumberSelect; the
// +0xa0 field needs a disp32, which is exactly why both methods are 3 bytes longer per access than the
// cNumberSelect (+0x58, disp8) twins: End 0x24->0x2a (two accesses), SetClipWindow 0x28->0x2b (one).
// Offset 0xa0 body-confirmed against the PS2 oracle (End 0x002aaf00, SetClipWindow 0x002ab0c0 -> [0x28]).
struct cStringSelect : cMenuItem {
    // FIELDS (2026-11-30) from Begin 0x0041bc20 / Update / SetText: text ids @+0x48, per-entry
    // values @+0x70 (-1 = none) -- TEN each (0x70 - 0x48 = 0x98 - 0x70 = 0x28) -- count @+0x98, selected
    // index @+0x9c, the text string @+0xa0, then Begin's two float args c/d.
    int          m_textIds[10];   // +0x48
    int          m_values[10];    // +0x70
    int          m_count;         // +0x98
    int          m_selected;      // +0x9c
    cTextString *m_text;          // +0xa0
    float        m_scale;         // +0xa4  Begin's c (text scale)
    float        m_refWidth;      // +0xa8  Begin's d (reference width for FindMenuItemBounds)
    // User-declared INLINE dtor (2026-12-04). cControllerConfig::ShutDown 0x004158b0 inlines it at each
    // `delete`: store vtable 0x0052fafc, then call ~cMenuItem 0x00419730. MSVC6 emits that vtable restore only
    // for a user-declared dtor (an implicit one skips it -- measured, 2 stores short), and LR2.MAP has no
    // out-of-line __dt__13cStringSelect, so the dev's was an empty inline body.
    ~cStringSelect() {}
    // INLINE ctor (no __ct__13cStringSelect in LR2.MAP); PS2 0x00296df0 expands it: base(-1), vtable,
    // +0x98/+0x9c/+0xa0 = 0.
    cStringSelect() : cMenuItem(-1), m_count(0), m_selected(0), m_text(0) {}
    void FindMenuItemBounds();                             // 0x0041bef0
    void End();                                             // 0x0041be00
    void SetClipWindow(const sPoint &a, const sPoint &b);   // 0x0041bec0
    // 0x0041be30, 0x8f bytes. Terminator `c2 08 00` = TWO pushed args, and Update is the only two-arg
    // method left unrowed on cStringSelect (Begin has ten, Initialise one, FindMenuItemBounds and
    // ShutDown none). Steps the selected index at +0x9c within [0, +0x98) and, when it actually moved,
    // hands the new index to the helper below and reports 3.
    int  Update(int &result, const sEdgeControlData &ec);   // 0x0041be30
    // 0x0041bbc0 (LR2.MAP SetText__13cStringSelectFi, address-less: the PS2 inlines it into Begin/Update).
    // Sets the text string from entry `index` and, when that entry carries a value >= 0, sprintfs it on.
    void SetText(int index);
    // 0x0041bc20 (PS2 Begin__13cStringSelectFiRC6sPointPiiiPiiffi). Text ids @+0x48, per-entry numeric
    // values @+0x70 (-1 = none), entry count @+0x98, selected index @+0x9c, the cTextString @+0xa0.
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x002aac50)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x002aac60)
    void Begin(int a, const sPoint &pos, int *texts, int count, int b, int *values,
               int centred, float c, float d, int e);
};

// cSlider — FOUND ON PC after all (CORRECTS the 2026-07-21 "not found" note below). The prior search was
// register-specific ("a well-supported negative, not a proof"); it missed cSlider. cSlider::SetMessageText
// at PC 0x0041ac50 body-matches PS2 SetMessageText__7cSliderFv (0x002a92b0): notch value/step @+0x54/+0x58,
// anchor @+0x48/+0x4c, text-element array (0x18 stride) @+0x68, message cTextString @+0x74. The PS2 notch-
// search loop (fabs nearest) is a SEPARATE FUNCTION on both platforms: PC 0x0041abf0 == PS2
// FindNearestNotchValue__7cSliderFfRf 0x002a91d0.
//   [2026-09-02 tick 215 CORRECTION] This comment used to call 0x0041abf0 "cSlider::FindClosestNotch",
//   an INVENTED name, and to claim the PS2 inlined the loop. Both were false: the oracle carries an
//   ADDRESSED, UNASSIGNED cSlider::FindNearestNotchValue(float,float&) @0x002a91d0, and tick-91's own
//   cSlider method enumeration had already listed it. The invented name survived because a call reloc is
//   masked, so the byte-DONE SetMessageText golden could never see it.
//   (Original 2026-07-21 negative kept for context: PS2 sig 3textstr@+0x6c + 4ovl@+0x78, structurally like
//    cDial; the vtable-slot-pair (0x00416b80/0x00479030) + `lea esi,[edi+0x6c]; mov ebx,3` searches found
//    only cDial 0x00530240 — but a register-specific search, not a proof, and it was wrong.)
//   [2026-10-16 NAME-SWAP FIX] That "cDial 0x00530240" WAS THIS CLASS; the two names were swapped. The
//   struct above is cSlider (ctor 0x0041a2f0 / vtab 0x00530240 / size 0x88) and the real cDial is
//   0x00419c80 / 0x00530220 / 0x70, still unimplemented. The non-derived struct that used to sit here was
//   a SECOND view of the same object (the two non-virtual extras plus the raw-offset field map) and is now
//   collapsed into cSlider above. (Historical: the base was then empty with a pad00[0x48] per subclass;
//   since 2026-11-30 cMenuItem carries those 0x48 bytes as fields, and since 2026-12-04 its vfptr is the
//   compiler's -- sizeof stays 0x48, see the guards below.)
struct cTextString;   // Overlay.h:29 has the full def -- redundant forward decl kept for the reader

// Layout guards (2026-11-30): the base must be exactly the 0x48 bytes the subclasses used to pad over, and
// the attested allocation sizes must hold (cSlider 0x88 @0x0041c8aa, cDial 0x70 @0x0041c76c).
LR2_CHECK(sizeof(cMenuItem) == 0x48);
LR2_CHECK(sizeof(cSlider) == 0x88);
LR2_CHECK(sizeof(cDial) == 0x70);

#endif // LR2_MENUITEMS_H
