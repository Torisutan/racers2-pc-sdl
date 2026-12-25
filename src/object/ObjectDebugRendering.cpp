// Object Debug Rendering.cpp: name [inferred] from its place in the link. LR2.MAP lists the file as wholly unused. The .obj 0x004f8e00..0x004f90b5 holds only start-up code
// for objects nothing reads, and is taken for this file because (1) the engine .objs stand in the order in which earlier ones
// first need them, and between Raytracing (needed by Terrain Oclusion) and scShape (needed by scShell) the map knows one unused
// function that draws, cOcclusionDeterminer::DrawBoundingBoxes; (2) its constants are what drawing a box takes: eight corners,
// a list of twelve edges (0x0053716c, pairs of corner numbers, not written here), no offset, no rotation.
#include "MathsConstants.h"     // TWOPI: this compiland's copy is 0x006f0940

// Eight more objects start up here (0x004f8e20..0x004f8f10, a jump and an empty initialiser each), declared between TWOPI and BoxCorners:
// single objects or arrays of a type with an empty inline constructor, such as Vector, Quaternion, Matrix or cRGBA. Nothing refers to them.
// The room not taken by the objects below is 0x006e4ed0 (0x1800 bytes), 0x006e66e0 (0x9000), 0x006ef740 (0x1200), 0x006f0948 (0x9000) and
// 0x006f9958 (0xc); 4 bytes each at 0x006e66dc and 0x006f0944 are alignment or a small object. It may also hold unused data without a constructor.
// The sixteen rows stay open: SP5 orders .bss by a hash of the names, not by declaration, type or size, so the PC file cannot show
// how the eight share the room, and LR2.MAP lists no symbol of this file.

// The corners of a box round the origin, half size 1. Names [inferred]; retail has the Quaternion behind TWOPI, so NoRotation is not the real name.
static const Vector BoxCorners[8] = {   // 0x006ef6e0
    Vector(-1.0f, -1.0f, -1.0f),
    Vector(1.0f, -1.0f, -1.0f),
    Vector(1.0f, -1.0f, 1.0f),
    Vector(-1.0f, -1.0f, 1.0f),
    Vector(-1.0f, 1.0f, -1.0f),
    Vector(1.0f, 1.0f, -1.0f),
    Vector(1.0f, 1.0f, 1.0f),
    Vector(-1.0f, 1.0f, 1.0f)
};
static const Vector NoOffset(0.0f, 0.0f, 0.0f);                          // 0x006e66d0
static const Quaternion NoRotation(Vector(0.0f, 0.0f, 0.0f), 1.0f);      // 0x006f9948
