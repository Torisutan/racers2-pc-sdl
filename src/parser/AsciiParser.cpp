// Ascii Parser.cpp — cAsciiParser text-parsing utilities (PC reconstruction).
// PS2 oracle: Ascii Parser.cpp (LR2.MAP): LineChecker(char*&,char*), IsValidAscii(char),
//   IsWhiteSpace(char), GetNextString(char*&,char*,char*,int,int,int), PreCatString(char*,char*),
//   PostCatString(char*,char*). Located on PC via IsValidAscii's distinctive char-set (0x45dda0).
// Members are STATIC (PC codegen: RET 0, char at [ESP+4], no `this`). Byte-match target.

// CRT string helpers, inlined by MSVC (repne scasb + rep movs) exactly as the OG does.
#include <string.h>
#pragma intrinsic(strcpy, strcat, strlen)

#include "AsciiParser.h"   // cAsciiParser spine (this TU owns the static tokeniser helpers; bodies below)
#include "MathsConstants.h"

// cAsciiParser::IsWhiteSpace  (OG FUN_0045de00, 0x0045de00, 0x15 bytes)
int cAsciiParser::IsWhiteSpace(char c)
{
    return c == ' ' || c == '\t';
}

// cAsciiParser::IsValidAscii  (OG FUN_0045dda0, 0x0045dda0, 0x51 bytes)
// True for identifier/token chars: A-Z, a-z, 0-9, and . \ " / - _ $ ? , ! '
int cAsciiParser::IsValidAscii(char c)
{
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
        c == '.' || c == '\\' || c == '"' || c == '/' || c == '-' || c == '_' ||
        c == '$' || c == '?' || c == ',' || c == '!' || c == '\'')
        return 1;
    return 0;
}

// cAsciiParser::PostCatString  (OG FUN_0045dfd0, 0x0045dfd0, 0x3a bytes)
// Append src onto the end of dst.  (dst = dst + src)
void cAsciiParser::PostCatString(char *dst, char *src)
{
    strcpy(dst + strlen(dst), src);
}

// cAsciiParser::PreCatString  (OG FUN_0045df40, 0x0045df40, 0x8f bytes)
// Prepend src in front of dst via a temp buffer.  (dst = src + dst)
void cAsciiParser::PreCatString(char *dst, char *src)
{
    char tmp[256];
    strcpy(tmp, src);
    strcpy(tmp + strlen(src), dst);
    strcpy(dst, tmp);
}

// cAsciiParser::LineChecker  (OG FUN_0045dcb0, 0x0045dcb0, 0xe5 bytes)
// Scan one line [pos,end); advance pos past its newline. Returns:
//   2 = comment line (first char is '#'), 0 = has a valid token char,
//   1 = whitespace only, 3 = blank line or already at end.
int cAsciiParser::LineChecker(char *&pos, char *end)
{
    int hasValid = 0;
    int hasWhite = 0;
    int isComment = 0;
    int firstChar = 1;
    while (pos < end) {
        char c = *pos;
        if (c == '\r') {
            if (pos[1] == '\n')
                pos += 2;
            else
                pos += 1;
            break;
        }
        if (c == '\n') {
            pos += 1;
            break;
        }
        if (firstChar) {
            if (c == '#')
                isComment = 1;
            firstChar = 0;
        }
        if (IsValidAscii(c))
            hasValid = 1;
        else if (IsWhiteSpace(c))
            hasWhite = 1;
        pos += 1;
    }
    if (isComment)
        return 2;
    if (hasValid)
        return 0;
    if (hasWhite)
        return 1;
    return 3;
}

// cAsciiParser::GetNextString  (OG FUN_0045de20, 0x0045de20, 0x11e bytes)
// Extract the next token from [pos,end) into out (advancing pos). Skips blank/comment
// lines (comments honoured when skipComments==1, via LineChecker); collects valid-ascii
// chars; on whitespace after content, either terminates (allowSpaces==0) or keeps the
// space; trims trailing whitespace when trimTrailing!=0.
void cAsciiParser::GetNextString(char *&pos, char *end, char *out,
                                 int allowSpaces, int trimTrailing, int skipComments)
{
    char c;
    int n = 0;
    int started = 0;

    while (1) {
        if (pos > end)
            break;
        c = *pos;
        if (c == '\r') {
            if (pos[1] == '\n') {
                pos += 2;
                if (n != 0)
                    break;
            } else {
                pos++;
                if (n != 0)
                    break;
            }
        } else if (c == '\n') {
            pos++;
            if (n != 0)
                break;
        } else if (c == '#' && skipComments == 1) {
            if (LineChecker(pos, end) == 3) {
                *out = 0;
                return;
            }
        } else if (IsWhiteSpace(c)) {
            if (started) {
                if (!allowSpaces)
                    break;
                out[n++] = c;
                pos++;
            } else {
                pos++;
            }
        } else if (IsValidAscii(c)) {
            started = 1;
            out[n] = c;
            n++;
            pos++;
        } else {
            pos++;
        }
    }

    out[n] = 0;
    if (trimTrailing) {
        while (n > 0) {
            char last = out[n - 1];
            if (!IsWhiteSpace(last))
                break;
            n--;
            out[n] = 0;
        }
    }
}
