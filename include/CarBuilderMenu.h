#ifndef LR2_CARBUILDERMENU_H
#define LR2_CARBUILDERMENU_H

// Car Builder Menu.cpp -- the car builder's scrolling menu, as tables. PS2 oracle: the compiland has no code of its
// own, only these objects (names from LR2.MAP).
#include "BuilderCommon.h"   // sInitScrollingMenuTier, cScrollingMenu::sInitScrollingMenuItem

extern sInitScrollingMenuTier CarBuilderMenuTiers[12];                    // 0x00545b70
extern int                    NumCarBuilderMenuTiers;                     // 0x00545c30
extern const char                *BrickTypeIconFileNames[6];                  // 0x00545c34
extern cScrollingMenu::sInitScrollingMenuItem CarBuilderMenuItems[13];    // 0x00545c50
extern int                    NumCarBuilderMenuItems;                     // 0x00545fc4

#endif // LR2_CARBUILDERMENU_H
