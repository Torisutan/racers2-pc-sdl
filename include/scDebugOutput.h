#ifndef LR2_SCDEBUGOUTPUT_H
#define LR2_SCDEBUGOUTPUT_H

// scDebug Output.cpp globals: the last collision pair handed to the debug display. Named by LR2.MAP and the
// PAL pair-query twin; set by scCollisionManager::Intersect (scPartitionerStatic.cpp, PC 0x00508a10).

struct scPhysics;
struct cCollisionObject;

extern scPhysics *pDebugStaticPhysics;        // 0x006ff034
extern scPhysics *pDebugMobilePhysics;        // 0x006ff038
extern cCollisionObject *pDebugStaticObject;  // 0x006ff03c
extern cCollisionObject *pDebugMobileObject;  // 0x006ff040

#endif // LR2_SCDEBUGOUTPUT_H