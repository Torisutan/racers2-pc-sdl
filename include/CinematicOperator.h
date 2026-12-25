#ifndef LR2_CINEMATICOPERATOR_H
#define LR2_CINEMATICOPERATOR_H
#include "LayoutCheck.h"

// CinematicOperator.cpp -- cCinematicOperator + sCinematicShot (PS2 oracle owner "CinematicOperator.cpp").
// Layout (02.12.2026) from the PS2 ctor __ct__18cCinematicOperatorFv 0x0027a110 plus the PC/PS2 bodies:
// the PS2 ctor's +0x34 = 10 and +0x54 = 16.0f are exactly sCinematicShot's mode (+0x18) and +0x38 shifted
// by 0x1c, including the two slots the shot ctor leaves uninitialised (+0x20/+0x2c) -- so the shot record is
// an EMBEDDED member at +0x1c, not loose operator fields. Names [inferred] from use unless marked attested.

#include "Maths.h"            // Vector, Matrix
#include "MobilePhysics.h"    // cAtomPhysics (the two shot subjects: GetPosition slot 5, GetRotationMat slot 6)
#include "Camera.h"           // cCamera (m_fov +0x1a4, m_velSuppress +0x348, StoreCamVel, PointAtThereFromHere)
#include "CinematicCamera.h"  // cCinematicCamera (m_position/m_lookAt, CanFilmPosition/HasTrackSpline slots 20/21)
#include "CinematicSpline.h"  // cCinematicSpline (GetLength / GetPoint / GetPointAtDistance)

// sCinematicShot -- a shot descriptor (PS2 __ct__14sCinematicShotFv 0x0027a0b0 / PC 0x0045c660, 0x54 B).
// CinematicDirector.h's note "type@+0, param@+8, spline@+0x48, camera@+0x50" agrees.
struct sCinematicShot {
    int    type;               // +0x00  shot type: index of the InitShot / UpdateShot member-fn tables
    int    _unk04;             // +0x04  (ctor leaves it)
    int    zoomType;           // +0x08  index of ZoomFuncs
    float  zoomValue;          // +0x0c  FixedValueZoom result / CustomSizeZoom scale
    int    _unk10;             // +0x10  (ctor leaves it)
    cAtomPhysics *object;      // +0x14  the subject the camera is bound to (ObjectPath/DoFirstPersonView basis)
    int    mode;               // +0x18  ctor 10; 8 = first-person latch (UpdateShotObjectStatic)
    Vector objPos;             // +0x1c
    Vector objDir;             // +0x28
    cAtomPhysics *target;      // +0x34  the subject being filmed
    float  f38;                // +0x38  ctor 16.0f
    Vector targetOffset;       // +0x3c  local to the target, rotated into the aim point
    cCinematicSpline *cameraSpline;   // +0x48  path the camera rides (PathObject / PathPath)
    cCinematicSpline *targetSpline;   // +0x4c  path the look-at point rides (FixedPath / ObjectPath / PathPath)
    cCinematicCamera *camera;         // +0x50  the placed cinematic camera
    // 03.12.2026: the record is 0x5c, not 0x54 -- cCinematicDirector::SetViewportShot copies 0x17 dwords and
    // cCinematicOperator::m_ClearShot is 23 dwords. The two trailing floats were modelled as the operator's
    // m_length/m_endTime (+0x70/+0x74 = +0x1c + 0x54/0x58); cCinematicEvent::Stretch scales the same pair.
    float  length;             // +0x54  first time band / zoom ramp length
    float  endTime;            // +0x58  second time band (ObjectStatic extends it on the first-person latch)
    sCinematicShot();
};

struct cCinematicOperator {
    static const float MIN_ZOOM_FACTOR;       // 0x005324d0  these four: LR2.MAP, unused
    static const float MAX_ZOOM_FACTOR;       // 0x005324d4
    static const float ZOOM_FACTOR_RANGE;     // 0x005324d8
    static const float INV_INTERPOLATE_TIME;  // 0x005324dc
    int      m_viewportState;  // +0x00  cCinematicDirector::Get/SetViewportState (0 = off) [inferred name]; PS2 ctor leaves it
    cCamera *m_camera;         // +0x04  the camera this operator drives
    int      _unk08;           // +0x08  (PS2 ctor 0)
    float    m_fov;            // +0x0c  stored field of view (DefaultZoom; pushed to the camera by the non-zoom updaters)
    // +0x10 -- the smoothed field of view SetZoom maintains and pushes to camera->m_fov. A REAL float member:
    // MSVC stores-and-reloads a float member (`fstp`/`fld`, feeding on the rounded 32-bit value).
    float    zoomFov;          // +0x10
    float    m_targetSize;     // +0x14  GetBoundingRadius(m_shot.target): the size the zoom frames
    float    m_objectDist;     // +0x18  GetBoundingRadius(m_shot.object): camera stand-off in ObjectPath
    sCinematicShot m_shot;     // +0x1c .. +0x77 (length +0x70, endTime +0x74)
    float    m_timer;          // +0x78  shot clock (TimeCondition)
    float    m_invLength;      // +0x7c  1 / m_length
    float    m_invEndTime;     // +0x80  1 / m_endTime (spline parameter = m_invEndTime * m_timer)
    float    m_halfLength;     // +0x84  m_length * 0.5
    float    m_invHalfLength;  // +0x88  1 / m_halfLength
    float    m_timeScale;      // +0x8c  UpdateShot scales dt by it (PS2 ctor 1.0f)
    int      m_cut;            // +0x90  first frame after a cut (InitializeShot 1; TimeCondition clears)
    Vector   m_targetPos;      // +0x94  point CanFilmPosition tests and GetTrackPosition projects
    Vector   m_smoothedTargetPos;  // +0xa0  starts at the target position when the shot is initialized
    Vector   m_aimPoint;       // +0xac  the point every updater aims the camera at
    float    m_targetFollowRate;   // +0xb8  smoothing rate copied from the shot
    int      m_hasTargetOffset;    // +0xbc  set when the shot has a local target offset
    Vector   shotPos;          // +0xc0
    Vector   shotDir;          // +0xcc
    float    field_d8;         // +0xd8
    Vector   m_axisDC;         // +0xdc  ctor (0,0,1) [inferred name]
    Vector   m_axisE8;         // +0xe8  ctor (0,0,1) [inferred name]
    float    pathScaled;       // +0xf4
    float    pathPos;          // +0xf8  track position (GetTrackPosition)
    float    pathLen;          // +0xfc  spline length (GetLength)

    // --- methods (addresses / PS2 twins in the .cpp) ---
    // Empty dtor ICF-folded onto the shared `ret` stub 0x00479030; ~cCinematicDirector destroys the 4
    // operators embedded in cCinematicDirectorImp with it. Declared-only.
    cCinematicOperator();                       // 0x0045c6b0 (PS2 0x0027a110) [declared-only; body not yet reconstructed]
    ~cCinematicOperator();                      // 0x00479030
    int   TimeCondition(float dt);              // 0x0045cad0
    void  InitializeShot();                     // 0x0045ca30
    void  UpdateCamTargetPosition(float dt);    // 0x0045d480 (PS2 0x0027b300)
    void  GetObjectBoundCameraPosition(Vector &out, float dt);   // 0x0045d690 (PS2 0x0027b550, attested)
    void  DoFirstPersonView();                  // 0x0045d920 (PS2 0x0027b7f0, attested)
    int   ObjectStaticRayCast(Vector &camPos);  // 0x0045da90 (PS2 0x0027b9b0, attested)
    void  InitializeCamTargetPosition();        // 0x0045d5c0 (PS2 0x0027b480, attested)
    int   UpdateShot(float dt);                 // 0x0045cab0
    int   UpdateShotNULL(float dt);             // 0x0045d270
    float NoZoom(float dt);                     // 0x0045cbe0
    float DefaultZoom(float dt);                // 0x0045cbf0
    float FixedValueZoom(float dist);           // 0x0045cdb0
    float FixedSizeZoom(float dist);            // 0x0045cd60
    float CustomSizeZoom(float dist);           // 0x0045cd90
    float ZoomInHold(float dist);               // 0x0045cc00
    float ZoomIn(float dist);                   // 0x0045cc50
    float HoldZoomOut(float dist);              // 0x0045cca0
    float ZoomOut(float dist);                  // 0x0045cd10
    void  SetZoom(float dist);                  // 0x0045cb70
    int   UpdateShotFixedStatic(float dt);      // 0x0045cdc0
    int   UpdateShotFixedObject(float dt);      // 0x0045ce20
    int   UpdateShotObjectStatic(float dt);     // 0x0045cf70
    int   UpdateShotObjectObject(float dt);     // 0x0045d0a0
    int   UpdateShotObjectPath(float dt);       // 0x0045d160
    int   UpdateShotFixedPath(float dt);        // 0x0045ced0
    int   UpdateShotPathObject(float dt);       // 0x0045d280
    int   UpdateShotPathPath(float dt);         // 0x0045d3b0
    int   UpdateShotPathStatic(float dt);       // LR2.MAP; empty, no copy of its own on PC; return type [inferred]
    void  InitShotNULL();                       // 0x00479030 (shared empty body)
    void  InitShotObjectObject();               // 0x0045c990
    void  InitShotObjectStatic();               // 0x0045c920
    void  InitShotPathObject();                 // 0x0045c9e0
    float GetBoundingRadius(const cAtomPhysics *p);   // 0x0045d460

    // Class-scope world axes (PS2-attested cCinematicOperator::WORLD_*_VECTOR, PS2 .rodata 0x0038A548..).
    // On PC they are ctor-initialised .bss Vectors, written at load time by CinematicOperator.cpp's
    // initializers 0x0045c5a0 / 0x0045c5d0 / 0x0045c600 (defined there, in that order).
    // private: their place in retail's .bss follows a hash of the decorated names, which holds the access.
private:
    static const Vector WORLD_FORWARD_VECTOR;   // 0x0056fb18  (0, 0, 1)
    static const Vector WORLD_RIGHT_VECTOR;     // 0x0056fa90  (1, 0, 0)
    static const Vector WORLD_UP_VECTOR;        // 0x0056fb28  (0, 1, 0)
public:
    // PS2 `m_ClearShot__18cCinematicOperator` (CinematicOperator.cpp .data, 0x5c): the default-constructed
    // shot every new shot is reset from. Was the repo-local view cCinematicOperatorStatics::m_ClearShot typed as
    // a raw 23-dword blob (ScriptedEvents.h) until 15.12.2026; its PC load-time initializer 0x0045c630 is
    // `mov ecx,0x0056fa28 / jmp sCinematicShot::sCinematicShot` -- i.e. exactly this declaration's definition.
    static const sCinematicShot m_ClearShot;    // 0x0056fa28
    // The camera every object-bound shot falls back to (the InitShot* bodies store it into m_shot.camera).
    static cCinematicCamera *m_pNULLCam;  // 0x0056fa88
};

// Compile-time layout checks (VC6-safe negative-array form).
LR2_CHECK(sizeof(sCinematicShot) == 0x5c);
LR2_CHECK((unsigned)&((cCinematicOperator *)0)->m_shot == 0x1c);
LR2_CHECK((unsigned)&((cCinematicOperator *)0)->m_shot.length == 0x70);
LR2_CHECK((unsigned)&((cCinematicOperator *)0)->m_aimPoint == 0xac);
LR2_CHECK((unsigned)&((cCinematicOperator *)0)->shotPos == 0xc0);
LR2_CHECK((unsigned)&((cCinematicOperator *)0)->pathLen == 0xfc);

// Entry types of the three member-function tables InitFuncs, UpdateFuncs and ZoomFuncs, which are file constants of
// CinematicOperator.cpp (LR2.MAP: local, .rodata).
typedef void  (cCinematicOperator::*InitShotFn)();
typedef int   (cCinematicOperator::*UpdateShotFn)(float);
typedef float (cCinematicOperator::*ZoomFn)(float);

#endif // LR2_CINEMATICOPERATOR_H
