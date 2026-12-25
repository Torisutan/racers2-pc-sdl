#ifndef LR2_RENDERCACHE_H
#define LR2_RENDERCACHE_H
#include "LayoutCheck.h"

#include "RenderEnums.h"

// Name from PAL cRenderer::RenderLink(cRenderLink&); fields inferred from cache Add.
struct cRenderLink {
    eRenderType type;
    cRenderLink *next;
    void *context;
    void *object;
};

// LR2.MAP names all four classes and their methods. PC has a leading vptr;
// PAL places it at the end. Three 0x28-byte objects occupy renderer+4..+0x7c.
struct cRenderCache {
    virtual void Add(eRenderType, void *, void *, int) = 0;
    virtual void Render() = 0;
    virtual ~cRenderCache() = default;

    // Sorted caches store list heads; grouped caches store addresses of order-table heads.
    union {
        cRenderLink **lookupTable;      // +04, cSortedRenderCache::Add
        cRenderLink ***groupLookupTable;// +04, cGroupedRenderCache::Add
    };
    cRenderLink **orderTable;  // +08
    cRenderLink *pool;         // +0c
    int field10;                   // +10, role not yet recovered
    int field14;                   // +14, sorting shift
    int capacity;                  // +18
    int tableSize;                 // +1c
    int count;                     // +20
    int groupCount;                // +24

    cRenderCache() : lookupTable(0), orderTable(0), pool(0), capacity(0), tableSize(0) {}   // PC 0x4abdb0, PAL 0x207480
    void Initialise(int, int, int, int); // PC 0x4bd5f0
    void Shutdown();                    // PC 0x4bd6d0
    void Clear();                       // PC 0x4bd710, PAL 0x2f6120
};

struct cSortedRenderCache : cRenderCache {
    virtual void Add(eRenderType, void *, void *, int); // PC 0x4bd770
    virtual void Render();                            // PC 0x4bd870
};

struct cGroupedRenderCache : cRenderCache {
    virtual void Add(eRenderType, void *, void *, int); // PC 0x4bd7c0
    virtual void Render();                            // PC 0x4bd8c0
};

struct cShadowRenderCache : cRenderCache {
    virtual void Add(eRenderType, void *, void *, int); // PC 0x4bd830
    virtual void Render();                            // PC 0x4bd900
};

LR2_CHECK(sizeof(cRenderCache) == 0x28);
LR2_CHECK(sizeof(cRenderLink) == 0x10);

#endif
