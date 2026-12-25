// TextureStage.h -- the function that fills one texture stage, 0x004b5fd0; cAIQuad::MakeModel 0x004b5a60 and cSpline::MakeModel
// 0x004d2670 call it. All names here are [inferred]; LR2.MAP has none for it. It is a member of cTextureBlend: the declaration
// moves to TextureBlends.h together with the enum types that LR2.MAP names and the headers still lack.

#ifndef LR2_TEXTURESTAGE_H
#define LR2_TEXTURESTAGE_H

#include "TextureBlends.h"

struct cTextureStage : cTextureBlend {
    void Set(int mapType, int texture, int b6, int b7);   // 0x004b5fd0
};

#endif // LR2_TEXTURESTAGE_H
