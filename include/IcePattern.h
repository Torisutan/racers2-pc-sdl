#ifndef LR2_ICEPATTERN_H
#define LR2_ICEPATTERN_H

// What is inside the ice of the modern renderer (ice.glsl). Port only, drawn by our own code: the original has nothing like it.
#include "SystemVector.h"

// A square picture that repeats: red = cracks, green = bubbles, blue = how clouded it is. Four bytes for each pixel, as bright as they are seen, for ToLinear.
struct cIcePattern {
    enum { SIZE = 512, LEVELS = 10 };
    // The first is SIZE pixels wide, each one after it half as many, the last one pixel. The same in each run.
    static cSystemVector<cSystemVector<unsigned char>> Make();

    // Make takes 0.1 to 0.3 s, too long for a picture. So a thread does it once, from the first Start on; Get waits for it.
    void Start();
    void Stop();
    const cSystemVector<cSystemVector<unsigned char>> &Get();

    cIcePattern() : m_thread(0) {}
    ~cIcePattern() { Stop(); }
    cIcePattern(const cIcePattern &) = delete;
    cIcePattern &operator=(const cIcePattern &) = delete;

private:
    static void Thread(void *pattern) { cIcePattern &self = *(cIcePattern *)pattern; self.m_levels = Make(); }

    cSystemVector<cSystemVector<unsigned char>> m_levels;       // stays
    struct cPlatformThread *m_thread;
};

#endif // LR2_ICEPATTERN_H
