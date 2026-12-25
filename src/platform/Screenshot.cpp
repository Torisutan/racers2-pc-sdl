// Screenshot.cpp -- photos of the screen (F10), saved as numbered bitmaps. The renderer supplies the picture.
#include "Screenshot.h"
#include "File.h"
#include "PlatformFile.h"
#include "Renderer.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

sDirectoryName gScreenshotDirectory;
int gScreenshotDirectorySet;

// OG 0x004bb1f0
void SetScreenshotDirectory(const sDirectoryName &directory)
{
    gScreenshotDirectory = directory;
    gScreenshotDirectorySet = 1;
}

// OG 0x004bb210
void SaveScreenshot()
{
    if (gpRenderer)
        gpRenderer->SaveScreenshot();
}

// The second half of the original's function 0x004bb210.
void SavePhoto(const unsigned char *pixels, int row, int width, int height)
{
    if (!gScreenshotDirectorySet)
        return;
    PlatformCreateFolder(gScreenshotDirectory.path);
    for (unsigned int number = 0; number < 1000; number++) {
        char path[sizeof(gScreenshotDirectory.path) + 16];
        snprintf(path, sizeof(path), "%s\\Photo%03u.bmp", gScreenshotDirectory.path, number);
        cFileCat::GetFileCat()->SetFlags(1, 1);         // look on the disk, not in the archive
        const int taken = FileExists(path);
        cFileCat::GetFileCat()->SetFlags(1, 0);
        if (!taken) {
            SaveBitmap(path, pixels, row, width, height);
            return;
        }
    }
}

static void Put(unsigned char *&out, unsigned int value, int bytes)     // little-endian on every computer
{
    for (; bytes > 0; bytes--, value >>= 8)
        *out++ = (unsigned char)value;
}

void SaveBitmap(const char *path, const unsigned char *pixels, int row, int width, int height)
{
    enum { HEADER = 14 + 40 };
    const int    outRow = (width * 3 + 3) & ~3;         // the rows of a bitmap start at multiples of four
    const size_t size = HEADER + (size_t)outRow * (size_t)height;
    unsigned char *file = (unsigned char *)calloc(size, 1);
    if (file == 0)
        return;
    unsigned char *out = file;
    Put(out, 0x4d42, 2), Put(out, (unsigned int)size, 4), Put(out, 0, 4), Put(out, HEADER, 4);
    Put(out, 40, 4), Put(out, (unsigned int)width, 4), Put(out, (unsigned int)height, 4), Put(out, 1, 2), Put(out, 24, 2), Put(out, 0, 4);
    Put(out, 0, 4), Put(out, 2834, 4), Put(out, 2834, 4), Put(out, 0, 4), Put(out, 0, 4);
    for (int y = height - 1; y >= 0; y--) {             // from the bottom up
        const unsigned char *in = pixels + (ptrdiff_t)y * row;
        out = file + HEADER + (ptrdiff_t)(height - 1 - y) * outRow;
        for (int x = 0; x < width; x++, in += 4, out += 3)
            memcpy(out, in, 3);
    }
    cFileCat::GetFileCat()->SetFlags(1, 1);
    int ok = 0;
    cFile target(path, kFileWrite, &ok);
    if (ok)
        target.Write(file, (int)size);
    target.CloseFile();
    cFileCat::GetFileCat()->SetFlags(1, 0);
    free(file);
}
