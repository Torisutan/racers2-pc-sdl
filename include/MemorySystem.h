#ifndef LR2_MEMORYSYSTEM_H
#define LR2_MEMORYSYSTEM_H

// Memory.cpp / cMemorySystem — engine heap allocator.
// (Named MemorySystem.h, not memory.h, to avoid colliding with the CRT <memory.h>.)
// PS2 oracle: class cMemorySystem in Memory.cpp (LR2.MAP); query with
//   python tools/ps2_query.py class cMemorySystem
// PC anchors (Ghidra): InternalMalloc FUN_004a41d0, alloc wrapper FUN_004a4050,
//   FindBestBlockHigh FUN_004a44f0, FindBestBlock FUN_004a44c0,
//   InternalFixgpCurr FUN_004a4480.

// Free-block header. Blocks are 16-byte aligned and the user payload begins at
// header+16, so the header is 16 bytes. Offsets are confirmed from the PC
// disassembly of the allocator cluster:
//   +0  link0  : second free-list link (InternalMalloc *piVar3 / FindBestBlock walk)
//   +4  link1  : free-list link walked by FindBestBlockHigh
//   +8  size   : block size in 16-byte units
//   +12 pad    : present for the 16-byte stride; exact use TODO (confirm in Ghidra)
struct header {
    header   *link0;   // +0
    header   *link1;   // +4
    unsigned  size;    // +8
    unsigned  pad;     // +12  TODO: confirm
};

// File-scope heap globals (PS2: gp* statics in Memory.cpp). PC absolute addresses noted.
// Names are masked in byte-matching; offsets/usage are what matter.
extern header *gpHeaders;       // 0x00578c58  first free block (FindBestBlock wraps to it)
extern header *gpHighHeaders;   // 0x00578c5c  last free block (FindBestBlockHigh walks down from it)
extern header *gpCurr;          // 0x00578c98  current high block (confirmed: InternalFixgpCurr adjusts this)

class cMemorySystem {
public:
    cMemorySystem();                          // FUN_004a3f80 (heap init)
    static cMemorySystem *GetMemorySys();     // FUN_004a3ed0 (lazy singleton)
    // 0x00578c9c -- PS2 `MemorySystemOK__13cMemorySystem` (.sbss, 4 bytes, Memory.cpp).
    // Was two free globals for one object: `gMemorySystemOK` (Memory.cpp) and
    // `gListReallocFlag` (ObjectControl.cpp, checked after GetMemorySys()).
    static int MemorySystemOK;

    // --- Data layout (partial, reconstructed from the PC heap-init FUN_004a3f80 and
    //     InternalMalloc FUN_004a41d0; offsets confirmed, names/types TODO) ---
    void     *heapStart;     // +0x00
    void     *heapEnd;       // +0x04
    unsigned  field08;       // +0x08  (= heapStart again at init)
    unsigned  field0c;       // +0x0c  (init 0)
    unsigned  heapSize;      // +0x10
    unsigned  freeSpace;     // +0x14  (decremented in InternalMalloc)
    unsigned  blockCount;    // +0x18  (decremented in InternalMalloc)
    // volatile: the guard is there for other threads, its message says "Thread overlap, make this wait till its ok". It is
    // read into a register before the compare (0x004a3f33), as cController::state is.
    volatile int inFunction; // +0x1c  (EnterFunction/ExitFunction re-entrancy guard)
    int       engineShutdown;// +0x20  (set => alloc/free fall back to the CRT)

    // Leaf free-list helpers. `this` is unused by these (they operate on the
    // passed list head plus file-scope heap globals), but they are real member
    // functions on PS2, so they compile __thiscall here exactly as the OG does.
    header *FindBestBlockHigh(header **ppList, unsigned want);
    header *FindBestBlock(header **ppList, unsigned want);
    void    InternalFixgpCurr();
    void    InternalBlockInit(unsigned char *blk, unsigned char *end, unsigned int n);

    // Re-entrancy guard (this+0x1c). Each errors via the engine log on a bad transition.
    void    EnterFunction();   // FUN_004a3f30
    void    ExitFunction();    // FUN_004a3f60

    // Tier 2: allocator core (callees above).
    void   *InternalMalloc(unsigned size, unsigned low);   // FUN_004a41d0
    void    InternalFree(void *ptr);                        // FUN_004a4350 (coalescing free)
    void    FreeMemory(void *ptr);                          // FUN_004a4150 (free-side wrapper)
    void    SetEngineShutDown();                            // FUN_004a4040 (sets field0c; from ShutdownEngineCore)
    void   *GetMemory(unsigned size, char *name);           // FUN_004a40d0 (low, InternalMalloc high=0)
    void   *GetMemoryHigh(unsigned size, char *name);       // FUN_004a4050 (high, InternalMalloc high=1)
    void    ReadAllMemory();                                // 0x004a4530 (PS2 0x00200ca0) touches every byte
    unsigned FreeSpaceRemaining();                          // LR2.MAP, unused; return type [inferred]
    void    ShrinkBlock(void *ptr, unsigned size);          // LR2.MAP, unused; return type [inferred]
    void    ShrinkBlockHigh(void *ptr, unsigned size);      // LR2.MAP, unused; return type [inferred]
    void    InternalShrinkBlock(void *ptr, unsigned size, unsigned high);   // LR2.MAP, unused; return type, last name [inferred]
    // Next: heap init/ctor FUN_004a3f80.
};

#endif // LR2_MEMORYSYSTEM_H
