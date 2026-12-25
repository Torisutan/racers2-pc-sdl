#ifndef LR2_PARTITIONERMOBILE_H
#define LR2_PARTITIONERMOBILE_H

// scPartitionerMobile.cpp — the mobile sweep-and-prune set. PS2 oracle: scPartitionerMobile.cpp
// (19 functions, 3 data). PC cluster ~0x00507be0-0x00508400.
//
// NAMING: the two axis lists are scXSpanList and scZSpanList, attested in LR2.MAP. An earlier
// reconstruction called them scSweepAxis/scSweepAxisX/scSweepAxisY -- all three are fabricated (the
// oracle has zero methods under those names), and the second axis is Z, not Y.
//
// The whole 0x70-byte layout is derived from scPartitionerMobile::scPartitionerMobile (0x00507d10),
// which constructs each sub-object in place at a known offset and stores its two pointer args at the
// tail. Nothing here is size-padding guesswork.

#include "PartitionerList.h"

struct Vector;
struct scPartitionerInfo;
struct scInfoList;
struct cCollisionInfo;

// scTest - one candidate PAIR produced by an axis sweep: the two object tags being tested, held as a
// pair of 16-bit fields. LAYOUT ATTESTED BY THE BYTES, five ways: the two-int ctor (0x005077e0) writes
// a WORD at +2 and a WORD at +0; the default ctor (0x005077b0) zeroes exactly those two words;
// GetObj0 (0x00507890) reads the word at +0 and GetObj1 (0x005078a0) the word at +2; GetTest
// (0x005078b0) reads the whole 32-bit word at +0 -- both halves packed -- and the three comparison
// operators (0x00507800 / 0x00507830 / 0x00507860) compare THAT packed word. sizeof = 4.
//
// The UNION SPELLING is a reconstruction choice, not an oracle fact: the bytes need a 32-bit read at
// +0 AND 16-bit writes at +0/+2, which any of {union, two ushorts + a cast, a bitfield pair} gives.
// TODO: the original spelling is unrecoverable from LR2.MAP (it attests only the ACCESSOR symbols
// GetObj0__6scTestCFv / GetObj1__6scTestCFv / GetTest__6scTestCFv, MAP:10750/10751/10747) -- the
// FIELD names obj0/obj1 are those accessor names, and they are the names t691 evidence already used.
//
// The two-int ctor canonically ORDERS the pair: obj0 = the smaller argument, obj1 = the larger.
struct scTest {
    union {
        int packed;                                    // +0x00  the ordering key
        struct { unsigned short obj0, obj1; } pair;    // +0x00 / +0x02
    };

    scTest();                                     // 0x005077b0  __ct__6scTestFv      (MAP:10742)
    scTest(int first, int second);                // 0x005077e0  __ct__6scTestFii     (MAP:10745)
    scTest(int value);                            // 0x005077c0  __ct__6scTestFi      (MAP:10743)
    // Each operator calls GetTest TWICE -- once per operand -- and compares the two packed words with
    // setcc: SETL / SETGE / SETE. Return type is NOT in the mangled oracle name; `int` is what the
    // bodies agree with (a zero-extended 0/1 in eax via xor ecx,ecx / setcc cl / mov eax,ecx).
    // TODO: return type unrecoverable from the oracle; `int` chosen as the faithful form.
    int operator <(const scTest &other) const;    // 0x00507800  __lt__6scTestCFRC6scTest (MAP:10746)
    int operator >=(const scTest &other) const;   // 0x00507830  __ge__6scTestCFRC6scTest (MAP:10748)
    int operator ==(const scTest &other) const;   // 0x00507860  __eq__6scTestCFRC6scTest (MAP:10749)
    int GetTest() const;                          // 0x005078b0  GetTest__6scTestCFv  (MAP:10747)
    // ACCESSORS for the two halves. Return type is NOT in the mangled oracle name; `int` is what the
    // BODIES decide -- each zero-extends ONE 16-bit read into eax (`33 c0 | 66 8b 01`), and only a
    // 32-bit return forces the `xor eax,eax`: an `unsigned short` return lets /O2 drop it (both shapes
    // compiled under the pinned variant to settle this). GetTest (0x005078b0) reads the whole word.
    int GetObj0() const;                          // 0x00507890  GetObj0__6scTestCFv  (MAP:10750)
    int GetObj1() const;                          // 0x005078a0  GetObj1__6scTestCFv  (MAP:10751)
    // The one-int MUTATOR. It has NO PC address of its own: its body is byte-identical to every
    // "store my single argument at this+0" thiscall setter in the image, so /OPT:ICF folded it onto
    // 0x0047c260 (ledger row cScriptActor::SetSkeleton), and that fold is what scTest::scTest(int)
    // calls below. INFERRED, not attested by an addressed MAP line: Reset__6scTestFi (MAP:10744) is
    // the only int-taking scTest mutator in the compiland and status.json rows no address for it.
    void Reset(int value);                        // Reset__6scTestFi (MAP:10744), folded, no PC row
};

// Free helper of the same compiland (FoundValue__FiPiPi, MAP:10769; PS2-INLINED -- there is no
// addressed .text line, so its ledger ps2_addr is EMPTY BY REASON OF INLINING). PC body 0x00507d90,
// 0x24 bytes: no `this` (all three args come off the stack) and a bare `ret`; the single call site,
// inside MergeMatchingValues(int*,int*,int*,int*,int*), cleans `add esp,0xc`, which pins the arity.
int FoundValue(int value, int *begin, int *end);

// Write the values of [begin, end) that also occur in [otherBegin, otherEnd) to `out`; returns how many.
// `out` may be `begin`. LR2.MAP MergeMatchingValues__FPiPiPiPiPi.
int MergeMatchingValues(int *out, int *begin, int *end, int *otherBegin, int *otherEnd);   // 0x00507dc0

// The per-frame candidate set an axis sweep collects. 0x20 bytes; fields not yet mapped. The name is
// attested by the PS2 signature scXSpanList::Intersect(scTestList*) (0x002cb9b0). Two instances live
// in scPartitionerMobile at +0x28 and +0x48, both built by the shared ctor 0x005078c0.
// PS2 names the node type scNode32 (scList32::InsertItem(int, scNode32*&), PS2 0x002cb270).
struct scNode32 {
    int value;    // +0x00
    int next;     // +0x04  index of the next node; 0xffff = the end
};

// A list of ints kept in ascending order in one node buffer: scList16 (ScMesh.h) with 32-bit links. The scTestList
// ctor inlines its set-up ("New scList32."). Member names [inferred].
struct scList32 {
    scNode32  head;         // +0x00  only its link is used
    scNode32 *nodes;        // +0x08  capacity nodes, "high" heap
    scNode32 *sentinel;     // +0x0c  &nodes[0xffff]
    int       count;        // +0x10
    int       capacity;     // +0x14
    int       unique;       // +0x18  InsertItem refuses a value the list already has

    int IsEmpty() const { return count == 0; }
    int IsFull() const { return count >= capacity; }
    // Take the next free node and link it behind `previous`. [inferred]
    void InsertAfter(scNode32 *previous, int value)
    {
        int next = previous->next;
        previous->next = count;
        nodes[count].next = next;
        nodes[count].value = value;
        count++;
    }
    // Insert a value in order, searching from the cursor on and leaving the cursor in front of it. 0 if a unique
    // list already has the value or the list is full. PS2 InsertItem__8scList32FiRP8scNode32 0x002cb270; inlined
    // in scTestList::AddNewTest.
    int InsertItem(int value, scNode32 *&cursor)
    {
        if (IsEmpty()) {
            if (IsFull())
                return 0;
            InsertAfter(&head, value);
            return 1;
        }
        scNode32 *node = &nodes[cursor->next];
        int found;
        while (node != sentinel && (found = node->value) < value) {
            cursor = &nodes[cursor->next];
            node = &nodes[node->next];
        }
        if (found == value && unique)
            return 0;
        if (IsFull())
            return 0;
        InsertAfter(cursor, value);
        return 1;
    }
};

struct scTestList : scList32 {
    scInfoList *master;     // +0x1c  GetObject/GetInfo forward here
                            // sizeof = 0x20
    // 0x00507a80 (PS2 0x002cb3d0). Both lists are sorted by the packed pair; every pair found in both goes to
    // the collision manager.
    void Intersect(const scTestList &other) const;
    int  AddNewTest(int first, int second);         // 0x00507910 (LR2.MAP AddNewTest__10scTestListFii)
    int  CanCollide(int first, int second);         // 0x00507a00 (LR2.MAP CanCollide__10scTestListFii)
    scTestList(int capacity, scInfoList *master);   // 0x005078c0 [DONE base]  [inferred: arg roles from the
    // The two forwarders to the MASTER scInfoList held at +0x1c: each loads that pointer and passes
    // the index straight through (0x00507bc0 -> scInfoList::GetObject, 0x00507bd0 -> scInfoList::GetInfo).
    void *GetObject(int index) const;               // 0x00507bc0  GetObject__10scTestListCFi (MAP:17069, PS2 0x002cb570)
    void *GetInfo(int index) const;                 // 0x00507bd0  .mwcats_GetInfo__10scTestListCFi (MAP:10728)
                                                    //   mobile ctor's (arg1, arg3) push order]
};

// One sweep-and-prune axis: an scListPtr sorted along that axis, plus a back-pointer to the master
// list. The ctor (0x00507be0) passes a NULL comparator to the scListPtr base and overrides Update
// instead -- so these lists are not maintained by the base's comparator sort.
struct scXSpanList : scListPtr {
    scInfoList *master;                          // +0x10  (stored by the ctor from its first arg)

    scXSpanList(scInfoList *master, scNodeBuffer *buffer); // 0x00507be0 [DONE base] vtable 0x005375cc
    virtual void Update(scNodePtr *node);        // vtable[1] override -> 0x00508010
    scNodePtr *AddInfo(scPartitionerInfo *info);   // 0x00508330  returns the node swapped last
    int   CanCollide(scNodePtr *a, scNodePtr *b);  // 0x00507c20  CanCollide__11scXSpanListFP9scNodePtrP9scNodePtr
    void Remove(scNodePtr *node);                // 0x00507ca0 (ICF-folded with scZSpanList::Remove)
    // The four bound accessors + the tag accessor read straight out of the scPartitionerInfo that
    // node->item points at; the retail bodies (0x00507c10/0x00507c90/0x00507ce0/0x00507cf0) differ
    // ONLY in that field's displacement. MIN/MAX roles: CalculateBoundingSquare (0x004fb6e0) writes
    // +0x1c/+0x20 with FSUBR (centre - extent = MIN) and +0x24/+0x28 with FADD (centre + extent = MAX).
    float GetXmin(scNodePtr *node);              // 0x00507c10  minX (+0x1c)
    float GetXmax(scNodePtr *node);              // 0x00507c90  maxX (+0x24)
    int   GetInfoTag(scNodePtr *node);           // 0x00507d00  tag (+0x8), ICF-folded with scZSpanList::GetInfoTag
    void Intersect(scTestList *tests);           // 0x00507ef0 [PS2 0x002cb9b0]
    int  Intersect(scPartitionerInfo *info, int *out, int max); // 0x00508290 [PS2 0x002cc260]
};

// vtable 0x005375d4: [0] = 0x005075e0 (inherits scListPtr::Add), [1] = 0x00508100 (own Update).
struct scZSpanList : scListPtr {
    scInfoList *master;                          // +0x10

    scZSpanList(scInfoList *master, scNodeBuffer *buffer); // 0x00507cb0 [DONE base] vtable 0x005375d4
    virtual void Update(scNodePtr *node);        // vtable[1] override -> 0x00508100
    scNodePtr *AddInfo(scPartitionerInfo *info);   // 0x005083e0
    int   CanCollide(scNodePtr *a, scNodePtr *b);  // 0x00507c20, ICF-folded with scXSpanList::CanCollide
    void Remove(scNodePtr *node);                // 0x00507ca0 (ICF-folded with scXSpanList::Remove)
    float GetZmin(scNodePtr *node);              // 0x00507ce0  minZ (+0x20)
    float GetZmax(scNodePtr *node);              // 0x00507cf0  maxZ (+0x28)
    int   GetInfoTag(scNodePtr *node);           // 0x00507d00  tag (+0x8), ICF-folded with scXSpanList::GetInfoTag
    void Intersect(scTestList *tests);           // 0x00507f80 [PS2 0x002cbc30]
    int  Intersect(scPartitionerInfo *info, int *out, int max); // 0x005081f0 [PS2 0x002cc150]
};

struct scPartitionerMobile {
    scXSpanList   xList;      // +0x00
    scZSpanList   zList;      // +0x14
    scTestList    tests0;     // +0x28  [inferred: two instances, individual roles unattested --
    scTestList    tests1;     // +0x48   they cannot be an array member, since the OG ctor passes
                              //         (capacity, master) to each]
    scNodeBuffer *pool;       // +0x68
    scInfoList   *master;     // +0x6c
                              // sizeof = 0x70

    scPartitionerMobile(int capacity, scNodeBuffer *pool, scInfoList *master); // 0x00507d10 [DONE base]
    void  Intersect();                                                    // 0x00507d60
    // `out` holds its capacity in its first int on entry; filled with the cAtomPhysics * of every mobile whose
    // square overlaps info's. Returns how many.
    int   GetMobilesInArea(scPartitionerInfo *info, void *out);           // 0x00507e10
    unsigned RayIntersect(scPartitionerInfo *info, const Vector &a, const Vector &dir,
                          cCollisionInfo &ci);                            // 0x00507e60
};

#endif // LR2_PARTITIONERMOBILE_H
