// Visualization Objects Internal.cpp -- vzVertexPack / vzTrianglePack / vzPhysics.
//
// TU NAMED BY THE ORACLE: LR2.MAP lists every method below as "found in Visualization Objects Internal.cpp".
// PC obj span 0x00501de0..0x00502ce9 -- a DIFFERENT .obj from Visualization Objects.cpp (0x004e83e0..
// 0x004e8e79, src/viz/VisualizationObjects.cpp), hence its own file (one OG .obj = one src file).
// Functions are written in PC address order (/Gy-).
//
// Outstanding bodies include vzVertexPack::Build, cPrimitiveBuffer::StackTriangles
// and vzPhysics::Transform(Vector&,Matrix&). LoadingScreens.cpp owns the folded
// PC entry shared by the two SetBuffer methods.

#include "ObjectAt.h"
#include "VisualizationObjectsInternal.h"
#include "PortableMaths.h"
#include "DebugHandling.h"   // Fatal
#include <math.h>            // sin / cos
#include <string.h>          // memcpy
#include "RGBA.h"            // cRGBA (Build's colour argument)
#include "BGRA.h"            // cBGRA (the vertex colour Build writes)
#include "TextureUV.h"       // cTextureUV
#include "MathsConstants.h"

// Room for the generic unit meshes. Names from LR2.MAP (PS2); they also give the order of this .bss, which SP5 sorts by a hash of the names.
// The sizes are the capacities the builders check.
Vector vzCubeVdata[8];   // 0x006fc100
unsigned short vzCubeIdata[36];   // 0x006fb5a4
Vector vzCylinderVdata[34];   // 0x006fb5f0
unsigned short vzCylinderIdata[192];   // 0x006fbf78
Vector vzSphereVdata[144];   // 0x006fb8a0
unsigned short vzSphereIdata[3072];   // 0x006f9da0
Vector vzConeVdata[10];   // 0x006f9cc0
unsigned short vzConeIdata[48];   // 0x006f9d38
Vector vzArrowVdata[18];   // 0x006f9be8
unsigned short vzArrowIdata[84];   // 0x006fb78c
// In the order of retail's .data and of the counts, which stand behind the hashed part of .bss: so they are written with "= 0".
Vector *vzCylinderV = vzCylinderVdata;   // 0x0054baa4
unsigned short *vzCylinderI = vzCylinderIdata;   // 0x0054baa8
int vzCylinderVnum = 0;   // 0x006fc160
int vzCylinderInum = 0;   // 0x006fc164
Vector *vzArrowV = vzArrowVdata;   // 0x0054baac
unsigned short *vzArrowI = vzArrowIdata;   // 0x0054bab0
int vzArrowVnum = 0;   // 0x006fc168
int vzArrowInum = 0;   // 0x006fc16c
Vector *vzCubeV = vzCubeVdata;   // 0x0054bab4
unsigned short *vzCubeI = vzCubeIdata;   // 0x0054bab8
int vzCubeVnum = 0;   // 0x006fc170
int vzCubeInum = 0;   // 0x006fc174
Vector *vzSphereV = vzSphereVdata;   // 0x0054babc
unsigned short *vzSphereI = vzSphereIdata;   // 0x0054bac0
int vzSphereVnum = 0;   // 0x006fc178
int vzSphereInum = 0;   // 0x006fc17c
Vector *vzConeV = vzConeVdata;   // 0x0054bac4
unsigned short *vzConeI = vzConeIdata;   // 0x0054bac8
int vzConeVnum = 0;   // 0x006fc180
int vzConeInum = 0;   // 0x006fc184

// VizCubeGeneric(Vector*,int&,unsigned short*,int&)  (OG 0x00501e70, 0x17f; PS2 twin VizCubeGeneric)
// PS2 shape: a function-local static table of the 8 unit-cube corners (guarded dynamic init: Vector has
// a ctor) and a constant 36-entry index table, both copied out.
int VizCubeGeneric(Vector *v, int &numVerts, unsigned short *indices, int &numIndices)
{
    static Vector V[8] = {                              // 0x006fb838
        Vector(-1.0f, -1.0f, -1.0f), Vector( 1.0f, -1.0f, -1.0f),
        Vector( 1.0f, -1.0f,  1.0f), Vector(-1.0f, -1.0f,  1.0f),
        Vector(-1.0f,  1.0f, -1.0f), Vector( 1.0f,  1.0f, -1.0f),
        Vector( 1.0f,  1.0f,  1.0f), Vector(-1.0f,  1.0f,  1.0f),
    };
    static unsigned short I[36] = {                     // 0x0054bacc
        0, 1, 2,  2, 3, 0,  6, 5, 4,  7, 6, 4,  2, 6, 7,  2, 7, 3,
        4, 5, 1,  0, 4, 1,  5, 6, 2,  5, 2, 1,  4, 3, 7,  0, 3, 4,
    };
    numIndices = 36;
    numVerts = 8;
    for (int i = 0; i < numVerts; i++)
        v[i] = V[i];
    for (int j = 0; j < numIndices; j++)
        indices[j] = I[j];
    return 1;
}

// VizConeGeneric(Vector*,int&,unsigned short*,int&)  (OG 0x00502000, 0x17a; PS2 0x002d3ea0 region)
// PS2 shape: an 8-step ring in the XZ plane, then the apex and the base centre after a capacity check
// (10 vertices), then 8 x 6 indices -- a side triangle and a base triangle per step -- each batch
// checked against the 48-index capacity.
int VizConeGeneric(Vector *v, int &numVerts, unsigned short *indices, int &numIndices)
{
    numVerts = 0;
    numIndices = 0;
    float angle = 0.0f;
    for (numVerts = 0; numVerts < 8; numVerts++) {
        v[numVerts] = Vector((float)Cos(angle), 0.0f, (float)Sin(angle));
        angle += PI * 0.25f;
    }
    if (numVerts + 2 > 10)
        Fatal("Wrong Number Of Vertices.");
    v[numVerts++] = Vector(0.0f, 1.0f, 0.0f);
    v[numVerts++] = Vector(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 8; i++) {
        if (numIndices + 6 > 48)
            Fatal("Wrong Number Of Indices.");
        indices[numIndices++] = (unsigned short)i;
        indices[numIndices++] = (unsigned short)((i + 1) % 8);
        indices[numIndices++] = 8;
        indices[numIndices++] = (unsigned short)((i + 1) % 8);
        indices[numIndices++] = (unsigned short)i;
        indices[numIndices++] = 9;
    }
    return 1;
}

// VizSphereGeneric(Vector*,int&,unsigned short*,int&)  (OG 0x00502180, 0x1b3; PS2 twin VizSphereGeneric)
// PS2 shape: 9 latitude rings of 16 vertices (sin of the latitude hoisted out of the ring loop), each
// vertex checked against the 144-vertex capacity, then 8 x 16 quads as two triangles each, checked
// against the 0xc00-index capacity.
int VizSphereGeneric(Vector *v, int &numVerts, unsigned short *indices, int &numIndices)
{
    float lonStep = (PI + PI) / 16.0f;
    float latStep = PI / 8.0f;
    int i, j;
    numVerts = 0;
    numIndices = 0;
    for (i = 0; i <= 8; i++) {
        float lat = (float)i * latStep;
        float r = (float)Sin(lat);
        for (j = 0; j < 16; j++) {
            float lon = (float)j * lonStep;
            v[numVerts] = Vector((float)Sin(lon) * r, (float)-Cos(lat), (float)-Cos(lon) * r);
            numVerts++;
            if (numVerts > 144)
                Fatal("Wrong Number Of Vertices.");
        }
    }
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 16; j++) {
            int j1 = (j + 1) % 16;
            if (numIndices + 6 > 0xc00)
                Fatal("Too Many Indices in VizSphere.");
            indices[numIndices++] = (unsigned short)(i * 16 + j);
            indices[numIndices++] = (unsigned short)((i + 1) * 16 + j1);
            indices[numIndices++] = (unsigned short)(i * 16 + j1);
            indices[numIndices++] = (unsigned short)(i * 16 + j);
            indices[numIndices++] = (unsigned short)((i + 1) * 16 + j);
            indices[numIndices++] = (unsigned short)((i + 1) * 16 + j1);
        }
    }
    return 1;
}

// VizArrowGeneric(Vector*,int&,unsigned short*,int&)  (OG 0x00502340, 0x206; PS2 twin VizArrowGeneric)
// PS2 shape: build a cone and a cube into local arrays, squash the cone into the arrow head (y 0.8..1.0)
// and the cube into the shaft, append both, copy the cone indices and rebase the cube's. The range check
// tests indices[i], not the entry just written -- that is the twin's code, kept as is.
int VizArrowGeneric(Vector *v, int &numVerts, unsigned short *indices, int &numIndices)
{
    Vector         coneVerts[10];
    unsigned short coneIndices[48];
    Vector         cubeVerts[8];
    unsigned short cubeIndices[36];
    int coneNumVerts = 0;
    int coneNumIndices = 0;
    int cubeNumVerts = 0;
    int cubeNumIndices = 0;
    int i;

    VizConeGeneric(coneVerts, coneNumVerts, coneIndices, coneNumIndices);
    VizCubeGeneric(cubeVerts, cubeNumVerts, cubeIndices, cubeNumIndices);

    numVerts = 0;
    for (i = 0; i < coneNumVerts; i++) {
        coneVerts[i].x *= 0.05f;
        coneVerts[i].y *= 0.2f;
        coneVerts[i].z *= 0.05f;
        coneVerts[i] += Vector(0.0f, 0.8f, 0.0f);
        v[numVerts++] = coneVerts[i];
    }
    int cubeBase = numVerts;
    for (i = 0; i < cubeNumVerts; i++) {
        cubeVerts[i].x *= 0.01f;
        cubeVerts[i].y *= 0.4f;
        cubeVerts[i].z *= 0.01f;
        cubeVerts[i] += Vector(0.0f, 0.4f, 0.0f);
        v[numVerts++] = cubeVerts[i];
    }

    numIndices = 0;
    for (i = 0; i < coneNumIndices; i++)
        indices[numIndices++] = coneIndices[i];
    for (i = 0; i < cubeNumIndices; i++) {
        indices[numIndices] = (unsigned short)(cubeBase + cubeIndices[i]);
        if (indices[i] > numVerts)
            Fatal("Wrong Index.");
        numIndices++;
    }
    return 1;
}

// VizCylinderGeneric(Vector*,int&,unsigned short*,int&)  (OG 0x00502550, 0x236; PS2 twin VizCylinderGeneric)
// PS2 shape: a 16-step bottom ring with its copy lifted by 1.0 as the top ring, then the two cap centres,
// then 16 side quads and 16 x 2 cap triangles, each batch checked against the 0xc0-index capacity.
int VizCylinderGeneric(Vector *v, int &numVerts, unsigned short *indices, int &numIndices)
{
    numVerts = 0;
    numIndices = 0;
    float angle = 0.0f;
    int i;
    for (numVerts = 0; numVerts < 16; numVerts++) {
        v[numVerts] = Vector((float)Cos(angle), 0.0f, (float)Sin(angle));
        v[numVerts + 16] = v[numVerts];
        v[numVerts + 16] += Vector(0.0f, 1.0f, 0.0f);
        angle += PI * 0.125f;
    }
    numVerts += 16;
    v[numVerts++] = Vector(0.0f, 0.0f, 0.0f);
    v[numVerts++] = Vector(0.0f, 1.0f, 0.0f);
    for (i = 0; i < 16; i++) {
        if (numIndices + 6 > 0xc0)
            Fatal("Too Many Indices in VizCylinder.");
        indices[numIndices++] = (unsigned short)((i + 1) % 16);
        indices[numIndices++] = (unsigned short)i;
        indices[numIndices++] = (unsigned short)(i + 16);
        indices[numIndices++] = (unsigned short)(i + 16);
        indices[numIndices++] = (unsigned short)((i + 1) % 16 + 16);
        indices[numIndices++] = (unsigned short)((i + 1) % 16);
    }
    for (i = 0; i < 16; i++) {
        if (numIndices + 6 > 0xc0)
            Fatal("Too Many Indices in VizCylinder.");
        indices[numIndices++] = (unsigned short)i;
        indices[numIndices++] = (unsigned short)((i + 1) % 16);
        indices[numIndices++] = 32;
        indices[numIndices++] = (unsigned short)((i + 1) % 16 + 16);
        indices[numIndices++] = (unsigned short)(i + 16);
        indices[numIndices++] = 33;
    }
    return 1;
}

// Build the generic unit meshes at start-up. Nothing reads the results. Names [inferred].
static int CubeInitialised = VizCubeGeneric(vzCubeV, vzCubeVnum, vzCubeI, vzCubeInum);   // 0x006fb5a0
static int CylinderInitialised = VizCylinderGeneric(vzCylinderV, vzCylinderVnum, vzCylinderI, vzCylinderInum);   // 0x006fbf60
static int SphereInitialised = VizSphereGeneric(vzSphereV, vzSphereVnum, vzSphereI, vzSphereInum);   // 0x006fc0f8
static int ConeInitialised = VizConeGeneric(vzConeV, vzConeVnum, vzConeI, vzConeInum);   // 0x006f9d98
static int ArrowInitialised = VizArrowGeneric(vzArrowV, vzArrowVnum, vzArrowI, vzArrowInum);   // 0x006fb788

// vzVertexPack::Reset(int,Vector*,int)  (OG 0x005028d0, 0x17 bytes; PS2 0x002d4800)
// ICF-folded with vzTrianglePack::Reset(int,unsigned short*,int) -- identical bodies.
void vzVertexPack::Reset(int n, Vector *v, int stride)
{
    elementCount = n;
    verts = v;
    strideBytes = stride;
}

// PAL 0x002d49f0 is a separate method. The PC shares the vertex Reset body.
void vzTrianglePack::Reset(int n, unsigned short *indices, int stride)
{
    elementCount = n;
    tris = indices;
    strideBytes = stride;
}

// vzVertexPack::Build(int,cRGBA,vzPhysics*,vzPhysics*)  (OG 0x005028f0, 0xfe; PS2 0x002d4810)
// PS2 shape: open the buffer for the pack, swap the colour into vertex (BGRA) order once, then per vertex
// copy it out of the strided source, apply the optional local transform and the world transform, and
// write position, colour and a zero UV.
void vzVertexPack::Build(int firstVertex, cRGBA colour, vzPhysics *world, vzPhysics *local)
{
    if (buffer->Open(firstVertex, elementCount, 1, 0) == 1) {
        cBGRA bgra;
        bgra.r = colour.r;
        bgra.g = colour.g;
        bgra.b = colour.b;
        bgra.a = colour.a;
        Vector *src = verts;
        buffer->SetVertex(firstVertex);
        for (int i = 0; i < elementCount; i++) {
            Vector p = *src;
            if (local)
                local->Transform(&p);
            world->Transform(&p);
            buffer->SetVector(p);
            buffer->SetColour(bgra);
            buffer->SetTextureCoord(0, cTextureUV(0.0f, 0.0f));
            buffer->SetNextVertex();
            src = ObjectAt<Vector>((char *)src + strideBytes);
        }
        buffer->Close(1);
    }
}

// vzVertexPack::vzVertexPack()  (OG 0x005029f0, 0x12 bytes; PS2 0x002d47b0)
// ICF-folded with vzTrianglePack::vzTrianglePack().
vzVertexPack::vzVertexPack()
{
    Reset(0, 0, 0);
}

vzTrianglePack::vzTrianglePack()
{
    Reset(0, 0, 0);
}

// The two pack setters share the PC body also emitted for SetLoadingProgress.
void vzVertexPack::SetBuffer(cVertexBuffer *vertexBuffer)
{
    buffer = vertexBuffer;
}

void vzTrianglePack::SetBuffer(cPrimitiveBuffer *primitiveBuffer)
{
    buffer = primitiveBuffer;
}

// vzTrianglePack::Build(int,int,int)  (OG 0x00502a20, 0x66 bytes; PS2 0x002d4a00)
void vzTrianglePack::Build(int baseVertex, int n, int c)
{
    int limit = buffer->numIndices / 3;
    if (elementCount + n <= limit && buffer->Open(0, (elementCount + n) * 3, 1) == 1) {
        buffer->StackTriangles(tris, elementCount, baseVertex, strideBytes, c);
        buffer->Close(1, 1);
    }
}

// vzPhysics::vzPhysics(const Vector&,const Matrix&,const Vector&)  (OG 0x00502b30, 0x44 bytes; PS2 0x002d4bb0)
vzPhysics::vzPhysics(const Vector &p, const Matrix &o, const Vector &s)
    : pos(p), ori(o), scale(s)
{
}

// vzPhysics::Transform(Vector&,Matrix&)  (OG 0x00502b80, 0x6f bytes)
void vzPhysics::Transform(Vector &v, Matrix &m)
{
    v.x *= scale.x;
    v.y *= scale.y;
    v.z *= scale.z;
    v *= ori;
    v.x += pos.x;
    v.y += pos.y;
    v.z += pos.z;
    Matrix local = m;
    m.GetMatMul(ori, local);
}

// vzPhysics::InverseTransform(Vector&)  (OG 0x00502bf0, 0x49 bytes; PS2 0x002d4d30)
void vzPhysics::InverseTransform(Vector &v)
{
    v.x -= pos.x;
    v.y -= pos.y;
    v.z -= pos.z;
    v.TransposedMatMul(ori);
    v.x /= scale.x;
    v.y /= scale.y;
    v.z /= scale.z;
}

// vzPhysics::Transform(Vector*)  (OG 0x00502c40, 0x49 bytes; PS2 0x002d4dd0)
void vzPhysics::Transform(Vector *v)
{
    v->x *= scale.x;
    v->y *= scale.y;
    v->z *= scale.z;
    *v *= ori;
    v->x += pos.x;
    v->y += pos.y;
    v->z += pos.z;
}

// vzVertexPack::Overflow(int)  (OG 0x00502c90, 0x21 bytes; PS2 0x002d4e70)
int vzVertexPack::Overflow(int n)
{
    return n + elementCount > buffer->GetNumVertices();
}

// vzTrianglePack::Overflow(int)  (OG 0x00502cc0, 0x29 bytes; PS2 0x002d4ec0)
int vzTrianglePack::Overflow(int n)
{
    return n + elementCount > buffer->numIndices / 3;
}

// cPrimitiveBuffer::StackTriangles(unsigned short*,int,int,int,int)  (OG 0x00502a90, 0xa0 bytes; PS2
// StackTriangles__16cPrimitiveBufferFPUsiiii 0x002d4ad0, adjacent to vzTrianglePack::Build, its only caller).
// Appends numTris triangles to the open index stream, rebased by baseVertex; reverseWinding swaps the last two
// corners. The source triangles are walked by a RUNTIME byte stride (strideBytes), as on PS2.
void cPrimitiveBuffer::StackTriangles(unsigned short *tris, int numTris, int baseVertex, int strideBytes,
                                      int reverseWinding)
{
    for (int i = 0; i < numTris; i++) {
        const unsigned short *tri = ObjectAt<unsigned short>((const char *)tris + i * strideBytes);
        if (!reverseWinding) {
            *nextIndex++ = (unsigned short)(tri[0] + baseVertex);
            *nextIndex++ = (unsigned short)(tri[1] + baseVertex);
            *nextIndex++ = (unsigned short)(tri[2] + baseVertex);
        } else {
            *nextIndex++ = (unsigned short)(tri[0] + baseVertex);
            *nextIndex++ = (unsigned short)(tri[2] + baseVertex);
            *nextIndex++ = (unsigned short)(tri[1] + baseVertex);
        }
    }
}
