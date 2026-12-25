// bone.cpp
#include "Bone.h"
#include "Skeleton.h"   // cSkeleton (CalcBonePos)
#include "MathsConstants.h"

// PAL 0x0021f3e0. On PC the skeleton array constructor calls the same empty
// constructor as cStaticOverlayManager (0x00460680).
cBone::cBone()
{
}

void sInitBone::Read(cFileReader &file)
{
    index = file.Short();
    parentIndex = file.Short();
    rotation.x = file.Float();
    rotation.y = file.Float();
    rotation.z = file.Float();
    rotation.w = file.Float();
    position.x = file.Float();
    position.y = file.Float();
    position.z = file.Float();
}

// 0x004f60f0, PAL 0x0021f3f0. The whole skeleton shares one array of bones.
void cBone::Initialise(sInitBone *init, cSkeleton *owner)
{
    skeleton = owner;
    index = init->index;
    parentIndex = init->parentIndex;
    if (parentIndex >= 0)
        parent = this - index + parentIndex;
    else
        parent = 0;
    localPosition = init->position;
    localRotation = init->rotation;
    Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    rot = identity;
}

// cBone::CalcBonePos()  (OG 0x004f61a0, 0x14b bytes) -- this bone's rotation and position from its parent's, or
// for a root bone from the skeleton's own.
void cBone::CalcBonePos()
{
    if (parentIndex >= 0)
        rot = parent->rot;
    else
        rot = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    rot *= localRotation;

    Vector offset = localPosition;
    Matrix turn;
    if (parentIndex >= 0) {
        turn = parent->rot;
        offset *= turn;
        offset += parent->pos;
    } else {
        offset.x += skeleton->m_rootPos.x;
        offset.y += skeleton->m_rootPos.y;
        offset.z += skeleton->m_rootPos.z;
        turn = *skeleton->GetQuaternion();
        offset *= turn;
    }
    pos = offset;
}
