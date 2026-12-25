// ScHierarchy.cpp — scChilds owns the child transforms, their shell indices and the child shells.
// LR2.MAP places these methods in scHierarchy.cpp.

#include "CollisionSystem.h"    // cCollisionSystem::FreeMemory (0x4b9890, static), cCollisionShell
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
cCollisionObject **scChilds::AddCollisionObjects(cCollisionObject *parent, int &outCount)
{
    if (m_numPhysics == 0) {
        outCount = 0;
        return 0;
    }
    outCount = m_numPhysics;
    cCollisionObject **arr = new cCollisionObject *[(size_t)outCount];
    for (int i = 0; i < m_numPhysics; i++) {
        cAtomPhysics *atom = parent->m_atom;
        arr[i] = (cCollisionObject *)cCollisionSystem::Add(m_shells[m_index[i]], atom);
        cCollisionObject *obj = arr[i];
        obj->m_parent = parent;
        obj->m_childIndex = (unsigned int)i & 0x7fffffff;
        int group = parent->m_partInfo.group;
        arr[i]->Update(parent->m_physics, m_physics[i], group);
    }
    return arr;
}
