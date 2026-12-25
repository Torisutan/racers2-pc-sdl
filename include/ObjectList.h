#ifndef LR2_OBJECTLIST_H
#define LR2_OBJECTLIST_H

// cObjectList — the master game-object list singleton (Object Control.cpp; "Main Object List" @0x4a3170).
// Non-polymorphic: +0x00 base ptr / +0x04 count, function-static GetpObjList singleton. Method bodies are
// owned by src/object/ObjectControl.cpp; the per-frame driver (AppMainLoop.cpp) calls a subset plus three
// per-frame motion methods (StoreOldPQ/MoveAllObjects, ex-"PostMove/RenderSetup") defined in the
// Object Motion.cpp .obj (0x4e6xxx cluster; bodies in src/motion/ObjectMotion.cpp), plus RenderAll.
// Unified 2026-07-18 (was defined 2x; AppMainLoop had named 0x4a34a0/0x4a36c0/0x4a3580 RunPhysics/
// UpdateAll/EditorRefresh -- the same addresses this owner calls ValidatePhysicalAndCollidables/
// UpdateAllObjects/InitialiseAllObjects; unified to the owner's names).
struct cObject;   // forward (AddObjectToList / RemoveObjectFromList params)

class cObjectList {
public:
    int m_field0;   // +0x00 (0x578be8)
    int m_field1;   // +0x04 (0x578bec)
    cObjectList() { m_field0 = 0; m_field1 = 0; }

    static cObjectList *GetpObjList();                  // FUN_004a2dd0 (function-static getter)
    // The per-frame collidable list ValidatePhysicalAndCollidables rebuilds. STATIC DATA MEMBERS, names
    // oracle-attested (PS2 MainpCollidableList__11cObjectList / NumCollidableObjects__11cObjectList).
    static cObject    **MainpCollidableList;            // 0x00578c08
    static unsigned int NumCollidableObjects;           // 0x00578bfc
    // The master list itself. Names oracle-attested (LR2.MAP Object Control.cpp .sdata StaticBuff,
    // MainpObjectList, MaxObjects = PC 0x5499ac/b0/b4 in that order; .sbss NumOfWorldObjects first =
    // 0x578bf8, PhysicalAndCollidablesValid last = 0x578c0c).
    static int          StaticBuff;                     // 0x005499ac  non-owned/static list flag
    static cObject    **MainpObjectList;                // 0x005499b0  contiguous cObject* array
    static int          MaxObjects;                     // 0x005499b4  array capacity
    static unsigned int NumOfWorldObjects;              // 0x00578bf8  live count
    static int          PhysicalAndCollidablesValid;    // 0x00578c0c  cleared on every list mutation
    // The per-frame PHYSICAL (active) list, same builder. Names oracle-attested (LR2.MAP Object Control.cpp
    // .sbss order NumCollidableObjects, NumPhysicalObjects, MainpPhysicalList, MainpCollidableList = PC
    // 0x578bfc / 0x578c00 / 0x578c04 / 0x578c08).
    static unsigned int NumPhysicalObjects;             // 0x00578c00
    static cObject    **MainpPhysicalList;              // 0x00578c04
    // Filtered accessors over the master list: count / fetch-the-Nth object whose eObjType CATEGORY is 3,
    // whose flag bit0 @+8 is clear and whose @+0x1cc sub-object is non-null. Verified by decompiling
    // 0x004ab1c0 / 0x004ab220: BOTH read the file-scope globals (gObjectList PTR_DAT_005499b0,
    // gObjectCount DAT_00578bf8) and IGNORE `this` -- which is consistent, because cObjectList's storage
    // IS those globals (see ObjectControl.cpp). They are still MEMBERS: the OG call sequence is
    // `call GetpObjList; mov ecx,eax; call <fn>`, PROVEN by measurement -- rewriting them as free
    // functions drops cReverbHost::SetReverbParams from 97.4% to 90.4% (38 -> 35 insns, CF 100% -> 83%).
    // **NAMES NOW ORACLE-ATTESTED (2026-08-14).** The PS2 twin of cWorldRainManager::InitialiseObject
    // (0x2f3c10) calls these two as `GetNumWorldCameras__11cObjectListFv` and
    // `GetWorldCamera__11cObjectListFi` -- which also CONFIRMS the inferred filter described above, since
    // "world camera" is exactly the eObjType-category-3 object this pair walks. RENAMED to the oracle
    // names at t231 (2026-09-03), paying off the deferral recorded here and in ObjectRendering.cpp: the
    // cross-TU consumers (src/object, src/rain, src/reverb) moved in the same edit and every
    // ObjectList.h includer dir was re-gated.
    int   GetNumWorldCameras();                         // 0x004ab1c0
    void *GetWorldCamera(int i);                        // 0x004ab220
    void MoveRenderObjectsToSubFrame(float subFrame);   // 0x004aa7b0 (PS2 0x00218c30; Object Rendering.cpp)
    cObject *GetcObject(const struct String24 &name, int mode, struct cLayerMask *layer);   // 0x004a3780 (LR2.MAP, unused)
    void AddObjectToList(const cObject *obj);           // FUN_004a3290 (PS2 0x2167b0)
    void InitialiseAllObjects();                        // 0x004a3580 (LR2.MAP, unused: the PS2 build expands it)
    void ReInitialiseAllObjects();                      // FUN_004a35f0 (PS2 0x216c20)
    void ReallocList(int count);                        // FUN_004a3170 (PS2 0x216630)
    void ValidatePhysicalAndCollidables();              // FUN_004a34a0 (PS2 0x216ac0) (AppMainLoop: RunPhysics)
    void EnsureHeirarchyOrder();                        // FUN_004a33d0 (PS2 0x216970)
    void DoNetworkStoreRecall(unsigned int &val);       // FUN_004e7ae0 (PS2 0x215cd0)
    void RemoveObjectFromList(const cObject *obj);      // FUN_004a3350 (PS2 0x2168f0)
    void UpdateAllObjects(float dt);                    // 0x004a36c0 (LR2.MAP, unused: the PS2 build expands it)
    void ShutDownAllObjects();                          // 0x004a3710 (LR2.MAP, unused)
    // Per-frame motion-step methods called by the AppMainLoop driver. Bodies live in the Object Motion.cpp
    // .obj (src/motion/ObjectMotion.cpp) -- a DISTINCT .obj from this class's Object Control.cpp home.
    void StoreOldPQ();                                  // FUN_004e6a00 (PS2 StoreOldPQ__11cObjectListFv 0x217d20) [ATTESTED]
    void PassPositionInfoToCollisionSystem();           // FUN_004e6aa0 (PS2 ...__11cObjectListFv 0x217e70) [ATTESTED]
    int RespondToCollisions(struct cCollisionInfo *&contacts); // PC 0x004e6ad0, PAL 0x00217f90
    // FUN_004e67c0 is really MoveAllObjects(float) (PS2 0x217930); the arg is a float delta reinterpreted as
    // bits by the caller. Name/type reattribution to MoveAllObjects(float) is a TODO (562B REIMPL).
    void MoveAllObjects(float dt);                      // FUN_004e67c0 (PS2 MoveAllObjects__11cObjectListFf 0x217930)
    void RenderAllObjects(float subFrame);              // 0x004aa8e0 (PS2 0x00218e40, LR2.MAP RenderAllObjects__11cObjectListFf)
};

void ShutDownAllObjects();   // 0x004a3ca0 [inferred], ShutDownAllObjects on the master list (engine shutdown 0x004f6360)

#endif // LR2_OBJECTLIST_H
