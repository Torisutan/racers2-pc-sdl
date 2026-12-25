// Builder Overlays.cpp -- the character builder's fixed screen graphics, the two background textures and the backdrop
// of the scrolling menu. Data only, as on the PS2 (names from LR2.MAP).

#include "BuilderOverlays.h"
#include "MathsConstants.h"   // TWOPI: this compiland's copy is 0x00570ce4

// name, corners, tile size, colour, texture, texture corners, angle, mode, flags, layer
sInitOverlayProps CharBuilderProps[25] =   // 0x00543f50
{
    { "b0", 0.0f, 0.25f, 1.0f, 1.0f, 0.1f, 0.125f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 2, 4 },
    { "b1", 0.0f, 0.0f, 1.0f, 0.13f, 0.1f, 0.13f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 2, 4 },
    { "racers_logo1", 0.0f, 0.0f, 0.1f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 01.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "racers_logo2", 0.1f, 0.0f, 0.2f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 02.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "racers_logo3", 0.2f, 0.0f, 0.3f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 03.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "racers_logo4", 0.3f, 0.0f, 0.4f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 04.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "racers_logo5", 0.4f, 0.0f, 0.5f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\LR2 Logo\\Ch Builder logo 05.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "fig0", 0.05f, 0.33f, 0.0675f, 0.3625f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "fig1", 0.0675f, 0.33f, 0.3825f, 0.3625f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "fig2", 0.3825f, 0.33f, 0.4f, 0.3625f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "fig3", 0.05f, 0.3625f, 0.0675f, 0.9475f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "fig4", 0.0675f, 0.3625f, 0.3825f, 0.9475f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "fig5", 0.3825f, 0.3625f, 0.4f, 0.9475f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "fig6", 0.05f, 0.9475f, 0.0675f, 0.98f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "fig7", 0.0675f, 0.9475f, 0.3825f, 0.98f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "fig8", 0.3825f, 0.9475f, 0.4f, 0.98f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part0", 0.58f, 0.33f, 0.59749997f, 0.36080003f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part1", 0.59749997f, 0.33f, 0.8125f, 0.36080003f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part2", 0.8125f, 0.33f, 0.83f, 0.36080003f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part3", 0.58f, 0.36080003f, 0.59749997f, 0.7392f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part4", 0.59749997f, 0.36080003f, 0.8125f, 0.7392f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part5", 0.8125f, 0.36080003f, 0.83f, 0.7392f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part6", 0.58f, 0.7392f, 0.59749997f, 0.77f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part7", 0.59749997f, 0.7392f, 0.8125f, 0.77f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "part8", 0.8125f, 0.7392f, 0.83f, 0.77f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
};
int NumCharBuilderProps = sizeof(CharBuilderProps) / sizeof(CharBuilderProps[0]);   // 0x005445f4

char CharBuilderBackgroundTextureName[256] = "Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga";   // 0x005445f8
char CarBuilderBackgroundTextureName[256] = "Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga";   // 0x005446f8

sInitOverlayProps ScrollingMenuProps[3] =   // 0x005447f8
{
    { "icon_background", 0.0f, 0.13f, 1.0f, 0.38f, 0.1f, 0.125f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 2, 0 },
    { "icon_background_trans0", 0.0f, 0.13f, 1.0f, 0.25f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xc0,
      "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 1 },
    { "string_background", 0.0f, 0.25f, 1.0f, 0.3f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Common\\Textures\\bricktile_1_black.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 5 },
};
int NumScrollingMenuProps = sizeof(ScrollingMenuProps) / sizeof(ScrollingMenuProps[0]);   // 0x005448c4
