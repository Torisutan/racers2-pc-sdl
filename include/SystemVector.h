#ifndef LR2_SYSTEMVECTOR_H
#define LR2_SYSTEMVECTOR_H

// A std::vector whose memory comes from the system. On Windows `operator new` takes it from the one block of 50 MB that the original has for the
// whole game (Memory.cpp); what a renderer collects would leave too little for a race there. Port only.
#include "DebugHandling.h"
#include <cstddef>
#include <stdint.h>
#include <stdlib.h>
#include <type_traits>
#include <vector>

template <class T> struct cSystemMemory {
    typedef T value_type;
    typedef std::true_type propagate_on_container_move_assignment;      // else the library of macOS wants to move each element
    static_assert(alignof(T) <= alignof(std::max_align_t), "malloc does not align it");

    cSystemMemory() {}
    template <class Other> cSystemMemory(const cSystemMemory<Other> &) {}

    T *allocate(size_t count)
    {
        void *const memory = count <= SIZE_MAX / sizeof(T) ? malloc(count * sizeof(T)) : 0;
        if (memory == 0)
            Fatal("The computer has no memory left for the picture.");
        return static_cast<T *>(memory);
    }
    void deallocate(T *memory, size_t) { free(memory); }
};

template <class A, class B> bool operator==(const cSystemMemory<A> &, const cSystemMemory<B> &) { return true; }
template <class A, class B> bool operator!=(const cSystemMemory<A> &, const cSystemMemory<B> &) { return false; }

template <class T> using cSystemVector = std::vector<T, cSystemMemory<T>>;

#endif // LR2_SYSTEMVECTOR_H
