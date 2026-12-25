#ifndef LR2_POSTRACE_H
#define LR2_POSTRACE_H
#include "LayoutCheck.h"

// Post Race.cpp -- cPostRaceInfo : cMenuItem, the post-race results widget (PS2 methods @0x00355d10..
// 0x00356160: ctor, Initialise, ShutDown, Begin(int,const sPoint&), End, SetClipWindow, FindMenuItemBounds).
// Bodies: src/postrace/PostRace.cpp.

#include "MenuItems.h"   // cMenuItem base (0x48 bytes, polymorphic)

struct cPostRaceInfo : cMenuItem {
    // +0x48: SIX cTextString* -- ctor zeroes all six (PC rep stosd count 6 from +0x48; PS2 0x00355d10 pair
    // loop), End (PS2 0x00356070) Free()s and nulls each, top down, then chains cMenuItem::End.
    cTextString *m_texts[6];     // +0x48..+0x5f   roles per index unattested
    cPostRaceInfo();             // 0x00426430 (PS2 __ct__13cPostRaceInfoFv 0x00355d10)
    void FindMenuItemBounds();                              // 0x004266d0 (PS2 0x00356160)
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x00355d70)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x00355d80)
    void Begin(int id, const sPoint &position);             // 0x00426460 (PS2 0x00355d90)
    void End();                                             // 0x00426660 (PS2 0x00356070)
    void SetClipWindow(const sPoint &a, const sPoint &b);   // 0x00426690 (PS2 0x003560e0)
};

// Attested size: `push 0x60; call operator new` in cMenuManager::CreateUbiquitousMenuItems 0x0041c750.
LR2_CHECK(sizeof(cPostRaceInfo) == 0x60);

#endif // LR2_POSTRACE_H
