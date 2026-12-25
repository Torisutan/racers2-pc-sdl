// TGA Reader.cpp — cTGABitmap (a loaded Targa image: pixel + colormap buffers). PS2 oracle: TGA Reader.cpp /
// cTGABitmap (LR2.MAP): __ct__10cTGABitmapFv, LoadFile__10cTGABitmapFPCci, ReleaseBitmap__10cTGABitmapFv,
// GetPixelColor__10cTGABitmapFii, __dt__10cTGABitmapFv. Buffers are owned heap allocations returned to the
// memory system on release. Only the fields ReleaseBitmap frees are mapped here.

#ifndef LR2_TGAREADER_H
#define LR2_TGAREADER_H
#include "LayoutCheck.h"

#include "BGRA.h"
#include "FileData.h"

// cBitmap -- the image base cTGABitmap derives from (LR2.MAP 7cBitmap). Its ctor is a HEADER INLINE: LR2.MAP lists
// __ct__7cBitmapFv as `multidef` (emitted in Textures.cpp; __ct__10cTGABitmapFv likewise in Terrain Generic.cpp),
// and the PC inlines it into cTerrain2::GetTerrainHoles 0x004cbd10. Body from PS2 0x0020ded0 and that PC copy:
// both buffers and dimensions 0, depth 0, colormap type 1, the +0x0e bits 0 / 1 / 0 / 1, +0x10 = -1. The PC
// writes the low 8 bits and bit 8 as two stores (and 0xff00, or 0x100), so they are two fields. Names of the
// +0x0e bits and +0x10 are [inferred]-unknown.
struct cBitmap {
    void *buf0;   // +0x00  heap buffer (freed second)
    void *buf4;   // +0x04  heap buffer (freed first)
    short m_width;        // +0x08  [inferred] with bitsPerPixel gives the row stride
    short m_height;       // +0x0a  [inferred] read by GetTerrainHoles as the image height
    unsigned char bitsPerPixel;   // +0x0c  [inferred]
    char  colorMapType;   // +0x0d  TGA colormap-type byte (read+compared, result discarded, in ReleaseBitmap)
    unsigned short m_numColours : 9; // +0x0e  ctor 256; palette entries, masked with 0x1ff by SaveFile 0x004f5ad7 [inferred]
    unsigned short m_bit0e9 : 1;  //        ctor 0
    unsigned short m_bit0ea : 1;  //        ctor 1
    unsigned short m_bit0eb : 1;  //        read by cPS2Texture::SelectFormat 0x004db920
    int   m_unk10;                // +0x10  ctor -1
    cBitmap() : buf0(0), buf4(0), m_width(0), m_height(0), bitsPerPixel(0), colorMapType(1)
    {
        m_numColours = 256;
        m_bit0e9 = 0;
        m_bit0ea = 1;
        m_unk10 = -1;
    }
    // [inferred] LoadFile 0x004f54a0 and CreateMipMaps 0x004da5e0 pass whole ints to them.
    void SetNumColours(int count) { m_numColours = count; }
    void ChangeTo4BitIfPossible();   // LR2.MAP ChangeTo4BitIfPossible__7cBitmapFv; unused, return type [inferred]
    void SetMipMaps(int count) { colorMapType = count; }
    void SetRecommendCompression(int on) { m_bit0e9 = on; }
    void SetAllowCompression(int on) { m_bit0ea = on; }
    void SetAlphaChannel(int on) { m_bit0eb = on; }
    void *GetData() const { return buf4; }   // [inferred]
    // [inferred, inlining evidence only; owner ruling 23.12.2026] cFont::Load 0x004c3540 needs a get and a set for every
    // member: only then does retail's call of the constructor (0x004c3d70) come out.
    void *GetPalette() const { return buf0; }
    int GetType() const { return m_unk10; }
    int GetBitsPerPixel() const { return bitsPerPixel; }
    void SetPalette(void *palette) { buf0 = palette; }
    void SetData(void *data) { buf4 = data; }
    void SetType(int type) { m_unk10 = type; }
    void SetBitsPerPixel(int bits) { bitsPerPixel = bits; }
    void SetWidth(int width) { m_width = width; }
    void SetHeight(int height) { m_height = height; }
    // [inferred] The size of one mip level: SaveFile 0x004f5bb4, PrepareBitmap 0x004d9b8f and
    // CreateMipMaps 0x004da7b9 carry the same loop, with the level narrowed to a short.
    int GetWidth() const { return m_width; }     // [inferred] cTerrain2::InitialiseObject 0x004c88c8
    int GetHeight() const { return m_height; }
    int GetWidth(short level) const { return m_width >> level; }
    int GetHeight(short level) const { return m_height >> level; }
    // PS2 GetRequiredMemory__7cBitmapFi 0x00210210 (multidef, a header inline): the bytes of all mip levels.
    int GetRequiredMemory(int texelSize = 0) const
    {
        int size = 0;
        int levels = (unsigned char)colorMapType;
        if (texelSize == 0)
            texelSize = bitsPerPixel >> 3;
        for (int i = 0; i < levels; i++)
            size += GetWidth(i) * GetHeight(i) * texelSize;
        return size;
    }
    // PS2 GetMipMapData__7cBitmapFii 0x00211320 (multidef, a header inline): the pixels of one mip level. Level 0 leaves
    // both arms alike, the dead compare in LoadFile 0x004f584b and CreateMipMaps 0x004da8cd.
    void *GetMipMapData(int level = 0, int texelSize = 0) const
    {
        if (texelSize == 0)
            texelSize = GetBitsPerPixel() >> 3;
        if ((unsigned char)colorMapType > 1) {
            int offset = 0;
            for (int i = 0; i < level; i++)
                offset += GetWidth(i) * GetHeight(i) * texelSize;
            return (unsigned char *)GetData() + offset;
        } else
            return GetData();
    }
};

// Mip-map settings of an image, kept in its .BIF text file and behind the header of a .MIP file. The four
// texts ReadBitmapInfo 0x004da9f0 looks up name the fields. [inferred] names.
struct sBitmapInfo {
    enum { MAGIC = 'A' | 'I' << 8 | 'F' << 16 | '1' << 24 };
    int m_magic;                  // +0x00  'AIF1'
    int m_mipMaps;                // +0x04
    int m_recommendCompression;   // +0x08
    int m_allowCompression;       // +0x0c
    int m_alphaChannel;           // +0x10
    int GetRecommendCompression() const { return m_recommendCompression; }   // [inferred]
    int GetAllowCompression() const { return m_allowCompression; }
    int GetAlphaChannel() const { return m_alphaChannel; }
    // Both users (SaveFile 0x004f5a2b, CreateMipMaps 0x004da60d) store the same five values.
    sBitmapInfo() : m_magic(MAGIC), m_mipMaps(0), m_recommendCompression(0), m_allowCompression(1), m_alphaChannel(0) {}
    enum { FILE_SIZE = 20 };
    void Read(cFileReader &file);
    void Write(cFileWriter &file) const;
};

// The 18-byte Targa file header. Names [inferred] from the file format.
struct sTGAHeader {
    unsigned char  idLength;             // +0x00
    unsigned char  colourMapType;        // +0x01
    unsigned char  imageType;            // +0x02
    unsigned char  colourMapStart[2];    // +0x03  byte pairs: LoadFile puts the length together from its two bytes on both
    unsigned char  colourMapLength[2];   // +0x05  platforms, and with them the record has its 18 bytes without packing
    unsigned char  colourMapEntrySize;   // +0x07
    unsigned short originX;              // +0x08
    unsigned short originY;              // +0x0a
    unsigned short width;                // +0x0c
    unsigned short height;               // +0x0e
    unsigned char  bitsPerPixel;         // +0x10
    unsigned char  descriptor;           // +0x11
    enum { FILE_SIZE = 18 };
    void Read(cFileReader &file);
    void Write(cFileWriter &file) const;
};
LR2_CHECK(sizeof(sTGAHeader) == 18);

struct cTGABitmap : cBitmap {
    cTGABitmap() {}         // header inline (LR2.MAP __ct__10cTGABitmapFv, multidef)

    ~cTGABitmap();          // 0x004f5a00  (PS2 __dt__10cTGABitmapFv 0x211260, ReleaseBitmap inlined there)
    int  LoadFile(const char *name, int flags);   // 0x004f54a0  (PS2 LoadFile__10cTGABitmapFPCci)
    int  SaveFile(const char *name);              // 0x004f5a10
    void ReleaseBitmap();   // 0x004f59c0  (PS2 ReleaseBitmap__10cTGABitmapFv 0x2111b0)
    // [inferred] name and inline form. The pixel buffer, chosen by colour-map type with both arms alike (as in
    // GetBitmapData): PS2 ReleaseBitmap 0x002111b0 repeats the choice at each use, the PC keeps one dead compare.
    void *GetBuffer()
    {
        if (colorMapType == 1)
            return buf4;
        else
            return buf4;
    }
    unsigned int GetBitmapData(int x, int y);   // 0x004f5c40
    // 0x004f5cc0 (PS2 GetPixelColor__10cTGABitmapFii). Returns the colour BY VALUE: PC ret 12 = hidden result
    // pointer + x + y; the PS2 body fills its result pointer the same way.
    cBGRA GetPixelColor(int x, int y);           // 0x004f5cc0
};

#endif // LR2_TGAREADER_H
