// Camera.cpp — cCamera (game camera, cObject/cMobilePhysics subclass). PS2 twin: Camera.cpp / cCamera (LR2.MAP).
// PC cluster anchored by the class-registration factory: sinit @0x4b9a50 registers "cCamera" (0x54a354) → the
// cRegisterCamera object @0x679e98 (vtable 0x535ff0); its MakeGameObj @0x4b9a70 does `new(0x350)` then calls the
// cCamera ctor @0x4b9e40 (main vtable 0x536050, cMobilePhysics sub-vtable 0x536000 @+0x58). Accessors below are
// map-named against the PS2 cCamera method inventory by exact behavioral fingerprint (HIGH per-method).
//
// Field offsets used: +0x180 = target-object pointer (a cObject-family object; its GetCameraMode is virtual
// at vtable+0x40, same slot cCamera uses).
//
// *** THIS FILE WAS RECONSTRUCTED 2026-08-07 after an unsafe write truncated it to 0 bytes (a non-latin-1
// character in a Python `open(p,'w')` payload: the open truncates, then the encode raises). Lines 1..115 are
// verbatim from a pre-truncation dump; everything below was rebuilt against the surviving goldens in
// src/camera/goldens/ and the evidence preserved in status.json. USE THE Write/Edit TOOLS FOR SOURCE --
// never `io.open(path,'w').write(...)`. ***


#include "FloatToInt.h"
#include "Camera.h"   // cCamera spine (this TU owns the accessor/dtor bodies below)
#include "PortableMaths.h"
#include "Maths.h"    // Vector / Matrix / Quaternion — needed this high up for cCamera::Use's locals and
#include "MathsConstants.h"
                      // for the renderer vtable view's SetViewTransform signature below
#include "TerrainOcclusion.h"  // cOcclusionDeterminer::pOcclusionDeter @0x0067bafc + SetViewpoint (cCamera::Use retargets it)

// The camera's viewport lives in the renderer (gpRenderer): CreateViewport (slot 44) at InitialiseObject,
// SetViewport (45) from SetDimensions, DeleteViewport (47) from ~cCamera -- the PS2-attested cPS2Renderer
// viewport API (the cCamSysMgr/cCamSysMgrAttach views were retired 2026-12-11).
#include <math.h>
#include "Renderer.h"   // cRenderer (SetViewMatrix slot 14, SetProjectionMatrix slot 10) + gpRenderer 0x00549dfc

cCamera *gCurrentCamera = 0;   // 0x00679ef0

// cRenderObject::SetDistanceScalar(float,float) — STATIC on PS2 (the twin passes no `this`), so a free
// function here; that is what emits the OG's bare `call` + `add esp,8`. [declared-only]
extern void SetDistanceScalar(float scalar, float ref);   // 0x004aa3c0

// cCamera::Use()  (OG 0x004ba280, 0xef bytes; PS2 0x00208140, 244B) — make this the current camera and push
// its transform to the renderer. Body-confirmed 1:1 against the twin, which names every callee. Build the
// view matrix from the camera's quaternion (@+0x194) into a LOCAL Matrix, copy the eye position (@+0x188)
// into a LOCAL Vector, and hand both to renderer slot +0x38. Then pick the field of view -- @+0x1a4 when the
// mode field (@+0x314) is set, else @+0x31c -- and push it with four more fields plus the mode itself to
// slot +0x28. Finally, if the "affects world" flag (@+0x1cc) is set, retarget the occlusion determiner (when
// one exists) and set the render distance scalar, using 90.0f in mode 1.
void cCamera::Use()
{
    gCurrentCamera = this;
    SetCameraActive();
    Matrix m;
    m = m_eyeQuat;
    // The OG forms ONE pointer to the eye position and reads y/z through it (`[ecx+4]`, `[ecx+8]`).
    Vector v = m_eyePos;
    gpRenderer->SetViewMatrix(&m, &v);                 // slot 14
    // Written mode-FIRST so the non-zero case is the FALLTHROUGH, as the OG has it (`test/jz` to the
    // zero case) — the common-branch-fallthrough lever.
    float fov;
    if (m_projMode != 0)
        fov = m_fov;
    else
        fov = m_altFov;
    gpRenderer->SetProjectionMatrix(fov, m_proj1d0, m_proj1d4, m_viewDist, _unk1ac, m_projMode);   // slot 10
    if (m_affectsWorld != 0) {
        if (cOcclusionDeterminer::pOcclusionDeter != 0)
            cOcclusionDeterminer::pOcclusionDeter->SetViewpoint(*this);
        float s;
        if (m_projMode == 1)
            s = 90.0f;
        else
            s = m_fov;
        SetDistanceScalar(s, 90.0f);   // OG: `push 0x42b40000` -- a constant, not the +0x1a8 field
    }
}

// cCamera::SetCameraActive()  (0x004ba3b0, PS2 0x00208280) -- make this the renderer's camera: work out the two view
// angles from the field of view and the shape of the picture, then the view's side, near and far planes, first in the
// camera's axes and from those in the world's.
void cCamera::SetCameraActive()
{
    m_active = 1;
    int height = m_viewRect.h;
    // On a screen wider than 4:3 the angles are those of a 4:3 screen, and the view then gets wider at both sides.
    // The original kept the angle across and cut off the top and the bottom. The cameras of the menus show
    // what they do on a 4:3 screen; SetDimensions makes their part of the screen narrower.
    const float widening = g_screenSize->Widening();
    const float width = (float)m_viewRect.w / widening;
    if ((float)height >= width && _unk318 != 0) {
        m_proj1d4 = PI * m_fov * (1.0f / 180.0f);
        m_proj1d0 = (float)Atan(width / (float)height * (float)Tan(m_proj1d4 * 0.5f)) * 2.0f;
    } else {
        m_proj1d0 = PI * m_fov * (1.0f / 180.0f);
        m_proj1d4 = (float)Atan((float)height / width * (float)Tan(m_proj1d0 * 0.5f)) * 2.0f;
    }
    if (widening > 1.0f && m_viewer != -1)
        m_proj1d0 = (float)Atan(widening * (float)Tan(m_proj1d0 * 0.5f)) * 2.0f;
    float halfAngleX = m_proj1d0 * 0.5f;
    float halfAngleY = m_proj1d4 * 0.5f;
    gpRenderer->SetCurrentViewport(m_viewport);

    Matrix cameraAxes;
    cameraAxes = m_eyeQuat;
    int i;
    if (m_projMode != 0) {
        m_cameraPlanes.SetNormal(1, Vector((float)Cos(halfAngleX), 0.0f, (float)Sin(halfAngleX)));
        m_cameraPlanes.SetNormal(2, Vector(-(float)Cos(halfAngleX), 0.0f, (float)Sin(halfAngleX)));
        m_cameraPlanes.SetNormal(3, Vector(0.0f, (float)Cos(halfAngleY), (float)Sin(halfAngleY)));
        m_cameraPlanes.SetNormal(4, Vector(0.0f, -(float)Cos(halfAngleY), (float)Sin(halfAngleY)));
        for (i = 1; i < 5; i++)
            m_cameraPlanes.SetPoint(i, Vector(0.0f, 0.0f, 0.0f));
    } else {
        for (i = 1; i < 5; i++) {
            m_cameraPlanes.SetNormal(i, Vector(0.0f, 0.0f, 1.0f));
            m_cameraPlanes.SetPoint(i, Vector(0.0f, 0.0f, m_viewDist));
        }
    }
    m_cameraPlanes.SetNormal(0, Vector(0.0f, 0.0f, 1.0f));
    m_cameraPlanes.SetPoint(0, Vector(0.0f, 0.0f, m_viewDist));
    m_cameraPlanes.SetNormal(5, Vector(0.0f, 0.0f, -1.0f));
    m_cameraPlanes.SetPoint(5, Vector(0.0f, 0.0f, _unk1ac));

    // The far plane is left out of the ones that cull.
    m_cullingPlanes.Transform(m_cameraPlanes, 5, m_eyeQuat, m_eyePos);
}

#include "MobilePhysics.h"   // cMobilePhysics spine -- this TU owns the accessor bodies below

// cRegisterCamera::cRegisterCamera()  (OG 0x004b9a50, 0x1a bytes) -- the 0x1a registration idiom for "cCamera".
inline cRegisterCamera::cRegisterCamera()
    : cClassRegistration("cCamera")
{
}

cRegisterCamera RegisterCamera;   // 0x00679e98

// The physics record every camera starts with.
static sInitMobilePhysics CamPhysInit(   // 0x00679eb8
    sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
    1.0f, MatDiag(1.0f, 1.0f, 1.0f));

// Constants read from the original: -4.0f/1.5f and -7.0f/2.5f. The getters for the modes and interpolants are inlines in Camera.h.
void cCamera::GetPoleParams(float &pole, float &height)        { pole = -4.0f; height = 1.5f; }
void cCamera::GetBackAndAboveParams(float &back, float &above) { back = -7.0f; above = 2.5f; }

// The one-line virtuals of cMobilePhysics (0x0042f190..0x0042f350, 0x00496120) are header inlines in include/MobilePhysics.h;
// this file emits copies of them through the cMobilePhysics vtable.

// cCamera::cCamera(sInitCamera*)  (OG 0x004b9e40, 0x2bd bytes; PS2 0x00207a90) -- place the camera where the record
// says and give it the default view.
cCamera::cCamera(sInitCamera *init)
    : cObject(3, &init->object, this), cMobilePhysics(this, &CamPhysInit), m_target(0), m_eyePos(init->pos),
      m_eyeQuat(init->quat), m_viewRect(-1, -1, -1, -1), m_viewer(0), m_affectsWorld(1), _unk318(1), _unk34c(0)
{
    m_fov = 90.0f;
    m_viewDist = 0.1f;
    _unk1ac = 8192.0f;
    m_viewRect = init->rect;
    cMobilePhysics::SetPosition(init->pos);
    cMobilePhysics::SetOrientation(init->quat);
    cMobilePhysics::StoreOldPQ();
    m_active = 1;
    m_projMode = (int)init->b7;
    m_altFov = init->f64;
    m_eyeOffset = Vector(0.0f, 0.0f, 0.0f);
    m_hostOffset = Vector(0.0f, 0.0f, 0.0f);
    m_flySpeed = 0.0f;
    m_flyAngles = Vector(0.0f, -1.0f, 0.0f);
}

// cCamera::GetZOrder(const Vector *v)  (OG 0x004ba370, 0x3a bytes) -- painter's-order depth key: the
// vector from the camera's eye to `v`, projected onto the camera's forward axis (+0x308..+0x310, the
// third matrix column StoreSubFrameState writes). The eye comes from the SECONDARY base's virtual
// GetPosition (`mov eax,[esi+0x58]; lea ecx,[esi+0x58]; call [eax+0x14]`). Terms are emitted z, y, x
// with two `faddp`s, so they are written in that order here.
float cCamera::GetZOrder(const Vector *v)
{
    const Vector *eye = GetPosition();
    return (v->z - eye->z) * m_forward.z
         + (v->y - eye->y) * m_forward.y
         + (v->x - eye->x) * m_forward.x;
}

// --- the mode-dispatch views -------------------------------------------------------------------
// The per-mode handlers the switch dispatches to. ALL FIVE ARE NOW NAMED (2026-08-07) -- see Camera.h and
// status.json: case 3 is cCamera::FlyCamera, and the other four are the four Camera.cpp methods taking
// cAtomPhysics*, pinned by arity plus the adjacent Get*Params getters. [declared-only; masked relocs]
// These four handlers are cCamera OWN METHODS, all four oracle-attested (LR2.MAP: 
// LookFromObjectCentre 002089F0, CameraOnPole 00208B70, CameraBackAbove 00208D20,
// PointAtObjectFromHost 00209210). They are declared on cCamera in Camera.h, so UpdatePhysics calls
// them directly -- no invented-view alias class (the old cCamModeHandlers view made even the already
// implemented LookFromObjectCentre an unresolved external).

// cCamera::UpdatePhysics()  (OG 0x004ba930; CODE size 0x9d, then a 0x14-byte jump table at 0x004ba9d0)
// -- vtable slot 8 / secondary slot 11 (its @88@ thunk 0x004bb190 jumps here).
// Ask the current target object whether it wants to drive the camera itself (slot 17); if it does, return
// the mode it wrote. Otherwise dispatch on the camera's own target mode to a per-mode handler.
// CASE ORDER IS LOAD-BEARING: the jump table at 0x004ba9d0 lists case0 -> 0x004ba982, case1 -> 0x004ba98e,
// case2 -> 0x004ba9a5, case3 -> 0x004ba99a, case4 -> 0x004ba9b1 -- i.e. case 3's block is emitted BEFORE
// case 2's. The cases are written here in emitted-block order (0, 1, 3, 2, 4) so MSVC lays them out the
// same way; sorting them numerically would swap two blocks.
int cCamera::UpdatePhysics()
{
    cObject *target = m_target;
    if (target == 0)
        return 0;

    int mode = 0;
    if (target->SpecialCameraControl(this, mode) != 0)
        return mode;

    cAtomPhysics *ctx = m_target->m_physics;
    if (ctx == 0)
        return 0;

    switch (GetTargetCameraMode()) {
    case 0:  return LookFromObjectCentre(ctx);
    case 1:  return CameraOnPole(ctx);
    case 3:  return FlyCamera();
    case 2:  return CameraBackAbove(ctx);
    case 4:  {
        cAtomPhysics *aux = m_host->m_physics;
        return PointAtObjectFromHost(aux, ctx);
    }
    }
    return 0;
}

// cCamera::SetDimensions(cRect r)  (OG 0x004ba810, 0x57 bytes; PS2 SetDimensions__7cCameraF5cRect
// 0x002086E0). The rect is taken BY VALUE -- LR2.MAP mangles the parameter `5cRect`, the terminator is
// `ret 16` (four dwords), and the PC body copies those four dwords straight into the outgoing arg area.
// Hand it to renderer slot +0xb4 together with the camera's viewport record (+0x1c4), then store the
// rect at +0x1b0.
void cCamera::SetDimensions(cRect r)
{
    m_viewRect = r;
    if (m_viewer == -1) {       // port: on a screen wider than 4:3 the menus are in its middle
        float widening = g_screenSize->Widening(), middle = (float)g_screenSize->w * 0.5f;
        if (widening > 1.0f) {
            r.x = FloatToInt(middle + ((float)r.x - middle) / widening);
            r.w = FloatToInt((float)r.w / widening);
        }
    }
    gpRenderer->SetViewport(m_viewport, r);
}

// cCamera::StoreSubFrameState(const Vector &pos, const Quaternion &quat)  (OG 0x004ba870, 0xb7 bytes; PS2
// 0x00208760) -- keep this frame's eye position (plus the camera's eye offset), eye orientation and view direction.
void cCamera::StoreSubFrameState(const Vector &position, const Quaternion &orientation)
{
    Vector p = position;
    p += m_eyeOffset;

    Matrix m;
    m = orientation;
    m_eyeQuat = orientation;
    m_eyePos = p;
    m_forward.Set(m.m[2], m.m[5], m.m[8]);
}

// cCamera::StoreCamVel()  (OG 0x004ba9f0, 0x9a bytes; PS2 StoreCamVel__7cCameraFv 0x00208980)
// NAME INFERRED BY ELIMINATION: LR2.MAP attests cCamera::StoreCamVel() in Camera.cpp and it is the only
// cCamera function in this size class left unaccounted for; corroborated by StoreSubFrameState above,
// which stores the "old" position this differences against. A countdown at +0x348 suppresses the
// calculation and decrements instead -- what you want for the first frames after a camera cut.
void cCamera::StoreCamVel()
{
    if (m_velSuppress != 0) {
        m_velSuppress = m_velSuppress - 1;
        return;
    }
    Vector d = pos;
    d -= m_oldPos;
    d *= 1.0f / cMobilePhysics::DeltaTime;
    m_vel = d;
}

// cCamera::LookFromObjectCentre(cAtomPhysics *phys)  (OG 0x004baa90, 0xa6 bytes; PS2 0x002089F0)
//   Camera-mode handler for CASE 0 of the switch in UpdatePhysics above.
// SIZE 0xa6, not the 182-byte address gap: SIX bytes of leading `90` padding and TEN trailing.
// *** THE ARM STRUCTURE WAS MIS-READ ONCE: the `eb 22` ending the first arm does NOT jump to the
// epilogue; it lands at 0x004bab09 = `mov eax,[esi+0x58]`, the head of a SHARED TAIL. Both arms fill the
// SAME 16-byte Quaternion local and the tail consumes it. Reading it as jump-to-exit made the
// interpolated result look computed-then-discarded -- the kind of "the OG does something senseless"
// conclusion that should send you back to the bytes. ***
// Slots 5/7/8/9 on the +0x58 secondary base are already named in MobilePhysics.h; slots 22..24 are cCamera's
// own virtuals (Camera.h). Non-null is the FALL-THROUGH because the OG's
// `test edi,edi` / `jz` sends the NULL case to the branch target.
int cCamera::LookFromObjectCentre(cAtomPhysics *phys)
{
    // NO local for `this + 0x58`. The OG keeps only THREE registers live (esi = this, ebx = phys,
    // edi = the slot-23 result) and re-derives the secondary base each time it needs it -- `lea
    // ecx,[esi+0x58]` for the getter and `add esi,0x58` for the two setters at the tail. Holding it in
    // a local costs a fourth register and MSVC emits an extra `push ebp`.
    Quaternion q;
    Quaternion *req = GetRequiredQuat();
    if (req != 0) {
        q = *GetQuaternion();
        q.LinearInterpolatation(*req, q, GetTargetInterpolant());
    } else {
        q = *((cMobilePhysics *)phys)->GetQuaternion();
    }

    SetOrientation(q);
    SetPosition(*((cMobilePhysics *)phys)->GetPosition());
    // Returns 1, NOT 16. The tail is `b8 01 00 00 00` = `mov eax,1`; an earlier hand-decode read those
    // bytes as 0x10 and wrote 16. The matcher caught it as a single clean LOGIC diff at 98.4 percent.
    return 1;
}

// cCamera::CameraOnPole(cAtomPhysics*)  (OG 0x004bab60, 0xf1 bytes; PS2 0x00208b70, mode 1) -- sit on a pole
// fixed to the target: its forward axis (rotation column 2) times the pole length plus its up axis (column 1)
// times the pole height, from the target's position; face the target's way.
int cCamera::CameraOnPole(cAtomPhysics *phys)
{
    const Matrix *rot = phys->GetRotationMat();
    Vector forward(rot->m[2], rot->m[5], rot->m[8]);
    Vector up(rot->m[1], rot->m[4], rot->m[7]);
    float pole, height;
    GetPoleParams(pole, height);
    Vector position;
    position.x = forward.x * pole;
    position.y = forward.y * pole;
    position.z = forward.z * pole;
    position.x += up.x * height;
    position.y += up.y * height;
    position.z += up.z * height;
    position += *phys->GetPosition();
    SetPosition(position);
    SetOrientation(*phys->GetQuaternion());
    return 1;
}

// cCamera::CameraBackAbove(cAtomPhysics*)  (OG 0x004bac80, 0x153 bytes; PS2 0x00208d20, mode 2) -- sit `back`
// along the target's forward axis and `above` straight up from it, then look at a point 0.8 above the target.
int cCamera::CameraBackAbove(cAtomPhysics *phys)
{
    const Matrix *rot = phys->GetRotationMat();
    Vector forward(rot->m[2], rot->m[5], rot->m[8]);
    float back, above;
    GetBackAndAboveParams(back, above);
    Vector up(0.0f, 1.0f, 0.0f);
    Vector position;
    position.x = forward.x * back;
    position.y = forward.y * back;
    position.z = forward.z * back;
    position.x += up.x * above;
    position.y += up.y * above;
    position.z += up.z * above;
    position += *phys->GetPosition();
    SetPosition(position);
    Vector target = *phys->GetPosition();
    target.y += 0.8f;
    Quaternion q = *GetQuaternion();
    q.CreateLineOfSightOri(target, *GetPosition(), Vector(0.0f, 1.0f, 0.0f), 0);
    SetOrientation(q);
    return 1;
}

// cCamera::PointAtObjectFromHost(cAtomPhysics*, cAtomPhysics*)  (OG 0x004baf90, 0x183 bytes; PS2 0x00209210,
// mode 4) -- sit at the host (offset by m_hostOffset in the host's axes unless the host is this camera) and turn
// towards the object, at the required interpolant.
int cCamera::PointAtObjectFromHost(cAtomPhysics *host, cAtomPhysics *object)
{
    Vector position = *host->GetPosition();
    m_host->m_physics->GetPosition();   // result unused, as in the OG
    if (host != this) {
        Vector offset = m_hostOffset;
        Matrix rotation;
        rotation = *host->GetQuaternion();
        offset *= rotation;
        position += offset;
    }
    SetPosition(position);
    Vector target = *object->GetPosition();
    Quaternion from = *GetQuaternion();
    Quaternion to = *GetQuaternion();
    from.CreateLineOfSightOri(target, position, Vector(0.0f, 1.0f, 0.0f), 0);
    float t = GetRequiredQuatInterpolant();
    from.LinearInterpolatation(from, to, t);
    SetOrientation(from);
    return 1;
}

// cCamera::FlyCamera()  (OG 0x004bade0, 0x1a9 bytes; PS2 FlyCamera__7cCameraFv 0x00208f30, mode 3) -- free-fly
// debug camera driven by this object's own controller: button bits 0/1 move along the forward axis with a
// ramping speed, the two analog axes turn the stored rotation angles. Shape from the PS2 twin.
#include "ControlInterface.h"   // g_controlInterface->ReadController
#include "ControlData.h"        // cControlData (4-byte raw controller frame)
int cCamera::FlyCamera()
{
    cControlData data;
    g_controlInterface->ReadController(this, &data, 0, 0);
    float yaw = data.GetAxis(0) * (1.0f / 64.0f);
    float pitch = data.GetAxis(1) * (1.0f / 64.0f);
    int forwardHeld = data.GetDrivingButton(DRIVE_ACCELERATE);
    int backHeld = data.GetDrivingButton(DRIVE_BRAKE);
    const Matrix *rot = GetRotationMat();
    Vector forward;
    rot->GetColumn(2, forward);
    float speed = 0.0f;
    if (forwardHeld)
        speed = 1.0f;
    if (backHeld)
        speed -= 1.0f;
    if (speed != 0.0f)
        m_flySpeed += 0.002f;
    else
        m_flySpeed = 0.0f;
    speed *= m_flySpeed;
    Vector position = *GetPosition();
    position.AddScaled(speed, forward);
    SetPosition(position);
    m_flyAngles.y -= yaw;
    m_flyAngles.x += pitch;
    Matrix m;
    m.RotAnglesToMatrix(m_flyAngles);
    Matrix t;
    t.Transpose(m);
    Quaternion q;
    q = t;
    SetOrientation(q);
    return 1;
}

// cCamera::~cCamera()  (OG 0x004ba160, 0x59 bytes) -- and, from this ONE definition, three more banked
// symbols: the scalar deleting destructor ??_G 0x004ba140, the `@88@` dtor adjustor thunk 0x004bb1a0 and
// (via the virtual UpdatePhysics above) 0x004bb190. Only the two statements below are source; MSVC emits
// the rest by itself -- both vptr stores at the top (`mov [esi],<vt>` / `mov [edi],<vt58>` with
// edi = this+0x58), the base-secondary-vtable restore through the `neg eax; sbb eax,eax; and eax,edi`
// null-guard idiom, and the base destructor call. Do NOT hand-write any of those.
// The flag test is `test byte ptr [esi+8],1` / `jne` -- it SKIPS the detach when bit 0 is SET, so the
// source condition is `== 0`.
cCamera::~cCamera()
{
    if (!m_State.active)
        gpRenderer->DeleteViewport(m_viewport);
    if (gCurrentCamera == this)
        gCurrentCamera = 0;
}

// cCamera::InitialiseObject()  (OG 0x004ba1c0, 0xa3 bytes) -- vtable slot 4.
// Unless the "no viewport" flag is set (`test dword ptr [esi+8],0x00800000`), default the camera's rect
// to the full screen when its width (+0x1b8) is still zero, then hand that rect BY VALUE to renderer
// slot +0xb0 (AttachCamera) and keep the record it returns at +0x1c4 -- exactly the record ~cCamera
// later passes to DeleteViewport at slot +0xbc. Then run the base initialiser and, if +0x1c0 is set, make
// this camera current.
// Both call targets were resolved from the OG, not assumed: the unconditional one at 0x004ba23f goes to
// 0x004A2F10 = cObject::InitialiseObject (the BASE call), and the conditional one at 0x004ba25a goes to
// 0x004BA3B0 = cCamera::SetCameraActive. The global 0x0065307c is g_screenSize, already in Camera.h.
// NAMED LOCAL for +0x1c0: the OG loads it into eax BEFORE zeroing +0x348 and only then tests it.
void cCamera::InitialiseObject()
{
    if (!m_State.flag23) {
        if (m_viewRect.w == 0) {
            m_viewRect.y = 0;
            m_viewRect.x = 0;
            m_viewRect.w = g_screenSize->w;
            m_viewRect.h = g_screenSize->h;
        }
        m_viewport = gpRenderer->CreateViewport(m_viewRect);
    }
    cObject::InitialiseObject();
    int active = m_active;
    m_velSuppress = 0;
    if (active != 0)
        SetCameraActive();
}

// cCamera::ShutDownObject()  (vtable slot 7, folded at 0x004ba270)
void cCamera::ShutDownObject()
{
    cObject::ShutDownObject();
}

// cRenderObject's vtable slot 1 is the actual draw. cRenderObject declares no virtuals (adding one
// would change its layout for every owner), so the dispatch goes through a .cpp-local placeholder view.

// cCamera::PointAtThereFromHere(const Vector&, const Vector&, const Vector&)  (OG 0x004bb120, 0x66 bytes,
// ret 0xc; PS2 0x00209450) -- the camera's position is set to `from`, its current quaternion is copied,
// the copy is re-aimed with CreateLineOfSightOri (look = at, eye = from, up = up, axis 0), and the result
// becomes the new orientation. Returns 1 (mov eax,1 / ret 0xc in the OG; PS2 twin addiu v0,zero,1).
int cCamera::PointAtThereFromHere(const Vector &from, const Vector &at, const Vector &up)
{
    SetPosition(from);
    Quaternion q = *GetQuaternion();
    q.CreateLineOfSightOri(at, from, up, 0);
    SetOrientation(q);
    return 1;
}

#include "Application.h"   // cApplication::GetApp / IsEditor (slot 5)

// cRegisterCamera::MakeGameObj(int,void*)  (OG 0x004b9a70, 0x6d bytes; PS2 0x00209730) -- outside the editor
// only the FIRST camera record is built, with its view rect zeroed and bits 0-4 of +0x60 cleared; later
// records are refused. The once-flag (0x00679ef4) is unnamed in LR2.MAP: a function-local static here.
void *cRegisterCamera::MakeGameObj(int /*version*/, void *initData)
{
    sInitCamera *init = (sInitCamera *)initData;
    if (!cApplication::GetApp()->IsEditor()) {
        static int s_cameraMade;
        if (s_cameraMade)
            return 0;
        s_cameraMade = 1;
        init->rect = cRect(0, 0, 0, 0);
        init->b0_2 = 0;
        init->b3 = 0;
        init->b4 = 0;
    }
    return new cCamera(init);
}

// cRegisterCamera::ConvertInitDataToNewFormat(void*,unsigned int&,int,unsigned int)  (OG 0x004b9ae0, 0x256;
// PS2 0x00209810) -- version-0 records named "Camera" / "Camera (N)" are renamed to "Camera N"; a record
// already carrying a new-style name converts as-is, anything else is refused.
#include <string.h>          // strcmp (VC6 /O2 expands it inline)
#include "InitCObject.h"     // sInitCObject::name (String24)
int cRegisterCamera::ConvertInitDataToNewFormat(void *data, unsigned int &, int version, unsigned int)
{
    if (version != 0)
        return 0;
    sInitCObject *init = (sInitCObject *)data;
    if (strcmp(init->name.d, "Camera") == 0) {
        init->name = String24("Camera 1");
        return 1;
    } else if (strcmp(init->name.d, "Camera (2)") == 0) {
        init->name = String24("Camera 2");
        return 1;
    } else if (strcmp(init->name.d, "Camera (3)") == 0) {
        init->name = String24("Camera 3");
        return 1;
    } else if (strcmp(init->name.d, "Camera (4)") == 0) {
        init->name = String24("Camera 4");
        return 1;
    } else if (strcmp(init->name.d, "Camera 1") == 0)
        return 1;
    else if (strcmp(init->name.d, "Camera 2") == 0)
        return 1;
    else if (strcmp(init->name.d, "Camera 3") == 0)
        return 1;
    else if (strcmp(init->name.d, "Camera 4") == 0)
        return 1;
    return 0;
}
