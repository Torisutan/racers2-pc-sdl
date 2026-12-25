#ifndef LR2_SPINNER_H
#define LR2_SPINNER_H
#include "LayoutCheck.h"

#include "Maths.h"    // Vector / Quaternion members (axis, rotation)
#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// cSpinner.cpp — cSpinner object-registry factory (PS2 twin cSpinner.cpp / cRegisterSpinner). Object size 0x90; assigned
// via ctor disambiguation: object-type tag 0xd (== PS2 objType 0xd00, unique to cSpinner in the 0x90 pair with cAmbientLight). Backend base.

// sInitSpinner -- the cSpinner spawn descriptor, 0x5c bytes (PS2 size of MyInitSpinnerCO, Weapon CorkScrew.cpp).
// The cSpinner ctor 0x004d73f0 copies axis and speed; the spinner can also slide its parent back and forth.
// Field names [inferred].
struct sInitSpinner : sInitCObject {
    Vector axis;         // +0x34  -> cSpinner::m_axis
    float  speed;        // +0x40  -> cSpinner::m_spinValue, revolutions per minute
    Vector slideDir;     // +0x44
    float  slideRange;   // +0x50
    float  slideSpeed;   // +0x54
    float  slideStart;   // +0x58
    sInitSpinner(const sInitCObject &base, const Vector &a, float s, const Vector &dir, float range, float v, float start)
        : sInitCObject(base), axis(a), speed(s), slideDir(dir), slideRange(range), slideSpeed(v), slideStart(start) {}
};
LR2_CHECK(sizeof(sInitSpinner) == 0x5c);

struct cSpinner : cObject {
    // 07.12.2026: real cObject base (0x58). Layout from CalculateRotationQuat, PC 0x004d7460 and PS2 0x002fe680
    // agree on every offset: axis +0x58 (Vector::Normalise), spin value +0x64 (written by
    // cSpinnerEvent::Execute 0x00480d30), angle +0x68, rotation +0x6c (Quaternion::Normalise). Names [inferred].
    Vector     m_axis;              // +0x58
    float      m_spinValue;         // +0x64
    float      m_angle;             // +0x68
    Quaternion m_rotation;          // +0x6c
    int        m_slideSign;         // +0x7c  1 out, -1 back, 0 = the parent does not slide
    float      m_slidePos;          // +0x80  distance along sInitSpinner::slideDir
    Vector     m_slideOrigin;       // +0x84  where the parent stood at the start
    cSpinner(sInitSpinner &init);   // 0x004d73f0 (PS2 0x002fe5c0)
    void InitialiseObject();        // 0x004d7510 (slot 4; PS2 0x002fe760)
    int  UpdateObject(float dt);    // 0x004d7680 (slot 6; PS2 0x002feaa0)
    void ShutDownObject();          // 0x004ba270 (slot 7) tail-call the cObject base teardown
    // 0x004d7460 [declared-only; the definition lives in this TU's own gap, not yet reconstructed].
    // NAME IS ORACLE, NOT INFERENCE: LR2.MAP's call tree puts CalculateRotationQuat__8cSpinnerFv
    // (cSpinner.cpp) as the sole child of Execute__13cSpinnerEventFv (Scripted Events.cpp), and the
    // addressed table carries cSpinner::CalculateRotationQuat() at PS2 0x002FE680, size 0xd8, with no
    // PC row yet claiming it. cSpinnerEvent::Execute tail-jumps here after writing the spin value to
    // +0x64, and the body at 0x004d7460 reads [esi+0x64] and writes [esi+0x68]/[esi+0x6c] -- a
    // rotation quaternion rebuilt from that field, which is what the name says.
    void CalculateRotationQuat();
};
// **THE cClassRegistration BASE IS REQUIRED, NOT COSMETIC (36v):** the dynamic initializer at
// 0x004d7840 runs the base ctor 0x004bd200 with the name "cSpinner" (@0x0054acd0) and then overwrites
// the installed vtable with this class's own (0x00536b84) at the global 0x0067bb40. Without the base
// there is no `m_vt` to overwrite and no ctor to call. cRegisterSpinner has NO data members of its own,
// so this adds the base's 0x1c bytes and nothing else. **Spinner.h has exactly ONE includer
// (src/spinner/cSpinner.cpp), so the edit's blast radius is a single dir -- measured before editing.**
#include "ClassRegistration.h"   // cClassRegistration + its ctor 0x004bd200 (declared-only)

struct cRegisterSpinner : cClassRegistration {
    cRegisterSpinner();                               // 0x004d7840  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x4d7860  new(0x90) + cSpinner ctor
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterSpinner;   // 0x0054accc  (cSpinner.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterSpinner_vt;      // 0x00536b84 -- slots NOT read

#endif // LR2_SPINNER_H