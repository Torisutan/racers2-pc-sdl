// scFile Write.cpp -- the collision-shell binary WRITER (PS2 oracle: scFile Write.cpp). Backend base.
//
// TU created 2026-09-02 tick 220. The oracle puts five Write methods in this compiland --
// cCollisionShell::Write, scShape::Write, scAABBtree::Write, scMesh::Write and scTerrain::Write -- plus a
// the fmemcpy helper (LR2.MAP multidef header inline; include/FMemcpy.h, user-approved asm 07.12.2026).
// Each Write copies through a cursor local + one reused size local (the PS2 twins' shape); that is what
// puts the inlined fmemcpy's arguments in the OG's stack slots.
//
// cCollisionShell::Write 0x004fab00 lives here (the oracle files it in scFile Write.cpp; its old
// ScShell.cpp row was migrated).

#include "ScMesh.h"
#include "ScSphere.h"   // scSphere -- scShape::Write copies m_numSpheres * sizeof(scSphere)
// scAABBtree / scTerrain -- the two Write children of scShape::Write. Their declarations live with the
// Read side in scFileRead.h; included from the .cpp so neither header's closure changes.
#include "scFileRead.h"

#include "FMemcpy.h"   // fmemcpy -- attested multidef header inline; PC body is the approved inline asm
#include "MathsConstants.h"

// scMesh::Write(char*, int&, int)  (OG 0x004fad40, 0x99; PS2 0x00269530) -- serialise the mesh's two
// arrays into the output buffer: the triangles (count @+0xc, stride 0x1c, pointer @+0) followed by the
// vertices (count @+8, stride 0x18, pointer @+4). After each block the running total is advanced through
// the int& and the local cursor moves on. Returns the cursor past both blocks.
// The third parameter is never read in this body; the signature is the family's, shared with
// cCollisionShell::Write / scShape::Write / scAABBtree::Write / scTerrain::Write.
int scMesh::Write(char *buf, int &total, int mode)
{
    // ONE size local, reused for both copies, and the return is `cursor + size` -- the PS2 twin 0x269530's shape.
    // Two separate size locals swap the inlined fmemcpy's stack slots against the OG.
    char *cur = buf;
    int size = m_numTriangles * sizeof(scTriangle);
    fmemcpy(cur, m_triangles, size);
    cur += size;
    total += size;
    size = m_numVertices * sizeof(scVertex);
    fmemcpy(cur, m_vertices, size);
    total += size;
    return (int)(cur + size);
}

// scTerrain::Write(char*, int&, int)  (OG 0x004fade0, 0x1a; PS2 0x00269780) -- the whole body is a
// forward to the owned scMesh at +4, exactly as scTerrain::Read forwards to scMesh::Read at the same
// offset. The OG is six instructions: reload the three arguments, add 4 to this, tail into scMesh::Write.
int scTerrain::Write(char *buf, int &total, int mode)
{
    return m_mesh.Write(buf, total, mode);
}

// scAABBtree::Write(char*, int&, int)  (OG 0x004facd0, 0x5e; PS2 0x00269400) -- copy the node array
// (count @+4, pointer @+0) at STRIDE 2, advance the running total, then hand the advanced cursor to the
// owned scMesh at +8. The stride is not assumed: scAABBtree::Read advances its cursor by the same n*2.
int scAABBtree::Write(char *buf, int &total, int mode)
{
    char *cur = buf;
    int size = m_numNodes * sizeof(unsigned short);
    fmemcpy(cur, m_nodes, size);
    total += size;
    return m_mesh.Write(cur + size, total, mode);
}

// scShape::Write(char*, int&, int)  (OG 0x004fab80, 0x14f; PS2 0x00269000, 0x3f8) -- serialise the shape
// in the SAME ORDER scShape::Read publishes it, with the same four constants that function already
// byte-matches on: an optional 0x100 block at +0, an optional 0x14 block at +4, then count @+0x10 at
// stride 0x14 and count @+0x14 at stride 0x3c, each block advancing both the cursor and the running
// total. Finally it forwards to the two children -- the scAABBtree at +0 and the scTerrain at +4 --
// each guarded by the same non-null test that guarded its block above.
int scShape::Write(char *buf, int &total, int mode)
{
    char *cur = buf;
    int size;
    if (m_tree != 0) {
        size = 0x100;
        fmemcpy(cur, m_tree, size);
        cur += size;
        total += size;
    }
    if (m_terrain != 0) {
        size = sizeof(scTerrain);
        fmemcpy(cur, m_terrain, size);
        cur += size;
        total += size;
    }
    size = m_numSpheres * sizeof(scSphere);
    fmemcpy(cur, m_spheres, size);
    cur += size;
    total += size;
    size = m_numBoxes * sizeof(scOBox);
    fmemcpy(cur, m_boxes, size);
    cur += size;
    total += size;
    if (m_tree != 0)
        cur = (char *)m_tree->Write(cur, total, mode);
    if (m_terrain != 0)
        cur = (char *)m_terrain->Write(cur, total, mode);
    return (int)cur;
}

// ---------------------------------------------------------------------------------------------------
// MOVED HERE FROM src/scfileread/scFileRead.cpp AT t1241. The name says Read, but LR2.MAP puts
// scTerrain::Read(char*) in scFile Write.cpp -- PS2 .text 0x00269520, between scAABBtree::Write
// (0x00269400) and scMesh::Write (0x00269530). The PC side holds the SAME five functions in the
// SAME order (0x004fab80 / 0x004facd0 / 0x004fad30 / 0x004fad40 / 0x004fade0), so this body sits
// in the identical slot of a five-long order-preserving run. A method's NAME is not its compiland.
// scTerrain::Read(char*)  (OG 0x004fad30, 0x10) -- the whole body is a forward to the owned scMesh at +4.
// NOTE A GENUINE PC/PS2 DIVERGENCE: the PS2 twin 0x00269520 is EIGHT bytes, i.e. `jr ra` + `nop`, an empty
// stub that cannot contain a call. The PC build really does read the terrain mesh here.
int scTerrain::Read(int cursor)
{
    return m_mesh.Read(cursor);
}

// ---------------------------------------------------------------------------------------------------
// MOVED HERE FROM src/collision/ScShell.cpp AT t1249 -- PAYING THE DEBT THIS FILE'S OWN HEADER
// RECORDED AT TICK 220 (see the top of this file). The oracle:
//
//   16] Write__15cCollisionShellFPcRii (func,global) found in scFile Write.cpp
//
// and the PC ADDRESS agrees independently: 0x004fab00 OPENS this compiland's block. Every rowed body
// below it -- scShape::Write 0x004fab80, scAABBtree::Write 0x004facd0, scTerrain::Read 0x004fad30,
// scMesh::Write 0x004fad40, scTerrain::Write 0x004fade0 -- is scFile Write.cpp, and every rowed body
// above it (0x004fa8f0..0x004faa90) is scFile Read.cpp. It sat 0x23000 from ScShell.cpp's own cluster.
//
// WHY THE DEFERRAL OUTLIVED ~1029 TICKS: the note was prose in a comment, and the ledger row's `owner`
// read `Collision System.cpp` -- A NAME THAT DOES NOT EXIST IN LR2.MAP AT ALL. So the owner-keyed
// sweeps bucketed it to a compiland that is not in the 465-name set and reported nothing, while the
// only record of the debt was a paragraph nothing joins on.
//
// The deferral's stated reason -- "moving it means re-measuring and re-banking it" -- was correct and
// was honoured: the function was measured before the move and again after, in this TU.

#include "CollisionSystem.h"   // cCollisionShell + its Write declaration (0x004fab00); no scShape/
                               // scMesh/scTerrain definitions in its closure, so no clash with the above

// cCollisionShell::Write(char*, int&, int)  (OG 0x004fab00, 0x74 bytes) -- serialise the shell: copy the
// 0x50-byte header, blank the child-pointer slot at +0x4c in the COPY (not in `this`), account for the
// header in the running byte count, then let the embedded scShape (@+0x4) and scChilds (@+0x38) append
// themselves. scShape::Write returns the advanced cursor.
//
// BUILT WITH /Oy- : the OG has a FRAME-POINTER prologue (push ebp / mov ebp,esp, args at [ebp+8..]),
// which /O2 alone cannot produce because /O2 implies /Oy. Per-function flags variant, see the row.
//
// `err` is written then RE-READ (`mov [ebx],0` ... `mov ecx,[ebx]` / `add ecx,0x50`) rather than
// constant-folded, so the source really does assign 0 and then compound-add.
char *cCollisionShell::Write(char *dst, int &err, int size)
{
    err = 0;
    char *cur = dst;
    int n = sizeof(cCollisionShell);
    fmemcpy(cur, this, n);
    ((cCollisionShell *)dst)->m_unk4c = 0;
    err += sizeof(cCollisionShell);
    char *p = (char *)m_shape.Write(dst + sizeof(cCollisionShell), err, size);
    return m_childs.Write(p, err, size);
}
