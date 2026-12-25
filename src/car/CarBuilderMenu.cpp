// Car Builder Menu.cpp -- the car builder's scrolling menu: its tiers and the fixed items on them. Bricks and saved
// cars are added at run time (Car Builder Manager.cpp). Data only, as on the PS2.

#include "CarBuilderMenu.h"
#include "MathsConstants.h"

// tier, the tier above, text, flag (roles [inferred])
sInitScrollingMenuTier CarBuilderMenuTiers[12] =   // 0x00545b70
{
    {  0, -1,     3, 0 },
    {  1,  0,  0x59, 1 },
    {  9,  0,  0x59, 0 },
    {  2,  0,  0x5a, 0 },
    {  3,  2,  0x5b, 1 },
    {  4,  2,  0x5c, 1 },
    {  5,  2,  0x5c, 1 },
    {  6,  2,  0x5c, 1 },
    {  7,  2,  0x5d, 1 },
    {  8,  2,  0x5e, 1 },
    { 10, -1,     3, 0 },
    { 11, 10, 0x216, 1 },
};
int NumCarBuilderMenuTiers = sizeof(CarBuilderMenuTiers) / sizeof(CarBuilderMenuTiers[0]);   // 0x00545c30

const char *BrickTypeIconFileNames[6] =   // 0x00545c34
{
    "Game Data\\Frontend\\Car Builder Bits\\Meshes for headers\\car icon.MD2",
    "Game Data\\Frontend\\Car Builder Bits\\square brick logo PC.tga",
    "Game Data\\Frontend\\Car Builder Bits\\sloped brick logo PC.tga",
    "Game Data\\Frontend\\Car Builder Bits\\weird brick logo PC.tga",
    "Game Data\\Frontend\\Car Builder Bits\\windows logo PC.tga",
    "Game Data\\Frontend\\Car Builder Bits\\trim logo PC.tga",
};

// tier, the tier it opens (role [inferred]), id, texture, model, car, f18, text, f20, scale, f28, y offset, column ids
cScrollingMenu::sInitScrollingMenuItem CarBuilderMenuItems[13] =   // 0x00545c50
{
    {  0,  2,   1, "Game Data\\Frontend\\Car Builder Bits\\Chassis logo.tga", 0, 0, 0, 0x5f, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  0,  1,   0, 0, "Game Data\\Frontend\\Car Builder Bits\\Meshes for headers\\garage.MD2", 0, 1, 0x60, -1, 1.4f, 0xe1, 0.0f, { -1, -1, -1, -1, -1 } },
    {  9, -1,   0, "Game Data\\Frontend\\Ch Builder Bits\\tick.tga", 0, 0, 0, 0x57, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  9, -1,   1, "Game Data\\Frontend\\Ch Builder Bits\\cross2.tga", 0, 0, 0, 0x58, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  2,  3,   0, 0, BrickTypeIconFileNames[0], 0, 1, -1, -1, 1.5f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  2,  4,   1, BrickTypeIconFileNames[1], 0, 0, 0, -1, -1, 1.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  2,  5,   2, BrickTypeIconFileNames[2], 0, 0, 0, -1, -1, 2.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  2,  6,   3, BrickTypeIconFileNames[3], 0, 0, 0, -1, -1, 2.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  2,  7,   4, BrickTypeIconFileNames[4], 0, 0, 0, -1, -1, 1.5f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  2,  8,   5, BrickTypeIconFileNames[5], 0, 0, 0, -1, -1, 2.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    {  2,  9, 999, "Game Data\\Frontend\\Ch Builder Bits\\tick.tga", 0, 0, 0, 0x57, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 10, -1,   0, "Game Data\\Frontend\\Ch Builder Bits\\tick.tga", 0, 0, 0, 0x217, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
    { 10, -1,   1, "Game Data\\Frontend\\Ch Builder Bits\\cross2.tga", 0, 0, 0, 0x218, -1, 0.0f, 0, 0.0f, { -1, -1, -1, -1, -1 } },
};
int NumCarBuilderMenuItems = sizeof(CarBuilderMenuItems) / sizeof(CarBuilderMenuItems[0]);   // 0x00545fc4
