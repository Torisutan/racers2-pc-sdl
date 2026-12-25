// CmdLine.h -- functions of this compiland.

#ifndef LR2_CMDLINE_H
#define LR2_CMDLINE_H

void CmdLine_Set(int argc, char **argv);   // port: before the others
int CmdLine_HasArg(char *arg);      // 0x004b4a60
int CmdLine_GetArgValue(char *arg, char *out, int outsize);   // 0x004b4a80 [inferred PC name]
int CmdLine_GetArgInt(char *arg);   // 0x004b4b30

#endif // LR2_CMDLINE_H
