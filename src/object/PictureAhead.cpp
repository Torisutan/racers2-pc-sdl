// PictureAhead.cpp -- see PictureAhead.h. Not in the original.
#include "PictureAhead.h"
#include "MobilePhysics.h"
#include "Object.h"
#include "ObjectList.h"
#include "SystemVector.h"
#include <functional>
#include <unordered_map>

// If the movement of an object changes by more than this from one step to the next, in the units of the world, or if it turns by more, as the difference of two
// quaternions, it has hit something or was put somewhere else: then it is not expected to go on like that.
static const float SURPRISE = 0.5f, SURPRISING_TURN = 0.15f;

struct sObjectAhead {
    sExpectedPlace place;
    unsigned int   step = 0;
    bool           isKnown = false;
};
typedef std::unordered_map<const cObject *, sObjectAhead, std::hash<const cObject *>, std::equal_to<const cObject *>,
                           cSystemMemory<std::pair<const cObject *const, sObjectAhead>>> cObjectsAhead;
static cObjectsAhead sObjects;
static unsigned int  sStep;
static bool          sIsUsed;

static float Square(float x, float y, float z, float w) { return x * x + y * y + z * z + w * w; }

void FindExpectedPlace(sExpectedPlace &place, const Vector &before, const Vector &now, const Quaternion &facingBefore, const Quaternion &facingNow, bool isNew)
{
    const float sign = Square(facingNow.x + facingBefore.x, facingNow.y + facingBefore.y, facingNow.z + facingBefore.z, facingNow.w + facingBefore.w) < 2.0f ? -1.0f : 1.0f;
    const Vector move(now.x - before.x, now.y - before.y, now.z - before.z);
    const Quaternion turn(Vector(facingNow.x * sign - facingBefore.x, facingNow.y * sign - facingBefore.y, facingNow.z * sign - facingBefore.z),
                          facingNow.w * sign - facingBefore.w);
    const bool goesOn = !isNew && Square(move.x - place.move.x, move.y - place.move.y, move.z - place.move.z, 0.0f) < SURPRISE * SURPRISE;
    const bool turnsOn = !isNew && Square(turn.x, turn.y, turn.z, turn.w) < SURPRISING_TURN * SURPRISING_TURN;
    place.lastPosition = isNew ? now : place.position;
    place.lastFacing = isNew ? facingNow : place.facing;
    place.position = now;
    place.facing = facingNow;
    if (goesOn)
        place.position.LinearInterpolation(before, now, -1.0f);
    if (turnsOn)
        place.facing.LinearInterpolatation(facingBefore, facingNow, -1.0f);
    place.move = move;
}

void PictureAhead_Step(unsigned int step)
{
    static const unsigned int FORGET = 256;     // steps
    if (cObjectList::PhysicalAndCollidablesValid != 1)
        cObjectList::GetpObjList()->ValidatePhysicalAndCollidables();
    sStep = step;
    for (unsigned int i = 0; i < cObjectList::NumPhysicalObjects; i++) {
        const cObject *const object = cObjectList::MainpPhysicalList[i];
        cAtomPhysics *const physics = object->m_physics;
        Vector before;
        Quaternion facingBefore;
        if (physics == 0 || (object->m_State.sleepRender | object->m_State.editorSleepAll) || !physics->GetOldPQ(before, facingBefore))
            continue;
        sObjectAhead &ahead = sObjects[object];         // a new one is all 0
        const bool isNew = !ahead.isKnown || ahead.step + 1 != step || object->m_State.flag25;
        FindExpectedPlace(ahead.place, before, *physics->GetPosition(), facingBefore, *physics->GetQuaternion(), isNew);
        ahead.step = step;
        ahead.isKnown = true;
    }
    if (step % FORGET != 0)
        return;
    for (cObjectsAhead::iterator i = sObjects.begin(); i != sObjects.end();) {
        if (i->second.step != step)
            i = sObjects.erase(i);
        else
            ++i;
    }
}

void PictureAhead_Use(bool isUsed) { sIsUsed = isUsed; }

const sExpectedPlace *PictureAhead_Find(const cObject *object)
{
    if (!sIsUsed)
        return 0;
    const cObjectsAhead::const_iterator found = sObjects.find(object);
    return found != sObjects.end() && found->second.step == sStep ? &found->second.place : 0;
}
