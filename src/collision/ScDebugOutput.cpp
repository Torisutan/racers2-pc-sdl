// scDebug Output.cpp (LR2.MAP): the collision system's debug display. The functions the map lists for it (Draw of a triangle, a
// box and a collision, DrawPartitionInfo, DrawBranch) are unused there and not in retail. What is left of the .obj is the
// start-up code 0x00511ff0..0x0051200e and the data 0x006ff030..0x006ff043, both alone among libvorbis objects.
#include "scDebugOutput.h"
#include "MathsConstants.h"     // TWOPI: this compiland's copy is 0x006ff030

// The initialisers are written out in the original: VC6 keeps only such variables in the order of the file, and both the
// PC and the PS2 build have these four in this order.
scPhysics *pDebugStaticPhysics = 0;        // 0x006ff034
scPhysics *pDebugMobilePhysics = 0;        // 0x006ff038
cCollisionObject *pDebugStaticObject = 0;  // 0x006ff03c
cCollisionObject *pDebugMobileObject = 0;  // 0x006ff040
