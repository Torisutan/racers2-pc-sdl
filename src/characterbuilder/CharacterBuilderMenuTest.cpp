// Character Builder Menu Test.cpp -- the rows and the parts of the character builder's scrolling menu. Data only, as on
// the PS2 (names from LR2.MAP).

#include "CharacterBuilderMenuTest.h"
#include "MathsConstants.h"   // TWOPI: this compiland's copy is 0x00570ce8

// row, id, text, sInitScrollingMenuTier::f70
sInitScrollingMenuTier CharacterBuilderMenuTiers[5] =   // 0x00544b98
{
    { 0, -1, 83, 1 },
    { 1, 0, 84, 1 },
    { 2, 1, 85, 1 },
    { 3, 2, 86, 1 },
    { 4, 3, 87, 0 },
};
int NumCharacterBuilderMenuTiers = sizeof(CharacterBuilderMenuTiers) / sizeof(CharacterBuilderMenuTiers[0]);   // 0x00544be8

// row, next row, part, icon, model, car, f18, text, f20, scale, f28, y offset, column ids
cScrollingMenu::sInitScrollingMenuItem CharacterBuilderMenuItems[34] =   // 0x00544bf0
{
    { 0, 1, 0, "Game Data\\Frontend\\Body Parts\\head_goofy.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 0, 1, 1, "Game Data\\Frontend\\Body Parts\\head_sanister.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 0, 1, 2, "Game Data\\Frontend\\Body Parts\\head_rock_raider.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 0, 1, 3, "Game Data\\Frontend\\Body Parts\\head_man.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 0, 1, 4, "Game Data\\Frontend\\Body Parts\\head_jack.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 0, 1, 5, "Game Data\\Frontend\\Body Parts\\head_girl2.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 0, 1, 6, "Game Data\\Frontend\\Body Parts\\head_girl1.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 0, 1, 7, "Game Data\\Frontend\\Body Parts\\head_ice_queen.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 1, 2, 0, "Game Data\\Frontend\\Body Parts\\hat_workman.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 1, 2, 1, "Game Data\\Frontend\\Body Parts\\hat_bush.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 1, 2, 2, "Game Data\\Frontend\\Body Parts\\hat_cap.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 1, 2, 3, "Game Data\\Frontend\\Body Parts\\hat_fireman.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 1, 2, 4, "Game Data\\Frontend\\Body Parts\\hat_helmet1.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 1, 2, 5, "Game Data\\Frontend\\Body Parts\\hat_helmet2.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 1, 2, 6, "Game Data\\Frontend\\Body Parts\\hat_stunt.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 1, 2, 7, "Game Data\\Frontend\\Body Parts\\hat_arctic.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 2, 3, 0, "Game Data\\Frontend\\Body Parts\\torso_captain_ross.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 2, 3, 1, "Game Data\\Frontend\\Body Parts\\torso_girl.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 2, 3, 2, "Game Data\\Frontend\\Body Parts\\torso_goofy.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 2, 3, 3, "Game Data\\Frontend\\Body Parts\\torso_pilot.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 2, 3, 4, "Game Data\\Frontend\\Body Parts\\torso_rock_raider.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 2, 3, 5, "Game Data\\Frontend\\Body Parts\\torso_sheriff.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 2, 3, 6, "Game Data\\Frontend\\Body Parts\\torso_space_ranger.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 2, 3, 7, "Game Data\\Frontend\\Body Parts\\torso_workman.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 3, 4, 0, "Game Data\\Frontend\\Body Parts\\legs_yellow_black.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 3, 4, 1, "Game Data\\Frontend\\Body Parts\\legs_red.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 3, 4, 2, "Game Data\\Frontend\\Body Parts\\legs_orange.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 3, 4, 3, "Game Data\\Frontend\\Body Parts\\legs_green.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 3, 4, 4, "Game Data\\Frontend\\Body Parts\\legs_grey_grey.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 3, 4, 5, "Game Data\\Frontend\\Body Parts\\legs_brown.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 3, 4, 6, "Game Data\\Frontend\\Body Parts\\legs_blue_black.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 3, 4, 7, "Game Data\\Frontend\\Body Parts\\legs_black_grey.tga", 0, 0, 0, -1, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 4, -1, 0, "Game Data\\Frontend\\Ch Builder Bits\\tick.tga", 0, 0, 0, 87, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 4, 0, 1, "Game Data\\Frontend\\Ch Builder Bits\\cross2.tga", 0, 0, 0, 88, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
};
int NumCharacterBuilderMenuItems = sizeof(CharacterBuilderMenuItems) / sizeof(CharacterBuilderMenuItems[0]);   // 0x005454f8
