#ifndef LR2_FILEDATA_H
#define LR2_FILEDATA_H

#include "FloatBits.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The game's files are little-endian images of the structures of the 32-bit original, pointers included. These two take
// them apart and put them together number by number, so the result does not depend on the byte order, the alignment or
// the size of a pointer of the computer.

// Reads one number after the other. Behind the end of the data everything is 0 and `failed` is set.
struct cFileReader {
    const unsigned char *data;
    size_t               size;
    size_t               pos;
    bool                 failed;

    cFileReader(const void *image, size_t bytes) : data((const unsigned char *)image), size(bytes), pos(0), failed(false) {}

    // The next `bytes` bytes, or 0 if there are fewer.
    const unsigned char *Take(size_t bytes)
    {
        if (failed || bytes > size - pos) {
            failed = true;
            return 0;
        }
        const unsigned char *result = data + pos;
        pos += bytes;
        return result;
    }
    void Skip(size_t bytes) { Take(bytes); }

    uint8_t Byte()
    {
        const unsigned char *p = Take(1);
        return (uint8_t)(p ? p[0] : 0);
    }
    int8_t   SignedByte() { return (int8_t)Byte(); }
    uint16_t Word()
    {
        const unsigned char *p = Take(2);
        return (uint16_t)(p ? p[0] | p[1] << 8 : 0);
    }
    int16_t  Short() { return (int16_t)Word(); }
    uint32_t Unsigned()
    {
        const unsigned char *p = Take(4);
        return p ? p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24 : 0;
    }
    int32_t Int() { return (int32_t)Unsigned(); }
    float   Float() { return BitsToFloat(Int()); }
    void    Bytes(void *out, size_t bytes)
    {
        const unsigned char *p = Take(bytes);
        if (p)
            memcpy(out, p, bytes);
        else
            memset(out, 0, bytes);
    }
};

// For tables without pointers, which can stay as they were read: turns `count` numbers of the file, one behind the other, into
// the computer's own where they are. They need not be aligned.
inline void ConvertFileInts(void *data, size_t count)       // 4 bytes each, whole numbers or floats
{
    unsigned char *place = (unsigned char *)data;
    cFileReader file(data, count * 4);
    for (size_t i = 0; i < count; i++) {
        uint32_t value = file.Unsigned();
        memcpy(place + i * 4, &value, 4);
    }
}
inline void ConvertFileShorts(void *data, size_t count)     // 2 bytes each
{
    unsigned char *place = (unsigned char *)data;
    cFileReader file(data, count * 2);
    for (size_t i = 0; i < count; i++) {
        uint16_t value = file.Word();
        memcpy(place + i * 2, &value, 2);
    }
}

// A number of a file that holds bit fields: puts the fields where this computer's compiler has them. The files count them from the
// lowest bit; compilers for big-endian computers begin at the highest one.
struct cBitFields {
    uint32_t file;
    uint32_t memory;
    int      used;
    int      size;          // of the number, in bits
    bool     lowestFirst;

    static bool LowestFirst()
    {
        struct {
            unsigned int first : 1;
            unsigned int others : 31;
        } probe = { 1, 0 };
        uint32_t word;
        static_assert(sizeof(probe) == sizeof(word), "bit fields share a number");
        memcpy(&word, &probe, sizeof(word));
        return word == 1;
    }

    cBitFields(uint32_t number, int bits) : file(number), memory(0), used(0), size(bits), lowestFirst(LowestFirst()) {}

    // The next field, `width` bits wide.
    void Take(int width)
    {
        const uint32_t field = file >> used & (0xffffffffu >> (32 - width));
        memory |= field << (lowestFirst ? used : size - used - width);
        used += width;
    }
};

// Writes one number after the other into memory that is large enough.
struct cFileWriter {
    unsigned char *data;
    size_t         pos;

    cFileWriter(void *image) : data((unsigned char *)image), pos(0) {}

    void Byte(unsigned int value) { data[pos++] = (unsigned char)value; }
    void Short(unsigned int value)
    {
        Byte(value & 0xff);
        Byte(value >> 8 & 0xff);
    }
    void Int(int32_t value) { Int((uint32_t)value); }
    void Int(uint32_t value)
    {
        Short(value & 0xffff);
        Short(value >> 16);
    }
    void Float(float value) { Int((uint32_t)FloatBits(value)); }
    void Zeros(size_t bytes)
    {
        memset(data + pos, 0, bytes);
        pos += bytes;
    }
};

// Lays several arrays into one block of memory, each at an address that suits its type. Without a block it only counts, so
// the same code gives the size first and fills the block after.
struct cBlockLayout {
    void  *block;
    size_t used;

    cBlockLayout(void *memory = 0) : block(memory), used(0) {}

    template <class T> T *Take(size_t count)
    {
        used = (used + alignof(T) - 1) / alignof(T) * alignof(T);
        void *place = block ? (char *)block + used : 0;
        used += count * sizeof(T);
        return count != 0 ? static_cast<T *>(place) : 0;
    }
};

#endif // LR2_FILEDATA_H
