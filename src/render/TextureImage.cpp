// TextureImage.cpp -- turns the game's images into red, green, blue, alpha (TextureImage.h). Port only.
#include "TextureImage.h"
#include "TGAReader.h"
#include <stdint.h>
#include <string.h>

int TextureLevels(const cBitmap &bitmap)
{
    int size = bitmap.GetWidth() < bitmap.GetHeight() ? bitmap.GetWidth() : bitmap.GetHeight();
    int levels = 0;
    for (; size >= 4; size >>= 1)
        levels++;
    const int available = (unsigned char)bitmap.colorMapType;
    return levels < available ? levels : available;
}

// One pixel as blue, green, red, alpha, the order in the files.
static void ReadPixel(const cBitmap &bitmap, const unsigned char *pixels, int index, unsigned char out[4])
{
    switch (bitmap.GetBitsPerPixel()) {
    case 8:
        memcpy(out, (const unsigned char *)bitmap.GetPalette() + pixels[index] * 4, 4);
        break;
    case 16: {                          // 5 bits for each colour without filling up the rest, as in the original; the highest bit = invisible
        uint16_t value;
        memcpy(&value, pixels + index * 2, 2);
        out[0] = (unsigned char)((value & 0x1f) << 3);
        out[1] = (unsigned char)((value >> 5 & 0x1f) << 3);
        out[2] = (unsigned char)((value >> 10 & 0x1f) << 3);
        out[3] = value & 0x8000 ? 0 : 255;
        break;
    }
    case 24:
        memcpy(out, pixels + index * 3, 3);
        out[3] = 255;
        break;
    default:
        memcpy(out, pixels + index * 4, 4);
        break;
    }
}

void ReadTextureImage(const cBitmap &bitmap, int width, int height, unsigned char *out)
{
    const int levels = (unsigned char)bitmap.colorMapType;
    int level = 0;
    while (level + 1 < levels && bitmap.GetWidth(level + 1) >= width && bitmap.GetHeight(level + 1) >= height)
        level++;
    const int sourceWidth = bitmap.GetWidth(level);
    const unsigned int stepX = ((unsigned int)sourceWidth << 16) / (unsigned int)width;
    const unsigned int stepY = ((unsigned int)bitmap.GetHeight(level) << 16) / (unsigned int)height;
    const unsigned char *pixels = (const unsigned char *)bitmap.GetMipMapData(level);
    const bool blueFirst = bitmap.GetType() != 0;       // 0 = fonts and pictures the game makes itself, already red first
    for (int y = 0; y < height; y++) {
        const int row = (int)((unsigned int)y * stepY >> 16) * sourceWidth;
        for (int x = 0; x < width; x++, out += 4) {
            unsigned char pixel[4];
            ReadPixel(bitmap, pixels, row + (int)((unsigned int)x * stepX >> 16), pixel);
            out[0] = pixel[blueFirst ? 2 : 0];
            out[1] = pixel[1];
            out[2] = pixel[blueFirst ? 0 : 2];
            out[3] = pixel[3];
        }
    }
}
