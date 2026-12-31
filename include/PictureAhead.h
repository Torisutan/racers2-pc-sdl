#ifndef LR2_PICTUREAHEAD_H
#define LR2_PICTUREAHEAD_H

// Port: pictures ahead of the last step (SubFrame.h). After each step it is noted where every object that moves is expected after the next one, if it goes on
// as it did in this one. Between two steps an object goes from the place expected before to the new one: without a jump, however wrong the first was. The
// objects themselves know nothing of it, so the race stays the same.
#include "Maths.h"

struct cObject;

struct sExpectedPlace {
    Vector     position, lastPosition;      // after the next step; the same as expected one step earlier
    Quaternion facing, lastFacing;
    Vector     move;                        // in the last step
};
// From where it was after the step before and after this one. `isNew`: nothing is known of earlier ones.
void FindExpectedPlace(sExpectedPlace &place, const Vector &before, const Vector &now, const Quaternion &facingBefore, const Quaternion &facingNow, bool isNew);

void PictureAhead_Step(unsigned int step);              // after each step
void PictureAhead_Use(bool isUsed);                     // for the picture that comes now
const sExpectedPlace *PictureAhead_Find(const cObject *object);     // 0 = it stands still or is not known

#endif // LR2_PICTUREAHEAD_H
