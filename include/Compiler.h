#ifndef LR2_COMPILER_H
#define LR2_COMPILER_H

// Keywords of Visual C++ for the other compilers. CMakeLists.txt includes this file first in every source file there.
#ifndef _MSC_VER
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define __int64 long long
// Calling conventions matter only where the code of the original is called (tools/retailtest/original.cpp).
#define __cdecl
#define __stdcall
#define __fastcall
#define __thiscall
#define __forceinline inline
#define __declspec(attribute)

#define __min(a, b) (((a) < (b)) ? (a) : (b))
#define __max(a, b) (((a) > (b)) ? (a) : (b))

#define stricmp strcasecmp
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define strupr _strupr
#define strlwr _strlwr

inline char *_strupr(char *text)
{
    for (char *p = text; *p; p++)
        if (*p >= 'a' && *p <= 'z')
            *p -= 'a' - 'A';
    return text;
}

inline char *_strlwr(char *text)
{
    for (char *p = text; *p; p++)
        if (*p >= 'A' && *p <= 'Z')
            *p += 'a' - 'A';
    return text;
}
#endif

#endif // LR2_COMPILER_H
