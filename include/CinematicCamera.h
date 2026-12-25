#ifndef LR2_CINEMATICCAMERA_H
#define LR2_CINEMATICCAMERA_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// CinematicCamera.cpp — cCinematicCamera object-registry factory (PS2 twin CinematicCamera.cpp / cRegisterCinematicCamera). cRegisterCinematicCamera::MakeGameObj
// correlated to the PS2 factory by unique object size 0xa4. Backend base.


// The camera's owned spline wrapper (0x30 bytes) hung off cCinematicCamera+0x7c. Its constructor only zeroes
// the field @+0x10 -- MSVC inlines that, which is why the OG shows a bare `[p+0x10] = 0` under a null guard.
#include "CinematicSpline.h"   // canonical cCinematicSpline (owner src/camera/CinematicSpline.cpp)

#include "Maths.h"   // Vector (data members below)

// Spawn records (discovery docs/ai/discovery/CinematicCamera.md). Type names ATTESTED by the PS2 ctor
// manglings (__ct__16cCinematicCameraFP20sInitCinematicCamera, __ct__16cCinematicTargetFP20sInitCinematicTarget);
// layouts measured from both ctors + the null-camera sinit 0x0045b780; field names [inferred];
// `: sInitCObject` vs a first member is [inferred] (tree idiom, same pointer either way).
struct sInitCinematicCamera : sInitCObject {     // 0x54
    Vector     pos;     // +0x34 -> cCinematicCamera::m_position
    Quaternion quat;    // +0x40 -> Matrix::operator=(const Quaternion&) for the facing
    int        a0;      // +0x50 -> cCinematicCamera::m_a0 (1 = do not register with cCinematicDirector)

    // The null camera's record (built on the stack by cNULLCinematicCamera's ctor 0x0045b780).
    sInitCinematicCamera()
        : sInitCObject(0), pos(0.0f, 0.0f, 0.0f), quat(Vector(0.0f, 0.0f, 0.0f), 1.0f), a0(1) {}
};
struct sInitCinematicTarget : sInitCObject {     // >= 0x40 (only +0x34 is read; total size unattested)
    Vector pos;         // +0x34 -> cCinematicTarget::m_position
};

// cCinematicTarget -- the second class this compiland registers (new(0x64)); cObject + one Vector, no
// virtuals of its own (vtable 0x00532368 = PS2 0x0039bd20 holds cObject's slots only).
struct cCinematicTarget : cObject {              // 0x64
    Vector m_position;  // +0x58 [inferred name]
    cCinematicTarget(sInitCinematicTarget *init);   // 0x0045b6f0 (.cpp ctor; PS2 inlined it, PC did not)
};

// cObject-derived (02.12.2026): the ctor 0x45b2b0 calls cObject::cObject(eObjType(9), init, 0) and stores
// vtable 0x00532310. Its first own virtuals follow cObject's 20 slots: slot 20 (0x00532360) = 0x0045b4c0
// CanFilmPosition, slot 21 = 0x0045b3c0 `mov edx,[ecx+0x80]; setnz` = PS2 HasTrackSpline__16cCinematicCameraFv
// byte-for-byte. Data from the ctor and the CinematicCamera.cpp bodies; names [inferred] unless noted.
struct cCinematicCamera : cObject {
    Vector m_position;        // +0x58  ctor: init+0x34
    Vector m_direction;       // +0x64  ctor: flattened (y = 0) facing
    Vector m_lookAt;          // +0x70  ctor: m_position + m_direction
    cCinematicSpline *m_spline;   // +0x7c  owned wrapper (SetSpline / GetSpline / ShutDownObject)
    const struct cSpline *m_trackSpline;    // +0x80  SetTrackSpline; HasTrackSpline tests it
    Vector m_trackStart;      // +0x84  SetTrackSpline endpoint A
    Vector m_trackDelta;      // +0x90  SetTrackSpline B - A
    float  m_trackInvLenSq;   // +0x9c  1 / |delta|^2
    int    m_a0;              // +0xa0  ctor: init+0x50

    // PS2 __ct__16cCinematicCameraFP20sInitCinematicCamera: a POINTER (was declared as a reference). Base
    // cObject(9, init, 0) directly; vtable 0x00532310 = PS2 cCinematicCamera::__vt 0x0039bd80 (22 slots).
    cCinematicCamera(sInitCinematicCamera *init);   // 0x0045b2b0 (PS2 0x0027bc10)
    void InitialiseObject();                          // slot 4  0x0045b3d0 (overrides cObject)
    virtual int ReInitialisable() { return 0; }       // slot 5  PS2 multidef 0x0027c3e0 = header inline
    // Squared-distance bounds CanFilmPosition brackets against (compared from memory, so named consts).
    static const float MAX_DISTANCE_TO_CAMERA;        // 0x005322e8 (= 12000.0f; PS2 cCinematicCamera::MAX_DISTANCE_TO_CAMERA)
    static const float MIN_DISTANCE_TO_CAMERA;        // 0x005322ec (= 40.0f; PS2 symbol dead-stripped, name per MAP)
    virtual int CanFilmPosition(const Vector &pos);   // slot 20  0x0045b4c0 (body below in the .cpp)
    virtual int HasTrackSpline();                     // slot 21  0x0045b3c0 (PS2 0x0027a340)
    void SetSpline(cSpline *s);     // 0x0045b580 (PS2 0x0027c0d0) new(0x30) wrapper then forward
    cCinematicSpline *GetSpline();               // 0x0045b5c0 the owned wrapper @+0x7c
    // 0x0045b4c0 (PS2 0x0027bfa0, 0x128). ORACLE-ATTESTED. Can this camera film that world point?
    // Range-check the squared distance from the camera position (+0x58..+0x60), then flatten the
    // direction to the horizontal plane, normalise it, and require a non-negative dot with the camera
    // forward (+0x64..+0x6c).
    // (CanFilmPosition 0x0045b4c0 is declared above as virtual slot 20.)
    // 0x0045b5d0. NAME [inferred FROM THE BODY, not attested at this address]: the oracle lists an
    // unassigned cCinematicCamera::SetTrackSpline(const cSpline*), and this is the only leading-gap member
    // that takes one pointer, stores it, and precomputes track geometry from it. It is a LEAF (no calls),
    // so the callee-set fingerprint cannot discriminate it -- the body is the whole evidence.
    void SetTrackSpline(const struct cSpline *track);   // 0x0045b5d0 (PS2 SetTrackSpline__16cCinematicCameraFPC7cSpline)
    // 0x0045b660. NAME [inferred from the body, and MUCH better evidenced than SetTrackSpline's]: this is
    // the exact CONSUMER of what SetTrackSpline precomputes -- it reads +0x84..+0x8c (endpoint A),
    // +0x90..+0x98 (the delta) and +0x9c (1/|delta|^2) and nothing else, returning the clamped [0,1]
    // projection of a world point onto the track. The oracle's unassigned
    // cCinematicCamera::GetTrackPosition(const Vector&) is the only candidate with that meaning.
    // Still a LEAF, so the callee set cannot fingerprint it (26j) -- the producer/consumer pairing is the
    // evidence.
    float GetTrackPosition(const Vector &pos);   // 0x0045b660
    void ShutDownObject();          // 0x0045b4a0 (slot 7) base teardown + free the owned block @+0x7c
};
LR2_CHECK(sizeof(cCinematicCamera) == 0xa4);   // MakeGameObj new(0xa4)
#include "ClassRegistration.h"

struct cRegisterCinematicCamera : cClassRegistration {
    cRegisterCinematicCamera();      // 0x0045b200  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x45b220  new(0xa4) + cCinematicCamera ctor
};

// cRegisterCinematicTarget -- object-registry factory for cCinematicTarget, a SECOND class registered by
// this same TU (not a cCinematicCamera alias). NEW STRUCT. The cClassRegistration base is proved by the
// file-scope initialiser at 0x0045b260: it pushes the string at 0x005435dc ("cCinematicTarget"), sets ecx
// to the global 0x0056f930, calls the shared base ctor 0x004bd200, and stores the registry vtable
// 0x00532300 at +0.
// ORACLE: LR2.MAP attests cRegisterCinematicTarget, __vt__24cRegisterCinematicTarget and
// MakeGameObj__24cRegisterCinematicTargetFiPv, and the PS2 owner of every cCinematicTarget /
// cRegisterCinematicTarget symbol is CinematicCamera.cpp -- this TU.
// Only the ctor is declared: MakeGameObj 0x0045b280 is not rowed at all, so declaring it would
// overstate what exists.
#include "ClassRegistration.h"

// The camera used while no placed one is: it can film nothing and has no track (vtable 0x005323b8).
struct cNULLCinematicCamera : cCinematicCamera {
    cNULLCinematicCamera(sInitCinematicCamera init = sInitCinematicCamera());          // 0x0045b780
    virtual int CanFilmPosition(const Vector &/*pos*/) { return 1; }
    virtual int HasTrackSpline() { return 0; }
};

// Points at this compiland's null camera object (0x0056f888, a cNULLCinematicCamera); path shots and
// cCinematicOperator::m_pNULLCam take it as their default camera. NAME ATTESTED: PS2 gpNULLCamera.
extern cCinematicCamera *gpNULLCamera;   // 0x005435c4

struct cRegisterCinematicTarget : cClassRegistration {
    cRegisterCinematicTarget();      // 0x0045b260  the file-scope initializer
    // vtable slot 1, 0x0045b280: a header inline (PS2 multidef), emitted as the COMDAT of the vtable the
    // file-scope initializer stores. The cCinematicTarget ctor stays a call (it is out-of-line on PC).
    void *MakeGameObj(int /*version*/, void *initData) { return new cCinematicTarget((sInitCinematicTarget *)initData); }
};

// Registration pointer(s) the link pass calls GetVersionNum (vtable slot 2) through. NAMES ATTESTED:
// LR2.MAP .sdata of this compiland; the PC slot holds the registration object whose ctor registers
// the class named in the comment.
extern cClassRegistration *pRegisterCamera;   // 0x005435bc  (CinematicCamera.cpp, "cCinematicCamera")
extern cClassRegistration *pRegisterCameraTarget;   // 0x005435c0  (CinematicCamera.cpp, "cCinematicTarget")

#endif // LR2_CINEMATICCAMERA_H
