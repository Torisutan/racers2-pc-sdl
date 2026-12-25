#ifndef LR2_SCSPHERECOPY_H
#define LR2_SCSPHERECOPY_H

// scSphere::operator= -- the library copies a sphere by hand on both platforms: PS2 scShape::Intersect(scShape*)
// 0x00262000 runs a counted five-word loop where the scOBox copy below it is an ordinary member copy, and PC 0x004f96d6
// is `mov ecx,5 / mov edi,[dst] / mov esi,[src] / rep movsd`, both pointers reloaded from the frame, which VC6 does not
// generate for an assignment. Owner-approved 22.12.2026 (pinned in tools/user_rulings.py). Operator form and header file
// [inferred]. Include this wherever an scSphere is assigned (today only ScShape.cpp): with the body in ScSphere.h the
// unrelated Minifigs.cpp loses a finished function.
#include "ScSphere.h"

inline scSphere &scSphere::operator=(const scSphere &other)
{
    __asm {
        mov   ecx, 5
        mov   edi, this
        mov   esi, other
        rep   movsd
    }
    return *this;
}

#endif // LR2_SCSPHERECOPY_H
