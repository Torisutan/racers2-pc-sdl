// Visualization Objects.cpp -- the debug/editor visualisation primitives.
//
// TU NAMED BY THE ORACLE, not inferred: LR2.MAP records `vizSetColour__FRC5cRGBA (func,global) found in
// Visualization Objects.cpp` and `vizAddCylinder__FRC6VectorRC6Vectorff` likewise. The `__F` mangling
// carries no class, so every entry here is a FREE __cdecl function -- see include/VisualizationObjects.h,
// which is already the canonical spine header for them (written for AISystem.cpp's editor visualisers).
//
// Callers live in src/ai/AISystem.cpp (cAIQuad / cKillSphere / cKillBox editor visualisers); this file is
// the definition side.
//
// **CORRECTED 2026-08-20:** this header used to say 0x004e86b0 was "the first function in this TU". It is
// not -- listing the image's function table over 0x004e8400..0x004e8e00 and then WALKING THE BYTES found
// 0x004e85a0 below it, which Ghidra's own function table did not report.

#include <string.h>
#include "VisualizationObjects.h"
#include "Maths.h"   // canonical Vector (x,y,z + the (X,Y,Z) ctor) -- promoted spine, not a local view
#include "Application.h"  // cApplication::GetApp() @0x0049a760 -- the canonical static getter

#include "Models.h"
#include "RenderGroup.h"
#include "VisualizationObjectsInternal.h"
#include "FMemset.h"
#include "MathsConstants.h"

int vizOutline;   // 0x006844c8
int vizCulling;   // 0x006844cc
cModel *pvizModel;   // 0x006844d4
int vizDefaultOutline;   // 0x006844d8
int vizDefaultCulling;   // 0x006844dc


// A matrix that starts as the identity. Every identity built in this file has this inlined form. [inferred]
struct cIdentityMatrix : Matrix {
    cIdentityMatrix()
    {
        int fill = 0;   // a variable, not a literal: retail keeps the fill value in its own stack slot
        fmemset(this, fill, sizeof(Matrix));
        m[8] = 1.0f;
        m[4] = 1.0f;
        m[0] = 1.0f;
    }
};

// The transform, colour and camera position applied to everything added; vizSetToDefault restores them.
vzPhysics vizPhysics(Vector(0.0f, 0.0f, 0.0f), cIdentityMatrix(), Vector(1.0f, 1.0f, 1.0f));   // 0x00684400
cRGBA vizColour(0x80, 0x80, 0x80, 0xff);   // 0x006844c4
Vector vizCameraPos(0.0f, 0.0f, 0.0f);   // 0x00684480

// Two limits read from the application at start-up; nothing else in the game reads them.
unsigned int vizMaxIndices = cApplication::GetApp()->GetvizMaxIndices();     // 0x006843e8 [inferred]
unsigned int vizMaxVertices = cApplication::GetApp()->GetvizMaxVertices();   // 0x006844a8 [inferred]

vzVertexPack vizVertexPack;      // 0x00684490, PAL 0x003d04a0
vzTrianglePack vizTrianglePack;  // 0x006844b0, PAL 0x003d04c0

vzPhysics vizDefaultPhysics(Vector(0.0f, 0.0f, 0.0f), cIdentityMatrix(), Vector(1.0f, 1.0f, 1.0f));   // 0x00684440
cRGBA vizDefaultColour(0x80, 0x80, 0x80, 0xff);   // 0x006844a4
Vector vizDefaultCameraPos(0.0f, 0.0f, 0.0f);     // 0x006843f0

// vizActive_004e86b0  (OG 0x004e86b0, 0xe bytes, ends 0x004e86be then TWO `90`)
// The shared gate every viz entry point opens with. ADDRESS-NAMED, NOT ORACLE-NAMED: LR2.MAP lists the
// viz entry points but NOT this helper, so no name is being claimed for it.
//
// LOWEST ADDRESS IN THE TU, SO IT IS DEFINED FIRST -- under /Gy- the compiland is emitted in source
// order (32x).
//
// `xor eax,eax` / `test ecx,ecx` / `setnz al` is the canonical `!= 0` widening, and the global is read
// into ecx FIRST rather than compared in place -- which is what `pvizModel != 0` emits for an extern
// pointer, not what `!!pvizModel` or a cast would give.
//
// Not declared inline: expanding this five-instruction leaf would put it into every
// caller, and the OG emits a real `e8` CALL from all ten call sites (0x4e86c0, 0x4e86f0, 0x4e8726,
// 0x4e8830, 0x4e8890, 0x4e89e3, 0x4e8a86, 0x4e8b40, 0x4e8b60, 0x4e8b80). Inlining it here would have
// silently broken the two already-banked siblings below.
int vizActive_004e86b0()
{
    return pvizModel != 0;
}


// The PAL map names these wrappers. Its vizAddMesh(Vector*,unsigned short*,int,int)
// inlines both, passing strides of 12 and 6 followed by two zero resets.
void vizSetVertexPack(Vector *vertices, int count, int strideBytes)
{
    if (vizActive_004e86b0())
        vizVertexPack.Reset(count, vertices, strideBytes);
}

void vizSetTrianglePack(unsigned short *indices, int count, int strideBytes)
{
    if (vizActive_004e86b0())
        vizTrianglePack.Reset(count, indices, strideBytes);
}


// vizAddMesh (OG 0x004e8720, PAL 0x002118c0). Each pack writes into the
// first render group, and appends its own element count after a successful build.
void vizAddMesh(const Vector &pos, const Matrix &ori, const Vector &scale, int /*mode*/)
{
    if (vizActive_004e86b0()) {
        vzPhysics phys(pos, ori, scale);
        cRenderGroup *mesh = pvizModel->m_detailLevels->groups;
        cVertexBuffer *vertices = mesh->fc;
        cPrimitiveBuffer *indices = mesh->f10;
        mesh->m_flags.m_flag1 = vizOutline != 0;
        mesh->m_flags.m_flag2 = vizOutline != 0;
        vizVertexPack.SetBuffer(vertices);
        vizTrianglePack.SetBuffer(indices);
        int nVerts = mesh->f2;
        int nTris = mesh->f0;
        if (vizVertexPack.Overflow(nVerts)) {
            cApplication::GetApp()->DisplayStringToWindow("visualisation vertex buffer full");
            return;
        }
        if (vizTrianglePack.Overflow(nTris)) {
            cApplication::GetApp()->DisplayStringToWindow("visualisation triangle buffer full");
            return;
        }
        vizVertexPack.Build(nVerts, vizColour, &vizPhysics, &phys);
        vizTrianglePack.Build(nVerts, nTris, 0);
        int totVerts = vizVertexPack.elementCount;
        int totTris = vizTrianglePack.elementCount;
        mesh->f2 = (unsigned short)(totVerts + nVerts);
        mesh->f0 = (unsigned short)(totTris + nTris);
    }
}
// vizReset (OG 0x004e8830, 0x57 bytes; PAL 0x00211a90).
void vizReset()
{
    if (vizActive_004e86b0()) {
        vizSetToDefault(1);
        vizVertexPack.Reset(0, 0, 0);
        vizTrianglePack.Reset(0, 0, 0);
        if (pvizModel != 0) {
            cRenderGroup *group = pvizModel->m_detailLevels->groups;
            cPrimitiveBuffer *buffer = group->f10;
            group->f0 = 0; // triangle count
            group->f2 = 0; // vertex count
            buffer->nextIndex = buffer->indexBase;
        }
    }
}

// vizEntry_004e8890  (OG 0x004e8890, 0x6c bytes, ends 0x004e88fb then ONE `90`)
// The fourth unnamed viz entry point, from the guard's `references_to` list. Eight int arguments; sets up
// two of the target objects, submits a batch, then RESETS both targets to all-zero. ADDRESS-NAMED.
//
// **A DEFERRED `add esp,0x40` AT THE VERY END PAYS FOR ALL FIVE __cdecl CALLS AT ONCE** (0xc + 0xc + 0x10
// + 0xc + 0xc). Nothing is cleaned between them, so EVERY `[esp+K]` after the first call is reading
// through an esp that is still 0xc lower -- and 0x18 lower after the second. Decoding the argument
// numbers means tracking that running offset, not reading K directly.
//
// **`mov eax,0x55555556` / `imul ecx` / `shr eax,0x1f` / `add edx,eax` IS SIGNED `x / 3`** -- the
// magic-number reciprocal with the sign-bit correction. Write the plain division; MSVC re-derives it.
//
// The two trailing all-zero calls are the OG's own reset, not dead code: they are reproduced verbatim.
static void vizEntry_004e8890(const Vector &pos, const Matrix &ori, const Vector &scale, Vector *vertices, int numVertices,
                              unsigned short *indices, int numIndices, int mode)
{
    if (vizActive_004e86b0()) {
        vizSetVertexPack(vertices, numVertices, 12);
        vizSetTrianglePack(indices, numIndices / 3, 6);
        vizAddMesh(pos, ori, scale, mode);   // 0x004e8720
        vizSetVertexPack(0, 0, 0);
        vizSetTrianglePack(0, 0, 0);
    }
}

// Is the camera inside the shape? Both are defined at the end of the PC file.
int vizCameraInCylinder(const Vector &from, const Vector &dir, float radius, float length);   // 0x004e8c00
int vizCameraInSphere(const Vector &centre, float radius);                                     // 0x004e8d60

// vizAddMesh(Vector*, unsigned short*, int, int)  (OG 0x004e8900, 0xd6 bytes) -- a mesh whose vertices are
// already in world space, so it goes in with an identity transform.
void vizAddMesh(Vector *verts, unsigned short *tris, int numVerts, int numTris)
{
    vizSetVertexPack(verts, numVerts, 12);
    vizSetTrianglePack(tris, numTris, 6);
    vizAddMesh(Vector(0.0f, 0.0f, 0.0f), cIdentityMatrix(), Vector(1.0f, 1.0f, 1.0f), 0);
    vizSetVertexPack(0, 0, 0);
    vizSetTrianglePack(0, 0, 0);
}



// vizAddCylinder  (OG 0x004e89e0, 0x9a bytes, ends 0x004e8a7a then SIX `90`)
// ORACLE-ATTESTED NAME AND SIGNATURE: PS2 `vizAddCylinder__FRC6VectorRC6Vectorff`. `from` is the base of
// the cylinder, `dir` a NORMALISED direction (include/VisualizationObjects.h says so from the call side).
//
// **THE TWO LOCAL VECTORS ARE READ OFF THE IMMEDIATES, NOT GUESSED.** `{0, 0x3f800000, 0}` at frame+0 is
// an UP vector; `{radius, length, radius}` at frame+0xc is a SCALE vector -- radius on X and Z, length on
// Y, which is exactly a unit cylinder scaled to size.
//
// **THE 0x004a5290 CALL IS A THISCALL AND THAT MATTERS FOR EVERY LATER OFFSET.** It cleans its own two
// arguments, so esp returns to entry-minus-4 rather than staying 8 lower; decoding the following
// `[esp+0x50]` / `[esp+0x4c]` as arg4 / arg3 only works once that is accounted for. Reading them as if
// the call were __cdecl shifts every argument number by two.
//
// **THE TAIL CALL IS vizEntry_004e8890 (byte-matched in 33c) WITH EIGHT ARGUMENTS**, pushed
// right-to-left as (from, &ori, &scale, [0x54baa4], [0x6fc160], [0x54baa8], [0x6fc164], helperResult).
// A single `add esp,0x30` at the end pays for BOTH __cdecl calls (0x10 + 0x20) -- the 33c deferred-
// cleanup rule again.
//
// Floats are forwarded unchanged, so they push bare with NO `fstp` (31o/32h).
void vizAddCylinder(const Vector &from, const Vector &dir, float radius, float length)
{
    if (vizActive_004e86b0()) {
        Vector scale(radius, length, radius);
        Vector up(0.0f, 1.0f, 0.0f);
        Matrix ori;
        ori.CreateReorientationMatrix(up, dir);
        int v = vizCameraInCylinder(from, dir, radius, length);
        vizEntry_004e8890(from, ori, scale,
                          vzCylinderV, vzCylinderVnum, vzCylinderI, vzCylinderInum, v);
    }
}

// vizAddSphere(const Vector&, float)  (OG 0x004e8a80, 0xb8 bytes) -- the unit sphere scaled to `radius`.
void vizAddSphere(const Vector &centre, float radius)
{
    if (vizActive_004e86b0()) {
        cIdentityMatrix ori;
        Vector scale(radius, radius, radius);
        int v = vizCameraInSphere(centre, radius);
        vizEntry_004e8890(centre, ori, scale,
                          vzSphereV, vzSphereVnum, vzSphereI, vzSphereInum, v);
    }
}

// vizSetColour  (OG 0x004e8b40, 0x16 bytes, ends 0x004e8b56 then TEN `90`)
// Store the current draw colour, but only while the visualiser is live. ORACLE-ATTESTED NAME AND
// SIGNATURE: PS2 `vizSetColour__FRC5cRGBA` -- free function, one const cRGBA&. Same guard shape as
// vizSetOutline below; DEFINED FIRST here because the OG lays it out first (0x4e8b40 < 0x4e8b60) and
// under /Gy- the compiland is emitted in source order.
//
// THE EXTRA INSTRUCTION vs vizSetOutline IS THE INDIRECTION, NOT A DIFFERENT SHAPE: the argument is a
// REFERENCE, so `mov eax,[esp+4]` fetches the pointer and `mov ecx,[eax]` then reads the 4-byte colour
// THROUGH it. Written as a plain struct assignment of a 4-byte POD, which is exactly that pair.
void vizSetColour(const cRGBA &c)
{
    if (vizActive_004e86b0())
        vizColour = c;
}

// vizSetOutline  (OG 0x004e8b60, 0x13 bytes, ends 0x004e8b73 then THIRTEEN `90`)
// Store the outline flag, but only while the visualiser is live. ORACLE-ATTESTED NAME AND SIGNATURE:
// PS2 `vizSetOutline__Fi` -- free function, one int.
//
// `ret` with NO stack cleanup confirms __cdecl (a member would `ret 4`), and `mov eax,[esp+4]` reads the
// single argument with no prologue at all.
//
// THE GUARD IS THE WHOLE CONTROL FLOW: `call` / `test eax,eax` / `jz` past the store. The `jz` skips the
// store, so the store is the fall-through and therefore the `if` body -- there is no else arm to invent.
void vizSetOutline(int on)
{
    if (vizActive_004e86b0())
        vizOutline = on;
}

// (The saved/shadow state block was MOVED TO THE TOP OF THE FILE 2026-08-20 -- declarations emit nothing,
// and the two lowest-addressed functions in this TU now need them.)

// vizSetToDefault (OG 0x004e8b80, PAL 0x00211f60). The PC copies all 60 bytes
// of the default transform before restoring the optional camera and culling state.
void vizSetToDefault(int restoreCamera)
{
    if (vizActive_004e86b0()) {
        memcpy(&vizPhysics, &vizDefaultPhysics, sizeof(vizPhysics));
        vizOutline = vizDefaultOutline;
        vizColour = vizDefaultColour;
        vizCulling = vizDefaultCulling;
        if (restoreCamera) {
            vizCameraPos = vizDefaultCameraPos;
            vizCulling = 1;
        }
    }
}

// vizCameraInCylinder(const Vector&, const Vector&, float, float)  (OG 0x004e8c00, 0x153 bytes; PS2 0x002120a0)
// -- bring the camera into the space of the unit cylinder (y 0..1, radius 1) and test it there. The
// direction becomes a quaternion with w 1.0f, is normalised and turned into the cylinder's orientation.
int vizCameraInCylinder(const Vector &from, const Vector &dir, float radius, float length)
{
    if (radius < 0.0001f || length < 0.0001f)
        return 0;
    Vector pos = from;
    Quaternion rot(dir, 1.0f);
    rot.Normalise();
    Matrix ori;
    ori = rot;
    vizPhysics.Transform(pos, ori);
    Vector camera = vizCameraPos;
    vzPhysics cylinder(pos, ori, Vector(radius, length, radius));
    cylinder.InverseTransform(camera);
    if (camera.y >= 0.0f && camera.y <= 1.0f && camera.x * camera.x + camera.z * camera.z <= 1.0f)
        return 1;
    return 0;
}

// vizCameraInSphere(const Vector&, float)  (OG 0x004e8d60, 0x119 bytes) -- bring the camera into the space of
// the unit sphere and test it there.
int vizCameraInSphere(const Vector &centre, float radius)
{
    if (radius < 0.0001f)
        return 0;
    Vector pos = centre;
    vizPhysics.Transform(&pos);
    Vector camera = vizCameraPos;
    vzPhysics sphere(pos, cIdentityMatrix(), Vector(radius, radius, radius));
    sphere.InverseTransform(camera);
    if (camera.x * camera.x + camera.y * camera.y + camera.z * camera.z <= 1.0f)
        return 1;
    return 0;
}
