// CinematicOperator.cpp — cCinematicOperator (PS2 oracle owner "CinematicOperator.cpp", SLES_504.43).
// Camera shot-setup state object. PC .obj cluster ~0x45c6xx-0x45dxxx. Correlated BY IDENTICAL BODY against
// the PS2 oracle before naming (audit by address). Class layout: include/CinematicOperator.h (02.12.2026:
// sCinematicShot is an embedded member at +0x1c; every field is a named member -- no offset casts left;
// DoFirstPersonView's gap G2 closed 2026-12-05).

#include "CinematicOperator.h"   // cCinematicOperator / sCinematicShot (+ Maths, MobilePhysics, Camera,
                                  // CinematicCamera, CinematicSpline)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "ReverbArea.h"           // g_reverbState @0x005544bc + ListenerHasCutToNewPosition
#include "CinematicDirector.h"    // SPINE: cCinematicDirector::Instance() 0x0045ba20 + GetViewportState 0x0045c210
#include <math.h>
#include "CollisionSystem.h"   // cCollisionObject -> cCollisionShell -> scShape / scOBox (DoFirstPersonView)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_1pt5_52fa70 = 1.5f;   // 0x0052fa70

// Was `extern const float g_defaultRadius;` -- the null-object fallback radius is just the shared
// 0.0f pool constant; `const` also made it its own symbol (@@3MB). Collapsed 2026-07-30.

// How many times its own size the target's distance shows; ZOOM_FACTOR_RANGE is the difference. Nothing reads the last.
const float cCinematicOperator::MIN_ZOOM_FACTOR = 6.0f;        // 0x005324d0
const float cCinematicOperator::MAX_ZOOM_FACTOR = 20.0f;       // 0x005324d4
const float cCinematicOperator::ZOOM_FACTOR_RANGE = 14.0f;     // 0x005324d8
const float cCinematicOperator::INV_INTERPOLATE_TIME = 0.5f;   // 0x005324dc

// The three class-scope world axes (declared in CinematicOperator.h). Each is a ctor-initialised Vector,
// so VC6 emits one load-time initializer per object, in definition order: 0x0045c5a0 / 0x0045c5d0 /
// 0x0045c600 (three `mov dword [obj+k],imm32` + ret, 0x1f bytes; jmp thunk 0x10 below each). They follow
// this TU's shared-header constant cluster (0x0045c4a0..0x0045c570) and precede
// m_ClearShot / m_pNULLCam (0x0045c630 / 0x0045c650). 2026-12-09 Shank-Mods/port1; values match
// Shank-Mods/racers2 (reference only).
const Vector cCinematicOperator::WORLD_FORWARD_VECTOR(0.0f, 0.0f, 1.0f);   // 0x0056fb18
const Vector cCinematicOperator::WORLD_RIGHT_VECTOR(1.0f, 0.0f, 0.0f);     // 0x0056fa90
const Vector cCinematicOperator::WORLD_UP_VECTOR(0.0f, 1.0f, 0.0f);        // 0x0056fb28
const sCinematicShot cCinematicOperator::m_ClearShot;                       // 0x0056fa28 (load-time init 0x0045c630)
cCinematicCamera *cCinematicOperator::m_pNULLCam = gpNULLCamera;      // 0x0056fa88

// sCinematicShot::sCinematicShot()  (PS2 __ct__14sCinematicShotFv @0x27a0b0 / PC 0x45c660). Field-init ctor:
// mode=10, f38=16.0f, rest zeroed; +0x04 and +0x10 deliberately left uninitialised (the PS2 body skips them).
sCinematicShot::sCinematicShot()
{
    type = 0; zoomType = 0; zoomValue = 0; object = 0;
    mode = 10;
    objPos.x = 0; objPos.y = 0; objPos.z = 0;
    objDir.x = 0; objDir.y = 0; objDir.z = 0; target = 0;
    f38 = 16.0f;
    targetOffset.x = 0; targetOffset.y = 0; targetOffset.z = 0; cameraSpline = 0; targetSpline = 0; camera = 0;
}

// cCinematicOperator::cCinematicOperator()  (OG 0x0045c6b0, 0x48; PS2 0x0027a110). The OG calls the
// embedded sCinematicShot ctor 0x45c660 after the two member initialisers; the body then sets the timescale
// and the two (0,0,1) vectors as floats.
cCinematicOperator::cCinematicOperator()
    : m_camera(0), _unk08(0), m_shot(), m_timeScale(1.0f),
      m_axisDC(0.0f, 0.0f, 1.0f), m_axisE8(0.0f, 0.0f, 1.0f)
{
}

// Empty (LR2.MAP); the linker folded it into 0x00479030.
cCinematicOperator::~cCinematicOperator()
{
}

// The shot-scale tables (PS2 start_scale 0x0038A5E0 / end_scale 0x0038A640, eight Vectors each; values
// read off the load-time initializers 0x0045c710 / 0x0045c820, which store them in this order).
static const Vector start_scale[8] = {   // 0x0056f9c0
    Vector(0.0f, 2.0f, 8.0f),  Vector(8.0f, 2.0f, 8.0f),   Vector(8.0f, 2.0f, 0.0f),   Vector(8.0f, 2.0f, -8.0f),
    Vector(0.0f, 2.0f, -8.0f), Vector(-8.0f, 2.0f, -8.0f), Vector(-8.0f, 2.0f, 0.0f),  Vector(-8.0f, 2.0f, 8.0f),
};
static const Vector end_scale[8] = {     // 0x0056fab8
    Vector(0.0f, 1.7f, 5.0f),  Vector(-8.0f, 1.7f, 5.0f),  Vector(5.0f, 1.7f, 0.0f),   Vector(-8.0f, 1.7f, -5.0f),
    Vector(0.0f, 1.7f, -5.0f), Vector(8.0f, 1.7f, -5.0f),  Vector(-5.0f, 1.7f, 0.0f),  Vector(8.0f, 1.7f, 5.0f),
};

// PS2 0x27b2e0 / PC 0x45d460 (0x1a B). Bounding radius of a physics object, or the
// default fallback when null.
float cCinematicOperator::GetBoundingRadius(const cAtomPhysics* p)
{
    if (p != 0)
        return p->m_owner->m_occlRadius;   // cObject +0x50
    return 0.0f;
}

// Shot types without an initialiser. Shares the empty body 0x00479030.
void cCinematicOperator::InitShotNULL()
{
}

// cCinematicOperator::InitShotPathObject()  (OG 0x0045c9e0, 0x48; PS2 InitShotPathObject__18cCinematicOperator
// 0x27a2c0) -- when the shot camera is following a track (HasTrackSpline, its vtable slot 21), project the
// target's world position (cAtomPhysics::GetPosition, slot 5) onto the track and scale it by the camera
// spline's length: pathPos = pos, pathLen = len, then pathPos and pathScaled = len*pos.
void cCinematicOperator::InitShotPathObject()
{
    if (m_shot.camera->HasTrackSpline()) {
        Vector *v = m_shot.target->GetPosition();
        pathPos = m_shot.camera->GetTrackPosition(*v);
        pathLen = m_shot.cameraSpline->GetLength();
        float scaled = pathLen * pathPos;
        pathPos = scaled;
        pathScaled = scaled;
    }
}

// PS2 0x27a270 / PC 0x45c990 (0x47B). Snapshot the object transform into the shot
// transform and reset the shot's timer field to 0.25.
void cCinematicOperator::InitShotObjectObject()
{
    m_shot.camera = m_pNULLCam;
    shotPos  = m_shot.objPos;
    shotDir  = m_shot.objDir;
    field_d8 = 0.25f;
}

// PS2 0x27a200 / PC 0x45c920 (0x6c B). Object->static shot init: snapshot the pick,
// bump/copy depending on the shot mode.
void cCinematicOperator::InitShotObjectStatic()
{
    m_shot.camera = m_pNULLCam;
    m_shot.target = m_shot.object;
    if (m_shot.mode == 10)
        m_shot.mode = 8;
    else if (m_shot.mode == 9) {
        shotPos = m_shot.objPos;
        shotDir = m_shot.objDir;
    }
    field_d8 = 0.25f;
}


// cCinematicOperator::TimeCondition(float dt)  (OG 0x0045cad0, 0x9f bytes; PS2 0x27a440)
//   Advance the shot timer by dt and report which band it lands in: 0 before m_shot.length, 1 before m_shot.endTime,
//   else 2. On the first call after a cut (m_cut) it also resets the camera's motion history so the cut
//   does not register as a huge velocity (cMobilePhysics::StoreOldPQ on the camera's secondary base, and
//   m_velSuppress = 2 -- precisely the countdown StoreCamVel tests), and tells the reverb manager the
//   listener teleported. StoreCamVel is called UNCONDITIONALLY (the `jz` lands on its setup).
//   A camera that can no longer film the target point (CanFilmPosition, vtable slot 20) ends the shot
//   once it has run 1.5 s -- except for shot type 3.
int cCinematicOperator::TimeCondition(float dt)
{
    if (m_cut != 0) {
        cCamera *cam = m_camera;
        m_cut = 0;
        cam->StoreOldPQ();
        cam->m_velSuppress = 2;
        // g_reverbState is typed as the narrower cReverbHost view; ListenerHasCutToNewPosition is
        // declared on cReverbAreaManager, which ReverbArea.h documents as the SAME class.
        ((cReverbAreaManager *)gTheGameManager.m_reverbAreaMgr)->ListenerHasCutToNewPosition();
    }
    m_camera->StoreCamVel();

    if (m_shot.type != 3) {
        if (m_shot.camera->CanFilmPosition(m_targetPos) == 0) {
            if (m_timer > g_1pt5_52fa70)
                return 2;
        }
    }
    float sum = dt + m_timer;
    m_timer = sum;
    if (sum < m_shot.length)
        return 0;
    if (sum < m_shot.endTime)
        return 1;
    return 2;
}

// One initialiser, one updater per shot type (m_shot.type) and one zoom function per m_shot.zoomType.
static const InitShotFn InitFuncs[10] = {
    &cCinematicOperator::InitShotNULL,
    &cCinematicOperator::InitShotNULL,
    &cCinematicOperator::InitShotNULL,
    &cCinematicOperator::InitShotNULL,
    &cCinematicOperator::InitShotObjectStatic,
    &cCinematicOperator::InitShotObjectObject,
    &cCinematicOperator::InitShotNULL,
    &cCinematicOperator::InitShotNULL,
    &cCinematicOperator::InitShotPathObject,
    &cCinematicOperator::InitShotNULL
};   // 0x005324e0
static const UpdateShotFn UpdateFuncs[10] = {
    &cCinematicOperator::UpdateShotNULL,
    &cCinematicOperator::UpdateShotFixedStatic,
    &cCinematicOperator::UpdateShotFixedObject,
    &cCinematicOperator::UpdateShotFixedPath,
    &cCinematicOperator::UpdateShotObjectStatic,
    &cCinematicOperator::UpdateShotObjectObject,
    &cCinematicOperator::UpdateShotObjectPath,
    &cCinematicOperator::UpdateShotNULL,
    &cCinematicOperator::UpdateShotPathObject,
    &cCinematicOperator::UpdateShotPathPath
};   // 0x00532508
static const ZoomFn ZoomFuncs[9] = {
    &cCinematicOperator::NoZoom,
    &cCinematicOperator::DefaultZoom,
    &cCinematicOperator::ZoomInHold,
    &cCinematicOperator::ZoomIn,
    &cCinematicOperator::HoldZoomOut,
    &cCinematicOperator::ZoomOut,
    &cCinematicOperator::FixedValueZoom,
    &cCinematicOperator::FixedSizeZoom,
    &cCinematicOperator::CustomSizeZoom
};   // 0x00532530

// cCinematicOperator::InitializeShot()  (OG 0x0045ca30, 0x7d bytes) -- set up a shot: run the per-type
// initialiser, cache the bounding radii of the two subjects, and precompute the reciprocals the per-frame
// update needs so it never divides. Statement order from PS2.
void cCinematicOperator::InitializeShot()
{
    (this->*InitFuncs[m_shot.type])();
    m_targetSize = GetBoundingRadius(m_shot.target);
    m_objectDist = GetBoundingRadius(m_shot.object);
    m_halfLength = m_shot.length * 0.5f;
    m_invHalfLength = 1.0f / m_halfLength;
    m_invLength = 1.0f / m_shot.length;
    m_invEndTime = 1.0f / m_shot.endTime;
    m_timer = 0;
    m_cut = 1;
    InitializeCamTargetPosition();
}

// cCinematicOperator::UpdateShotNULL(float)  (OG 0x0045d270, 8 bytes) -- `mov eax,2; ret 4`.
int cCinematicOperator::UpdateShotNULL(float)
{
    return 2;
}

// cCinematicOperator::UpdateShot(float dt)  (OG 0x0045cab0, 0x20 bytes) -- scale the frame time by the
// shot's time-scale and hand it to the per-type updater. `dt *= scale;` on the by-value parameter is what
// writes the scaled value back over the incoming ARGUMENT SLOT (`fstp [esp+4]`).
int cCinematicOperator::UpdateShot(float dt)
{
    dt *= m_timeScale;
    return (this->*UpdateFuncs[m_shot.type])(dt);
}

// cCinematicOperator::NoZoom(float)  (OG 0x0045cbe0, 9 bytes) -- `fld [0.0f]; ret 4`.
float cCinematicOperator::NoZoom(float)
{
    return 0.0f;
}

// cCinematicOperator::DefaultZoom(float)  (OG 0x0045cbf0, 6 bytes) -- `fld [ecx+0xc]; ret 4`.
float cCinematicOperator::DefaultZoom(float)
{
    return m_fov;
}

extern "C" double atan(double x);   // intrinsic under /O2 -- compiles to `fld1; fpatan`, no call
#pragma intrinsic(sqrt)

// cCinematicOperator::FixedValueZoom(float)  (OG 0x0045cdb0, 6 bytes) -- `fld [ecx+0x28]; ret 4`.
float cCinematicOperator::FixedValueZoom(float)
{
    return m_shot.zoomValue;
}

// cCinematicOperator::FixedSizeZoom(float dist)  (OG 0x0045cd60, 0x22 bytes) -- the field of view that makes
// an object of size m_targetSize subtend a constant fraction of the screen at `dist`: atan(size / dist) in
// degrees, scaled by MIN_ZOOM_FACTOR. The conversion factor is computed AT RUNTIME (`fld 180.0f; fdiv PI`) -- PI is an
// `extern const float` (Maths.h) -- so `180.0f / PI` reproduces it.
float cCinematicOperator::FixedSizeZoom(float dist)
{
    return (float)atan(m_targetSize / dist) * (180.0f / PI) * MIN_ZOOM_FACTOR;
}

// cCinematicOperator::CustomSizeZoom(float dist)  (OG 0x0045cd90, 0x1f bytes) -- FixedSizeZoom with the
// final scale taken from the shot's zoomValue.
float cCinematicOperator::CustomSizeZoom(float dist)
{
    return (float)atan(m_targetSize / dist) * (180.0f / PI)
         * m_shot.zoomValue;
}


// cCinematicOperator::ZoomInHold(float dist)  (OG 0x0045cc00, 0x4f bytes) -- zoom in over the FIRST HALF of
// the shot (ramp over m_halfLength via m_invHalfLength), then hold. Branch polarity: the FALL-THROUGH is
// `timer > half`, so that arm is written first.
float cCinematicOperator::ZoomInHold(float dist)
{
    float t;
    if (m_timer > m_halfLength)
        t = 1.0f;
    else
        t = m_invHalfLength * m_timer;
    return (float)atan(m_targetSize / dist)
         * (MAX_ZOOM_FACTOR - ZOOM_FACTOR_RANGE * t) * (180.0f / PI);
}

// cCinematicOperator::ZoomIn(float dist)  (OG 0x0045cc50, 0x49 bytes) -- ZoomInHold over the WHOLE shot
// (m_shot.length / m_invLength).
float cCinematicOperator::ZoomIn(float dist)
{
    float t;
    if (m_timer > m_shot.length)
        t = 1.0f;
    else
        t = m_invLength * m_timer;
    return (float)atan(m_targetSize / dist)
         * (MAX_ZOOM_FACTOR - ZOOM_FACTOR_RANGE * t) * (180.0f / PI);
}

// cCinematicOperator::HoldZoomOut(float dist)  (OG 0x0045cca0, 0x67 bytes) -- hold zoomed-in for the first
// half, then ramp 1 -> 0 across the second half: (length - timer) * (1 / halfLength). Each fall-through arm
// is the "less than" case and is written first.
float cCinematicOperator::HoldZoomOut(float dist)
{
    float t;
    if (m_timer < m_halfLength) {
        t = 1.0f;
    } else if (m_timer < m_shot.length) {
        t = (m_shot.length - m_timer) * m_invHalfLength;
    } else {
        t = 0.0f;
    }
    return (float)atan(m_targetSize / dist)
         * (MAX_ZOOM_FACTOR - ZOOM_FACTOR_RANGE * t) * (180.0f / PI);
}

// cCinematicOperator::ZoomOut(float dist)  (OG 0x0045cd10, 0x4c bytes) -- the single-phase inverse of ZoomIn.
float cCinematicOperator::ZoomOut(float dist)
{
    float t;
    if (m_timer < m_shot.length)
        t = (m_shot.length - m_timer) * m_invLength;
    else
        t = 0.0f;
    return (float)atan(m_targetSize / dist)
         * (MAX_ZOOM_FACTOR - ZOOM_FACTOR_RANGE * t) * (180.0f / PI);
}


// cCinematicOperator::SetZoom(float dist)  (OG 0x0045cb70, 0x69 bytes) -- the ZoomFuncs dispatcher and the
// only writer of the camera's field of view: pick the zoom function for m_shot.zoomType, clamp into the
// legal FOV range (`else if` -- the < min arm jumps past the max test), ease toward last frame's value
// unless a cut is pending, remember it in zoomFov and push it to camera->m_fov.
void cCinematicOperator::SetZoom(float dist)
{
    float v = (this->*ZoomFuncs[m_shot.zoomType])(dist);
    if (v < 20.0f)
        v = 20.0f;
    else if (v > 100.0f)
        v = 100.0f;
    // Each arm stores zoomFov itself; the join RELOADS it (`fstp [esi+0x10]` merged, then `fld`) and the
    // named float local keeps the push to the camera on the x87 stack rather than an integer copy.
    if (m_cut == 0)
        zoomFov = (v - zoomFov) * 0.01f + zoomFov;
    else
        zoomFov = v;
    float f = zoomFov;
    m_camera->m_fov = f;
}

// cCinematicOperator::UpdateShotFixedStatic(float dt)  (OG 0x0045cdc0, 0x55 bytes; PS2 0x27A8D0)
//   Aim the camera from the cinematic camera's position at its look-at point with a world up vector, push
//   the stored field of view straight to the camera, and report the time band (TimeCondition's result --
//   which is why every UpdateShot* shares its 0/1/2 convention).
//   No local for m_camera: the OG RE-READS [esi+4] for the second use. The up vector is built from
//   IMMEDIATES, so it is written as literals.
int cCinematicOperator::UpdateShotFixedStatic(float dt)
{
    Vector up(0.0f, 1.0f, 0.0f);
    cCinematicCamera *sc = m_shot.camera;
    m_camera->PointAtThereFromHere(sc->m_position, sc->m_lookAt, up);
    // NAMED FLOAT LOCAL: the OG copies the FOV through the x87 stack; a member-to-member store would be an
    // integer move.
    float fov = m_fov;
    m_camera->m_fov = fov;
    return TimeCondition(dt);
}

// cCinematicOperator::UpdateShotFixedPath(float dt)  (OG 0x0045ced0, 0x97 bytes; PS2 0x27AAA0)
//   Camera at the cinematic camera's fixed position, looking at a point that travels along the TARGET spline
//   (+0x4c of the shot), sampled at m_invEndTime * m_timer. Both endpoints are COPIED into locals first.
int cCinematicOperator::UpdateShotFixedPath(float dt)
{
    cCinematicCamera *sc = m_shot.camera;
    Vector from = sc->m_position;
    Vector to = *m_shot.targetSpline->GetPoint(m_invEndTime * m_timer);
    m_camera->PointAtThereFromHere(from, to, Vector(0.0f, 1.0f, 0.0f));
    float fov = m_fov;
    m_camera->m_fov = fov;
    return TimeCondition(dt);
}

// cCinematicOperator::UpdateShotPathPath(float dt)  (OG 0x0045d3b0, 0xa6 bytes; PS2 0x27B220)
//   BOTH endpoints travel along splines (camera spline, target spline), sampled at the same distance.
//   The multiply order is TIMER FIRST here (`fld [esi+0x78]; fmul [esi+0x80]`).
int cCinematicOperator::UpdateShotPathPath(float dt)
{
    Vector from = *m_shot.cameraSpline->GetPoint(m_timer * m_invEndTime);
    Vector to   = *m_shot.targetSpline->GetPoint(m_timer * m_invEndTime);
    m_camera->PointAtThereFromHere(from, to, Vector(0.0f, 1.0f, 0.0f));
    float fov = m_fov;
    m_camera->m_fov = fov;
    return TimeCondition(dt);
}

// cCinematicOperator::UpdateShotFixedObject(float dt)  (OG 0x0045ce20, 0xa7; PS2 0x27A940)
//   FIXED camera / OBJECT subject: aim from the cinematic camera's position at m_aimPoint, then feed the
//   distance |aim - cameraPos| to SetZoom. The up axis is a temporary; its slot is used again for the difference.
int cCinematicOperator::UpdateShotFixedObject(float dt)
{
    Vector *cam = &m_shot.camera->m_position;
    UpdateCamTargetPosition(dt);
    m_camera->PointAtThereFromHere(*cam, m_aimPoint, Vector(0.0f, 1.0f, 0.0f));

    Vector dir = m_aimPoint;
    dir -= *cam;
    SetZoom(dir.GetLength());
    return TimeCondition(dt);
}

// cCinematicOperator::UpdateShotObjectObject(float dt)  (OG 0x0045d0a0, 0xb4; PS2 0x27AD30)
//   BOTH endpoints move: the camera position comes from GetObjectBoundCameraPosition, then the same aim +
//   SetZoom tail as UpdateShotFixedObject.
int cCinematicOperator::UpdateShotObjectObject(float dt)
{
    UpdateCamTargetPosition(dt);
    Vector camPos;
    GetObjectBoundCameraPosition(camPos, dt);
    m_camera->PointAtThereFromHere(camPos, m_aimPoint, Vector(0.0f, 1.0f, 0.0f));

    Vector dir = m_aimPoint;
    dir -= camPos;
    SetZoom(dir.GetLength());
    return TimeCondition(dt);
}

// cCinematicOperator::UpdateShotObjectPath(float dt)  (OG 0x0045d160, 0x105; PS2 UpdateShotObjectPath)
//   Take the bound object's world position, a point on the target spline, normalise the direction between
//   them and place the camera m_objectDist from the object along it, aimed at the spline point (the OG
//   accumulates the camera position into the object-position local and passes the spline point as the
//   target); push the stored FOV (no SetZoom), report the band.
int cCinematicOperator::UpdateShotObjectPath(float dt)
{
    Vector a = *m_shot.object->GetPosition();
    Vector pt = *m_shot.targetSpline->GetPoint(m_invEndTime * m_timer);

    // b starts as the spline point and becomes the DIRECTION, then the camera position.
    Vector b = pt;
    b -= a;
    b.Normalise();

    // The camera stands m_objectDist from the object along that direction and looks at the spline point.
    a.AddScaled(m_objectDist, b);

    m_camera->PointAtThereFromHere(a, pt, Vector(0.0f, 1.0f, 0.0f));
    float fov = m_fov;
    m_camera->m_fov = fov;
    return TimeCondition(dt);
}

// cCinematicOperator::UpdateShotPathObject(float dt)  (OG 0x0045d280, 0x12c; PS2 UpdateShotPathObject)
//   PATH camera, OBJECT subject. If the cinematic camera rides a track (HasTrackSpline), advance pathPos
//   toward the projection of m_targetPos and sample the camera spline at that distance
//   (GetPointAtDistance); otherwise sample it at m_invEndTime * m_timer. Then aim + SetZoom.
//   Frame is `sub esp,28` = TWO Vectors plus ONE spare dword: GetPointAtDistance's two out-arguments are
//   `lea`d 4 apart, into these locals.
int cCinematicOperator::UpdateShotPathObject(float dt)
{
    UpdateCamTargetPosition(dt);
    int section;
    Vector cam;
    if (m_shot.camera->HasTrackSpline()) {
        float t = m_shot.camera->GetTrackPosition(m_targetPos) * pathLen;
        pathScaled = t;
        // `fadd st(0),st` is a runtime DOUBLING of the advance, not a multiply by a constant.
        float adv = (t - pathPos) * dt;
        adv = adv + adv;
        pathPos = adv + pathPos;
        m_shot.cameraSpline->GetPointAtDistance(cam, pathPos, section);
    } else {
        cam = *m_shot.cameraSpline->GetPoint(m_invEndTime * m_timer);
    }

    m_camera->PointAtThereFromHere(cam, m_aimPoint, Vector(0.0f, 1.0f, 0.0f));

    Vector dir = m_aimPoint;
    dir -= cam;
    SetZoom(dir.GetLength());
    return TimeCondition(dt);
}

// cCinematicOperator::UpdateShotObjectStatic(float dt)  (OG 0x0045cf70, 0x12a; PS2 UpdateShotObjectStatic)
//   OBJECT camera, STATIC subject: one exit, two nested conditions and a state latch. m_shot.mode == 8
//   means "already in first person". Otherwise compute the bound camera position; in
//   viewport state 1, if the ray cast from it is blocked, extend the shot by 2 s, latch mode 8, flag a cut
//   and switch to the first-person view. Else aim + SetZoom.
int cCinematicOperator::UpdateShotObjectStatic(float dt)
{
    if (m_shot.mode == 8) {
        DoFirstPersonView();
    } else {
        UpdateCamTargetPosition(dt);
        Vector cam;
        GetObjectBoundCameraPosition(cam, dt);

        // `push 0; call Instance; mov ecx,eax; call GetViewportState` is MSVC pushing the ARGUMENT before it
        // computes the receiver -- one expression, not two calls with a stray 0.
        if (cCinematicDirector::Instance()->GetViewportState(0) == 1 && ObjectStaticRayCast(cam)) {
            m_shot.endTime += 2.0f;
            m_shot.mode = 8;
            m_cut = 1;
            DoFirstPersonView();
        } else {
            m_camera->PointAtThereFromHere(cam, m_aimPoint, Vector(0.0f, 1.0f, 0.0f));
            Vector dir = m_aimPoint;
            dir -= cam;
            SetZoom(dir.GetLength());
        }
    }
    return TimeCondition(dt);
}

const float HeadingFollowRate = 2.0f;   // 0x00532554  [inferred]

// cCinematicOperator::GetObjectBoundCameraPosition(Vector &, float)  (OG 0x0045d690, 0x283; PS2 0x0027b550)
//   The object's position plus the shot's offset in a frame that follows the object's heading: the heading turns towards
//   the forward axis (which is not taken while the object points steeply up), the offset moves from shotPos to shotDir.
//   In a bonus game the frame's other two axes are the object's own, otherwise the frame stays upright.
void cCinematicOperator::GetObjectBoundCameraPosition(Vector &out, float dt)
{
    out = *m_shot.object->GetPosition();
    Matrix *rot = m_shot.object->GetRotationMat();
    Vector forward;
    rot->GetColumn(2, forward);
    if (forward.y < 0.8f)
        m_axisE8 = forward;
    if (m_cut != 0) {
        m_axisDC = forward;
        m_axisE8 = forward;
    }
    m_axisDC.x += (m_axisE8.x - m_axisDC.x) * HeadingFollowRate * dt;
    m_axisDC.y += (m_axisE8.y - m_axisDC.y) * HeadingFollowRate * dt;
    m_axisDC.z += (m_axisE8.z - m_axisDC.z) * HeadingFollowRate * dt;
    m_axisDC.Normalise();

    shotPos.x += (shotDir.x - shotPos.x) * field_d8 * dt;
    shotPos.y += (shotDir.y - shotPos.y) * field_d8 * dt;
    shotPos.z += (shotDir.z - shotPos.z) * field_d8 * dt;

    if (gTheGameManager.m_gameMode != 6) {
        Vector right(m_axisDC.z, 0.0f, -m_axisDC.x);
        Vector offset;
        offset.SetScaled(m_axisDC, shotPos.z);
        offset.AddScaled(shotPos.x, right);
        offset.y = shotPos.y;
        out += offset;
    } else {
        Vector right;
        Vector up;
        rot->GetColumn(0, right);
        rot->GetColumn(1, up);
        Vector offset;
        offset.SetScaled(m_axisDC, shotPos.z);
        offset.AddScaled(shotPos.y, up);
        offset.AddScaled(shotPos.x, right);
        out += offset;
    }
}

// cCinematicOperator::DoFirstPersonView()  (OG 0x0045d920, 0x163 B, 96 instructions;
// PS2 DoFirstPersonView__18cCinematicOperatorFv 0x0027b7f0 / 0x1c0 -- LR2.MAP:16216)
//   Pull the target's world position, offset it along the bound object's rotation matrix by 3.0 * col2 and
//   1.25 * k * col3, aim the camera at a point 10.0 * col3 further on with a world up vector, and push the
//   stored field of view into the camera.
//
// The scale `k` is the half-length (halfExtent.z) of the target's first collision box -- body->m_collObj->
// m_shell->m_shape: m_numBoxes @+0x14 (zero -> literal 2.0f), m_boxes @+0x0c, scOBox::m_halfExtent.z @+0x38
// (gap G2 closed 2026-12-05).
//
// The x87 SHAPE is load-bearing: col3.x is loaded FIRST and never spilled, so the component reads are
// written in the order the OG loads them (col3 first, then col2).
void cCinematicOperator::DoFirstPersonView()
{
    cAtomPhysics *subj = m_shot.target;
    const scShape &shape = subj->m_collObj->m_shell->m_shape;
    float k;
    if (shape.m_numBoxes != 0)
        k = shape.m_boxes->m_halfExtent.z;
    else
        k = 2.0f;

    Vector pos = *subj->GetPosition();                   // vcall, slot 5 (+0x14)
    float *m = m_shot.object->GetRotationMat()->m;       // vcall, slot 6 (+0x18)

    Vector col3(m[2], m[5], m[8]);   // basis +0x08/+0x14/+0x20
    Vector col2(m[1], m[4], m[7]);   // basis +0x04/+0x10/+0x1c

    pos.x = pos.x + col2.x * 3.0f;
    pos.y = pos.y + col2.y * 3.0f;
    pos.z = pos.z + col2.z * 3.0f;

    k = k * 1.25f;
    pos.x = pos.x + col3.x * k;
    pos.y = pos.y + col3.y * k;
    pos.z = pos.z + col3.z * k;

    Vector aim = pos;
    aim.x = aim.x + col3.x * 10.0f;
    aim.y = aim.y + col3.y * 10.0f;
    aim.z = aim.z + col3.z * 10.0f;

    // The up vector is passed as a TEMPORARY (it reuses col2's dead slots; frame 0x34, not 0x40).
    m_camera->PointAtThereFromHere(pos, aim, Vector(0.0f, 1.0f, 0.0f));

    float fov = m_fov;
    m_camera->m_fov = fov;
}

// cCinematicOperator::ObjectStaticRayCast(Vector &camPos)  (OG 0x0045da90, 0x5e; PS2 0x0027b9b0)
//   Is the target visible from the camera? Copy the target's position, cast a ray from camPos to it on the
//   collision system (slot 3, RayIntersect). No hit -> 0. A hit means the first body struck is not the
//   target, so the answer is "blocked" (1 when the hit body is another object).
int cCinematicOperator::ObjectStaticRayCast(Vector &camPos)
{
    cCollisionInfo info;
    Vector pos = *m_shot.target->GetPosition();          // vcall, slot 5 (+0x14)
    if (pCollisionSystem->RayIntersect(camPos, pos, info))
        return info.bodyA != m_shot.target;
    return 0;
}

// 0x0045d480 (PAL 0x0027b300). Follow the target, then apply the shot's offset in its local axes.
void cCinematicOperator::UpdateCamTargetPosition(float dt)
{
    cAtomPhysics *target = m_shot.target;
    const Vector &position = *target->GetPosition();
    m_targetPos = position;

    Vector delta = position;
    delta -= m_smoothedTargetPos;
    delta *= m_targetFollowRate;
    m_smoothedTargetPos.AddScaled(dt, delta);

    if (m_hasTargetOffset) {
        Vector offset = m_shot.targetOffset;
        offset *= *target->GetRotationMat();
        m_aimPoint = m_smoothedTargetPos;
        m_aimPoint += offset;
    } else {
        m_aimPoint = m_smoothedTargetPos;
    }
}

// [inferred] ProcessNormalRacerCamera compares two vectors with this same tolerance.
static inline bool ComponentsDiffer(float first, float second)
{
    return fabsf(first - second) > 0.0001f;
}

// The sign bit is cleared through an int, the CarFAbs shape of Car.cpp. Both names [inferred].
static inline float TargetFAbs(float x)
{
    int i = *(int *)&x & 0x7fffffff;
    return *(float *)&i;
}

static inline bool TargetComponentsDiffer(float first, float second)
{
    return TargetFAbs(first - second) > 0.0001f;
}

// 0x0045d5c0 (PAL 0x0027b480). Start the target history at its current position.
void cCinematicOperator::InitializeCamTargetPosition()
{
    if (m_shot.target) {
        m_smoothedTargetPos = *m_shot.target->GetPosition();
        m_targetFollowRate = m_shot.f38;

        const Vector &offset = m_shot.targetOffset;
        m_hasTargetOffset = TargetComponentsDiffer(0.0f, offset.x) ||
                            TargetComponentsDiffer(0.0f, offset.y) ||
                            TargetComponentsDiffer(0.0f, offset.z);
    }
}
