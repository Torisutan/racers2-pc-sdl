// Memory.cpp — cMemorySystem engine heap allocator (PC reconstruction).
// PS2 oracle: Memory.cpp / class cMemorySystem.  Byte-match target.
// Reconstructed leaf-up; see include/memory.h for layout/anchors.

#include "ObjectAt.h"
#include "MemorySystem.h"
#include "DebugHandling.h"
#include "MathsConstants.h"

// The malloc-failure format is ONE pooled entry shared by BOTH callers (the OG pushes 0x00549af8 at
// 0x004a40b2 and again at 0x004a4132).. Our text had a SPACE
// where the image has a COLON -- "Out of memory mallocing %d bytes" occurs 0 times in the whole
// image, "Out of memory mallocing:%zu bytes" exactly once at 0x00549af8.

// CRT free (OG FUN_0051aca8, __cdecl) — used when the engine heap is shut down.
#include <functional>
#include <stdlib.h>
#include "Application.h"   // cApplication::GetApp() @0x0049a760 -- the canonical static getter

header *gpHeaders = 0;   // 0x00578c58
header *gpHighHeaders = 0;   // 0x00578c5c
header *gpCurr = 0;   // 0x00578c98
int cMemorySystem::MemorySystemOK = 0;   // 0x00578c9c


// Cached singleton pointer (OG DAT_00578ca0). File-scope, zero-initialized.
static cMemorySystem *pMemSys;

// Low-level aligned allocator, oracle name GetSystemMemory(unsigned int,unsigned int)
// (LR2.MAP:13549, compiland "Debug Helper.cpp") at 0x004e7b90, __cdecl (size, alignment).
// [declared-only] HERE: the definition lives in src/debug/DebugHandling.cpp, the TU this tree already
// uses for the 0x4e7bxx runtime-helper cluster (ShowFatalMessageBox 0x004e7b50 is rowed there, DONE).
// The previous local name alignedMalloc was repo-local; replaced by the attested oracle name.
extern void *GetSystemMemory(unsigned size, unsigned align);   // 0x004e7b90 [declared-only]
// Heap globals set by the ctor. DEFINED HERE as their single LR2.MAP owner: the oracle puts
// both in .sbss of Memory.cpp (gpHeapStart 0x003A279C, gHeapSize 0x003A27A0, 4 bytes each)
// and Memory.obj is this TU's OG compiland. .sbss is zero-initialised and the ctor below
// assigns both, so a plain zero-initialised definition is the OG shape -- not a stub.
void     *gpHeapStart;             // 0x00578c64  (PS2 .sbss 0x003A279C)
unsigned  gHeapSize;               // 0x00578c68  (PS2 .sbss 0x003A27A0)

// Port: outside Windows each request gets a block of its own from the system. There a program that replaces operator new replaces it for
// every library it loads, and the graphics driver, which works in several threads, would take its memory from the one block of the game.
// The sanitizers (LR2_SANITIZE in CMakeLists.txt) need it too: inside the one block they could not see it if something writes past its end
// or reads what was never set. The one block, 50 MB, is not asked for then.
#if defined(LR2_SEPARATE_BLOCKS) || !defined(_WIN32)
static const bool separateBlocks = true;
#else
static const bool separateBlocks = false;
#endif

// cMemorySystem::cMemorySystem  (OG FUN_004a3f80, 0x004a3f80, 177 bytes)
// Allocate the engine heap (size from cApplication::memGetHeapSize, retrying smaller on
// failure), initialize the single free block, wire the free-list globals, then reserve and
// immediately free a (size-0x810) block to seed the low/high split.
cMemorySystem::cMemorySystem()
{
    field0c = 0;
    inFunction = 0;
    engineShutdown = 0;
    gpCurr = 0;
    if (separateBlocks) {
        heapStart = heapEnd = 0;
        heapSize = freeSpace = blockCount = 0;
        MemorySystemOK = 1;
        return;
    }

    unsigned size = cApplication::GetApp()->memGetHeapSize();   // slot 19 (+0x4c)
    heapStart = 0;
    while (1) {
        heapStart = GetSystemMemory(size, 16);
        if (heapStart)
            break;
        size -= 0x2000;
    }
    gpHeapStart = heapStart;
    gHeapSize = size;
    heapSize = size;
    heapEnd = (char *)heapStart + size;
    blockCount = 1;
    InternalBlockInit((unsigned char *)heapStart, (unsigned char *)heapEnd, heapSize);

    header *h = (header *)heapStart;
    gpHeaders = h;
    gpHighHeaders = h;
    gpCurr = h;
    h->link0 = 0;
    h->link1 = 0;
    freeSpace = h->size;

    void *reserved = InternalMalloc(size - 0x810, 1);
    if (reserved) {
        InternalFree(reserved);
        MemorySystemOK = 1;
    }
}

// cMemorySystem::ReadAllMemory  (OG 0x004a4530, 53 bytes; PS2 0x00200ca0, an empty body) -- touch every byte of the heap
// twice: upwards from the start, then downwards from the end, each byte read and written back. VC6 drops the write of a
// value just read, and with it the read, only after it has laid out the loops, so retail has the pointer steps alone.
void cMemorySystem::ReadAllMemory()
{
    char *start = (char *)heapStart;
    unsigned int size = heapSize;
    if (size == 0)      // port: there is no such block
        return;
    for (int pass = 0; pass < 2; pass++) {
        char *p = start + 1;
        for (unsigned int i = 1; i < size; i++) {
            char c = *p;
            *p++ = c;
        }
        char *end = (char *)heapEnd;
        p = end - 1;
        for (unsigned int i = 1; i < size; i++) {
            char c = *p;
            *p-- = c;
        }
    }
}

// cMemorySystem::GetMemorySys  (OG FUN_004a3ed0, 0x004a3ed0, 65 bytes)
// Lazy singleton: cache the address of a function-local static instance (whose guarded
// construction the compiler emits) the first time through.
cMemorySystem *cMemorySystem::GetMemorySys()
{
    if (pMemSys == 0) {
        static cMemorySystem MemSys;   // guarded ctor + atexit dtor (compiler-generated)
        pMemSys = &MemSys;
    }
    return pMemSys;
}

#if !defined(LR2_SEPARATE_BLOCKS) && defined(_WIN32)
// ::operator new  (OG FUN_004a4190, 0x004a4190, 23 bytes)
void *operator new(size_t size)
{
    return cMemorySystem::GetMemorySys()->GetMemoryHigh(size, "Memory for New");
}

// ::operator delete  (OG FUN_004a41b0, 0x004a41b0, 18 bytes)
void operator delete(void *ptr) noexcept
{
    cMemorySystem::GetMemorySys()->FreeMemory(ptr);
}

void operator delete(void *ptr, size_t) noexcept
{
    cMemorySystem::GetMemorySys()->FreeMemory(ptr);
}
#endif

// cMemorySystem::FindBestBlockHigh  (OG FUN_004a44f0, 0x004a44f0, 25 bytes)
// Walk the free list from *ppList via link1, return the first block whose size
// is >= want (unsigned), or null if the list ends first.  `this` is unused.
header *cMemorySystem::FindBestBlockHigh(header **ppList, size_t want)
{
    header *p = *ppList;
    do {
        if (p->size >= want)
            return p;
        p = p->link1;
    } while (p != 0);
    return p;   // null
}

// cMemorySystem::FindBestBlock  (OG FUN_004a44c0, 0x004a44c0, 42 bytes)
// Walk the high free list from *ppList via link0 (header+0), wrapping back to
// gpHeaders at the end, until a block of size >= want is found or the walk
// returns to the starting node (full circle => null).  `this` unused.
//
// Byte-match under pack/8943 /O2 (17/17). NOTE: reference gpHeaders DIRECTLY in the wrap
// branch (no explicit `wrap` local) — that lets the compiler hoist it into esi with `want` in
// edx, matching the OG's register allocation. Forcing a `wrap` local reverses esi/edx.
header *cMemorySystem::FindBestBlock(header **ppList, size_t want)
{
    header *head = *ppList;
    header *p = head;
    do {
        if (p->size >= want)
            return p;
        p = p->link0;
        if (p == 0)
            p = gpHeaders;
    } while (p != head);
    return 0;
}

// cMemorySystem::InternalFixgpCurr  (OG FUN_004a4480, 0x004a4480, 57 bytes)
// Re-seat gpCurr onto a valid node of the address-ordered high free list. Walk from
// gpHeaders via link0; snap gpCurr to the node it falls at/after, or to the last
// node if it runs off the end.  void / no args; `this` unused.
void cMemorySystem::InternalFixgpCurr()
{
    header *node = gpHeaders;
    header *cur  = gpCurr;
    header *prev;
    do {
        if (node->link0 != 0) {
            if (cur >= node && cur < node->link0) {
                gpCurr = node;
                return;
            }
        } else {
            if (node >= cur) {
                gpCurr = node;
                return;
            }
        }
        prev = node;
        node = node->link0;
    } while (node != 0);
    gpCurr = prev;
}

// cMemorySystem::InternalBlockInit  (OG FUN_004a4510, 0x004a4510, 30 bytes)
// Initialize a free block header: set its size (in 16-byte units) and null both links.
// `end` (second arg) and `this` are unused.
void cMemorySystem::InternalBlockInit(unsigned char *blk, unsigned char * /*end*/, unsigned int n)
{
    header *h = ObjectAt<header>(blk);
    h->size  = n / sizeof(header);
    h->link0 = 0;
    h->link1 = 0;
}

// cMemorySystem::EnterFunction  (OG FUN_004a3f30, 0x004a3f30, 33 bytes)
// Guard against a second thread: entering while already inside is an error -> log it, then mark inside.
void cMemorySystem::EnterFunction()
{
    if (inFunction == 1)
        Fatal("Thread overlap, make this wait till its ok");
    inFunction = 1;
}

// cMemorySystem::ExitFunction  (OG FUN_004a3f60, 0x004a3f60, 32 bytes)
// Re-entrancy guard: exiting while not inside is a mismatch -> log it, then mark outside.
void cMemorySystem::ExitFunction()
{
    if (inFunction == 0)
        Fatal("Exiting function without entering???");
    inFunction = 0;
}

// cMemorySystem::InternalMalloc(unsigned int, unsigned int)  (OG 0x004a41d0, 0x177; PS2 0x00200740) -- take `size`
// bytes, plus a header, off the free list. low != 0 (GetMemory's path on PS2) searches upwards from gpCurr and hands
// out the start of the block it finds; low == 0 searches down from gpHighHeaders and hands out the end. Fewer than two
// spare units: the whole block leaves the list. Returns the memory behind the header, or 0.
void *cMemorySystem::InternalMalloc(size_t size, unsigned low)
{
    const size_t wanted = (size + sizeof(header) - 1) / sizeof(header) + 1;

    header *block;
    if (low)
        block = FindBestBlock(&gpCurr, wanted);
    else
        block = FindBestBlockHigh(&gpHighHeaders, wanted);
    if (block == 0)
        return 0;

    const unsigned n = (unsigned)wanted;   // not more than the size of the block
    unsigned total = block->size;
    unsigned rest = total - n;
    if (rest <= 1) {
        if (low) {
            gpCurr = gpCurr->link0;
            if (gpCurr == 0)
                gpCurr = gpHeaders;
        } else {
            InternalFixgpCurr();
        }
        if (block->link1 != 0)
            block->link1->link0 = block->link0;
        else
            gpHeaders = block->link0;
        if (block->link0 != 0)
            block->link0->link1 = block->link1;
        else
            gpHighHeaders = block->link1;
        block->link0 = 0;
        block->link1 = 0;
        if (block == gpCurr)
            InternalFixgpCurr();
        blockCount--;
        freeSpace -= total;
        return block + 1;
    }

    header *ret;
    if (low) {
        ret = block;
        block += n;
        block->size = ret->size - n;
        block->link0 = ret->link0;
        block->link1 = ret->link1;
        ret->size = n;
        ret->link0 = 0;
        ret->link1 = 0;
        if (block->link1 == 0)
            gpHeaders = block;
        else
            block->link1->link0 = block;
        if (block->link0 != 0)
            block->link0->link1 = block;
        else
            gpHighHeaders = block;
        gpCurr = block;
        gpCurr = gpCurr->link0;
        if (gpCurr == 0)
            gpCurr = gpHeaders;
    } else {
        ret = block + rest;
        block->size = rest;
        ret->size = n;
        ret->link0 = 0;
        ret->link1 = 0;
    }
    freeSpace -= n;
    return ret + 1;
}

// cMemorySystem::FreeMemory  (OG FUN_004a4150, 0x004a4150, 57 bytes)
// Free-side wrapper: if the engine heap is shut down, hand the pointer to the CRT;
// otherwise guard the free with Enter/ExitFunction around InternalFree.
// Port: where the memory lies decides, not engineShutdown. That is also set while a movie plays, and what is freed then may have been taken
// before: the list of a renderer that starts again because the graphics card was lost.
void cMemorySystem::FreeMemory(void *ptr)
{
    if (separateBlocks || std::less<void *>()(ptr, heapStart) || !std::less<void *>()(ptr, heapEnd)) {
        free(ptr);
        return;
    }
    EnterFunction();
    InternalFree(ptr);
    ExitFunction();
}

// cMemorySystem::SetEngineShutDown  (OG FUN_004a4040, 0x004a4040, 8 bytes)
// Called from ShutdownEngineCore (0x004f6367). Sets the field0c flag.
// TODO: confirm the PS2 name and how field0c (+0x0c) relates to the CRT-fallback flag
// engineShutdown (+0x20) checked by the alloc/free wrappers.
void cMemorySystem::SetEngineShutDown()
{
    field0c = 1;
}

// cMemorySystem::GetMemory  (OG FUN_004a40d0, 0x004a40d0, 126 bytes)
// Public low-heap allocate: CRT malloc if shut down; otherwise guard InternalMalloc(_,0)
// with Enter/ExitFunction and, on failure, emit diagnostics (an extra line in the editor).
// `name` is unused (kept for the ABI / RET 8).
void *cMemorySystem::GetMemory(size_t size, const char * /*name*/)
{
    if (engineShutdown || separateBlocks)
        return malloc(size);
    EnterFunction();
    size_t aligned = (size + 15) & ~(size_t)15;
    void *p = InternalMalloc(aligned, 0);
    if (cApplication::GetApp()->IsEditor() && p == 0)
        Fatal("Out of memory");
    if (p == 0)
        MyPrintf("Out of memory mallocing:%zu bytes", aligned);
    ExitFunction();
    return p;
}

// cMemorySystem::InternalFree  (OG FUN_004a4350, 0x004a4350, 301 bytes)
// Return a block (ptr-0x10) to the address-ordered doubly-linked free list (link0=next,
// link1=prev, head gpHeaders/gpHighHeaders) and coalesce with an adjacent predecessor
// (`node`) and/or successor (`next`). Blocks are sized in 16-byte units at header+8.
void cMemorySystem::InternalFree(void *ptr)
{
    header *block = (header *)ptr - 1;
    header *node = gpHeaders;
    header *next = node->link0;
    header **pp = &gpHeaders;
    freeSpace += block->size;

    // Find the insertion point: `node` is the last header below `block` in address order.
    while (1) {
        if (block < next || next == 0)
            break;
        pp = &node->link0;
        node = node->link0;
        next = node->link0;
    }

    if (block > node) {
        block->link1 = node;
        block->link0 = next;
        node->link0 = block;
        if (next != 0)
            next->link1 = block;
        else
            gpHighHeaders = block;
    } else {
        block->link1 = node->link1;
        block->link0 = node;
        *pp = block;
        node->link1 = block;
    }
    blockCount++;

    header *nodeEnd = node + node->size;
    header *blockEnd = block + block->size;
    if (nodeEnd == block && blockEnd == next) {
        // Both neighbours are free: merge node + block + next.
        node->link0 = next->link0;
        if (next->link0 != 0)
            next->link0->link1 = node;
        node->size += block->size + next->size;
        blockCount -= 2;
        if (node->link0 == 0)
            gpHighHeaders = node;
        InternalFixgpCurr();
    } else if (nodeEnd == block) {
        node->link0 = block->link0;
        if (block->link0 != 0)
            block->link0->link1 = node;
        node->size += block->size;
        blockCount--;
        if (node->link0 == 0)
            gpHighHeaders = node;
        InternalFixgpCurr();
    } else if (blockEnd == next) {
        block->link0 = next->link0;
        if (next->link0 != 0)
            next->link0->link1 = block;
        else
            gpHighHeaders = block;
        block->size += next->size;
        blockCount--;
        InternalFixgpCurr();
    } else if (blockEnd == node) {
        block->link0 = node->link0;
        if (node->link0 != 0)
            node->link0->link1 = block;
        else
            gpHighHeaders = block;
        block->size += node->size;
        blockCount--;
        InternalFixgpCurr();
    } else {
        InternalFixgpCurr();
    }
}

// cMemorySystem::GetMemoryHigh  (OG FUN_004a4050, 0x004a4050, 126 bytes)
// Mirror of GetMemory but allocates from the high heap: InternalMalloc(aligned, 1).
void *cMemorySystem::GetMemoryHigh(size_t size, const char * /*name*/)
{
    if (engineShutdown || separateBlocks)
        return malloc(size);
    EnterFunction();
    size_t aligned = (size + 15) & ~(size_t)15;
    void *p = InternalMalloc(aligned, 1);
    if (cApplication::GetApp()->IsEditor() && p == 0)
        Fatal("Out of memory");
    if (p == 0)
        MyPrintf("Out of memory mallocing:%zu bytes", aligned);
    ExitFunction();
    return p;
}
