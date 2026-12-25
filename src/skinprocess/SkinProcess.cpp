// Skin Process.cpp -- CPU vertex skinning and render-buffer updates.
#include "ObjectAt.h"
#include "SkinProcess.h"
#include "Bone.h"
#include "FileRecord.h"
#include "MemorySystem.h"
#include "Models.h"
#include "RenderGroup.h"
#include "Skeleton.h"
#include "VisualizationObjectsInternal.h"
#include "MathsConstants.h"

// 0x004e7f10, PAL 0x00227b90. SKN0 stores each array's byte length separately.
cRenderSkin::cRenderSkin(cModel *m, cFile &file)
{
    skel = 0;
    model = m;
    field08 = 1;
    vertexCount = ReadFileInt(file);
    int nbytes = ReadFileInt(file);
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    verts = (sBlendVertex *)memory->GetMemoryHigh((size_t)nbytes, "blend vertices");
    file.Read(verts, nbytes, 1);
    for (int i = 0; i < nbytes / (int)sizeof(sBlendVertex); i++) {
        for (sBlendInfluence &influence : verts[i].inf) {
            ConvertFileInts(&influence.pos, 3);
            ConvertFileShorts(&influence.weight, 1);
            ConvertFileShorts(&influence.bone, 1);
        }
        ConvertFileInts(&verts[i].out, 3);
        ConvertFileShorts(&verts[i].count, 1);
        ConvertFileShorts(&verts[i].pad2e, 1);
    }

    groupCount = ReadFileInt(file);
    groups = new sSkinLookup[(size_t)groupCount];
    sSkinLookup *group = groups;
    for (int i = 0; i < groupCount; i++) {
        group->vertexCount = ReadFileInt(file);
        nbytes = ReadFileInt(file);
        memory = cMemorySystem::GetMemorySys();
        group->lookup = (short *)memory->GetMemoryHigh((size_t)nbytes, "BlendVertex lookup array");
        file.Read(group->lookup, nbytes, 1);
        ConvertFileShorts(group->lookup, (size_t)(nbytes / 2));
        memory = cMemorySystem::GetMemorySys();
        group->positions = (Vector *)memory->GetMemoryHigh((size_t)group->vertexCount * sizeof(Vector), "Vector positions");
        group++;
    }
}

// 0x004e8030, PAL 0x00227d10.
cRenderSkin::~cRenderSkin()
{
    int n = groupCount;
    sSkinLookup *group = groups + n - 1;
    for (; n > 0; n--, group--) {
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(group->positions);
        memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(group->lookup);
    }
    delete[] groups;
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    memory->FreeMemory(verts);
}

// cRenderSkin::ProcessBlendVertices()  (OG 0x004e8090, 0x21f; PS2 ProcessBlendVertices__11cRenderSkinFv
// 0x227de0) -- re-blend every skinned vertex into its object-space position, once per pose change.
//
// Two passes over a 3072-byte stack frame:
//   1. Decompose the skeleton into a flat pair of arrays -- each bone's quaternion converted to a 3x3
//      Matrix (via Matrix::operator=(const Quaternion&) 0x004a4d30) and its translation copied out. 64
//      bones max, which is where 64*0x24 + 64*0xc = 0xc00 of frame comes from.
//   2. For each vertex, transform influence 0 by its bone and, when the vertex has more than one
//      influence, scale that by the influence's 8.8 fixed-point weight and accumulate the rest.
//
// The single-influence case deliberately skips the weight multiply entirely rather than multiplying by a
// stored 1.0 -- the OG branches on `1 < count`, so a one-bone vertex costs three multiply-adds and no
// scaling at all.
void cRenderSkin::ProcessBlendVertices()
{
    if (dirty != 0) {
        dirty = 0;

        Matrix rots[64];
        Vector trans[64];

        // The sister function SkeletalPreRender 0x004f5dd0 has the same two pointers: its assembler reads them.
        Matrix *allRots = rots;
        Vector *allTrans = trans;
        int numBones = skel->m_animBufSize;   // UNPROVEN as a local; PS2 reads the count before the bones
        cBone *b = skel->m_animBuf;
        Matrix *r = rots;
        Vector *tr = trans;
        int n;
        for (n = numBones; n > 0; n--) {
            *r = b->rot;
            *tr = b->pos;
            b++;
            r++;
            tr++;
        }

        sBlendVertex *v = verts;
        for (n = vertexCount; n > 0; n--) {
            sBlendInfluence *p = v->inf;
            int k = p->bone;
            Matrix &m = allRots[k];
            Vector &t = allTrans[k];
            Vector out;
            out.x = m.Get(0, 0) * p->pos.x + m.Get(0, 1) * p->pos.y + m.Get(0, 2) * p->pos.z + t.x;
            out.y = m.Get(1, 0) * p->pos.x + m.Get(1, 1) * p->pos.y + m.Get(1, 2) * p->pos.z + t.y;
            out.z = m.Get(2, 0) * p->pos.x + m.Get(2, 1) * p->pos.y + m.Get(2, 2) * p->pos.z + t.z;
            if (v->count > 1) {
                int c = v->count;
                float w = p->weight * 0.00390625f;
                out *= w;
                while (--c > 0) {
                    p++;
                    int nextBone = p->bone;
                    Matrix &nextRot = allRots[nextBone];
                    Vector &nextTrans = allTrans[nextBone];
                    Vector add;
                    add.x = nextRot.Get(0, 0) * p->pos.x + nextRot.Get(0, 1) * p->pos.y + nextRot.Get(0, 2) * p->pos.z + nextTrans.x;
                    add.y = nextRot.Get(1, 0) * p->pos.x + nextRot.Get(1, 1) * p->pos.y + nextRot.Get(1, 2) * p->pos.z + nextTrans.y;
                    add.z = nextRot.Get(2, 0) * p->pos.x + nextRot.Get(2, 1) * p->pos.y + nextRot.Get(2, 2) * p->pos.z + nextTrans.z;
                    w = p->weight * 0.00390625f;
                    out.AddScaled(w, add);
                }
            }
            v->out = out;
            v++;
        }
    }
}

// 0x004e82b0, PAL 0x00228070. The model's first detail level supplies the
// destination buffers. Each group has a signed index for every destination vertex.
void cRenderSkin::UpdateModel()
{
    cRenderGroup *renderGroup = model->m_detailLevels->groups;
    sSkinLookup *skinGroup = groups;
    for (int i = groupCount; i > 0; i--) {
        int count = skinGroup->vertexCount;
        cVertexBuffer *buffer = renderGroup->fc;
        buffer->SetDirectAccess(1);
        if (buffer->Open(0, count, 1, 0) == 1) {
            short *lookup = skinGroup->lookup;
            sBlendVertex *vertices = verts;
            buffer->SetVertex(0);
            unsigned char *dest = (unsigned char *)buffer->GetVector();
            int stride = buffer->GetVertexSize();
            for (int j = count; j > 0; j--) {
                *ObjectAt<Vector>(dest) = vertices[*lookup].out;
                dest += stride;
                lookup++;
            }
            buffer->Close(1);
        }
        buffer->SetDirectAccess(0);
        renderGroup++;
        skinGroup++;
    }
}
