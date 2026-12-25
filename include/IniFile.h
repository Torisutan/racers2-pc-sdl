#ifndef LR2_INIFILE_H
#define LR2_INIFILE_H

// Numbers in a text file with [sections] and lines "name = 1". Upper and lower case do not matter, ; and # start a comment
// line. Port only.

int ReadIniNumber(const char *path, const char *section, const char *name, int *value);   // 0 = not there, value is kept
int WriteIniNumber(const char *path, const char *section, const char *name, int value);   // keeps all other lines; 0 = failed

#endif // LR2_INIFILE_H
