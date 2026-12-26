// Unique Blocks.cpp — cLegoUniqueBlocks indexed getters (PC reconstruction).
// PS2 oracle: Unique Blocks.cpp. See include/UniqueBlocks.h for layout/anchors. Backend: base.

#include "TextCase.h"
#include "UniqueBlocks.h"
#include "DebugHandling.h"   // Fatal
#include "Models.h"   // cModelTracker::DeleteModel (0x4a7a70)
#include "MathsConstants.h"

// The list of every unique brick (PS2 UniqueBrickNamesFile).
sFileName UniqueBrickNamesFile("game data\\objects\\bricks\\UniqueBricks.txt");   // 0x005538c8

// The kinds of brick, named by the directory of the model.
char gBrickDirNames[6][0x18] = { "CHASSIS", "SQUARE", "SLOPED", "WEIRD", "WINDOW", "TRIM" };   // 0x0053e24c

// gModelTracker (0x00579168) now comes from Models.h, included above -- it is declared at its
// attested home rather than re-declared per TU.

#include <string.h>


// cLegoUniqueBlocks::AddName(const sUniqueBlockDataFromUBFile&)  (OG 0x004047b0, 0x80) -- append a record
// at slot N: clear the active flag (+0x1fc), copy the 0x80-byte name (+0x200), store the type (+0x284) and
// the three brick attributes (+0x328/+0x32c/+0x330), zero the world mask (+0x334), then bump the count.
//
// THE PARAMETER IS `sUniqueBlockDataFromUBFile`, NOT `sUniqueBlockData`. The oracle carries BOTH types and
// keeps them in disjoint places -- sUniqueBlockData* goes to RotateUniqueModel/GridAlignUniqueModel/
// CentreUniqueModel (owner "Unique Modifier.cpp"), while sUniqueBlockDataFromUBFile goes to
// ParseUniqueBricksLine and AddName (owner "Unique Blocks.cpp", this file). They are distinct types that
// merely share a 0x90 shape, and this function is on the parser's side of that line: its ONLY caller
// (InitialiseObject, below) fills an sUniqueBlockDataFromUBFile via ParseUniqueBricksLine and hands it
// straight here. The wrong declaration forced that caller to write `AddName(*(const sUniqueBlockData *)&nm)`
// -- a cast that existed purely to bridge the bad signature, and which is now gone.
//
// The two bit-casts below are NOT that kind of workaround: `scale` and `offset` are genuinely floats in the
// parsed record (ParseUniqueBricksLine writes SCA/OFF as floats), and AddName copies their BIT PATTERNS into
// the record without touching the FPU -- the OG emits plain `mov` for all four fields.
void cLegoUniqueBlocks::AddName(const sUniqueBlockDataFromUBFile& data)
{
    int n = m_numBlocks;
    m_blocks[n].active = 0;
    memcpy(m_blocks[n].name.name, data.name, 0x80);
    m_blocks[n].type = data.dirIndex;
    m_blocks[n].scale = data.scale;
    m_blocks[n].ori = data.ori;
    m_blocks[n].offset = data.offset;
    m_blocks[n].worldMask = 0;
    m_numBlocks = m_numBlocks + 1;
}

// cLegoUniqueBlocks::IsBlockActive(int)  (OG 0x004048e0, 0x30 bytes)
int cLegoUniqueBlocks::IsBlockActive(int idx)
{
    if (idx >= m_numBlocks)
        Fatal("invalid name ID in uniqueblocknames");
    return m_blocks[idx].active;
}

// cLegoUniqueBlocks::GetBrickScale(int)  (OG 0x00404920, 0x30 bytes)
float cLegoUniqueBlocks::GetBrickScale(int idx)
{
    if (idx >= m_numBlocks)
        Fatal("invalid name ID in uniqueblocknames");
    return m_blocks[idx].scale;
}

// cLegoUniqueBlocks::GetBrickOriIndex(int)  (OG 0x00404960, 0x30 bytes)
int cLegoUniqueBlocks::GetBrickOriIndex(int idx)
{
    if (idx >= m_numBlocks)
        Fatal("invalid name ID in uniqueblocknames");
    return m_blocks[idx].ori;
}

// cLegoUniqueBlocks::GetBrickOffset(int)  (OG 0x004049a0, 0x30 bytes)
float cLegoUniqueBlocks::GetBrickOffset(int idx)
{
    if (idx >= m_numBlocks)
        Fatal("invalid name ID in uniqueblocknames");
    return m_blocks[idx].offset;
}

// cLegoUniqueBlocks::GetWorldMask(int)  (OG 0x004049e0, 0x30 bytes)
int cLegoUniqueBlocks::GetWorldMask(int idx)
{
    if (idx >= m_numBlocks)
        Fatal("invalid name ID in uniqueblocknames");
    return m_blocks[idx].worldMask;
}

// cLegoUniqueBlocks::GetName(int, tBrickType&)  (OG 0x00404830, 0x3e bytes)
char* cLegoUniqueBlocks::GetName(int idx, int& outType)
{
    if (idx >= m_numBlocks)
        Fatal("invalid name ID in uniqueblocknames");
    outType = m_blocks[idx].type;
    return m_blocks[idx].name.name;
}

// cLegoUniqueBlocks::GetUniqueIDFromName(const sFileName&)  (OG 0x00404870, 0x70 bytes)
// Linear search: return the index of the record whose name matches, else -1.
int cLegoUniqueBlocks::GetUniqueIDFromName(const char* name)
{
    for (int i = 0; i < m_numBlocks; i++) {
        if (strcmp(m_blocks[i].name.name, name) == 0)
            return i;
    }
    return -1;
}

// cLegoUniqueBlocks::ShutDownObject()  (OG 0x00404420, 0x2d bytes; slot 7; PS2 0x002c1f20) — release the
// loaded unique-block models, destroy + free the collision database (@+0x27a04) if present, then run the
// cObject base teardown. cBrickCollisionData has a non-virtual dtor, so the delete is the explicit
// ~cBrickCollisionData()/op-delete pair (a direct RealDtor call, not a ??_G thunk). The explicit
// `if (m_collision != 0)` guard is what the PC bytes need (bare `delete` 64.7: register roles swap);
// PS2 0x2c1f20 shows the single merged test.
void cLegoUniqueBlocks::ShutDownObject()
{
    ShutDownUniqueModelBlocks();
    if (m_collision != 0)
        delete m_collision;
    cObject::ShutDownObject();                      // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}


// cLegoUniqueBlocks::ParseUniqueBricksLine(char *&, char *, sUniqueBlockDataFromUBFile *, int)
// (OG 0x00404450, 0x347; PS2 0x2c1f70) -- one line of the unique bricks file: `<model path> [SCA <f>] [ORI <n>] [OFF <f>]`.
// The path ends with ".md2"; the directory above the model tells the kind of brick. A line that starts with # is a
// comment. Returns 1 at the end of the file.
int cLegoUniqueBlocks::ParseUniqueBricksLine(char *&p, char *end, sUniqueBlockDataFromUBFile *out, int skip)
{
    if (*p == '#') {
        while (*p != '\n' && p < end)
            p++;
        p++;
        out->name[0] = 0;
        return p < end ? 0 : 1;
    }

    char *dirStart = p;
    char *dirEnd = dirStart - 1;
    int n = 0;
    int scanning = 1;
    while (scanning) {
        out->name[n] = *p;
        if (p[-3] == '.' && (p[-2] == 'm' || p[-2] == 'M') && (p[-1] == 'd' || p[-1] == 'D') && p[0] == '2')
            scanning = 0;
        if (*p == '\\') {
            dirStart = dirEnd + 1;
            dirEnd = p;
        }
        p++;
        n++;
        if (p >= end || *p == '\n') {
            p++;
            out->name[0] = 0;
            return p < end ? 0 : 1;
        }
    }
    out->name[n] = 0;

    if (skip == 0) {
        static char DirName[0x100];   // 0x00553948
        int k = 0;
        while (dirStart < dirEnd)
            DirName[k++] = *dirStart++;
        DirName[k] = 0;
        ConvertToUpperCase(DirName);

        out->dirIndex = -1;
        for (int i = 0; i < 6; i++) {
            if (strcmp(DirName, gBrickDirNames[i]) == 0) {
                out->dirIndex = i;
                break;
            }
        }

        float scale = 1.0f;
        float offset = 0.0f;
        float sign = 1.0f;
        int orientation = 0;
        int inScale = 0;         // 1 before the point of the number, more behind it
        float scaleStep = 1.0f;
        int inOffset = 0;
        float offsetStep = 1.0f;
        int inOrientation = 0;
        while (*p != '\r' && *p != '\n' && p < end) {
            if (*p == 'S' && p[1] == 'C' && p[2] == 'A') {
                scale = 0.0f;
                scaleStep = 1.0f;
                inScale = 1;
                inOrientation = 0;
                inOffset = 0;
            }
            if (*p == 'O' && p[1] == 'R' && p[2] == 'I') {
                inScale = 0;
                inOrientation = 1;
                inOffset = 0;
            }
            if (*p == 'O' && p[1] == 'F' && p[2] == 'F') {
                inScale = 0;
                inOrientation = 0;
                inOffset = 1;
                offsetStep = 1.0f;
            }
            if (inScale) {
                if (*p >= '0' && *p <= '9') {
                    float digit = (float)(*p - '0');
                    if (inScale == 1) {
                        scale = scale * 10.0f + digit;
                    } else {
                        scaleStep *= 0.1f;
                        scale += digit * scaleStep;
                    }
                } else if (*p == '.') {
                    inScale++;
                }
            }
            if (inOrientation) {
                if (*p >= '0' && *p <= '9')
                    orientation = orientation * 10 + (*p - '0');
            }
            if (inOffset) {
                if (*p >= '0' && *p <= '9') {
                    float digit = (float)(*p - '0');
                    if (inOffset == 1) {
                        offset = offset * 10.0f + digit;
                    } else {
                        offsetStep *= 0.1f;
                        offset += digit * offsetStep;
                    }
                } else if (*p == '.') {
                    inOffset++;
                } else if (*p == '-') {
                    sign = -1.0f;
                }
            }
            p++;
        }
        offset *= sign;
        out->scale = scale;
        out->offset = offset * sign;
        out->ori = orientation;
        p += 2;
    } else {
        while (*p != '\n' && p < end)
            p++;
        p++;
    }
    return p < end ? 0 : 1;
}


// cLegoUniqueBlocks::UpdateObject(float)  (OG 0x004047a0, 0x5; PS2 0x002c2480, 0x8) -- vtable slot 6.
// A do-nothing per-frame tick. The ENTIRE OG body is `33 c0 c2 04 00` = xor eax,eax; ret 4, and the PS2
// twin is `jr ra` + a delay slot zeroing $v0 -- the same `return 0`. Placed here because PS2 emission
// order is ParseUniqueBricksLine, UpdateObject, AddName.
int cLegoUniqueBlocks::UpdateObject(float)
{
    return 0;
}


#include "File.h"           // cFile -- ctor 0x004a21b0 / Size 0x004a22c0 / Read 0x004a2290 / CloseFile 0x004a22b0
#include "GameControl.h"    // gTheGameManager: the network
#include "NetworkControl.h"
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys / GetMemoryHigh / FreeMemory

#include <new>

// The GetMemoryHigh allocation tag for the whole-file scratch buffer.

// cLegoUniqueBlocks::InitialiseObject()  (OG 0x00404300, 0x115, vtable slot 4; PS2 0x2c1dd0) -- chain the
// cObject base init, clear the record count, then read the unique-bricks text file into one high-heap
// buffer, parse it line by line into the record table, free the buffer, build the collision database if
// this world wants one, and load the unique-block models.
//
// SIZE 0x115 RE-DERIVED AND CONFIRMED (the row said "end not determined"): `ret` at 0x00404414, eleven
// `90` bytes, next function (ShutDownObject) at 0x00404420.
//
// NOT the sInitCObject vein: no EBP frame at all (ESP-relative, `sub esp,0xac`), no String24 ctor, and the
// only `operator new` is the 0x100c collision-database allocation at the very end.
//
// THE FRAME ARITHMETIC NAMES EVERY LOCAL, EXACTLY: 0xac = 4 (`p`) + 24 (the cFile) + 0x90 (the parse
// record) -- [esp+0x10], [esp+0x14]..[esp+0x2b], [esp+0x2c]..[esp+0xbb]. That is what proves the record is
// a whole sUniqueBlockDataFromUBFile and not a bare 0x80 name buffer.
//
// AND THAT IS WHY sUniqueBlockDataFromUBFile DERIVES FROM sFileName. The OG constructs the record with
// `lea ecx,[esp+0x2c]; call 0x004a2360` -- the sFileName default ctor -- which a struct starting with a
// plain `char name[0x80]` would never emit. The twin calls `__ct__9sFileNameFv` on the same address it
// then passes to ParseUniqueBricksLine, so the 0x80-byte buffer is an sFileName SUBOBJECT at offset 0.
//
// ParseUniqueBricksLine IS __cdecl HERE, and that is not a liberty: four pushes, no ECX, `add esp,0x10`.
// Cross-checked against the callee itself, which ends in a bare `ret` (0x00404796), not `ret 0x10`. The
// header declaration is now `static` to match.
//
// BRANCH-ARM ORDER = FALL-THROUGH: `test eax,eax / jz` on +0x1f4 falls through into the allocating path,
// so the source is `if (want != 0) { ...new... } else { ...0... }`. The twin spells it the other way
// round (`if (x == 0) ... else ...`), which would emit `jnz`.
void cLegoUniqueBlocks::InitialiseObject()
{
    cObject::InitialiseObject();             // cObject::InitialiseObject 0x004a2f10 (non-virtual view)

    m_numBlocks = 0;

    cFile file(m_ubFileName.name, kFileRead, 0);
    int   size = file.Size();
    char *buf  = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)(size + 0x40), "temp buffer for ubnames");
    file.Read(buf, size, 1);
    file.CloseFile();

    char *p   = buf;
    char *end = buf + size - 1;
    *end = 0;

    sUniqueBlockDataFromUBFile nm;
    int r;
    do {
        r = ParseUniqueBricksLine(p, end, &nm, 0);
        if (nm.name[0] != 0)
            AddName(nm);
    } while (r == 0);

    cMemorySystem::GetMemorySys()->FreeMemory(buf);

    if (m_useCollision != 0) {
        m_collision = new cBrickCollisionData(this);
    } else {
        m_collision = 0;
    }

    if (gTheGameManager.m_networkControl != 0)      // port: before the numbers of the blocks are used as places
        gTheGameManager.m_networkControl->ReplaceUnknownCars(*this);
    InitialiseUniqueModelBlocks(m_modelMode);
}
