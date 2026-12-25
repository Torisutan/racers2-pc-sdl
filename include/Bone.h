#ifndef LR2_BONE_H
#define LR2_BONE_H
#include "LayoutCheck.h"

#include "Maths.h"
#include "FileData.h"

struct cSkeleton;

// Bone records in the skeleton file. Member names are [inferred].
struct sInitBone {
    short index;
    short parentIndex;
    Quaternion rotation;
    Vector position;

    void Read(cFileReader &file);
};

struct cBone {
    cSkeleton *skeleton;
    cBone *parent;
    int index;
    int parentIndex;
    Vector localPosition;
    Quaternion localRotation;
    Quaternion rot;             // +0x2c, composed with the parent's rotation
    Vector pos;                 // +0x3c, used by the skinning pass

    cBone();                                         // PC folded at 0x00460680
    void Initialise(sInitBone *init, cSkeleton *owner); // 0x004f60f0
    void CalcBonePos();                              // 0x004f61a0
};

LR2_CHECK(sizeof(sInitBone) == 0x20);
LR2_CHECK(sizeof(cBone) == 0x48);

#endif // LR2_BONE_H
