#ifndef LR2_TEXTURE_H
#define LR2_TEXTURE_H
#include "LayoutCheck.h"

#include "RenderEnums.h"   // eMapType

struct cBitmap;
struct cBGRA;

// cBaseTexture: seven virtuals shared by ordinary and animated textures.
// The PC vptr is at +0; the renderer handle and packed flags follow at +4/+6.
struct cBaseTexture {
    // PC cMultiFrameTexture table 0x536394; PAL table 0x39ab70 (two ABI prefix words).
    virtual int Initialise(const char *name) = 0;      // slot 0
    virtual int Load() = 0;                            // slot 1
    virtual void Update() = 0;                        // slot 2
    virtual void Remove() = 0;                        // slot 3
    virtual int IsAnimated() = 0;                     // slot 4
    virtual void SetAnimationFrame(int /*frame*/) {}      // slot 5
    virtual int UsesDefaultSkyBox() { return 0; }      // slot 6
    virtual ~cBaseTexture() = default;
    short         field4;                              // +0x04  the renderer texture handle
    // +0x06 packed flags: bit0 in-use, bit1 pending delayed load, bits 6..13 name hash. Read as a byte
    // (GetTextureBind's `test byte`) and as a word (IsTextureTheSame / Initialise's hash pack).
    // The bitfield arm is the PS2 layout: __ct__11cPS2TextureFv (PS2 0x00260130) inlines the base ctor
    // as FOUR separate field clears of the flag halfword -- &0xfffe, &0xfffd, &0xffc3, &0xc03f -- i.e.
    // fields of width 1, 1, 4 and 8 at bits 0, 1, 2 and 6. Names of bit0/bit1/bits 6..13 from their
    // PC readers (above); bits 2..5 have no reader yet [name inferred].
    unsigned short m_inUse       : 1;   // bit 0
    unsigned short m_delayedLoad : 1;   // bit 1
    unsigned short m_bits2       : 4;   // bits 2..5   [role unknown]
    unsigned short m_hash        : 8;   // bits 6..13  ComputeHash(name)

    void SetHash(unsigned char hash) { m_hash = hash; }   // [inferred]
    // [inferred, inlining evidence only] cRenderer::CreateTGATexture 0x004bfb50 needs the value returned by an inline.
    int IsInUse() { return m_inUse; }
    cBaseTexture() { m_inUse = 0; m_delayedLoad = 0; m_bits2 = 0; m_hash = 0; }
    // For the textures that change by themselves. Copy 0x004be2f0, called by InitialiseGeneric 0x004be0a0; expanded in the
    // renderer's constructor (0x004abc67).
    cBaseTexture(int bits) { m_inUse = 0; m_delayedLoad = 0; m_bits2 = (unsigned int)bits & 0xf; m_hash = 0; }

    static int ComputeHash(const char *name);          // 0x004bffb0  sum of name bytes & 0xff
};

// cTexture — a single loaded texture. Packed flags @+0x06 (bit0 = in-use, bits 6..13 = name hash),
// name string @+0x08, map type @+0x8c (i16), sky-box flag @+0x90 (byte). Accessed by explicit offset.
// 02.12.2026 (Textures.cpp raw cleanup): real cBaseTexture subclasses (the PS2 class tree; both share the
// handle @+4 and flags @+6). Members past +8 are per-class: the PC cMultiFrameTexture frame tables start at
// +0x88, inside where cTexture keeps its type/flags. Names [inferred] unless noted.
struct cTexture : cBaseTexture {
    char           m_name[0x80];                       // +0x08  texture file name (inline strcpy)
    short          m_width;                            // +0x88  [inferred] signed: movsx loads 0x004d9111, 0x004d9137
    short          m_height;                           // +0x8a  [inferred] signed: movsx load 0x004d9130
    short          m_type;                             // +0x8c  map type (eMapType)
    short          m_i8e;                              // +0x8e  cleared by Initialise
    // +0x90, set by 0x004d9970, levels read by 0x004d9050
    unsigned short m_texInUse       : 1;
    unsigned short m_defaultSkyBox  : 1;
    unsigned short m_bitsPerPixel   : 7;       // bits 2..8   [inferred]
    unsigned short m_mipLevels      : 7;       // bits 9..15  [inferred]
    // True when `name`/`hash`/`type` all match this in-use texture. __thiscall.
    int IsTextureTheSame(const char *name, unsigned int hash, int type);   // 0x004bffd0
    int LoadMIPFile(const char *name, struct cTGABitmap &bitmap);           // 0x004bfa60 (PS2 LoadMIPFile__8cTextureFPCcR10cTGABitmap)
    int LoadNormalMapFile(const char *name, struct cTGABitmap &bitmap);    // 0x004bf920 [inferred], PC only
    int IsAnimated();                                  // 0x00403910  base: return 0 (vtable slot 4)
    int Initialise(const char * /*name*/) { return 1; }      // PAL 0x00210b20
    int Load();                                       // PC 0x004bfd70
    void Update() {}                                  // PAL 0x00210b30
    virtual int UsesDefaultSkyBox() { return m_defaultSkyBox; }            // PC 0x004abe80
    void SetTextureInUse(char inUse) { m_texInUse = (unsigned int)inUse & 1; }               // [inferred]
    void SetMipLevels(int levels) { m_mipLevels = (unsigned int)levels & 0x7f; }                // [inferred]
    void SetDefaultSkyBox(char isDefault) { m_defaultSkyBox = (unsigned int)isDefault & 1; } // [inferred]
    // Fill this texture record. LR2.MAP: Initialise(const char*,eMapType,int).
    void Initialise(const char *name, eMapType type, int inUse);           // 0x004bfce0
    void Remove();                                                         // 0x004c0050
    // Slots 7 to 9, for the renderer's own class. Lock: the pixels of the largest level, 0 if there are none.
    virtual int  Lock(unsigned char *&/*pixels*/, cBGRA * /*palette*/, unsigned int &/*pitch*/) { return 0; }
    virtual void Unlock(cBGRA * /*palette*/) {}
    virtual void UploadBitmap(cBitmap &/*bitmap*/) {}
};

#endif // LR2_TEXTURE_H
