#ifndef LR2_SUBFRAME_H
#define LR2_SUBFRAME_H

// port: pictures between two steps of the game. What moves evenly is drawn where it was a part of a step ago; the state itself stays
// as the step left it.

#include "Maths.h"
#include "MobilePhysics.h"      // cAtomPhysics::PhysicsDeltaTime

// How far back the picture is from the last step: 0 = the step itself, 1 = the one before. Set before each picture.
extern float gSubFrame;
// With OPTION_LESS_LAG the pictures run ahead: what moves through the world goes from where it was expected after the step before to where it is expected
// after the next one, so that a key is seen a step earlier. This is gSubFrame for whatever belongs to such an object but has a place of its own in the
// world: 0 to -1 then. What is relative to an object, like its wheels, stays with gSubFrame.
extern float gWorldSubFrame;
// The number of the last step.
extern unsigned gStepNumber;

// A value that grows by `perStep` with each step, `perSecond` with each second.
inline float InSubFrame(float now, float perStep) { return now - perStep * gSubFrame; }
inline float InSubFramePerSecond(float now, float perSecond) { return InSubFrame(now, perSecond * cAtomPhysics::PhysicsDeltaTime); }

inline Vector InSubFrame(const Vector &now, const Vector &perStep)
{
    return Vector(InSubFrame(now.x, perStep.x), InSubFrame(now.y, perStep.y), InSubFrame(now.z, perStep.z));
}

#endif // LR2_SUBFRAME_H
