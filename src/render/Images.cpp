// Images.cpp -- work on images before a renderer gets them, the same for all renderers: mip maps and normal maps. The functions
// stood in the DirectX renderer of the original (PCTextures.cpp and Rendering.cpp).
#include "Renderer.h"
#include "FMemcpy.h"
#include "FMemclear.h"
#include "FloatToInt.h"
#include "File.h"
#include "Maths.h"
#include "MemorySystem.h"
#include "Point.h"
#include "TGAReader.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// 0x004dabe0. The first decimal number that follows `key` in `text`.
static int FindNumberAfter(const char *text, const char *key, int *number)
{
    char digits[260] = "";
    char *end = digits;
    const char *p = strstr(text, key);
    if (p != 0) {
        p += strlen(key);
        while (*p != 0) {
            while (*p >= '0' && *p <= '9')
                *end++ = *p++;
            if (end > digits) {
                *end = 0;
                *number = atoi(digits);
                return 1;
            }
            ++p;
        }
    }
    return 0;
}

// 0x004da9f0 [inferred name]. Mip-map settings from "<name>.BIF", or from "ALL FILES.BIF" of its directory.
static int ReadBitmapInfo(const char *name, sBitmapInfo *info)
{
    int found = 0;
    char fileName[260];
    strcpy(fileName, name);
    int i;
    for (i = strlen(fileName); i >= 0; i--)
        if (fileName[i] == '.')
            break;
    if (i > 0) {
        strcpy(&fileName[i], ".BIF");
        if (!FileExists(fileName)) {
            for (i = strlen(fileName); i >= 0; i--)
                if (fileName[i] == '\\')
                    break;
            strcpy(&fileName[i + 1], "ALL FILES.BIF");
        }
        if (FileExists(fileName) == 1) {
            int opened;
            cFile file(fileName, kFileRead, &opened);
            if (opened == 1) {
                int number;
                int size = file.Size();
                char *text = (char *)cMemorySystem::GetMemorySys()->GetMemory(size + 1, "Temporary bitmap info");
                file.Read(text, size, 0);
                text[size] = 0;
                strupr(text);
                if (FindNumberAfter(text, "MIP MAPS", &number) == 1)
                    info->m_mipMaps = number;
                if (FindNumberAfter(text, "RECOMMEND COMPRESSION", &number) == 1)
                    info->m_recommendCompression = number;
                if (FindNumberAfter(text, "ALLOW COMPRESSION", &number) == 1)
                    info->m_allowCompression = number;
                if (FindNumberAfter(text, "ALPHA CHANNEL", &number) == 1)
                    info->m_alphaChannel = number;
                cMemorySystem::GetMemorySys()->FreeMemory(text);
                found = 1;
            }
        }
    }
    return found;
}

// 0x004db5c0 [inferred name]. The entry of a 256-colour palette closest to a colour, among those that are as opaque.
static unsigned char FindNearestColour(const cBGRA *palette, cBGRA colour)
{
    unsigned int best = 0xffffffff;
    int nearest = 0;     // not set in retail if no entry fits
    colour.a = (colour.a & 0x80) ? 0xff : 0;
    for (unsigned int i = 0; i < 256; i++, palette++) {
        if (colour.a == palette->a) {
            unsigned int distance = (colour.r - palette->r) * (colour.r - palette->r) +
                                    (colour.g - palette->g) * (colour.g - palette->g) +
                                    (colour.b - palette->b) * (colour.b - palette->b);
            if (best > distance) {
                best = distance;
                nearest = i;
            }
        }
    }
    return nearest;
}

// 0x004dac90 [inferred name], no PS2 counterpart. Work out one level of an image from the level above it: each texel is
// the average of four. An image with a palette gets the palette entry closest to the average.
static int CreateMipLevel(int level, cTGABitmap &bitmap)
{
    int width = bitmap.GetWidth(level);
    int height = bitmap.GetHeight(level);
    int sourceWidth = bitmap.m_width >> (level - 1);
    switch (bitmap.bitsPerPixel) {
    case 8: {
        for (int y = 0; y < height; y++) {
            unsigned char *in = (unsigned char *)bitmap.GetMipMapData(level - 1) + (y << 1) * sourceWidth;
            unsigned char *out = (unsigned char *)bitmap.GetMipMapData(level) + y * width;
            cBGRA *palette = (cBGRA *)bitmap.GetPalette();
            for (int x = 0; x < width; x++) {
                cBGRA c0 = palette[in[0]];
                cBGRA c1 = palette[in[1]];
                cBGRA c2 = palette[in[sourceWidth]];
                cBGRA c3 = palette[in[sourceWidth + 1]];
                unsigned int r = (unsigned int)(c0.r + c1.r + c2.r + c3.r) >> 2;
                unsigned int g = (unsigned int)(c0.g + c1.g + c2.g + c3.g) >> 2;
                unsigned int b = (unsigned int)(c0.b + c1.b + c2.b + c3.b) >> 2;
                unsigned int a = (unsigned int)(c0.a + c1.a + c2.a + c3.a) >> 2;
                cBGRA colour;
                colour.r = r;
                colour.g = g;
                colour.b = b;
                colour.a = a;
                *out++ = FindNearestColour(palette, colour);
                in += 2;
            }
        }
        break;
    }
    case 16: {
        for (int y = 0; y < height; y++) {
            unsigned short *in = (unsigned short *)bitmap.GetMipMapData(level - 1) + (y << 1) * sourceWidth;
            unsigned short *out = (unsigned short *)bitmap.GetMipMapData(level) + y * width;
            for (int x = 0; x < width; x++) {
                unsigned short c0 = in[0];
                unsigned short c1 = in[1];
                unsigned short c2 = in[sourceWidth];
                unsigned short c3 = in[sourceWidth + 1];
                unsigned int b0 = c0 & 31, g0 = (c0 >> 5) & 31, r0 = (c0 >> 10) & 31, a0 = c0 >> 15;
                unsigned int b1 = c1 & 31, g1 = (c1 >> 5) & 31, r1 = (c1 >> 10) & 31, a1 = c1 >> 15;
                unsigned int b2 = c2 & 31, g2 = (c2 >> 5) & 31, r2 = (c2 >> 10) & 31, a2 = c2 >> 15;
                unsigned int b3 = c3 & 31, g3 = (c3 >> 5) & 31, r3 = (c3 >> 10) & 31, a3 = c3 >> 15;
                unsigned int r = (r0 + r1 + r2 + r3) >> 2;
                unsigned int g = (g0 + g1 + g2 + g3) >> 2;
                unsigned int b = (b0 + b1 + b2 + b3) >> 2;
                unsigned int a = (a0 + a1 + a2 + a3) >> 2;
                unsigned short colour = (((((a << 5) | r) << 5) | g) << 5) | b;
                *out++ = colour;
                in += 2;
            }
        }
        break;
    }
    case 24: {
        for (int y = 0; y < height; y++) {
            unsigned char *in = (unsigned char *)bitmap.GetMipMapData(level - 1) + (y << 1) * sourceWidth * 3;
            unsigned char *out = (unsigned char *)bitmap.GetMipMapData(level) + y * width * 3;
            for (int x = 0; x < width; x++) {
                const unsigned char *c0 = in;
                const unsigned char *c1 = in + 3;
                const unsigned char *c2 = in + sourceWidth * 3;
                const unsigned char *c3 = in + sourceWidth * 3 + 3;
                unsigned int b0 = c0[0], g0 = c0[1], r0 = c0[2];
                unsigned int b1 = c1[0], g1 = c1[1], r1 = c1[2];
                unsigned int b2 = c2[0], g2 = c2[1], r2 = c2[2];
                unsigned int b3 = c3[0], g3 = c3[1], r3 = c3[2];
                *out++ = (b0 + b1 + b2 + b3) >> 2;
                *out++ = (g0 + g1 + g2 + g3) >> 2;
                *out++ = (r0 + r1 + r2 + r3) >> 2;
                in += 6;
            }
        }
        break;
    }
    case 32: {
        for (int y = 0; y < height; y++) {
            unsigned int *in = (unsigned int *)bitmap.GetMipMapData(level - 1) + (y << 1) * sourceWidth;
            unsigned int *out = (unsigned int *)bitmap.GetMipMapData(level) + y * width;
            for (int x = 0; x < width; x++) {
                unsigned int c0 = in[0];
                unsigned int c1 = in[1];
                unsigned int c2 = in[sourceWidth];
                unsigned int c3 = in[sourceWidth + 1];
                unsigned int b0 = c0 & 0xff, g0 = (c0 & 0xff00) >> 2, r0 = (c0 & 0xff0000) >> 2, a0 = (c0 & 0xff000000) >> 2;
                unsigned int b1 = c1 & 0xff, g1 = (c1 & 0xff00) >> 2, r1 = (c1 & 0xff0000) >> 2, a1 = (c1 & 0xff000000) >> 2;
                unsigned int b2 = c2 & 0xff, g2 = (c2 & 0xff00) >> 2, r2 = (c2 & 0xff0000) >> 2, a2 = (c2 & 0xff000000) >> 2;
                unsigned int b3 = c3 & 0xff, g3 = (c3 & 0xff00) >> 2, r3 = (c3 & 0xff0000) >> 2, a3 = (c3 & 0xff000000) >> 2;
                unsigned int colour = 0;
                unsigned int a = a0 + a1 + a2 + a3;
                colour = (colour & 0x00ffffff) | a;
                unsigned int r = r0 + r1 + r2 + r3;
                colour = (colour & 0xff00ffff) | r;
                unsigned int g = g0 + g1 + g2 + g3;
                colour = (colour & 0xffff00ff) | g;
                unsigned int b = (b0 + b1 + b2 + b3) >> 2;
                colour = (colour & 0xffffff00) | b;
                *out++ = colour;
                in += 2;
            }
        }
        break;
    }
    }
    return 1;
}

// 0x004da5e0 (slot 54). Make the .MIP file of an image: the image with its smaller copies behind it, as many as the
// .BIF file asks for (100 = all). The same goes into a .NOMIP file that says it holds one level only.
int cRenderer::CreateMipMaps(const char *name, const char *extension, cTGABitmap &source)
{
    cTGABitmap bitmap;
    sBitmapInfo info;
    char fileName[260];
    int i;
    strcpy(fileName, name);
    for (i = strlen(fileName); i >= 0; i--) {
        if (fileName[i] == '.') {
            strcpy(&fileName[i], extension);
            strupr(fileName);
            break;
        }
    }
    info.m_allowCompression = 1;
    info.m_recommendCompression = 1;
    info.m_mipMaps = 100;
    ReadBitmapInfo(name, &info);

    bitmap = source;
    int size;
    if (bitmap.m_width < bitmap.m_height)
        size = bitmap.m_width;
    else
        size = bitmap.m_height;
    int levels = 0;
    while (size > 0) {
        size >>= 1;
        levels++;
    }
    bitmap.SetMipMaps(levels);
    int wanted = info.m_mipMaps;
    if (strstr(name, "_PACKED") && wanted == 100)
        wanted = 0;
    if (wanted != 100) {
        if ((unsigned char)bitmap.colorMapType > wanted + 1)
            bitmap.SetMipMaps(wanted + 1);
    }
    bitmap.SetAllowCompression(info.GetAllowCompression());
    bitmap.SetRecommendCompression(info.GetRecommendCompression());
    bitmap.SetAlphaChannel(info.GetAlphaChannel());

    if (source.buf0 == 0) {
        bitmap.buf0 = 0;
    } else {
        bitmap.buf0 = cMemorySystem::GetMemorySys()->GetMemory(256 * sizeof(cBGRA), "MipMap Palette");
        fmemcpy(bitmap.buf0, source.buf0, 256 * sizeof(cBGRA));
    }
    bitmap.buf4 = cMemorySystem::GetMemorySys()->GetMemory(bitmap.GetRequiredMemory(), "MipMap Bitmap");
    fmemclear(bitmap.GetData(), bitmap.GetRequiredMemory());
    fmemcpy(bitmap.GetData(), source.GetMipMapData(), source.GetRequiredMemory());

    if (bitmap.m_bit0eb == 1 && bitmap.bitsPerPixel == 8) {
        // The brightest channel becomes the alpha.
        for (i = 0; i < 256; i++) {
            cBGRA *colour = (cBGRA *)bitmap.buf0 + i;
            unsigned char alpha = colour->r > colour->g ? colour->r : colour->g;
            alpha = alpha > colour->b ? alpha : colour->b;
            colour->a = alpha;
        }
    }
    for (i = 1; i < (unsigned char)bitmap.colorMapType; i++)
        CreateMipLevel(i, bitmap);
    bitmap.SaveFile(fileName);

    for (i = strlen(fileName); i > 0; i--)
        if (fileName[i] == '.')
            break;
    bitmap.colorMapType = 1;
    strcpy(&fileName[i], ".NOMIP");
    bitmap.SaveFile(fileName);
    return 1;
}

// cRenderer::CreateNormalMap(const char*, cTGABitmap&)  (0x004db650, slot 55; PS2 0x00227670, PS2 Renderer Setup.cpp, empty
// there). Save a normal map made from the slopes of a height image: the palette brightness of an 8-bit one, the alpha of a
// 32-bit one. The 8-bit path does not wrap at the right edge, as in retail.
int cRenderer::CreateNormalMap(const char *name, cTGABitmap &bitmap)
{
    cTGABitmap normalMap;
    if (bitmap.GetBitsPerPixel() != 8 && bitmap.GetBitsPerPixel() != 32)
        return 0;
    int width = bitmap.GetWidth();
    int height = bitmap.GetHeight();
    normalMap = bitmap;
    normalMap.SetNumColours(0);
    normalMap.SetBitsPerPixel(32);
    normalMap.SetPalette(0);
    normalMap.SetData(cMemorySystem::GetMemorySys()->GetMemoryHigh(width * height * 4, "Temporary normal map"));
    cBGRA *palette = (cBGRA *)bitmap.GetPalette();
    cBGRA *out = (cBGRA *)normalMap.GetData();
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            float here;
            float right;
            float below;
            if (bitmap.GetBitsPerPixel() == 8) {
                unsigned char *pixels = (unsigned char *)bitmap.GetMipMapData();
                int index = pixels[y * width + x];
                here = (palette[index].r + palette[index].g + palette[index].b) * (1.0f / 3.0f) * (1.0f / 255.0f);
                index = pixels[y * width + x + 1];
                right = (palette[index].r + palette[index].g + palette[index].b) * (1.0f / 3.0f) * (1.0f / 255.0f);
                index = pixels[(y + 1) % height * width + x];
                below = (palette[index].r + palette[index].g + palette[index].b) * (1.0f / 3.0f) * (1.0f / 255.0f);
            } else if (bitmap.GetBitsPerPixel() == 32) {
                cBGRA *pixels = (cBGRA *)bitmap.GetMipMapData();
                here = pixels[y * width + x].a * (1.0f / 255.0f);
                right = pixels[y * width + (x + 1) % width].a * (1.0f / 255.0f);
                below = pixels[(y + 1) % height * width + x].a * (1.0f / 255.0f);
            }
            sPoint delta;
            delta.x = (here - right) * 10.0f;
            delta.y = (here - below) * 10.0f;
            float scale = 1.0f / (float)sqrt(delta.x * delta.x + delta.y * delta.y + 1.0f);
            Vector normal;
            normal.Set(-(delta.x * scale), delta.y * scale, scale);
            out->r = FloatToInt(normal.x * 127.0f + 128.0f);
            out->g = FloatToInt(normal.y * 127.0f + 128.0f);
            out->b = FloatToInt(normal.z * 127.0f + 128.0f);
            out->a = 255;
            out++;
        }
    }
    normalMap.SaveFile(name);
    return 1;
}
