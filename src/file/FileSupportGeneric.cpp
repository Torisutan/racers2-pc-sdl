// FileSupportGeneric.cpp — cFile / cFileCat / sFileName + GAMEDATA archive
// (PC reconstruction). PS2 oracle: File Support Generic.cpp / class cFileCat.
// Reconstructed leaf-up; see include/File.h for layout/anchors.
//
// RENAMED FROM File.cpp AT t1265. The first line of this file has said "File Support Generic.cpp"
// since it was written, while the FILENAME said File.cpp, which resolves to no oracle compiland at
// all — so `--by-name` could not see this file and `--unnamed` reported it as one of 45 nameless
// ones. All 27 of its oracle-named bodies attest `File Support Generic.cpp`, unanimously, and
// **every row in the tree that attests that compiland is in this file** — nothing was displaced and
// nothing is left behind, both asserted before the rename.
//
// ⚠ NOT TO BE CONFUSED WITH src/file/FileSupport.cpp, which is a DISTINCT oracle compiland,
// `File Support.cpp` (the Win32 back-end, 11 attested rows). The two names differ by one word in the
// oracle and by more than that in content; the sibling file is correctly named and was not touched.
//
// ⚠ include/File.h KEEPS ITS NAME: ten files include it, and a header need not match a compiland.

#include "File.h"
#include "TextCase.h"
#include "FileData.h"
#include "FileSupport.h"   // FileExists_Internal
#include "DebugHandling.h"
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys()->GetMemoryHigh / FreeMemory (archive transfer buffer)
#include "MathsConstants.h"
#include "FileSupportGeneric.h"
#include "Times.h"

// CRT string helpers, used as MSVC intrinsics so the compiler inlines them
// (memset -> rep stosd, strcpy -> repne scasb + rep movs) exactly as the OG does.
#include <string.h>



// strcat inlined as an intrinsic (strlen dst + strlen src + rep movs), as the OG does.

// Defined below; forward-declared for cFileCat::FileExists (OG FUN_004a2460).
void PathToUpper(char *p);

// sDirectoryName::sDirectoryName  (OG FUN_004a2360, 0x004a2360, 0x12 bytes)
// Zero the 128-byte path buffer and return `this`.
sDirectoryName::sDirectoryName()
{
    memset(path, 0, sizeof(path));
}

// sDirectoryName::sDirectoryName(const char*)  (OG FUN_004a2320, 0x004a2320, 0x35 bytes)
// Zero the buffer, then copy the source path in.
sDirectoryName::sDirectoryName(const char *s)
{
    memset(path, 0, sizeof(path));
    strcpy(path, s);
}

// The path separator is a POOLED literal: ONE 2-byte entry at 0x0053f9d0 (a single backslash
// byte + NUL), referenced by the image from four different TUs -- measured `mov edi,0x0053f9d0`
// at 0x004283c5, 0x0042842c, 0x0042943b, 0x00429497, 0x0049b624, 0x0049b680, 0x0049b7b7,
// 0x0049b81e and 0x004a24a9, the last one inside THIS very function (FUN_004a2480)..

// sDirectoryName::GetFileName  (OG FUN_004a2480, 0x004a2480, 0x7a bytes)
// Build a full path in `out`: the directory `path`, a '\\' separator, then the file `name`.
void sDirectoryName::GetFileName(sFileName &out, const char *name)
{
    strcpy(out.name, path);
    strcat(out.name, "\\");
    strcat(out.name, name);
}

// Third catalog-name pointer: a file-scope global char* (OG 0x005498ec) holding "COMPRESS.INF".
// (The other two names are inline literals; only this one comes from a global — matching the PS2
// data symbol gCompressInfName.)
// DEFINED HERE because LR2.MAP attests the owner: `gCompressInfName (object,global) found in File
// Support Generic.cpp`, `.sdata` 4 bytes. The image value at 0x005498ec is 0x005498f0 and the bytes
// there are the ASCII "Compress.Inf" -- so the real spelling is MIXED CASE, not the all-caps guess
// the comment above carries. The pointer has no WRITE xref, so it is a genuine initialiser; the
// name is reproduced as a literal, i.e. the same value at a different (relocated) address.
const char *gCompressInfName = "Compress.Inf";   // 0x005498ec -> was 0x005498f0: "Compress.Inf"


// Cached catalog singleton pointer (OG DAT_00578b60). File-scope, zero-initialized.
static cFileCat *pFileCat;

// cFileCat::GetFileCat  (OG FUN_004a2500, 0x004a2500, 0x41 bytes)
// Lazy singleton: cache the address of a function-local static instance (whose guarded
// construction + atexit dtor the compiler emits) the first time through. Same shape as
// cMemorySystem::GetMemorySys.
cFileCat *cFileCat::GetFileCat()
{
    if (pFileCat == 0) {
        static cFileCat FileCat;   // 0x00578b10  guarded ctor + atexit dtor (compiler-generated)
        pFileCat = &FileCat;
    }
    return pFileCat;
}

// cFileCat::cFileCat  (OG FUN_004a2560, 0x004a2560, 0x53 bytes)
// Zero the record tables (indices/handles to -1), set the state from FUN_0049ada0, and store the
// three catalog filenames. Returns `this`.
cFileCat::cFileCat()
    : field14(0), field18(0), field1c(0), field20(0), field24(0), field28(0), field44(-1), field48(0)
{
    state = cFile::UserFunc_GetFileSysMode();
    archiveName  = "GameData.Dat";
    catalogName  = "FileList.Inf";
    compressName = gCompressInfName;
}

// cFileCat::FileExists  (OG FUN_004a2c60, 0x004a2c60, 0xbc bytes)
// When the catalog is ready, search it for `name` (normalized + uppercased); otherwise defer to
// the platform check. Records are 0x88 bytes (base field20, count field24); the name occupies the
// leading 128 bytes and is compared dword-by-dword.
int cFileCat::FileExists(const char *name)
{
    if (state < 2 || (field48 & 1))
        return FileExists_Internal(name);

    Initialise(0);
    sDirectoryName tmp(name);
    PathToUpper(tmp.path);
    for (int i = 0; i < field24; i++)
        if (tmp == field20[i].name)
            return 1;
    return 0;
}

// cFile::IsCatFile  (LR2.MAP, unused; retail and PS2 have it only inlined, in the four functions of cFileCat below)
// Whether this file is a slice of the archive. field04 is -1 for a loose file.
inline int cFile::IsCatFile()
{
    return field04 != -1;
}

// cFileCat::ReadData  (OG FUN_004a2ba0, 0x004a2ba0, 0x79 bytes)
// Read `size` bytes into `buf` at the file's current position. A loose file reads directly; an
// archive slice reads from the shared embedded archive file (cFileCat+0x2c), seeking it first when
// the cached position doesn't already match, then advances the slice cursor. `count` is forwarded
// to the read primitive.
int cFileCat::ReadData(cFile *f, void *buf, int size, int count)
{
    int offset = f->field08 + f->field0c;
    if (!f->IsCatFile())
        return f->InternalRead(buf, size, offset, count);
    if (offset != field44 && m_archive.isArchive == 0)
        m_archive.Seek(offset);
    int read = m_archive.InternalRead(buf, size, offset, count);
    f->field0c += size;
    field44 = f->field08 + f->field0c;
    return read;
}

// cFileCat::CloseFile  (OG FUN_004a2c20, 0x004a2c20, 0x12 bytes)
// Only a loose file (field04 == -1) owns an OS handle to close; archive slices don't.
// `this` (the catalog) is unused. __thiscall.
void cFileCat::CloseFile(cFile *f)
{
    if (!f->IsCatFile())
        f->InternalCloseFile();
}

// cFileCat::GetFileSize  (OG FUN_004a2c40, 0x004a2c40, 0x14 bytes)
// An archive slice carries its size in field04; a loose file (field04 == -1) queries the handle.
int cFileCat::GetFileSize(cFile *f)
{
    if (f->IsCatFile())
        return f->field04;
    return f->InternalSize();
}

// cFile::cFile  (OG FUN_004a21b0, 0x004a21b0, 0x35 bytes)
// Initialize the six fields (handle 0, indices -1, the rest 0) then delegate to OpenFile;
// returns `this`. The compiler groups the four zero-stores then the two -1-stores.
cFile::cFile(const char *name, FileAccessType type, int *result)
{
    hFile     = 0;
    field04   = -1;
    field08   = 0;
    field0c   = 0;
    field10   = -1;
    isArchive = 0;
    OpenFile(name, type, result);
}

// cFile::Read  (OG FUN_004a2290, 0x004a2290, 0x1f bytes)
// Forward to the catalog, which dispatches to the archive slice or the loose Win32 file.
int cFile::Read(void *buf, int size, int count)
{
    cTimed timed("Reading files");
    return cFileCat::GetFileCat()->ReadData(this, buf, size, count);
}

// cFile::CloseFile  (OG FUN_004a22b0, 0x004a22b0, 0x0e bytes)
void cFile::CloseFile()
{
    cFileCat::GetFileCat()->CloseFile(this);
}

// cFile::~cFile  (OG 0x004a22d0, 5 bytes) -- the OG entry is an INCREMENTAL-LINK THUNK: a bare
// `JMP 0x004a22b0`, i.e. it jumps straight into CloseFile, which is why Ghidra names it
// thunk_FUN_004a22b0 and shows CloseFile's body. A 5-byte /INCREMENTAL jmp stub is a linker artifact and
// cannot be produced from source, so this is REIMPLEMENTED (no golden) rather than byte-matched: the
// behaviour is exactly CloseFile's, but we emit a call+ret where the OG had a jmp.
//
// Defined OUT OF LINE on purpose. ~cFile is genuinely CALLED (every scope-exit of a cFile local), and an
// inline body would be inlined at those call sites, deleting the `call` the OG makes -- the failure measured
// in iter-49 on cThePits::BaseDtor.
cFile::~cFile()
{
    CloseFile();
}

// cFile::Size  (OG FUN_004a22c0, 0x004a22c0, 0x0e bytes)
int cFile::Size()
{
    return cFileCat::GetFileCat()->GetFileSize(this);
}

// cFile::SeekCurrent  (OG FUN_004a22e0, 0x004a22e0, 0x15 bytes)
int cFile::SeekCurrent(int offset)
{
    return cFileCat::GetFileCat()->SeekCurrent(this, offset);
}

// cFileCat::SeekCurrent  (OG FUN_004a2d20, 0x004a2d20, 0x5e bytes)
// Loose files seek their OS handle directly; archive files advance the shared GAMEDATA.GTC file's
// position (skipping the seek when it is already there) and track the cursor + cached position.
// Returns the file's new cursor, not the archive position: retail ends with eax = the value stored to +0x0c
// (0x004a2d64 lea eax), and PS2 0x002021f4 leaves the same sum in v0. IDENTIFIED: the same 39 instructions, but the
// tail and the two loads of the position sum come out in other registers.
int cFileCat::SeekCurrent(cFile *f, int offset)
{
    if (!f->IsCatFile())
        return f->InternalSeekCurrent(offset);
    int pos = f->field0c + offset + f->field08;
    if (pos != field44 && m_archive.isArchive == 0)
        m_archive.Seek(pos);
    f->field0c += offset;
    field44 = f->field0c + f->field08;
    return f->field0c;
}

// cFileCat::SetFlags  (OG FUN_004a2d80, 0x004a2d80, 0x28 bytes, ends 0x004a2da8 then EIGHT `90`)
// Set or clear a mask of bits in the flags word at +0x48 -- the same word OpenReleaseFile tests `&1`
// against to decide the archive is disabled. Sits immediately after SeekCurrent (0x004a2d20 + 0x5e =
// 0x004a2d7e), so the compiland was never in doubt.
//
// `ret 8` proves the two-int arity, and the entry `mov eax,[esp+8]` / `test` reads the SECOND
// parameter -- args push right-to-left, so [esp+4] is the mask and [esp+8] the on/off flag.
//
// BOTH ARMS END IN THEIR OWN `ret 8`: MSVC duplicates a bare epilogue rather than jumping over the
// else. The `jz` targets the CLEAR arm, so the SET arm is the fall-through and therefore the `if`
// body in source (branch-arm order = fall-through). `not edx` + `and` is plain `&= ~mask`.
void cFileCat::SetFlags(unsigned int flags, int on)
{
    if (on != 0)
        field48 = (int)((unsigned int)field48 | flags);
    else
        field48 = (int)((unsigned int)field48 & ~flags);
}

// cFileCat::OpenReleaseFile  (OG FUN_004a2a30, 0x004a2a30, 0x170 bytes)
// Catalog-first open: look `name` up in the release-file table (0x88-byte records at field20, count
// field24) using a probe that starts near the last hit (field28), comparing the uppercased path
// dword-by-dword. On a hit, fill the cFile's archive slice (offset/size from record +0x80/+0x84)
// and set `slot`. Skips (returns 0, meaning "not handled here") for the catalog's own files or when
// the archive is disabled.
// The search starts one record before the last hit, since files are read in catalogue order.
int cFileCat::OpenReleaseFile(const char *name, int &slot, cFile *f)
{
    if (state < 2)
        return 0;
    if (name == archiveName)
        return 0;
    if (name == catalogName)
        return 0;
    if (name == compressName)
        return 0;
    if (field48 & 1)
        return 0;

    Initialise(0);
    sDirectoryName tmp(name);
    int start = field28;
    if (start != 0)
        start--;
    PathToUpper(tmp.path);

    sFileCatEntry *rec = 0;
    for (int i = 0; i < field24; i++) {
        int idx = (i + start) % field24;
        if (tmp == field20[idx].name) {
            field28 = idx;
            rec = &field20[idx];
            break;
        }
    }
    if (rec == 0) {
        slot = 0;
        return 1;
    }
    f->field04 = rec->size;
    f->field08 = rec->offset;
    f->field0c = 0;
    slot = 1;
    return 1;
}


// File-scope name scratch (OG fileName): RegisterFileForReading copies the incoming name here
// (inline strcpy) before building the sDirectoryName lookup key. True symbol name unrecovered.

// On-disk catalog record written to FileList.Inf: a 128-byte directory-name followed by the file's
// archive offset and size (0x88 bytes total). Layout confirmed from the RegisterFileForReading /
// OpenReleaseFile field20 record accesses (+0x80 offset, +0x84 size).
struct sCatalogEntry {
    sDirectoryName name;   // +0x00  128-byte path
    int            offset; // +0x80  offset of the data in GAMEDATA.GTC (cFileCat.field14 at append time)
    int            size;   // +0x84  file size in bytes
};

// Case-insensitive compare of two names. Name [inferred]; PS2 cFileCat::RegisterFileForReading 0x00201880 shows the
// inlined result flag, PC 0x004a2810 the byte loop. No other user is known, so it lives here and not in FileName.h.
static inline int MatchesNoCase(const sDirectoryName &x, const sDirectoryName &y)
{
    for (int i = 0; i < 128; i++) {
        char a = UpperCase(x.path[i]);
        char b = UpperCase(y.path[i]);
        if (a != b)
            return 0;
        if (x.path[i] == 0)
            return 1;
    }
    return 1;
}

// cFileCat::RegisterFileForReading  (OG FUN_004a2810, 0x004a2810, 0x213 bytes)
// Add a loose file `f` (opened as `name`) into the GAMEDATA archive + its catalog, while the catalog
// is being built (state == 1). Steps: (1) skip the archive/catalog's own files; (2) if `name` is
// already registered (case-insensitive search of the RAM name list at field18, 0x80-byte records),
// do nothing; (3) otherwise append the 128-byte name to the RAM list, write an 0x88-byte record
// (name + current archive offset + size) to the catalog file, then copy the file's bytes into a
// 2048-aligned, 0xC7-padded transfer buffer and append that to the archive, advancing field14.
// NOTE: the two trailing CloseFile() calls run in reverse open order (arcFile then catFile),
// matching the OG's scope-exit teardown (0x4a22d0 == the ICF-folded twin of cFile::CloseFile).
void cFileCat::RegisterFileForReading(const char *name, cFile *f)
{
    Initialise(0);
    switch (state) {
    case 0:
        return;
    case 1:
        if (name != archiveName && name != catalogName) {
            static char fileName[128];   // 0x00578908 [inferred name]
            strcpy(fileName, name);
            sDirectoryName dir(fileName);

            // Case-insensitive search of the RAM name list (0x80-byte records at field18).
            int i;
            for (i = 0; i < field1c; i++)
                if (MatchesNoCase(dir, field18[i]))
                    break;
            if (i == field1c) {                           // not present -> register it
                if (field1c >= 0x8000)
                    Fatal("cFileCat: Too many files");
                field18[field1c] = dir;
                field1c++;

                int size = f->Size();

                // Append the catalog record for the new file.
                sCatalogEntry entry;
                entry.name = dir;
                entry.offset = field14;
                entry.size = size;
                cFile catFile(catalogName, kFileAppend, 0);
                ConvertFileInts(&entry.offset, 1);      // the other way round it is the same
                ConvertFileInts(&entry.size, 1);
                catFile.Write(&entry, 0x88);

                // Copy the file's bytes into a 2048-aligned, 0xC7-padded buffer and append to the archive.
                int paddedSize = (size + 0x7ff) & ~0x7ff;
                unsigned char *buffer = (unsigned char *)
                    cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)paddedSize, "cFileCat: File transfer buffer");
                for (int n = 0; n < paddedSize; n++)
                    buffer[n] = 0xc7;

                int pos = f->SeekCurrent(0);
                f->Read(buffer, size, 1);
                f->Seek(pos);

                cFile arcFile(archiveName, kFileAppend, 0);
                arcFile.Write(buffer, paddedSize);

                cMemorySystem::GetMemorySys()->FreeMemory(buffer);
                field14 += paddedSize;
                // arcFile/catFile teardown is the scope-exit ~cFile (reverse order: arcFile then catFile).
            }
        }
        break;
    }
}

// A record as it was read: its name in capitals, its numbers in this computer's byte order.
void sFileCatEntry::Convert()
{
    PathToUpper(name.path);
    ConvertFileInts(&offset, 1);
    ConvertFileInts(&size, 1);
}

// Once-guard for the lazy auto-init pass (OG DAT_00578b64): Initialise(0) runs its body at most once.
static int gFileCatInitialised;   // 0x00578b64

// cFileCat::Initialise(int)  (OG FUN_004a25c0, 0x004a25c0, 0x240 bytes)
// Mount / build the GAMEDATA archive catalog, dispatched on `state`:
//   state 0 / default : nothing.
//   state 1 (author/build): allocate the 4MB unique-name pool (field18). If BOTH the archive and the
//                     catalog file exist, load the catalog (records -> field20, uppercase each, copy the
//                     128-byte names into field18, free field20) and measure the archive size into
//                     field14 (must be 2048-aligned, else "offset misaligned"); otherwise create empty
//                     archive + catalog files.
//   state 2 / 3 (runtime mount): load the catalog records into field20 (kept resident, uppercased) and
//                     open the shared archive file (embedded cFile at +0x2c) for reading.
// `param` gates the once-guard: Initialise(0) is the lazy auto-init (runs once); a non-zero arg forces
// a re-run. The OG dispatches via a dense 0..3 jump table (case 0 shares the default/return epilogue).
// `exists` is the PS2 twin's own flag (both files are tested before the branch).
void cFileCat::Initialise(int param)
{
    if (param == 0) {
        if (gFileCatInitialised != 0)
            return;
        gFileCatInitialised = 1;
    }
    field48 = 0;
    switch (state) {
    case 0:
        return;
    case 1: {
        field18 = (sDirectoryName *)cMemorySystem::GetMemorySys()->GetMemoryHigh(0x400000, "cFileCat: Unique file list");
        int exists = FileExists(archiveName) && FileExists(catalogName);
        if (!exists) {
            // Missing archive or catalog -> create empty files to build into.
            cFile arc(archiveName, kFileWrite, 0);
            cFile cat(catalogName, kFileWrite, 0);
            // teardown = scope-exit ~cFile (reverse: ~cat then ~arc).
        } else {
            // Both files present -> load the existing catalog.
            cFile cat(catalogName, kFileRead, 0);
            int size = cat.Size();
            field20 = (sFileCatEntry *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)size, "cFileCat: File entry list");
            cat.Read(field20, size, 1);
            field24 = size / 0x88;
            for (int i = 0; i < field24; i++)
                field20[i].Convert();
            field1c = field24;
            sFileCatEntry *entry = field20;
            for (int j = 0; j < field1c; j++, entry++)
                field18[j] = entry->name;
            cMemorySystem *memory = cMemorySystem::GetMemorySys();
            memory->FreeMemory(field20);

            cFile arc(archiveName, kFileRead, 0);
            field14 = arc.Size();
            if (field14 & 0x7ff)
                Fatal("offset misaligned");
            // arc/cat teardown = scope-exit ~cFile (reverse order: ~arc then ~cat) at the block brace.
        }
        break;
    }
    case 2:
    case 3: {
        // Runtime mount: read the resident catalog and open the shared archive for reading.
        cFile cat(catalogName, kFileRead, 0);
        int size = cat.Size();
        field20 = (sFileCatEntry *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)size, "cFileCat: File entry list");
        cat.Read(field20, size, 1);
        field24 = size / 0x88;
        for (int i = 0; i < field24; i++)
            field20[i].Convert();
        m_archive.OpenFile(archiveName, kFileRead, 0);
        // cat teardown = scope-exit ~cFile at the block brace.
        break;
    }
    }
}

// FileExists  (OG FUN_004a2300, 0x004a2300, 0x12 bytes) — free helper; forwards to the catalog.
int FileExists(const char *name)
{
    return cFileCat::GetFileCat()->FileExists(name);
}

// sFileName::MakeNameTemporary  (OG FUN_004a2380, 0x004a2380, 0x33 bytes)
// Append a '~' marker to the name (inlined strcat).
void sFileName::MakeNameTemporary()
{
    strcat(name, "~");
}

// sFileName::GetSmallerName  (OG FUN_004a2420, 0x004a2420, 0x3e bytes)
// Copy the base name (after the last '\\') into `out` (a 24-byte String24), capped at 17 chars,
// then strip the extension. `out` is a reference (pointer to +0), so codegen is identical to a char*.
void sFileName::GetSmallerName(String24 &out)
{
    char *base = strrchr(name, '\\');
    if (base == 0)
        base = name;
    else
        base++;
    strncpy(out.d, base, 0x11);
    out.d[0x11] = 0;
    char *dot = strrchr(out.d, '.');
    if (dot != 0)
        *dot = 0;
}

// sFileName::GetFileExtension  (OG FUN_004a23c0, 0x004a23c0, 0x1f bytes)
// Return a pointer just past the first '.' in the name (scanning up to 0x80 chars), or 0 if none.
// FUNCTIONAL FLOOR under the TU's sp5/O2 (58%, behaviorally exact): sp5/base peel the first
// iteration (load name[0] into a reg + a rotated loop) whereas the OG keeps a flat top-tested loop
// comparing memory directly. Verified 100% under pack/pack5 (a backend loop-peel sensitivity) but
// the File Support Generic.cpp TU is product-11 (sp5). Not source-resolvable so far (tried
// while / do-while / continue / goto-CFG). Same class as FindBestBlock / FileExists loop rotation.
const char *sFileName::GetFileExtension() const
{
    int i = 0;
    do {
        if (name[i] == '.')
            break;
        i++;
    } while (i < 0x80);
    if (i == 0x80)
        return 0;
    return name + i + 1;
}

// sFileName::SetName  (OG FUN_004a23e0, 0x004a23e0, 0x33 bytes, ends 0x004a2413 then THIRTEEN `90`)
// Re-point an existing sFileName at a new path: zero the whole 128-byte buffer, then copy the string.
// Bracketed by GetFileExtension (0x004a23c0 + 0x1f = 0x004a23df) and GetSmallerName (0x004a2420), both
// already in this TU -- homed with no ambiguity.
//
// THE BODY IS THE const-char* CTOR'S, VERBATIM: `mov ecx,0x20` / `xor eax,eax` / `rep stosd` is the
// intrinsic memset of 0x20 dwords = 128 bytes (the size lives in that masked immediate -- the same
// masked immediate that once made this type look 24 bytes wide), then `or ecx,-1` / `repne scasb` /
// `not ecx` / `sub edi,ecx` / `shr ecx,2` / `rep movsd` / `and ecx,3` / `rep movsb` is the intrinsic
// strcpy. Both come from the #pragma intrinsic at the top of this file; no CRT call is emitted.
//
// `ret 4` confirms the single pointer argument, and `mov edx,ecx` at entry parks `this` in edx so edi
// can be reloaded twice (once as the memset destination, once as the copy destination).
void sFileName::SetName(const char *s)
{
    memset(name, 0, sizeof(name));
    strcpy(name, s);
}

// cFile::OpenFile  (OG FUN_004a21f0, 0x004a21f0, 0x9a bytes)
// Open `name` according to `type`, storing the resulting handle/flag into *result (if given).
// READ tries the GAMEDATA catalog first (OpenReleaseFile); on a catalog miss it opens the loose
// file and registers it. WRITE/ALL/APPEND go straight to the platform openers. The compiler
// keeps `handle` in the (now-dead) `name` argument slot — see the evidence packet.
void cFile::OpenFile(const char *name, FileAccessType type, int *result)
{
    int handle;

    switch (type) {
    case kFileRead:
        if (cFileCat::GetFileCat()->OpenReleaseFile(name, handle, this) == 0) {
            handle = OpenFileForReading(name);
            if (handle != 0)
                cFileCat::GetFileCat()->RegisterFileForReading(name, this);
        }
        break;
    case kFileWrite:
        handle = OpenFileForWriting(name);
        break;
    case kFileAll:
        handle = OpenFileForAll(name);
        break;
    case kFileAppend:
        handle = OpenFileForAppending(name);
        break;
    }

    if (result != 0)
        *result = handle;
}

// File-scope path helper  (OG FUN_004a2460, 0x004a2460, 0x1c bytes)
// Uppercase a 128-byte path buffer in place (a..z -> A..Z) for case-insensitive
// catalog matching. Called only from within this TU (the Initialise /
// RegisterFileForReading / OpenReleaseFile paths). PS2 exposes no external symbol
// for it (inlined or file-static there), so the name is local/descriptive.
// TODO: confirm name + whether it is really an sDirectoryName method.
void PathToUpper(char *p)
{
    int i = 0;
    do {
        char c = p[i];
        if (c >= 'a' && c <= 'z')
            p[i] = (char)(c & 0xDF);
        i++;
    } while (i < 0x80);
}


// sFileName::sFileName()  (OG FUN_004a2360, 0x12 bytes) and sFileName::sFileName(const char *)
// (OG FUN_004a2320, 0x35 bytes) -- zero the 128-byte path buffer, and for the const-char* form copy the
// string in. These are the SAME OG addresses as the sDirectoryName ctors defined above: the two types have
// identical bodies and MSVC ICF-folded them into one entry each. The fold is a LINKER fact, not a source
// fact, so both names need a definition here -- which is exactly why sFileName's two ctors were unresolved
// while sDirectoryName's were not.
sFileName::sFileName()
{
    memset(name, 0, sizeof(name));
}

sFileName::sFileName(const char *s)
{
    memset(name, 0, sizeof(name));
    strcpy(name, s);
}
