#ifndef LR2_CHARACTERBUILDERMENUTEST_H
#define LR2_CHARACTERBUILDERMENUTEST_H

// Character Builder Menu Test.cpp -- tables cCharacterBuilderManager::BuildScrollingMenu fills the menu from. PS2
// oracle: the compiland has no code of its own, only these objects (names from LR2.MAP).
#include "BuilderCommon.h"   // sInitScrollingMenuTier, cScrollingMenu

extern sInitScrollingMenuTier CharacterBuilderMenuTiers[5];                    // 0x00544b98
extern int                    NumCharacterBuilderMenuTiers;                    // 0x00544be8
extern cScrollingMenu::sInitScrollingMenuItem CharacterBuilderMenuItems[34];   // 0x00544bf0
extern int                    NumCharacterBuilderMenuItems;                    // 0x005454f8

#endif // LR2_CHARACTERBUILDERMENUTEST_H
