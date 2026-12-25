// Sound Engine External.cpp (LR2.MAP): what the sound engine asks of the game's objects. Its .obj is
// 0x004f1180..0x004f12fc. The functions stand in the order of the PS2 file; the PC build has no ObjectIsMobile and no
// ObjectGetDirectionVector.
#include "SoundInterface.h"
#include "Application.h"        // cApplication::GetPhysicsFPS
#include "Object.h"             // a sound's owner is a cObject
#include "MobilePhysics.h"
#include "ReverbArea.h"         // cObject::GetcObject
#include "MathsConstants.h"     // TWOPI: this compiland's copy is 0x006e4804

// OG 0x004f11a0
cObject *cSoundInterface::ObjectGetFromName(String24 name)
{
    return cObject::GetcObject(name, 1, 0);
}

// OG 0x004f11c0
int cSoundInterface::ObjectHasPhysics(void *owner)
{
    if (owner == 0)
        return 0;
    return ((cObject *)owner)->m_physics != 0;
}

// OG 0x004f11e0
void cSoundInterface::ObjectGetPositionVector(void *owner, Vector *position)
{
    if (ObjectHasPhysics(owner)) {
        Vector place = *((cObject *)owner)->m_physics->GetPosition();
        position->x = place.x;
        position->y = place.y;
        position->z = place.z;
    } else {
        position->x = 0.0f;
        position->y = 0.0f;
        position->z = 0.0f;
    }
}

// OG 0x004f1240
void cSoundInterface::ObjectGetVelocityVector(void *owner, Vector *velocity)
{
    if (owner)
        *velocity = ((cMobilePhysics *)((cObject *)owner)->m_physics)->m_vel;
}

// OG 0x004f1270
void cSoundInterface::ObjectGetOrientMat(void *owner, Vector *right, Vector *up, Vector *front)
{
    if (owner) {
        Matrix rotation = *((cObject *)owner)->m_physics->GetRotationMat();
        float x = rotation.m[0], y = rotation.m[3], z = rotation.m[6];
        right->x = x;
        right->y = y;
        right->z = z;
        x = rotation.m[1], y = rotation.m[4], z = rotation.m[7];
        up->x = x;
        up->y = y;
        up->z = z;
        x = rotation.m[2], y = rotation.m[5], z = rotation.m[8];
        front->x = x;
        front->y = y;
        front->z = z;
    }
}

// OG 0x004f12e0
float cSoundInterface::GetSecondsPerFrame()
{
    return 1.0f / (float)cApplication::GetApp()->GetPhysicsFPS();
}
