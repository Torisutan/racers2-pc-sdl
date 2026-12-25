#ifndef LR2_TEXT_CASE_H
#define LR2_TEXT_CASE_H

#include <stddef.h>

// Upper and lower case of the letters A to Z, whatever the language of the system; other characters stay as they are.
// In place of _stricmp, _strnicmp, strupr and strlwr, which only Visual C++ has.

inline char UpperCase(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c; }
inline char LowerCase(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }

inline void ConvertToUpperCase(char *text)
{
    for (; *text; text++)
        *text = UpperCase(*text);
}

inline void ConvertToLowerCase(char *text)
{
    for (; *text; text++)
        *text = LowerCase(*text);
}

// Below 0, 0 or above 0 like strcmp, as if both texts were in lower case. At most `length` characters are compared.
inline int CompareIgnoringCase(const char *a, const char *b, size_t length = (size_t)-1)
{
    for (; length > 0; length--, a++, b++) {
        int difference = (unsigned char)LowerCase(*a) - (unsigned char)LowerCase(*b);
        if (difference != 0 || *a == 0)
            return difference;
    }
    return 0;
}

#endif // LR2_TEXT_CASE_H
