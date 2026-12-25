// retail.h -- calls functions of the original exe beside those of the port, with the same values.
#pragma once
#include <string.h>

namespace retail {
extern bool original;   // the test body runs twice: first the port's functions, then the original's
void LowPrecision(bool on);   // x87 with 24 bits, as the original sets it for its frame

// The port's function or the original one at `address`. The type comes from the port's declaration, so calling convention
// and arguments fit. For a member function this works because a pointer to one is a plain address (single inheritance).
template <class F> F At(unsigned address, F port)
{
    static_assert(sizeof(F) <= 8, "not an address");   // 8: with the offset of the base class, which stays
    LowPrecision(true);
    if (original) {
          // until the next Write: the values are made with the port's functions
        memcpy(&port, &address, 4);
    }
    return port;
}

// A variable of the original exe.
template <class T> T &Var(unsigned address) { return *(T *)address; }

void Write(const void *data, int size);   // a result; compared in words of 4 bytes, two NaNs count as equal, and 0 and -0
inline void W(float f) { Write(&f, 4); }
inline void W(int i) { Write(&i, 4); }
template <class T> void W(const T &value) { Write(&value, sizeof(value)); }
void Hit(int result);     // counts the cases where something happened, to see that a test reaches the code

// Values. kind 0: sizes met in the game; 1: whole numbers and halves, often equal; 2: small and large mixed.
extern int kind;
unsigned Next();
int Below(int n);
float Size(float range);          // -range .. range
float Fraction();                 // 0 <= f < 1

struct Test {
    Test(const char *name, void (*body)());
    const char *name;
    void (*body)();
    Test *next;
};
}

#define TEST(name) \
    static void name(); \
    static retail::Test test_##name(#name, name); \
    static void name()
#define MEMBER(address, function) .*retail::At(address, function)

// The same for a virtual function, which the port must call without the function table:
// VIRTUAL(0x0044b3d0, wheel, cLegoWheel, UpdatePhysics)()
#define VIRTUAL(address, object, Class, function) \
    [&](auto &&...args) { retail::LowPrecision(true); return retail::original ? ((object) MEMBER(address, &Class::function))(args...) : (object).Class::function(args...); }
