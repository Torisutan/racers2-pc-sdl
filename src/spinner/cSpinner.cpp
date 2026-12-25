// cSpinner.cpp — cSpinner object-registry factory. PS2 twin cSpinner.cpp. Backend base.

#include "Spinner.h"
#include "PortableMaths.h"
#include <math.h>
#include "Maths.h"          // Vector / Quaternion + their Normalise (0x004a4c80 / 0x004a5310)
#include "MobilePhysics.h"  // cAtomPhysics::PhysicsDeltaTime @0x005790d0 [NAME ATTESTED]
#include "MathsConstants.h"

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new

// cRegisterSpinner::MakeGameObj(int, void*)  (OG 0x4d7860, 0x25 bytes) — allocate a cSpinner (0x90) and construct from the
// init data; null on alloc fail. Size-collision assignment disambiguated by: object-type tag 0xd (== PS2 objType 0xd00, unique to cSpinner in the 0x90 pair with cAmbientLight).
void *cRegisterSpinner::MakeGameObj(int version, void *initData)
{
    return new cSpinner(*(sInitSpinner *)initData);
}
// cSpinner::ShutDownObject()  (OG 0x004ba270, 0x05 bytes; PS2 0x002fea90, vtable slot 7) — cSpinner owns no
// teardown of its own, so it tail-calls (jmp) the cObject base ShutDownObject.
void cSpinner::ShutDownObject()
{
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// cRegisterSpinner::cRegisterSpinner()  (OG 0x004d7840, 0x1a bytes; `ret` at 0x004d7859, then SIX `90`
// before MakeGameObj at 0x004d7860). ORACLE: LR2.MAP lists gRegisterSpinner and pRegisterSpinner in
// `cSpinner.cpp`, this TU.
//
// The same 0x1a five-instruction idiom already byte-matched for cRegisterMiniFig (0x0043c590),
// cRegisterFlare (0x0043c5e0), cRegisterFlareCircle (0x0043c730) and cRegisterSkeleton (0x004c2d70):
// run the cClassRegistration base ctor with the registry name, then overwrite the base vtable with this
// class's own.
//
// The pushed literal is at 0x0054acd0 and READS "cSpinner" -- located by searching the image for that
// string and then for the `push` of its address, which is how this function was found at all.
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// Corroboration that this is the right class: MakeGameObj immediately after pushes 0x90, which is the
// object size this header already records for cSpinner.

inline cRegisterSpinner::cRegisterSpinner()
    : cClassRegistration((char *)"cSpinner")
{
}

cRegisterSpinner gRegisterSpinner;   // 0x0067bb40
cClassRegistration *pRegisterSpinner = &gRegisterSpinner;   // 0x0054accc

// cSpinner::CalculateRotationQuat()  (OG 0x004d7460, 0xa1 bytes; PS2 0x002fe680, 0xd8) -- turn the spin rate
// into this step's rotation quaternion. cSpinnerEvent::Execute tail-jumps here after changing the rate. The angle
// is rate * 2 * PI / 60 * step: the rate is in revolutions per minute.
void cSpinner::CalculateRotationQuat()
{
    float halfTurns = PI * m_spinValue;
    m_angle = cAtomPhysics::PhysicsDeltaTime * ((halfTurns + halfTurns) / 60.0f);
    m_axis.Normalise();

    float h = m_angle * 0.5f;
    float s = (float)Sin(h);
    Vector v = m_axis;
    v.x = v.x * s;
    v.y = v.y * s;
    v.z = v.z * s;
    m_rotation = Quaternion(v, (float)Cos(h));
    m_rotation.Normalise();
}

// cSpinner::cSpinner(sInitSpinner&)  (OG 0x004d73f0, 0x67 bytes; PS2 0x002fe5c0)
cSpinner::cSpinner(sInitSpinner &init)
    : cObject(0xd, &init, 0), m_axis(init.axis), m_spinValue(init.speed), m_slideSign(1), m_slidePos(0.0f),
      m_slideOrigin(0.0f, 0.0f, 0.0f)
{
}

// [inferred] Helpers the PC inlines into UpdateObject.
static inline void Turn(cAtomPhysics *physics, const Quaternion &rotation)
{
    Quaternion orientation = *physics->GetQuaternion();
    orientation *= rotation;
    orientation.Normalise();
    physics->SetOrientation(orientation);
}

static inline void SlideTo(cAtomPhysics *physics, const Vector &origin, const Vector &dir, float distance)
{
    Vector position = origin;
    position.x += dir.x * distance;
    position.y += dir.y * distance;
    position.z += dir.z * distance;
    physics->SetPosition(position);
}

static inline void Scale(Vector &out, float scale)
{
    out.x *= scale;
    out.y *= scale;
    out.z *= scale;
}

// cSpinner::InitialiseObject()  (OG 0x004d7510, 0x169; PS2 0x002fe760) -- hold the parent still, take the spin from the
// spawn record and, when it also asks for a slide, move the parent to where the slide starts.
void cSpinner::InitialiseObject()
{
    Vector start;
    cObject::InitialiseObject();
    if (m_objParent)
        m_objParent->m_physics->SetImmobile(1);
    m_spinValue = ((sInitSpinner *)m_objInit)->speed;
    m_axis = ((sInitSpinner *)m_objInit)->axis;
    CalculateRotationQuat();
    if (((sInitSpinner *)m_objInit)->slideRange < 1e-6f || ((sInitSpinner *)m_objInit)->slideSpeed < 1e-6f || ((sInitSpinner *)m_objInit)->slideDir.x * ((sInitSpinner *)m_objInit)->slideDir.x + ((sInitSpinner *)m_objInit)->slideDir.y * ((sInitSpinner *)m_objInit)->slideDir.y + ((sInitSpinner *)m_objInit)->slideDir.z * ((sInitSpinner *)m_objInit)->slideDir.z < 1e-7f)
        m_slideSign = 0;
    else
        m_slideSign = 1;
    if (m_slideSign) {
        m_slidePos = ((sInitSpinner *)m_objInit)->slideStart;
        if (m_slidePos > ((sInitSpinner *)m_objInit)->slideRange)
            m_slidePos = ((sInitSpinner *)m_objInit)->slideRange;
        if (m_objParent) {
            cAtomPhysics *physics = m_objParent->m_physics;
            if (physics) {
                Vector *position = physics->GetPosition();
                m_slideOrigin = *position;
                start = *position;
                start.AddScaled(m_slidePos, ((sInitSpinner *)m_objInit)->slideDir);
                physics->SetPosition(start);
            }
        }
    }
}

// cSpinner::UpdateObject(float)  (OG 0x004d7680, 0x1af bytes; PS2 0x002feaa0) -- turn the parent by this step's
// rotation, slide it back and forth, and give a mobile parent the matching velocities.
int cSpinner::UpdateObject(float dt)
{
    if (m_objParent) {
        cAtomPhysics *physics = m_objParent->m_physics;
        if (physics) {
            Turn(physics, m_rotation);
            sInitSpinner *init = (sInitSpinner *)m_objInit;
            if (m_slideSign) {
                float step = m_slideSign * init->slideSpeed * dt;
                m_slidePos += step;
                if (m_slidePos < 0.0f || m_slidePos > init->slideRange) {
                    m_slidePos -= step;
                    m_slideSign = -m_slideSign;
                }
                SlideTo(physics, m_slideOrigin, init->slideDir, m_slidePos);
            }
            if (m_objParent->m_physics->IsMobile(0)) {
                cMobilePhysics *mobile = (cMobilePhysics *)physics;
                Vector &angVel = mobile->m_angVel;
                Vector &vel = mobile->m_vel;
                angVel = init->axis;
                Scale(angVel, init->speed * ((PI + PI) / 60.0f));
                vel = init->slideDir;
                Scale(vel, m_slideSign * init->slideSpeed);
            }
            return 1;
        }
    }
    return 1;
}
