// SplineSkeleton.cpp - cSplineSkeleton (a cObject-derived game object that drives a cSkeleton along a
// cSpline). PS2 twin: SplineSkeleton.cpp / cSplineSkeleton (LR2.MAP). Fresh TU opened 2026-07-21 from
// tools/worklist.py; every method body-confirmed against its PS2 twin before reconstruction.

#include "SplineSkeleton.h"
#include "Maths.h"      // extern const float PI, Vector
#include "String24.h"   // String24 name buffer + its inlined operator==
#include "MathsConstants.h"

// cObject::GetcObject(const String24&, int, cLayerMask*) - the by-name object-instance lookup (PS2
// GetcObject__7cObjectFRC8String24iP10cLayerMask). Compiled __cdecl on PC (three pushed args, `add esp,0xc`
// at the call site), so it is declared as a free function here; the reloc is masked either way.
struct cLayerMask;

// The 32-byte all-zero .data global the OG passes to String24::String24(const char*) when it builds the
// "is this name unset?" comparison temp. Its SOURCE NAME IS UNKNOWN (not in LR2.MAP), so it is named after
// its address; all that is established is that it reads as an empty C string.

// cSplineSkeleton::cSplineSkeleton(sInitSplineSkeleton *)  (OG 0x004d62b0, 0x9a bytes; PS2 0x002c60a0) - copy the
// motion parameters out of the spawn blob; the spline and skeleton are looked up later by InitialiseObject.
cSplineSkeleton::cSplineSkeleton(sInitSplineSkeleton *init)
    : cObject(7, init, 0),
      m_spline(0),
      m_skeleton(0),
      _unk94(0.0f),
      m_a0(0.0f, 0.0f, 0.0f),
      m_ac(init->f64),
      m_b0(init->f68),
      m_speedPercent(init->speedPercent),
      m_animSpeed(init->animSpeed),
      m_animReset(0)
{
    m_speed = 0.0f;
    m_flags = 2;
}

// cSplineSkeleton::ResetAnimParams()  (OG 0x004d6aa0, 0x38 bytes; PS2 0x002c6990) - reset the skeleton's
// animation state: cAnimMaster::ResetAnimations() on the skeleton's anim master (+0x8c ->+0x1e4), seed its
// +0x8c from our +0xb8, then clear our +0xbc. Body-confirmed vs PS2 0x2c6990: identical call, identical
// chain, identical offsets on both platforms. The OG RE-DERIVES the skeleton->animMaster chain for the
// store instead of caching it across the call, so the source re-spells it (SPLINESKEL_ANIM twice).
void cSplineSkeleton::ResetAnimParams()
{
    m_skeleton->m_animMaster->ResetAnimations();
    float v = m_animSpeed;
    m_skeleton->m_animMaster->m_speedF = v;
    m_animReset = 0;
}

// cSplineSkeleton::StartMotion()  (OG 0x004d6530, 0x65 bytes; PS2 0x002c6480) - begin the spline motion:
// with both the skeleton (+0x8c) and the spline (+0x88) present, seed the motion speed
// (+0x98 = +0xb4 * +0x90 * 0.01f), clear flag bit 0x20 in +0x9c, then set bit 0 of the skeleton's
// +0x54 sub-object flags from its slot-0 virtual call. Body-confirmed vs PS2 0x2c6480: same guard, same
// product, same 0.01 scale (PC pool constant @0x0052f3bc reads 0x3c23d70a = 0.01f), same bit ops. The
// sub-object offsets differ by platform (PC skeleton+0x54 / flags +0xc, PS2 +0x50 / flags +0x8) and the
// vtable slot differs by the PS2's 2-slot prefix -- PC wins for the PC deliverable.
void cSplineSkeleton::StartMotion()
{
    if (m_skeleton != 0 && m_spline != 0) {
        m_speed = m_speedPercent * m_splineLength * 0.01f;
        m_flags &= 0xffffffdf;
        cAtomPhysics *s = m_skeleton->m_physics;
        int on = 1;
        if (s->IsMobile(0) == 0)
            on = 0;
        s->m_immobile = on;
    }
}

// cSplineSkeleton::StopMotion()  (OG 0x004d65a0, 0x2e bytes; PS2 0x002c6540) - the inverse of StartMotion:
// with both the skeleton (+0x8c) and the spline (+0x88) present, clear bit 0 of the skeleton sub-object's
// flags and set flag bit 0x20 in +0x9c. Body-confirmed vs PS2 0x2c6540 (same guard, same two bit ops; the
// PS2 twin reaches the sub-object at skeleton+0x50 and its flag byte at +0x8, PC at +0x54 / +0xc).
// The bit clear is the inlined cAtomPhysics::SetImmobile(0), as in cSplineLinker::StopMotion.
void cSplineSkeleton::StopMotion()
{
    if (m_skeleton != 0 && m_spline != 0) {
        m_skeleton->m_physics->SetImmobile(0);
        m_flags |= 0x20;
    }
}

// cSplineSkeleton::SetSplineAndSkeleton(cSpline*, cSkeleton*)  (OG 0x004d64d0, 0x53 bytes; PS2 0x002c63f0) -
// bind the pair: store the spline (+0x88) and skeleton (+0x8c), set bit 0 of the skeleton sub-object's flags
// from its slot-0 virtual call (the same idiom as StartMotion), then seed +0x90 from the spline's +0x68.
// Body-confirmed vs PS2 0x2c63f0: identical stores, identical bit idiom, identical +0x68 -> +0x90 copy. The
// OG RE-LOADS this+0x88 for the last copy rather than reusing the argument register.
void cSplineSkeleton::SetSplineAndSkeleton(cSpline *spline, cSkeleton *skel)
{
    m_spline = spline;
    m_skeleton = skel;
    cAtomPhysics *s = skel->m_physics;
    int on = 1;
    if (s->IsMobile(0) == 0)
        on = 0;
    s->m_immobile = on;
    float v = m_spline->m_length;
    m_splineLength = v;
}

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new

// cRegisterSplineSkeleton::MakeGameObj(int, void*)  (OG 0x004d6a00, 0x25 bytes; PS2 0x002c69d0) - allocate a
// cSplineSkeleton (0xc0) and construct it from the init blob; null on alloc fail. Body-confirmed vs PS2
// 0x2c69d0 (same size, same null-guard; the ctor takes the init blob BY POINTER per the PS2 mangling
// __ct__15cSplineSkeletonFP19sInitSplineSkeleton).
// DISAMBIGUATION (the 0xc0 object size alone is ambiguous -- cAIQuad and the 0x4d6b00 sibling class are also
// 0xc0): this factory is pinned by its CTOR ADDRESS. It calls 0x004d62b0, which is an exact body match for the
// PS2 cSplineSkeleton ctor -- eObjType 7 (PS2 0x700), vtable 0x536a54, two String24 ctors at +0x58/+0x70,
// zeroes +0x88/+0x8c/+0x94/+0xa0/+0xa4/+0xa8, copies init+0x64/+0x68/+0x6c/+0x70 into +0xac/+0xb0/+0xb4/+0xb8,
// then +0xbc = 0, +0x98 = 0, +0x9c = 2. The NEIGHBOURING factory 0x004d7360 is NOT ours: it calls ctor
// 0x004d6b00 (eObjType 9, vtable 0x536ac0), the same-size cSplineLinker (SplineLinker.cpp).
void *cRegisterSplineSkeleton::MakeGameObj(int version, void *initData)
{
    return new cSplineSkeleton((sInitSplineSkeleton *)initData);
}

// cRegisterSplineSkeleton::ConvertInitDataToNewFormat(void*, unsigned&, int, unsigned)
// (OG 0x004d6a30, 0x6e bytes; PS2 0x002c6900) - upgrade an old spawn-descriptor blob to the current 0x74-byte
// format: version 3 only needs the +0x70 scale defaulting to 1.0f; version 2 additionally zeroes +0x64/+0x68/
// +0x6c. Both refuse (return 0) when the caller's buffer is smaller than 0x74; any other version returns 0.
// Body-confirmed vs PS2 0x2c6900: same two versions, same 0x74 size gate, same fields, same 1.0f default.
// `this` is dead (the OG reads all four arguments off the stack and never touches ecx).
int cRegisterSplineSkeleton::ConvertInitDataToNewFormat(void *data, unsigned int &size, int version,
                                                        unsigned int avail)
{
    sInitSplineSkeleton *init = (sInitSplineSkeleton *)data;
    switch (version) {
    case 3:
        if (avail < 0x74)
            return 0;
        size = 0x74;
        init->animSpeed = 1.0f;
        return 1;
    case 2:
        if (avail < 0x74)
            return 0;
        size = 0x74;
        init->f64 = 0.0f;
        init->f68 = 0.0f;
        init->speedPercent = 0.0f;
        init->animSpeed = 1.0f;
        return 1;
    }
    return 0;
}

// The file-scope object-registry global `RegisterSplineSkeleton` (LR2.MAP lists it as an object in
// SplineSkeleton.cpp) and its DYNAMIC INITIALIZER (OG 0x004d69e0, 0x1a bytes, reached through the 5-byte jump
// thunk at 0x004d69d0): run the cClassRegistration base ctor with the registry name "cSplineSkeleton" -- the
// literal the OG passes lives at 0x0054aca8 and reads exactly that, which independently confirms this whole
// cluster's identification -- then overwrite the base vtable with cRegisterSplineSkeleton's own (0x00536aa4,
// whose slot 1 is MakeGameObj 0x004d6a00 and slot 3 ConvertInitDataToNewFormat 0x004d6a30).

inline cRegisterSplineSkeleton::cRegisterSplineSkeleton()
    : cClassRegistration((char *)"cSplineSkeleton")
{
}

cRegisterSplineSkeleton RegisterSplineSkeleton;   // 0x0067bb00
cClassRegistration *pRegisterSplineSkeleton = &RegisterSplineSkeleton;   // 0x0054aca4

// cSplineSkeleton::InitialiseObject()  (OG 0x004d6350, 0x175 bytes; PS2 0x002c61c0) - resolve the two model
// names carried in the spawn blob into live objects. Copy the spline name (init+0x34) and skeleton name
// (init+0x4c) into +0x58/+0x70, clear both object pointers, then for each name in turn: if it equals the empty
// name, give up and just set flag bit 0x20; otherwise look the object up by name. With both resolved, set bit 0
// of the skeleton sub-object's flags from its slot-0 vcall, seed +0x90 from the spline's +0x68 and
// +0x98 = that * +0xb4 * 0.01f, mark +0xbc = 1, reset the anim params when the skeleton has an anim master
// (+0x1e4), and zero the +0xa0 Vector. Body-confirmed vs PS2 0x2c61c0: same order, same fields, same guards.
void cSplineSkeleton::InitialiseObject()
{
    cObject::InitialiseObject();
    sInitSplineSkeleton *init = (sInitSplineSkeleton *)m_objInit;
    m_splineName = init->splineName;
    m_skeletonName = init->skeletonName;
    m_skeleton = 0;
    m_spline = 0;
    {
        String24 none("");
        if (!(m_splineName == none)) {
            m_spline = (cSpline *)cObject::GetcObject(m_splineName, 1, 0);
        } else {
            m_flags |= 0x20;
            return;
        }
    }
    {
        String24 none("");
        if (!(m_skeletonName == none)) {
            m_skeleton = (cSkeleton *)cObject::GetcObject(m_skeletonName, 1, 0);
        } else {
            m_flags |= 0x20;
            return;
        }
    }
    m_skeleton->m_physics->SetImmobile(1);
    m_splineLength = m_spline->GetLength();
    m_speed = m_splineLength * m_speedPercent * 0.01f;
    m_animReset = 1;
    if (m_skeleton->m_animMaster != 0)
        ResetAnimParams();
    m_a0 = Vector(0.0f, 0.0f, 0.0f);
}

// cSplineSkeleton::UpdateObject(float)  (OG 0x004d65d0, 0x3f3; PS2 0x002c6590) -- move the skeleton along the spline
// by the root movement of its animation and turn it into the direction of travel. Same steps as
// cSplineLinker::FollowSpline.
int cSplineSkeleton::UpdateObject(float dt)
{
    if (m_flags & 0x20)
        return 0;
    if (m_animReset && m_skeleton->m_animMaster)
        ResetAnimParams();

    float distance;
    {
        Vector move = m_skeleton->m_rootMove;
        _unk94 = move.z;
        m_a0.x += move.x * dt;
        m_a0.y += move.y * dt;
        distance = move.z * dt + m_speed;
    }
    if (distance >= m_splineLength) {
        if (m_flags & 2)
            distance -= m_splineLength;
        else
            distance = m_splineLength;
    } else if (distance < 0.0f) {
        if (m_flags & 2)
            distance += m_splineLength;
        else
            distance = 0.0f;
    }

    Vector pos;
    int section;
    float t = m_spline->GetPointAtDistance(pos, distance, section);
    m_speed = distance;
    Vector up(0.0f, 1.0f, 0.0f);
    if (m_flags & 4)
        m_spline->GetNormal(up, section, t);
    Vector direction;
    m_spline->GetDirection(direction, section, t);
    Quaternion orientation(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    Vector eye(0.0f, 0.0f, 0.0f);
    orientation.CreateLineOfSightOri(direction, eye, up, 0);

    Vector offset = m_a0;
    offset.x += m_ac;
    offset.y += m_b0;
    Matrix rotation;
    rotation = orientation;
    offset *= rotation;
    pos += offset;

    if (m_skeleton->IsMobile(0)) {
        {
            Vector vel = pos;
            vel -= *m_skeleton->GetPosition();
            vel *= 1.0f / dt;
            m_skeleton->GetVel() = vel;
        }
        m_skeleton->m_angVel = Vector(0.0f, 0.0f, 0.0f);
        cSkeleton *skeleton = m_skeleton;
        float mass = skeleton->m_mass;
        skeleton->m_angMomentum.x = mass * skeleton->m_vel.x;
        skeleton->m_angMomentum.y = mass * skeleton->m_vel.y;
        skeleton->m_angMomentum.z = mass * skeleton->m_vel.z;
        m_skeleton->m_linMomentum = Vector(0.0f, 0.0f, 0.0f);
    }
    m_skeleton->SetPosition(pos);
    m_skeleton->SetOrientation(orientation);
    return 1;
}
