// Platform Specific Accelerator.cpp -- the accelerator singleton (PC reconstruction).
// PS2 oracle compiland: Platform Specific Accelerator.cpp.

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

// cPCPlatformSpecificAccelerator::SkeletalPreRender(cRenderSkin *)  (OG 0x004f5dd0; PS2 twin of the PS2 subclass) --
// cRenderSkin::ProcessBlendVertices and UpdateModel in one. The two inner loops are inline assembly: 0x004e8090 does the
// same sums in compiled code, one after the other; here three sums run side by side on the x87 stack.
int cPCPlatformSpecificAccelerator::SkeletalPreRender(cRenderSkin *skin)
{
    Matrix rots[64];
    Vector trans[64];
    float weightScale = 1.0f / 256.0f;
    float weight;

    if (skin->dirty == 0)
        return 1;

    skin->dirty = 0;
    Matrix *allRots = rots;
    Vector *allTrans = trans;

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
        Matrix *rot = &rots[influence->bone];
        Vector *tr = &trans[influence->bone];
        __asm {
            mov  edx, influence
            mov  eax, vertex
            sub  ebx, ebx
            mov  ecx, rot
            fild word ptr [edx+0Ch]
            mov  word ptr [eax+2Eh], bx
            fmul weightScale
            fld  dword ptr [edx]
            fmul dword ptr [ecx]
            fld  dword ptr [edx]
            fmul dword ptr [ecx+0Ch]
            fld  dword ptr [edx]
            fmul dword ptr [ecx+18h]
            fld  dword ptr [edx+4]
            fmul dword ptr [ecx+4]
            fld  dword ptr [edx+4]
            fmul dword ptr [ecx+10h]
            fld  dword ptr [edx+4]
            fmul dword ptr [ecx+1Ch]
            fxch st(2)
            faddp st(5), st
            faddp st(3), st
            faddp st(1), st
            fld  dword ptr [edx+8]
            fmul dword ptr [ecx+8]
            fld  dword ptr [edx+8]
            fmul dword ptr [ecx+14h]
            fld  dword ptr [edx+8]
            fmul dword ptr [ecx+20h]
            fxch st(2)
            faddp st(5), st
            mov  ecx, tr
            faddp st(3), st
            faddp st(1), st
            fxch st(2)
            fadd dword ptr [ecx]
            fxch st(1)
            fadd dword ptr [ecx+4]
            fxch st(2)
            fadd dword ptr [ecx+8]
            fxch st(1)
            cmp  word ptr [eax+2Ch], 1
            jg   blend
            fstp dword ptr [eax+20h]
            fstp dword ptr [eax+28h]
            fstp dword ptr [eax+24h]
            fstp weight
            jmp  done
            blend:
            fmul st, st(3)
            fxch st(1)
            fmul st, st(3)
            fxch st(2)
            fmul st, st(3)
            fxch st(1)
            fstp dword ptr [eax+20h]
            mov  bx, word ptr [eax+2Ch]
            fstp dword ptr [eax+24h]
            add  edx, 10h
            fstp dword ptr [eax+28h]
            dec  ebx
            fstp weight
            next:
            movsx eax, word ptr [edx+0Eh]
            mov  ecx, eax
            imul eax, 0Ch
            imul ecx, 24h
            add  eax, allTrans
            fild word ptr [edx+0Ch]
            add  ecx, allRots
            fmul weightScale
            fld  dword ptr [edx]
            fmul dword ptr [ecx]
            fld  dword ptr [edx]
            fmul dword ptr [ecx+0Ch]
            fld  dword ptr [edx]
            fmul dword ptr [ecx+18h]
            fld  dword ptr [edx+4]
            fmul dword ptr [ecx+4]
            fld  dword ptr [edx+4]
            fmul dword ptr [ecx+10h]
            fld  dword ptr [edx+4]
            fmul dword ptr [ecx+1Ch]
            fxch st(2)
            faddp st(5), st
            faddp st(3), st
            faddp st(1), st
            fld  dword ptr [edx+8]
            fmul dword ptr [ecx+8]
            fld  dword ptr [edx+8]
            fmul dword ptr [ecx+14h]
            fld  dword ptr [edx+8]
            fmul dword ptr [ecx+20h]
            fxch st(2)
            faddp st(5), st
            faddp st(3), st
            mov  ecx, vertex
            faddp st(1), st
            fxch st(2)
            fadd dword ptr [eax]
            fxch st(1)
            fadd dword ptr [eax+4]
            fxch st(2)
            fadd dword ptr [eax+8]
            fxch st(1)
            fmul st, st(3)
            fxch st(1)
            fmul st, st(3)
            fxch st(2)
            fmul st, st(3)
            fxch st(1)
            fadd dword ptr [ecx+20h]
            fxch st(1)
            fadd dword ptr [ecx+24h]
            fxch st(2)
            fadd dword ptr [ecx+28h]
            fxch st(1)
            fstp dword ptr [ecx+20h]
            add  edx, 10h
            fstp dword ptr [ecx+28h]
            dec  ebx
            fstp dword ptr [ecx+24h]
            fstp weight
            jnz  next
            done:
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
        __asm {
            mov  edi, dest
            mov  esi, lookup
            mov  edx, count
            sub  edi, stride
            next2:
            movsx eax, word ptr [esi]
            add  esi, 2
            imul eax, 30h
            add  edi, stride
            add  eax, vertices
            mov  ecx, [eax+20h]
            dec  edx
            mov  [edi], ecx
            mov  ebx, [eax+24h]
            mov  ecx, [eax+28h]
            mov  [edi+4], ebx
            mov  [edi+8], ecx
            jnz  next2
        }
            buffer->Close(1);
        }
        buffer->SetDirectAccess(0);
        renderGroup++;
        skinGroup++;
    }
    return 1;
}
