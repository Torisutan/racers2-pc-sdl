#ifndef LR2_MENU_H
#define LR2_MENU_H

// Menu.cpp -- the colours of the front-end menus that other files use too. cMenuManager is in MenuCtor.h.

#include "BGRA.h"
#include "Point.h"

// The colour of the selected row: red for the second player's menus, blue for the others. Names from LR2.MAP.
extern const cBGRA NiceRedColour;    // 0x00561714
extern const cBGRA NiceBlueColour;   // 0x00561238

// How far the contents of a menu page sit from its corner. Name from LR2.MAP.
extern const sPoint MenuTabOffset;   // 0x00561758

#endif // LR2_MENU_H
