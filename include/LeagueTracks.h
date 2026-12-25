#ifndef LR2_LEAGUETRACKS_H
#define LR2_LEAGUETRACKS_H

// League Tracks.cpp — cLeagueTracks (front-end league track-select menu item; a cMenuItem-family
// selector, twin of cCarSelect/cMiniFigSelect). PS2 oracle: League Tracks.cpp / cLeagueTracks (LR2.MAP).
// PC cluster anchored 2026-07-20 via the ctor's `mov [reg+0xc0],-1` (`c0 00 00 00 ff ff ff ff`, 1 hit)
// -> ctor FUN_00416b20 (body-confirmed vs PS2 0x334ec0). Cluster 0x416a80-0x4175d0, vtable @0x52fb44.
//
// Layout (PS2-confirmed, PC offsets identical): 10-entry cTextString* arrays @+0x5c and @+0x84 (stride 4),
// active flag @+0x48, a -1/idx field @+0x4c, a flag @+0x58, @+0xac=0, two -1.0f floats @+0xb8/+0xbc,
// @+0xc0=-1. Reconstructed leaf-first with this-offset casts (large object; no full layout).

#include "MenuItems.h"   // canonical cMenuItem base (ctor 0x004196f0)

#include "Overlay.h"     // cTextString + cBGRA — HighlightString calls SetColour(const cBGRA&)

#include "Menu.h"        // NiceRedColour, the colour of the selected row
// Player/session table; +0x1a6c is the count of leagues unlocked so far (rows past it are dimmed).
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

#include "MouseControl.h"   // canonical cMouseControl (was defined locally here before 2026-07-25)

// (vtable retail 0x0052fb44 -- compiler-stored by the ctor since cMenuItem became polymorphic, 2026-12-04)

// Members past the 0x48-byte cMenuItem base; offsets PS2-confirmed (see above), names [inferred].
struct cLeagueTracks : cMenuItem {
    int          active;          // +0x48  SetControlsActive; SetTrackStrings shows no selection when 0
    int          selected;        // +0x4c  selected row (-1 in the ctor, 0 on activate)
    sPoint       pos;             // +0x50  table anchor (SetTrackStrings rows start at pos.x - nameWidth/2)
    int          stringsBuilt;    // +0x58  set to 1 after SetTrackStrings on activate
    cTextString *trackName[10];   // +0x5c  row name strings
    cTextString *lapText[10];     // +0x84  row second-column strings
    cTextString *m_sizeText;      // +0xac  Begin only: the string both column widths are measured with [name inferred]
    float        lapWidth;        // +0xb0  SetTrackStrings: p2.x = lapWidth/2 + p1.x
    float        nameWidth;       // +0xb4  SetTrackStrings: p1.x = pos.x - nameWidth/2
    sPoint       m_cursor;        // +0xb8  mouse cursor position at the last look [name inferred]
    int          m_activeOption;  // +0xc0  row under the mouse cursor, -1 = none [name inferred]

    cLeagueTracks();                                                 // 0x00416b20
    void Initialise(cFont *f);                                       // 0x00416b80  slot 1 of the vtable 0x0052fb44
    void ShutDown();                                                 // folded onto 0x00479030 (PS2 0x00334f50)
    void Begin(int item, const sPoint &position, int wrap);          // 0x00416b90 (PS2 0x00334f60)
    void End();                                                      // 0x00416da0 (PS2 0x00335220)
    int  Update(int &result, const sEdgeControlData &ec);            // 0x00416df0 (PS2 0x003352a0)
    void SetClipWindow(const sPoint &mn, const sPoint &mx);          // 0x00417300 (PS2 0x00335970)
    void FindMenuItemBounds();                                       // 0x00417350 (PS2 0x00335a00)
    void SetNewPosition(const sPoint &position);                     // 0x00417450 (PS2 0x00335b70)
    void SetControlsActive(int active);                              // 0x00416fe0
    void GetMouseActiveOption(int &out, const cMouseControl *mouse); // 0x00417410
    void HighlightString(int index, int selected);                   // 0x00417230 (PS2 0x00335840)
    void SetTrackStrings();                                          // 0x00417010 (declared-only callee)
};


#endif // LR2_LEAGUETRACKS_H
