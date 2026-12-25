#ifndef LR2_OBJECT_AT_H
#define LR2_OBJECT_AT_H

#include <assert.h>
#include <stdint.h>

// The object that lies at `address`, for memory whose layout is only known at run time: vertices with their stride, lists with
// their element size, tables of files. x86 reads a number from any address; other computers (PSP, some ARM instructions) stop
// if it does not suit the type. So whoever lays out such memory keeps strides and offsets at multiples of the alignment; debug
// builds check it here, the sanitizer builds at every access. For data that may lie anywhere there is cFileReader (FileData.h).
template <class T> inline T *ObjectAt(void *address)
{
    assert(reinterpret_cast<uintptr_t>(address) % alignof(T) == 0);
    return static_cast<T *>(address);
}
template <class T> inline const T *ObjectAt(const void *address)
{
    assert(reinterpret_cast<uintptr_t>(address) % alignof(T) == 0);
    return static_cast<const T *>(address);
}

#endif // LR2_OBJECT_AT_H
