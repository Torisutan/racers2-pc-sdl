// scPartitionerList.cpp — intrusive doubly-linked-list container (PC reconstruction).
// PS2 oracle: scPartitionerList.cpp. See include/PartitionerList.h for layout/anchors. Backend: TBD.
//
// RENAMED FROM PartitionerList.cpp AT t1266. The first line above has said scPartitionerList.cpp
// since the file was written, while the FILENAME resolved to no oracle compiland -- the eighth
// time in this run that the right name was already in the file beside the field contradicting it.
// Both t1265 assertions were made before renaming: NOTHING DISPLACED (no other src file resolves
// to scPartitionerList.cpp) and NOTHING LEFT BEHIND (all 17 rows attesting it are in this file).
// All 17 goldens already sat in src/partitioner/goldens/, which a basename rename does not touch.
// include/PartitionerList.h KEEPS ITS NAME: a header need not match a compiland.

#include "PartitionerList.h"
#include "MathsConstants.h"

extern void *operator new(unsigned int size);          // engine op-new wrapper (OG FUN_004a4190)
inline void *operator new(unsigned int, void *p) { return p; }   // placement new

// scNodeBuffer::scNodeBuffer(int)  (OG 0x005073a0, 0x62 bytes; PS2 0x002ca5c0) — store the capacity, allocate the
// node pool with array new (its loop and null test are compiler-generated), then reset the free list.
scNodeBuffer::scNodeBuffer(int count)
{
    capacity = count;
    pool = new scNodePtr[capacity];
    Reset();
}

// scNodeBuffer::NewAfter(void*, scNodePtr*)  (OG 0x00507550, 0x46 bytes) — like New, but link the new
// node AFTER `prev` (used by the sorted mid-insert in scListPtr::Add). Name [inferred].
scNodePtr *scNodeBuffer::NewAfter(void *item, scNodePtr *prev)
{
    scNodePtr *n = freeHead;
    if (n != 0) {
        freeHead = n->next;
    } else {
        if (count >= capacity)
            return 0;
        n = &pool[count];
    }
    count = count + 1;
    n->SetAfter(item, prev);
    return n;
}

// scNodePtr::scNodePtr()  (OG 0x00507310, 0x0d bytes) — zero the node (item, next, prev — that order).
scNodePtr::scNodePtr()
{
    item = 0;
    next = 0;
    prev = 0;
}

// scNodePtr::Set(void*, scNodePtr*)  (OG 0x00507320, 0x2c bytes) — link this node in just BEFORE `n`.
void scNodePtr::Set(void *it, scNodePtr *n)
{
    item = it;
    scNodePtr *p = (n == 0) ? 0 : n->prev;
    next = n;
    prev = p;
    if (n != 0)
        n->prev = this;
    if (p != 0)
        p->next = this;
}

// scNodePtr::SetAfter(void*, scNodePtr*)  (OG 0x00507350, 0x2c bytes) — link this node in AFTER `p`.
void scNodePtr::SetAfter(void *it, scNodePtr *p)
{
    item = it;
    scNodePtr *n = (p == 0) ? 0 : p->next;
    next = n;
    prev = p;
    if (n != 0)
        n->prev = this;
    if (p != 0)
        p->next = this;
}

// scNodePtr::Delete()  (OG 0x00507380, 0x1b bytes) — bridge this node's neighbours across it.
void scNodePtr::Delete()
{
    if (prev != 0)
        prev->next = next;
    if (next != 0)
        next->prev = prev;
}

// scNodeBuffer::GetNode(int)  (OG 0x00507510, 0x0f bytes) — &pool[index]. [inferred]
scNodePtr *scNodeBuffer::GetNode(int index)
{
    return pool + index;
}

// scNodeBuffer::GetItem(int)  (OG 0x00507520, 0x10 bytes) — pool[index].item. [inferred]
void *scNodeBuffer::GetItem(int index)
{
    return GetNode(index)->item;
}

// scNodeBuffer::GetTag(scNodePtr*)  (OG 0x005074f0, 0x1d bytes) — node's index within the pool. [inferred]
int scNodeBuffer::GetTag(scNodePtr *node)
{
    return node - pool;
}

// scNodeBuffer::Delete(scNodePtr*&)  (OG 0x005074b0, 0x40 bytes) — unlink the node, push it onto the
// free list, drop the in-use count (clearing the free head when the pool empties), null the caller's ref.
int scNodeBuffer::Delete(scNodePtr *&node)
{
    if (node != 0)
        node->Delete();
    node->next = freeHead;
    int c = count - 1;
    freeHead = node;
    count = c;
    if (c == 0)
        freeHead = 0;
    node = 0;
    return 1;
}

// scNodeBuffer::Delete(void*, scNodePtr*&)  (OG 0x00507470, 0x40 bytes) — find `item` in the list, fix
// the head if it was the match, then free the node.
// Returns 0 if absent, else Delete(node)'s result, like scListPtr::Remove(scNodePtr*): the OG leaves the value in
// eax on both paths, and the int return is what places the body out of line.
int scNodeBuffer::Delete(void *item, scNodePtr *&head)
{
    scNodePtr *found = Find(item, head);
    if (found == 0)
        return 0;
    if (found == head)
        head = head->next;
    return Delete(found);
}

// scListPtr::GetItem(int) const  (OG 0x00507780, 0x10 bytes) — the item at `index` in the node buffer.
void *scListPtr::GetItem(int index) const
{
    return buffer->GetItem(index);
}

// scListPtr::GetTag(scNodePtr*) const  (OG 0x00507770, 0x10 bytes) — the node's pool index.
int scListPtr::GetTag(scNodePtr *node) const
{
    return buffer->GetTag(node);
}

// scListPtr::Remove(void*)  (OG 0x00507720, 0x14 bytes) — remove the node holding `item` from the list.
void scListPtr::Remove(void *item)
{
    buffer->Delete(item, head);
}

// scListPtr::Remove(scNodePtr*)  (OG 0x00507740, 0x26 bytes) — remove a known node from the list.
// Returns 0 on an empty list, else buffer->Delete's result: the PS2 twin 0x002cabd0 returns 0/1, and the OG
// leaves the value in eax on both paths. With the void return this was recorded as an 88% 'block-rotation
// floor'; the int return is what places the body out of line (jnz body; ret).
int scListPtr::Remove(scNodePtr *node)
{
    if (head == 0)
        return 0;
    if (node == head)
        head = head->next;
    return buffer->Delete(node);
}

// scNodeBuffer::Reset()  (OG 0x00507410, 0x09 bytes) — empty the free list + in-use count.
void scNodeBuffer::Reset()
{
    freeHead = 0;
    count = 0;
}

// scNodeBuffer::New(void*, scNodePtr*)  (OG 0x00507420, 0x46 bytes)
// Allocate a node — reuse the free list head, else bump-allocate from the pool (fail if full) — bump the
// in-use count, and link it in before `next` via scNodePtr::Set. Returns the node (0 if full).
scNodePtr *scNodeBuffer::New(void *item, scNodePtr *next)
{
    scNodePtr *n = freeHead;
    if (n != 0) {
        freeHead = n->next;
    } else {
        if (count >= capacity)
            return 0;
        n = &pool[count];
    }
    count = count + 1;
    n->Set(item, next);
    return n;
}

// scNodeBuffer::Find(void*, scNodePtr*)  (OG 0x00507530, 0x1c bytes) — first node in `list` (walking
// `next`) whose item matches; 0 if none. Does not use the buffer (`this`).
scNodePtr *scNodeBuffer::Find(void *item, scNodePtr *list)
{
    while (list != 0) {
        if (list->item == item)
            return list;
        list = list->next;
    }
    return 0;
}

// scListPtr::scListPtr(scNodeBuffer*, compare)  (OG 0x005075a0, 0x24 bytes) — store the comparator and
// node buffer, install the vtable, and start empty. (Add/Update are the two virtual slots.)
scListPtr::scListPtr(scNodeBuffer *buf, int (*cmp)(void *, void *))
    : buffer(buf), compare(cmp)
{
    Reset();
}

// scListPtr::Update(scNodePtr*)  (OG 0x00507670, 0xaf bytes) — re-sort a node whose key changed by
// bubbling it toward the tail (while it sorts after its successor) or the head (while it sorts before
// its predecessor), swapping it past one neighbour at a time. NOTE the OG's quirky per-swap fixup: it
// reads the node's own link back, which is the bypassed neighbour by then, so that neighbour's outward pointer is set
// to itself. The link is tested before it is taken into `other` (null tests at 0x005076ac and 0x005076f8).
// vtable slot 1.
void scListPtr::Update(scNodePtr *node)
{
    if (compare == 0)
        return;
    scNodePtr *other = node->next;
    if (other != 0 && compare(other->item, node->item) != 0) {
        do {
            other->prev = node->prev;
            node->next = other->next;
            other->next = node;
            node->prev = other;
            if (node->prev != 0)
                node->prev->next = other;
            if (node->next == 0)
                return;
            other = node->next;
            other->prev = node;
        } while (compare(other->item, node->item) != 0);
        return;
    }
    other = node->prev;
    if (other != 0 && compare(node->item, other->item) != 0) {
        do {
            node->prev = other->prev;
            other->next = node->next;
            other->prev = node;
            node->next = other;
            if (node->next != 0)
                node->next->prev = other;
            if (node->prev == 0)
                return;
            other = node->prev;
            other->next = node;
        } while (compare(node->item, other->item) != 0);
    }
}

// scListPtr::Reset()  (OG 0x005075d0, 0x08 bytes) — empty the list.
void scListPtr::Reset()
{
    head = 0;
}

// scListPtr::Add(void*)  (OG 0x005075e0, 0x85 bytes) — sorted insert using the comparator. Empty list or
// no comparator: prepend. Else if the new item sorts before the head, prepend (New); otherwise walk to
// the last node the item does NOT sort before and link in after it (NewAfter).
// Returns the node it created: the OG's tail is `mov [edi+4],eax; ret`, and scInfoList::Add (0x004f5160)
// pushes that EAX straight into GetTag(scNodePtr*). vtable slot 0.
scNodePtr *scListPtr::Add(void *item)
{
    if (compare != 0 && head != 0) {
        if (compare(head->item, item) != 0) {
            head = buffer->New(item, head);
            return head;
        }
        scNodePtr *prev = head;
        scNodePtr *cur = head->next;
        while (cur != 0 && compare(cur->item, item) == 0) {
            prev = cur;
            cur = cur->next;
        }
        return buffer->NewAfter(item, prev);
    }
    head = buffer->New(item, head);
    return head;
}
