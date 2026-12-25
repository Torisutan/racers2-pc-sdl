#ifndef LR2_NETWORKMENU_H
#define LR2_NETWORKMENU_H
#include "LayoutCheck.h"

// Network menu.cpp -- cLobbyDetailsDisplay : cMenuItem, the network-lobby race-details widget (PS2 methods
// @0x0032cdf0..0x0032dc20: ctor, Initialise, ShutDown, Begin(int,const sPoint&,eLobbyDetailsMode), End,
// Update, FindRaceDetailsTabBounds, FindMenuItemBounds).
// Bodies: src/network/NetworkMenu.cpp.

#include "MenuItems.h"   // cMenuItem base (0x48 bytes, polymorphic)

// What the display shows. The type name is from LR2.MAP, the enumerators are [inferred].
enum eLobbyDetailsMode { LOBBYDETAILS_RACE, LOBBYDETAILS_SERVER, LOBBYDETAILS_PLAYERS };

struct cLobbyDetailsDisplay : cMenuItem {
    int          m_mode;         // +0x48  eLobbyDetailsMode: 0 race, 1 server, 2 players [name and meaning inferred]
    sPoint       m_position;     // +0x4c  top left corner, the origin of FindMenuItemBounds [name inferred]
    // +0x54: TWELVE cTextString* -- ctor zeroes all twelve (PC rep stosd count 0xc from +0x54; PS2 0x0032cdf0
    // pair loop to 0xc), End (PS2 0x0032d480) Free()s and nulls each, top down.
    cTextString *m_texts[12];    // +0x54..+0x83
    cOverlay    *m_overlay;      // +0x84  ctor 0; End (PS2) Free()s it first
    cLobbyDetailsDisplay();      // 0x004258d0 (PS2 __ct__20cLobbyDetailsDisplayFv 0x0032cdf0)
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x0032ce50)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x0032ce60)
    void Begin(int item, const sPoint &position, int mode);   // 0x00425900 (PS2 0x0032ce70)
    void FindMenuItemBounds();   // 0x00426330 (PS2 0x0032dc20)
    void End();                  // 0x00425d70 (PS2 0x0032d480)
    int  Update(int &result, const sEdgeControlData &ec);   // 0x00425dc0 (PS2 0x0032d500)
    void FindRaceDetailsTabBounds(sPoint &mn, sPoint &mx);  // 0x00426130 (PS2 0x0032d990)
};

// Attested size: `push 0x88; call operator new` before each of the three ctor calls in
// cMenuManager::CreateSecondaryOnlyMenuItems 0x0041c890.
LR2_CHECK(sizeof(cLobbyDetailsDisplay) == 0x88);

#endif // LR2_NETWORKMENU_H
