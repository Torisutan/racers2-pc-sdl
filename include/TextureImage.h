#ifndef LR2_TEXTUREIMAGE_H
#define LR2_TEXTUREIMAGE_H

// The images of the game as every graphics card can read them: four bytes for each pixel, red, green, blue, alpha, the top row first.
// Port only; what cPS2Renderer::PrepareBitmap and CopyBitmap do, for renderers that have no formats of their own to choose from.
struct cBitmap;

// The number of smaller pictures to use, the full size included: as many as the image has, but none with a side below 4 pixels.
int TextureLevels(const cBitmap &bitmap);

// Writes width * height pixels to `out`. They come from the picture in the image that has this size, else from the last one that is at least
// as large, each pixel from the nearest one.
void ReadTextureImage(const cBitmap &bitmap, int width, int height, unsigned char *out);

#endif // LR2_TEXTUREIMAGE_H
