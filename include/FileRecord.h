#ifndef LR2_FILERECORD_H
#define LR2_FILERECORD_H

#include "File.h"
#include "FileData.h"

// The next BYTES bytes of an open file, to be taken apart number by number (FileData.h). `found` is 0 if nothing could be read;
// all numbers are 0 then.
template <size_t BYTES> struct cFileRecord : cFileReader {
    int found;

    explicit cFileRecord(cFile &file) : cFileReader(image, BYTES)
    {
        memset(image, 0, BYTES);
        found = file.Read(image, (int)BYTES, 1);
    }
    cFileRecord(const cFileRecord &) = delete;              // `data` points into the record itself
    cFileRecord &operator=(const cFileRecord &) = delete;

private:
    unsigned char image[BYTES];
};

inline int ReadFileInt(cFile &file) { return cFileRecord<4>(file).Int(); }

#endif // LR2_FILERECORD_H
