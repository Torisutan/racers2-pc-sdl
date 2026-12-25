#ifndef LR2_FILE_H
#define LR2_FILE_H
#include "LayoutCheck.h"

#include "FileName.h"   // sFileName / sDirectoryName value types (canonical home) + String24

// File Support Generic.cpp — cFile / cFileCat + the GAMEDATA archive catalog & LZ decompressor
// (PC reconstruction). Byte-match target. The sFileName/sDirectoryName/String24 name buffers live in
// FileName.h / String24.h (shared with Application.cpp + TerrainGeneric.cpp, which model cFile locally).
// PS2 oracle: File Support Generic.cpp (LR2.MAP); query with
//   python tools/ps2_query.py owner "File Support Generic.cpp"
// PC cluster (Ghidra): the TU occupies the sequential symbol block around
//   0x004a20d0-0x004a25c0+; anchors:
//     cFile::cFile(...)             FUN_004a21b0 (0x004a21b0, 0x35)
//     cFileCat::cFileCat()          FUN_004a2560 (0x004a2560, 0x53)
//     cFileCat::Initialise / catalog init region  0x004a25c0+
// On-disk-format oracle: docs/reference/UNGTC-master/ungtc.cpp.

// FileAccessType — cFile open mode (arg to cFile::cFile / cFile::OpenFile). The VALUES 0..3 are
// HIGH (decoded from the CreateFileA access/creation flags in the platform openers), but the
// enumerator NAMES are compile-time constants absent from the PS2 map, so they are local/TODO.
enum FileAccessType {
    kFileRead   = 0,   // GENERIC_READ / OPEN_EXISTING  (catalog-first; OpenFileForReading)
    kFileWrite  = 1,   // GENERIC_READ|WRITE / CREATE_ALWAYS  (OpenFileForWriting)
    kFileAll    = 2,   // read+write  (OpenFileForAll)
    kFileAppend = 3    // append  (OpenFileForAppending)
};

struct cFileCat;  // catalog singleton; full layout out of scope here (see cFileCat evidence)

// cFile — an open engine file (loose Win32 file or a slice of the GAMEDATA.GTC archive).
// 24-byte, non-polymorphic (the ctor stores no vtable). Layout from the PC disassembly of the
// ctor (0x004a21b0), OpenFileForReading (0x004a4570), and OpenReleaseFile (0x004a2a30).
struct cFile {
    void *hFile;      // +0x00  Win32 HANDLE for a loose file; 0 for an archive slice
    int   field04;    // +0x04  file SIZE for an archive slice (catalog entry +0x84); -1 for a loose file
                      //        (ctor -1; GetFileSize/CloseFile branch on == -1 to mean "loose")
    int   field08;    // +0x08  ctor  0; archive: catalog entry +0x80   (TODO role)
    int   field0c;    // +0x0c  ctor  0; cursor/position                (TODO role)
    int   field10;    // +0x10  ctor -1                                 (TODO role)
    int   isArchive;  // +0x14  ctor  0; set 1 when reading from GAMEDATA.GTC

    // Game-supplied engine hook (STATIC, no this): the file-system mode the engine should run in.
    // Lives in Load World.cpp with the other UserFunc_ hooks, NOT in File.cpp -- it is the title's
    // answer to an engine question, so it is defined next to TimeBar_UserFunc_SetParams.
    // Callers: cFileCat::cFileCat, cCompressedArchive::cCompressedArchive, WriteErrorMessage.
    static int UserFunc_GetFileSysMode();                               // FUN_0049ada0 (returns 3)

    // Inlined in cFileCat::cFileCat (0x004a257a..0x004a2589).
    cFile() : hFile(0), field04(-1), field08(0), field0c(0), field10(-1), isArchive(0) {}
    cFile(const char *name, FileAccessType type, int *result);          // FUN_004a21b0
    ~cFile();                                                            // FUN_004a22d0 (ICF twin of CloseFile; scope-exit teardown)
    void OpenFile(const char *name, FileAccessType type, int *result);  // FUN_004a21f0

    // Accessors — thin forwarders to the catalog singleton (which handles the archive-vs-loose
    // split). Confirmed __thiscall(this).
    int  Read(void *buf, int size, int count);    // FUN_004a2290  -> cFileCat::ReadData(this,...); returns bytes read
    void CloseFile();                             // FUN_004a22b0  -> cFileCat::CloseFile(this)
    int  Size();                                  // FUN_004a22c0  -> cFileCat::GetFileSize(this)
    int  SeekCurrent(int offset);                 // FUN_004a22e0  -> cFileCat::SeekCurrent(this,offset); returns new pos

    // Platform openers, defined in the File Support.cpp TU (extern here). Return nonzero on
    // success (the Win32 handle validity). Confirmed __thiscall(this, name).
    int OpenFileForReading(const char *name);     // FUN_004a4570
    int OpenFileForWriting(const char *name);     // FUN_004a4620
    int OpenFileForAll(const char *name);         // FUN_004a46a0
    int OpenFileForAppending(const char *name);   // FUN_004a47b0

    // Platform loose-file primitives (File Support.cpp TU; extern), operating on hFile (+0x00).
    void InternalCloseFile();                     // FUN_004a4b60 (CloseHandle; hFile=-1)
    int  InternalSize();                          // FUN_004a4b40 (GetFileSize(hFile); 0 if invalid)
    int  InternalRead(void *buf, int size, int offset, int count);  // FUN_004a4a90 (archive->ReadDecompressed / loose->InternalReadFile)
    // Loose-file read leaf: ReadFile(hFile, buf, size, &bytesRead, 0); return bytesRead==size.
    // Extra args (offset,count) are ignored (the file is pre-positioned by Seek). __thiscall.
    // Name inferred (PC-specific; no PS2 symbol -- PS2 has no loose/archive split). TODO confirm.
    int  ReadDecompressed(void *buf, int size, int offset, int count);
    int  InternalReadFile(void *buf, int size, int offset, int count);  // FUN_004a4ac0
    int  Write(const void *buf, int size);        // FUN_004a4b00 (WriteFile; returns all-written)
    int  Seek(int offset);                        // FUN_004a4740 (clamp to +/-Size; SetFilePointer; ret pos, 0 on fail)
    int  GetToEndOfFile();                             // FUN_004a4720 (LR2.MAP; SetFilePointer to FILE_END; ret pos, 0 on fail)
    int  InternalSeekCurrent(int offset);         // FUN_004a4790 (SetFilePointer FILE_CURRENT; ret pos, 0 on fail)
    void ChangeFileExtension(const char *, const char *);               // LR2.MAP, unused; return type [inferred]
    int IsCatFile();                                                    // LR2.MAP, unused; return type [inferred]
};

// A release-catalog record (0x88 bytes): the uppercased name, then the slice's archive offset and size.
// PS2 OpenReleaseFile (0x00201ca0) copies +0x84 into the cFile size and +0x80 into its base; the name is
// compared dword-by-dword over all 128 bytes. Type and field names [inferred].
struct sFileCatEntry {
    sDirectoryName name;      // +0x00
    int            offset;    // +0x80  archive offset -> cFile base
    int            size;      // +0x84  byte size      -> cFile size
};
LR2_CHECK(sizeof(sFileCatEntry) == 0x88);

// cFileCat — the archive catalog singleton. NON-polymorphic (the ctor stores no vtable; +0x00 is
// a plain int state). Layout from the ctor (0x004a2560), OpenReleaseFile (0x004a2a30), and
// RegisterFileForReading (0x004a2810). Field names beyond the header + the three catalog filenames
// are provisional (fieldNN) with TODO roles from the observed accesses.
struct cFileCat {
    int    state;         // +0x00  init from FUN_0049ada0 (=3); OpenReleaseFile treats <2 as "not ready"
    char  *archiveName;   // +0x04  "GameData.Dat"
    char  *catalogName;   // +0x08  "FileList.Inf"
    char  *compressName;  // +0x0c  gCompressInfName -> "COMPRESS.INF"
    int    field10;       // +0x10  (ctor leaves untouched)
    int    field14;       // +0x14  archive write cursor: next free offset in GAMEDATA.GTC, advanced
                          //         by the 2048-aligned padded size each RegisterFileForReading append.
    sDirectoryName *field18;  // +0x18  RAM name-record array base: 0x80-byte records, each a sDirectoryName.
                          //         RegisterFileForReading appends the registered name here.
    int    field1c;       // +0x1c  RAM name-record count (bumped per append; capped at 0x8000).
    sFileCatEntry *field20;   // +0x20  catalog release-file records base (0x88-byte: sDirectoryName + offset + size)
    int    field24;       // +0x24  catalog release-file record count (OpenReleaseFile / FileExists search these)
    int    field28;       // +0x28  OpenReleaseFile last-index cache (TODO)
    cFile  m_archive;     // +0x2c  the open GameData.Dat; the atexit destructor 0x004a2550 calls ~cFile on it
    int    field44;       // +0x44  init -1; ReadData cached archive position (base+cursor)
    int    field48;       // +0x48  flags (OpenReleaseFile tests &1)

    cFileCat();                                                    // FUN_004a2560
    static cFileCat *GetFileCat();                                 // FUN_004a2500
    void SetFlags(unsigned int flags, int on);                          // 0x004a2d80 (LR2.MAP: unsigned int, int) set or clear flag bits
    void Initialise(int);                                          // FUN_004a25c0 (loads FILELIST/COMPRESS)
    int  FileExists(const char *name);                             // FUN_004a2c60
    int  OpenReleaseFile(const char *name, int &slot, cFile *f);   // FUN_004a2a30
    void RegisterFileForReading(const char *name, cFile *f);       // FUN_004a2810
    int  ReadData(cFile *f, void *buf, int size, int count);       // FUN_004a2ba0; returns bytes read
    int  SeekCurrent(cFile *f, int offset);                        // FUN_004a2d20; returns new pos
    void CloseFile(cFile *f);                                      // FUN_004a2c20 (loose: CloseHandle)
    int  GetFileSize(cFile *f);                                    // FUN_004a2c40 (loose: GetFileSize)
    void AddFileToConcatBuild(const char *, int);                       // LR2.MAP, unused; return type [inferred]
    void ConvertMipToNomip(char *);                                     // LR2.MAP, unused; return type [inferred]
    void ConvertNomipToMip(char *);                                     // LR2.MAP, unused; return type [inferred]
    int IsMipFile(char *);                                              // LR2.MAP, unused; return type [inferred]
    int IsNomipFile(char *);                                            // LR2.MAP, unused; return type [inferred]
    void ReadFlags();                                                   // LR2.MAP, unused; return type [inferred]
    void RemoveFileFromConcatBuild(const char *);                       // LR2.MAP, unused; return type [inferred]
    void StartANewConcatBuild();                                        // LR2.MAP, unused; return type [inferred]
};

int FileExists(const char *name);   // 0x004a2300, asks the catalog
int GetDriveKind(const char *path); // 0x004a4bc0 [inferred] 0 removable, 1 fixed, 2 network, 3 RAM disk, 4 CD, 5 none

#endif // LR2_FILE_H
