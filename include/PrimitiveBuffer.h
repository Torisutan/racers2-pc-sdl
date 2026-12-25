#ifndef LR2_PRIMITIVEBUFFER_H
#define LR2_PRIMITIVEBUFFER_H
#include "LayoutCheck.h"

#include "FMemcpy.h"
#include "MemorySystem.h"
#include "RenderEnums.h"

struct cFile;

// LR2.MAP: cPrimitiveBuffer and cPS2PrimitiveBuffer. The PC vtables at
// 0x0053551c / 0x00535538 keep this seven-slot interface order. The PC ABI
// places the vptr first; the PS2 ABI places it after the common base fields.
struct cPrimitiveBuffer {
    // 0x004ab560; PS2 0x20a800. The common buffer owns the CPU index range only when CreatePrimitiveBuffer allocated it
    // for this object.
    virtual void Delete()
    {
        if (m_ownsData == 1 && indexBase != 0) {
            cMemorySystem *memory = cMemorySystem::GetMemorySys();
            memory->FreeMemory(indexBase);
            indexBase = 0;
        }
    }
    virtual int Open(int first, int count, int write) = 0;
    virtual void Close(int write, int finalise) = 0;
    virtual void SetModifiable(int) = 0;
    virtual void SetDirectAccess(int) = 0;
    virtual void Optimise() = 0;
    virtual void *GetHardwareBuffer() = 0;

    int numIndices;                       // +0x04
    int m_ownsData;                       // +0x08; Delete frees indexBase when this is 1
    ePrimitiveType m_type;                // +0x0c; PS2 CreatePrimitiveBuffer stores this at +0x08
    unsigned short *indexBase;            // +0x10
    unsigned short *nextIndex;            // +0x14

    cPrimitiveBuffer() { m_ownsData = 0; }
    virtual ~cPrimitiveBuffer() { Delete(); }            // both expanded in the renderer's destructor, 0x004ab491..0x004ab4d8

    void StackTriangles(unsigned short *tris, int numTris, int baseVertex,
                        int strideBytes, int reverseWinding); // 0x00502a90
    void SetRectangleStripIndices(int width, int height);       // 0x004bdf80 (PS2 0x2f6da0) [declared-only]
    void SetSquareStripIndices(int);                           // LR2.MAP: Renderer.cpp, unused
    void AddIndicesFromFile(cFile &, int);                     // LR2.MAP: Renderer.cpp
    // [inferred] The common part of cPS2Renderer::CreatePrimitiveBuffer 0x004e9e10 (0x004e9ea8..0x004e9eb5). PS2 0x226850
    // stores the same four fields in this order in its inlined base constructor, before the cPS2PrimitiveBuffer part.
    void Setup(ePrimitiveType type, int count, unsigned short *indices)
    {
        m_type = type;
        numIndices = count;
        indexBase = nextIndex = indices;
    }
    // [inferred] Both are expanded in cRenderGroup::CopyWithOffset (0x004a94e7 and 0x004a94ff; 0x004a950a, which loads
    // the buffer once for both statements).
    ePrimitiveType GetType() const { return m_type; }
    int GetNumIndices() const { return numIndices; }
    const unsigned short *GetIndices() const { return indexBase; }
    int GetNumIndicesUsed() const { return (int)(nextIndex - indexBase); }
    void AddIndices(const unsigned short *indices, int count)
    {
        fmemcpy(nextIndex, indices, (size_t)count * sizeof(unsigned short));
        nextIndex += count;
    }
};


LR2_CHECK(sizeof(cPrimitiveBuffer) == 0x18);

#endif
