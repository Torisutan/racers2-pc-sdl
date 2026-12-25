// ScShell.cpp — cCollisionObject / cCollisionShell lifecycle (the "scShell.cpp" .obj, PC cluster
// ~0x004d7bc0-0x004d81xx, audited BY ADDRESS; sits after cRegisterSpinner in the image). PS2 twin:
// scShell.cpp. cCollisionObject embeds an scPartitionerInfo record @+0x3c and owns a heap array of
// child cCollisionObjects @+0x8c (count @+0x90). Backend: base.

#include <string.h>            // memcpy -> the /Oi generic inline expansion cCollisionShell::Write uses
#include "ScSphere.h"          // scSphere (scShape::m_spheres elements, UpdateBox)
#include "CollisionSystem.h"    // cCollisionObject; cCollisionSystem::Delete (0x4b9870, static)
#include "PartitionerInfo.h"    // scPartitionerInfo::Disable (0x4fb690), embedded @cCollisionObject+0x3c
#include "Maths.h"              // Vector / Matrix — the transform cCollisionObject::Update stores
#include "MathsConstants.h"

extern void operator delete(void *p);   // 0x004a41b0 engine op-delete

// cCollisionShell embedded sub-objects (declared-only views, reloc-masked): an scShape record @+0x4 and an
// scChilds collection @+0x38, torn down by the shell dtor.
// scShape::Write RETURNS the advanced write cursor (its result is fed straight into scChilds::Write).
// The scShape record @cCollisionShell+0x4 BEGINS with a cBoundingBox, so &shape == &shape.bbox and the
// ctor's first two calls land on the same address: 0x004f9100 = cBoundingBox::cBoundingBox() and
// 0x004f9150 = cBoundingBox::Reset() (both rowed DONE, src/collision/BoundingBox.cpp). Allocate takes
// four ints, matching the oracle's scShape::Allocate(int,int,int,int) [INFERRED from arity + receiver].
// 03.12.2026: the scShapeDelView / scChildsView / scPhysicsView / local scBoundingVolume views are
// retired -- cCollisionShell, cCollisionObject, scShape, scChilds, scPhysics and scBoundingVolume carry
// their real members in include/CollisionSystem.h (layouts from the PS2 scShell.cpp ctors).

// cCollisionObject::Update(const scPhysics&, const scPhysics&, const int&)  (OG 0x004d8090, 0x72 bytes)
// -- recompute this object's world transform from two physics records and re-register it.
//
// Note the ARGUMENT ORDER: `b` supplies the position that is copied in and rotated, `a` supplies the
// rotation and the translation added afterwards. The OG reads arg2 first (mov eax,[esp+8] before any
// push) and arg1 only after the four pushes. PS2 0x229a10 statement order; the product goes through the
// real Matrix::GetMatMul (0x004a4ea0, PS2 GetMatMul__6MatrixFRC6MatrixRC6Matrix). The `scPhysics &p`
// local [unevidenced: PS2 cannot show it] is what reaches the matrix as pos+12 (`lea ecx,[esi+12]`).
void cCollisionObject::Update(const scPhysics &a, const scPhysics &b, const int &group)
{
    scPhysics &p = m_physics;
    p.pos = b.pos;
    p.pos *= a.mat;
    p.mat.GetMatMul(a.mat, b.mat);
    p.pos.x += a.pos.x;
    p.pos.y += a.pos.y;
    p.pos.z += a.pos.z;
    m_partInfo.SetGroup(group);
    m_partInfo.Update();
}

// cCollisionShell::Write [declared-only] -- the body moved to src/scfilewrite/scFileWrite.cpp at
// t1249. LR2.MAP attests `Write__15cCollisionShellFPcRii (func,global) found in scFile Write.cpp`,
// and the PC address says the same thing: 0x004fab00 opens the scFile Write.cpp block (every rowed
// body below it through 0x004fade0 is scFile Write.cpp, every one above it is scFile Read.cpp),
// 0x23000 away from this file's own cluster at 0x004d7xxx. THAT TU's file header had recorded the
// debt since tick 220. The `sShellHeader` view went with it; scShapeDelView/scChildsView stay
// because this file's ctors and dtor still use their other members.

// cCollisionShell::cCollisionShell(const scOBox&)  (OG 0x004d78b0, 0x5e bytes) -- the scOBox overload,
// reached only from ciCollisionSystem::GenerateBoundingBoxInternal 0x004f4ff0 via placement new.
// Tag the shell (0x82), bring up the two embedded sub-objects (the scShape record @+0x4 and the
// scChilds collection @+0x38), clear the shape's seven scalars and the +0x4c slot, then reset and
// allocate a single-box shape and seed it from the caller's oriented box.
//
// The seven zero stores land BETWEEN the two sub-object ctors, which is what a member-initialiser list
// in declaration order looks like: tag, scShape (its cBoundingBox ctor + own scalars), scChilds, +0x4c.
// They are written here as explicit statements because cCollisionShell is modelled opaquely (cast
// access) -- the calls are reloc-masked, so the skeleton is identical either way.
//
// The OG materialises the shared zero into a CALLEE-SAVED register (`xor ebx,ebx`) because it is used
// eight times (seven scalars + the +0x4c slot).
// 03.12.2026: the member-initialisation order IS the OG's: m_type, scShape() (0x004f9100), the
// seven scBoundingVolume zero stores (its inline default ctor -- the scrambled order lives there),
// scChilds() (0x004fa5e0), m_unk4c -- then the body.
cCollisionShell::cCollisionShell(const scOBox &box)
    : m_type(0x82), m_unk4c(0)
{
    m_shape.Reset();
    m_shape.Allocate(0, 1, 0, 0);
    ResetBoundingBox(box);
}

// cCollisionShell::ResetBoundingBox(const scOBox&)  (OG 0x004d7910, 0x2af bytes; PS2 0x00229410) -- make the box the
// one box of the shape, and measure the shape again.
void cCollisionShell::ResetBoundingBox(const scOBox &box)
{
    m_shape.m_numBoxes = 1;
    *m_shape.m_boxes = box;
    m_bound = scBoundingVolume(m_shape.GetPmin(), m_shape.GetPmax());
}


// cCollisionShell::~cCollisionShell()  (OG 0x004d7bc0, 0x15 bytes; PS2 0x229520, non-virtual RealDtor) —
// destroy the embedded scChilds collection (@+0x38) then release the embedded scShape record (@+0x4). The
// this-null-guard + op-delete of the shell itself live in the caller's scalar-deleting wrapper. == PS2.
// 03.12.2026: an EMPTY body -- the two calls are the implicit member destructors in reverse declaration
// order: ~scChilds() (0x004fa600), then the inline ~scShape() { Delete(); } (0x004f9640), exactly the PS2
// twin's shape (which also null-guards the inlined scShape sub-object).
cCollisionShell::~cCollisionShell()
{
}

// cCollisionShell::cCollisionShell(cTerrain2*)  (OG 0x004d7be0, 0x2cf bytes; PS2 0x00229590) -- a shell round a terrain:
// the shape takes the terrain, and the volume is measured from it.
// OPEN (90%): retail expands all eight corner vectors in the volume's constructor, this build calls the last two: the
// inline budget is 71 to 124 short here (journal shell-terrain-ctor-budget).
cCollisionShell::cCollisionShell(cTerrain2 *terrain)
    : m_type(0x82), m_shape(terrain), m_unk4c(0)
{
    m_bound = scBoundingVolume(m_shape.GetPmin(), m_shape.GetPmax());
}

// cCollisionObject::cCollisionObject(cCollisionShell*, cAtomPhysics*)  (OG 0x004d7eb0, 0xe2 bytes;
// PS2 0x002296a0). Member ctors in declaration order (m_physics = scPhysics(), m_partInfo(this)), the
// scheduled zeroing, then the shell-guarded child registration and the ray/score tail.
cCollisionObject::cCollisionObject(cCollisionShell *shell, cAtomPhysics *atom)
    : m_shell(shell), m_unk38(0), m_partInfo(this), m_sphere(Vector(0.0f, 0.0f, 0.0f), 0.0f)
{
    m_atom = atom;
    if (m_shell != 0) {
        m_children = (cCollisionObject **)m_shell->m_childs.AddCollisionObjects(this, m_numChildren);
        m_parent = 0;
        m_childIndex = 0;
        m_isRay = 0;
        CalculateScore();
    }
}

// cCollisionObject::~cCollisionObject()  (OG 0x004d7fa0, 0x50 bytes; PS2 0x229840, non-virtual RealDtor) —
// if this object owns a child-object array (@+0x8c), Delete every child through the collision system
// (backward, reloading the base each iteration), op-delete the array, and clear the count (@+0x90); then
// run the embedded scPartitionerInfo record's Disable (@+0x3c) to unregister from the spatial partitioner.
// The scalar-deleting half (this-null-guard + op-delete of the object itself) lives in the caller,
// cCollisionSystem::DeleteInternal 0x004f4dc0. Body-confirmed == PS2 ~cCollisionObject.
cCollisionObject::~cCollisionObject()
{
    cCollisionObject **arr = m_children;
    if (arr != 0) {
        int i = m_numChildren - 1;
        for (; i >= 0; i--)
            cCollisionSystem::Delete(m_children[i]);
        operator delete(m_children);
        m_numChildren = 0;
    }
    // m_partInfo's destructor (0x004fb680) runs implicitly here -- the OG tail-jumps to it, and the old
    // view-based body's explicit "Disable" call was standing in for exactly that (same masked reloc).
}

// cCollisionObject::Update(const Vector&, const Matrix&, const int&)  (OG 0x004d7ff0, 0x95 bytes;
// PS2 0x002298f0, 284B) — store the object's new world transform (position @+0x04, 3x3 matrix @+0x10),
// re-register its scPartitionerInfo record (@+0x3c) under `group` and refresh its partitioner bounds, then
// push the same transform down to every child (array @+0x8c, count @+0x90) through the OTHER Update
// overload. Each child's own physics record is looked up by the id at child+0x88 (top bit masked off) in
// the shell's embedded scChilds collection (shell @+0x00, collection @+0x38). Body-confirmed 1:1 against
// the twin, which names all four callees: scPartitionerInfo::SetGroup / ::Update, scChilds::GetPhysics and
// the scPhysics Update overload.
void cCollisionObject::Update(const Vector &pos, const Matrix &mat, const int &group)
{
    scPhysics *dst = &m_physics;      // TWO-PTR-DERIVE: the matrix store is addressed off this pointer
    dst->pos = pos;
    dst->mat = mat;
    m_partInfo.SetGroup(group);
    m_partInfo.Update();
    if (m_numChildren != 0) {
        int i = 0;
        while (i < m_numChildren) {
            m_children[i]->Update(*dst, *m_shell->m_childs.GetPhysics(m_children[i]->m_childIndex), group);
            i++;
        }
    }
}

// cCollisionObject::Disable()  (OG 0x004d8110, 0x38 bytes; PS2 0x229ad0) — unregister this object's
// scPartitionerInfo record (@+0x3c) from the spatial partitioner, then recursively Disable every child in
// the owned array (@+0x8c, count @+0x90). Body-confirmed == PS2 cCollisionObject::Disable.
void cCollisionObject::Disable()
{
    m_partInfo.Disable();
    if (m_numChildren != 0) {
        for (int i = 0; i < m_numChildren; i++)
            m_children[i]->Disable();
    }
}

// cCollisionObject::Enable()  (OG 0x004d8150, 0x38 bytes; PS2 0x229bb0) — register this object's
// scPartitionerInfo record (@+0x3c) with the spatial partitioner (Enable 0x4fb710), then recursively Enable
// every child in the owned array (@+0x8c, count @+0x90). Twin of Disable. Body-confirmed == PS2.
void cCollisionObject::Enable()
{
    m_partInfo.Enable();
    if (m_numChildren != 0) {
        for (int i = 0; i < m_numChildren; i++)
            m_children[i]->Enable();
    }
}

// cCollisionObject::UpdateBox(int, const Vector&, const Quaternion&)  (OG 0x004d8300, 0x2f bytes;
// PS2 0x00229E80) -- write this object's slot in the shell's packed OBB array: shell = [this+0x00],
// element = [shell+0x0c] + index*0x14, and store the three Vector floats at +0x00/+0x04/+0x08.
// Guards (BOTH platforms): reject index < 0, reject index > [shell+0x14] -- the INCLUSIVE upper bound
// is an off-by-one in the original; reproduced, not fixed. The Quaternion is IGNORED on both
// platforms (PC pops 0xc and never reads the third stack arg; PS2 only uses the float).
void cCollisionObject::UpdateBox(int index, const Vector &v, const Quaternion &q)
{
    if (index < 0)
        return;
    cCollisionShell *shell = m_shell;
    if (index > shell->m_shape.m_numSpheres)
        return;
    shell->m_shape.m_spheres[index].centre = v;   // scSphere is 0x14 (include/ScSphere.h)
}

// [inferred] Turn a box: its axes are the columns of the matrix. LR2.MAP has a constructor of the class that takes the rotation as a Matrix, too.
static inline void SetOrientation(scOBox &box, const Matrix &rotation)
{
    rotation.GetColumn(0, box.m_axis[0]);
    rotation.GetColumn(1, box.m_axis[1]);
    rotation.GetColumn(2, box.m_axis[2]);
}

// cCollisionObject::SetupAsRay(const Vector&, const Vector&, float)  (OG 0x004d8460, 0x37a bytes; PS2 0x0022a0b0)
// Turn the shell's box into a ray: centred on `origin`, its x axis turned onto `dir`, `length` long and without
// thickness. Then the score and the bounds are taken again, and an object that is registered is entered anew.
void cCollisionObject::SetupAsRay(const Vector &origin, const Vector &dir, float length)
{
    scOBox *box = m_shell->m_shape.m_boxes;
    Matrix mat;
    mat.CreateReorientationMatrix(Vector(1.0f, 0.0f, 0.0f), dir);
    SetOrientation(*box, mat);
    box->m_centre = origin;
    box->m_halfExtent = Vector(length, 0.0f, 0.0f);
    CalculateScore();
    m_shell->m_bound = scBoundingVolume(m_shell->m_shape.GetPmin(), m_shell->m_shape.GetPmax());
    if (m_partInfo.tag != -1) {
        Disable();
        Enable();
    }
    m_isRay = 1;
}

// cCollisionShell::RayIntersect(const Vector&, const Vector&, cCollisionInfo&)  (OG 0x004d8190, 0x1a bytes).
unsigned cCollisionShell::RayIntersect(const Vector &a, const Vector &b, cCollisionInfo &ci)
{
    return m_shape.RayIntersect(a, b, ci);
}

// POOL SCALARS ARE WRITTEN AS FLOATING-POINT LITERALS HERE, NOT as externs to the banked copies.
// Measured with match_function_2.py: the OG shape is `fld dword ptr [mem] / fmul dword ptr [#]`,
// and only a literal produces it -- `x * g_half52f408` (extern float) emits the REVERSED
// `fld [#] / fmul [mem]`, a 12-instruction diff spread over 0x004d8330 and 0x004d81b0.
// 0.5f: the literal is NOT a second constant. It folded to the SAME pool slot -- the DIR32
//       reloc-addend check on 0x004d8330 reports 6/6 VERIFIED-RELOC-ADDEND against the OG's own
//       0x0052f408, so the linker resolved the literal to the banked address. Measured 2026-10-22.
// -1.0f: same literal form is used because it reproduces the OG's fld/fmul ORDER and emits no
//       fchs. Its resolved pool address is UNPROVEN for now: this function's instruction count
//       does not yet agree with the OG, and match_function_2.py skips RELOC-FIELD VERIFY in that
//       case, so no addend has been checked. TODO(C184): re-check once the counts align.
// Either way nothing is redefined here: src/data/PoolConstants.cpp keeps both definitions.

// [inferred] A diagonal matrix with the same value in all three places; the same text stands in ScShell.cpp, ScPhysics.cpp and
// MaterialPoint.cpp. Matrix::Set here: [inferred, known only from the bytes (owner OK 24.12.2026)].
inline void SetDiagonal(Matrix &matrix, float value)
{
    for (unsigned int row = 0; row < 3; row++)
        for (unsigned int column = 0; column < 3; column++)
            if (row == column)
                matrix.Set(row, column, value);
            else
                matrix.Set(row, column, 0.0f);
}

// cCollisionObject::GetOBox(scOBox&) const  (OG 0x004d8330, 0x12b bytes; PS2 0x00229ee0).
// The shell's own axis-aligned box as an oriented box, taken out to the world: the centre is turned and moved, the three
// axes are only turned. `bound` and `centre`: [inferred, known only from the bytes (owner OK 24.12.2026)].
void cCollisionObject::GetOBox(scOBox &box) const
{
    const cCollisionShell *shell = m_shell;
    if (shell != 0) {
        const scBoundingVolume &bound = shell->m_bound;
        Vector &centre = box.m_centre;
        centre = bound.max;
        centre += bound.min;
        centre *= 0.5f;
        box.m_halfExtent = bound.max;
        box.m_halfExtent -= bound.min;
        box.m_halfExtent *= 0.5f;
        SetDiagonal(*(Matrix *)box.m_axis, 1.0f);
        centre *= m_physics.mat;
        centre += m_physics.pos;
        box.m_axis[0] *= m_physics.mat;
        box.m_axis[1] *= m_physics.mat;
        box.m_axis[2] *= m_physics.mat;
    }
}

// [inferred] A point from the frame of `p` out to the world.
static inline void Transform(Vector &v, const scPhysics &p)
{
    v *= p.mat;
    v.x += p.pos.x;
    v.y += p.pos.y;
    v.z += p.pos.z;
}

// cCollisionObject::RayIntersect(const Vector&, const Vector&, cCollisionInfo&)  (OG 0x004d81b0, 0x14b; PS2 0x00229c90) --
// take the ray into the shell's own frame, test it there, and bring the hit point and normal back out.
unsigned cCollisionObject::RayIntersect(const Vector &a, const Vector &b, cCollisionInfo &ci)
{
    scPhysics inverse;
    const scPhysics &p = m_physics;
    inverse.mat.Transpose(p.mat);
    inverse.pos = p.pos;
    inverse.pos *= inverse.mat;
    inverse.pos *= -1.0f;
    Vector start = a;
    Vector dir = b;
    Transform(start, inverse);
    dir *= inverse.mat;
    unsigned hit = m_shell->RayIntersect(start, dir, ci);
    if (!hit)
        return 0;
    Transform(ci.hitPoint, m_physics);
    ci.normal *= m_physics.mat;
    ci.bodyA = m_atom;
    ci.bodyB = m_atom;
    return 1;
}
