#ifndef LR2_ICEPATTERN_H
#define LR2_ICEPATTERN_H

// What is inside the ice of the modern renderer (ice.glsl). Port only, drawn by our own code: the original has nothing like it.
#include <vector>

// A square picture that repeats: red = cracks, green = bubbles, blue = how clouded it is. Four bytes for each pixel, as bright as they are seen, for ToLinear.
struct cIcePattern {
    enum { SIZE = 512, LEVELS = 10 };
    // The first is SIZE pixels wide, each one after it half as many, the last one pixel. The same in each run.
    static std::vector<std::vector<unsigned char>> Make();
};

#endif // LR2_ICEPATTERN_H
