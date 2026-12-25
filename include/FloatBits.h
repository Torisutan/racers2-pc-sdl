#ifndef LR2_FLOATBITS_H
#define LR2_FLOATBITS_H

#include <stdint.h>
#include <string.h>

// The bits of a float as a number and back. The game compares and changes floats this way in many places; reading a float
// through a pointer to int is not allowed in C++, a copy is.
inline int32_t FloatBits(float value)
{
    int32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// Also true for -0.
inline bool HasSignBit(float value)
{
    return FloatBits(value) < 0;
}

inline float BitsToFloat(int32_t bits)
{
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

#endif // LR2_FLOATBITS_H
