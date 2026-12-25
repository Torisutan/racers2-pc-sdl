#ifndef LR2_BRICKBUILDER_H
#define LR2_BRICKBUILDER_H

#include "RaceData.h"   // sCarCreationData (the +0x1a8 creation wrapper)
#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// Brick Builder.cpp — cBrickManager (the car-builder brick placement + collision grid).
// PS2 oracle: Brick Builder.cpp (LR2.MAP). Anchored via the GetMemory tag
// "Voxel array for brick builder collision" @0x0053e1a4 (ref 0x004020a2 in InitialiseGrid).
// PC cluster ~0x00401f80-0x004022xx.
//
// Layout (partial, from PC disasm): currentBrickIndex @+0x100 (-1 = none), currentBrick @+0x104
// (cBrick*; uniqueID @+0xcc); grid dims (bytes) @+0x544/0x545/0x546; gridSize @+0x548;
// voxel grid @+0x54c.

struct cBrick;   // opaque
#include "UniqueBlocks.h"   // sBCDGridVector (4-byte voxel coord) -- now needs to be COMPLETE, since
                           // cBrickManager carries an ARRAY of them at +0x70. Owner keeps the definition.

#include "MemorySystem.h"   // cMemorySystem::GetMemorySys / FreeMemory (ShutDownObject frees the brick-list buffer @+0x6c)

// (cLegoBrickUtils::DestroyALegoBrick 0x004042a0 is declared in include/LegoBrickUtils.h.)

// A cLegoBrickObject receiver view (the bricks the manager owns). Only the methods reached from this TU are
// declared (masked-reloc thiscalls). Brick state-flags word lives @brick+0x8.
#include "Maths.h"   // Vector (gridPos; MoveThisBrick's delta)
#include "LegoBricks.h"   // cLegoBrickObject -- the REAL class this TU's brick pointers point at
                         // (the former per-TU `cLegoBrickObject` was a second name for it).


// The brick manager's spawn descriptor: the object record, then the four values cCarBuilderManager::Initialise
// 0x00467ba0 stores at +0x34..+0x48 and the cBrickManager constructor reads back. Names [inferred].
struct sInitBrickManager : sInitCObject {
    int            worldMask;  // +0x34
    Vector         gridPos;    // +0x38
    sBCDGridVector dims;       // +0x44
    sBCDGridVector originCell; // +0x48
    sInitBrickManager(const sInitCObject &object, int worlds, const Vector &pos, const sBCDGridVector &size,
                      const sBCDGridVector &centre)
        : sInitCObject(object), worldMask(worlds), gridPos(pos), dims(size), originCell(centre) {}
};

// cBrickManager::sBrickBounds -- the integer AABB GetBrickBounds fills in. NESTED inside cBrickManager,
// which is not a guess: the twin's mangling is
// GetBrickBounds__13cBrickManagerFiiRC14sBCDGridVectorRQ213cBrickManager12sBrickBounds, and `Q2` is the
// GNU-v2 nesting qualifier. Only the X and Z members are read by FlagCoveredBricks (hence
// "BricksCoincideInXZ"); the Y pair is named by position and is [inferred].
struct cBrickManager : cObject {
    // Expanded at its only call site, cCarBuilderManager::Initialise (0x00467c57..0x00467d0c).
    cBrickManager(sInitBrickManager &init)
        : cObject(9, &init, 0), gridStepXZ(0.4f), gridStepY(0.16f), worldMask(init.worldMask), escapeReady(0),
          gridPos(init.gridPos), originCell(init.originCell), dims(init.dims) {}
    virtual ~cBrickManager();
    struct sBrickBounds {
        int minX;   // +0x00
        int minY;   // +0x04  [inferred -- unread by the callers seen so far]
        int minZ;   // +0x08
        int maxX;   // +0x0c
        int maxY;   // +0x10  [inferred]
        int maxZ;   // +0x14

        // [inferred] cells covered on each axis; the same three lines stood in seven places of Brick Builder.cpp.
        void GetSize(sBCDGridVector &size) const
        {
            size.x = (unsigned char)(maxX - minX + 1);
            size.y = (unsigned char)(maxY - minY + 1);
            size.z = (unsigned char)(maxZ - minZ + 1);
        }
    };

    // +0x58/+0x5c -- world size of ONE grid step. MoveSelectedBrick (0x00401e00) scales dx and dz by +0x58
    // and dy by +0x5c before MoveThisBrick, so X and Z share a step and Y has its own. Names [inferred].
    float          gridStepXZ;         // +0x58
    float          gridStepY;          // +0x5c
    int            worldMask;          // +0x60  one bit per world whose bricks may be used (InitialiseObject) [inferred]
    // +0x64 -- the brick-LIST count that drives the brickList walk. NAMED 2026-08-01 from
    // FlagCoveredBricks, whose loop bound is `*(int *)(this + 100)`. DISTINCT from numActiveBricks at
    // +0x68 below; split out of the existing padding so nothing moves.
    int            brickListCount;     // +0x64
    int            numActiveBricks;    // +0x68  (# active bricks -> copied into escapeCount)
    cLegoBrickObject **brickList;     // +0x6c  (array of brick ptrs, indexed by currentBrickIndex)
    // +0x70 -- one grid coordinate per brick slot, walked in lockstep with brickList (the loop advances
    // this by 4 and brickList by one pointer per iteration). 36 entries, matching the 36 bricks of brickList.
    sBCDGridVector brickGrid[(0x100 - 0x70) / 4];   // +0x70
    int            currentBrickIndex;  // +0x100
    // +0x104 -- the selected brick. Typed as the REAL brick class (every body reads cLegoBrickObject fields
    // through it: +0xb4 flags, +0xcc unique id, +0xd0 rotation; was the opaque `cBrick *` + casts).
    cLegoBrickObject *currentBrick;    // +0x104
    // +0x108 -- four wheel objects for each of the nine wheel models, as in cCarDisplay::m_wheels. Name [inferred].
    cGeneralStatic *wheelObjects[9][4];
    int            fadingBrickIdx;     // +0x198  (index of the brick currently doing the fade effect; -1 = none)
    cLegoBrickObject *field_19c;       // +0x19c  the settled brick (SelectNextBrick stores the selection when its block type is 0); PositionCurrentBrickInBestPos skips the re-fade for it
    // +0x1a0 -- the cLegoUniqueBlocks database this manager builds against. NAMED 2026-08-01 from
    // ChangeBrickToNewUniqueBlock, which reads its block count at +0x27a0c and indexes its per-block
    // records (stride 0x13c) through it. Split out of the existing padding, so nothing moves.
    cLegoUniqueBlocks *uniqueBlocks;   // +0x1a0
    int            field_1a4;          // +0x1a4
    // +0x1a8 -- the creation wrapper StoreOutCarCreationData packs the build into (0x2f4 bytes, ends at +0x49c).
    // cCarBuilderManager::SaveCarToGarage copies it whole into gpGameData->m_savedCars. Name [inferred].
    // An array of one: Initialise 0x00467ba0 calls the vector constructor iterator for its bricks (0x00467ccf). VC6 only
    // leaves that call standing inside another array's expanded iterator; a plain member's is expanded to nothing.
    sCarCreationData m_creation[1];    // +0x1a8
    int            escapeReady;        // +0x49c (set to 1 once the escape list is built)
    int            escapeCount;        // +0x4a0
    cLegoBrickObject *escapeList[36];  // +0x4a4  (the built escape list; filled from currentBrick)
    Vector         gridPos;            // +0x534  world position of originCell [inferred]
    sBCDGridVector originCell;         // +0x540  grid cell that sits at gridPos [inferred]
    sBCDGridVector dims;               // +0x544  grid size in cells
    unsigned int   gridSize;           // +0x548
    unsigned char *grid;               // +0x54c

    // 0x00402680 (PS2 GetBrickBounds__13cBrickManagerFiiRC14sBCDGridVectorRQ2...12sBrickBounds)
    void GetBrickBounds(int a, int b, const sBCDGridVector &g, sBrickBounds &out);
    // 0x00402470 (PS2 BricksCoincideInXZ__13cBrickManagerFiiRC14sBCDGridVectoriiRC14sBCDGridVector)
    int  BricksCoincideInXZ(int a, int b, const sBCDGridVector &g,
                            int c, int d, const sBCDGridVector &h);
    // NOTE: FlagCoveredBricks itself is ALREADY declared further down as [declared-only]; it is now DEFINED
    // in src/brick/BrickBuilder.cpp. Do not add a second declaration here.
    virtual void ShutDownObject();           // ShutDownObject, 0x00401420 (slot 7) base + grid + shut down/delete 36 bricks + destroy + free
    virtual int GetObjectSize() { return 0x550; }              // 0x00467da0
    int  GetCurrentBrickUniqueID();    // 0x00402050
    virtual void InitialiseObject();           // InitialiseObject, 0x004011b0 (vtable slot 4; PS2 0x2bdad0)
    void InitialiseGrid();             // 0x00402070
    void ClearGrid();                  // 0x004020c0
    void ShutDownGrid();               // 0x004020f0
    void CreateEscapeList();           // 0x004033c0 (PS2 0x002c0d90)
    int  DeactivateCurrentBrick();             // 0x00401bd0 (PS2 0x002beae0)
    void CycleThruActiveBricks(int dir);       // 0x00401cb0 (declared-only here)
    void RemoveCurrentBrick();                 // 0x004021d0 (PS2 0x2bf390) — remove the selected brick from the grid
    void RemoveBrickFromGrid(int id, int rot, const sBCDGridVector& gv);        // 0x00402a10
    void FlagCoveredBricks(int id, int rot, const sBCDGridVector& gv, int flag);// 0x00402350
    int  CheckBrickCollision(int col, int flags, const sBCDGridVector& pos);  // 0x00402b70
    unsigned FindBestGridPos(int col, int flags, sBCDGridVector& pos, int store); // 0x00402d70 (PS2 0x2c04e0)
    int  PlaceCurrentBrick();                                                   // 0x00402110 (PS2 0x2bf230)
    // 0x00402770 -- inverse of the above: convert a world position into the collision-grid
    // coordinate. Declared-only; its callers are 0x00401db0 (ApplyBrickPosition) and 0x00402220
    // (PositionCurrentBrickInBestPos). Named from LR2.MAP / PS2 GetGridPosFromWorldPos.
    void GetGridPosFromWorldPos(const Vector &pos, sBCDGridVector &out);   // 0x00402770 [declared-only]
    void GetWorldPosFromGridPos(Vector &out, const sBCDGridVector &gv);         // 0x00402820
    void PositionCurrentBrickInBestPos(const Vector &pos, int snap);            // 0x00402220
    void AddBrickToGrid(int col, int flags, const sBCDGridVector &gv);          // 0x004028b0
    void ClearBrickManager();                        // 0x00401ee0 (PS2 0x2beef0)
    void DeselectCurrentBrick();                     // 0x00401b80 (PS2 0x2bea90)
    // 0x00403060 (PS2 StoreOutCarCreationData__13cBrickManagerFi) -- pack the active bricks into the
    // creation wrapper at +0x1a8; when `save` is non-zero also write it to
    // "Game Data\\Car Builder\\saved.ccd" (0x0053e1cc) as 0x2f4 bytes. That write SIZES the record:
    // sBrickCreationWrapper is 0x2f4 bytes, cross-confirmed by the PS2 bank stride of 0xbd ints.
    void StoreOutCarCreationData(int save);
    // 0x004031e0 -- fill the creation wrapper's bounding box from the records it already holds.
    void CalcCarBounds(sBrickCreationWrapper *car);
    int  CheckBrickPins(int id, int rot, const sBCDGridVector &pos);    // 0x00402eb0 (PS2 0x2c0770)
    // 0x00403380 (PS2 0x2c0d30) -- read a .ccd file into a creation record
    static void LoadInCarCreationData(const sFileName &name, sBrickCreationWrapper *car);
    // Seat position of the currently-selected chassis, optionally offset by the record's own
    // seat delta. PS2 GetCurrentChassisSeatPos__13cBrickManagerFR6Vectori.
    int  GetCurrentChassisSeatPos(Vector &out, int addOffset);   // 0x00401f80
    // 0x00401490 (PS2 Update__13cBrickManagerFfR16sEdgeControlData) -- vtable slot 6.
    void Update(float dt, struct sEdgeControlData &edge);
    // 0x00401db0 -- NAME IS OURS: LR2.MAP has no row in this slot (the PS2 inlined it into
    // PositionCurrentBrickInBestPos) and no address-less symbol names it either. Non-virtual, and
    // cBrickManager has no base, so nothing can be hidden.
    void ApplyBrickPosition(void *pos, int alsoMove);  // 0x00401db0 [name OURS]
    void MoveSelectedBrick(int dx, int dy, int dz);  // 0x00401e00 (PS2 0x2beda0)
    void RotateSelectedBrick(int delta);             // 0x00401e90 (PS2 0x2bee90)
    // RETURN TYPE CORRECTED 2026-08-01 from void to int: the OG sets eax on every path (0 on the
    // three early rejects, 1 on success). Its one caller discards the result, which is why the
    // declared-only version could get away with void -- but the definition cannot.
    int  ChangeBrickToNewUniqueBlock(int id, int rotation);  // 0x004016c0 (PS2 0x2be300)
    int  ActivateANewBrick(int id, int rotation);            // 0x00401830 (PS2 0x2be4e0) 0 = no free brick
    int GetCurrentChassisUniqueID();                                    // LR2.MAP, unused; return type [inferred]
    void PositionSelectedBrick(Vector &, int);                          // LR2.MAP, unused; return type [inferred]
};

extern sFileName UniqueBrickNamesWorldSpecific[5];   // 0x00553140
extern sFileName UniqueBrickNamesGeneric;            // 0x005537e8

#endif // LR2_BRICKBUILDER_H
