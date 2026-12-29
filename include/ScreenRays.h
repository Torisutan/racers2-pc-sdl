#ifndef LR2_SCREENRAYS_H
#define LR2_SCREENRAYS_H
#include "Camera.h"
#include "DrawValues.h"

// Where in the world something is that a camera sees, from its place on the picture and its depth. Port only.
struct sScreenRays {
    // For x and y from -1 to 1 (left, top to right, bottom) and the depth d: (middle + x * right + y * down) / (nearness[0] * d + nearness[1]),
    // counted from the camera. Below the line is the nearness: 1 / how far in front of the camera, times something.
    float middle[3], right[3], down[3], nearness[2];
};
// `toPicture`: from the world, for vectors that stand on its left. 0 = it is no camera from which things get smaller with the distance.
int FindScreenRays(const sMatrix4 &toPicture, sScreenRays &rays);

// How a camera has moved from one picture to the next (movement.glsl).
struct sScreenMovement {
    float toPicture[4][4];      // that of the last picture
    float toBefore[4][4];       // from x, y, depth - 1 and 1 on this picture to x, y, z and w on the last one
    float sky[3][3];            // from x, y and 1 to x, y and w there, for what is endlessly far away
};
// 0 = this camera cannot do that, see FindScreenRays
int FindScreenMovement(const sMatrix4 &toPicture, const sMatrix4 &before, sScreenMovement &movement);

// An area of the picture on the screen where the world is drawn with fewer pixels: `part` of them each way, 1 = all. Neighbours stay neighbours.
cRect GetDrawnArea(const cRect &area, float part);
// Places in a pixel that are spread well (Halton, with 2 and 3), from -0.5 to 0.5: the first, second and so on
void FindPixelPlace(unsigned number, float (&place)[2]);

#endif // LR2_SCREENRAYS_H
