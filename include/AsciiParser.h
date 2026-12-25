#ifndef LR2_ASCIIPARSER_H
#define LR2_ASCIIPARSER_H

// cAsciiParser — the low-level ASCII text tokeniser (all static helpers; no instance state). PS2 oracle:
// the parser cluster (Ascii Parser.cpp). SPINE HEADER: was defined 2x (AsciiParser.cpp full,
// ScriptParsing.cpp GetNextString-only subset). Unified here.
struct cAsciiParser {
    static int  IsWhiteSpace(char c);                 // 0x0045de00
    static int  IsValidAscii(char c);                 // 0x0045dda0
    static void PreCatString(char *dst, const char *src);   // 0x0045df40  (dst = src + dst)
    static void PostCatString(char *dst, const char *src);  // 0x0045dfd0  (dst = dst + src)
    static int  LineChecker(char *&pos, char *end);   // 0x0045dcb0
    static void GetNextString(char *&pos, char *end, char *out,
                              int allowSpaces, int trimTrailing, int skipComments);  // 0x0045de20
};

#endif // LR2_ASCIIPARSER_H
