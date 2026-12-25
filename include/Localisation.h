#ifndef LR2_LOCALISATION_H
#define LR2_LOCALISATION_H

// Localisation Strings.cpp — cLocalisationStringsManager (PC reconstruction). Byte-match target.
// PS2 oracle: Localisation Strings.cpp (LR2.MAP); query with
//   python tools/ps2_query.py owner "Localisation Strings.cpp"
// Loads per-language localisation string tables (a set of files distinguished by extension), and
// resolves a string id (or a String24 key) to a wide (unsigned short) string. Sits on the File +
// Memory subsystems (both DONE). Located on PC via the GetMemory tag strings
//   "Localisation - File extension array space" @0x54a2f0, "Localisation strings buffer" @0x54a2d4,
//   "Localisation strings order lookup" @0x54a2b0, and the default "Not A String" @0x54a2a0.
//
// PC cluster (Ghidra):
//   ctor                   FUN_004b7550 (PS2 0x2e7f50)
//   Initialise             FUN_004b75c0 (PS2 0x2e8020)
//   Destroy                FUN_004b7740 (PS2 0x2e8210)
//   GetString(int,...)     FUN_004b78c0 (PS2 0x2e83f0)
//   GetString(String24&,.) FUN_004b7910 (PS2 0x2e8450)
//   SetFileExtension(int)  FUN_004b79c0 (PS2 0x2e8580)
//   SetUpOrderLookupTable  FUN_004b7a60 (PS2 0x2e8600)
//   dtor / LoadLocalisationFile — not yet located on PC.

#include "File.h"          // pulls in String24.h (the 24-byte GetString key type) + sDirectoryName
#include "MemorySystem.h"

// GetString's key is a String24 (24-byte buffer, String24.h) — attested by the PS2 mangling
// GetString__27cLocalisationStringsManagerFRC8String24RPUs (RC8String24 = const String24&). This was
// previously mis-typedef'd to sFileName; String24 (24) and sFileName (128) are distinct (see File.h).

// An order-lookup table entry (+0xd0 array): a key string + its string id, sorted by key so
// GetString(const String24&) can binary-search. Built by SetUpOrderLookupTable.
struct sLocOrderEntry {
    char *key;    // +0x00  pointer to the loaded key string
    int   index;  // +0x04  string id
};

// cLocalisationStringsManager — owns the per-language string tables. Field offsets confirmed from
// the PC disassembly of the ctor, Initialise, GetString(int) and SetUpOrderLookupTable.
struct cLocalisationStringsManager {
    char           *extArray;        // +0x00  file-extension array (count entries, 4 bytes each)
    int             count;           // +0x04  number of language files / extensions
    sDirectoryName  name;            // +0x08  base filename (128 bytes) SetFileExtension appends to
    int             maxStringSize;   // +0x88  largest loaded file size
    char           *stringsBuffer;   // +0x8c  loaded string-file buffer
    int             stringCount;     // +0x90  number of strings in the loaded table
    char           *loadedData;      // +0x94  loaded table base (offset entries, `stride`-strided)
    int             stride;          // +0x98  per-entry stride in the loaded table (bytes)
    unsigned short *stringsBase;     // +0x9c  wide-string pool base
    unsigned short  defaultStr[24];  // +0xa0  the "Not A String" fallback (widened chars)
    void           *orderTable;      // +0xd0  sorted {key,index} lookup table

public:
    cLocalisationStringsManager();                    // FUN_004b7550
    ~cLocalisationStringsManager();                   // 0x00479030 (PS2 0x002e7fd0; empty, folded)

    // Build the extension array from `extSrc` (count 4-byte entries), size the string buffer to the
    // largest of the `count` language files, load file 0's table into it, and allocate the order
    // table. `fname` is the base filename (copied into `name`).
    void Initialise(const sDirectoryName &fname, const char *extSrc, int count);  // FUN_004b75c0

    // GetString(int index, unsigned short*& out) -> always 1. Resolves a string id to its wide
    // string via the loaded offset table; out-of-range ids yield the "Not A String" fallback.
    int GetString(int index, unsigned short *&out);   // FUN_004b78c0

    // GetString(const String24& key, ...) -> binary-search the sorted order table for the key's id,
    // then resolve it through GetString(int). Returns 1.
    int GetString(const String24 &key, unsigned short *&out);   // FUN_004b7910

    // Load one localisation table into the string buffer (from file when `data`==0, else copy `data`
    // in), fix up its per-string offsets, set loadedData/stringCount/stringsBase, and (re)build the
    // order table. `stride` is the per-entry stride.
    void LoadLocalisationFile(int idx, void *data, int stride);   // FUN_004b77b0

    // Build the sorted order-lookup table (+0xd0) from the loaded string keys via an insertion sort
    // (binary-search the insert position among the already-placed entries, shift, insert {key,i}).
    void SetUpOrderLookupTable();                              // FUN_004b7a60

    // Set the base filename's extension to the `extIdx`-th entry of the extension array. If `name`
    // already has an extension, overwrite it in place; otherwise append ".<ext>".
    void SetFileExtension(int extIdx);                          // FUN_004b79c0

    // Free every heap buffer this owns (order table, string buffer, extension array) and reset the
    // counts. Safe to call when nothing is loaded (each free is guarded).
    void Destroy();                                   // FUN_004b7740
};

#endif // LR2_LOCALISATION_H
