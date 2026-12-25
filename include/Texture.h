#ifndef LR2_TEXTURE_H
#define LR2_TEXTURE_H
#include "LayoutCheck.h"

#include "RenderEnums.h"   // eMapType

struct IDirect3DTexture8;
struct IDirect3DBaseTexture8;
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
    virtual void SetAnimationFrame(int frame) {}      // slot 5
    virtual int UsesDefaultSkyBox() { return 0; }      // slot 6
    short         field4;                              // +0x04  the renderer texture handle
    // +0x06 packed flags: bit0 in-use, bit1 pending delayed load, bits 6..13 name hash. Read as a byte
    // (GetTextureBind's `test byte`) and as a word (IsTextureTheSame / Initialise's hash pack).
    // The bitfield arm is the PS2 layout: __ct__11cPS2TextureFv (PS2 0x00260130) inlines the base ctor
    // as FOUR separate field clears of the flag halfword -- &0xfffe, &0xfffd, &0xffc3, &0xc03f -- i.e.
    // fields of width 1, 1, 4 and 8 at bits 0, 1, 2 and 6. Names of bit0/bit1/bits 6..13 from their
    // PC readers (above); bits 2..5 have no reader yet [name inferred].
    union {
        unsigned char  byte6;
        unsigned short flags6;
        struct {
            unsigned short m_inUse       : 1;   // bit 0
            unsigned short m_delayedLoad : 1;   // bit 1
            unsigned short m_bits2       : 4;   // bits 2..5   [role unknown]
            unsigned short m_hash        : 8;   // bits 6..13  ComputeHash(name)
        };
    };

    void SetHash(unsigned char hash) { m_hash = hash; }   // [inferred]
    // [inferred, inlining evidence only] cRenderer::CreateTGATexture 0x004bfb50 needs the value returned by an inline.
    int IsInUse() { return m_inUse; }
    cBaseTexture() { m_inUse = 0; m_delayedLoad = 0; m_bits2 = 0; m_hash = 0; }
    // For the textures that change by themselves. Copy 0x004be2f0, called by InitialiseGeneric 0x004be0a0; expanded in the
    // renderer's constructor (0x004abc67).
    cBaseTexture(int bits) { m_inUse = 0; m_delayedLoad = 0; m_bits2 = bits; m_hash = 0; }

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
    union {                                            // +0x90  bit0 = in-use guard, bit1 = default sky box
        unsigned short m_texFlags;                     //        (word view: Initialise)
        unsigned char  m_texFlagsLo;                   //        (byte view: IsTextureTheSame / UsesDefaultSkyBox)
        struct {                                       //        (fields: set by 0x004d9970, levels read by 0x004d9050)
            unsigned short m_texInUse       : 1;
            unsigned short m_defaultSkyBox  : 1;
            unsigned short m_bitsPerPixel   : 7;       // bits 2..8   [inferred]
            unsigned short m_mipLevels      : 7;       // bits 9..15  [inferred]
        };
    };
    // True when `name`/`hash`/`type` all match this in-use texture. __thiscall.
    int IsTextureTheSame(const char *name, unsigned int hash, int type);   // 0x004bffd0
    int LoadMIPFile(const char *name, struct cTGABitmap &bitmap);           // 0x004bfa60 (PS2 LoadMIPFile__8cTextureFPCcR10cTGABitmap)
    int LoadNormalMapFile(const char *name, struct cTGABitmap &bitmap);    // 0x004bf920 [inferred], PC only
    int IsAnimated();                                  // 0x00403910  base: return 0 (vtable slot 4)
    int Initialise(const char *name) { return 1; }      // PAL 0x00210b20
    int Load();                                       // PC 0x004bfd70
    void Update() {}                                  // PAL 0x00210b30
    virtual int UsesDefaultSkyBox() { return m_defaultSkyBox; }            // PC 0x004abe80
    void SetTextureInUse(char inUse) { m_texInUse = inUse; }               // [inferred]
    void SetMipLevels(int levels) { m_mipLevels = levels; }                // [inferred]
    void SetDefaultSkyBox(char isDefault) { m_defaultSkyBox = isDefault; } // [inferred]
    // Fill this texture record. LR2.MAP: Initialise(const char*,eMapType,int).
    void Initialise(const char *name, eMapType type, int inUse);           // 0x004bfce0
    void Remove();                                                         // 0x004c0050
};

// cPS2Texture — the CONCRETE platform texture: PC vtable 0x005358e4 (sibling #4144 of PS2
// cPS2Texture::__vt 0x0039b610; the PC table overrides Lock 0x004da490 / Unlock 0x004da500 /
// UploadBitmap 0x004da540, which the PS2 cTexture table leaves as stubs). The PC class keeps the PS2
// name, as cPS2Renderer does (include/PS2Renderer.h). sizeof 0xa0 = the stride of the renderer's
// 800-entry texture array (ctor 0x004ab9e0 loop `add edi,0a0h`).
// Members past cTexture are PC/D3D8-only; roles from the PC bodies, names [inferred]:
//   +0x94  the IDirect3DTexture8 -- Lock/Unlock call its slot 15 (GetSurfaceLevel, vtbl+0x3c)
//   +0x98  cleared with it by the ctor [role unknown]
//   +0x9c  flag word; the ctor clears bits 1..3 only. Bit 2 = no system copy is created, bit 3 = cube
//          texture, bit 4 = the video copy uses another format than the system copy, bits 6..21 = index
//          into the renderer's textureFormats / compressedFormats
struct cPS2Texture : cTexture {
    IDirect3DBaseTexture8 *m_d3dTextures[2];           // +0x94 [inferred] released as a pair by RemoveTexture 0x4da1e0; [1] is the bound one
    unsigned int       m_bit0 : 1;                     // +0x9c bit 0  (not touched by the ctor)
    unsigned int       m_bit1 : 1;                     //        bit 1
    unsigned int       m_bit2 : 1;                     //        bit 2
    unsigned int       m_bit3 : 1;                     //        bit 3
    unsigned int       m_convertFormat : 1;            //        bit 4 [inferred]
    unsigned int       m_bit5 : 1;                     //        bit 5
    unsigned int       m_format : 16;                  //        bits 6..21 [inferred]

    // Slots 7 to 9. Argument types from the names in LR2.MAP.
    virtual int Lock(unsigned char *&pixels, cBGRA *palette, unsigned int &pitch); // 0x004da490
    virtual void Unlock(cBGRA *palette);                    // 0x004da500
    virtual void UploadBitmap(cBitmap &bitmap);             // 0x004da540
    void SelectFormat(struct cTGABitmap &bitmap, int videoMemory); // 0x004db920 [inferred]
    void HalveSize();                                       // 0x004d9610 [inferred]
    void ReleaseTexture(int index);                         // 0x004dbfb0 [inferred]
    void ReleaseVideoTexture();                             // [inferred] inline in PS2Renderer.h
    void UpdateVideoTexture();                             // 0x004da020 [inferred]
    // 0x004abe50, called per element by the renderer's constructor 0x004ab9e0; its copy stands among those of the other
    // element constructors. Inline in PS2Renderer.h.
    cPS2Texture();
};
LR2_CHECK(sizeof(cPS2Texture) == 0xa0);

// cAVIVideoFile -- a texture that plays a video file, given out by cPS2Renderer::CreateAVIVideoFile. Name [inferred].
// Its PC table 0x005356f0 still has the pure entry in slot 0, although CreateAVIVideoFile calls an Initialise of the
// class directly: that one takes the plain char * of the renderer function, so it does not override.
struct cAVIVideoFile : cBaseTexture {
    char           m_name[0x80];                       // +0x08
    char           m_pad88[0x124 - 0x88];              // +0x88  not read by any PC function

    cAVIVideoFile() : cBaseTexture(2) {}
    int Initialise(char *name);                        // shares the code of cMultiFrameTexture::Initialise 0x004c0070
    int Load();                                        // slot 1  returns 1
    void Update();                                     // slot 2  empty
    void Remove();                                     // slot 3  0x004ea440
    int IsAnimated();                                  // slot 4  returns 1
};
LR2_CHECK(sizeof(cAVIVideoFile) == 0x124);

#endif // LR2_TEXTURE_H
