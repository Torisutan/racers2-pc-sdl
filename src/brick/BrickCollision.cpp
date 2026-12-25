// Brick Collision.cpp — cBrickCollisionData. PS2 twin Brick Collision.cpp / cBrickCollisionData. Backend base.

#include "UniqueBlocks.h"    // cBrickCollisionData (spine) + cLegoUniqueBlocks owner
#include "MemorySystem.h"    // cMemorySystem::GetMemorySys()->GetMemoryHigh (the 140000-byte grid pool alloc)
#include "MathsConstants.h"

// The three unit axes (PS2 .rodata AxesVec, 0x24 bytes; built at load time by 0x00403480).
static const Vector AxesVec[3] = {   // 0x00553890
    Vector(1.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f), Vector(0.0f, 0.0f, 1.0f),
};

// cBrickCollisionData::cBrickCollisionData(cLegoUniqueBlocks*)  (OG 0x004034e0, 0x28 bytes; PS2 0x002d3670) —
// store the owning unique-block, then allocate the 140000-byte voxel-flag grid from the high heap. Written as a
// CHAINED expression (GetMemorySys()->GetMemoryHigh) so MSVC pushes the two GetMemoryHigh args before the
// GetMemorySys call, then loads the singleton into ecx — matching the OG's push-args-first scheduling.
cBrickCollisionData::cBrickCollisionData(cLegoUniqueBlocks *newOwner)
{
    this->owner = newOwner;
    this->grid = cMemorySystem::GetMemorySys()->GetMemoryHigh(140000, "Memory for storing car builder collision data ");
}

// cBrickCollisionData::~cBrickCollisionData()  (OG 0x00403510, 0x15 bytes; PS2 Brick Collision.cpp) — return the
// 140000-byte voxel-flag grid to the heap. TWO statements here (unlike the ctor's chained form): the arg
// (this->grid) depends on `this`, so MSVC preserves `this` in esi across the GetMemorySys call and loads the
// grid pointer AFTER it returns — the OG's push-esi / load-arg-after shape.
cBrickCollisionData::~cBrickCollisionData()
{
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(this->grid);
}

// cBrickCollisionData::RotateGridCoords(const sBCDGridVector&, sBCDGridVector&, const sBCDGridVector&, int)
// (OG 0x00403530, 0x92 bytes; PS2 0x002d3720) — map `in` grid coords through a 90-degree orientation `ori`
// into `out`, mirroring against the grid dimensions `dims` (this is unused). Branch order follows the OG:
// ori==1 first, then the ori!=2 block (nested ori!=3 -> plain copy, else the ori==3 case), then the ori==2
// tail. The default is a whole-vector (dword) copy.
void cBrickCollisionData::RotateGridCoords(const sBCDGridVector &dims, sBCDGridVector &out,
                                           const sBCDGridVector &in, int ori)
{
    switch (ori) {
    case 1:
        out.x = in.z;
        out.y = in.y;
        out.z = (unsigned char)((dims.z - in.x) - 1);
        break;
    case 2:
        out.x = (unsigned char)((dims.x - in.x) - 1);
        out.y = in.y;
        out.z = (unsigned char)((dims.z - in.z) - 1);
        break;
    case 3:
        out.x = (unsigned char)((dims.x - in.z) - 1);
        out.y = in.y;
        out.z = in.x;
        break;
    default:
        out = in;
        break;
    }
}

// cBrickCollisionData::GetVoxelFlags(int block, int rot, const sBCDGridVector&)  (OG 0x004036d0, 0x9f bytes;
// PS2 0x002d3930) — fetch the block's grid dimensions (from the record pointer array @+0xc, dword @rec+8),
// rotate the query position `pos` into the block's local frame (ori = 4 - rot), then return the address of the
// voxel-flag byte: base[block] + ((dims.z*out.y + out.z)*dims.x + out.x). All axis reads are unsigned bytes.
const unsigned char *cBrickCollisionData::GetVoxelFlags(int block, int rot, const sBCDGridVector &pos)
{
    sBCDGridVector dims;
    dims = m_headers[block]->dims;
    sBCDGridVector out;
    RotateGridCoords(dims, out, pos, 4 - rot);
    return m_voxels[block] + (out.y * dims.z + out.z) * dims.x + out.x;
}

// cBrickCollisionData::GetVoxelFlagsByte(int, int, const sBCDGridVector &)  (PC 0x00403770) -- the flags themselves.
unsigned char cBrickCollisionData::GetVoxelFlagsByte(int block, int rot, const sBCDGridVector &pos)
{
    return *GetVoxelFlags(block, rot, pos);
}

#include "File.h"     // cFile
#include <string.h>

// cBrickCollisionData::ReadBrickCollisionData()  (OG 0x004035d0, 0x100 bytes) -- read the collision file of every
// active block into the one buffer: the block's file name with the extension BCD.
void cBrickCollisionData::ReadBrickCollisionData()
{
    unsigned char *p = (unsigned char *)grid;

    m_numBlocks = owner->m_numBlocks;
    for (int i = 0; i < m_numBlocks; i++) {
        if (owner->IsBlockActive(i) == 0) {
            m_headers[i] = 0;
            m_voxels[i] = 0;
        } else {
            int type;
            m_headers[i] = (sBlockCollisionHeader *)p;
            m_voxels[i] = p + sizeof(sBlockCollisionHeader);

            sFileName name = *(sFileName *)owner->GetName(i, type);
            strcpy(name.GetFileExtension(), "BCD");
            cFile file(name.name, kFileRead, 0);
            int size = file.Size();
            file.Read(m_headers[i], size, 1);
            file.CloseFile();
            p += size;
        }
    }
}
