#ifndef LR2_DIRECTX8BUFFERS_H
#define LR2_DIRECTX8BUFFERS_H

// Vertices and indices of the DirectX renderer: the classes behind the interfaces in VertexBuffer.h and PrimitiveBuffer.h.
#include "PrimitiveBuffer.h"
#include "VertexBuffer.h"

struct IDirect3DIndexBuffer8;
struct IDirect3DVertexBuffer8;

// PC-only storage record; name inferred. The renderer constructor walks 128
// records at +0x8a1e8 with stride 0x24; Allocate at 0x4ea080 establishes fields.
struct sPCVertexStorage {
    IDirect3DVertexBuffer8 *buffer; // +00, GetHardwareBuffer and D3D Lock
    unsigned allocated : 1;       // +04
    unsigned dynamic : 1;
    unsigned lockState : 2;
    unsigned unknownFlags : 28;
    unsigned fvf;                 // +08
    int usedVertices;            // +0c, AllocateVertices advances this cursor
    int totalBytes;               // +10
    int freeBytes;                // +14
    int vertexSize;               // +18
    char *localCopy;              // +1c
    int references;               // +20, Release decrements before freeing

    // [inferred inline query] PC 0x4e9640 normalizes availability before its
    // separate comparison with 1; the compatible-storage scan tests the bit directly.
    int IsFree() const { return !allocated; }

    char *Lock(int first, int count, int write, int flags); // PC 0x4ea220
    void Upload();                // PC 0x4ea180 [inferred]
    void Unlock();                // PC 0x4ea2d0 [inferred]
    int Allocate(unsigned flags, int vertices, int uvCount, int dynamic); // PC 0x4ea080
    int CreateHardwareBuffer();   // PC 0x4ea130 [inferred]
    void AllocateVertices(int count, int *first, char **data); // PC 0x4ea1e0
    void Release();               // PC 0x4ea2f0 [inferred]
    void ReleaseHardwareBuffer(); // PC 0x4ea340 [inferred]

    ~sPCVertexStorage() { Release(); }   // called for the renderer's array at 0x004ab4f9
    sPCVertexStorage() { buffer = 0; localCopy = 0; allocated = 0; lockState = 0; }
};
LR2_CHECK(sizeof(sPCVertexStorage) == 0x24);

// The PC implementation keeps the PS2-attested class/interface names. The storage
// members are PC-only, inferred from its 0x50-byte array stride and constructor.
struct cPS2VertexBuffer : cVertexBuffer, cSourceVertexBuffer {
    // PC 0x4abde0, inline like all element constructors of the renderer: the copies follow its constructor 0x004ab9e0.
    cPS2VertexBuffer() : cSourceVertexBuffer(0xb, 1)
    {
        m_storage = 0;
        m_revision = 0;
        m_bit0 = 0;
        m_bit1 = 0;
        m_openMode = 0;
    }
    int Setup(unsigned flags, int vertices, int uvCount, int dynamic); // PC 0x4e9560 [inferred overload]
    int AttachStorage(sPCVertexStorage *, unsigned flags, int vertices, int uvCount, int dynamic); // PC 0x4e96a0 [inferred]
    void GetStreamInfo(struct sStreamInfo *info); // PC 0x4dd8d0 [inferred]
    bool IsKeptInMemory() const;                       // port: see VertexBuffers.cpp
    int  PlaceOnCard();                                // port: the first point in the storage's buffer, sent if it is not there
    ~cPS2VertexBuffer() { Delete(); }
    virtual void Delete();
    virtual int Open(int, int, int, int);
    virtual void Close(int);
    virtual void AddVertices(cSourceVertexBuffer &, int);
    virtual void AddVertices(cVertexBuffer &, int);
    virtual void Copy(cSourceVertexBuffer &);
    virtual void SetModifiable(int);
    virtual void SetDirectAccess(int);
    virtual void Optimise() {}   // still pure in the original; nothing calls it
    virtual void *GetHardwareBuffer() { return m_storage->buffer; }
    virtual int GetFlags() { return flags18; }
    virtual int GetVertexSize() { return size10; }
    virtual int GetNumVertices() { return field1a; }
    virtual int GetNumTextureCoords() { return count14; }
    virtual char *GetVertexOffset(int i) { return m_data + i * size10; }
    virtual int GetVectorOffset() { return offset00; }
    virtual int GetNormalOffset() { return offset04; }
    virtual int GetColourOffset() { return offset08; }
    virtual int GetTextureCoordsOffset() { return offset0c; }
    virtual void SetVertex(int i) { m_currentVertex = m_data + i * size10; }
    virtual void SetNextVertex() { m_currentVertex += size10; }
    virtual Vector *GetVector() { return (Vector *)(m_currentVertex + offset00); }
    virtual Vector *GetVector(int i) { return cSourceVertexBuffer::GetVector(i); }
    virtual Vector *GetNormal() { return (Vector *)(m_currentVertex + offset04); }
    virtual Vector *GetNormal(int i) { return (Vector *)(m_data + i * size10 + offset04); }
    virtual cBGRA *GetColour() { return (cBGRA *)(m_currentVertex + offset08); }
    virtual cBGRA *GetColour(int i) { return (cBGRA *)(m_data + i * size10 + offset08); }
    // The texture coordinate functions 0x004ab6d0, 0x004ab6f0, 0x004ab7f0 and 0x004ab820 go through the base class getters:
    // written out here, VC6 adds the index before the offset, retail adds it last. The setters of the vectors follow suit.
    virtual cTextureUV *GetTextureCoord(int t) { return cSourceVertexBuffer::GetTextureCoord(t); }
    virtual cTextureUV *GetTextureCoord(int i, int t) { return cSourceVertexBuffer::GetTextureCoord(i, t); }
    virtual void SetVector(const Vector &v) { cSourceVertexBuffer::SetVector(v); }
    virtual void SetVector(int i, const Vector &v) { cSourceVertexBuffer::SetVector(i, v); }
    virtual void SetNormal(const Vector &v) { *(Vector *)(m_currentVertex + offset04) = v; }
    virtual void SetNormal(int i, const Vector &v) { cSourceVertexBuffer::SetNormal(i, v); }
    virtual void SetColour(const cBGRA &v) { *(cBGRA *)(m_currentVertex + offset08) = v; }
    virtual void SetColour(int i, const cBGRA &v) { *(cBGRA *)(m_data + i * size10 + offset08) = v; }
    virtual void SetTextureCoord(int t, const cTextureUV &v) { *cSourceVertexBuffer::GetTextureCoord(t) = v; }
    virtual void SetTextureCoord(int i, int t, const cTextureUV &v) { *cSourceVertexBuffer::GetTextureCoord(i, t) = v; }

    unsigned GetFVF() const { return m_storage->fvf; }   // [inferred], see DrawCommitGeometry 0x004e6060

    sPCVertexStorage *m_storage;  // +0x30, GetHardwareBuffer / Delete
    char *m_savedData;            // +34, saved by direct Open
    int m_savedStride;           // +38
    int m_revision;              // +3c, Close increments after a non-direct write [inferred]
    int m_openFirst;             // +40
    int m_openCount;             // +44
    int m_storageFirst;          // +48, first vertex within storage
    unsigned m_bit0 : 1;          // +0x4c, SetDirectAccess writes bits 0/1
    unsigned m_bit1 : 1;
    unsigned m_bit2 : 1;
    unsigned m_bit3 : 1;
    unsigned m_openMode : 2;      // +4c bits4/5, Open/Close state
    unsigned m_remainingFlags : 26;
};
LR2_CHECK(sizeof(cPS2VertexBuffer) == 0x50);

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
        m_modifiable = (unsigned int)value;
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
        m_refilled = 0;
    }
    ~cPS2PrimitiveBuffer() { Delete(); }
    int IsFree() const { return !m_allocated; } // [inferred inline query], as sPCVertexStorage::IsFree
    int CreateHardwareBuffer();         // PC 0x004e9ef0 [inferred]
    void ReleaseHardwareBuffer();       // PC 0x004e9f20 [inferred]
    void Upload();                      // PC 0x004e9f40 [inferred]
    void SendAgain();                   // port: after a change
    bool IsWrittenOnCard() const;       // port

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
    unsigned int m_refilled : 1;           // port: written from the start each time, see CreateHardwareBuffer
};
LR2_CHECK(sizeof(cPS2PrimitiveBuffer) == 0x30);

#endif // LR2_DIRECTX8BUFFERS_H
