// TGA Reader.cpp — cTGABitmap. PS2 twin TGA Reader.cpp / cTGABitmap. Backend base.

#include "TGAReader.h"
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys / FreeMemory (0x4a3ed0 / 0x4a4150)
#include "DebugHandling.h"   // Fatal
#include "MathsConstants.h"
#include "FileRecord.h"
#include "Application.h"
#include <string.h>

void sBitmapInfo::Read(cFileReader &file)
{
    m_magic = file.Int();
    m_mipMaps = file.Int();
    m_recommendCompression = file.Int();
    m_allowCompression = file.Int();
    m_alphaChannel = file.Int();
}

void sBitmapInfo::Write(cFileWriter &file) const
{
    file.Int(m_magic);
    file.Int(m_mipMaps);
    file.Int(m_recommendCompression);
    file.Int(m_allowCompression);
    file.Int(m_alphaChannel);
}

void sTGAHeader::Read(cFileReader &file)
{
    idLength = file.Byte();
    colourMapType = file.Byte();
    imageType = file.Byte();
    file.Bytes(colourMapStart, 2);
    file.Bytes(colourMapLength, 2);
    colourMapEntrySize = file.Byte();
    originX = file.Word();
    originY = file.Word();
    width = file.Word();
    height = file.Word();
    bitsPerPixel = file.Byte();
    descriptor = file.Byte();
}

void sTGAHeader::Write(cFileWriter &file) const
{
    file.Byte(idLength);
    file.Byte(colourMapType);
    file.Byte(imageType);
    for (int i = 0; i < 2; i++)
        file.Byte(colourMapStart[i]);
    for (int i = 0; i < 2; i++)
        file.Byte(colourMapLength[i]);
    file.Byte(colourMapEntrySize);
    file.Short(originX);
    file.Short(originY);
    file.Short(width);
    file.Short(height);
    file.Byte(bitsPerPixel);
    file.Byte(descriptor);
}

// cTGABitmap::LoadFile(const char*, int)  (OG 0x004f54a0, 0x513; PS2 0x00210b70) -- read an uncompressed palettised, grey or
// true colour Targa file. The ID field of a .MIP file holds its mip-map settings, any other file gets the defaults. A
// short file fills only part of the pixels.
// OPEN (98.8%): retail multiplies colour count by entry size, ours entry size by colour count, in the palette read.
int cTGABitmap::LoadFile(const char *name, int flags)
{
    int opened = 0;
    unsigned char idField[256];
    sBitmapInfo defaultInfo;
    cFile file(name, kFileRead, &opened);
    if (opened == 0)
        return 0;

    int size = file.Size() - sTGAHeader::FILE_SIZE;
    defaultInfo.m_recommendCompression = 0;
    defaultInfo.m_allowCompression = 1;
    defaultInfo.m_alphaChannel = 0;
    defaultInfo.m_mipMaps = 1;
    sTGAHeader header;
    cFileRecord<sTGAHeader::FILE_SIZE> headerRecord(file);
    header.Read(headerRecord);
    if (cApplication::GetApp()->IsEditor()) {
        if (header.imageType != 1 && header.imageType != 3 && header.imageType != 2)
            Fatal("'%s' is not an uncompressed palettised or true colour TGA", name);
        if (header.bitsPerPixel != 8 && header.bitsPerPixel != 16 && header.bitsPerPixel != 24 && header.bitsPerPixel != 32)
            Fatal("'%s' has %d bits per pixel (which is bad)", name, header.bitsPerPixel);
    }
    m_width = header.width;
    m_height = header.height;
    bitsPerPixel = header.bitsPerPixel;
    SetNumColours(header.colourMapLength[0] | ((header.colourMapLength[1] & 1) << 8));
    static_assert(sizeof(idField) >= 255, "an ID field has at most 255 bytes");
    file.Read(idField, header.idLength, 1);
    size -= header.idLength;
    sBitmapInfo fileInfo;
    sBitmapInfo *info = &defaultInfo;
    if (header.idLength == sBitmapInfo::FILE_SIZE) {
        cFileReader infoReader(idField, sBitmapInfo::FILE_SIZE);
        fileInfo.Read(infoReader);
        info = &fileInfo;
        if (info->m_magic != sBitmapInfo::MAGIC)
            info = &defaultInfo;
    }
    SetRecommendCompression(info->m_recommendCompression);
    SetAllowCompression(info->m_allowCompression);
    SetAlphaChannel(info->m_alphaChannel);
    SetMipMaps(info->m_mipMaps);

    if (header.bitsPerPixel == 8) {
        m_unk10 = 2;
        SetNumColours(256);
        buf0 = cMemorySystem::GetMemorySys()->GetMemory(256 * sizeof(cBGRA), "Palette Data TGA::LoadFile");
        buf4 = cMemorySystem::GetMemorySys()->GetMemory(GetRequiredMemory(), "BitMap Data TGA::LoadFile");
        file.Read(buf0, m_numColours * (header.colourMapEntrySize >> 3), 1);
        size -= m_numColours * (header.colourMapEntrySize >> 3);
        switch (header.colourMapEntrySize) {
        case 32:
            break;
        default:
            if (cApplication::GetApp()->IsEditor() && header.imageType != 3)
                Fatal("'%s' has %d bits per colour map entry (which is bad)", name, header.colourMapEntrySize);
            break;
        case 24: {
            int entrySize = header.colourMapEntrySize >> 3;
            unsigned char *source = &((unsigned char *)buf0)[255 * entrySize];
            cBGRA *dest = (cBGRA *)buf0 + 255;
            int i;
            for (i = 0; i < 256; i++) {
                dest->a = 0;
                dest->r = source[2];
                dest->g = source[1];
                dest->b = source[0];
                source -= entrySize;
                dest--;
            }
            for (i = 0; i < 256; i++)
                ((cBGRA *)buf0)[i].a = 0xff;
            if (((cBGRA *)buf0)[255] == cBGRA(0xff000000u))
                ((cBGRA *)buf0)[255].a = 0;
            break;
        }
        }
        file.Read(GetMipMapData(), size < GetRequiredMemory() ? size : GetRequiredMemory(), 1);
    } else {
        m_unk10 = 1;
        SetNumColours(0);
        buf0 = 0;
        buf4 = cMemorySystem::GetMemorySys()->GetMemory(GetRequiredMemory(4), "BitMap Data TGA::LoadFile");
        if (header.bitsPerPixel == 32)
            SetAlphaChannel(1);
        int pixelBytes = size < GetRequiredMemory() ? size : GetRequiredMemory();
        file.Read(GetMipMapData(), pixelBytes, 1);
        if (header.bitsPerPixel == 16)      // the others are single bytes in a fixed order
            ConvertFileShorts(GetMipMapData(), pixelBytes / 2);
    }
    return 1;
}

// cTGABitmap::ReleaseBitmap()  (OG 0x004f59c0, 0x3e; PS2 ReleaseBitmap__10cTGABitmapFv 0x2111b0) -- return the
// two owned image buffers (+0x04 then +0x00) to the memory system, clearing each pointer.
void cTGABitmap::ReleaseBitmap()
{
    if (GetBuffer() != 0) {
        cMemorySystem::GetMemorySys()->FreeMemory(GetBuffer());
        buf4 = 0;
    }
    if (buf0 != 0) {
        cMemorySystem::GetMemorySys()->FreeMemory(buf0);
        buf0 = 0;
    }
}

// cTGABitmap::~cTGABitmap()  (OG 0x004f5a00, 5; PS2 __dt__10cTGABitmapFv 0x211260)
cTGABitmap::~cTGABitmap()
{
    ReleaseBitmap();
}

// cTGABitmap::SaveFile(const char*)  (OG 0x004f5a10, 0x22b bytes)
// Write the image as a Targa file; a ".MIP" name adds the mip-map settings and gives the palette its alpha.
int cTGABitmap::SaveFile(const char *name)
{
    int opened;
    sBitmapInfo info;
    cFile file(name, kFileWrite, &opened);
    int isMip = 0;
    int len = strlen(name);
    if (len > 4 && strcmp(&name[len - 4], ".MIP") == 0)
        isMip = 1;
    if (opened == 1) {
        sTGAHeader header;
        if (isMip == 1) {
            header.colourMapEntrySize = 32;
            header.idLength = sBitmapInfo::FILE_SIZE;
        } else {
            header.colourMapEntrySize = 24;
            header.idLength = 0;
        }
        header.colourMapLength[0] = (unsigned char)(m_numColours & 0xff);
        header.colourMapLength[1] = (unsigned char)(m_numColours >> 8);
        header.descriptor = 0;
        header.originY = 0;
        header.originX = 0;
        header.colourMapStart[0] = header.colourMapStart[1] = 0;
        header.bitsPerPixel = bitsPerPixel;
        header.width = m_width;
        header.height = m_height;
        if (bitsPerPixel == 8) {
            header.colourMapType = 1;
            header.imageType = 1;
        } else {
            header.colourMapType = 0;
            header.imageType = 2;
        }
        unsigned char headerImage[sTGAHeader::FILE_SIZE];
        cFileWriter headerWriter(headerImage);
        header.Write(headerWriter);
        file.Write(headerImage, sizeof(headerImage));
        if (isMip == 1) {
            info.m_recommendCompression = m_bit0e9;
            info.m_allowCompression = m_bit0ea;
            info.m_alphaChannel = m_bit0eb;
            info.m_mipMaps = (unsigned char)colorMapType;
            unsigned char infoImage[sBitmapInfo::FILE_SIZE];
            cFileWriter infoWriter(infoImage);
            info.Write(infoWriter);
            file.Write(infoImage, sizeof(infoImage));
        }
        if (header.colourMapType == 1) {
            for (int i = 0; i < m_numColours; i++)
                file.Write(&((cBGRA *)buf0)[i], header.colourMapEntrySize >> 3);
        }
        int size = GetRequiredMemory();
        if (bitsPerPixel == 16)
            ConvertFileShorts(GetBuffer(), size / 2);       // the other way round it is the same
        file.Write(GetBuffer(), size);
        if (bitsPerPixel == 16)
            ConvertFileShorts(GetBuffer(), size / 2);
        return 1;
    }
    return 0;
}

// cTGABitmap::GetBitmapData(int, int)  (PC 0x004f5c40) -- the raw texel: a palette index or a packed colour.
// Retail reads the rows the same way with and without a palette.
unsigned int cTGABitmap::GetBitmapData(int x, int y)
{
    unsigned char *data;
    int stride;
    if (colorMapType == 1) {
        data = (unsigned char *)buf4;
        stride = m_width * (bitsPerPixel >> 3);
    } else {
        data = (unsigned char *)buf4;
        stride = m_width * (bitsPerPixel >> 3);
    }
    switch (bitsPerPixel >> 3) {
    case 1:
        return data[stride * y + x];
    case 3: {
        const unsigned char *texel = &data[stride * y + x];
        return texel[0] | (unsigned int)texel[1] << 8 | (unsigned int)texel[2] << 16 | 0xff000000;
    }
    case 4:
        return cFileReader(&data[stride * y + x], 4).Unsigned();
    default:
        Fatal("Type of bitmap Unknown.");
        return 0xffffffff;
    }
}

// cTGABitmap::GetPixelColor(int, int)  (PC 0x004f5cc0, 0x7b; PS2 GetPixelColor__10cTGABitmapFii 0x211590) --
// the texel as a colour: a palette entry (+0x00) for 8-bit images, the packed texel for 24/32-bit ones.
cBGRA cTGABitmap::GetPixelColor(int x, int y)
{
    switch (bitsPerPixel >> 3) {
    case 4:
    case 3:
        return cBGRA(GetBitmapData(x, y));
    case 1: {
        cBGRA colour = ((cBGRA *)buf0)[GetBitmapData(x, y)];
        return colour;
    }
    default:
        Fatal("Type of bitmap Unknown.");
        return cBGRA(0xff, 0xff, 0xff, 0xff);
    }
}
