#ifndef LR2_VERTEXBUFFER_H
#define LR2_VERTEXBUFFER_H
#include "LayoutCheck.h"

#include "Maths.h"
#include "MemorySystem.h"
#include "BGRA.h"
#include "TextureUV.h"

struct cBGRA;
struct cTextureUV;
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

// Header-defined source buffer, attested in Models.cpp / Splines.cpp / PS2 Renderer Setup.cpp.
// PC cPS2VertexBuffer's second base starts at +8; PAL destructor 0x2277c0 and
// PC static destructor 0x4ab470 prove ownsData +0x1c and data +0x20 in this base.
struct cSourceVertexBuffer {
    int offset00;                 // position offset
    int offset04;                 // normal offset
    int offset08;                 // colour offset (not initialized by the default constructor)
    int offset0c;                 // texture-coordinate offset
    int size10;                   // vertex stride
    int count14;                  // texture-coordinate count
    unsigned short flags18;
    unsigned short field1a;       // vertex count
    short m_ownsData;             // +0x1c [inferred name]
    short m_unknown1e;
    char *m_data;                 // +0x20 [inferred name]
    char *m_currentVertex;        // +0x24, AddVertices source cursor

    cSourceVertexBuffer()
    {
        field1a = 0;
        m_data = 0;
    }
    // [inferred] An empty buffer whose format is already set, built by cPS2VertexBuffer's constructor 0x004abde0 before it
    // stores its vtable; cModel::ReadModel 0x004a8a8c and its PS2 twin store only the two fields above. The offsets are
    // those of Setup below for position, normal and texture coordinates (0xb).
    cSourceVertexBuffer(unsigned int flags, int uvCount)
    {
        m_ownsData = 0;
        Setup(flags, 0, uvCount, 4);
        m_data = 0;
    }
    // A self-owning buffer: format it, then take the vertex memory from the high heap under the class's
    // own tag (literal 0x0054a1f8 "cSourceVertexBuffer") -- the destructor below frees exactly this. Inline:
    // LR2.MAP has no constructor symbol. PC cSpline::AddVerticesForCrossSection 0x004d1fc0 and its PS2 twin
    // store nothing before Setup and set m_ownsData = 1 after the allocation. [inferred]
    cSourceVertexBuffer(unsigned int flags, int vertices, int uvCount, int align)
    {
        Setup(flags, vertices, uvCount, align);
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        m_data = (char *)ms->GetMemoryHigh(field1a * size10, (char *)"cSourceVertexBuffer");
        m_ownsData = 1;
    }
    ~cSourceVertexBuffer()
    {
        if (m_ownsData != 0 && m_data != 0)
        {
            cMemorySystem *ms = cMemorySystem::GetMemorySys();
            ms->FreeMemory(m_data);
        }
    }
    void SetVector(int i, const Vector &v) { *(Vector *)(m_data + i * size10 + offset00) = v; }
    void SetNormal(int i, const Vector &v) { *(Vector *)(m_data + i * size10 + offset04) = v; }
    // cOcclusionDeterminer::GetPolygons 0x004d54f0 reads vertex i's position as m_data + i*size10 + offset00,
    // inline (the cVertexBuffer interface's GetVector(int)).
    // Through GetVertexOffset, the interface's name too: only so is it small enough to cost no inlining budget in
    // cOcclusionDeterminer::IsPolygonBackFacing 0x004d5720.
    char *GetVertexOffset(int i) { return m_data + i * size10; }
    Vector *GetVector(int i) { return (Vector *)(GetVertexOffset(i) + offset00); }
    // The write cursor (+0x24). cTerrain2::GetGridVertices 0x004ca880 expands all three INLINE and non-virtual
    // on a plain cSourceVertexBuffer (cursor = m_data; store at cursor + offset00; cursor += size10). Inline-only,
    // so LR2.MAP has no symbols; the names are the cVertexBuffer interface's, which cPS2VertexBuffer overrides.
    void SetVertex(int i) { m_currentVertex = m_data + i * size10; }
    void SetNextVertex() { m_currentVertex += size10; }
    void SetVector(const Vector &v) { *(Vector *)(m_currentVertex + offset00) = v; }
    // cPS2VertexBuffer::AddVertices(cSourceVertexBuffer &, int) 0x004e9960 expands these; the names are the
    // cVertexBuffer interface's, which the other AddVertices 0x004e9b20 calls in the same places.
    int GetFlags() { return flags18; }
    int GetVertexSize() { return size10; }
    int GetNumVertices() { return field1a; }
    int GetNumTextureCoords() { return count14; }
    Vector *GetVector() { return (Vector *)(m_currentVertex + offset00); }
    Vector *GetNormal() { return (Vector *)(m_currentVertex + offset04); }
    cBGRA *GetColour() { return (cBGRA *)(m_currentVertex + offset08); }
    cTextureUV *GetTextureCoord(int t) { return (cTextureUV *)(m_currentVertex + offset0c) + t; }
    cTextureUV *GetTextureCoord(int i, int t) // [inferred], the interface's name; 0x004ab6f0 and 0x004ab820
    { return (cTextureUV *)(m_data + i * size10 + offset0c) + t; }
    void SetTextureCoord(int i, int t, const cTextureUV &uv) { ((cTextureUV *)(m_data + i * size10 + offset0c))[t] = uv; }
    void Setup(unsigned int flags, int vertices, int uvCount, int align); // PC 0x4b5f10
};

// cSourceVertexBuffer::Setup(unsigned int, int, int, int)  (OG 0x004b5f10, 0xb5; PS2 0x0021be60)
// Lay out one vertex format: every selected component gets its offset, the running size is rounded up to `align` between
// them. With 16 the colour takes the last word of the slot before it instead of a slot of its own. A header inline: the
// PS2 link map lists it as multidef (homed in Splines.cpp); with align 4 it is expanded in cPS2VertexBuffer::Setup
// 0x004e9560 and AttachStorage 0x004e96a0.
inline void cSourceVertexBuffer::Setup(unsigned int flags, int vertices, int uvCount, int align)
{
    size10 = 0;
    field1a = vertices;
    count14 = uvCount;
    flags18 = flags;
    if (flags & 1) {
        offset00 = size10;
        size10 += 12;
    }
    size10 += align - 1;
    size10 &= ~(align - 1);
    if (flags & 2) {
        offset04 = size10;
        size10 += 12;
    }
    size10 += align - 1;
    size10 &= ~(align - 1);
    if (align == 16) {
        if (flags & 0x14)
            offset08 = size10 - 4;
    } else {
        if (flags & 0x14) {
            offset08 = size10;
            size10 += 4;
        }
        size10 += align - 1;
        size10 &= ~(align - 1);
    }
    if ((flags & 8) && uvCount > 0) {
        offset0c = size10;
        size10 += uvCount * 8;
    }
    size10 += align - 1;
    size10 &= ~(align - 1);
}

// Interface order from PC 0x535488 and PAL 0x39b3d0. MSVC reverses each overload
// group; declaring the nullary overload first produces the PC indexed-first slots.
struct cVertexBuffer {
    virtual void Delete() = 0;
    virtual int Open(int first, int count, int write, int flags) = 0;
    virtual void Close(int write) = 0;
    virtual void AddVertices(cSourceVertexBuffer &, int) = 0;
    virtual void AddVertices(cVertexBuffer &, int) = 0;
    virtual void Copy(cSourceVertexBuffer &) = 0;
    virtual void SetModifiable(int) = 0;
    virtual void SetDirectAccess(int) = 0;
    virtual void Optimise() = 0;
    virtual void *GetHardwareBuffer() = 0;
    virtual int GetFlags() = 0;
    virtual int GetVertexSize() = 0;
    virtual int GetNumVertices() = 0;
    virtual int GetNumTextureCoords() = 0;
    virtual char *GetVertexOffset(int) = 0;
    virtual int GetVectorOffset() = 0;
    virtual int GetNormalOffset() = 0;
    virtual int GetColourOffset() = 0;
    virtual int GetTextureCoordsOffset() = 0;
    virtual void SetVertex(int) = 0;
    virtual void SetNextVertex() = 0;
    virtual Vector *GetVector() = 0;
    virtual Vector *GetVector(int) = 0;
    virtual Vector *GetNormal() = 0;
    virtual Vector *GetNormal(int) = 0;
    virtual cBGRA *GetColour() = 0;
    virtual cBGRA *GetColour(int) = 0;
    virtual cTextureUV *GetTextureCoord(int) = 0;
    virtual cTextureUV *GetTextureCoord(int, int) = 0;
    virtual void SetVector(const Vector &) = 0;
    virtual void SetVector(int, const Vector &) = 0;
    virtual void SetNormal(const Vector &) = 0;
    virtual void SetNormal(int, const Vector &) = 0;
    virtual void SetColour(const cBGRA &) = 0;
    virtual void SetColour(int, const cBGRA &) = 0;
    virtual void SetTextureCoord(int, const cTextureUV &) = 0;
    virtual void SetTextureCoord(int, int, const cTextureUV &) = 0;

    int m_modifiable;             // +4, PC 0x4e9df0 [inferred member name]
};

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
    ~cPS2VertexBuffer() { Delete(); }
    virtual void Delete();
    virtual int Open(int, int, int, int);
    virtual void Close(int);
    virtual void AddVertices(cSourceVertexBuffer &, int);
    virtual void AddVertices(cVertexBuffer &, int);
    virtual void Copy(cSourceVertexBuffer &);
    virtual void SetModifiable(int);
    virtual void SetDirectAccess(int);
    // Optimise remains pure in the PC table, matching the original MSVC6 class.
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

LR2_CHECK(sizeof(cSourceVertexBuffer) == 0x28);
LR2_CHECK(sizeof(cVertexBuffer) == 8);
LR2_CHECK(sizeof(cPS2VertexBuffer) == 0x50);

#endif
