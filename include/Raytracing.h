#ifndef LR2_RAYTRACING_H
#define LR2_RAYTRACING_H

// Raytracing.cpp: walks the cells of a 2D grid along a line. The callback gets a cell's (x, y).
typedef int (*RasteriseCallback)(int x, int y);   // [inferred] name

// The line in cell units: start point, direction, then the grid size.
int Rasterise(float x, float y, float dx, float dy, int cellsX, int cellsY, RasteriseCallback callback);   // 0x004f88f0
// The line in world units over a grid that starts at (originX, originY) and measures sizeX by sizeY.
int Rasterise(float x, float y, float dx, float dy, float originX, float originY, float sizeX, float sizeY,
              int cellsX, int cellsY, RasteriseCallback callback);                                       // 0x004f8da0
int Clip(float &x, float &y, float &dx, float &dy, float sizeX, float sizeY);                            // 0x004f8ab0
int ClipAxis(float position, float direction, float size, float &start, float &end);                     // 0x004f8c40

struct Vector;
// Ray (pos, dir) against triangle (a, b, c); on a hit returns non-zero with t, the normal and the hit point
// (0x004f886f copies pos to the last argument and adds t * dir to it).
// PS2 RayTriangleIntersect__FRC6VectorRC6VectorRC6VectorRC6VectorRC6VectorRfR6VectorR6Vector (0x002fee30);
// caller RayIntersectCell 0x004d6050 (Terrain Oclusion.cpp). Return type and parameter names [inferred].
int RayTriangleIntersect(const Vector &pos, const Vector &dir, const Vector &a, const Vector &b, const Vector &c,
                         float &t, Vector &normal, Vector &hit);                                        // 0x004f8470

#endif // LR2_RAYTRACING_H
