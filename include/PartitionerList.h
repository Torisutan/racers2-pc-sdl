#ifndef LR2_PARTITIONERLIST_H
#define LR2_PARTITIONERLIST_H

// scPartitionerList.cpp — the intrusive doubly-linked list underlying the spatial partitioner
// (scNodePtr / scNodeBuffer / scListPtr). PS2 oracle: scPartitionerList.cpp. Stringless TU, anchored
// structurally. PC cluster 0x00507310-0x00507790. Layouts confirmed from the PC disassembly.
//
// scListPtr is polymorphic: vtable @+0 with exactly two slots, read directly out of the OG at
// 0x00537528 -> [0] = 0x005075e0 (Add), [1] = 0x00507670 (Update). scInfoList's vtable (0x00537084)
// holds the same two pointers, i.e. it overrides neither.

struct scNodePtr {
    void      *item;   // +0x00
    scNodePtr *prev;   // +0x04
    scNodePtr *next;   // +0x08

    scNodePtr();                                      // 0x00507310  zero the node
    void Set(void *item, scNodePtr *next);            // 0x00507320  link in BEFORE `next`
    void SetAfter(void *item, scNodePtr *prev);       // 0x00507350  link in AFTER `prev`
    void Delete();                                    // 0x00507380  detach from neighbours
                                                      //   [inferred: inlined on PS2, name unattested]
};

struct scNodeBuffer {
    scNodePtr *pool;      // +0x00  node pool (capacity nodes)
    scNodePtr *freeHead;  // +0x04  free-list head
    int        count;     // +0x08  nodes in use
    int        capacity;  // +0x0c

    scNodeBuffer(int count);                          // 0x005073a0  allocate + construct the pool
    void Reset();                                     // 0x00507410  freeHead = 0; count = 0
    scNodePtr *New(void *item, scNodePtr *next);      // 0x00507420  allocate a node, link before `next`
    scNodePtr *NewAfter(void *item, scNodePtr *prev); // 0x00507550  New, linking AFTER `prev`
                                                      //   [inferred: inlined on PS2, name unattested]
    scNodePtr *Find(void *item, scNodePtr *list);     // 0x00507530  first node in `list` holding `item`
    scNodePtr *GetNode(int index);                    // 0x00507510  &pool[index]        [inferred]
    void      *GetItem(int index);                    // 0x00507520  pool[index].item
    int        GetTag(scNodePtr *node);               // 0x005074f0  node's index in the pool
    int        Delete(scNodePtr *&node);              // 0x005074b0  free a node back to the pool
    int        Delete(void *item, scNodePtr *&head);  // 0x00507470  find, unlink + free; 0 if absent
    int CheckDeletedNode(scNodePtr *) const;                            // LR2.MAP, unused; return type [inferred]
    int CheckValidNode(scNodePtr *) const;                              // LR2.MAP, unused; return type [inferred]
};

// The sorted intrusive list view. `compare` (+0xc) orders insertions; a null comparator appends.
struct scListPtr {
    // vtable @+0x00. Add returns the node it created: scInfoList::Add (0x004f5160) calls this one
    // non-virtually and feeds the returned EAX straight into GetTag, which proves the return type.
    virtual scNodePtr *Add(void *item);               // vtable[0] 0x005075e0  sorted insert
    virtual void       Update(scNodePtr *node);       // vtable[1] 0x00507670  re-sort a node
    virtual ~scListPtr() = default;

    scNodePtr    *head;                               // +0x04
    scNodeBuffer *buffer;                             // +0x08
    int         (*compare)(void *, void *);           // +0x0c

    scListPtr(scNodeBuffer *buffer, int (*compare)(void *, void *)); // 0x005075a0
    void  Reset();                                    // 0x005075d0  head = 0
    void *GetItem(int index) const;                   // 0x00507780  buffer->GetItem(index)
    int   GetTag(scNodePtr *node) const;              // 0x00507770  buffer->GetTag(node)
    void  Remove(void *item);                         // 0x00507720  buffer->Delete(item, head)
    int   Remove(scNodePtr *node);                    // 0x00507740  fix head, buffer->Delete(node); 0/1 (PS2 0x2cabd0)
    void BuildPointerList(int &) const;                                 // LR2.MAP, unused; return type [inferred]
    scNodePtr *GetNode(int) const;                                      // LR2.MAP, unused; return type [inferred]
};

#endif // LR2_PARTITIONERLIST_H
