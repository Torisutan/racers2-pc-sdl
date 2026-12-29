#ifndef LR2_SCREENRAYS_H
#define LR2_SCREENRAYS_H
#include "DrawValues.h"

// Where in the world something is that a camera sees, from its place on the picture and its depth. Port only.
struct sScreenRays {
    // For x and y from -1 to 1 (left, top to right, bottom) and the depth d: (middle + x * right + y * down) / (nearness[0] * d + nearness[1]),
    // counted from the camera. Below the line is the nearness: 1 / how far in front of the camera, times something.
    float middle[3], right[3], down[3], nearness[2];
};
// `toPicture`: from the world, for vectors that stand on its left. 0 = it is no camera from which things get smaller with the distance.
int FindScreenRays(const sMatrix4 &toPicture, sScreenRays &rays);

#endif // LR2_SCREENRAYS_H
