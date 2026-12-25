#ifndef LR2_PRIMITIVEBUFFER_H
#define LR2_PRIMITIVEBUFFER_H
#include "LayoutCheck.h"

#include "FMemcpy.h"
#include "MemorySystem.h"
#include "RenderEnums.h"

struct cFile;
struct IDirect3DIndexBuffer8;

// PC-only shared index storage object. The name is inferred from its Release
// use; the refcount/data members and offsets are read by 0x4ea3e0.
struct sPCBufferAllocation {
    int totalBytes;                     // +0x00
    int freeBytes;                      // +0x04
    int references;                     // +0x08
    char *data;                         // +0x0c
    char *next;                         // +0x10
    sPCBufferAllocation() : data(0) {}  // expanded at 0x004abbb3
    int Initialise(int bytes);          // PC 0x004ea360 [inferred]
    void Reserve(int bytes, char **result); // PC 0x004ea3b0 [inferred]
    void Release();                     // PC 0x004ea3e0
};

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
    ~cPrimitiveBuffer() { Delete(); }                    // both expanded in the renderer's destructor, 0x004ab491..0x004ab4d8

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
    int GetNumIndicesUsed() const { return nextIndex - indexBase; }
    void AddIndices(const unsigned short *indices, int count)
    {
        fmemcpy(nextIndex, indices, count * sizeof(unsigned short));
        nextIndex += count;
    }
};

// The PC implementation uses an IDirect3DIndexBuffer8 for the platform buffer.
// Field roles are from PC Open/Close/Delete/SetDirectAccess bodies and the
// renderer's 0x30-byte array stride.
struct cPS2PrimitiveBuffer : cPrimitiveBuffer {
    // 0x004ab860; PS2 0x226ca0 is platform-specific. Release the shared storage, the D3D index buffer, then clear the
    // allocation flag.
    virtual void Delete()
    {
        if (m_allocation != 0) {
            m_allocation->Release();
            m_allocation = 0;
        }
        ReleaseHardwareBuffer();
        m_allocated = 0;
    }
    virtual int Open(int first, int count, int write);
    virtual void Close(int write, int finalise);
    // 0x004ab9c0; PS2 0x227420 stores this one-bit flag.
    virtual void SetModifiable(int value)
    {
        m_modifiable = value;
    }
    virtual void SetDirectAccess(int);
    virtual void Optimise() {}   // still pure in the original; nothing calls it
    // 0x004ab850; PS2 0x227400 returns null for the platform stub.
    virtual void *GetHardwareBuffer()
    {
        return m_d3dBuffer;
    }

    // 0x004abe30, called per element by the renderer's constructor. The base part (m_ownsData = 0) is cPrimitiveBuffer's
    // constructor; its vtable store is dead and dropped.
    cPS2PrimitiveBuffer()
    {
        m_d3dBuffer = 0;
        m_allocation = 0;
        m_allocated = 0;
        m_directAccess = 0;
        m_directAccessEnabled = 0;
        m_unknown5 = 0;
        m_unknown6 = 0;
    }
    ~cPS2PrimitiveBuffer() { Delete(); }
    int IsFree() const { return !m_allocated; } // [inferred inline query], as sPCVertexStorage::IsFree
    int CreateHardwareBuffer();         // PC 0x004e9ef0 [inferred]
    void ReleaseHardwareBuffer();       // PC 0x004e9f20 [inferred]
    void Upload();                      // PC 0x004e9f40 [inferred]

    IDirect3DIndexBuffer8 *m_d3dBuffer;    // +0x18
    unsigned short *m_savedIndexBase;      // +0x1c
    sPCBufferAllocation *m_allocation;     // +0x20; reference-counted system-memory storage
    int m_openFirst;                       // +0x24
    int m_openCount;                       // +0x28
    unsigned int m_allocated : 1;          // +0x2c bit 0
    unsigned int m_directAccess : 1;       // bit 1
    unsigned int m_directAccessEnabled : 1;// bit 2; Open tests this bit
    unsigned int m_unknown3 : 1;
    unsigned int m_modifiable : 1;         // bit 4
    unsigned int m_unknown5 : 1;
    unsigned int m_unknown6 : 1;
};

LR2_CHECK(sizeof(cPrimitiveBuffer) == 0x18);
LR2_CHECK(sizeof(cPS2PrimitiveBuffer) == 0x30);

#endif
