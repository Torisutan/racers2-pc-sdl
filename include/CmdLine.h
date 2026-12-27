// CmdLine.h -- functions of this compiland.

#ifndef LR2_CMDLINE_H
#define LR2_CMDLINE_H

void CmdLine_Set(int argc, char **argv);   // port: before the others
int CmdLine_HasArg(const char *arg);      // 0x004b4a60
int CmdLine_GetArgValue(const char *arg, char *out, int outsize);   // 0x004b4a80 [inferred PC name]
int CmdLine_GetArgInt(const char *arg);   // 0x004b4b30

// Port: the folder given with "--game FOLDER" or "--game=FOLDER", "" if nothing follows; 0 = it is not there. The others do not see it, since a path
// may have the name of an option in it, such as /home/me/windowed.
const char *CmdLine_GetGameFolder();
const char *CmdLine_GetDataFolder();      // the same for "--data"

#endif // LR2_CMDLINE_H
