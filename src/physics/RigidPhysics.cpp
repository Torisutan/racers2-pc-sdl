// RigidPhysics.cpp — cMobilePhysics (rigid-body mobile physics). PS2 twin: Rigid Physics.cpp (LR2.MAP).
// Started from the AppMainLoop frame-refresh init-walk: FUN_004a3580 calls cMobilePhysics::ResetPhysicsValues
// (FUN_004a6190) once per refresh. Names confirmed from the PS2 body @0x00214550. Backend: TBD.

// App vtable view for the GetApp()->IsEditor() gate (slot 5): canonical cApplication.
#include "Application.h"

// Physics reset countdown (PS2 cMobilePhysics gp-static; PC DAT_00549bb0). Reset to 100 at the start of a
// non-editor frame refresh so the rigid-body solver re-settles for that many steps.

// cMobilePhysics — mobile rigid-body physics. Only the static frame-reset hook is modelled here so far.
#include "MobilePhysics.h"   // cMobilePhysics spine (ResetPhysicsValues = FUN_004a6190)
#include "SurfaceManager.h"
#include "Object.h"
#include "MathsConstants.h"
#include <math.h>

// The length of a physics step, from the application's frame rate.
int   cAtomPhysics::PhysicsFPS = cApplication::GetApp()->GetPhysicsFPS();        // 0x00579140
float cAtomPhysics::PhysicsDeltaTime = 1.0f / (float)cAtomPhysics::PhysicsFPS;   // 0x005790d0
float cAtomPhysics::PhysicsDeltaMS = 1000.0f / (float)cAtomPhysics::PhysicsFPS;  // 0x00579114
float cAtomPhysics::Physics30FPSRatio = 30.0f / (float)cAtomPhysics::PhysicsFPS; // 0x00579128

const float cMobilePhysics::MaxPhysicsSpeed = 331.0f;                 // 0x0053537c
float cMobilePhysics::MaxPhysicsAngSpeed = 20.0f * PI;                // 0x005790d8
float cMobilePhysics::MaxPhysicsAngSpeedSq = MaxPhysicsAngSpeed * MaxPhysicsAngSpeed; // 0x00579124
float cMobilePhysics::MaxPhysicsSpeedSq = MaxPhysicsSpeed * MaxPhysicsSpeed;          // 0x005790dc

// Gravity starts at the default; a world's own value replaces it (ChangeGravity 0x004a6020).
const float cMobilePhysics::DefaultAccelDueToGravity = -9.81f;        // 0x00535380
float cMobilePhysics::AccelDueToGravity = DefaultAccelDueToGravity;   // 0x005790cc
float cMobilePhysics::PhysicsDampingConst = AccelDueToGravity / MaxPhysicsSpeed;   // 0x00579118
float cMobilePhysics::DeltaTime = 1.0f / (float)cAtomPhysics::PhysicsFPS;   // 0x005790d4

// Below these a body may fall asleep, or is slowed down (TryToSleep 0x004a6a60).
const float cMobilePhysics::m_SleepingMinVelSq = 0.2f;                // 0x00535384
const float cMobilePhysics::m_DampingMinwSq = 50.0f;                  // 0x00535388
const float cMobilePhysics::m_SleepingMinwSq = 5.0f;                  // 0x0053538c
const int cMobilePhysics::MobilePhysicsGroupValueMin = 100;           // 0x00535390
const int cMobilePhysics::MobilePhysicsGroupValueMax = 499;           // 0x00535394

// PC 0x004a6020, PAL 0x002142f0.
void cMobilePhysics::ChangeGravity(float g)
{
    AccelDueToGravity = g;
    PhysicsDampingConst = g / MaxPhysicsSpeed;
}

// Rigid Physics.cpp .sdata run (LR2.MAP order; PC .data 0x00549bb0.., initial values read from the PC image).
int cMobilePhysics::MobilePhysicsGroupValue = MobilePhysicsGroupValueMin;    // 0x00549bb0
int cMobilePhysics::NextMobileGroup = 1;              // 0x00549bb4 (PS2 NextMobileGroup__14cMobilePhysics 0x003a1260)
int cAtomPhysics::UniqueFrameID = 0x40000000;         // 0x00549bb8

// PC 0x004a6070 (`ret 8`), PS2 __ct__14cMobilePhysicsFP7cObjectPC18sInitMobilePhysics 0x00214320. Both inline the
// header cAtomPhysics(cObject*, const sInitAtomPhysics*) ctor (vptr 0x00531c3c) before installing 0x00535398;
// statement order is the PS2 body's (docs/ai/discovery/RigidPhysics.md).
cMobilePhysics::cMobilePhysics(cObject *object, const sInitMobilePhysics *init)
    : cAtomPhysics(object, init)
{
    m_a0 = 0;
    m_a1 = 0;
    m_physGroup = NextMobileGroup;
    NextMobileGroup++;
    m_mass = init->mass;
    m_invMass = 1.0f / m_mass;
    m_inertia = init->inertia;
    m_inertia *= m_invMass;
    m_initData = init;
    InitMobilePhysics(object);
}

// PC 0x004a6620, PAL 0x00214a80.
int cMobilePhysics::StandardPreparePhysics()
{
    if (m_parentPhysics)
        return AttachedPreparePhysics();
    m_accum108.SetScaled(m_angMomentum, PhysicsDampingConst);
    m_accumFC.SetScaled(m_linMomentum, PhysicsDampingConst);
    m_accumFC.y += AccelDueToGravity * m_mass;
    if (m_immobile) {
        m_accum108 = Vector(0.0f, 0.0f, 0.0f);
        m_accumFC = Vector(0.0f, 0.0f, 0.0f);
    }
    return 0;
}

// PC 0x004a6480, PAL 0x002148b0.
void cMobilePhysics::StoreCurrentInvI()
{
    Matrix inverse;
    inverse.TransposedDiagMatMul(m_inertia, mat);
    m_matD8.GetMatMul(mat, inverse);
}

// PC 0x004a64c0, PAL 0x002148f0.
void cMobilePhysics::UpdateVelAndw()
{
    m_vel.SetScaled(m_linMomentum, m_invMass);
    m_angVel = m_angMomentum;
    m_angVel *= m_matD8;

    float speedSquared = m_vel.x * m_vel.x + m_vel.y * m_vel.y + m_vel.z * m_vel.z;
    if (speedSquared > MaxPhysicsSpeedSq) {
        float factor = (float)sqrt(MaxPhysicsSpeedSq / speedSquared);
        m_linMomentum *= factor;
        m_vel *= factor;
    }
    Vector &angVel = GetAngVel();
    speedSquared = angVel.x * angVel.x + angVel.y * angVel.y + angVel.z * angVel.z;
    if (speedSquared <= MaxPhysicsAngSpeedSq)
        return;
    float factor = (float)sqrt(MaxPhysicsAngSpeedSq / speedSquared);
    m_angMomentum *= factor;
    angVel *= factor;
}

// PC 0x004a67b0, PAL 0x00214b50.
int cMobilePhysics::StandardUpdatePhysics()
{
    if (m_parentPhysics)
        return AttachedUpdatePhysics();
    CheckIfObjectCanSleepNow();
    if (m_owner->m_State.IsSleeping())
        return 0;
    if (m_immobile)
        return 0;

    pos.AddScaled(DeltaTime, m_vel);
    m_linMomentum.AddScaled(DeltaTime, m_accumFC);
    m_angMomentum.AddScaled(DeltaTime, m_accum108);

    Quaternion spin(m_angVel, 0.0f);
    spin *= quat;
    spin *= DeltaTime * 0.5f;
    float halfTimeSquared = DeltaTime * DeltaTime * 0.5f;
    pos.AddScaled(halfTimeSquared * m_invMass, m_accumFC);

    Vector angular = m_accum108;
    angular *= m_matD8;
    Quaternion spinChange(angular, 0.0f);
    spinChange *= quat;
    spinChange *= halfTimeSquared * 0.5f;
    quat += spinChange;
    quat += spin;
    quat.Normalise();
    mat = quat;
    StoreCurrentInvI();
    UpdateVelAndw();
    return 1;
}

// PC 0x004a6710. Inlined at the start of PAL StandardUpdatePhysics.
void cMobilePhysics::CheckIfObjectCanSleepNow()
{
    if (m_flag1) {
        float vz = m_vel.z;
        float vy = m_vel.y;
        float vx = m_vel.x;
        if (vx * vx + vy * vy + vz * vz < 0.01f) {
            float wz = m_angVel.z;
            float wy = m_angVel.y;
            float wx = m_angVel.x;
            if (wx * wx + wy * wy + wz * wz < 0.5f) {
                m_owner->m_State.SetFlag1(1);
            }
        }
    }
    m_flag1 = 0;
}

// PC 0x004a6a60, PAL 0x00215130.
void cMobilePhysics::TryToSleep()
{
    if (CanBePutToSleep() != 0) {
        if (m_vel.x * m_vel.x + m_vel.y * m_vel.y + m_vel.z * m_vel.z <= m_SleepingMinVelSq) {
            float speed = m_angVel.x * m_angVel.x + m_angVel.y * m_angVel.y + m_angVel.z * m_angVel.z;
            if (speed < m_SleepingMinwSq) {
                m_flag1 = 1;
                return;
            }
            if (speed < m_DampingMinwSq) {
                m_angMomentum *= 0.7f;
                m_angVel *= 0.5f;
                m_accum108 = Vector(0.0f, 0.0f, 0.0f);
            }
        }
    }
    m_flag1 = 0;
}

int cMobilePhysics::AttachedUpdatePhysics()
{
    return 0;
}

int cMobilePhysics::AttachedPreparePhysics()
{
    return 0;
}

// cMobilePhysics::ResetPhysicsValues()  (OG FUN_004a6190, 0x1b bytes; PS2 0x214550) -- outside the editor,
// arm the physics reset countdown. Static (no `this`); GetApp()->IsEditor() gates it.
void cMobilePhysics::ResetPhysicsValues()
{
    if (cApplication::GetApp()->IsEditor() == 0)
        MobilePhysicsGroupValue = MobilePhysicsGroupValueMin;
}

// cMobilePhysics::BumpMobilePhysicsValue()  (OG 0x004a61b0, 0x1d) -- advance the group counter, wrapping 499 -> 100. PS2 inlines this into
// InitMobilePhysics (0x214590 tail); the PC keeps it out of line. LR2.MAP lists the name as unused.
void cMobilePhysics::BumpMobilePhysicsValue()
{
    if (++MobilePhysicsGroupValue > MobilePhysicsGroupValueMax)
        MobilePhysicsGroupValue = MobilePhysicsGroupValueMin;
}

// cMobilePhysics::InitMobilePhysics(cObject*)  (OG 0x004a61d0, 0x1d1; PS2 InitMobilePhysics__14cMobilePhysicsFP7cObject
// 0x214590) -- clear the momenta/derived vectors and accumulators, rebuild the inverse inertia and velocities,
// reset the parent link to identity, take a new physics group, and (if built from an init descriptor) reload
// the pose from it; a body heavier than 999999.9 takes its immobile bit from slot 0.
void cMobilePhysics::InitMobilePhysics(cObject * /*owner*/)
{
    Vector zero(0.0f, 0.0f, 0.0f);
    m_flag1 = 0;
    m_linMomentum = zero;
    m_angMomentum = zero;
    m_vel = zero;
    m_angVel = zero;
    m_accumFC = zero;
    m_accum108 = zero;
    StoreCurrentInvI();
    UpdateVelAndw();
    m_relPos = Vector(0.0f, 0.0f, 0.0f);
    m_relQuat = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    m_physGroup = MobilePhysicsGroupValue;
    m_98 = MobilePhysicsGroupValue;
    m_parentPhysics = 0;
    BumpMobilePhysicsValue();
    if (m_initData) {
        if (m_initData->mass > 999999.9f) {
            int immobile = 1;
            if (IsMobile(0) == 0)
                immobile = 0;
            m_immobile = (unsigned int)immobile & 1;
        }
        pos = m_initData->pos;
        quat = m_initData->quat;
        mat = quat;
        m_a0 = 0;
        StoreCurrentInvI();
    }
}

// cAtomPhysics::SetPosition(const Vector&)  (PC 0x004a63b0, PAL 0x00214740). Virtual slot 8.
void cAtomPhysics::SetPosition(const Vector &p)
{
    pos = p;
    if (m_owner->m_renderObject)
        m_owner->StoreSubFrameState(pos, quat);
}

// cAtomPhysics::SetOrientation(const Quaternion&)  (PC 0x004a63f0, PAL 0x002147a0). Virtual slot 9.
void cAtomPhysics::SetOrientation(const Quaternion &q)
{
    quat = q;
    mat = quat;
    if (m_owner->m_renderObject)
        m_owner->StoreSubFrameState(pos, quat);
}

// cAtomPhysics::GetSurfaceProps()  (PC 0x004a6440, PAL 0x00214810).
// PC slot 20 is cSurfaceManager::GetpSurface. PAL calls it through the named pSurfaceManager.
sPhysicalSurfaceProps *cAtomPhysics::GetSurfaceProps()
{
    cSurfaceManagerBase *manager = cSurfaceManagerBase::pSurfaceManager;
    return manager->GetpSurface(f58);
}

// cAtomPhysics::GetSurfacePropsAtPos(sPhysicalSurfaceProps &, const Vector &, float)
// (OG 0x004a6460, 0x19 bytes, ends 0x004a6479)
// The PC build is a passthrough: it hands back this body's own surface properties and **ignores both the
// position and the radius**. Ten instructions, and they add up exactly: 1+1+5+4+5+2+2+1+1+3 = 25 = 0x19.
//
// **ABSENT FROM GHIDRA'S FUNCTION TABLE** -- found by walking the bytes after GetSurfaceProps above.
//
// **`ret 0xc` = THREE STACK ARGUMENTS, AND THE OUT-REFERENCE IS THE FIRST OF THEM.** The frame arithmetic,
// done rather than eyeballed: at entry `[E+4]`=arg0, `[E+8]`=arg1, `[E+0xc]`=arg2; `push esi` and
// `push edi` shift esp by 8, and **the nullary thiscall between them moves esp by nothing**, so the
// `mov edi,[esp+0xc]` reads `[E+4]` = ARG0. That matches the oracle's signature, which puts the
// `sPhysicalSurfaceProps&` first.
//
// **`rep movsd` with ECX=5 is the 0x14 struct assignment** -- the same size the type's own placeholder
// records, so the copy is spelled as a plain assignment and the count falls out of sizeof.
//
// ECX is never touched before the call, so the entry `this` flows straight through to the nullary
// GetSurfaceProps (the 32b/32p lever).
void cAtomPhysics::GetSurfacePropsAtPos(sPhysicalSurfaceProps &out, const Vector &, float)
{
    out = *GetSurfaceProps();
}


// cMobilePhysics::GetAttachedPos() const  (OG 0x004a6e00, 0xa8 bytes, ends 0x004a6ea8 then EIGHT `90`)
// Transform this body's attached offset (@+0x7c) out of the attached source object's frame and back into
// world space: copy it to a local, rotate by the source's matrix (provider slot 6), then add the source's
// position (provider slot 5). Result lands in the shared scratch and its address is returned.
//
// **`sub esp,0xc` IS THE LOCAL Vector, AND THE THREE `mov` COPIES IN / THREE `fadd` OUT CONFIRM IT** --
// the copy from +0x7c is three plain dword moves (a whole-Vector assignment), the accumulate is three
// `fld`/`fadd`/`fstp` triples.
//
// **THIS FUNCTION CONFIRMS Maths.h's ADDRESS FOR `Vector::operator*=(const Matrix&)`: it calls 0x004a4e00,
// exactly what that header documents.** SetAttachedPos's tail call is 0x004a4e50 -- a DIFFERENT function,
// Vector::TransposedMatMul.
//
// The OG reloads `[this+0xa4]` for BOTH provider dispatches, and `pop esi` lands in the middle of the
// x87 accumulate -- both transcribed rather than tidied (32f).
Vector *cMobilePhysics::GetAttachedPos() const
{
    Vector v = m_relPos;
    v *= *m_parentPhysics->GetRotationMat();
    const Vector *o = m_parentPhysics->GetPosition();
    v.x += o->x;
    v.y += o->y;
    v.z += o->z;
    static Vector ReturnPos;            // 0x00579108
    ReturnPos = v;
    return &ReturnPos;
}

// cMobilePhysics::GetRelativeAttachedPos(Vector &)  (OG 0x004a6ec0, 0x33 bytes, ends 0x004a6ef3 then
// THIRTEEN `90`) -- the out-param sibling of GetAttachedPos directly above: same attached offset (@+0x7c),
// same rotation by the attached source object's matrix (provider slot 6), but it stops there. No source
// POSITION is added and no static is touched, so the result is the offset expressed in the source object's
// frame -- which is exactly what the oracle's name says.
//
// **NAMED BY THE ORACLE, NOT BY PC INFERENCE**: LR2.MAP has
// `GetRelativeAttachedPos__14cMobilePhysicsFR6Vector (func,global) found in Rigid Physics.cpp` at PS2
// 0x002157A0, and lists it immediately AFTER cMobilePhysics::GetAttachedPos -- the same neighbour order as
// the PC addresses. `FR6Vector` (no `C`) = a NON-const member taking `Vector&`, and the PC body agrees:
// `ret 4` for the one stack argument, and no `const` on the receiver.
//
// `mov edx,esi` / `mov ecx,esi` are the same out-param pointer reused as the copy destination and then as
// the operator's receiver; only ONE provider dispatch happens here, so there is no reload to transcribe.
void cMobilePhysics::GetRelativeAttachedPos(Vector &out)
{
    out = m_relPos;
    out *= *m_parentPhysics->GetRotationMat();
}

// cMobilePhysics::GetOffsetFromParentVelWS(Vector &, Vector &)  (OG 0x004a6f00, 0xe2 bytes, ends
// 0x004a6fe2 then FOURTEEN `90` -- 0xf0 is the padded STRIDE, not the size)
// World-space velocity of a point offset from the parent body: rotate the offset into world space, then
// v_point = v_linear + w x r. Oracle-named (`GetOffsetFromParentVelWS`, PS2 0x00215800), listed between
// GetRelativeAttachedPos and GetAttachedMat -- exactly the PC order.
//
// **`ret 8` = two reference arguments, and `offset` is the FIRST**: the guard's `push 0` and the slot-0
// dispatch sit before the reads, so `[esp+0x14]`/`[esp+0x18]` are arg0/arg1 respectively.
//
// **THE GUARD IS PROVIDER SLOT 0 CALLED WITH A SINGLE 0.** When it returns false the OG zeroes BOTH a
// local Vector AND the out-param -- the local's three stores are DEAD (nothing reads them), which is what
// a constructed zero Vector assigned out produces.
//
// **THE CROSS PRODUCT IS w x r, NOT r x w**, and each component was verified against its FMUL/FSUBP pair
// rather than assumed: x = r.z*w.y - r.y*w.z, y = r.x*w.z - r.z*w.x, z = r.y*w.x - r.x*w.y.
void cMobilePhysics::GetOffsetFromParentVelWS(Vector &offset, Vector &velWS)
{
    // NOT HOISTED: the OG holds `this` in esi and RE-READS `[esi+0xa4]` at each use, the same pattern
    // 33l/33m transcribed rather than tidied (the 32f rule).
    if (m_parentPhysics->IsMobile(0) == 0) {
        Vector zero(0.0f, 0.0f, 0.0f);
        velWS = zero;
        return;
    }
    Vector r = offset;
    cMobilePhysics *p = (cMobilePhysics *)m_parentPhysics;
    r *= *p->GetRotationMat();
    // PS2 0x215800 shape: cross product stored z, x, y (x and y held, z stored straight away), then the
    // linear velocity added (inline Vector::operator+=). Matches the OG's late x/y stores.
    float cx = r.z * p->m_angVel.y - r.y * p->m_angVel.z;
    float cy = r.x * p->m_angVel.z - r.z * p->m_angVel.x;
    velWS.z = r.y * p->m_angVel.x - r.x * p->m_angVel.y;
    velWS.x = cx;
    velWS.y = cy;
    velWS += p->m_vel;
}

// cMobilePhysics::GetAttachedMat() const  (OG 0x004a6ff0, 0x3f bytes) -- rebuild the shared scratch matrix from
// this body's attached quaternion (GetAttachedQ) and return it; the static's dtor is lazily atexit-registered.
Matrix *cMobilePhysics::GetAttachedMat() const
{
    static Matrix Temp;                 // 0x005790e0
    Temp = *GetAttachedQ();
    return &Temp;
}

// (cAttachedProvider is declared above, before GetAttachedPos -- the lowest-addressed user of it.)

// cMobilePhysics::GetAttachedQ() const  (OG 0x004a7040, 0x6c bytes) -- copy the attached source object's
// quaternion (provider slot 7) into the shared scratch quaternion, post-process it (Fn4a5500 with this+0x88),
// and return it; the static's dtor is lazily atexit-registered on first call.
Quaternion *cMobilePhysics::GetAttachedQ() const
{
    static Quaternion q;
    q = *m_parentPhysics->GetQuaternion();
    q *= m_relQuat;
    return &q;
}

// cMobilePhysics::SetAttachedPos(const Vector&)  (OG 0x004a70c0, 0x6c bytes, then ONE `90`) -- store the
// world position into this body's attached-position slot (@+0x7c), rebase it to the attached source object's
// own position, then rotate the offset into that object's frame.
//
// **`sub esp,0x24` + `ret 4` = THISCALL WITH ONE STACK ARGUMENT**, matching MobilePhysics.h's declaration.
// The 0x24 frame is exactly the matrix local -- no other locals exist.
//
// **THE 0x24 STACK LOCAL IS A MATRIX AND THE CALLEE PROVES IT**: `push <slot-7 result>` / `lea ecx,[esp+0xc]`
// / `call 0x004a4d30` is Matrix::operator=(const Quaternion&), the same callee GetAttachedMat's scratch uses,
// and Maths.h's Matrix is 3x3 row-major = 0x24. Size and callee corroborate.
//
// **THE PROVIDER IS DISPATCHED TWICE AND THE OG RELOADS `[this+0xa4]` BOTH TIMES** -- two separate
// `mov ecx,[edi+0xa4]` / `mov <r>,[ecx]` pairs, not one cached pointer. Transcribed as two reads (32f).
//
// The three `fld`/`fsub`/`fstp` triples are a component-wise subtract on the Vector at +0x7c; the initial
// copy of the argument is three plain dword moves, so it is a whole-Vector assignment, not float arithmetic.
// Both maths callees are __thiscall and clean their own argument, which keeps esp balanced across the pair.
void cMobilePhysics::SetAttachedPos(const Vector &p)
{
    Vector *v = &m_relPos;
    *v = p;
    const Vector *o = m_parentPhysics->GetPosition();
    v->x -= o->x;
    v->y -= o->y;
    v->z -= o->z;
    Matrix m;
    m = *m_parentPhysics->GetQuaternion();
    v->TransposedMatMul(m);
}

// cMobilePhysics::SetAttachedQ(const Quaternion&)  (OG 0x004a7130, 0x58 bytes) -- store the CONJUGATE of the
// attached source object's quaternion into this body's attached-Q slot (@+0x88): copy the 4 components (integer
// movs), negate x/y/z (FCHS), keep w, then post-process via Fn4a5500 with the passed quaternion.
void cMobilePhysics::SetAttachedQ(const Quaternion &q)
{
    // PS2 0x215ab0: copy, negate x/y/z, and a w = w self-store -- an inlined conjugate.
    // The self-store survives (OG and PS2) only when source and destination are different references,
    // as in an inlined conjugate(dst, src) helper [unevidenced: helper unattested; a single ref drops it].
    m_relQuat = *m_parentPhysics->GetQuaternion();
    Quaternion &r = m_relQuat;
    const Quaternion &s = m_relQuat;
    r.x = -s.x;
    r.y = -s.y;
    r.z = -s.z;
    r.w = s.w;
    r *= q;
}

#include "ClassRegistration.h"

// cWorldProperties -- the world-gravity object (discovery docs/ai/discovery/RigidPhysics.md). NAME of the
// ctor 0x004a7190 ATTESTED (LR2.MAP stripped-function list); cObject-derived, 0x58, no members and no
// virtuals of its own (vtable 0x005353ec = cObject's slots). Only this TU uses these types, so they stay here
// [inferred placement]. sInitWorldProperties: only +0x34 is read; field name + total size [inferred].
struct sInitWorldProperties : sInitCObject {
    float gravity;                                    // +0x34 -> cMobilePhysics::ChangeGravity
};
struct cWorldProperties : cObject {                   // 0x58
    cWorldProperties(sInitWorldProperties *init);     // 0x004a7190
};

// cWorldProperties::cWorldProperties(sInitWorldProperties*)  (OG 0x004a7190, 0x35 bytes) -- set the world's gravity.
cWorldProperties::cWorldProperties(sInitWorldProperties *init)
    : cObject(9, init, 0)
{
    cMobilePhysics::ChangeGravity(init->gravity);
}

// cRegisterWorldProperties -- the object-registry factory for cWorldProperties (PC vtable 0x0053543c).
// MakeGameObj is LR2.MAP multidef = defined in the class body; it calls the out-of-line ctor (no hand vptr).
struct cRegisterWorldProperties : cClassRegistration {
    cRegisterWorldProperties() : cClassRegistration("cWorldProperties") {}   // 0x004a71e0
    void *MakeGameObj(int /*version*/, void *initData)                           // 0x004a7200 (PS2 0x00215c00)
    {
        return new cWorldProperties((sInitWorldProperties *)initData);
    }
};

cRegisterWorldProperties gRegisterWorldProperties;   // 0x00579148

// cMobilePhysics::LinkToParentPhysics(cAtomPhysics*, int)  (PC 0x004a6bb0, PAL 0x002152d0).
void cMobilePhysics::LinkToParentPhysics(cAtomPhysics *parent, int flag)
{
    if (flag == 0) {
        m_relPos = *GetPosition();
        m_relQuat = *GetQuaternion();
        m_98 = m_physGroup;
        m_physGroup = parent->GetPhysicsGroup();
    }
    m_parentPhysics = parent;
}

// cMobilePhysics::UnlinkFromParentPhysics(int)  (PC 0x004a6c30, 0x1ce; PAL UnlinkFromParentPhysics__14cMobilePhysicsFi
// 0x215390) -- unless keepPose, take the world pose from the (still parented) getters, clear both accumulators,
// restore the group, convert the parent-relative velocity into momentum, inherit the parent's angular velocity
// (if it is mobile) and turn it back into angular momentum; then drop the parent link. PC calls StoreCurrentInvI /
// UpdateVelAndw where PAL inlines them.
void cMobilePhysics::UnlinkFromParentPhysics(int keepPose)
{
    if (keepPose == 0) {
        pos = *GetPosition();
        quat = *GetQuaternion();
        mat = quat;
        Vector zero(0.0f, 0.0f, 0.0f);
        m_accum108 = zero;
        m_accumFC = zero;
        m_physGroup = m_98;
        Vector velWS;
        GetOffsetFromParentVelWS(m_relPos, velWS);
        float mass = m_mass;
        Vector &momentum = m_linMomentum;
        momentum.x = mass * velWS.x;
        momentum.y = mass * velWS.y;
        momentum.z = mass * velWS.z;
        m_angMomentum = Vector(0.0f, 0.0f, 0.0f);
        StoreCurrentInvI();
        cAtomPhysics *parent = GetpParentPhysics();
        if (parent->IsMobile(0) == 0)
            m_angVel = Vector(0.0f, 0.0f, 0.0f);
        else
            m_angVel = ((cMobilePhysics *)parent)->m_angVel;
        Matrix inv;
        inv.Invert(m_matD8);
        m_angMomentum = m_angVel;
        m_angMomentum *= inv;
        UpdateVelAndw();
    }
    m_parentPhysics = 0;
}
