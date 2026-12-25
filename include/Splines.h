#ifndef LR2_SPLINES_H
#define LR2_SPLINES_H

// Splines.cpp — spline geometry helpers. PS2 oracle: Splines.cpp (LR2.MAP).
//
// cSourceVertexBuffer — a vertex-layout descriptor: Setup() lays out the component offsets for one
// vertex format and leaves the total stride in +0x10. Flag bits select which components are present
// (bit 0 = position, bit 1 = normal, bits 2|4 = colour, bit 3 = the UV set), and every component is
// aligned up to the caller-supplied alignment.
//
// OWNERSHIP NOTE: LR2.MAP places cSourceVertexBuffer::Setup in Splines.cpp, but on PC its address
// (0x004b5f10) falls INSIDE the AISystem.cpp .obj cluster (0x4b50a0..0x4b6f70, AISystem on both sides),
// so it is defined in src/ai/AISystem.cpp -- audited BY ADDRESS, per the project rule. That is consistent
// with a small header-defined class being emitted as a COMDAT into whichever .obj first needs it;
// cAIQuad::MakeModel (0x004b5a60) is the plausible consumer there.
#include "VertexBuffer.h"


// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterSpline;   // 0x0054ab28  (Splines.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterSpline_vt;                    // 0x005369d8

#endif // LR2_SPLINES_H
