// WideString.cpp -- the game's wide-character (UTF-16-ish, unsigned short) string helpers (LR2, PC).
// Cluster ~0x004a0590-0x004a0670. The game stores on-screen text as unsigned short widechars (see
// cChatHandler / cNameEntry), with its own hand-rolled wcs* library. Backend base.
//
// !! CORRECTED AT t980/t981 -- THE ANCHOR THIS FILE WAS NAMED FROM IS REFUTED.
// This header used to say mywcslen was "a CONFIRMED PS2 name" for the body at 0x004a0670, and
// explained the compiland mismatch by supposing the widestring lib landed in its own shared .obj.
// Both halves are wrong. The oracle's mywcslen (PS2 0x00277A40, NPC Text.cpp) ends
// `jr ra` / `addiu v0,v1,5` -- it RETURNS n+5 -- and is __cdecl. Its PC counterpart is the separate
// body at 0x0045fe80 in src/npctext/NPCText.cpp, which returns n+5 and ends in a bare `ret`.
// The body BELOW returns plain n and is __stdcall (`ret 4`). It is a DIFFERENT FUNCTION and has NO
// oracle symbol: mywcslen is the ONLY wcs-family name in the whole of LR2.MAP.
//
// What this does and does not change. The other three names -- mywcscpy / mywcsncpy / mywcscmp --
// were never claimed as attested; each carries "TODO PS2 name" and its ledger row records "name by
// convention" with an EMPTY ps2_addr. Their "no standalone PS2 symbol" basis is independent of the
// anchor and still holds, because the oracle has no such symbols at all. What is weaker is only the
// DERIVATION: the mywcs* habit is observed in another TU's function, not in an attested sibling here.
// They stay as descriptive placeholders.
//
// The identifiers below are deliberately NOT renamed. Changing them flips the decorated symbols
// (_mywcslen@4 and friends), which owes a re-match and a re-bless on three byte-DONE rows for no
// gain in evidence. Note the two mywcslen declarations in the tree do not collide at link time --
// this one is __stdcall (_mywcslen@4), NPCText.cpp's is extern "C" (_mywcslen) -- which is why the
// mistake survived every build.

// FUN_004a0670 -- __stdcall widechar strlen: length of a widechar string (excl. terminator).
// NOT the oracle's mywcslen (that is 0x0045fe80, __cdecl, returns n+5). Identifier kept; see header.
int __stdcall mywcslen(unsigned short *s)
{
    int n = 0;
    while (*s != 0) {
        s++;
        n++;
    }
    return n;
}

// FUN_004a0590 -- wide strcpy: copy src (incl. terminator) into dst, return dst.  TODO PS2 name.
unsigned short * __stdcall mywcscpy(unsigned short *dst, const unsigned short *src)
{
    unsigned short *ret = dst;
    while ((*dst++ = *src++) != 0)
        ;
    return ret;
}

// FUN_004a0620 -- wide strcmp: 0 if equal, else difference of the first differing widechar. TODO PS2 name.
int __stdcall mywcscmp(unsigned short *a, unsigned short *b)
{
    unsigned short ca = *a;
    unsigned short cb = *b;
    if (ca == cb) {
        do {
            a++;
            if (ca == 0)
                return 0;
            b++;
            if (cb == 0)
                return 0;
            ca = *a;
            cb = *b;
        } while (ca == cb);
    }
    return ca - cb;
}

// FUN_004a05d0 -- wide strncpy: copy at most n widechars, always NUL-terminating within n. TODO PS2 name.
unsigned short * __stdcall mywcsncpy(unsigned short *dst, const unsigned short *src, int n)
{
    unsigned short *ret = dst;
    if (n != 0) {
        n--;
        if (n != 0) {
            while (true) {
                unsigned short c = *src;
                src++;
                *dst = c;
                dst++;
                if (c == 0)
                    break;
                n--;
                if (n == 0) {
                    *dst = 0;
                    return ret;
                }
            }
            if (n != 0)
                return ret;
        }
        *dst = 0;
    }
    return ret;
}
