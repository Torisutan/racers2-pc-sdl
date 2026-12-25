// Car.cpp — cCar. PS2 twin Car.cpp / cCar. Backend base.

#include "Car.h"
#include "ControlData.h"
#include "ControlInterface.h"
#include "SoundEffect.h"
#include "SoundInterface.h"
#include "String24.h"
#include "MathsConstants.h"
#include "GameControl.h"
#include "Application.h"
#include "Wheel.h"


// cCar::GetEngineTorque(float, float)  (OG 0x004c7fd0, 0x3e bytes; PS2 0x2210e0, 60B)
//     f * (engine coeff(+0x18c) / max(fabs(revs), 12.0f))
// The engine coefficient at +0x18c is the sibling of steer(+0x190) and brake(+0x194) used just below.
// fabs is done the way MSVC does it on a float lvalue -- clear the sign bit through an int alias -- and
// the 12.0f floor keeps the divisor away from zero at idle.
//
// IDENTIFIED BEFORE MATCHING, on the oracle roster's ORDER: Car.cpp runs InitialiseObject ->
// UpdateObject -> GetEngineTorque -> GetSteerAngle -> GetBrakeTorqueMagnitude, and on PC this function
// is the only thing between the rowed UpdateObject (ends 0x004c7fce) and GetSteerAngle (0x004c8010).
// `ret 8` = two stack args matches (float,float); 62 PC bytes against 60 on PS2.
//
// THE CONSTANT IS A MASKED RELOC OPERAND, so the match score does not verify it: read from the PE,
// 0x00530928 = 0x41400000 = 12.0f, and the literal below must keep its `f` suffix or the 32-bit
// `d8 1d` / `d9 05` operands would widen to the 64-bit `dc`/`dd` forms.
// LEVER (FOUND, and it moved the score 51.9% -> 83.9%): the fabs is an INLINE HELPER TAKEN BY VALUE,
// not a mask applied in place. Written in place (`*(int *)&revs &= mask`) MSVC emits ONE
// read-modify-write `and [esp+8],imm`; the OG instead loads, stores back DEAD, masks in a REGISTER and
// stores again -- which is what inlining a by-value helper looks like, because the inlined parameter
// reuses the caller's slot.
//
// The masked bits go to a SEPARATE int and are re-read as float (the OBoxFAbs shape in
// src/collision/ScOBBox.cpp): that keeps the original in eax and masks a copy in edx, as the OG does.
static inline float CarFAbs(float x)
{
    int i = *(int *)&x & 0x7fffffff;
    return *(float *)&i;
}

float cCar::GetEngineTorque(float f, float revs)
{
    revs = CarFAbs(revs);
    if (revs < 12.0f)
        revs = 12.0f;
    return f * (m_f18c / revs);
}

// cCar::GetSteerAngle(float)  (OG 0x004c8010, 0x0a bytes; PS2 0x221120) -- scale the input by the car's steer
// coefficient (+0x190): f * this->0x190.
float cCar::GetSteerAngle(float f)
{
    return f * m_f190;
}

// cCar::GetBrakeTorqueMagnitude(float)  (OG 0x004c8020, 0x0a bytes; PS2 0x221130) -- f * brake coeff(+0x194).
float cCar::GetBrakeTorqueMagnitude(float f)
{
    return f * m_f194;
}

// PC 0x004c8030, PAL 0x00221140.
int cCar::DetachWheels()
{
    cControlData controls;
    g_controlInterface->ReadController(this, &controls, 0, 0);

    if (controls.m_buttons[1] & 8) {
        cSoundInterface::GetSoundSystem(1)->SfxGetSound(this, &String24("Bill"))->StopSound();
        cSoundInterface::GetSoundSystem(1)->SfxGetSound(this, &String24("Frank"))->StopSound();
        return 1;
    }
    return 0;
}

// cRegisterCar::MakeGameObj(int,void*)  (OG 0x004c7800, 0x458 bytes; PS2 0x00221340) -- build a car and, outside the
// editor, its four wheels at the corners of the body: the front pair steers, the rear pair brakes and drives.
void *cRegisterCar::MakeGameObj(int version, void *initData)
{
    int isEditor = cApplication::GetApp()->IsEditor();   // not used
    sInitCar *carInit = (sInitCar *)initData;
    cCar *car = new cCar(carInit);
    if (cApplication::GetApp()->IsEditor())
        return car;

    Vector positions[4] = {
        Vector(0.7f, -0.28f, 1.07f),
        Vector(-0.7f, -0.28f, 1.07f),
        Vector(0.7f, -0.28f, -1.07f),
        Vector(-0.7f, -0.28f, -1.07f)
    };
    for (unsigned int i = 0; i < 4; i++) {
        sInitMobilePhysics physics(
            sInitAtomPhysics(Vector(2.0f, 1.5f, 11.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
            20.0f, MatDiag(1.0f, 1.0f, 1.0f));
        physics.pos = positions[i];
        Matrix rotation;
        rotation = carInit->mobilePhysics.quat;
        physics.pos *= rotation;
        physics.pos += carInit->mobilePhysics.pos;

        sInitGeneralMobile mobile(sInitCObject(0), physics,
                                  "Game Data\\Objects\\Cars\\Rob's Mini\\Mini Wheel.md2");
        sInitWheel init(mobile);
        if (i < 2) {
            init.steerScale = 1.0f;
            init.brakeTorqueScale = 0.0f;
            init.engineTorqueScale = 0.0f;
        } else {
            init.steerScale = 0.0f;
            init.brakeTorqueScale = 1.0f;
            init.engineTorqueScale = 4.0f;
        }
        cWheel *wheel = new cWheel(init);
        wheel->LinkToParent(car, 0);
    }
    return car;
}

// cCar::InitialiseObject()  (OG 0x004c7cb0, 0x6f bytes; PS2 InitialiseObject__4cCarFv 0x00220CC0, vtable
// slot 4) -- run the cGeneralMobile base init, then seed the car's steering/brake block from the config
// object at +0x44 and clear six state fields.
//
// NB BOTH SEQUENCES ARE OUT OF ORDER IN THE OG AND ARE TRANSCRIBED LITERALLY. The copies go
// 0xf8, 0xfc, 0xf0, 0xf4, 0x100 (two pairs, then a single), and the zero stores go
// 0x18c, 0x190, 0x194, 0x1b0, 0x1ac, 0x1b4 -- note 0x1b0 BEFORE 0x1ac. Sorting either into ascending
// order would reorder the emitted stores.
// The config pointer is read from +0x44 ONCE into a register and reused, so it is a LOCAL here.
void cCar::InitialiseObject()
{
    cGeneralMobile::InitialiseObject();   // 0x004bced0 (direct call: the base view is non-virtual)

    const sInitCar *cfg = (const sInitCar *)m_objInit;

    m_steeringScale = cfg->m_f8;
    m_cfg19c = cfg->m_fc;
    m_driveLimit = cfg->m_f0;
    m_driveScale = cfg->m_f4;
    m_brakeScale = cfg->m_f100;

    m_f18c = 0.0f;
    m_f190 = 0.0f;
    m_f194 = 0.0f;
    m_killMotionTime = 0.0f;
    m_motionLock = 0;
    m_i1b4 = 0;
}

// cCar::UpdateObject(float)  (OG 0x004c7d20, 0x2ae; PS2 UpdateObject__4cCarFf 0x00220d30, slot 6) -- while a motion
// kill is running the car is held still. Otherwise read the controller (lock bit 0 keeps it centred) and move the
// steering, drive (bit 1 locks it) and brake (bit 2 holds it on) values towards the input. Returns 1 when steering or
// drive changed. The drive input is summed in two statements, accelerate first, as on the PS2.
int cCar::UpdateObject(float dt)
{
    int changed = 0;

    if (m_killMotionTime > 0.0f)
        m_killMotionTime -= dt;
    else
        m_killMotionTime = 0.0f;

    if (m_killMotionTime > 0.0f) {
        float oldSteer = m_f190;
        float oldDrive = m_f18c;
        ZeroKineticEnergy();
        if (oldSteer != 0.0f || oldDrive != 0.0f)
            changed = 1;
        return changed;
    }

    cControlData control;
    if ((m_motionLock & 1) == 0)
        g_controlInterface->ReadController(this, &control, 0, 0);

    float steer = control.GetAxis(0);
    float oldSteer = m_f190;
    m_f190 += steer * m_cfg19c;
    if (steer == 0.0f)
        m_f190 *= 0.5f;
    if (m_f190 > m_steeringScale)
        m_f190 = m_steeringScale;
    if (m_f190 < -m_steeringScale)
        m_f190 = -m_steeringScale;

    float oldDrive = m_f18c;
    if ((m_motionLock & 2) == 2) {
        m_f18c = 0.0f;
    } else {
        float drive = control.m_driving.accelerate * -0.1f;
        drive += control.m_driving.reverse * 0.1f;
        m_f18c += m_driveScale * m_driveLimit * drive;
        if (drive == 0.0f)
            m_f18c *= 0.75f;
        if (m_f18c > m_driveLimit)
            m_f18c = m_driveLimit;
        if (m_f18c < -m_driveLimit)
            m_f18c = -m_driveLimit;
    }

    if ((m_motionLock & 4) == 4)
        m_f194 = m_brakeScale;
    else
        m_f194 = control.m_driving.brake * m_brakeScale;
    if (m_f194 != 0.0f)
        m_f18c = 0.0f;

    if (m_f18c != oldDrive)
        changed = 1;
    if (m_f190 != oldSteer)
        changed = 1;
    return changed;
}

// cCar::RequestKillMotion(float)  (OG 0x004c7ca0, 0xd bytes; PS2 RequestKillMotion__4cCarFf) -- record the
// time at which the car's motion should be killed. The whole body is one store to +0x1b0.
// DISCOVERED 2026-08-07 by walking cCar's primary vtable 0x005366d0 slot by slot: slot 21 held this
// address with no status.json row. Identified by slot correspondence, not by guessing the name -- slot 21
// of cLegoCar's vtable 0x00531604 is 0x004449e0 = cLegoCar::RequestKillMotion(float), byte-matched and
// oracle-named, so slot 21 IS RequestKillMotion.
void cCar::RequestKillMotion(float when)
{
    m_killMotionTime = when;
}

// cCar::GetCameraMode()  (OG 0x004c8150, 6 bytes; PS2 GetCameraMode__4cCarFv 0x002212B0) -- constant.
// Primary vtable slot 16; see include/Car.h for how the name was pinned by elimination.
int cCar::GetCameraMode()
{
    return 2;
}

// cCar::cCar(sInitCar*)  (OG 0x004c7c60, 0x2c bytes) -- BYTE-IDENTICAL (tick 22j, 15v15, backend base).
// The old comment here called this a "DOCUMENTED FLOOR" that "models no reconstructed OG body" in the
// "eObjType-byval ctor floor family". BOTH CLAIMS ARE WITHDRAWN: 20n retired that floor family (a
// declared-only copy ctor on eObjType in include/Object.h makes MSVC build the by-value argument in the
// outgoing slot, which is exactly the OG's `push ecx; mov ecx,esp; push 9; call`), and this body is not a
// scaffold -- the base call plus the two implicit vptr stores ARE the whole OG function. It compiled
// byte-identical with no change; it had simply never been measured.
// The eObjType tag 9 is ATTESTED: the OG encodes it literally as `6a 09` at 0x004c7c6b, feeding the stack
// temp that cGeneralMobileFadable::cGeneralMobileFadable (0x0043f8d0, called at 0x004c7c74) takes BY VALUE.
// Primary vtable 0x005366d0 @+0, secondary 0x00536680 @+0x58. Not declared inline, so /O2 does not fold it.
cCar::cCar(sInitCar *init)
    : cGeneralMobileFadable(9, init)
{
}

// cCar::ZeroKineticEnergy()  (OG 0x004c80d0, 0x7f bytes; PS2 ZeroKineticEnergy__4cCarFv 0x00221250)
//
// Override of cMobilePhysics slot 19 (secondary-only virtual), so `this` is the +0x58 subobject: the four
// physics Vectors are the base members at [ecx+0xcc/0xc0/0xb4/0xa8] and m_f18c is [ecx+0x134]. The OG
// DUPLICATES the base's zeroing rather than calling it.
//
// BYTE-IDENTICAL since 30.11.2026. The former "96.8% scheduling floor" (the +0x134 store hoisted out of
// the epilogue) was NOT a floor: it was the non-virtual primary-`this` model. As a real slot-19 override
// written against members, VC6 emits the retail schedule with no further source change.
void cCar::ZeroKineticEnergy()
{
    Vector z(0.0f, 0.0f, 0.0f);
    m_angVel      = z;   // [ecx+0xcc] -- `this` is the +0x58 subobject (slot-19 override)
    m_vel         = z;   // [ecx+0xc0]
    m_angMomentum = z;   // [ecx+0xb4]
    m_linMomentum = z;   // [ecx+0xa8]
    m_f18c = 0.0f;       // [ecx+0x134] = +0x18c
}

// cRegisterCar::cRegisterCar()  (OG 0x004c77e0, 0x1a bytes; `ret` at 0x004c77f9, then SIX 0x90 to the
// 16-aligned 0x004c7800.) The twentieth instance of the 0x1a registration idiom, in the absolute-
// addressing encoding: `68 <imm32>` string (5B) + `b9 <imm32>` receiver (5B) + `e8 <rel32>` base call
// (5B) + `c7 05 <abs32> <imm32>` vtable store (10B)... 5+5+5+10+1 == 0x1a.
//
// EVERY OPERAND WAS DECODED FROM THE BYTES, because the score cannot confirm any of them -- four of the
// five instructions carry masked relocs, so every registration initialiser in the image byte-matches
// every other one. Identity here rests on the decoded operands, not on the match:
//   push 0x0054a774  -- the string there READS "cCar"
//   mov  ecx,0x0067b648  -- RegisterCar, the global this initialiser constructs
//   call 0x004bd200  -- cClassRegistration::cClassRegistration
//   mov  dword ptr [0x0067b648],0x00536670  -- the REGISTRY's own vtable; no cCar vtable is involved
// ORACLE: LR2.MAP attests __vt__12cRegisterCar and MakeGameObj__12cRegisterCarFiPv in Car.cpp, this TU.
// The ctor itself has no oracle address row (inlined on PS2), so the name comes from the class, not a
// symbol. cRegisterCar::MakeGameObj is NOT reconstructed here (PS2 size 0x780 -- a separate target).

inline cRegisterCar::cRegisterCar()
    : cClassRegistration((char *)"cCar")
{
}

cRegisterCar RegisterCar;    // 0x0067b648
