// Car Builder Overlays.cpp -- the car builder's fixed screen graphics: the tiled background, the logo strip and the
// frames of the two car views. Data only, as on the PS2.

#include "CarBuilderOverlays.h"
#include "MathsConstants.h"

// The frames of the top-down view and of the 3D view, as fractions of the screen. Names [inferred].
static const float TopDownX = 0.015f;        // 0x0053277c
static const float TopDownY = 0.315f;        // 0x00532780
static const float TopDownWidth = 0.585f;    // 0x00532784
static const float TopDownHeight = 0.5f;     // 0x00532788
static const float ThreeDX = 0.615f;         // 0x0053278c
static const float ThreeDY = 0.36f;          // 0x00532790
static const float ThreeDWidth = 0.365f;     // 0x00532794
static const float ThreeDHeight = 0.455f;    // 0x00532798


// The four lines across each frame, both ways: its edges and the inner edges of its border. Names [inferred].
#define TOPDOWN_BORDER   (TopDownWidth * 0.05f)
#define TOPDOWN_X0       TopDownX
#define TOPDOWN_X1       (TopDownX + TOPDOWN_BORDER)
#define TOPDOWN_X2       (TopDownX + TopDownWidth - TOPDOWN_BORDER)
#define TOPDOWN_X3       (TopDownX + TopDownWidth)
#define TOPDOWN_Y0       TopDownY
#define TOPDOWN_Y1       (TopDownY + TOPDOWN_BORDER)
#define TOPDOWN_Y2       (TopDownY + TopDownHeight - TOPDOWN_BORDER)
#define TOPDOWN_Y3       (TopDownY + TopDownHeight)
#define THREED_BORDER_X  (ThreeDWidth * 0.07f)
#define THREED_BORDER_Y  (ThreeDHeight * 0.07f)
#define THREED_X0        ThreeDX
#define THREED_X1        (ThreeDX + THREED_BORDER_X)
#define THREED_X2        (ThreeDX + ThreeDWidth - THREED_BORDER_X)
#define THREED_X3        (ThreeDX + ThreeDWidth)
#define THREED_Y0        ThreeDY
#define THREED_Y1        (ThreeDY + THREED_BORDER_Y)
#define THREED_Y2        (ThreeDY + ThreeDHeight - THREED_BORDER_Y)
#define THREED_Y3        (ThreeDY + ThreeDHeight)

// name, corners, tile size, colour, texture, texture corners, angle, mode, flags, layer
sInitOverlayProps CarBuilderProps[26] =   // 0x005461b8
{
    { "BackBottom", 0.0f, 0.25f, 1.0f, 1.0f, 0.1f, 0.125f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 2, 4 },
    { "BackTop", 0.0f, 0.0f, 1.0f, 0.13f, 0.1f, 0.13f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\blue_peg_tile.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 2, 4 },
    { "RacersLogo1", 0.0f, 0.0f, 0.1f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 01.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "RacersLogo2", 0.1f, 0.0f, 0.2f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 02.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "RacersLogo3", 0.2f, 0.0f, 0.3f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 03.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "RacersLogo4", 0.3f, 0.0f, 0.4f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car Builder logo 04.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "RacersLogo5", 0.4f, 0.0f, 0.5f, 0.13f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Car Builder Bits\\LR2 Logo\\Car builder logo 05.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "BricksLeft", 0.03f, 0.82f, 0.08f, 0.887f, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Car Builder Bits\\square brick logo.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0, 6 },
    { "TopDown0", TOPDOWN_X0, TOPDOWN_Y0, TOPDOWN_X1, TOPDOWN_Y1, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "TopDown1", TOPDOWN_X1, TOPDOWN_Y0, TOPDOWN_X2, TOPDOWN_Y1, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "TopDown2", TOPDOWN_X2, TOPDOWN_Y0, TOPDOWN_X3, TOPDOWN_Y1, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "TopDown3", TOPDOWN_X0, TOPDOWN_Y1, TOPDOWN_X1, TOPDOWN_Y2, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "TopDown4", TOPDOWN_X1, TOPDOWN_Y1, TOPDOWN_X2, TOPDOWN_Y2, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "TopDown5", TOPDOWN_X2, TOPDOWN_Y1, TOPDOWN_X3, TOPDOWN_Y2, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "TopDown6", TOPDOWN_X0, TOPDOWN_Y2, TOPDOWN_X1, TOPDOWN_Y3, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "TopDown7", TOPDOWN_X1, TOPDOWN_Y2, TOPDOWN_X2, TOPDOWN_Y3, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "TopDown8", TOPDOWN_X2, TOPDOWN_Y2, TOPDOWN_X3, TOPDOWN_Y3, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD0", THREED_X0, THREED_Y0, THREED_X1, THREED_Y1, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD1", THREED_X1, THREED_Y0, THREED_X2, THREED_Y1, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD2", THREED_X2, THREED_Y0, THREED_X3, THREED_Y1, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD3", THREED_X0, THREED_Y1, THREED_X1, THREED_Y2, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD4", THREED_X1, THREED_Y1, THREED_X2, THREED_Y2, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD5", THREED_X2, THREED_Y1, THREED_X3, THREED_Y2, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD6", THREED_X0, THREED_Y2, THREED_X1, THREED_Y3, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD7", THREED_X1, THREED_Y2, THREED_X2, THREED_Y3, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
    { "ThreeD8", THREED_X2, THREED_Y2, THREED_X3, THREED_Y3, 0.0f, 0.0f, 0xff, 0xff, 0xff, 0xff,
      "Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 7, 0, 5 },
};
int NumCarBuilderProps = sizeof(CarBuilderProps) / sizeof(CarBuilderProps[0]);   // 0x005468a0
