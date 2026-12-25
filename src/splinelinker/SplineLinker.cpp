// SplineLinker.cpp -- PS2 oracle: SplineLinker.cpp (cSplineLinker + cRegisterSplineLinker).
// Backend: base. PC cluster 0x004d6b00-0x004d73f0; the ledger already homes this compiland's other
// members here (cSplineLinker ctor 0x004d6b00, InitialiseObject 0x004d6c00, UpdateObject 0x004d6e30,
// FollowSpline 0x004d6e60, StartMotion 0x004d7270, StopMotion 0x004d7300). Only SetVelocity is
// reconstructed so far.
//
// The class itself lives in include/SplineLinker.h (the canonical definition, shared with
// src/events/ScriptedEventList.cpp, whose StartSplineLinker calls SetVelocity through a
// cSplineLinker pointer read out of its own object at +0xa1c.
#include "SplineLinker.h"
#include "MathsConstants.h"
#include "Spline.h"       // cSpline::m_length @+0x68
#include "ReverbArea.h"    // cObject::GetcObject 0x004a37f0
#include "GenMobile.h"     // cGeneralMobile: the cMobilePhysics flags (m_immobile)

// cSplineLinker::SetVelocity(float)  (OG 0x004d7260, 0xd bytes; PS2 0x2c72e0 size 0x8) -- one-line
// setter, `ret 4` matching the single float argument LR2.MAP gives. The retail body is a raw DWORD
// copy (`mov eax,[esp+4] / mov [ecx+94h],eax / ret 4`) rather than an fld/fstp pair, and a plain
// float-to-float member assignment is what produces it: measured with --dump-ours on both spellings,
// the natural `velocity = v;` and a bit-copy `*(int *)&velocity = *(int *)&v;` come out byte-identical,
// so the natural one is kept.
void cSplineLinker::SetVelocity(float v)
{
    velocity = v;
}

// cSplineLinker::cSplineLinker(sInitSplineLinker*)  (OG 0x004d6b00, 0xf1; PS2 0x2c6a70) -- cObject type 9,
// no spline or mobile yet, the descriptor's velocity and five tuning fields copied in; then the flag word
// is built from the descriptor: 4 when it asks to start, plus 2 / 8 for non-zero +0xa0 / +0xa4, plus 0x10.
cSplineLinker::cSplineLinker(sInitSplineLinker *init)
    : cObject(9, init, 0), m_spline(0), m_mobile(0), velocity(init->velocity),
      m_fa0(init->fa0), m_fa4(init->fa4), m_fa8(init->fa8), m_fac(init->fac), m_fb0(init->fb0)
{
    m_distance = 0.0f;
    m_flags = 0;
    if (init->startFlag)
        m_flags = 4;
    if (m_fa0 != 0.0f)
        m_flags |= 2;
    if (m_fa4 != 0.0f)
        m_flags |= 8;
    if (init->flag10)
        m_flags |= 0x10;
}

// cSplineLinker::UpdateObject(float)  (OG 0x004d6e30, 0x2e; PS2 0x002c6f10) -- nothing to do once the
// stopped bit (0x80 in +0x9c) is set; otherwise step the spline by dt.
int cSplineLinker::UpdateObject(float dt)
{
    if (m_flags & 0x80)
        return 0;
    FollowSpline(m_spline, m_mobile, dt);
    return 1;
}

// cSplineLinker::StartMotion(cSpline*, cGeneralMobile*, int, float)  (OG 0x004d7270, 0x86; PS2 0x002c72f0)
// -- latch the spline, mobile and speed, take the flag word from the loop argument, mark the mobile as
// spline-driven by its immobile bit, and cache the spline's length.
void cSplineLinker::StartMotion(cSpline *spline, cGeneralMobile *mobile, int a, float v)
{
    if (a)
        m_flags = 4;
    else
        m_flags = 0;
    velocity = v;
    m_spline = spline;
    m_mobile = mobile;
    mobile->SetImmobile(1);
    m_splineLength = m_spline->GetLength();
    m_distance = 0.0f;
}

// cSplineLinker::StopMotion()  (OG 0x004d7300, 0x21; PS2 0x002c73a0) -- free the mobile's immobile bit
// and set the stopped bit (0x80) in the flag word.
void cSplineLinker::StopMotion()
{
    if (m_mobile)
        m_mobile->SetImmobile(0);
    m_flags |= 0x80;
}

cRegisterSplineLinker gRegisterSplineLinker;   // 0x0067bb20
cClassRegistration *pRegisterSplineLinker = &gRegisterSplineLinker;   // 0x0054acb8

// cRegisterSplineLinker::MakeGameObj(int, void*)  (OG 0x004d7360, 0x25; PS2 0x002c7430) -- build a
// cSplineLinker from the spawn descriptor.
void *cRegisterSplineLinker::MakeGameObj(int /*version*/, void *initData)
{
    return new cSplineLinker((sInitSplineLinker *)initData);
}

// cRegisterSplineLinker::ConvertInitDataToNewFormat(void*, unsigned int&, int, unsigned int)
// (OG 0x004d7390, 0x3e; PS2 0x002c73e0) -- only version 2 converts; the converted record is 0x84 bytes
// and the three trailing words are zeroed. Returns 1 on success, 0 otherwise.
int cRegisterSplineLinker::ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int avail)
{
    switch (version) {
    case 2:
        if (avail < 0x84)
            return 0;
        size = 0x84;
        sInitSplineLinker *init = (sInitSplineLinker *)data;
        init->fa8 = 0.0f;
        init->fac = 0.0f;
        init->fb0 = 0.0f;
        return 1;
    }
    return 0;
}

// [inferred] helper: both names are compared through a reference with a fresh empty name
static inline int IsEmptyName(const String24 &name)
{
    String24 empty("");
    return name == empty;
}

// cSplineLinker::InitialiseObject()  (OG 0x004d6c00, 0x223; PS2 0x002c6c00) -- find the spline and the mobile by
// name, limit the look-ahead distance to half the spline and remember where the mobile starts.
void cSplineLinker::InitialiseObject()
{
    cObject::InitialiseObject();

    sInitSplineLinker *init = (sInitSplineLinker *)m_objInit;
    m_name58 = init->splineName;
    m_name70 = init->mobileName;

    if (!IsEmptyName(m_name58))
        m_spline = (cSpline *)cObject::GetcObject(m_name58, 1, 0);
    else
        m_flags |= 0x80;
    if (!IsEmptyName(m_name70)) {
        m_mobile = (cGeneralMobile *)cObject::GetcObject(m_name70, 1, 0);
        m_mobile->m_physics->SetImmobile(1);

        if (m_spline)
            m_splineLength = m_spline->GetLength();
        else
            m_splineLength = 0.0f;

        if (m_flags & 8) {
            if (m_fa4 > 0.0f) {
                float limit = m_splineLength * 0.5f;
                if (limit < m_fa4)
                    m_fa4 = limit;
            } else {
                float limit = m_splineLength * -0.5f;
                if (limit > m_fa4)
                    m_fa4 = limit;
            }
        }
        m_distance = m_fb0 * m_splineLength * 0.01f;

        if ((m_flags & 0x10) && m_mobile && m_spline) {
            Vector mobilePos = ((sInitGeneralMobile *)m_mobile->m_objInit)->mobilePhysics.pos;
            Vector splineStart;
            m_spline->GetPoint(splineStart, 0, 0.0f);
            Vector offset = mobilePos;
            offset -= splineStart;
            m_offset = offset;
        }
    } else {
        m_flags |= 0x80;
    }
}

// [inferred] helper
static inline void ScaleVector(Vector &out, const Vector &v, float scale)
{
    out.x = scale * v.x;
    out.y = scale * v.y;
    out.z = scale * v.z;
}

// cSplineLinker::FollowSpline(cSpline*,cGeneralMobile*,float)  (OG 0x004d6e60, 0x3fd; PS2 0x002c6f50) -- move the
// mobile along the spline, wrapping at both ends, and turn it into the direction of travel when flag 4 is set.
void cSplineLinker::FollowSpline(cSpline *spline, cGeneralMobile *mobile, float dt)
{
    float distance = dt * velocity + m_distance;
    if (distance >= m_splineLength)
        distance -= m_splineLength;
    else if (distance < 0.0f)
        distance += m_splineLength;

    Vector splinePos;
    int section;
    float t = spline->GetPointAtDistance(splinePos, distance, section);
    m_distance = distance;
    Quaternion orientation(Vector(0.0f, 0.0f, 0.0f), 1.0f);

    if (m_flags & 4) {
        Vector look;
        Vector eye;
        if (m_flags & 8) {
            spline->GetPointAtDistance(look, distance, section);
        } else {
            spline->GetDirection(look, section, t);
            eye = Vector(0.0f, 0.0f, 0.0f);
        }
        Vector up;
        spline->GetNormal(up, section, t);
        if (velocity < 0.0f)
            up *= -1.0f;
        orientation.CreateLineOfSightOri(look, eye, up, 0);
    }

    Vector pos(m_fa8, m_fac, 0.0f);
    Matrix rotation;
    rotation = orientation;
    pos *= rotation;
    pos += splinePos;
    if (m_flags & 0x10)
        pos += m_offset;

    Vector vel;
    if (mobile->IsMobile(0)) {
        vel = pos;
        vel -= *mobile->GetPosition();
        Vector angVel(0.0f, 0.0f, 0.0f);
        vel *= 1.0f / dt;
        mobile->GetVel() = vel;
        Vector &mobileAngVel = mobile->m_angVel;
        mobileAngVel = angVel;
        Vector zero(0.0f, 0.0f, 0.0f);
        ScaleVector(mobile->m_angMomentum, mobile->GetVel(), mobile->m_mass);   // retail puts the linear momentum here and clears +0xa8
        mobile->m_linMomentum = zero;
    }

    vel = pos;
    vel -= *mobile->GetPosition();
    vel *= 1.0f / dt;
    mobile->GetVel() = vel;
    mobile->SetPosition(pos);
    if (m_flags & 4)
        mobile->SetOrientation(orientation);
}
