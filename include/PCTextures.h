#ifndef LR2_PCTEXTURES_H
#define LR2_PCTEXTURES_H

// PCTextures.cpp -- globals and free functions of the renderer's texture file. Needs <d3d8.h>.

int  ReadBitmapInfo(const char *name, struct sBitmapInfo *info);  // 0x004da9f0 [inferred]
int  FindNumberAfter(const char *text, const char *key, int *number); // 0x004dabe0 [inferred]
extern HRESULT gTextureResult; // 0x0067bb6c [inferred] result of the last texture creation
extern D3DCUBEMAP_FACES gCubeFaces[6];    // 0x0054acdc [inferred] D3DCUBEMAP_FACE_POSITIVE_X .. NEGATIVE_Z

#endif // LR2_PCTEXTURES_H
