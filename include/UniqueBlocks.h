#ifndef LR2_UNIQUEBLOCKS_H
#define LR2_UNIQUEBLOCKS_H
#include "LayoutCheck.h"

#include "Object.h"     // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)
#include "FileName.h"   // sFileName -- the 0x80-byte base of sUniqueBlockDataFromUBFile (see below)
#include "Maths.h"      // Vector (record seat offset)

// Unique Blocks.cpp — cLegoUniqueBlocks: a lookup table of "unique block" records (special buildable
// pieces). Fixed-stride record array (stride 0x13c) starting at this+0x1fc, count at this+0x1f8. Each
// indexed getter bounds-checks then reads a record field. PS2 oracle: Unique Blocks.cpp (0x2c1dd0-...).
// PC getter cluster 0x00404830-0x00404a10, anchored via the assert string
// "invalid name ID in uniqueblocknames" @0x0053e320 (Fatal = FUN_004ab2a0).
//
// record fields (this + 0x??? + idx*0x13c): +0x1fc active, +0x328 brickScale(float), +0x32c oriIndex,
// +0x330 brickOffset(float), +0x334 worldMask.


// cBrickCollisionData (Brick Collision.cpp) — the per-world collision database owned by cLegoUniqueBlocks
// (@this+0x27a04). Ctor stores the owner @+0 and allocates a 140000-byte voxel-flag grid @+4; the teardown
// calls the non-virtual dtor directly then explicitly frees the object (the OG's ~ + op-delete pair, not a
// ??_G thunk). owner is a raw ptr view (the grid alloc lives in BrickCollision.cpp, which adds MemorySystem.h).
class cLegoUniqueBlocks;   // owner (defined below)

// sBCDGridVector (Brick Collision.cpp) — a voxel-grid coordinate: 3 unsigned-byte axes (x,y,z) + 1 pad byte, so
// a whole vector copies as one dword. RotateGridCoords maps input coords through a 90-degree orientation.
// INLINE DEFAULT CTOR zeroing x,y,z (not w) -- evidence 04.12.2026: OG GetVoxelFlags 0x004036d0 byte-zeroes
// BOTH of its sBCDGridVector locals (dims too, right before the dword copy overwrites it), and the inlined
// cBrickManager ctor in cCarBuilderManager::Initialise runs a 36 x 3-byte zero loop over brickGrid[36].
// UNSIGNED: AddBrickToGrid 0x004028b0 / RemoveBrickFromGrid 0x00402a10 compare the axes with jb/jbe, and
// GetBrickBounds 0x00402680 / GetVoxelFlags 0x004036d0 widen them with zero extension.
struct sBCDGridVector {
    unsigned char x, y, z, w;
    sBCDGridVector() { x = 0; y = 0; z = 0; }
    // [inferred] Car Builder.cpp's grid constants (start-up code 0x00467520, 0x00467550) set the same three bytes.
    sBCDGridVector(unsigned char gx, unsigned char gy, unsigned char gz) { x = gx; y = gy; z = gz; }
};   // 4 bytes

// sBlockCollisionHeader [inferred name] -- the head of one block's collision file as
// ReadBrickCollisionData (PS2 0x002d37f0) reads it whole into the grid buffer; the voxel bytes follow at +0xc
// (ReadBrickCollisionData stores header+0xc as the block's voxel pointer). Field roles from GetBrickBounds
// (PS2 0x002bfa90: min = gridPos - extent, max = min + dims - 1) and GetVoxelFlags (dims @+8).
struct sBlockCollisionHeader {
    // +0x00  Never read by the bodies seen so far. Bytes, because the files lie one behind the other in the buffer and many have odd
    // sizes, so the structure starts anywhere.
    unsigned char  _unk00[4];
    sBCDGridVector extent;      // +0x04  [inferred] anchor offset of the block inside its own grid
    sBCDGridVector dims;        // +0x08  grid dimensions (x,y,z)
};
static_assert(sizeof(sBlockCollisionHeader) == 12 && alignof(sBlockCollisionHeader) == 1, "the head of the file, at any address");

struct cBrickCollisionData {
    cLegoUniqueBlocks *owner;   // +0x00  owning cLegoUniqueBlocks
    void              *grid;    // +0x04  140000-byte voxel-flag buffer (high heap)
    // LAYOUT 04.12.2026 from PS2 ReadBrickCollisionData: +8 = owner's block count (owner+0x1f8), then
    // per block a header pointer (+0xc) and a voxel pointer (+0x80c = header+0xc); 0 for inactive blocks.
    // sizeof 0x100c = the OG's operator new size (UniqueBlocks.cpp InitialiseObject).
    int                    m_numBlocks;          // +0x008
    sBlockCollisionHeader *m_headers[0x200];     // +0x00c
    unsigned char         *m_voxels[0x200];      // +0x80c
    cBrickCollisionData(cLegoUniqueBlocks *owner);   // 0x004034e0 (PS2 cBrickCollisionData 0x002d3670)
    ~cBrickCollisionData();     // 0x00403510
    void ReadBrickCollisionData();   // 0x004035d0 (PS2 ReadBrickCollisionData__19cBrickCollisionDataFv)
    static void RotateGridCoords(const sBCDGridVector &dims, sBCDGridVector &out,
                                 const sBCDGridVector &in, int ori);   // 0x00403530 (PS2 0x002d3720; static, __cdecl)
    const unsigned char *GetVoxelFlags(int block, int rot, const sBCDGridVector &pos);   // 0x004036d0 (PS2 0x002d3930)
    // 0x00403770 -- the 25-byte thiscall FORWARDER over GetVoxelFlags that the voxel-grid walkers call:
    // `e8 e50d0000` @0x00402986 and `e8 850c0000` @0x00402ae6, each preceded by `8b 4c 24 1c`
    // mov ecx,[esp+0x1c] (the collisionData spill) so the RECEIVER IS THIS CLASS -- the body hands ECX
    // straight on to a cBrickCollisionData thiscall. Its whole body is `8b 44 24 0c` `8b 54 24 08` `50`
    // `8b 44 24 08` `52` `50` `e8 4cffffff` (call 0x004036d0) -- the same triple in the same order --
    // then `8a 00` mov al,[eax] and `c2 0c 00` RET 0xc @0x00403786. THREE stack args, proven by its OWN
    // ret and not the callee's; this in ECX; and it hands back the flag BYTE at the cell rather than
    // the address GetVoxelFlags returns, which is how both callers use it (`0a c8` or cl,al
    // @0x0040298d; `84 c0` test al,al @0x00402aeb).
    // NAME: repo-local, deliberately NOT the oracle's. LR2.MAP:10893 carries the same-arity sibling
    // `FindVoxelFlags__19cBrickCollisionDataFiiRC14sBCDGridVector` (Brick Collision.cpp) in .mwcats only
    // (LR2.MAP:10880) with NO .text row -- inlined away on PS2 -- so it is the strongest CANDIDATE for
    // this PC body but is NOT attested for 0x00403770. TODO: revisit only with evidence for the address.
    unsigned char GetVoxelFlagsByte(int block, int rot, const sBCDGridVector &pos);   // 0x00403770
    void ClearVoxelFlags(int, int, const sBCDGridVector &);             // LR2.MAP, unused; return type [inferred]
    int FindVoxelFlags(int, int, const sBCDGridVector &);               // LR2.MAP, unused; return type [inferred]
    void GetGridPosFromModelPos(int, int, const Vector &, sBCDGridVector &);  // LR2.MAP, unused; return type [inferred]
    void ReMinMax(sBCDGridVector &, sBCDGridVector &);                  // LR2.MAP, unused; return type [inferred]
    void SaveBlockCollisionData(int);                                   // LR2.MAP, unused; return type [inferred]
    void SetVoxelFlags(int, int, const sBCDGridVector &, unsigned char);  // LR2.MAP, unused; return type [inferred]
};
LR2_CHECK(sizeof(cBrickCollisionData) == 0x100c);

// sUniqueBlockData is the runtime record below (renamed from the inferred sUniqueBlockRecord, 17.12.2026):
// LR2.MAP mangles CentreUniqueModel/RotateUniqueModel/GridAlignUniqueModel as taking sUniqueBlockData*, and
// the PC caller InitialiseUniqueModelBlocks passes &m_blocks[i] (lea edi,[ebx-8Ch] with ebx = this+0x288+i*0x13c).
// CentreUniqueModel reads its +0x8c model and writes +0x90/+0x9c bounds = rot[0]. The 0x90-byte struct that
// held this name before was never used by any code.


// sUniqueBlockDataFromUBFile -- the record ParseUniqueBricksLine fills in from one line of the .ub text
// file. A DISTINCT type from sUniqueBlockData above, per the twin's mangling
// (...P26sUniqueBlockDataFromUBFilei): same 0x90 layout, but the trailing fields are typed here as the
// parser actually writes them (float scale / int ori / float offset) rather than as the bit-copies AddName
// takes them for.
//
// IT DERIVES FROM sFileName, and that is EVIDENCE, not styling (established 2026-08-14 by
// InitialiseObject). The OG constructs its stack instance with `lea ecx,<slot>; call 0x004a2360` -- the
// sFileName default ctor -- which only happens if the 0x80-byte name buffer is an sFileName SUBOBJECT at
// offset 0; the twin confirms it, calling `__ct__9sFileNameFv` on the same address it then hands to
// ParseUniqueBricksLine. Inheriting keeps `out->name[i]` resolving to the inherited buffer, so the parser
// needs no change, and sizeof stays 0x80 + 0x10 = 0x90 -- which is exactly the frame arithmetic of
// InitialiseObject (4 + 24 + 0x90 = 0xac).
struct sUniqueBlockDataFromUBFile : sFileName {
                        // +0x00  name[128], inherited: the model path as read from the line
    int   dirIndex;     // +0x80  index into gBrickDirNames, or -1
    float scale;        // +0x84  SCA value
    int   ori;          // +0x88  ORI value
    float offset;       // +0x8c  OFF value (sign applied)
};

// The six brick-directory names the parser matches the line's directory component against (stride 0x18;
// entry 0 is "CHASSIS"). PS2 attests the symbol as gBrickDirNames.
extern char gBrickDirNames[6][0x18];   // 0x0053e24c

// LAYOUT 03.12.2026 (UniqueBlocks.cpp raw cleanup). One unique-block record, stride 0x13c (record array
// base this+0x1fc). Field roles from AddName / the indexed getters (this TU) and the record-relative
// reads in Unique Modifier.cpp (GetUniqueModel: +0x288 + block*0x13c + rotation*0x28; FindSeatPosition:
// +0x2a4 seat delta at the same strides). Names [inferred].
struct sUniqueBlockRotation {        // 0x28, four per record (one per 90-degree orientation)
    struct cModel *model;           // +0x00  GetUniqueModel
    Vector boundsMin;               // +0x04  CalcCarBounds, relative to the brick [inferred]
    Vector boundsMax;               // +0x10  [inferred]
    Vector seatOffset;              // +0x1c  FindSeatPosition seat delta [inferred]
};
struct sUniqueBlockData {
    int    active;                  // +0x000 (AddName: 0) -> IsBlockActive
    sFileName name;                 // +0x004 model path -> GetName; the type from its ctor call 0x00408f95
    int    index;                   // +0x084 the record's own number, InitialiseUniqueModelBlocks 0x00404c48 [inferred]
    int    type;                    // +0x088 brick-dir index -> GetName's outType
    sUniqueBlockRotation rot[4];    // +0x08c
    float  scale;                   // +0x12c GetBrickScale
    int    ori;                     // +0x130 GetBrickOriIndex
    float  offset;                  // +0x134 GetBrickOffset
    int    worldMask;               // +0x138 GetWorldMask (AddName: 0)
};
LR2_CHECK(sizeof(sUniqueBlockData) == 0x13c);
LR2_CHECK(offsetof(sUniqueBlockData, scale) == 0x12c);

// The spawn record of cLegoUniqueBlocks: read off cGameManager::CreateInGameManagers 0x00408e1f..0x00408fcc, which builds
// it and expands the constructor below. Names follow the class's members [inferred].
struct sInitUniqueBlocks : sInitCObject {
    sFileName ubFileName;                       // +0x034
    sFileName maskFile1;                        // +0x0b4
    sFileName maskFile2;                        // +0x134
    struct sBrickCreationWrapper **cars1;       // +0x1b4
    int       numCars1;                         // +0x1b8
    struct sBrickCreationWrapper **cars2;       // +0x1bc
    int       numCars2;                         // +0x1c0
    int       modelMode;                        // +0x1c4
    int       useCollision;                     // +0x1c8
    float     progressFrom;                     // +0x1cc
    float     progressTo;                       // +0x1d0

    // PS2 builds the mask names, reads the number of cars and then builds the cObject part: the record comes first here.
    // The defaults are read off the same place; the caller sets the progress afterwards.
    sInitUniqueBlocks(const sInitCObject &base, const sFileName &ubFile, struct sBrickCreationWrapper **firstCars, int numFirstCars,
                      const sFileName &mask1 = sFileName(""), const sFileName &mask2 = sFileName(""),
                      struct sBrickCreationWrapper **secondCars = 0, int numSecondCars = 0, int mode = 0,
                      int collision = 0, float from = -1.0f, float to = -1.0f)
        : sInitCObject(base), ubFileName(ubFile), maskFile1(mask1), maskFile2(mask2), cars1(firstCars),
          numCars1(numFirstCars), cars2(secondCars), numCars2(numSecondCars), modelMode(mode),
          useCollision(collision), progressFrom(from), progressTo(to) {}
};

extern sFileName UniqueBrickNamesFile;   // 0x005538c8

class cLegoUniqueBlocks : public cObject {
public:
    // Header inline: expanded at 0x00408ed4.
    cLegoUniqueBlocks(sInitUniqueBlocks *init)
        : cObject(9, init, 0), m_gridSize(0.4f), m_gridHeight(0.16f), m_ubFileName(init->ubFileName),
          m_maskFile1(init->maskFile1), m_maskFile2(init->maskFile2), m_cars1(init->cars1), m_numCars1(init->numCars1),
          m_cars2(init->cars2), m_numCars2(init->numCars2), m_modelMode(init->modelMode),
          m_useCollision(init->useCollision), m_progressFrom(init->progressFrom), m_progressTo(init->progressTo) {}

    // LAYOUT 03.12.2026; sizeof 0x27a10 = GetObjectSize. Names [inferred].
    float  m_gridSize;              // +0x058 GetPointOnGridFromRenderGroup: grid pitch [inferred]
    float  m_gridHeight;            // +0x05c the same upwards: fdiv/fmul in GridAlignUniqueModel 0x004053b5, 0x00405531 [inferred]
    sFileName m_ubFileName;         // +0x060 the unique-bricks text file InitialiseObject opens [inferred type]
    // +0xe0..+0x1ef and +0x279fc/+0x27a00, from InitialiseUniqueModelBlocks 0x00404a40. Names [inferred].
    sFileName m_maskFile1;          // +0x0e0 two unique-block lists: every model named in them is loaded
    sFileName m_maskFile2;          // +0x160
    struct sBrickCreationWrapper **m_cars1;   // +0x1e0 cars whose unique blocks are loaded in the rotations they use
    int    m_numCars1;              // +0x1e4
    struct sBrickCreationWrapper **m_cars2;   // +0x1e8
    int    m_numCars2;              // +0x1ec
    int    m_modelMode;             // +0x1f0 passed to InitialiseUniqueModelBlocks
    int    m_useCollision;          // +0x1f4 non-zero -> build the cBrickCollisionData
    int    m_numBlocks;             // +0x1f8
    sUniqueBlockData m_blocks[0x200];   // +0x1fc (0x200 records end at +0x279fc)
    float  m_progressFrom;          // +0x279fc share of the loading bar the model load fills; negative = none
    float  m_progressTo;            // +0x27a00
    cBrickCollisionData *m_collision;     // +0x27a04
    int    _unk27a08;
    int    m_numModelBlocks;        // +0x27a0c InitialiseUniqueModelBlocks snapshots m_numBlocks here (0x00404b9e);
                                    //          the brick manager's block-ID range (ChangeBrickToNewUniqueBlock,
                                    //          ActivateANewBrick) [name inferred]

    // 0x00404450 (PS2 ParseUniqueBricksLine__17cLegoUniqueBlocksFRPcPcP26sUniqueBlockDataFromUBFilei)
    // Parse one line of the unique-bricks text file; returns non-zero once the cursor has reached `end`.
    //
    // **STATIC (dead-this -> __cdecl on PC), CORRECTED 2026-08-14 -- two independent proofs.** The OG body
    // ends in a BARE `ret` at 0x00404796 (no `ret 0x10`), and its only caller, InitialiseObject, pushes
    // four arguments, sets no ECX, and cleans up with `add esp,0x10`. Both are __cdecl, not __thiscall.
    // Same dead-this shape as FindStringInString in this TU.
    static int ParseUniqueBricksLine(char *&p, char *end, sUniqueBlockDataFromUBFile *out, int skip);
    // 0x004047b0 (PS2 AddName__17cLegoUniqueBlocksFRC26sUniqueBlockDataFromUBFile) append + bump count
    void  AddName(const sUniqueBlockDataFromUBFile& data);
    // Resolve a (chassis, seat) pair to its seat position. Named off the PS2 twin of
    // cBrickManager::GetCurrentChassisSeatPos, which renders this call as
    // FindSeatPosition__17cLegoUniqueBlocksFiiR6Vectori. [declared-only; masked reloc]
    int   FindSeatPosition(int chassis, int seat, Vector &out, int flag);   // 0x00405cf0
    virtual int   GetObjectSize() { return 0x27a10; }   // 0x00409180
    int   IsBlockActive(int idx);       // 0x004048e0
    static int FindStringInString(const char *haystack, const char *needle);   // 0x004059a0 (PS2 0x002bd1b0) 1 = haystack is part of needle
    // 0x00404fd0 (PS2 GetUniqueModel__17cLegoUniqueBlocksFii) -- NAMED 2026-08-01 from the
    // ChangeBrickToNewUniqueBlock twin. Hands back the model for one (block, rotation) pair.
    struct cModel *GetUniqueModel(int block, int rotation);
    float GetBrickScale(int idx);       // 0x00404920
    int   GetBrickOriIndex(int idx);    // 0x00404960
    float GetBrickOffset(int idx);      // 0x004049a0
    int   GetWorldMask(int idx);        // 0x004049e0
    // 0x00404e70 (PS2 0x002bc040), 0x00404f90 (PS2 0x002bc1d0)
    int   SetUniqueBlockMask(const sFileName &file, int *masks, int world);
    void  SetWorldMask(int world, const sFileName &file1, const sFileName &file2, const sFileName &file3);
    char* GetName(int idx, int& outType); // 0x00404830  writes type, returns name ptr (record+0x200)
    int   GetUniqueIDFromName(const char* name); // 0x00404870  linear strcmp -> index or -1
    // 0x00404300 (vtable slot 4; PS2 InitialiseObject__17cLegoUniqueBlocksFv 0x2c1dd0) -- read the
    // unique-bricks text file whole, parse it line by line into the record table, then build the collision
    // database and the unique models.
    void  InitialiseObject();             // 0x00404300
    void  ShutDownObject();               // 0x00404420 (slot 7 teardown)
    // 0x004047a0 (vtable slot 6; PS2 UpdateObject__17cLegoUniqueBlocksFf 0x002c2480, size 0x8) -- a
    // DO-NOTHING per-frame tick. OG body is the whole function: `33 c0 c2 04 00` = xor eax,eax; ret 4.
    // The PS2 twin is `jr ra` + a delay slot zeroing $v0, i.e. the same `return 0`.
    // NOTE it does NOT fold onto the shared return-0 stub 0x00403910 the way ReInitialisable does: that
    // hub ends in a BARE `ret` and this one owes `ret 4` for the float. ARITY PARTITIONS THE FOLD CLASS.
    int   UpdateObject(float dt);         // 0x004047a0
    // 0x00404a40 (PS2 InitialiseUniqueModelBlocks__17cLegoUniqueBlocksFi) -- load the unique-block models
    // for the given world/mode. [declared-only; masked reloc]
    // SIZE 0x3b3 (947 bytes) DERIVED 2026-08-14: `ret 4` at 0x00404df0, thirteen `90`s, next function at
    // 0x00404e00. `sub esp,0x24`. That is a dedicated-run target, not a loop pick -- noted so the size does
    // not have to be re-derived, and so it is not mistaken for a cheap one.
    void  InitialiseUniqueModelBlocks(int mode);   // 0x00404a40
    int   GetPointOnGridFromRenderGroup(struct cRenderGroup *rg, Vector &out);   // 0x00405ab0 (PS2 0x002bd360)
    void  CentreUniqueModel(sUniqueBlockData *data);   // 0x00405820 (PS2 CentreUniqueModel__17cLegoUniqueBlocksFP16sUniqueBlockData)
    void  RotateUniqueModel(sUniqueBlockData *data, int rotation);   // 0x00404ff0 (PS2 0x002bc280)
    void  GridAlignUniqueModel(sUniqueBlockData *data, int rotation);   // 0x00405330 (PS2 0x002bc750)
    void  ShutDownUniqueModelBlocks();    // 0x00404e00 (release the loaded unique-block models) [DONE base]
    // Dead-this member (never touches `this`, but still thiscall — the OG emits `ret 4` for the one arg).
    int   UniquePinTypeTextureExists(struct cRenderGroup *rg);   // 0x00405a00 (PS2 0x002bd260)
    // 0x00405ed0 (PS2 0x002bda10). NOTE THE RETURN IS A VERTEX COUNT, NOT A BOOLEAN, despite the name:
    // FindSeatPosition uses it as the lock size, the vertex-loop counter AND the averaging divisor. The
    // name is the ORACLE's and is kept; only the semantics are recorded here.
    int   UniqueSeatPosTextureExists(struct cRenderGroup *rg);
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    int  ReInitialisable() { return 0; }                        // PS2 0x002c2800
};

LR2_CHECK(offsetof(cLegoUniqueBlocks, m_blocks) == 0x1fc);
LR2_CHECK(offsetof(cLegoUniqueBlocks, m_collision) == 0x27a04);
LR2_CHECK(sizeof(cLegoUniqueBlocks) == 0x27a10);


#endif // LR2_UNIQUEBLOCKS_H
