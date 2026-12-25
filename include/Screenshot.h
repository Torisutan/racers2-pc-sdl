#ifndef LR2_SCREENSHOT_H
#define LR2_SCREENSHOT_H

// Photos of the screen, saved as numbered bitmaps (src/platform/Screenshot.cpp). PC only, all names [inferred].
#include "FileName.h"

void SetScreenshotDirectory(const sDirectoryName &directory);   // 0x004bb1f0
void SaveScreenshot();                                          // 0x004bb210

// Port: what the renderers save, 24 bits a pixel. `pixels` has four bytes for each, blue first, the top row first; `row` = bytes from one
// row to the next.
void SavePhoto(const unsigned char *pixels, int row, int width, int height);                         // as the next free PhotoNNN.bmp
void SaveBitmap(const char *path, const unsigned char *pixels, int row, int width, int height);

extern sDirectoryName gScreenshotDirectory;   // 0x00679ef8
extern int gScreenshotDirectorySet;           // 0x00679f80

#endif // LR2_SCREENSHOT_H
