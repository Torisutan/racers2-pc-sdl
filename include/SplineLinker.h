#ifndef LR2_SPLINELINKER_H
#define LR2_SPLINELINKER_H
#include "LayoutCheck.h"

// SplineLinker.cpp -- cSplineLinker: the spline-follow controller a scripted event drives. PS2 oracle:
// SplineLinker.cpp; PC cluster 0x004d6b00-0x004d73f0.
//
// CANONICAL HOME of the type. Before 2026-10-17 the only declaration was a TU-local view inside
// src/events/ScriptedEventList.cpp; adding the real body in src/splinelinker/SplineLinker.cpp made that
// a SECOND definition (tools/spine_audit.py counted `cSplineLinker x2`), so the view was collapsed into
// this header and both TUs include it. Names and signatures are UNCHANGED by that move -- only the
// data members below were added, and every consumer uses cSplineLinker through a pointer.
//
// ONE field is modelled and its offset is MEASURED, not inferred: +0x94 is the store displacement of
// the retail setter 0x004d7260 (`mov eax,[esp+4] / mov [ecx+94h],eax / ret 4`); the field's ROLE comes
// from the oracle method name SetVelocity(float). NO virtuals are declared, so no obj emits a vtable
// for this class (the head below covers the vptr the OG object really has).

struct cSpline;
struct cGeneralMobile;

// cObject-derived [inferred, 02.12.2026]: cEventList::ShutDownObject fires its vtable slot 7 (cObject's
// ShutDownObject slot) then slot 0 (??_G), and Start/End toggle bit 2 of the +8 word -- cObject::m_State.GetWord().
#include "Maths.h"   // Vector
#include "Object.h"
#include "String24.h"

// sInitSplineLinker -- the spawn descriptor cSplineLinker's ctor (0x004d6b00) reads. Only the fields the
// ctor copies are spelled; +0x34..+0x63 are not read by it. Names [inferred] from the ctor's use.
struct sInitSplineLinker : sInitCObject {
    String24 splineName;         // +0x34  -> +0x58 [inferred]
    String24 mobileName;         // +0x4c  -> +0x70 [inferred]
    float velocity;              // +0x64  -> cSplineLinker::velocity
    int   startFlag;             // +0x68  non-zero -> flags = 4 (the value StartMotion sets when told to loop)
    float fa0;                   // +0x6c  -> +0xa0; non-zero sets flag 2
    float fa4;                   // +0x70  -> +0xa4; non-zero sets flag 8
    float fa8;                   // +0x74  -> +0xa8
    float fac;                   // +0x78  -> +0xac
    float fb0;                   // +0x7c  -> +0xb0
    int   flag10;                // +0x80  non-zero sets flag 0x10

    // [inferred] inline in cEventList::InitialiseObject 0x0047f0b0: each name is built, then copied by value.
    sInitSplineLinker(const sInitCObject &base, String24 spline, String24 mobile, float v = 0.0f, int start = 1,
                      float a0 = 0.0f, float a4 = 0.0f, float a8 = 0.0f, float ac = 0.0f, float b0 = 0.0f, int f10 = 0)
        : sInitCObject(base), splineName(spline), mobileName(mobile), velocity(v), startFlag(start),
          fa0(a0), fa4(a4), fa8(a8), fac(ac), fb0(b0), flag10(f10) {}
};

struct cSplineLinker : cObject {
    String24 m_name58;           // +0x58  default-constructed by the ctor (String24() 0x004a2170)
    String24 m_name70;           // +0x70
    cSpline *m_spline;           // +0x88  StartMotion's spline argument
    cGeneralMobile *m_mobile;    // +0x8c  StartMotion's mobile argument
    float    m_splineLength;     // +0x90  StartMotion copies spline+0x68 here [role inferred]
    float velocity;      // +0x94  set by SetVelocity; role from the oracle name, offset from the bytes
    float    m_distance;         // +0x98  how far along the spline [inferred], a float in FollowSpline 0x004d6e78
    int      m_flags;            // +0x9c  4 / 2 / 8 / 0x10 bits (ctor, StartMotion)
    float    m_fa0;              // +0xa0
    float    m_fa4;              // +0xa4
    float    m_fa8;              // +0xa8
    float    m_fac;              // +0xac
    float    m_fb0;              // +0xb0  start position in percent of the length
    Vector   m_offset;           // +0xb4  from the spline's start to the mobile [inferred]

    cSplineLinker(sInitSplineLinker *init);   // 0x004d6b00 (PS2 0x2c6a70)
    void SetVelocity(float v);   // 0x004d7260 [DONE base, v2 golden]

    // 0x004d6e30 (PS2 0x002c6f10) -- slot 6 override of cObject::UpdateObject. Returns 0 once the
    // +0x9c 0x80 "stopped" bit is set, otherwise steps the spline and returns 1.
    virtual void InitialiseObject();          // 0x004d6c00 (PS2 0x002c6c00)
    virtual int UpdateObject(float dt);
    // 0x004d6e60 (PS2 0x002c6f50) -- declared only here; body not reconstructed yet.
    void FollowSpline(cSpline *spline, cGeneralMobile *mobile, float dt);

    // Oracle names (PS2 cSplineLinker::StartMotion / StopMotion, ledger rows 0x004d7270 / 0x004d7300).
    void StartMotion(cSpline *spline, cGeneralMobile *mobile, int a, float v);  // 0x004d7270
    void StopMotion();                                                          // 0x004d7300
};

#include "ClassRegistration.h"

// cRegisterSplineLinker -- the object-registry factory for cSplineLinker (PC vtable 0x00536b10).
struct cRegisterSplineLinker : cClassRegistration {
    cRegisterSplineLinker() : cClassRegistration("cSplineLinker") {}   // 0x004d7340
    void *MakeGameObj(int version, void *initData);                    // 0x004d7360
    int   ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int avail);   // 0x004d7390
};

LR2_CHECK(sizeof(cSplineLinker) == 0xc0);   // MakeGameObj's `push 0xc0`

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterSplineLinker;   // 0x0054acb8  (SplineLinker.cpp)

#endif // LR2_SPLINELINKER_H
