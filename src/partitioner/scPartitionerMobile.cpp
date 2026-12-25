// scPartitionerMobile.cpp — the mobile sweep-and-prune (PC reconstruction). PS2 oracle:
// scPartitionerMobile.cpp.
// See include/PartitionerMobile.h for layout/anchors. Backend: base.

#include "PartitionerMobile.h"
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys()->GetMemoryHigh (the scTestList node buffer)
#include "PartitionerInfo.h"   // scPartitionerInfo: tag @+0x8, minX/minZ/maxX/maxZ @+0x1c/0x20/0x24/0x28
#include "CollisionSystem.h"   // scCollisionManager, cCollisionObject
#include "Partitioner.h"      // the complete scInfoList type: scTestList::GetObject/GetInfo forward to it
#include "MathsConstants.h"
#include "MobilePhysics.h"   // cAtomPhysics::m_collObj

// The GetMemoryHigh() tag of the scTestList node buffer. ONE CHARACTER differs: ours ended in a COLON ("New scList32:",
// 0 occurrences image-wide), the image ends in a FULL STOP at 0x0054c0f0 (1 occurrence, pushed at
// 0x005078d2).

// Exchange two pointers.  [inferred] name
template <class T> inline void Swap(T *&a, T *&b)
{
    T *old = a;
    a = b;
    b = old;
}

// The bodies that call the small accessors come first: retail calls those accessors, and VC6 inlines any body it
// has already seen.

// scXSpanList::Intersect(scTestList*)  (OG 0x00507ef0, 0x84 bytes; PS2 0x002cb9b0) -- sweep the axis:
// collect every pair of mobiles whose X spans overlap and whose groups may collide. Stops when the test list is full.
void scXSpanList::Intersect(scTestList *tests)
{
    tests->count = 0;
    tests->head.next = 0xffff;
    for (scNodePtr *node = head; node != 0; node = node->next) {
        float max = GetXmax(node);
        for (scNodePtr *other = node->next; other != 0; other = other->next) {
            if (GetXmin(other) > max)
                break;
            if (CanCollide(node, other)) {
                if (!tests->AddNewTest(GetInfoTag(node), GetInfoTag(other)))
                    return;
            }
        }
    }
}

// scZSpanList::Intersect(scTestList*)  (OG 0x00507f80, 0x84 bytes; PS2 0x002cbc30) -- sweep the axis:
// collect every pair of mobiles whose Z spans overlap and whose groups may collide. Stops when the test list is full.
void scZSpanList::Intersect(scTestList *tests)
{
    tests->count = 0;
    tests->head.next = 0xffff;
    for (scNodePtr *node = head; node != 0; node = node->next) {
        float max = GetZmax(node);
        for (scNodePtr *other = node->next; other != 0; other = other->next) {
            if (GetZmin(other) > max)
                break;
            if (CanCollide(node, other)) {
                if (!tests->AddNewTest(GetInfoTag(node), GetInfoTag(other)))
                    return;
            }
        }
    }
}

// scZSpanList::Intersect(scPartitionerInfo*, int*, int)  (OG 0x005081f0, 0x93 bytes; PS2 0x002cc150) -- collect the
// physics object of every mobile whose Z span overlaps info's, at most `max` of them. Returns the count.
int scZSpanList::Intersect(scPartitionerInfo *info, cAtomPhysics **out, int max)
{
    cAtomPhysics **dst = out;
    cAtomPhysics **end = out + max;
    for (scNodePtr *node = head; node != 0; node = node->next) {
        float lo = GetZmin(node);
        float hi = GetZmax(node);
        if (info->maxZ < lo)
            break;
        if (hi >= info->minZ) {
            if (dst == end)
                break;
            *dst++ = ((cCollisionObject *)master->GetObject(GetInfoTag(node)))->m_atom;
        }
    }
    return (int)(dst - out);
}

// scXSpanList::Intersect(scPartitionerInfo*, int*, int)  (OG 0x00508290, 0x93 bytes; PS2 0x002cc260) -- collect the
// physics object of every mobile whose X span overlaps info's, at most `max` of them. Returns the count.
int scXSpanList::Intersect(scPartitionerInfo *info, cAtomPhysics **out, int max)
{
    cAtomPhysics **dst = out;
    cAtomPhysics **end = out + max;
    for (scNodePtr *node = head; node != 0; node = node->next) {
        float lo = GetXmin(node);
        float hi = GetXmax(node);
        if (info->maxX < lo)
            break;
        if (hi >= info->minX) {
            if (dst == end)
                break;
            *dst++ = ((cCollisionObject *)master->GetObject(GetInfoTag(node)))->m_atom;
        }
    }
    return (int)(dst - out);
}

// scTestList::AddNewTest(int, int)  (OG 0x00507910, 0xeb bytes) -- queue a pair if its groups may collide. 0 if the
// list is full.
int scTestList::AddNewTest(int first, int second)
{
    if (!CanCollide(first, second))
        return 1;
    scTest test(first, second);
    int value = test.GetTest();
    scNode32 *cursor = &head;
    return InsertItem(value, cursor);
}

// scTestList::CanCollide(int, int)  (OG 0x00507a00, 0x77 bytes) -- may the groups of two master-list tags collide?
int scTestList::CanCollide(int first, int second)
{
    return ((scPartitionerInfo *)GetInfo(first))->CanCollide((scPartitionerInfo *)GetInfo(second));
}

// scTestList::Intersect(const scTestList&) const  (OG 0x00507a80, 0x138 bytes; PS2 0x002cb3d0) -- hand every pair
// that is in both sorted lists to the collision manager.
void scTestList::Intersect(const scTestList &other) const
{
    if (IsEmpty() || other.IsEmpty())
        return;
    const scNode32 *node = &nodes[head.next];
    const scNode32 *otherNode = &other.nodes[other.head.next];
    scTest test;
    scTest otherTest(otherNode->value);
    while (node != sentinel) {
        test.Reset(node->value);
        if (test >= otherTest) {
            if (test == otherTest) {
                cCollisionObject *object0 = (cCollisionObject *)GetObject(test.GetObj0());
                cCollisionObject *object1 = (cCollisionObject *)GetObject(test.GetObj1());
                pCollisionManager->Intersect(object0, object1);
            } else {
                while (otherTest < test) {
                    otherNode = &other.nodes[otherNode->next];
                    if (otherNode == other.sentinel)
                        return;
                    otherTest.Reset(otherNode->value);
                }
                if (test == otherTest) {
                    cCollisionObject *object0 = (cCollisionObject *)GetObject(test.GetObj0());
                    cCollisionObject *object1 = (cCollisionObject *)GetObject(test.GetObj1());
                    pCollisionManager->Intersect(object0, object1);
                }
            }
        }
        node = &nodes[node->next];
    }
}

// scTestList::scTestList(int capacity, scInfoList *master)  (OG 0x005078c0, 0x49 bytes) — allocate the sorted
// test-node buffer (capacity*8 bytes, "high" heap) and seed the list bookkeeping: head sentinel (0xffff), the
// buffer + its top guard (@+0x7fff8), unique/count cleared, and the master back-pointer @+0x1c.
scTestList::scTestList(int size, scInfoList *infoList)
{
    this->capacity = size;
    cMemorySystem *sys = cMemorySystem::GetMemorySys();
    nodes = (scNode32 *)sys->GetMemoryHigh((size_t)this->capacity * sizeof(scNode32), "New scList32.");
    head.next = 0xffff;
    sentinel = nodes + 0xffff;
    unique = 0;
    count = 0;
    this->master = infoList;
}

// scXSpanList::scXSpanList(scInfoList *master, scNodeBuffer *buffer)  (OG 0x00507be0, 0x22 bytes) — construct the
// sweep-and-prune axis list: base scListPtr(buffer, NULL comparator), install the scXSpanList vtable (it overrides
// Update), then store the master back-pointer @+0x10.
scXSpanList::scXSpanList(scInfoList *infoList, scNodeBuffer *nodeBuffer)
    : scListPtr(nodeBuffer, 0)
{
    this->master = infoList;
}

// scZSpanList::scZSpanList(scInfoList *master, scNodeBuffer *buffer)  (OG 0x00507cb0, 0x22 bytes) — the Z-axis
// twin of scXSpanList's ctor (identical body, its own vtable 0x005375d4).
scZSpanList::scZSpanList(scInfoList *infoList, scNodeBuffer *nodeBuffer)
    : scListPtr(nodeBuffer, 0)
{
    this->master = infoList;
}

// scPartitionerMobile::scPartitionerMobile(int capacity, scNodeBuffer *pool, scInfoList *master)  (OG 0x00507d10,
// 0x46 bytes) — construct the mobile sweep-and-prune: the two axis span lists (X/Z, master+pool), two test lists
// (capacity+master), then store the master/pool back-pointers @+0x6c/+0x68.
scPartitionerMobile::scPartitionerMobile(int capacity, scNodeBuffer *nodePool, scInfoList *infoList)
    : xList(infoList, nodePool),
      zList(infoList, nodePool),
      tests0(capacity, infoList),
      tests1(capacity, infoList)
{
    this->master = infoList;
    this->pool = nodePool;
}

// scXSpanList::Remove(scNodePtr*)  (OG 0x00507ca0, 0x0d bytes) — forward to the base list Remove.
// scZSpanList::Remove is byte-identical and the OG ICF-FOLDS the pair onto this one address, which
// scPartitioner::RemoveMobile confirms by calling 0x00507ca0 for both the X (mobile+0) and Z
// (mobile+0x14) lists. Both are defined here so the source stays faithful to the two PS2 symbols
// (0x002cb580 / 0x002cb590); the linker's /OPT:ICF is what folds them, exactly as in the OG build.
void scXSpanList::Remove(scNodePtr *node)
{
    scListPtr::Remove(node);
}

// scZSpanList::Remove(scNodePtr*)  (OG 0x00507ca0 after the ICF fold) [PS2 0x002cb590]
void scZSpanList::Remove(scNodePtr *node)
{
    scListPtr::Remove(node);
}

// scPartitionerMobile::Intersect()  (OG 0x00507d60, 0x26) -- run one broad-phase pass: let each span
// list fill a test list, then combine them.
//
// THE DECOMPILER SHOWED THIS AS THREE FREE CALLS TAKING `this + K`. IT IS THE OPPOSITE: all three are
// __thiscall on a DIFFERENT sub-object, each PASSING a sub-object pointer. The receivers are read
// straight out of the bytes and they land exactly on the layout this header already models:
//   ecx UNCHANGED FROM ENTRY   -> &xList   (xList is at +0x00, so `this` IS `&xList` -- no `lea` needed,
//                                           which is why the first call looks receiver-less)
//   `lea ecx,[esi+0x14]`       -> &zList
//   `mov ecx,edi`  (edi = +0x28) -> &tests0, reusing the `lea edi,[esi+0x28]` from the FIRST argument
// and the pushed argument is &tests0, &tests1, &tests1 in turn.
//
// This also PINS THE PC ADDRESSES of two PS2-attested symbols that had none: scXSpanList::Intersect
// (PS2 0x002cb9b0) is 0x00507ef0 and scZSpanList::Intersect (PS2 0x002cbc30) is 0x00507f80.
//
// `ret` with NO stack cleanup and no arguments of its own.
void scPartitionerMobile::Intersect()
{
    xList.Intersect(&tests0);
    zList.Intersect(&tests1);
    tests0.Intersect(tests1);
}

// scXSpanList::CanCollide(scNodePtr*, scNodePtr*)  (OG 0x00507c20, 0x65 bytes) -- may the groups of two nodes' records
// collide? The Z twin has the same bytes and is folded onto it.
int scXSpanList::CanCollide(scNodePtr *a, scNodePtr *b)
{
    return ((scPartitionerInfo *)a->item)->CanCollide((scPartitionerInfo *)b->item);
}

// scZSpanList::CanCollide(scNodePtr*, scNodePtr*)  (OG 0x00507c20 after the ICF fold)
int scZSpanList::CanCollide(scNodePtr *a, scNodePtr *b)
{
    return ((scPartitionerInfo *)a->item)->CanCollide((scPartitionerInfo *)b->item);
}

// The four span-bound accessors and the info-tag accessor (OG 0x00507c10, 0x00507c90, 0x00507ce0,
// 0x00507cf0, 0x00507d00 -- 0xc bytes each, and all 12 of them are code; the next rowed function starts at
// the following 0x10, so the remaining 4 bytes are inter-function padding). All five are the
// same three instructions: load the node pointer, dereference node->item, read ONE field of the
// scPartitionerInfo it points at. The retail bytes differ ONLY in that field's displacement:
//   GetXmin    fld  dword ptr [ecx+1Ch]   (minX)     GetXmax  fld  dword ptr [ecx+24h]  (maxX)
//   GetZmin    fld  dword ptr [ecx+20h]   (minZ)     GetZmax  fld  dword ptr [ecx+28h]  (maxZ)
//   GetInfoTag mov  eax, dword ptr [ecx+8] (tag)
// The MIN-vs-MAX and X-vs-Z roles are NOT field-order guesswork -- see the CalculateBoundingSquare
// note in include/PartitionerMobile.h -- and each axis Intersect calls only its own pair.
//
// GetInfoTag is axis-neutral (an int, not a coordinate), so the X and Z bodies are identical and the
// OG ICF-FOLDS the pair onto the one address 0x00507d00. The fold is EVIDENCED, not assumed: the X
// Intersect body and the Z Intersect body both call that same address. Both members are defined so
// the source keeps the two PS2 symbols (GetXmin__11scXSpanListFP9scNodePtr style names, both
// address-less -- inlined on PS2), exactly like the Remove pair above.

float scXSpanList::GetXmin(scNodePtr *node)
{
    return ((scPartitionerInfo *)node->item)->minX;
}

// scXSpanList::GetXmax(scNodePtr*)  (OG 0x00507c90) -- the far X bound.
float scXSpanList::GetXmax(scNodePtr *node)
{
    return ((scPartitionerInfo *)node->item)->maxX;
}

// scZSpanList::GetZmin(scNodePtr*)  (OG 0x00507ce0) -- the near Z bound.
float scZSpanList::GetZmin(scNodePtr *node)
{
    return ((scPartitionerInfo *)node->item)->minZ;
}

// scZSpanList::GetZmax(scNodePtr*)  (OG 0x00507cf0) -- the far Z bound.
float scZSpanList::GetZmax(scNodePtr *node)
{
    return ((scPartitionerInfo *)node->item)->maxZ;
}

// scXSpanList::GetInfoTag(scNodePtr*)  (OG 0x00507d00) -- the master-list tag of the record.
int scXSpanList::GetInfoTag(scNodePtr *node)
{
    return ((scPartitionerInfo *)node->item)->tag;
}

// scZSpanList::GetInfoTag(scNodePtr*)  (OG 0x00507d00 after the ICF fold) -- the Z-axis twin.
int scZSpanList::GetInfoTag(scNodePtr *node)
{
    return ((scPartitionerInfo *)node->item)->tag;
}

// ---------------------------------------------------------------------------
// scTest -- the candidate PAIR (4 bytes: obj0 @+0, obj1 @+2, the packed word at +0 is the key).
// Names: __ct__6scTestFv / __ct__6scTestFii / __lt__ / __ge__ / __eq__ / GetTest (MAP:10742/10745/
// 10746/10748/10749/10747), all in scPartitionerMobile.cpp, all PS2-INLINED (no addressed .text line,
// so ps2_addr is empty BY REASON OF INLINING). Extents below were re-measured from the RETAIL BYTES
// on 2026-10-17 and every one AGREES with the row pc_size.
//
// DEFINITION ORDER IS LOAD-BEARING. The three operators make six REAL `e8` calls to GetTest, so the
// original TU defeated /O2 inline expansion; defining GetTest AFTER every caller reproduces that
// (MSVC 6 cannot inline a body it has not seen yet in the TU). Do not reorder this block.
// ---------------------------------------------------------------------------

// scTest::scTest()  (OG 0x005077b0, 0xe bytes: `8b c1 | 66 c7 40 02 00 00 | 66 c7 00 00 00 | c3`).
// Zeroes BOTH 16-bit halves -- and in the OG the +2 half goes FIRST, which the store order below
// reproduces. No frame; `this` comes back in eax.
scTest::scTest()
{
    packed = 0;
}

// scTest::scTest(int)  (OG 0x005077c0, 0x13 bytes: `8b 44 24 04 | 56 | 8b f1 | 50 | e8 <rel32> |
// 8b c6 | 5e | c2 04 00`) -- the ONE-int constructor, and it stores NOTHING itself: it pushes the
// argument and calls the class's one-int mutator on `this` (ecx is `this` at entry and reaches the call
// untouched; esi is the callee-saved copy the body moves to eax at the end), then returns `this`. That
// call target is 0x0047c260 -- the /OPT:ICF fold representative for "store my argument at this+0" -- so
// the faithful source is a DELEGATION to Reset, and it has to stay a real call: Reset is declared in the
// class and defined out-of-line AFTER this ctor (see the order note at GetTest).
scTest::scTest(int value)
{
    Reset(value);
}

// scTest::scTest(int,int)  (OG 0x005077e0, 0x20 bytes) -- build the pair in CANONICAL ORDER: obj0 =
// the SMALLER argument, obj1 = the LARGER. The retail body loads arg1 into edx and arg2 into esi,
// runs `cmp esi,edx / jge skip` (so the swap window runs only when arg2 < arg1), swaps with the
// THREE-XOR triple `33 d6 | 33 f2 | 33 d6`, then stores +2 before +0 and `ret 8`.
// The xor triple is written literally because the OG's OPERAND ORDER is visible to the strict
// skeleton (`xor esi,edx` is not `xor edx,esi`); whether /O2 keeps it is exactly the risk leafscout1
// predicted for this row -- recorded, not assumed.
scTest::scTest(int first, int second)
{
    if (second < first)                    // retail: `cmp esi,edx` / `jge skip` -- the swap window
    {                                      // runs only when the SECOND argument is the smaller
        first ^= second;                   // retail triple: `33 d6` / `33 f2` / `33 d6`
        second ^= first;
        first ^= second;
    }
    packed = (int)((unsigned int)second << 16 | (first & 0xffff));
}

// scTest::operator <(const scTest&) const  (OG 0x00507800, 0x24 bytes)
// scTest::operator>=(const scTest&) const  (OG 0x00507830, 0x24 bytes) -- same, SETGE
// scTest::operator ==(const scTest&) const  (OG 0x00507860, 0x24 bytes) -- same, SETE
// All three are one source shape three times: they differ ONLY in the setcc byte (0f 9c / 0f 9d /
// 0f 94) and in the two call displacements. Each calls GetTest twice, once per operand, and compares
// the two packed 32-bit keys; the retail bodies call the RIGHT operand first (MSVC evaluates
// right-to-left), which is what the plain expressions below do.
int scTest::operator <(const scTest &other) const
{
    return GetTest() < other.GetTest();
}

int scTest::operator >=(const scTest &other) const
{
    return GetTest() >= other.GetTest();
}

int scTest::operator ==(const scTest &other) const
{
    return GetTest() == other.GetTest();
}

// scTest::GetTest() const  (OG 0x005078b0, 0x3 bytes: `8b 01 | c3`) -- returns the WHOLE 32-bit word
// at +0, i.e. both 16-bit halves packed, which is the value the three operators order on. LAST
// DEFINITION ON PURPOSE: see the order note above.
int scTest::GetTest() const
{
    return packed;
}

// scTest::GetObj0() const  (OG 0x00507890, 0x6 bytes: `33 c0 | 66 8b 01 | c3`) and
// scTest::GetObj1() const  (OG 0x005078a0, 0x7 bytes: `33 c0 | 66 8b 41 02 | c3`) -- read ONE 16-bit
// half and zero-extend it into eax. The `xor eax,eax` BEFORE the word load is the whole argument for the
// return type: it is MSVC 6 zero-extending to 32 bits, which only an `int` return asks for -- with
// `unsigned short` the optimizer proves the high half is dead and drops the xor, which is a real byte
// diff (measured both ways under the pinned variant, not reasoned about). GetTest (0x005078b0) loads the
// whole word instead. Fv, bare `ret`, no frame. Both rows are PS2-INLINED (MAP:10750 / MAP:10751 attest
// only the address-less symbols), so their ps2_addr is empty BY REASON OF INLINING.
int scTest::GetObj0() const
{
    return packed & 0xffff;
}

int scTest::GetObj1() const
{
    return (int)((unsigned int)packed >> 16);
}

// scTest::Reset(int)  (Reset__6scTestFi, MAP:10744) -- store the packed key. This symbol has NO PC
// ADDRESS OF ITS OWN: its body is byte-identical to every "store my single argument at this+0" thiscall
// setter in the image, so the OG build's /OPT:ICF folded it onto 0x0047c260 (ledger row
// cScriptActor::SetSkeleton: `8b 44 24 04 | 89 01 | c2 04 00`), and that folded address is exactly what
// scTest::scTest(int) calls. INFERRED from the MAP plus the callee, NOT attested by an addressed line:
// Reset__6scTestFi is the only int-taking scTest mutator in this compiland and status.json rows no
// separate PC address for it. DEFINED AFTER ITS CALLER ON PURPOSE -- MSVC 6 cannot inline a body it has
// not seen yet in the TU, which is what keeps the ctor's `e8` a call. Do not move it above the ctor.
void scTest::Reset(int value)
{
    packed = value;
}

// scTestList::GetObject(int) const  (OG 0x00507bc0, 0x10 bytes: `8b 44 24 04 | 8b 49 1c | 50 |
// e8 d3d5feff | c2 04 00`) and scTestList::GetInfo(int) const (OG 0x00507bd0, 0x10 bytes, byte-equal
// but for the call displacement) -- forward the index to the MASTER scInfoList held at +0x1c. The two
// callees are the rowed, blessed scInfoList::GetObject (0x004f51a0) and scInfoList::GetInfo
// (0x004f5190). The pair is SELF-CHECKING: mask the displacement and the two bodies are equal, so the
// class is decided entirely by the call target. +0x1c is where the blessed ctor 0x005078c0 stores the
// master, and it is read with the same `(char *)this + 0x1c` idiom that ctor uses.
void *scTestList::GetObject(int index) const
{
    return master->GetObject(index);
}

void *scTestList::GetInfo(int index) const
{
    return master->GetInfo(index);
}

// FoundValue(int,int*,int*)  (OG 0x00507d90, 0x24 bytes) -- a FREE function of this compiland: no
// `this` (all three arguments come off the stack) and a bare `ret`; the single call site, inside
// MergeMatchingValues(int*,int*,int*,int*,int*), cleans `add esp,0xc`, which pins the three-dword arity.
// Scan [begin, end) for `value` and report 1 on a hit, 0 when the range is empty or exhausted. The
// retail shape is a for-loop whose entry test is peeled -- `8b 44 24 08 | 8b 4c 24 0c | 3b c1 | 74 0f |
// 8b 54 24 04 | 39 10 | 74 0a | 83 c0 04 | 3b c1 | 75 f5 | 33 c0 | c3 | b8 01 00 00 00 | c3` -- note the
// VALUE is loaded once, into edx, AFTER the entry test, and the back edge jumps to the compare rather
// than to the load, so the source must not re-derive it per iteration.
int FoundValue(const cAtomPhysics *value, cAtomPhysics *const *begin, cAtomPhysics *const *end)
{
    for (cAtomPhysics *const *scan = begin; scan != end; ++scan)
    {
        if (*scan == value)
        {
            return 1;
        }
    }
    return 0;
}

// MergeMatchingValues(int*,int*,int*,int*,int*)  (OG 0x00507dc0, 0x4b bytes; PS2 0x002cb740)
int MergeMatchingValues(cAtomPhysics **out, cAtomPhysics *const *begin, cAtomPhysics *const *end,
                        cAtomPhysics *const *otherBegin, cAtomPhysics *const *otherEnd)
{
    cAtomPhysics **dst = out;
    for (cAtomPhysics *const *scan = begin; scan != end; ++scan) {
        if (FoundValue(*scan, otherBegin, otherEnd))
            *dst++ = *scan;
    }
    return (int)(dst - out);
}

// scPartitionerMobile::GetMobilesInArea(scPartitionerInfo*, void*)  (OG 0x00507e10, 0x43 bytes; PS2 0x002cb7c0) --
// query both axes into the caller's buffer, one after the other, and keep what both found.
int scPartitionerMobile::GetMobilesInArea(scPartitionerInfo *info, cAtomPhysics **out, int max)
{
    int count = xList.Intersect(info, out, max);
    cAtomPhysics **second = out + count;
    int otherCount = zList.Intersect(info, second, max - count);
    return MergeMatchingValues(out, out, second, second, second + otherCount);
}

// scPartitionerMobile::RayIntersect(scPartitionerInfo*, const Vector&, const Vector&, cCollisionInfo&)
// (OG 0x00507e60, 0x8e bytes; PS2 0x002cb8a0) -- cast the ray against every mobile in its square.
unsigned scPartitionerMobile::RayIntersect(scPartitionerInfo *info, const Vector &a, const Vector &dir,
                                           cCollisionInfo &ci)
{
    cAtomPhysics *found[256];
    int count = GetMobilesInArea(info, found, 256);
    unsigned hit = 0;
    for (int i = 0; i < count; i++) {
        if (found[i]->m_collObj->RayIntersect(a, dir, ci))
            hit = 1;
    }
    return hit;
}

// scXSpanList::Update(scNodePtr*)  (OG 0x00508010, 0xe2 bytes; PS2 0x002cbe10) -- the object's X moved:
// bubble it along the list. The nodes stay where they are and trade contents, so the infos' back pointers trade too.
void scXSpanList::Update(scNodePtr *node)
{
    scNodePtr *other = node->next;
    if (other != 0 && ((scPartitionerInfo *)node->item)->minX > ((scPartitionerInfo *)other->item)->minX) {
        do {
            Swap(node->item, other->item);
            Swap(((scPartitionerInfo *)node->item)->xNode, ((scPartitionerInfo *)other->item)->xNode);
            node = other;
            other = other->next;
        } while (other != 0 && ((scPartitionerInfo *)node->item)->minX > ((scPartitionerInfo *)other->item)->minX);
        return;
    }
    other = node->prev;
    if (other != 0 && ((scPartitionerInfo *)other->item)->minX > ((scPartitionerInfo *)node->item)->minX) {
        do {
            Swap(other->item, node->item);
            Swap(((scPartitionerInfo *)other->item)->xNode, ((scPartitionerInfo *)node->item)->xNode);
            node = other;
            other = other->prev;
        } while (other != 0 && ((scPartitionerInfo *)other->item)->minX > ((scPartitionerInfo *)node->item)->minX);
    }
}

// scZSpanList::Update(scNodePtr*)  (OG 0x00508100, 0xe2 bytes; PS2 0x002cbfb0) -- the object's Z moved:
// bubble it along the list. The nodes stay where they are and trade contents, so the infos' back pointers trade too.
void scZSpanList::Update(scNodePtr *node)
{
    scNodePtr *other = node->next;
    if (other != 0 && ((scPartitionerInfo *)node->item)->minZ > ((scPartitionerInfo *)other->item)->minZ) {
        do {
            Swap(node->item, other->item);
            Swap(((scPartitionerInfo *)node->item)->zNode, ((scPartitionerInfo *)other->item)->zNode);
            node = other;
            other = other->next;
        } while (other != 0 && ((scPartitionerInfo *)node->item)->minZ > ((scPartitionerInfo *)other->item)->minZ);
        return;
    }
    other = node->prev;
    if (other != 0 && ((scPartitionerInfo *)other->item)->minZ > ((scPartitionerInfo *)node->item)->minZ) {
        do {
            Swap(other->item, node->item);
            Swap(((scPartitionerInfo *)other->item)->zNode, ((scPartitionerInfo *)node->item)->zNode);
            node = other;
            other = other->prev;
        } while (other != 0 && ((scPartitionerInfo *)other->item)->minZ > ((scPartitionerInfo *)node->item)->minZ);
    }
}

// scXSpanList::AddInfo(scPartitionerInfo*)  (OG 0x00508330, 0xac bytes; PS2 0x002cc370) -- insert at the
// head, then bubble the object to its place. Returns the node swapped last.
scNodePtr *scXSpanList::AddInfo(scPartitionerInfo *info)
{
    scNodePtr *node = head;
    if (node == 0) {
        node = buffer->New(info, head);
        info->xNode = node;
        head = node;
    } else {
        head = buffer->New(info, head);
        info->xNode = head;
        node = head;
        scNodePtr *other = node->next;
        if (((scPartitionerInfo *)other->item)->minX <= ((scPartitionerInfo *)node->item)->minX) {
            do {
                Swap(other->item, node->item);
                Swap(((scPartitionerInfo *)other->item)->xNode, ((scPartitionerInfo *)node->item)->xNode);
                if (other->next == 0)
                    break;
                node = other;
                other = other->next;
            } while (((scPartitionerInfo *)node->item)->minX > ((scPartitionerInfo *)other->item)->minX);
        }
    }
    return node;
}

// scZSpanList::AddInfo(scPartitionerInfo*)  (OG 0x005083e0, 0xac bytes; PS2 0x002cc4b0) -- insert at the
// head, then bubble the object to its place. Returns the node swapped last.
scNodePtr *scZSpanList::AddInfo(scPartitionerInfo *info)
{
    scNodePtr *node = head;
    if (node == 0) {
        node = buffer->New(info, head);
        info->zNode = node;
        head = node;
    } else {
        head = buffer->New(info, head);
        info->zNode = head;
        node = head;
        scNodePtr *other = node->next;
        if (((scPartitionerInfo *)other->item)->minZ <= ((scPartitionerInfo *)node->item)->minZ) {
            do {
                Swap(other->item, node->item);
                Swap(((scPartitionerInfo *)other->item)->zNode, ((scPartitionerInfo *)node->item)->zNode);
                if (other->next == 0)
                    break;
                node = other;
                other = other->next;
            } while (((scPartitionerInfo *)node->item)->minZ > ((scPartitionerInfo *)other->item)->minZ);
        }
    }
    return node;
}
