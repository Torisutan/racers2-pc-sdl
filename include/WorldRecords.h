#ifndef LR2_WORLDRECORDS_H
#define LR2_WORLDRECORDS_H

#include "FileData.h"
#include "String24.h"

// A world file is a list of objects: a head, then the start record of the object's class (sInit...). The file holds these records
// as they lay in the memory of the 32-bit original.

// The head in front of each record; 0x24 bytes in the file.
struct sWorldRecordHead {
    int      tag;           // the same in every record of the game's files
    String24 className;     // cClassRegister key
    int      version;
    int      dataSize;      // of the record in the file

    // 0 if the data ends within the head or the size makes no sense.
    int Read(cFileReader &file);
};

// The size of the start record of a class in this computer's memory; `fileSize` is its size in the file.
size_t WorldRecordSize(const char *className, size_t fileSize);

// Reads the start record of a class into `out`, which has WorldRecordSize bytes and starts at an address fit for a pointer.
// Pointers are set to 0.
void ReadWorldRecord(const char *className, const void *image, size_t fileSize, void *out);

#endif // LR2_WORLDRECORDS_H
