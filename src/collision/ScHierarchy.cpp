// ScHierarchy.cpp — scChilds owns the child transforms, their shell indices and the child shells.
// LR2.MAP places these methods in scHierarchy.cpp.

#include "CollisionSystem.h"    // cCollisionSystem::FreeMemory (0x4b9890, static), cCollisionShell
#include "FMemcpy.h"           // fmemcpy -- the three variable-length copies Write inlines (PS2 0x335de0 inlines its loops)
#include "MathsConstants.h"

// scChilds::scChilds() (OG 0x004fa5e0, PS2 0x00335ce0)
scChilds::scChilds()
{
    m_physics = 0;
    m_index = 0;
    m_numPhysics = 0;
    m_shells = 0;
    m_numShells = 0;
}

// scChilds::GetPhysics(int) const  (OG 0x004fa8b0, 0x11 bytes; PS2 GetPhysics__8scChildsCFi 0x00336400)
// -- index the physics-record array based at +0x00. ATTESTED: the oracle names it outright, and the
// consumer domain agrees (cCollisionObject::Update in ScShell.cpp calls it to fetch a child's record).
//
// The `id * 0x30` stride is INDEPENDENT CORROBORATION of the scPhysics size: the OG computes it as
// `lea eax,[eax+eax*2]` / `shl eax,4` (id*3 then <<4 = *48), and 0x30 is exactly the record this TU's
// header comment and ScShell.cpp's scPhysicsView ({Vector pos; char mat[0x24];}) already model.
const scPhysics *scChilds::GetPhysics(int id) const
{
    return &m_physics[id];
}

// scChilds::~scChilds() (OG 0x004fa600, PS2 0x00335d00)
scChilds::~scChilds()
{
    if (m_shells) {
        for (int i = 0; i < m_numShells; i++)
            cCollisionSystem::FreeMemory(m_shells[i]);
        delete[] m_shells;
    }
    if (m_physics)
        delete[] m_physics;
    if (m_index)
        delete[] m_index;
    m_numPhysics = 0;
    m_numShells = 0;
}

// scChilds::AddCollisionObjects(cCollisionObject*, int&)  (OG 0x004fa7f0, 0xbd bytes; PS2 0x003362e0, 288B)
// -- register every child shell with the collision system under `parent`, returning a freshly allocated
// array of the resulting cCollisionObjects and reporting the count through `outCount`. For each child:
// look the shell up through the index array (@+0x04) into the shell array (@+0x0c), Add it against the
// parent's cAtomPhysics (@+0x34), back-link the parent at obj+0x84, store the child ordinal into the
// 31-bit bitfield at obj+0x88 (the `(x ^ v) & 0x7fffffff ^ x` idiom MSVC emits for a bitfield assign),
// and push the parent's transform down via the scPhysics Update overload -- the group id (@+0x40) goes
// through a LOCAL because that parameter is `const int&`. Body-confirmed 1:1 against the twin, which
// names all three callees (operator new, cCollisionSystem::Add, cCollisionObject::Update).
void **scChilds::AddCollisionObjects(cCollisionObject *parent, int &outCount)
{
    if (m_numPhysics == 0) {
        outCount = 0;
        return 0;
    }
    outCount = m_numPhysics;
    cCollisionObject **arr = new cCollisionObject *[outCount];
    for (int i = 0; i < m_numPhysics; i++) {
        cAtomPhysics *atom = parent->m_atom;
        arr[i] = (cCollisionObject *)cCollisionSystem::Add(m_shells[m_index[i]], atom);
        cCollisionObject *obj = arr[i];
        obj->m_parent = parent;
        obj->m_childIndex = i;
        int group = parent->m_partInfo.group;
        arr[i]->Update(parent->m_physics, m_physics[i], group);
    }
    return (void **)arr;
}

// ---------------------------------------------------------------------------------------------------
// scChilds::Read(char*)  (OG 0x004fa790)
//
// MOVED HERE FROM src/scfileread/scFileRead.cpp AT t1241, AND RENAMED. It was spelled
// `cCollisionShell::LinkChildren(int)` -- a wrong CLASS and a wrong NAME, both inferred.
//
// THE SIX-LONG ORDER-PRESERVING RUN SETTLES IT, function for function against LR2.MAP:
//     0x004fa5e0 scChilds::scChilds            PS2 0x00335CE0
//     0x004fa600 scChilds::~scChilds           PS2 0x00335D00
//     0x004fa670 scChilds::Write               PS2 0x00335DE0
//     0x004fa790 scChilds::Read                PS2 0x00336220   <- this body
//     0x004fa7f0 scChilds::AddCollisionObjects PS2 0x003362E0
//     0x004fa8b0 scChilds::GetPhysics          PS2 0x00336400
// and the TU marker at 0x004fa5d0 (a shared-header 2*PI constant) opens this compiland while the
// next one, 0x004fa8e0, opens scFile Read.cpp -- so 0x004fa790 is inside scHierarchy.cpp outright.
//
// THE BODY AGREES WITH THIS FILE'S OWN VIEW: it walks a shell array @+0xc with a count @+0x10 and
// a 0x30-stride physics base @+0x00, which is exactly what scChilds is documented as owning above,
// and its caller reaches it as `cCollisionShell + 0x38` -- where scChilds sits.
//
// SIGNATURE KEPT AS `int Read(int)`, NOT the oracle's `Read(char*)`: changing parameter or return
// types can change codegen, and this body is REIMPLEMENTED against the OG. The oracle spelling is
// recorded here instead. Its caller (cCollisionShell::Read, byte-DONE) now calls through a
// declaration-only scChilds view in scFileRead.cpp.
int scChilds::Read(int base)
{
    if (m_numShells == 0)
        return base;
    int p = base;
    m_physics = (scPhysics *)p;
    p += m_numPhysics * sizeof(scPhysics);
    m_index = (int *)p;
    p += m_numPhysics * sizeof(int);
    m_shells = (cCollisionShell **)p;
    p += m_numShells * sizeof(cCollisionShell *);
    for (int i = 0; i < m_numShells; i++) {
        m_shells[i] = (cCollisionShell *)p;
        p = m_shells[i]->Read((char *)p);
    }
    return p;
}


// ---------------------------------------------------------------------------------------------------
// scChilds::Write(char *, int &, int)  (OG 0x004fa670, 0x112 bytes; PS2 Write__8scChildsFPcRii 0x00335DE0)
//
// Third entry of the six-long scHierarchy.cpp run documented above the Read body. Serialise the node into
// the caller's buffer: append the physics-record blob (@+0x00, count @+0x08, stride 0x30), then the index
// array (@+0x04, same count, stride 4), then the child-shell pointer array (@+0xc, count @+0x10, stride 4),
// advancing the running total THROUGH THE int& after every block, then hand the buffer to each child shell
// (@+0xc[i]) via cCollisionShell::Write and add what each one reported.
//
// MEASURED, NOT ASSUMED:
//   * The guard is on +0x10 (the CHILD count), not +0x08. When it is zero the function returns the
//     INCOMING buffer untouched -- the early path joins the epilogue AFTER the ESI/EDI pops, with EAX
//     already loaded from [ebp+8].
//   * +0x08 and +0x10 are TWO DIFFERENT counts (physics records vs shells). The aside on the
//     AddCollisionObjects row that "+0x10 looks wrong" is settled here: both counts are real and this
//     body reads each in its own role.
//   * `mode` (arg3) is never read here -- only forwarded to the child. The signature is the family's.
//   * The shell-array base is RELOADED from [ebx+0xc] every iteration (not hoisted), and so is the loop
//     bound from [ebx+0x10]. Matched literally.
//   * Return value = the advanced cursor, held in a LOCAL SLOT and read once in the epilogue.
//
// BUILD VARIANT: /Oy-. The prologue is frame-pointer based (args read as [ebp+8]/[ebp+10]/[ebp+10], two
// locals at [ebp-4]/[ebp-8]) which /O2 alone cannot produce -- the same conclusion as the sibling
// cCollisionShell::Write 0x004fab00, whose row pins /Oy- for the same reason.
//
// The three copies are fmemcpy (FMemcpy.h, the jecxz-guarded rep movs helper). As on PS2, the last block's size
// variable is reused as the out parameter of each shell's Write.
char *scChilds::Write(char *buf, int &total, int mode)
{
    char *cur = buf;
    if (m_numShells == 0)
        return cur;

    int size = m_numPhysics * sizeof(scPhysics);
    fmemcpy(cur, m_physics, size);
    cur += size;
    total += size;

    size = m_numPhysics * sizeof(int);
    fmemcpy(cur, m_index, size);
    cur += size;
    total += size;

    size = m_numShells * sizeof(cCollisionShell *);
    fmemcpy(cur, m_shells, size);
    cur += size;
    total += size;

    for (int i = 0; i < m_numShells; i++) {
        cur = m_shells[i]->Write(cur, size, mode);
        total += size;
    }
    return cur;
}
