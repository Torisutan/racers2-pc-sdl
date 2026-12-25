// Platform Specific Accelerator.cpp -- the accelerator singleton (PC reconstruction).
// PS2 oracle compiland: Platform Specific Accelerator.cpp.

#include "ObjectAt.h"
#include "PlatformSpecificAccelerator.h"
#include "Bone.h"
#include "Models.h"
#include "RenderGroup.h"
#include "Skeleton.h"
#include "SkinProcess.h"
#include "VertexBuffer.h"
#include "MathsConstants.h"

// GetPlatformSpecificAccelerator()  (OG 0x004f5d60, 0x33 bytes; PS2 0x0031aa60) -- the lazily built
// function-local static (guard byte 0x006e4e80, object 0x006e4e88, atexit dtor 0x004f5dc0).
cPlatformSpecificAccelerator *GetPlatformSpecificAccelerator()
{
    static cPCPlatformSpecificAccelerator accelerator;
    return &accelerator;
}

// A position in the space of a bone to that of the skeleton.
static inline Vector ToSkeletonSpace(const Vector &p, const Matrix &rot, const Vector &trans)
{
    const float *m = rot.m;
    return Vector(p.x * m[0] + p.y * m[1] + p.z * m[2] + trans.x,
                  p.x * m[3] + p.y * m[4] + p.z * m[5] + trans.y,
                  p.x * m[6] + p.y * m[7] + p.z * m[8] + trans.z);
}

// cPCPlatformSpecificAccelerator::SkeletalPreRender(cRenderSkin *)  (OG 0x004f5dd0; PS2 twin of the PS2 subclass) --
// cRenderSkin::ProcessBlendVertices and UpdateModel in one. In the original the two inner loops are inline assembly; the
// order of the additions here is that of the assembly.
int cPCPlatformSpecificAccelerator::SkeletalPreRender(cRenderSkin *skin)
{
    Matrix rots[64];
    Vector trans[64];
    float weightScale = 1.0f / 256.0f;

    if (skin->dirty == 0)
        return 1;

    skin->dirty = 0;

    int n;
    cBone *bone = skin->skel->m_animBuf;
    Matrix *r = rots;
    Vector *t = trans;
    for (n = skin->skel->m_animBufSize; n > 0; n--) {
        *r = bone->rot;
        *t = bone->pos;
        bone++;
        r++;
        t++;
    }

    sBlendVertex *vertex = skin->verts;
    for (n = skin->vertexCount; n > 0; n--) {
        sBlendInfluence *influence = vertex->inf;
        vertex->pad2e = 0;
        if (vertex->count <= 1) {
            vertex->out = ToSkeletonSpace(influence->pos, rots[influence->bone], trans[influence->bone]);
        } else {
            float weight = influence->weight * weightScale;
            Vector sum = ToSkeletonSpace(influence->pos, rots[influence->bone], trans[influence->bone]);
            sum.x *= weight;
            sum.y *= weight;
            sum.z *= weight;
            for (int i = vertex->count - 1; i > 0; i--) {
                influence++;
                weight = influence->weight * weightScale;
                Vector part = ToSkeletonSpace(influence->pos, rots[influence->bone], trans[influence->bone]);
                part.x *= weight;
                part.y *= weight;
                part.z *= weight;
                sum.x += part.x;
                sum.y += part.y;
                sum.z += part.z;
            }
            vertex->out = sum;
        }
        vertex++;
    }

    cRenderGroup *renderGroup = skin->model->m_detailLevels->groups;
    sSkinLookup *skinGroup = skin->groups;
    for (n = skin->groupCount; n > 0; n--) {
        cVertexBuffer *buffer = renderGroup->fc;
        int count = skinGroup->vertexCount;
        buffer->SetDirectAccess(1);
        if (buffer->Open(0, count, 1, 0) == 1) {
            short *lookup = skinGroup->lookup;
            sBlendVertex *vertices = skin->verts;
            Vector *dest = buffer->GetVector(0);
            int stride = buffer->GetVertexSize();
            for (int i = 0; i < count; i++) {
                *dest = vertices[lookup[i]].out;
                dest = ObjectAt<Vector>((char *)dest + stride);
            }
            buffer->Close(1);
        }
        buffer->SetDirectAccess(0);
        renderGroup++;
        skinGroup++;
    }
    return 1;
}
