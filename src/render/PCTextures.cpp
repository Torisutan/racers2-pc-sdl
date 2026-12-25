// PCTextures.cpp [inferred file name] -- the texture side of cPS2Renderer: the formats the device offers, the system and
// video copies of a texture, mip maps and texture memory. Its .obj is 0x004d87e0..0x004dc56b, between its own start-up
// code and that of Rendering.cpp at 0x004dc570; the PS2 build keeps this part in "PS2 Textures.cpp".

#include "FMemcpy.h"
#include "FMemclear.h"
#include <windows.h>
#include <d3d8.h>
#include <d3dx8tex.h>
#include <string.h>
#include <stdlib.h>     // atoi
#include "Texture.h"
#include "PS2Renderer.h"
#include "TGAReader.h"
#include "File.h"
#include "MemorySystem.h"
#include "PCTextures.h"
#include "Camera.h"   // g_screenSize
#include "MathsConstants.h"   // TWOPI: this compiland's copy is 0x0067bb64

D3DCUBEMAP_FACES gCubeFaces[6] = {   // 0x0054acdc
    D3DCUBEMAP_FACE_POSITIVE_X, D3DCUBEMAP_FACE_NEGATIVE_X, D3DCUBEMAP_FACE_POSITIVE_Y,
    D3DCUBEMAP_FACE_NEGATIVE_Y, D3DCUBEMAP_FACE_POSITIVE_Z, D3DCUBEMAP_FACE_NEGATIVE_Z
};
HRESULT gTextureResult;   // 0x0067bb6c

// 0x004d8800. Append one format the device accepts.
void cPS2Renderer::AddTextureFormat(D3DFORMAT format)
{
    sTextureFormat *entry = &formatTable[formatCount];
    if (formatCount < 64) {
        entry->format = format;
        entry->compressed = 0;
        entry->pixels.Initialise(format);
        ++formatCount;
    }
}

// 0x004d8840. Collect the usable texture formats, then pick one per texture type.
int cPS2Renderer::InitialiseTextureFormats()
{
    D3DFORMAT formats[13] = {
        D3DFMT_R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8, D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A1R5G5B5,
        D3DFMT_A4R4G4B4, D3DFMT_X4R4G4B4, D3DFMT_DXT1, D3DFMT_DXT2, D3DFMT_DXT3, D3DFMT_DXT4, D3DFMT_DXT5
    };
    int i;
    for (i = 0; i < 13; ++i) {
        D3DFORMAT format = formats[i];
        if (pD3D->CheckDeviceFormat(pCurObject->adapter, D3DDEVTYPE_HAL, displayMode.Format, 0,
                                    D3DRTYPE_TEXTURE, format) == D3D_OK)
            AddTextureFormat(format);
    }
    for (i = 0; i < 8; ++i) {
        compressedFormats[i] = &formatTable[ChooseTextureFormat(i, 1, 0)];
        textureFormats[i] = &formatTable[ChooseTextureFormat(i, 0, compressedFormats[i]->compressed)];
    }
    return 1;
}

// 0x004d8c90 [inferred name]. Copy one level of an image into a locked surface, turning its colours into the surface's format.
// The colour table and the six texel loops are inline assembler, everything else is C++.
void cPS2Renderer::CopyBitmap(int level, cBitmap &bitmap, sTextureFormat *format, D3DLOCKED_RECT &rect)
{
    int redLoss = format->pixels.redLoss;
    int greenLoss = format->pixels.greenLoss;
    int blueLoss = format->pixels.blueLoss;
    int alphaLoss = format->pixels.alphaLoss;
    int redShift = format->pixels.redShift;
    int greenShift = format->pixels.greenShift;
    int blueShift = format->pixels.blueShift;
    int alphaShift = format->pixels.alphaShift;
    int bytesPerPixel = format->pixels.bytesPerPixel;
    unsigned int height = bitmap.GetHeight(level);
    unsigned int width = bitmap.GetWidth(level);
    void *source = bitmap.GetMipMapData(level);
    void *dest = rect.pBits;
    int skip = rect.Pitch - width * bytesPerPixel;
    switch (bitmap.m_unk10) {
    case 2: {
        unsigned int table[256];
        void *palette = bitmap.buf0;
        // Assembler: movzx from memory into 32 bits (VC6 /O2 writes xor + mov), all eight shift counts reloaded from their
        // slots for every entry.
        __asm {
            mov   esi, palette
            lea   edi, table
            mov   edx, 100h
        entries:
            movzx ebx, byte ptr [esi]
            mov   ecx, blueLoss
            shr   ebx, cl
            mov   ecx, blueShift
            movzx eax, byte ptr [esi+1]
            shl   ebx, cl
            mov   ecx, greenLoss
            shr   eax, cl
            mov   ecx, greenShift
            shl   eax, cl
            or    ebx, eax
            movzx eax, byte ptr [esi+2]
            mov   ecx, redLoss
            shr   eax, cl
            mov   ecx, redShift
            shl   eax, cl
            or    ebx, eax
            movzx eax, byte ptr [esi+3]
            mov   ecx, alphaLoss
            shr   eax, cl
            mov   ecx, alphaShift
            shl   eax, cl
            or    ebx, eax
            add   esi, 4
            mov   dword ptr [edi], ebx
            add   edi, 4
            dec   edx
            jnz   entries
        }
        switch (bytesPerPixel) {
        case 4:
            // Assembler, like the five loops below: the row counter is kept with push edx / pop edx (VC6 uses a slot), and every
            // texel is widened with movzx from memory.
            __asm {
                lea   ebx, table
                mov   esi, source
                mov   edi, dest
                mov   edx, height
            rows1:
                push  edx
                mov   edx, width
            texels1:
                movzx eax, byte ptr [esi]
                inc   esi
                mov   eax, dword ptr [ebx+eax*4]
                mov   dword ptr [edi], eax
                add   edi, 4
                dec   edx
                jnz   texels1
                pop   edx
                add   edi, skip
                dec   edx
                jnz   rows1
            }
            break;
        case 2:
            // Assembler: as above, 16-bit texels.
            __asm {
                lea   ebx, table
                mov   esi, source
                mov   edi, dest
                mov   edx, height
            rows2:
                push  edx
                mov   edx, width
            texels2:
                movzx eax, byte ptr [esi]
                inc   esi
                mov   eax, dword ptr [ebx+eax*4]
                mov   word ptr [edi], ax
                add   edi, 2
                dec   edx
                jnz   texels2
                pop   edx
                add   edi, skip
                dec   edx
                jnz   rows2
            }
            break;
        }
        break;
    }
    case 1:
        switch (bytesPerPixel) {
        case 4:
            // Assembler: push edx / pop edx round each row, movzx from memory, all eight shift counts reloaded for every texel.
            __asm {
                mov   esi, source
                mov   edi, dest
                mov   edx, height
            rows3:
                push  edx
                mov   edx, width
            texels3:
                movzx eax, byte ptr [esi+2]
                mov   ecx, redLoss
                shr   eax, cl
                mov   ecx, redShift
                shl   eax, cl
                movzx ebx, byte ptr [esi+1]
                mov   ecx, greenLoss
                shr   ebx, cl
                mov   ecx, greenShift
                shl   ebx, cl
                or    eax, ebx
                movzx ebx, byte ptr [esi]
                mov   ecx, blueLoss
                shr   ebx, cl
                mov   ecx, blueShift
                shl   ebx, cl
                or    eax, ebx
                movzx ebx, byte ptr [esi+3]
                mov   ecx, alphaLoss
                shr   ebx, cl
                mov   ecx, alphaShift
                shl   ebx, cl
                or    eax, ebx
                add   esi, 4
                mov   dword ptr [edi], eax
                add   edi, 4
                dec   edx
                jnz   texels3
                pop   edx
                add   edi, skip
                dec   edx
                jnz   rows3
            }
            break;
        case 2:
            // Assembler: as above, 16-bit texels.
            __asm {
                mov   esi, source
                mov   edi, dest
                mov   edx, height
            rows4:
                push  edx
                mov   edx, width
            texels4:
                movzx eax, byte ptr [esi+2]
                mov   ecx, redLoss
                shr   eax, cl
                mov   ecx, redShift
                shl   eax, cl
                movzx ebx, byte ptr [esi+1]
                mov   ecx, greenLoss
                shr   ebx, cl
                mov   ecx, greenShift
                shl   ebx, cl
                or    eax, ebx
                movzx ebx, byte ptr [esi]
                mov   ecx, blueLoss
                shr   ebx, cl
                mov   ecx, blueShift
                shl   ebx, cl
                or    eax, ebx
                movzx ebx, byte ptr [esi+3]
                mov   ecx, alphaLoss
                shr   ebx, cl
                mov   ecx, alphaShift
                shl   ebx, cl
                or    eax, ebx
                add   esi, 4
                mov   word ptr [edi], ax
                add   edi, 2
                dec   edx
                jnz   texels4
                pop   edx
                add   edi, skip
                dec   edx
                jnz   rows4
            }
            break;
        }
        break;
    case 0:
        switch (bytesPerPixel) {
        case 4:
            // Assembler: push edx / pop edx round each row, movzx from memory, all eight shift counts reloaded for every texel.
            __asm {
                mov   esi, source
                mov   edi, dest
                mov   edx, height
            rows5:
                push  edx
                mov   edx, width
            texels5:
                movzx eax, byte ptr [esi]
                mov   ecx, redLoss
                shr   eax, cl
                mov   ecx, redShift
                shl   eax, cl
                movzx ebx, byte ptr [esi+1]
                mov   ecx, greenLoss
                shr   ebx, cl
                mov   ecx, greenShift
                shl   ebx, cl
                or    eax, ebx
                movzx ebx, byte ptr [esi+2]
                mov   ecx, blueLoss
                shr   ebx, cl
                mov   ecx, blueShift
                shl   ebx, cl
                or    eax, ebx
                movzx ebx, byte ptr [esi+3]
                mov   ecx, alphaLoss
                shr   ebx, cl
                mov   ecx, alphaShift
                shl   ebx, cl
                or    eax, ebx
                add   esi, 4
                mov   dword ptr [edi], eax
                add   edi, 4
                dec   edx
                jnz   texels5
                pop   edx
                add   edi, skip
                dec   edx
                jnz   rows5
            }
            break;
        case 2:
            // Assembler: as above, 16-bit texels.
            __asm {
                mov   esi, source
                mov   edi, dest
                mov   edx, height
            rows6:
                push  edx
                mov   edx, width
            texels6:
                movzx eax, byte ptr [esi]
                mov   ecx, redLoss
                shr   eax, cl
                mov   ecx, redShift
                shl   eax, cl
                movzx ebx, byte ptr [esi+1]
                mov   ecx, greenLoss
                shr   ebx, cl
                mov   ecx, greenShift
                shl   ebx, cl
                or    eax, ebx
                movzx ebx, byte ptr [esi+2]
                mov   ecx, blueLoss
                shr   ebx, cl
                mov   ecx, blueShift
                shl   ebx, cl
                or    eax, ebx
                movzx ebx, byte ptr [esi+3]
                mov   ecx, alphaLoss
                shr   ebx, cl
                mov   ecx, alphaShift
                shl   ebx, cl
                or    eax, ebx
                add   esi, 4
                mov   word ptr [edi], ax
                add   edi, 2
                dec   edx
                jnz   texels6
                pop   edx
                add   edi, skip
                dec   edx
                jnz   rows6
            }
            break;
        }
        break;
    }
}

// 0x004d8950 [inferred name], no PS2 counterpart. Scale an image, with all levels that both have, to the size of another:
// each texel is the nearest one, found with 16.16 steps.
void cPS2Renderer::ScaleBitmap(cBitmap &source, cBitmap &destination)
{
    int levels;
    if ((unsigned char)source.colorMapType < (unsigned char)destination.colorMapType)
        levels = (unsigned char)source.colorMapType;
    else
        levels = (unsigned char)destination.colorMapType;
    int level, stepX, stepY;
    unsigned int posY;
    if (source.bitsPerPixel == 8) {
        for (level = 0; level < levels; level++) {
            unsigned char *out = (unsigned char *)destination.GetMipMapData(level);
            unsigned char *in = (unsigned char *)source.GetMipMapData(level);
            stepX = (source.GetWidth(level) << 16) / destination.GetWidth(level);
            stepY = (source.GetHeight(level) << 16) / destination.GetHeight(level);
            int height = destination.GetHeight(level);
            posY = 0;
            for (int y = 0; y < height; y++) {
                unsigned char *row = in + (posY >> 16) * source.GetWidth(level);
                unsigned int posX = 0;
                int width = destination.GetWidth(level);
                for (int x = 0; x < width; x++) {
                    *out++ = row[posX >> 16];
                    posX += stepX;
                }
                posY += stepY;
            }
        }
    } else {
        for (level = 0; level < levels; level++) {
            unsigned int *out = (unsigned int *)destination.GetMipMapData(level);
            unsigned int *in = (unsigned int *)source.GetMipMapData(level);
            stepX = (source.GetWidth(level) << 16) / destination.GetWidth(level);
            stepY = (source.GetHeight(level) << 16) / destination.GetHeight(level);
            int height = destination.GetHeight(level);
            posY = 0;
            for (int y = 0; y < height; y++) {
                unsigned int *row = in + (posY >> 16) * source.GetWidth(level);
                unsigned int posX = 0;
                int width = destination.GetWidth(level);
                for (int x = 0; x < width; x++) {
                    *out++ = row[posX >> 16];
                    posX += stepX;
                }
                posY += stepY;
            }
        }
    }
}

// 0x004d9030. Mip levels down to a smaller side of 4 texels, the full-size level not counted.
int cPS2Renderer::GetMipLevels(int width, int height)
{
    int size = (unsigned)width < (unsigned)height ? width : height;
    int levels = 0;
    while (size >= 4) {
        size >>= 1;
        ++levels;
    }
    return levels;
}

// 0x004d9050. Create the system-memory texture, in the format of the texture's type.
int cPS2Renderer::CreateSystemTexture(cPS2Texture *texture, int useCompressed)
{
    if (texture->m_bit3 == 1 || texture->m_bit2 == 1)
        useCompressed = 0;
    if (texture->m_bit2 == 1) {
        texture->m_convertFormat = 0;
    } else {
        sTextureFormat *format = textureFormats[texture->m_format];
        sTextureFormat *videoFormat;
        if (useCompressed == 1)
            videoFormat = compressedFormats[texture->m_format];
        else
            videoFormat = format;
        texture->m_convertFormat = videoFormat != format;
        if (texture->m_bit3 == 1)
            gTextureResult = pDevice->CreateCubeTexture(texture->m_width, texture->m_mipLevels, 0, format->format,
                                                        D3DPOOL_SYSTEMMEM, (IDirect3DCubeTexture8 **)&texture->m_d3dTextures[0]);
        else
            gTextureResult = pDevice->CreateTexture(texture->m_width, texture->m_height, texture->m_mipLevels, 0,
                                                    format->format, D3DPOOL_SYSTEMMEM, (IDirect3DTexture8 **)&texture->m_d3dTextures[0]);
        if (gTextureResult != D3D_OK)
            return 0;
    }
    return 1;
}

// [inferred] The face of a D3D cube map for a sky box side.
static inline D3DCUBEMAP_FACES GetCubeFace(int face)
{
    switch (face) {
    case 0: return D3DCUBEMAP_FACE_POSITIVE_X;
    case 1: return D3DCUBEMAP_FACE_NEGATIVE_X;
    case 2: return D3DCUBEMAP_FACE_POSITIVE_Y;
    case 3: return D3DCUBEMAP_FACE_NEGATIVE_Y;
    case 4: return D3DCUBEMAP_FACE_POSITIVE_Z;
    case 5: return D3DCUBEMAP_FACE_NEGATIVE_Z;
    }
    return D3DCUBEMAP_FACE_POSITIVE_X;
}

// 0x004d9160 [inferred name]. Create the video copy of a texture: a render target when there is no system
// copy, else a texture in the video format of its type.
int cPS2Renderer::CreateVideoTexture(cPS2Texture *texture)
{
    if (texture->m_d3dTextures[0] != 0 && texture->m_d3dTextures[1] == 0) {
        HRESULT result;
        if (texture->m_bit2 == 1) {
            if (texture->m_bit3 == 1)
                result = pDevice->CreateCubeTexture(texture->m_width, texture->m_mipLevels, D3DUSAGE_RENDERTARGET,
                                                    GetDisplayFormat(), D3DPOOL_DEFAULT,
                                                    (IDirect3DCubeTexture8 **)&texture->m_d3dTextures[1]);
            else
                result = pDevice->CreateTexture(texture->m_width, texture->m_height, texture->m_mipLevels,
                                                D3DUSAGE_RENDERTARGET, GetDisplayFormat(), D3DPOOL_DEFAULT,
                                                (IDirect3DTexture8 **)&texture->m_d3dTextures[1]);
            if (result != D3D_OK)
                return 0;
        } else {
            sTextureFormat *format;
            if (texture->m_convertFormat == 1)
                format = compressedFormats[texture->m_format];
            else
                format = textureFormats[texture->m_format];
            if (texture->m_bit3 == 1)
                result = pDevice->CreateCubeTexture(texture->m_width, texture->m_mipLevels, 0, format->format,
                                                    D3DPOOL_DEFAULT, (IDirect3DCubeTexture8 **)&texture->m_d3dTextures[1]);
            else
                result = pDevice->CreateTexture(texture->m_width, texture->m_height, texture->m_mipLevels, 0,
                                                format->format, D3DPOOL_DEFAULT, (IDirect3DTexture8 **)&texture->m_d3dTextures[1]);
            if (result != D3D_OK)
                return 0;
        }
    }
    return 1;
}

// 0x004d92a0 [inferred name], no PS2 counterpart. Fill all levels of a texture, or of one face of a cube texture, from an
// image. The level of the image that has the size of the texture comes first; when there is none, a scaled copy is used.
int cPS2Renderer::UploadMipLevels(cPS2Texture *texture, cTGABitmap &bitmap, int face)
{
    cBitmap scaled = bitmap;
    int levels = (unsigned char)bitmap.colorMapType;
    int width = bitmap.GetWidth();
    int height = bitmap.GetHeight();
    int first = 0;
    int i;
    if (texture->m_bit5 == 1)
        first = 1;
    if (texture->m_width != width >> first || texture->m_height != height >> first) {
        for (i = 0; i < levels; i++) {
            if (texture->m_width == width >> (first + i) && texture->m_height == height >> (first + i)) {
                first += i;
                break;
            }
        }
        if (i == levels) {
            scaled.m_width = texture->m_width << first;
            scaled.m_height = texture->m_height << first;
            int size;
            if (scaled.m_width < scaled.m_height)
                size = scaled.m_width;
            else
                size = scaled.m_height;
            int count = 0;
            while (size > 0) {
                size >>= 1;
                count++;
            }
            if (levels > (unsigned char)count)
                levels = (unsigned char)count;
            scaled.SetMipMaps(levels);
            scaled.buf4 = cMemorySystem::GetMemorySys()->GetMemory(scaled.GetRequiredMemory(), "Temporary scaled bitmap");
            ScaleBitmap(bitmap, scaled);
        }
    }
    if (texture->m_bit3 == 1) {
        D3DCUBEMAP_FACES cubeFace = GetCubeFace(face);
        for (i = 0; i < texture->m_mipLevels; i++) {
            IDirect3DSurface8 *surface;
            D3DLOCKED_RECT rect;
            ((IDirect3DCubeTexture8 *)texture->m_d3dTextures[0])->GetCubeMapSurface(cubeFace, i, &surface);
            if (LockSurface(0, surface, &rect) == 1) {
                CopyBitmap(first + i, scaled, textureFormats[texture->m_format], rect);
                UnlockSurface(surface);
            }
            surface->Release();
        }
    } else {
        for (i = 0; i < texture->m_mipLevels; i++) {
            IDirect3DSurface8 *surface;
            D3DLOCKED_RECT rect;
            ((IDirect3DTexture8 *)texture->m_d3dTextures[0])->GetSurfaceLevel(i, &surface);
            if (LockSurface(0, surface, &rect) == 1) {
                CopyBitmap(first + i, scaled, textureFormats[texture->m_format], rect);
                UnlockSurface(surface);
            }
            surface->Release();
        }
    }
    if (scaled.buf4 != bitmap.GetData())
        cMemorySystem::GetMemorySys()->FreeMemory(scaled.buf4);
    return 1;
}

// 0x004d9610 [inferred name]. Drop the largest level of the system copy: a new texture of half the size takes over the
// levels that are left. Done once per texture.
void cPS2Texture::HalveSize()
{
    if (m_bit5 == 1 || m_mipLevels < 2)
        return;
    m_width >>= 1;
    m_height >>= 1;
    SetMipLevels(m_mipLevels - 1);
    m_bit5 = 1;
    IDirect3DSurface8 *surfaces[2];     // the old level and the new one
    D3DLOCKED_RECT rects[2];
    int i, j, y;
    if (m_bit3 == 1) {
        IDirect3DCubeTexture8 *oldCube = (IDirect3DCubeTexture8 *)m_d3dTextures[0];
        gMDRenderer.CreateSystemTexture(this, m_convertFormat);
        if (oldCube != 0) {
            for (i = 0; i < 6; i++) {
                D3DCUBEMAP_FACES cubeFace = GetCubeFace(i);
                for (j = 0; j < m_mipLevels; j++) {
                    oldCube->GetCubeMapSurface(cubeFace, j + 1, &surfaces[0]);
                    ((IDirect3DCubeTexture8 *)m_d3dTextures[0])->GetCubeMapSurface(cubeFace, j, &surfaces[1]);
                    if (gMDRenderer.LockSurface(0, surfaces[0], &rects[0]) == 1) {
                        if (gMDRenderer.LockSurface(0, surfaces[1], &rects[1]) == 1) {
                            for (y = (m_height >> j) - 1; y >= 0; y--)
                                fmemcpy((char *)rects[1].pBits + rects[1].Pitch * y,
                                        (char *)rects[0].pBits + rects[0].Pitch * y, rects[0].Pitch);
                            gMDRenderer.UnlockSurface(surfaces[1]);
                        }
                        gMDRenderer.UnlockSurface(surfaces[0]);
                    }
                    surfaces[1]->Release();
                    surfaces[0]->Release();
                }
            }
            oldCube->Release();
        }
    } else {
        IDirect3DTexture8 *oldTexture = (IDirect3DTexture8 *)m_d3dTextures[0];
        gMDRenderer.CreateSystemTexture(this, m_convertFormat);
        if (oldTexture != 0) {
            for (i = 0; i < m_mipLevels; i++) {
                oldTexture->GetSurfaceLevel(i + 1, &surfaces[0]);
                ((IDirect3DTexture8 *)m_d3dTextures[0])->GetSurfaceLevel(i, &surfaces[1]);
                if (gMDRenderer.LockSurface(0, surfaces[0], &rects[0]) == 1) {
                    if (gMDRenderer.LockSurface(0, surfaces[1], &rects[1]) == 1) {
                        for (y = (m_height >> i) - 1; y >= 0; y--)
                            fmemcpy((char *)rects[1].pBits + rects[1].Pitch * y,
                                    (char *)rects[0].pBits + rects[0].Pitch * y, rects[0].Pitch);
                        gMDRenderer.UnlockSurface(surfaces[1]);
                    }
                    gMDRenderer.UnlockSurface(surfaces[0]);
                }
                surfaces[1]->Release();
                surfaces[0]->Release();
            }
            oldTexture->Release();
        }
    }
}

// 0x004d9970 [inferred name], no PS2 counterpart. Set a texture record up for an image of this size: 0 if that is
// smaller than 4 texels. As many mip levels as wanted (0 = all) and possible; without the largest one when texture memory
// is short.
int cPS2Renderer::InitialiseTexture(cPS2Texture *texture, int width, int height, int mipLevels, int noSystemCopy,
                                    int bitsPerPixel, int cube)
{
    int halved = 0;
    if ((unsigned)width < 4 || (unsigned)height < 4)
        return 0;
    if (cube == 0) {
        if ((pCurObject->caps.TextureCaps & D3DPTEXTURECAPS_MIPMAP) == 0)
            mipLevels = 1;
    } else {
        if ((pCurObject->caps.TextureCaps & D3DPTEXTURECAPS_MIPCUBEMAP) == 0)
            mipLevels = 1;
    }
    int textureWidth = width;
    int textureHeight = height;
    ClampTextureSize(&textureWidth, &textureHeight, cube);
    if (mipLevels == 0)
        mipLevels = 100;
    mipLevels = min((unsigned)mipLevels, (unsigned)GetMipLevels(textureWidth, textureHeight));
    if ((GetVideoRAMScheme() >= 7 || field_4d8 >= 8) && (unsigned)mipLevels > 4) {
        textureWidth >>= 1;
        textureHeight >>= 1;
        mipLevels--;
        halved = 1;
    }
    texture->m_d3dTextures[0] = texture->m_d3dTextures[1] = 0;
    texture->m_width = textureWidth;
    texture->m_height = textureHeight;
    texture->m_i8e = 0;
    texture->m_bitsPerPixel = bitsPerPixel;
    texture->SetMipLevels(mipLevels);
    texture->m_bit2 = noSystemCopy;
    texture->m_bit3 = cube;
    texture->m_bit5 = halved;
    return 1;
}

// 0x004d9ae0. Bring a texture size to powers of two between 4 and the device limit (at most 1024), square
// when the device needs that.
void cPS2Renderer::ClampTextureSize(int *width, int *height, int)
{
    int limit = pCurObject->caps.MaxTextureHeight < 0x400 ? pCurObject->caps.MaxTextureHeight : 0x400;
    *width = *width > 4 ? *width : 4;
    *height = *height > 4 ? *height : 4;
    *width = Power2(*width < limit ? *width : limit);
    *height = Power2(*height < limit ? *height : limit);
    if (pCurObject->caps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
        *width = *height = *width > *height ? *width : *height;
}

// 0x004d9b70 [inferred name], no PS2 counterpart. Bring an image to 32 bits in place, from its last pixel to the first.
// Both pixel loops are assembler (owner OK 24.12.2026): retail stores their pointers and reads them back in front of each,
// which VC6 does for an assembler block only. OPEN: 112 of 114, the 16 bit case multiplies height by width.
void cPS2Renderer::PrepareBitmap(cTGABitmap &bitmap)
{
    switch (bitmap.GetBitsPerPixel()) {
    case 24: {
        int count = bitmap.GetRequiredMemory(1);
        unsigned char *src = (unsigned char *)bitmap.GetMipMapData() + count * 3 - 3;
        DWORD *dest = (DWORD *)bitmap.GetMipMapData() + count - 1;
        __asm {
            mov  esi, src
            mov  edi, dest
            mov  edx, count
        next24:
            mov  eax, [esi]
            sub  esi, 3
            or   eax, 0xff000000
            mov  [edi], eax
            sub  edi, 4
            dec  edx
            jnz  next24
        }
        break;
    }
    case 16: {
        int count = bitmap.GetRequiredMemory(1);
        short *src = (short *)bitmap.GetMipMapData() + count - 1;
        DWORD *dest = (DWORD *)bitmap.GetMipMapData() + count - 1;
        __asm {
            mov  esi, src
            mov  edi, dest
        next16:
            movsx eax, word ptr [esi]
            sub  esi, 2
            mov  ebx, eax
            mov  edx, eax
            shl  ebx, 9
            mov  ecx, eax
            shl  edx, 6
            and  ebx, 0xf80000
            shl  ecx, 3
            and  edx, 0xf800
            and  ecx, 0xf8
            or   ebx, edx
            or   ebx, ecx
            mov  ecx, eax
            not  ecx
            and  ecx, 0xff000000
            or   ebx, ecx
            mov  [edi], ebx
            sub  edi, 4
            dec  count
            jnz  next16
        }
        break;
    }
    }
    if (bitmap.bitsPerPixel != 8)
        bitmap.bitsPerPixel = 32;
}

// 0x004d9cb0 (slot 56).
int cPS2Renderer::UploadTexture(int texture, cTGABitmap &bitmap, eMapType, const char *)
{
    SetupTextureRedirection(texture, texture);
    cPS2Texture *tex = &resourcePool[texture];
    if (InitialiseTexture(tex, bitmap.m_width, bitmap.m_height, (unsigned char)bitmap.colorMapType, 0,
                          bitmap.bitsPerPixel, 0) == 0)
        return 0;
    tex->SelectFormat(bitmap, field_81c);
    int compressed;
    if (GetVideoRAMScheme() >= 5 || field_4d8 >= 6)
        compressed = bitmap.m_bit0ea;
    else
        compressed = bitmap.m_bit0e9;
    if (field_4d8 == 1 && GetVideoRAMScheme() <= 1)
        compressed = 0;
    if (CreateSystemTexture(tex, compressed) == 0) {
        tex->Remove();
        tex->m_inUse = 0;
        return 0;
    }
    if (field_c7ed4 == 1)
        CreateVideoTexture(tex);
    PrepareBitmap(bitmap);
    if (UploadMipLevels(tex, bitmap, 0) == 0)
        return 0;
    tex->UpdateVideoTexture();
    return 1;
}

// 0x004d9dc0 (slot 59). One face of a cube texture; the first face creates it, square.
int cPS2Renderer::UploadCubeTexture(int texture, cTGABitmap &bitmap, const char *, int face)
{
    cPS2Texture *tex;
    SetupTextureRedirection(texture, texture);
    if (face == 0) {
        tex = &resourcePool[texture];
        if (InitialiseTexture(tex, bitmap.m_width, bitmap.m_height, (unsigned char)bitmap.colorMapType, 0,
                              bitmap.bitsPerPixel, 1) == 0)
            return 0;
        if (tex->m_width > tex->m_height)
            tex->m_height = tex->m_width;
        if (tex->m_width < tex->m_height)
            tex->m_width = tex->m_height;
        tex->SelectFormat(bitmap, field_81c);
        int compressed;
        if (GetVideoRAMScheme() >= 5 || field_4d8 >= 6)
            compressed = bitmap.m_bit0ea;
        else
            compressed = bitmap.m_bit0e9;
        if (field_4d8 == 1 && GetVideoRAMScheme() <= 1)
            compressed = 0;
        if (CreateSystemTexture(tex, compressed) == 0) {
            tex->Remove();
            tex->m_inUse = 0;
            return 0;
        }
        if (field_c7ed4 == 1)
            CreateVideoTexture(tex);
    } else {
        tex = &resourcePool[texture];
    }
    PrepareBitmap(bitmap);
    if (UploadMipLevels(tex, bitmap, face) == 0)
        return 0;
    tex->UpdateVideoTexture();
    return 1;
}

// 0x004d9f20 (slot 53). An empty texture for the game to draw into.
int cPS2Renderer::CreateTexture(eBitmapType type, int texture, int width, int height, int mipLevels,
                                int &hasAlpha, int noSystemCopy)
{
    SetupTextureRedirection(texture, texture);
    cPS2Texture *tex = &resourcePool[texture];
    if (InitialiseTexture(tex, width, height, mipLevels, noSystemCopy, 0, 0) == 0)
        return 0;
    hasAlpha = 0;
    switch (type) {
    case 2:
        tex->m_format = 3;
        break;
    case 1:
        tex->m_format = 7;
        if (textureFormats[tex->m_format]->format == D3DFMT_A8R8G8B8)
            hasAlpha = 1;
        break;
    case 0:
        tex->m_format = 7;
        break;
    }
    if (CreateSystemTexture(tex, 0) == 0) {
        tex->Remove();
        tex->m_inUse = 0;
        return 0;
    }
    if (field_c7ed4 == 1)
        CreateVideoTexture(tex);
    return 1;
}

// 0x004da020 [inferred name]. Bring the video copy up to date, through a temporary in its own format when
// that differs from the system copy's.
void cPS2Texture::UpdateVideoTexture()
{
    if (m_d3dTextures[1] == 0 || m_bit2)
        return;
    if (m_bit3 == 1) {
        for (int i = 0; i < 6; i++)
            ((IDirect3DCubeTexture8 *)m_d3dTextures[0])->AddDirtyRect(gCubeFaces[i], 0);
    } else {
        ((IDirect3DTexture8 *)m_d3dTextures[0])->AddDirtyRect(0);
    }
    if (m_convertFormat == 1) {
        IDirect3DTexture8 *texture;
        IDirect3DSurface8 *surface;
        IDirect3DSurface8 *destination;
        IDirect3DSurface8 *source;
        D3DSURFACE_DESC desc;
        HRESULT result;
        ((IDirect3DTexture8 *)m_d3dTextures[1])->GetSurfaceLevel(0, &surface);
        surface->GetDesc(&desc);
        surface->Release();
        if (m_bit3 == 1)
            result = gMDRenderer.pDevice->CreateCubeTexture(m_width, m_mipLevels, 0, desc.Format, D3DPOOL_SYSTEMMEM,
                                                            (IDirect3DCubeTexture8 **)&texture);
        else
            result = gMDRenderer.pDevice->CreateTexture(m_width, m_height, m_mipLevels, 0, desc.Format,
                                                        D3DPOOL_SYSTEMMEM, &texture);
        if (result == D3D_OK) {
            for (int i = 0; i < m_mipLevels; i++) {
                ((IDirect3DTexture8 *)m_d3dTextures[0])->GetSurfaceLevel(i, &source);
                texture->GetSurfaceLevel(i, &destination);
                D3DXLoadSurfaceFromSurface(destination, 0, 0, source, 0, 0, D3DX_FILTER_NONE, 0);
                destination->Release();
                source->Release();
            }
            gMDRenderer.pDevice->UpdateTexture(texture, m_d3dTextures[1]);
            texture->Release();
        }
    } else {
        gMDRenderer.pDevice->UpdateTexture(m_d3dTextures[0], m_d3dTextures[1]);
    }
}

// cPS2Renderer::RemoveTexture(int)  (0x004da1e0, slot 57; PS2 0x35d950 frees VRAM instead). Release both D3D
// textures of a resource slot, as cube or plain textures by the slot's m_bit3.
void cPS2Renderer::RemoveTexture(int texture)
{
    if (texture != -1) {
        cPS2Texture &tex = resourcePool[texture];
        for (int i = 0; i < 2; i++) {
            if (tex.m_d3dTextures[i] != 0) {
                if (tex.m_bit3 == 1)
                    ((IDirect3DCubeTexture8 *)tex.m_d3dTextures[i])->Release();
                else
                    ((IDirect3DTexture8 *)tex.m_d3dTextures[i])->Release();
                tex.m_d3dTextures[i] = 0;
            }
        }
    }
}

// 0x004da240 [inferred name]. The entry of formatTable to use for a texture type: bits 0 and 1 of the type set the depth,
// bit 2 asks for alpha. `hasCompressed` = the type already has a DXT format, so the plain one is only used where that
// does not do, at full depth.
int cPS2Renderer::ChooseTextureFormat(int type, int compressed, int hasCompressed)
{
    DWord bestGreen = 0;
    int best = 0;
    DWord bestAlpha = 0;
    int depth = 32;
    int i, j;
    switch (type & 3) {
    case 0:
    case 1:
        depth = 16;
        break;
    case 2:
        depth = 24;
        break;
    case 3:
        depth = 32;
        break;
    }
    if (compressed == 0 && hasCompressed == 1) {
        depth = 32;
    } else {
        if (compressed == 1) {
            D3DFORMAT plainFormats[5] = { D3DFMT_DXT3, D3DFMT_DXT1, D3DFMT_DXT5, D3DFMT_DXT2, D3DFMT_DXT4 };
            D3DFORMAT alphaFormats[5] = { D3DFMT_DXT3, D3DFMT_DXT5, D3DFMT_DXT2, D3DFMT_DXT4, D3DFMT_DXT4 };
            D3DFORMAT *formats = (type & 4) ? alphaFormats : plainFormats;
            for (i = 0; i < 5; i++, formats++) {
                sTextureFormat *entry = formatTable;
                for (j = 0; j < formatCount; j++, entry++) {
                    if (entry->format == *formats) {
                        entry->compressed = 1;
                        return j;
                    }
                }
            }
        }
        if (hasCompressed == 0 && (GetVideoRAMScheme() >= 5 || field_4d8 >= 6)) {
            if (depth > 16)
                depth = 16;
        }
    }
    int bits;
    if (type & 4) {
        for (bits = depth; bits <= 32 && bestAlpha == 0; bits += 8) {
            sTextureFormat *entry = formatTable;
            for (j = 0; j < formatCount; j++, entry++) {
                if ((entry->pixels.alphaMask >> entry->pixels.alphaShift) > 0 &&
                    (entry->pixels.alphaMask >> entry->pixels.alphaShift) > bestAlpha &&
                    entry->pixels.bitsPerPixel <= bits &&
                    (entry->pixels.alphaMask >> entry->pixels.alphaShift) <= (entry->pixels.greenMask >> entry->pixels.greenShift)) {
                    bestAlpha = entry->pixels.alphaMask >> entry->pixels.alphaShift;
                    best = j;
                }
            }
        }
        if (bestAlpha != 0)
            return best;
    }
    for (bits = depth; bits <= 32 && bestGreen == 0; bits += 8) {
        sTextureFormat *entry = formatTable;
        for (j = 0; j < formatCount; j++, entry++) {
            if (entry->pixels.bitsPerPixel <= bits &&
                (entry->pixels.greenMask >> entry->pixels.greenShift) > bestGreen &&
                entry->pixels.alphaMask != 0 &&
                (GetChannelBits(entry->pixels.greenMask >> entry->pixels.greenShift) >= 8 ||
                 (entry->pixels.alphaMask >> entry->pixels.alphaShift) < 32)) {
                bestGreen = entry->pixels.greenMask >> entry->pixels.greenShift;
                best = j;
            }
        }
    }
    return best;
}

// 0x004da490 (slot 7). Lock the top level of the system copy.
int cPS2Texture::Lock(unsigned char *&pixels, cBGRA *, unsigned int &pitch)
{
    IDirect3DSurface8 *surface;
    D3DLOCKED_RECT rect;
    ((IDirect3DTexture8 *)m_d3dTextures[0])->GetSurfaceLevel(0, &surface);
    if (gMDRenderer.LockSurface(0, surface, &rect) == 0) {
        surface->Release();
        return 0;
    }
    pixels = (unsigned char *)rect.pBits;
    pitch = rect.Pitch;
    surface->Release();
    return 1;
}

// 0x004da500 (slot 8). Unlock and pass the change on to the video copy.
void cPS2Texture::Unlock(cBGRA *)
{
    IDirect3DSurface8 *surface;
    ((IDirect3DTexture8 *)m_d3dTextures[0])->GetSurfaceLevel(0, &surface);
    gMDRenderer.UnlockSurface(surface);
    surface->Release();
    UpdateVideoTexture();
}

// 0x004da540 (slot 9). Copy a bitmap into the top level.
void cPS2Texture::UploadBitmap(cBitmap &bitmap)
{
    IDirect3DSurface8 *surface;
    D3DLOCKED_RECT rect;
    int level = 0;
    sTextureFormat *format = gMDRenderer.textureFormats[m_format];
    ((IDirect3DTexture8 *)m_d3dTextures[0])->GetSurfaceLevel(0, &surface);
    if (m_bit5 == 1)
        level = 1;
    if (gMDRenderer.LockSurface(0, surface, &rect) == 1) {
        gMDRenderer.CopyBitmap(level, bitmap, format, rect);
        gMDRenderer.UnlockSurface(surface);
    }
    surface->Release();
    UpdateVideoTexture();
}

// 0x004da5e0 (slot 54). Make the .MIP file of an image: the image with its smaller copies behind it, as many as the
// .BIF file asks for (100 = all). The same goes into a .NOMIP file that says it holds one level only.
int cPS2Renderer::CreateMipMaps(const char *name, const char *extension, cTGABitmap &source)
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

// 0x004da9f0 [inferred name]. Mip-map settings from "<name>.BIF", or from "ALL FILES.BIF" of its directory.
int ReadBitmapInfo(const char *name, sBitmapInfo *info)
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

// 0x004dabe0. The first decimal number that follows `key` in `text`.
int FindNumberAfter(const char *text, const char *key, int *number)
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

// 0x004dac90 [inferred name], no PS2 counterpart. Work out one level of an image from the level above it: each texel is
// the average of four. An image with a palette gets the palette entry closest to the average.
int cPS2Renderer::CreateMipLevel(int level, cTGABitmap &bitmap)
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
                unsigned int c0 = *(unsigned int *)in;
                unsigned int c1 = *(unsigned int *)&in[3];
                unsigned int c2 = *(unsigned int *)&in[sourceWidth * 3];
                unsigned int c3 = *(unsigned int *)&in[sourceWidth * 3 + 3];
                unsigned int b0 = c0 & 0xff, g0 = (c0 >> 8) & 0xff, r0 = (c0 >> 16) & 0xff;
                unsigned int b1 = c1 & 0xff, g1 = (c1 >> 8) & 0xff, r1 = (c1 >> 16) & 0xff;
                unsigned int b2 = c2 & 0xff, g2 = (c2 >> 8) & 0xff, r2 = (c2 >> 16) & 0xff;
                unsigned int b3 = c3 & 0xff, g3 = (c3 >> 8) & 0xff, r3 = (c3 >> 16) & 0xff;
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

// 0x004db5c0 [inferred name]. The entry of a 256-colour palette closest to a colour, among those that are as opaque.
unsigned char cPS2Renderer::FindNearestColour(const cBGRA *palette, cBGRA colour)
{
    unsigned int best = 0xffffffff;
    int nearest;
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

// cPS2Renderer::SetupTextureRedirection  (0x004db900, slot 71; PS2 name) -- store `to` into the
// per-stage texture pool at this+0x22cdc (stride 4, indexed by `from`).
void cPS2Renderer::SetupTextureRedirection(int from, int to)
{
    stageTexPool[from + 1] = to;
}

// 0x004db920. The format follows the bitmap depth; cards under 100 MB get at most 16 bits.
void cPS2Texture::SelectFormat(cTGABitmap &bitmap, int videoMemory)
{
    int depth = bitmap.bitsPerPixel;
    switch (depth) {
    default:
        m_format = 3;
        break;
    case 24:
        m_format = 2;
        break;
    case 16:
        m_format = 1;
        break;
    case 8:
        m_format = 0;
        break;
    }
    if (videoMemory < 0x6400000 && m_format > 1)
        m_format = 1;
    if (bitmap.m_bit0eb)
        m_format |= 4;
}

// 0x004db9c0. Release everything in video memory: the video textures, the hardware vertex and index
// buffers and the three dynamic vertex buffers.
void cPS2Renderer::ReleaseDeviceResources()
{
    int i;
    for (i = 0; i < 800; ++i) {
        if (resourcePool[i].m_inUse)
            resourcePool[i].ReleaseVideoTexture();
    }
    for (i = 0; i < 128; ++i) {
        if (vertexStorage[i].allocated)
            vertexStorage[i].ReleaseHardwareBuffer();
    }
    for (i = 0; i < 5000; ++i) {
        if (indexBuffers[i].m_allocated) {
            indexBuffers[i].ReleaseHardwareBuffer();
            indexBuffers[i].m_directAccessEnabled = 0;
        }
    }
    for (i = 0; i < 5000; ++i)
        vertexBuffers[i].m_bit1 = 0;
    if (terrainVB0 != 0) {
        terrainVB0->Release();
        terrainVB0 = 0;
    }
    if (terrainVB1 != 0) {
        terrainVB1->Release();
        terrainVB1 = 0;
    }
    if (particleVB != 0) {
        particleVB->Release();
        particleVB = 0;
    }
}

// cPS2Renderer::SetLoadingState(eRendererLoadingState)  (OG 0x004dbab0, 0x121 bytes, slot 2; PS2 0x00224870). 0 = a
// level is about to load, 1 = draw while it loads, 2 = it is loaded: put everything into video memory, giving up detail
// until it fits.
int cPS2Renderer::SetLoadingState(int state)
{
    if (field_c7ed4 == 0) {
        switch (state) {
        case 0:
            ReleaseDeviceResources();
            field_c7ecc = 1;
            resourcesReady = 0;
            break;
        case 1:
            field_c7ecc = 1;
            resourcesReady = 1;
            break;
        case 2:
            if (resourcesReady == 1)
                ReleaseDeviceResources();
            CopyDefaultSkyBox();
            CreateDynamicBuffers();
            while (!CreateDeviceResources()) {
                ReleaseDeviceResources();
                if (DegradeVideoRAMScheme() == 1) {
                    if (pDevice->TestCooperativeLevel() == D3DERR_DEVICELOST)
                        return 1;
                    pDevice->Reset(&presentParameters);
                    pDevice->TestCooperativeLevel();
                    RestoreLights();
                    FlushRenderStates();
                }
                if (GetVideoRAMScheme() == 8)
                    return 0;
                CreateDynamicBuffers();
            }
            resourcesReady = 1;
            field_c7ecc = 0;
            break;
        }
    }
    return 1;
}

// 0x004dbbe0 [inferred name]. Copy the environment map of the level into the textures that stand for the default sky
// box: all six sides into a cube map, the texture m_envMapFlag names into a flat one.
void cPS2Renderer::CopyDefaultSkyBox()
{
    IDirect3DSurface8 *to;
    IDirect3DSurface8 *from;
    D3DLOCKED_RECT rects[2];   // source, destination
    D3DSURFACE_DESC fromDesc;
    D3DSURFACE_DESC toDesc;
    if (field_4dc == 1) {
        cPS2Texture *texture = resourcePool;
        for (int i = 0; i < 800; i++, texture++) {
            if (texture->IsInUse() && texture->UsesDefaultSkyBox()) {
                cPS2Texture *source;
                if (texture->m_bit3 == 1) {
                    source = &resourcePool[m_envMapTextures[0]];
                } else {
                    if (m_envMapFlag == -1)
                        continue;
                    source = &resourcePool[m_envMapFlag];
                }
                if (source->m_format != texture->m_format) {
                    int inVideoMemory = texture->m_d3dTextures[1] != 0;
                    for (int j = 0; j < 2; j++)
                        texture->ReleaseTexture(j);
                    unsigned short format = source->m_format;
                    texture->m_format = format;
                    CreateSystemTexture(texture, 1);
                    if (inVideoMemory)
                        CreateVideoTexture(texture);
                }
                // The levels of the source that are larger than the texture.
                int firstLevel = 0;
                int width = source->m_width;
                while (width != texture->m_width) {
                    width >>= 1;
                    firstLevel++;
                }
                int level;
                if (texture->m_bit3 == 1) {
                    for (int face = 0; face < 6; face++) {
                        source = &resourcePool[m_envMapTextures[face]];
                        for (level = 0; level < texture->m_mipLevels; level++) {
                            ((IDirect3DTexture8 *)source->m_d3dTextures[0])->GetSurfaceLevel(firstLevel + level, &from);
                            ((IDirect3DCubeTexture8 *)texture->m_d3dTextures[0])->GetCubeMapSurface(GetCubeFace(face), level, &to);
                            LockSurface(0, from, &rects[0]);
                            LockSurface(0, to, &rects[1]);
                            GetSurfaceDescription(&fromDesc, from);
                            GetSurfaceDescription(&toDesc, to);
                            if (fromDesc.Size == toDesc.Size)
                                fmemcpy(rects[1].pBits, rects[0].pBits, fromDesc.Size);
                            UnlockSurface(to);
                            UnlockSurface(from);
                            to->Release();
                            from->Release();
                        }
                    }
                } else {
                    source = &resourcePool[m_envMapFlag];
                    for (level = 0; level < texture->m_mipLevels; level++) {
                        ((IDirect3DTexture8 *)source->m_d3dTextures[0])->GetSurfaceLevel(firstLevel + level, &from);
                        ((IDirect3DTexture8 *)texture->m_d3dTextures[0])->GetSurfaceLevel(level, &to);
                        LockSurface(0, from, &rects[0]);
                        LockSurface(0, to, &rects[1]);
                        GetSurfaceDescription(&fromDesc, from);
                        GetSurfaceDescription(&toDesc, to);
                        if (fromDesc.Size == toDesc.Size)
                            fmemcpy(rects[1].pBits, rects[0].pBits, fromDesc.Size);
                        UnlockSurface(to);
                        UnlockSurface(from);
                        to->Release();
                        from->Release();
                    }
                }
                if (texture->m_d3dTextures[1] != 0)
                    texture->UpdateVideoTexture();
            }
        }
    }
}

// 0x004dbfb0 [inferred name], no PS2 counterpart. Release one of the two D3D textures, as a cube or a plain one.
void cPS2Texture::ReleaseTexture(int index)
{
    if (m_d3dTextures[index] != 0) {
        if (m_bit3 == 1)
            ((IDirect3DCubeTexture8 *)m_d3dTextures[index])->Release();
        else
            ((IDirect3DTexture8 *)m_d3dTextures[index])->Release();
        m_d3dTextures[index] = 0;
    }
}

// FUN_004dc210 [inferred -- PC-only DX8 caps query, no PS2 twin] -- ask Direct3D whether `fmt` is a
// usable texture format on the current adapter/display mode (IDirect3D8::CheckDeviceFormat, slot 10:
// D3DRTYPE_TEXTURE, Usage 0). Returns the SUCCEEDED() idiom (neg;sbb;inc).
int cPS2Renderer::IsTextureFormatSupported(DWord fmt)
{
    return pD3D->CheckDeviceFormat(pCurObject->adapter, D3DDEVTYPE_HAL, displayMode.Format, 0,
                                   D3DRTYPE_TEXTURE, (D3DFORMAT)fmt) == 0;
}

// 0x004dc000 [inferred name], the counterpart of ReleaseDeviceResources. Make everything in video memory again, the
// objects that change most first: render targets and bit 0 textures, dynamic vertex storage, modifiable index buffers, then
// the rest. 0 as soon as one does not fit. OPEN: the OG counts the buffers of the first two groups (0x004dc09c, 0x004dc0e8)
// and VC6 only keeps such a count when something reads it; what read it is not known, see journal `device-resource-counts`.
int cPS2Renderer::CreateDeviceResources()
{
    int i;
    int numVertexStorage = 0;
    int numIndexBuffers = 0;
    for (i = 0; i < 800; i++) {
        if (resourcePool[i].m_inUse) {
            if (resourcePool[i].m_bit2 == 1) {
                if (CreateVideoTexture(&resourcePool[i]) == 0)
                    return 0;
            } else if (resourcePool[i].m_bit0 == 1) {
                if (CreateVideoTexture(&resourcePool[i]) == 0)
                    return 0;
                resourcePool[i].UpdateVideoTexture();
            }
        }
    }
    for (i = 0; i < 128; i++) {
        if (vertexStorage[i].allocated && vertexStorage[i].dynamic == 1) {
            if (vertexStorage[i].CreateHardwareBuffer() == 0)
                return 0;
            vertexStorage[i].Upload();
            numVertexStorage++;
        }
    }
    for (i = 0; i < 5000; i++) {
        if (indexBuffers[i].m_allocated && indexBuffers[i].m_modifiable == 1) {
            if (indexBuffers[i].CreateHardwareBuffer() == 0)
                return 0;
            indexBuffers[i].Upload();
            indexBuffers[i].m_directAccessEnabled = indexBuffers[i].m_directAccess;
            numIndexBuffers++;
        }
    }
    for (i = 0; i < 800; i++) {
        if (resourcePool[i].m_inUse && resourcePool[i].m_bit2 == 0 && resourcePool[i].m_bit0 == 0) {
            if (CreateVideoTexture(&resourcePool[i]) == 0)
                return 0;
            resourcePool[i].UpdateVideoTexture();
        }
    }
    for (i = 0; i < 128; i++) {
        if (vertexStorage[i].allocated && vertexStorage[i].dynamic == 0) {
            if (vertexStorage[i].CreateHardwareBuffer() == 0)
                return 0;
            vertexStorage[i].Upload();
        }
    }
    for (i = 0; i < 5000; i++) {
        if (indexBuffers[i].m_allocated && indexBuffers[i].m_modifiable == 0) {
            if (indexBuffers[i].CreateHardwareBuffer() == 0)
                return 0;
            indexBuffers[i].Upload();
            indexBuffers[i].m_directAccessEnabled = indexBuffers[i].m_directAccess;
        }
    }
    for (i = 0; i < 125; i++)
        GetMaterial(i);
    for (i = 0; i < 5000; i++)
        vertexBuffers[i].m_bit1 = vertexBuffers[i].m_bit0;
    return 1;
}

// cRenderer::DegradeVideoRAMScheme()  (OG 0x004dc250, slot 99; the PS2 body 0x00207440 only returns 0) -- the textures did
// not fit: take the next measure that frees video memory. First anti-aliasing goes, then the third buffer, then the
// larger texture formats, then a lower resolution, and at last every texture loses its largest level.
// Returns 1 when the device has to be reset for it.
int cPS2Renderer::DegradeVideoRAMScheme()
{
    int i;
    switch (field_7ec) {
    case VIDEO_RAM_SCHEME_FULL:
        field_7ec = VIDEO_RAM_SCHEME_1;
    case VIDEO_RAM_SCHEME_1:
        field_7ec = VIDEO_RAM_SCHEME_NO_ANTIALIASING;
    case VIDEO_RAM_SCHEME_NO_ANTIALIASING:
        if (presentParameters.MultiSampleType != D3DMULTISAMPLE_NONE) {
            presentParameters.MultiSampleType = D3DMULTISAMPLE_NONE;
            return 1;
        }
        field_7ec = VIDEO_RAM_SCHEME_ONE_BACK_BUFFER;
    case VIDEO_RAM_SCHEME_ONE_BACK_BUFFER:
        if (presentParameters.BackBufferCount > 1) {
            presentParameters.BackBufferCount = 1;
            return 1;
        }
        field_7ec = VIDEO_RAM_SCHEME_4;
    case VIDEO_RAM_SCHEME_4:
        field_7ec = VIDEO_RAM_SCHEME_SMALL_FORMATS;
        for (i = 0; i < 8; i++) {
            compressedFormats[i] = &formatTable[ChooseTextureFormat(i, 1, 0)];
            textureFormats[i] = &formatTable[ChooseTextureFormat(i, 0, compressedFormats[i]->compressed)];
        }
        return 0;
    case VIDEO_RAM_SCHEME_SMALL_FORMATS:
        field_7ec = VIDEO_RAM_SCHEME_LOW_RESOLUTION;
    case VIDEO_RAM_SCHEME_LOW_RESOLUTION:
        if (g_screenSize->fullScreen == 1) {
            int bitDepth = field_808;
            int refreshRate = displayMode.RefreshRate;
            int width = displayMode.Width - 1;
            int height = displayMode.Height - 1;
            if (width > 640 && height > 480) {
                while (refreshRate != -1) {
                    if (FindDisplayMode(&width, &height, &bitDepth, &refreshRate) == 1) {
                        presentParameters.BackBufferWidth = displayMode.Width;
                        presentParameters.BackBufferHeight = displayMode.Height;
                        presentParameters.BackBufferFormat = displayMode.Format;
                        ChooseDepthFormat();
                        SetScreenMode(g_screenSize, displayMode.Width, displayMode.Height, field_808, g_screenSize->fullScreen);
                        SetViewport(defaultViewport, cRect(0, 0, displayMode.Width, displayMode.Height));
                        return 1;
                    }
                    if (refreshRate == 0)
                        refreshRate = -1;
                    else if (refreshRate > 0)
                        refreshRate = 0;
                }
            }
        }
        field_7ec = VIDEO_RAM_SCHEME_HALF_TEXTURES;
        for (i = 0; i < 800; i++) {
            if (resourcePool[i].m_inUse)
                resourcePool[i].HalveSize();
        }
        return 0;
    case VIDEO_RAM_SCHEME_HALF_TEXTURES:
        field_7ec = VIDEO_RAM_SCHEME_FAILED;
    }
    return 0;
}

// cPS2Renderer::UseHighResolutionTextures  (0x004dc4c0, slot 94; PS2 name).
// Reports whether high-resolution textures may be used: true only when video RAM (field_81c) is at
// least 0x9600000 (150 MB), a detail/scheme level (field_4d8) is <= 3, a virtual capability query
// (own vtable slot 97) reports <= 0, and field_814 is at least 0x1000000 (16 M).
int cPS2Renderer::UseHighResolutionTextures()
{
    if (field_81c < 0x9600000)
        return 0;
    if (field_4d8 >= 4)
        return 0;
    if (GetVideoRAMScheme() > 0)
        return 0;
    return field_814 >= 0x1000000;
}

// 0x004dc510 (slot 98).
void cPS2Renderer::SetVideoRAMScheme(eVideoRAMScheme scheme)
{
    field_7ec = scheme;
    for (int i = 0; i < 8; ++i) {
        compressedFormats[i] = &formatTable[ChooseTextureFormat(i, 1, 0)];
        textureFormats[i] = &formatTable[ChooseTextureFormat(i, 0, compressedFormats[i]->compressed)];
    }
}
