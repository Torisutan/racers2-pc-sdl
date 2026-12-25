#ifndef LR2_FILENAME_H
#define LR2_FILENAME_H

#include "String24.h"   // sFileName::GetSmallerName(String24&) out param (distinct 24-byte type)

// File Support Generic.cpp — the two fixed-size name/path VALUE types (sFileName, sDirectoryName).
// Split out of File.h so consumers that need only the name buffers (Application.cpp, TerrainGeneric.cpp)
// can share the canonical definitions without pulling in File.h's cFile/cFileCat (which those TUs model
// locally). File.h #includes this header; the canonical home for both types is here.
//
// KEYSTONE RESOLVED 2026-07-18 (PS2 oracle, iron-rule #2 beats the type-blind byte-match):
// sFileName and sDirectoryName are BOTH 128-byte buffers. PS2 sFileName::sFileName() @0x200fe0 and
// sFileName::sFileName(const char*) @0x200f90 BOTH zero 0x80 bytes; sDirectoryName::sDirectoryName()
// @0x201110 also zeros 0x80. On PC these ctors ICF-fold: FUN_004a2360 = sFileName()==sDirectoryName(),
// FUN_004a2320 = sFileName(const char*) [twin used at sDirectoryName's const-char* sites too].
// The DISTINCT 24-byte type (FUN_004a2170/2130) is String24 (String24.h), NOT sFileName — the old
// "sFileName = char name[24]" was a mis-attribution the masked `mov ecx,#` memset immediate hid.

// sFileName — a fixed 128-byte file-path holder. sizeof 0x80 (PS2 & PC ctors zero 0x80). Holds a
// full backslash-separated path built by sDirectoryName::GetFileName. Its methods scan/copy the
// NUL-terminated name (literal 0x80 bound, no sizeof dependency). The default + const-char* ctors are
// declared-only: their byte-match evidence is the ICF-twin sDirectoryName ctors (FUN_004a2360 /
// FUN_004a2320), so no separate golden is needed.
struct sFileName {
    char name[128];  // +0x00  backslash-separated path, NUL-terminated

    // No destructor: the atexit stubs of the function-local static paths (Race Start 0x40f7e0) are VC6's own,
    // emitted for any such static with a constructor; the file-scope descriptors holding one register none.
    sFileName();                           // FUN_004a2360  zero the buffer (ICF twin of sDirectoryName())
    sFileName(const char *s);              // FUN_004a2320  zero, then copy s

    const char *GetFileExtension() const;  // FUN_004a23c0  ptr past the first '.', or 0 (scans 0x80)
    void GetSmallerName(String24 &out);    // FUN_004a2420  basename (<=17 chars) minus extension -> out
    void MakeNameTemporary();              // FUN_004a2380  append '~' to the name
    void MakeNamePermanent();              // LR2.MAP, unused; return type [inferred]
    int  IsTemporary() const;              // LR2.MAP, unused; return type [inferred]
    void ConvertToUpperCase();             // LR2.MAP, unused; return type [inferred]
    void SetName(const char *s);               // FUN_004a23e0  zero + copy s [declared-only; not reconstructed]
};

// sDirectoryName — a fixed 128-byte directory-path holder, the sibling of sFileName (identical layout;
// distinct only by method set). PS2 lists sDirectoryName::sDirectoryName() + sDirectoryName::GetFileName
// in File Support Generic.cpp. The default ctor ICF-folds with sFileName() (FUN_004a2360); the
// const-char* ctor (FUN_004a2320) is the twin of sFileName's (used by File.cpp's catalog-key scratch).
struct sDirectoryName {
    char path[128];  // +0x00  backslash-separated directory path, NUL-terminated

    sDirectoryName();                 // FUN_004a2360  zero the buffer (ICF twin of sFileName())
    sDirectoryName(const char *s);    // FUN_004a2320  zero, then copy s (ICF twin of sFileName(const char*))

    void GetFileName(sFileName &out, const char *name);  // FUN_004a2480  out = path + "\\" + name
    void SetName(const char *s);                         // LR2.MAP, unused; return type [inferred]
    void GetSmallerName(String24 &out);                  // LR2.MAP, unused; return type [inferred]

    // Compares the whole buffer a dword at a time. Name [inferred]; PS2 cFileCat::FileExists 0x00202020 shows the
    // inlined result flag.
    int operator==(const sDirectoryName &other) const
    {
        const int *p = (const int *)path;
        const int *q = (const int *)other.path;
        const int *end = p + sizeof(path) / sizeof(int);
        while (p < end) {
            if (*p != *q)
                return 0;
            p++;
            q++;
        }
        return 1;
    }
};

#endif // LR2_FILENAME_H
