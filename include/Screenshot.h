#ifndef LR2_SCREENSHOT_H
#define LR2_SCREENSHOT_H

// Photos of the screen, saved as numbered bitmaps (src/platform/Screenshot.cpp). PC only, all names [inferred].
#include "FileName.h"

void SetScreenshotDirectory(const sDirectoryName &directory);   // 0x004bb1f0
void SaveScreenshot();                                          // 0x004bb210

extern sDirectoryName gScreenshotDirectory;   // 0x00679ef8
extern int gScreenshotDirectorySet;           // 0x00679f80

#endif // LR2_SCREENSHOT_H
