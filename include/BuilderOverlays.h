#ifndef LR2_BUILDEROVERLAYS_H
#define LR2_BUILDEROVERLAYS_H

// Builder Overlays.cpp -- tables of the builder screens' fixed graphics. PS2 oracle: the compiland has no code of its
// own, only these objects (names from LR2.MAP).
#include "BuilderCommon.h"   // sInitOverlayProps

extern sInitOverlayProps CharBuilderProps[25];                    // 0x00543f50
extern int               NumCharBuilderProps;                     // 0x005445f4
extern char              CharBuilderBackgroundTextureName[256];   // 0x005445f8
extern char              CarBuilderBackgroundTextureName[256];    // 0x005446f8
extern sInitOverlayProps ScrollingMenuProps[3];                   // 0x005447f8
extern int               NumScrollingMenuProps;                   // 0x005448c4

#endif // LR2_BUILDEROVERLAYS_H
