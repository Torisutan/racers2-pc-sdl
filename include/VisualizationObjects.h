#ifndef LR2_VISUALIZATIONOBJECTS_H
#define LR2_VISUALIZATIONOBJECTS_H

// Visualization Objects.cpp -- the debug/editor visualisation primitives. Both entries below are ORACLE
// ATTESTED as GLOBAL functions (LR2.MAP: `vizSetColour__FRC5cRGBA (func,global) found in Visualization
// Objects.cpp`, `vizAddCylinder__FRC6VectorRC6Vectorff` likewise) -- the `__F` mangling carries no class,
// so they are free functions, not members of some viz manager. The owning TU is named by the map, which is
// why this is its own spine header instead of a view parked in a consumer.
//
// Everything these draw is editor-gated at the call site (cApplication::IsEditor, vtable slot 5).

struct Vector;

void vizSetVertexPack(Vector *vertices, int count, int strideBytes);
void vizSetTrianglePack(unsigned short *indices, int count, int strideBytes);
void vizReset();                         // PC 0x004e8830, PAL 0x00211a90
void vizSetToDefault(int restoreCamera);  // PC 0x004e8b80, PAL 0x00211f60

// cRGBA is the 4-byte colour value type these take. Its field order follows the name:
// cCheckPointSupervisor::VisualiseCPLinks fills it 255,255,0,255 (yellow) as bytes +0,+1,+2,+3.
#include "RGBA.h"

extern cRGBA vizColour;                               // 0x006844c4  the current draw colour

void vizSetColour(const cRGBA &c);                    // 0x004e8b40 (PS2 0x00211F00) __cdecl
// Both ORACLE ATTESTED as free functions by their PS2 manglings, same `__F` (no class) form as the two
// above: `vizSetOutline__Fi` and `vizAddSphere__FRC6Vectorf`. Added 2026-08-12 for cKillSphere::UpdateObject,
// which is a pure editor visualisation: outline mode off, set the colour, draw the kill volume.
void vizSetOutline(int on);                           // 0x004e8b60 (PS2 vizSetOutline__Fi) __cdecl
void vizAddSphere(const Vector &centre, float radius); // 0x004e8a80 (PS2 vizAddSphere__FRC6Vectorf) __cdecl
// 0x004e8900. SIGNATURE IS READ STRAIGHT OFF THE MANGLING `vizAddMesh__FP6VectorPUsii` = (Vector*,
// unsigned short*, int, int), and the PC's right-to-left pushes agree term for term.
// The two ints are VERTEX count then TRIANGLE count -- not index count. Evidence: cKillBox::UpdateObject
// passes 8 and 12 with the index table at 0x0054a14c, whose shorts read 0,1,2 / 2,3,0 / 6,5,4 / 4,7,6 ...
// i.e. triangle TRIPLES; 8 corners and 12 triangles is exactly a triangulated box (6 quads x 2), so the
// table is 36 shorts long.
void vizAddMesh(Vector *verts, unsigned short *tris, int numVerts, int numTris);   // 0x004e8900 __cdecl
// `from` is the base of the cylinder, `dir` a NORMALISED direction; radius then length.
void vizAddCylinder(const Vector &from, const Vector &dir, float radius, float length);  // 0x004e89e0 (PS2 0x00211C30)

// NAMES ATTESTED: LR2.MAP Visualization Objects.cpp .sbss.
struct cModel;
extern int vizOutline;    // 0x006844c8
extern int       vizCulling;   // 0x006844cc  live mode word
extern cModel *pvizModel; // 0x006844d4, PAL pvizModel at 0x003a2820
extern int       vizDefaultOutline;// 0x006844d8  saved outline flag
extern int       vizDefaultCulling;   // 0x006844dc  saved mode word

#endif // LR2_VISUALIZATIONOBJECTS_H
