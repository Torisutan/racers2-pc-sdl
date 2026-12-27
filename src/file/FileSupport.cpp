// File Support.cpp — PC/Win32 platform file back-end (reconstruction).
// PS2 oracle: File Support.cpp (cFile platform primitives). This is a DISTINCT TU from
// "File Support Generic.cpp" (src/file/FileSupportGeneric.cpp, named File.cpp until t1265): the
// openers/read/seek/write live here (in the port on top of PlatformFile.h),
// clustered around 0x004a4500-0x004a4b80 in the PC image.
//
// Backend for this TU is not yet pinned by a strcpy/loop discriminator; the leaf wrappers here
// are backend-insensitive (no loops / inlined CRT). See status.json.

#include "TextCase.h"
#include "FMemcpy.h"   // fmemcpy -- the block copy
#include "File.h"
#include "FileData.h"
#include "MemorySystem.h"
#include "FileSupportGeneric.h"
#include "PlatformFile.h"
#include "PlatformTime.h"


// --- cCompressedArchive: the GAMEDATA.GTC decompressed-block cache -----------------------------
// PC-specific manager (single global instance @0x578ca8) that owns the COMPRESS.INF chunk table and
// a 0x20080-byte block buffer, and serves reads out of the decompressed image. NON-polymorphic (no
// vtable / RTTI). There is NO PS2 symbol for this class or its methods (PS2 reads compressed data
// from disc via the polymorphic cPS2IDXInterface in "IDX File System.cpp", a structurally different
// design) -- so the class name `cCompressedArchive` and the method names below are INFERRED locals,
// TODO confirm. Only the LZ core (Decompress, FUN_004e7bb0) and the chunk-entry struct name
// `sCompressedChunkInfo` (from the PC mem-tag string @0x549b94) are externally grounded.

// COMPRESS.INF entry (20-byte "v1" stride; the reader uses offset/block/size, matching ungtc.cpp's
// {offset, block, size}). The two trailing dwords are unused by the reader (TODO).
struct sCompressedChunkInfo {
    int offset;    // +0x00  byte offset of the block region in GAMEDATA.GTC
    int block;     // +0x04  compressed stream length
    int size;      // +0x08  uncompressed size (== 0x20000 => the block is stored raw)
    int field0c;   // +0x0c  (unused by the reader) TODO
    int field10;   // +0x10  (unused by the reader) TODO
};

class cCompressedArchive {
public:
    int                    curBlock;    // +0x00  cached decoded block index (init -1)
    unsigned int           blockCount;  // +0x04  COMPRESS.INF size / 20
    int                    curPos;      // +0x08  cached archive stream position (init -1)
    sCompressedChunkInfo  *chunks;      // +0x0c  chunk table (whole COMPRESS.INF, in high memory)
    unsigned char         *buffer;      // +0x10  0x20080-byte decompressed-block buffer

    cCompressedArchive();               // FUN_004a4820  [inferred]
    ~cCompressedArchive();              // FUN_004a48e0  [inferred]
    void Load();                        // port
    void DecodeBlock(int index);        // FUN_004a4930  [inferred]  __thiscall
};

// The single global instance @0x578ca8 (ReadDecompressed reaches it by absolute address). Defining it
// here (this TU owns it) makes VC6 emit the file-scope static-init glue: the dynamic initializer
// ??__EgCompressedArchive @0x4a47e0 (in .CRT$XCU) which constructs the object and atexit-registers the
// destructor thunk ??__FgCompressedArchive @0x4a4810.
cCompressedArchive gCompressedArchive;

// The LZ core, defined in the IDX File System.cpp TU (src/file/IDXFileSystem.cpp).
extern "C" unsigned char *Decompress(unsigned char *src, unsigned char *dst, int flag);

// cFile::InternalReadFile  (OG FUN_004a4ac0, 0x30 bytes)
// Read `size` bytes from the loose file; return whether the full count was read. `offset`/`count` unused (the file is
// pre-Seek'd).
int cFile::InternalReadFile(void *buf, int size, int, int)
{
    return PlatformReadFile(hFile, buf, size) == size;
}

// cFile::Write  (OG FUN_004a4b00, 0x30 bytes) — mirror of InternalReadFile.
int cFile::Write(const void *buf, int size)
{
    return PlatformWriteFile(hFile, buf, size) == size;
}

// cFile::Seek  (OG FUN_004a4740, 0x45 bytes) — clamp offset to [-Size, +Size]; seek from END for
// negatives, from BEGIN otherwise; return the new position, or 0 on failure.
int cFile::Seek(int offset)
{
    int size = Size();

    if (offset < -size)
        offset = -size;
    if (offset > size)
        offset = size;

    int pos = PlatformSeekFile(hFile, offset, offset >= 0 ? SEEK_FROM_START : SEEK_FROM_END);
    return (pos != -1) ? pos : 0;
}

// --- GTC redirect support for OpenFileForReading ---------------------------------------------
// When enabled, a read of "GameData.dat" is transparently redirected to the "GameData.gtc" LZ
// archive UNLESS the app is in editor mode (cApplication::IsEditor, slot 5; 0 => game => redirect).
#include "Application.h"   // cApplication::GetApp()->IsEditor() (slot 5)
#include <string.h>
static int gGtcRedirectEnabled = 1;   // 0x00549b58

// Opens a loose file. If another program holds it, tries again for two seconds; the original did so for ever.
static cPlatformFile *OpenLooseFile(const char *name, ePlatformFileMode mode)
{
    for (int tries = 4;; tries--) {
        cPlatformFile *file = PlatformOpenFile(name, mode);
        if (file != 0 || tries == 0 || !PlatformPathExists(name))
            return file;
        PlatformSleep(500);
    }
}

// cFile::OpenFileForReading  (OG FUN_004a4570, 0xac bytes)
// Open for read; if the GTC redirect is enabled and we're not in the editor, a "GameData.dat"
// request is served from the "GameData.gtc" archive instead (sets isArchive).
int cFile::OpenFileForReading(const char *name)
{
    const char *fname = name;

    if (gGtcRedirectEnabled) {
        if (cApplication::GetApp()->IsEditor() == 0 && CompareIgnoringCase("GameData.dat", name) == 0) {
            isArchive = 1;
            fname = "GameData.gtc";
            gGtcRedirectEnabled = 0;
        }
    }

    hFile = OpenLooseFile(fname, FILE_MODE_READ);
    return hFile != 0;
}

// cFile::OpenFileForWriting  (OG FUN_004a4620, 0x6f bytes) — read and write, always a new file.
int cFile::OpenFileForWriting(const char *name)
{
    hFile = OpenLooseFile(name, FILE_MODE_WRITE);
    return hFile != 0;
}

// cFile::OpenFileForAll  (OG FUN_004a46a0, 0x6f bytes) — mirror of Writing that keeps an existing file.
int cFile::OpenFileForAll(const char *name)
{
    hFile = OpenLooseFile(name, FILE_MODE_UPDATE);
    return hFile != 0;
}

// cFile::OpenFileForAppending  (OG FUN_004a47b0, 0x2a bytes) — open (all-access) then seek to EOF.
int cFile::OpenFileForAppending(const char *name)
{
    if (OpenFileForAll(name) == 0)
        return 0;
    if (hFile != 0)
        GetToEndOfFile();
    return 1;
}

// cFile::GetToEndOfFile  (OG FUN_004a4720, 0x19 bytes) — ret pos, 0 on fail.
int cFile::GetToEndOfFile()
{
    int pos = PlatformSeekFile(hFile, 0, SEEK_FROM_END);
    return (pos != -1) ? pos : 0;
}

// cFile::InternalSeekCurrent  (OG FUN_004a4790, 0x1e bytes) — seek relative to the
// current position by `offset`; return the new position, or 0 on failure.
int cFile::InternalSeekCurrent(int offset)
{
    int pos = PlatformSeekFile(hFile, offset, SEEK_FROM_HERE);
    return (pos != -1) ? pos : 0;
}

// cFile::InternalSize  (OG FUN_004a4b40, 0x13 bytes) — 0 on failure.
int cFile::InternalSize()
{
    int size = PlatformFileSize(hFile);
    return (size != -1) ? size : 0;
}

// cFile::InternalCloseFile  (OG FUN_004a4b60, 0x19 bytes)
void cFile::InternalCloseFile()
{
    PlatformCloseFile(hFile);
    hFile = 0;
}

// FileExists_Internal  (OG FUN_004a4b80, 0x37 bytes)
// Free __cdecl function (PS2: FileExists_Internal(const char*)); called by cFileCat::FileExists.
extern "C" int FileExists_Internal(const char *name)
{
    return PlatformPathExists(name);
}

// cCompressedArchive::cCompressedArchive  (OG FUN_004a4820, 0xb3 bytes)
// Init the cache to empty. The original loaded the table here too, before the program had started. The port does it with the first block, since the
// folder of the game may only be chosen by then.
cCompressedArchive::cCompressedArchive()
{
    curBlock   = -1;
    blockCount = (unsigned int)-1;
    curPos     = -1;
    chunks     = 0;
    buffer     = 0;

    // The destructor and open files need these two, which therefore have to be there first.
    cMemorySystem::GetMemorySys();
    cFileCat::GetFileCat();
}

// If the file service is ready (state >= 2), load the whole COMPRESS.INF chunk table into high memory and allocate the 0x20080-byte block buffer.
void cCompressedArchive::Load()
{
    if (cFile::UserFunc_GetFileSysMode() >= 2) {
        cFile f(gCompressInfName, kFileRead, 0);
        blockCount = (unsigned int)f.Size() / 20;
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        chunks = (sCompressedChunkInfo *)ms->GetMemoryHigh((size_t)f.Size(), "sCompressedChunkInfo array");
        f.Read(chunks, f.Size(), 1);
        static_assert(sizeof(sCompressedChunkInfo) == 20, "the table is used where it was read");
        ConvertFileInts(chunks, blockCount * 5);
        buffer = (unsigned char *)
                 cMemorySystem::GetMemorySys()->GetMemoryHigh(0x20080, "Compressed data buffer");
        // teardown is the scope-exit ~cFile (ICF twin of CloseFile) at the block's closing brace
    }
}

// cCompressedArchive::~cCompressedArchive  (OG FUN_004a48e0, 0x41 bytes)
// Free the block buffer then the chunk table (each guarded, then nulled).
cCompressedArchive::~cCompressedArchive()
{
    if (buffer != 0) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(buffer);
        buffer = 0;
    }
    if (chunks != 0) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(chunks);
        chunks = 0;
    }
}

// cCompressedArchive::DecodeBlock  (OG FUN_004a4930, 0xbb bytes)
// Ensure block `index` is the one currently decompressed in `buffer`. Seek the shared archive file
// (cFileCat's embedded cFile at +0x2c) if our cached position isn't already at the block, then read
// the block: a raw copy when its uncompressed size is a full 0x20000, else read the compressed bytes
// to the buffer tail and LZ-decode them front-ward. Caches the new block index + stream position.
void cCompressedArchive::DecodeBlock(int index)
{
    if (buffer == 0)
        Load();
    if (curBlock != index) {
        curBlock = index;
        if (curPos != chunks[index].offset) {
            cFileCat *cat = cFileCat::GetFileCat();
            cat->m_archive.Seek(chunks[index].offset);
        }
        if (chunks[index].size < 0x20000) {
            cFileCat *cat = cFileCat::GetFileCat();
            cat->m_archive.InternalReadFile(buffer + 0x20040 - chunks[index].size,
                                                       chunks[index].size, chunks[index].offset, 1);
            Decompress(buffer + 0x20040 - chunks[index].block, buffer, 0);
        } else {
            cFileCat *cat = cFileCat::GetFileCat();
            cat->m_archive.InternalReadFile(buffer, 0x20000, chunks[index].offset, 1);
        }
        curPos = chunks[index].size + chunks[index].offset;
    }
}

// cFile::ReadDecompressed  (OG FUN_004a49f0, 0x97 bytes) -- a __thiscall member that never touches 	his:
// cFile::InternalRead calls it with ecx=this still live and shares the 4-arg push with the __thiscall
// InternalReadFile call (only possible when both calls have the same convention). [name inferred, PC-only]
// Copy `size` bytes of the decompressed GAMEDATA.GTC image starting at byte `offset` into `buf`,
// walking the 0x20000-byte blocks: decode each block on demand, then copy the in-block slice.
// The 4th arg (a leftover count from cFile::InternalRead) is unused. Returns 1.
//
// The block copy is fmemcpy (include/FMemcpy.h, the user-approved attested asm helper: its body is
// instruction-for-instruction this jecxz/jz-guarded rep movsd + rep movsb), NOT the memcpy intrinsic: its __asm is what forces the OG's EBP frame under the TU's plain
// /O2 (VC6 disables frame-pointer omission in any function containing inline asm) and memory-homes
// the locals it references (the store-then-reload of n/buf/dst around the movs). The dead `buf`
// param is reused as the per-block source cursor so it homes in the [ebp+8] arg slot as in the OG
// (a separate `src` local gets the n/src spill slots byte-swapped). Byte-identical (--bytes PASS).
int cFile::ReadDecompressed(void *buf, int size, int offset, int /*count*/)
{
    int          blockIdx  = offset >> 17;                     // offset / 0x20000
    unsigned int within    = (unsigned int)offset & 0x1ffff;   // offset within the current block
    int          remaining = (int)(0x20000 - within);                 // bytes left in the current block
    char        *dst       = (char *)buf;
    unsigned int n;

    if (size > 0) {
        while (true) {
            gCompressedArchive.DecodeBlock(blockIdx);
            n   = (size < remaining) ? (unsigned int)size : (unsigned int)remaining;
            buf = gCompressedArchive.buffer + within;
            fmemcpy(dst, buf, n);
            size -= (int)n;
            dst += n;
            if (size <= 0)
                break;
            remaining = 0x20000;
            blockIdx++;
            within = 0;
        }
    }
    return 1;
}

// cFile::InternalRead  (OG FUN_004a4a90, 0x30 bytes)
// Dispatch a read: archive files (isArchive @+0x14) go through the GTC decompressor (ReadDecompressed, always
// reports success); loose files read straight from the OS handle (InternalReadFile). Both are cFile members taking
// the same (buf, size, offset, count), so VC6 hoists the shared pushes ahead of the branch.
int cFile::InternalRead(void *buf, int size, int offset, int count)
{
    if (isArchive) {
        ReadDecompressed(buf, size, offset, count);
        return 1;
    }
    return InternalReadFile(buf, size, offset, count);
}
