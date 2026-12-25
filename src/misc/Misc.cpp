// Misc.cpp -- the String24 constructors (PS2 owner of both: Misc.cpp). On PC the .obj is 0x004a2110..0x004a2181,
// opened by its start-up code and closed by that of File Support Generic.cpp at 0x004a2190.
#include <string.h>
#include "String24.h"
#include "MathsConstants.h"

#pragma intrinsic(memset, strcpy)

// Clears the buffer and copies the name in. (OG 0x004a2130; PS2 0x00219d10)
String24::String24(const char *s)
{
    memset(d, 0, sizeof(d));
    strcpy(d, s);
}

// OG 0x004a2170; PS2 0x00219d60
String24::String24()
{
    memset(d, 0, sizeof(d));
}
