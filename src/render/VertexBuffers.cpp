// PC vertex/index-buffer compiland; filename inferred from its isolated code band.
// A distinct PI initializer at 0x4e9410 precedes bodies 0x4e9420..0x4ea3e0;
// 0x4ea420 ends the band before AVI's initializer at 0x4ea430.
#include "PS2Renderer.h"
#include "Application.h"
#include <string.h>
#include "FMemcpy.h"
#include "MathsConstants.h"

#include "Camera.h"          // g_screenSize
#include "RenderGroup.h"     // cRenderGroup (FinaliseRenderGroup)


// 0x004e9ef0 [inferred PC-only name, after sPCVertexStorage::CreateHardwareBuffer]. Create the 16-bit
// write-only index buffer on first use; always reports success.
int cPS2PrimitiveBuffer::CreateHardwareBuffer()
{
    if (m_d3dBuffer != 0)
        return 1;
    IDirect3DDevice8 *device = gMDRenderer.pDevice;
    // Port: a dynamic buffer can be thrown away when it is locked. Otherwise the lock waits until the graphics card has drawn with it.
    const DWord usage = D3DUSAGE_WRITEONLY | (m_refilled ? (DWord)D3DUSAGE_DYNAMIC : 0);
    device->CreateIndexBuffer((unsigned int)(numIndices * 2), usage, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &m_d3dBuffer);
    return 1;
}

// 0x004e9f20. The index-buffer wrapper owns one IDirect3DIndexBuffer8 reference.
void cPS2PrimitiveBuffer::ReleaseHardwareBuffer()
{
    if (m_d3dBuffer != 0) {
        m_d3dBuffer->Release();
        m_d3dBuffer = 0;
    }
}

// 0x004e9f40 [inferred PC-only name, after sPCVertexStorage::Upload]. Copy the CPU indices into the
// hardware buffer (the engine's fmemcpy, inlined).
void cPS2PrimitiveBuffer::Upload()
{
    BYTE *data;
    if (m_d3dBuffer->Lock(0, (unsigned int)(GetNumIndices() * 2), &data, 0) == D3D_OK) {
        fmemcpy(data, GetIndices(), (size_t)(GetNumIndices() * 2));
        m_d3dBuffer->Unlock();
    }
}

// Port: only the terrain's indices are written straight to the graphics card, all others in memory, whatever SetDirectAccess says.
bool cPS2PrimitiveBuffer::IsWrittenOnCard() const
{
    return m_directAccessEnabled == 1 && this == gMDRenderer.field_c7ee8;
}

// Port: sends all indices. With the first change the buffer becomes one that can be thrown away, so that nobody waits for the graphics card.
void cPS2PrimitiveBuffer::SendAgain()
{
    if (m_d3dBuffer == 0)
        return;
    if (!m_refilled) {
        m_refilled = 1;
        ReleaseHardwareBuffer();
        CreateHardwareBuffer();
    }
    BYTE *data;
    if (m_d3dBuffer != 0 && m_d3dBuffer->Lock(0, (unsigned int)(GetNumIndices() * 2), &data, D3DLOCK_DISCARD) == D3D_OK) {
        memcpy(data, GetIndices(), (size_t)(GetNumIndices() * 2));
        m_d3dBuffer->Unlock();
    }
}

// 0x004ea3e0 [inferred]. Shared CPU index storage releases its allocation on
// the last reference, after notifying the application resource tracker.
void sPCBufferAllocation::Release()
{
    if (data != 0 && --references < 1) {
        cApplication::GetApp()->eMemUsedWillChange();
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(data);
        data = 0;
    }
}

// 0x004e9db0 cPS2Renderer::FinaliseRenderGroup(cRenderGroup&) -- PS2 0x2274e0 is an empty platform stub; the
// PC body builds the bump-map directions for a group whose blend mask has map type 3, flags the group when its
// vertex buffer reports bit 2, then creates the render setup (slots 33 / 32).
void cPS2Renderer::FinaliseRenderGroup(cRenderGroup &group)
{
    if (group.m_textureBlends.m_mapTypes & 8)
        CreateBumpMapDirections(group);
    if (group.fc->GetFlags() & 4)
        group.m_flags.m_flag9 = 1;
    CreateRenderSetup(group);
}

// 0x004e9df0; PAL 0x227860 is a platform stub.
void cPS2VertexBuffer::SetModifiable(int value)
{
    if (m_modifiable != 1 || value != 0)
        m_modifiable = value;
}

// 0x004e9e10; PS2 0x226850 takes the next free entry of its own pool. On PC the indices share 512 KB storages:
// use one with enough room, else set up a new one, then fill in the first free buffer.
cPS2PrimitiveBuffer *cPS2Renderer::CreatePrimitiveBuffer(ePrimitiveType type, int numIndices)
{
    int bytes = numIndices * 2;
    sPCBufferAllocation *storage;
    int i;
    for (i = 0, storage = indexStorage; i < 64; i++, storage++) {
        if (storage->data != 0 && storage->freeBytes >= bytes)
            break;
    }
    if (i == 64) {
        for (i = 0, storage = indexStorage; i < 64; i++, storage++) {
            if (storage->data == 0) {
                storage->Initialise(0x80000);
                break;
            }
        }
        if (i == 64)
            return 0;
    }
    char *indices;
    storage->Reserve(bytes, &indices);
    cPS2PrimitiveBuffer *buffer;
    for (i = 0, buffer = indexBuffers; i < 5000; i++, buffer++) {
        if (buffer->IsFree() == 1) {
            buffer->Setup(type, numIndices, (unsigned short *)indices);
            buffer->m_d3dBuffer = 0;
            buffer->m_allocation = storage;
            buffer->m_allocated = 1;
            buffer->m_directAccess = 0;
            buffer->m_directAccessEnabled = 0;
            buffer->m_refilled = 0;         // port
            if (field_c7ed4 == 1)
                buffer->CreateHardwareBuffer();
            return buffer;
        }
    }
    return 0;
}

// 0x004e9d80; PAL 0x227870 is a platform stub.
void cPS2VertexBuffer::SetDirectAccess(int value)
{
    m_bit0 = (unsigned int)value;
    m_bit1 = (unsigned int)value;
    if (gMDRenderer.resourcesReady == 0)
        m_bit1 = 0;
}

// 0x004e9fd0 [inferred PC-only name]. Translate source flags to a D3D8 FVF.
unsigned cPS2Renderer::GetVertexFVF(unsigned flags, int uvCount)
{
    unsigned fvf = (unsigned int)(uvCount << 8);
    if (flags & 1) fvf |= D3DFVF_XYZ;
    if (flags & 2) fvf |= D3DFVF_NORMAL;
    if (flags & 0x14) fvf |= D3DFVF_DIFFUSE;
    return fvf;
}

// 0x004ea000 [inferred PC-only name]. Keep the retail mask tests, including
// overlapping TEXn masks; this is not a switch on a decoded texture count.
int cPS2Renderer::GetFVFVertexSize(unsigned fvf)
{
    int size = 0;
    if (fvf & D3DFVF_XYZ) size = 12;
    if (fvf & D3DFVF_NORMAL) size += 12;
    if (fvf & D3DFVF_DIFFUSE) size += 4;
    if (fvf & D3DFVF_TEX1) return size + 8;
    if (fvf & D3DFVF_TEX2) return size + 16;
    if (fvf & D3DFVF_TEX3) return size + 24;
    if (fvf & D3DFVF_TEX4) return size + 32;
    if (fvf & D3DFVF_TEX5) return size + 40;
    if (fvf & D3DFVF_TEX6) return size + 48;
    if (fvf & D3DFVF_TEX7) return size + 56;
    if (fvf & D3DFVF_TEX8) size += 64;
    return size;
}

// Port: points that change are only changed in the copy in memory. When they are drawn, they are written to a part of the storage's buffer
// that nothing has been drawn from yet; when it is full, it is thrown away and begun again. The original changes the points where they are and
// also reads them from there, and waits each time until the graphics card has drawn them.
enum { CARD_COPIES = 4 };       // so many times as large is the buffer

struct sCardRing {              // for each storage
    int      next;              // the first free point
    unsigned generation;        // changes when the buffer is thrown away
};
struct sCardPlace {             // for each vertex buffer: valid as long as both numbers are those of the storage and of the points
    unsigned generation;
    int      revision, first;
};
static sCardRing  s_cardRings[128];
static sCardPlace s_cardPlaces[5000];
static unsigned   s_cardGeneration;

// The shadow volumes' buffer is bound by SetRenderPipeline and is thrown away with each lock already.
bool cPS2VertexBuffer::IsKeptInMemory() const
{
    return m_storage->dynamic == 1 && this != gMDRenderer.field_c7eec;
}

int cPS2VertexBuffer::PlaceOnCard()
{
    sCardRing &ring = s_cardRings[m_storage - gMDRenderer.vertexStorage];
    sCardPlace &place = s_cardPlaces[this - gMDRenderer.vertexBuffers];
    if (place.generation == ring.generation && place.revision == m_revision)
        return place.first;
    const int size = m_storage->vertexSize, count = GetNumVertices();
    DWord flags = D3DLOCK_NOOVERWRITE;
    if (ring.generation == 0 || ring.next + count > m_storage->totalBytes * CARD_COPIES / size) {
        ring.next = 0;
        ring.generation = ++s_cardGeneration;
        flags = D3DLOCK_DISCARD;
    }
    BYTE *data;
    if (m_storage->buffer == 0 || m_storage->buffer->Lock((unsigned int)(ring.next * size), (unsigned int)(count * size), &data, flags) != D3D_OK)
        return ring.next;
    memcpy(data, GetVertexOffset(0), (size_t)(count * size));
    m_storage->buffer->Unlock();
    place.generation = ring.generation;
    place.revision = m_revision;
    place.first = ring.next;
    ring.next += count;
    return place.first;
}

// 0x004e9540; PAL 0x223d40 tears down its platform storage differently.
void cPS2VertexBuffer::Delete()
{
    if (m_storage != 0) {
        m_storage->Release();
        m_storage = 0;
    }
}

// 0x004ea2f0 [inferred PC-only storage name]. The buffer is shared; release
// the D3D allocation and local copy when its reference count reaches zero.
void sPCVertexStorage::Release()
{
    if (buffer != 0 && --references < 1) {
        ReleaseHardwareBuffer();
        cApplication::GetApp()->eMemUsedWillChange();   // slot 22 (+0x58)
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(localCopy);
        localCopy = 0;
        allocated = 0;
    }
}

// 0x004ea340 [inferred PC-only name]; genuine IUnknown::Release dispatch.
void sPCVertexStorage::ReleaseHardwareBuffer()
{
    if (buffer != 0) {
        buffer->Release();
        buffer = 0;
    }
}

// 0x004e9770; PAL 0x224310 is a platform stub returning 1.
int cPS2VertexBuffer::Open(int first, int count, int write, int flags)
{
    if (m_openMode != 0)
        return 0;
    if (count == 0)
        count = GetNumVertices() - first;
    m_openFirst = first;
    m_openCount = count;
    m_openMode = write == 1 ? 2 : 1;
    if (m_bit1 == 1 && !IsKeptInMemory()) {
        m_savedData = m_data;
        m_savedStride = GetVertexSize();
        m_data = m_storage->Lock(m_storageFirst + first, count, write, flags);
        size10 = m_storage->vertexSize;
        m_data -= size10 * first;
    }
    return 1;
}

// 0x004ea220 [inferred PC-only storage name]; retry without DISCARD on failure.
char *sPCVertexStorage::Lock(int first, int count, int write, int discard)
{
    DWORD flags = 0;
    if (lockState != 0)
        return 0;
    lockState = write == 1 ? 2 : 1;
    if (discard == 1 && write == 1)
        flags = D3DLOCK_DISCARD;
    BYTE *data;
    if (buffer->Lock((unsigned int)(vertexSize * first), (unsigned int)(vertexSize * count), &data, flags) == D3D_OK)
        return (char *)data;
    flags &= ~(DWORD)D3DLOCK_DISCARD;
    return buffer->Lock((unsigned int)(vertexSize * first), (unsigned int)(vertexSize * count), &data, flags) == D3D_OK ? (char *)data : 0;
}

// 0x004ea2d0 [inferred PC-only storage name].
void sPCVertexStorage::Unlock()
{
    if (lockState != 0) {
        buffer->Unlock();
        lockState = 0;
    }
}

// 0x004ea130 [inferred PC-only storage name]; dynamic usage follows renderer settings.
int sPCVertexStorage::CreateHardwareBuffer()
{
    DWORD usage;
    if (dynamic == 1)
        usage = gMDRenderer.vertexBufferUsage | D3DUSAGE_DYNAMIC;
    else
        usage = D3DUSAGE_WRITEONLY;
    if (buffer != 0)
        return 1;
    s_cardRings[this - gMDRenderer.vertexStorage].generation = 0;       // port, as is the size
    return gMDRenderer.pDevice->CreateVertexBuffer((unsigned int)(dynamic == 1 ? totalBytes * CARD_COPIES : totalBytes), usage, fvf, D3DPOOL_DEFAULT, &buffer) == D3D_OK;
}

// 0x004ea1e0 [inferred PC-only storage name]; return the pre-allocation cursor.
void sPCVertexStorage::AllocateVertices(int count, int *first, char **data)
{
    int start = usedVertices;
    *first = start;
    *data = localCopy + start * vertexSize;
    usedVertices += count;
    freeBytes -= count * vertexSize;
    ++references;
}

// 0x004e94b0; PAL 0x223bf0 attests the interface; PC uses a fixed buffer pool.
cVertexBuffer *cPS2Renderer::CreateVertexBuffer(unsigned flags, int vertices, int uvCount, int dynamic)
{
    if (cApplication::GetApp()->IsEditor())
        dynamic = 1;
    for (int i = 0; i < 5000; ++i) {
        if (vertexBuffers[i].m_storage == 0) {
            cPS2VertexBuffer *result = &vertexBuffers[i];
            if (TryAllocateVertexBuffer(flags, vertices, uvCount, dynamic, result) == 0)
                result->Setup(flags, vertices, uvCount, dynamic);
            return result;
        }
    }
    return 0;
}

// 0x004e9810; PAL 0x224190 is a platform stub.
void cPS2VertexBuffer::Close(int write)
{
    if (m_openMode != 0) {
        if (IsKeptInMemory()) {     // port
            if (write == 1)
                ++m_revision;
            m_openMode = 0;
            return;
        }
        if (m_bit1 == 1) {
            m_storage->Unlock();
            m_data = m_savedData;
            size10 = m_savedStride;
            m_openMode = 0;
            return;
        }
        if (write == 1 && m_storage->buffer != 0) {
            char *destination = m_storage->Lock(m_storageFirst + m_openFirst, m_openCount, 1, 0);
            if (destination != 0) {
                int storageStride = m_storage->vertexSize;
                if (GetVertexSize() == storageStride) {
                    int bytes = GetVertexSize() * m_openCount;
                    char *source = GetVertexOffset(m_openFirst);
                    fmemcpy(destination, source, (size_t)bytes);
                } else {
                    char *from = GetVertexOffset(m_openFirst);
                    char *to = destination;
                    int fromStride = GetVertexSize();
                    int toStride = m_storage->vertexSize;
                    for (int i = 0; i < m_openCount; ++i) {
                        fmemcpy(to, from, (size_t)fromStride);
                        from += fromStride;
                        to += toStride;
                    }
                }
                m_storage->Unlock();
            }
            ++m_revision;
        }
        m_openMode = 0;
    }
}

// 0x004e9960 (slot 4). Append a source buffer's vertices from `first` on: in one piece when both have the same
// layout, else the parts both have, vertex by vertex.
void cPS2VertexBuffer::AddVertices(cSourceVertexBuffer &source, int first)
{
    if (Open(first, source.GetNumVertices(), 1, 0) == 1) {
        if (source.GetFlags() == GetFlags() && source.GetNumTextureCoords() == GetNumTextureCoords()) {
            int bytes = source.GetVertexSize() * source.GetNumVertices();
            char *from = source.m_data;
            char *to = GetVertexOffset(first);
            fmemcpy(to, from, (size_t)bytes);
        } else {
            int uvCount = source.GetNumTextureCoords();
            int flags = source.GetFlags() & GetFlags();
            if (uvCount > GetNumTextureCoords())
                uvCount = GetNumTextureCoords();
            SetVertex(first);
            source.SetVertex(0);
            for (int i = source.GetNumVertices(); i > 0; i--) {
                if (flags & 1)
                    SetVector(*source.GetVector());
                if (flags & 2)
                    SetNormal(*source.GetNormal());
                if (flags & 0x14)
                    SetColour(*source.GetColour());
                if (flags & 8) {
                    for (int t = 0; t < uvCount; t++)
                        SetTextureCoord(t, *source.GetTextureCoord(t));
                }
                SetNextVertex();
                source.SetNextVertex();
            }
        }
        Close(1);
    }
}

// 0x004e9b20 (slot 3). The same from another vertex buffer.
void cPS2VertexBuffer::AddVertices(cVertexBuffer &source, int first)
{
    if (Open(first, source.GetNumVertices(), 1, 0) == 1) {
        if (source.GetFlags() == GetFlags() && source.GetNumTextureCoords() == GetNumTextureCoords()) {
            int bytes = source.GetNumVertices() * source.GetVertexSize();
            char *from = source.GetVertexOffset(0);
            char *to = GetVertexOffset(first);
            fmemcpy(to, from, (size_t)bytes);
        } else {
            int uvCount = source.GetNumTextureCoords();
            int flags = source.GetFlags() & GetFlags();
            if (uvCount > GetNumTextureCoords())
                uvCount = GetNumTextureCoords();
            SetVertex(first);
            source.SetVertex(0);
            for (int i = source.GetNumVertices(); i > 0; i--) {
                if (flags & 1)
                    SetVector(*source.GetVector());
                if (flags & 2)
                    SetNormal(*source.GetNormal());
                if (flags & 0x14)
                    SetColour(*source.GetColour());
                if (flags & 8) {
                    for (int t = 0; t < uvCount; t++)
                        SetTextureCoord(t, *source.GetTextureCoord(t));
                }
                SetNextVertex();
                source.SetNextVertex();
            }
        }
        Close(1);
    }
}

// 0x004ea180 [inferred PC-only storage name]; copy the allocated portion.
void sPCVertexStorage::Upload()
{
    char *destination = Lock(0, usedVertices, 1, 0);
    if (destination != 0) {
        fmemcpy(destination, localCopy, (size_t)(vertexSize * usedVertices));
        Unlock();
    }
}

// 0x004e9420 [inferred PC-only helper]; find compatible space in an existing storage.
int cPS2Renderer::TryAllocateVertexBuffer(unsigned flags, int vertices, int uvCount, int dynamic, cPS2VertexBuffer *buffer)
{
    unsigned fvf = gMDRenderer.GetVertexFVF(flags, uvCount);
    int bytes = gMDRenderer.GetFVFVertexSize(fvf) * vertices;
    sPCVertexStorage *storage;
    int i;
    for (i = 0, storage = vertexStorage; i < 128; i++, storage++) {
        if (storage->allocated != 0 && storage->freeBytes >= bytes &&
            dynamic == storage->dynamic && fvf == storage->fvf) {
            buffer->AttachStorage(storage, flags, vertices, uvCount, dynamic);
            return 1;
        }
    }
    return 0;
}

// 0x004e9640 [inferred PC-only helper]. Availability is an integer boolean
// query; PC preserves its normalization before testing the result.
sPCVertexStorage *cPS2Renderer::AllocateVertexStorage(unsigned flags, int vertices, int uvCount, int dynamic)
{
    sPCVertexStorage *storage = vertexStorage;
    for (int i = 0; i < 128; ++i, ++storage) {
        if (storage->IsFree() == 1)
            break;
    }
    storage->Allocate(flags, vertices, uvCount, dynamic);
    if (field_c7ed4 == 1)
        storage->CreateHardwareBuffer();
    return storage;
}

// 0x004e9fa0; PS2 0x227430 is a platform stub.
void cPS2PrimitiveBuffer::SetDirectAccess(int value)
{
    m_directAccess = (unsigned int)value;
    m_directAccessEnabled = (unsigned int)value;
    if (gMDRenderer.resourcesReady == 0)
        m_directAccessEnabled = 0;
}

// 0x004e9560 [inferred overload]. Lay out the vertex on 4-byte boundaries, then take room for the
// vertices in one of the renderer's shared storages.
int cPS2VertexBuffer::Setup(unsigned flags, int vertices, int uvCount, int dynamic)
{
    cSourceVertexBuffer::Setup(flags, vertices, uvCount, 4);
    m_modifiable = dynamic;
    m_storage = gMDRenderer.AllocateVertexStorage(flags, vertices, uvCount, dynamic);
    m_storage->AllocateVertices(vertices, &m_storageFirst, &m_data);
    m_revision = 0;
    s_cardPlaces[this - gMDRenderer.vertexBuffers].generation = 0;      // port
    SetDirectAccess(0);
    return 1;
}

// 0x004e96a0 [inferred name]. The same for a storage the caller already has.
int cPS2VertexBuffer::AttachStorage(sPCVertexStorage *storage, unsigned flags, int vertices, int uvCount, int dynamic)
{
    cSourceVertexBuffer::Setup(flags, vertices, uvCount, 4);
    m_modifiable = dynamic;
    m_storage = storage;
    m_storage->AllocateVertices(vertices, &m_storageFirst, &m_data);
    m_revision = 0;
    s_cardPlaces[this - gMDRenderer.vertexBuffers].generation = 0;      // port
    SetDirectAccess(0);
    return 1;
}

// 0x004e9d00 (slot 5). Read all vertices back into a source buffer with the same layout.
void cPS2VertexBuffer::Copy(cSourceVertexBuffer &source)
{
    if (Open(0, GetNumVertices(), 0, 0) == 1) {
        char *destination = source.m_data;
        int bytes = GetNumVertices() * GetVertexSize();
        fmemcpy(destination, GetVertexOffset(0), (size_t)bytes);
        Close(0);
    }
}

// 0x004ea080 [inferred PC-only storage name]. Set up the storage for one vertex format; the local copy
// holds at least 64 KB (256 KB with the large-storage setting).
int sPCVertexStorage::Allocate(unsigned flags, int vertices, int uvCount, int dynamicUse)
{
    allocated = 1;
    references = 0;
    fvf = gMDRenderer.GetVertexFVF(flags, uvCount);
    vertexSize = gMDRenderer.GetFVFVertexSize(fvf);
    dynamic = (unsigned int)dynamicUse;
    int minimum = g_screenSize->largeVertexStorage == 1 ? 0x40000 : 0x10000;
    int bytes = vertexSize * vertices;
    totalBytes = bytes > minimum ? bytes : minimum;
    freeBytes = totalBytes;
    usedVertices = 0;
    cApplication::GetApp()->eMemUsedWillChange();
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    localCopy = (char *)memory->GetMemoryHigh((size_t)totalBytes, "Local copy of vertex buffer");
    return 1;
}

// 0x004ea360 [inferred PC-only storage name]. Take the memory for one shared index storage.
int sPCBufferAllocation::Initialise(int bytes)
{
    references = 0;
    freeBytes = bytes;
    totalBytes = bytes;
    cApplication::GetApp()->eMemUsedWillChange();
    data = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)bytes, "D3D buffer allocation");
    next = data;
    return 1;
}

// 0x004ea3b0 [inferred PC-only storage name]. Hand out the next `bytes` and count the user.
void sPCBufferAllocation::Reserve(int bytes, char **result)
{
    *result = next;
    next += bytes;
    freeBytes -= bytes;
    ++references;
}
