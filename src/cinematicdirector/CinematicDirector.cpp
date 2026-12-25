// CinematicDirector.cpp — cCinematicDirector (cinematic-camera/shot director singleton) — PC reconstruction.
// PS2 oracle: CinematicDirector.cpp. See include/CinematicDirector.h for layout/anchors. Backend base.

#include "CinematicDirectorImp.h"   // cCinematicDirector + its 0xc20 imp block @+0x58
#include "MathsConstants.h"

int g_cinematicZoomTable[9] = {   // 0x00543610
    7, 7, 7,
    7, 7, 7,
    7, 7, 7,
};
cCinematicGameInterface *g_dirShotPool;   // 0x0056fb34

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new
void operator delete(void *p);                                 // 0x004a41b0
cCinematicDirector *cCinematicDirector::m_pInstance;                       // 0x0056f988

// The director's cObject init block: PS2 LR2.MAP:23844 names it `init` (.bss, 0x34, CinematicDirector.cpp);
// PC 0x0056f950, built at load time by the dynamic initializer 0x0045b8c0 (thunk 0x0045b8b0): control 10,
// name "NoName", owner "". The right-to-left argument order is why "" (owner) is constructed first.
static sInitCObject init(10, String24("NoName"), String24(""));

// cCinematicDirector::cCinematicDirector()  (OG 0x0045b920, 0x8b; inlined into Instance on PS2) -- cObject
// base with eObjType(9) and the file-static init block, then allocate the 0xc20 imp block (its implicit
// ctor builds the 4 viewport operators and 16 shot records) and clear its shot pool and camera count.
cCinematicDirector::cCinematicDirector() : cObject(9, &init, 0)
{
    m_imp = new cCinematicDirectorImp;
    m_imp->m_gameInterface = 0;
    m_imp->m_numCameras = 0;
}


// cCinematicDirector::~cCinematicDirector()  (OG 0x0045b9d0, 0x44 bytes) — restore the vtable, and if the
// imp block exists: destroy its 4 viewport operators (backward, element dtor = the ICF-folded empty stub),
// free it, then chain the cObject base dtor. The vtable restore is compiler-emitted (real cObject subclass).
// Kept out-of-line so the compiler-generated ??_G (0x45b9b0; vtable emitted by Instance) CALLs it.
cCinematicDirector::~cCinematicDirector()
{
    delete m_imp;
}

// cCinematicDirector::ShutDownObject()  (OG 0x0045bb20, 0x37 bytes; PS2 0x00278f30, vtable slot 7) — run the
// cObject base teardown, then tear down the shot pool held by the imp block: shut it down (vtable slot 2),
// delete it (virtual dtor, slot 0, null-checked) and null the pointer.
void cCinematicDirector::ShutDownObject()
{
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
    m_imp->m_gameInterface->ShutdownGameInterface();
    delete m_imp->m_gameInterface;
    m_imp->m_gameInterface = 0;
}

// cCinematicDirector::Instance()  (OG 0x0045ba20, 0x45 bytes) — Meyers singleton: on first call, allocate
// (0x5c) + construct the director, then virtually InitialiseObject() it and set the "created" flag @+8.
cCinematicDirector *cCinematicDirector::Instance()
{
    if (m_pInstance == 0) {
        cCinematicDirector *d = new cCinematicDirector();
        m_pInstance = d;
        d->InitialiseObject();                                   // vtable slot 4
        m_pInstance->m_State.SetFlag22(1);
    }
    return m_pInstance;
}

// cCinematicDirector::Delete()  (OG 0x0045ba70, 0x2b bytes) — tear the singleton down: ShutDownObject()
// (slot 7), then the scalar-deleting dtor (slot 0, flag 1 = free), then null the global.
void cCinematicDirector::Delete()
{
    if (m_pInstance != 0) {
        m_pInstance->ShutDownObject();                   // vtable slot 7
        delete m_pInstance;                              // vtable slot 0 (??_G), null-checked
        m_pInstance = 0;
    }
}

#include <string.h>
#pragma intrinsic(memcpy)
// The 23-dword default-shot template at 0x0056fa28 is the SAME object ScriptedEvents.h types as
// `cCinematicOperator::m_ClearShot` (attested) (0x17 == 23 == the "Blk23" in that name). This TU used to declare
// it locally as `const int g_viewportShotTemplate[0x17]`, which -- different name AND different type,
// including the const -- made it a second symbol. Collapsed onto the header canonical 2026-07-30.
#include "ScriptedEvents.h"
#include "CinematicDirector.h"
#include "CinematicOperator.h"   // cCinematicOperator::m_ClearShot @0x0056fa28 (sCinematicShot)


// cCinematicDirector::SetViewportState(int viewport, int state)  (OG 0x0045bc10, 0x84 bytes) — set the
// viewport's state field (+4). On change: state 0 clears the render flag on the bound object and pushes the
// stored range to it; a non-zero state resets the range to 100.0, sets the flag, and re-seeds the shot slot
// from the default template.
void cCinematicDirector::SetViewportState(int viewport, int state)
{
    cCinematicOperator *p = &m_imp->m_viewports[viewport];
    if (p->m_viewportState != state) {
        p->m_viewportState = state;
        if (state == 0) {
            p->m_camera->m_State.SetSleepingUpdate(0);
            float fov = p->m_fov;
            p->m_camera->m_fov = fov;
            return;
        }
        p->m_fov = 100.0f;
        p->m_camera->m_State.SetSleepingUpdate(1);
        p->m_shot = cCinematicOperator::m_ClearShot;
        p->m_shot.type = 0;
        p->m_cut = 1;
    }
}

// cCinematicDirector::InitialiseObject()  (OG 0x0045baa0, 0x74 bytes; vtable slot 4) — on first init (flag
// @+8 bit 0x800000 clear): make the 8-byte shot-pool object (stored at sub->0), tick it once (vtable slot 1) and
// cache it @0x56fb34; then always run the cObject base init, init the sub-object (0x45bb90), and point each of
// the 16 record-pointer slots (@sub+0xbd0, stride 4) at its record (@sub+0x610, stride 0x5c). sub = *(this+0x58),
// re-read fresh for every access (matching the OG's reloads, including inside the fill loop).
// The old "register-role floor" here was an artifact of the raw int-offset loop; the plain indexed fill
// on the modelled imp block is byte-identical (03.12.2026).
void cCinematicDirector::InitialiseObject()
{
    if (!m_State.flag23) {
        m_imp->m_gameInterface = new cCinematicGameInterfaceLR2;
        m_imp->m_gameInterface->InitGameInterface();      // slot 1
        g_dirShotPool = m_imp->m_gameInterface;
    }
    cObject::InitialiseObject();                    // cObject::InitialiseObject 0x004a2f10 (real base init)
    m_imp->InitOperators();
    for (int i = 0; i < 16; i++)
        m_imp->m_shotPtrs[i] = &m_imp->m_shots[i];
}

// cCinematicDirectorImp::InitOperators()  (OG 0x0045bb90, 0x7d; PS2 0x00279030) -- ask the game interface
// how many viewports there are, then give each viewport operator its camera, a cleared shot and state 0.
// PS2 shape: one operator pointer walked by +1, the count re-read every pass.
void cCinematicDirectorImp::InitOperators()
{
    m_numViewports = m_gameInterface->GetNumViewports();
    cCinematicOperator *op = m_viewports;
    for (int i = 0; i < m_numViewports; i++, op++) {
        op->m_camera = m_gameInterface->GetViewportCamera(i);
        op->m_shot = cCinematicOperator::m_ClearShot;
        op->m_viewportState = 0;
    }
}

// cCinematicDirector::SetViewportShot(int shot, sCinematicShot*)  (OG 0x0045bcc0, 0x2f bytes) — install a shot
// descriptor into a viewport record: copy the 23-dword (0x5c) shot blob into the record's shot area (@rec+0x20),
// then reconfigure the record inner (@rec+4, method 0x45ca30). Records are stride 0x100 in the sub-object @+0x58,
// re-read fresh for each access (matching the OG's reload of this->+0x58 after the rep-movsd).
void cCinematicDirector::SetViewportShot(int shot, void *shotData)
{
    memcpy(&m_imp->m_viewports[shot].m_shot, shotData, 0x17 * 4);
    m_imp->m_viewports[shot].InitializeShot();
}

// cCinematicDirector::GetViewportState(int viewport) const  (OG 0x0045c210, 0x11; PS2 0x279d50) — read the
// viewport's state field (+4); viewport records are stride 0x100 in the sub-object @+0x58.
int cCinematicDirector::GetViewportState(int viewport) const
{
    return m_imp->m_viewports[viewport].m_viewportState;
}

// cCinematicDirector::SetViewportReplaySpeed(int, float)  (OG 0x0045bca0, 0x15 bytes) — store the replay
// speed into viewport[viewport]'s +0x90 slot (viewport records are stride 0x100 in the sub-object @+0x58).
void cCinematicDirector::SetViewportReplaySpeed(int viewport, float speed)
{
    m_imp->m_viewports[viewport].m_timeScale = speed;
}

// cCinematicDirector::RegisterCamera(cCinematicCamera*)  (OG 0x0045bb60, 0x27 bytes) — append the camera to
// the sub-object's bounded camera array (base @+0x408, count @+0x508, max 0x40); store then bump the count
// (PC order — the reverse of the PS2 build's increment-first).
void cCinematicDirector::RegisterCamera(cCinematicCamera *cam)
{
    cCinematicDirectorImp *imp = m_imp;
    int count = imp->m_numCameras;
    if (count < 0x40) {
        imp->m_cameras[count] = cam;
        ++m_imp->m_numCameras;
    }
}

// cCinematicDirectorImp::SetShotParameters(sCinematicShot*)  (OG 0x0045c160, 0x6d bytes; PS2 0x00279c20) — set
// up a pending shot: if its camera (@+0x50) has a spline, latch the spline (@+0x48), mark the shot spline-driven
// (type 8, param 1); otherwise mark it manual (type 2) and, if no param was set, seed it from the default-zoom
// table (indexed by this->+0xc18/+0xc1c). A type-8 shot just re-asserts param 1.
void cCinematicDirectorImp::SetShotParameters(sCinematicShot *shot)
{
    switch (shot->type) {
    case 0: {
        int spline = shot->camera->GetSpline();
        if (spline != 0) {
            shot->cameraSpline = (cCinematicSpline *)spline;
            shot->type = 8;
            shot->zoomType = 1;
            return;
        }
        shot->type = 2;
        if (shot->zoomType == 0)
            shot->zoomType = g_cinematicZoomTable[m_zoomRow * 3 + m_zoomCol];
        break;
    }
    case 8:
        shot->zoomType = 1;
        break;
    }
}

// cCinematicCamera::GetSpline() (OG 0x0045b5c0) lives in src/camera/CinematicCamera.cpp.

// cCinematicDirectorImp::SelectObjectBoundShot(int)  (OG 0x0045c100, 0x5d; PS2
// SelectObjectBoundShot__21cCinematicDirectorImpFi 0x279aa0) -- body-confirmed.
// Switch one viewport (0x100-stride slots) to the object-bound shot type. If it is not already type 4,
// reset the whole 23-dword shot record from cCinematicOperator::m_ClearShot, re-seed +0x34 from the
// director's current default (*(this+0xbd0) + 0x34), then stamp the type (4), the enable flag (1), the
// blend time (1.5f) and the duration (FLT_MAX), and run the operator's shot setup.
void cCinematicDirectorImp::SelectObjectBoundShot(int viewport)
{
    sCinematicShot *shot = &m_viewports[viewport].m_shot;
    if (shot->type != 4) {
        *shot = cCinematicOperator::m_ClearShot;
        shot->object = m_shotPtrs[0]->target;
        shot->type = 4;
        shot->zoomType = 1;
        shot->length = 1.5f;
        shot->endTime = 3.402823466e+38f;   // FLT_MAX
        m_viewports[viewport].InitializeShot();
    }
}

// cCinematicDirector::UpdateObject(float)  (OG 0x0045bcf0, 0xaa bytes; PS2 0x279480, vtable slot 6) -- tick
// every viewport record in the owned sub-object's stride-0x100 array (count @sub+0x404) and report whether
// any of them was live this frame.
//
// SIZE 0xaa RE-DERIVED AND CONFIRMED CORRECT: the LAST `ret 4` is at 0x0045bd97 and ends at 0x0045bd99
// (there are TWO exits -- the early one at 0x0045bd8e pops EBP, the guarded one does not), six `90` bytes,
// next function at the 16-byte-aligned 0x0045bda0.
//
// TWO SWITCHES, BOTH FROM `dec/jz` CHAINS. The outer one on the record type is `dec edx / jz` twice, and the
// inner one on UpdateShot's return is the same -- with a FALL-THROUGH from case 1 into case 2, which is why
// the OG has a single SelectShot call reached from both arms rather than two copies. Writing it as
// `if (r == 1 || r == 2)` would emit the call twice.
//
// `sub` IS RE-READ EVERY TIME, never hoisted: the OG reloads [esi+0x58] for the bound test, for each record
// access, for the +0xc14 writes and for the SelectShot receiver. The loop bound at sub+0x404 is likewise
// re-read each iteration.
int cCinematicDirector::UpdateObject(float dt)
{
    int result = 0;
    for (int i = 0; i < m_imp->m_numViewports; i++) {
        switch (m_imp->m_viewports[i].m_viewportState) {
        case 1:
            m_imp->m_shotAdvanced = 0;
            result = 1;
            switch (m_imp->m_viewports[i].UpdateShot(dt)) {
            case 1:
                m_imp->m_shotAdvanced = 1;
                /* fall through */
            case 2:
                m_imp->SelectShot(i);
                break;
            }
            break;
        case 2:
            result = 1;
            m_imp->m_viewports[i].UpdateShot(dt);
            break;
        }
    }
    return result;
}

// cCinematicDirectorImp::RangeForDistanceSquared(float)  (OG 0x0045c1d0, 0x40; PS2 0x00279ce0) -- bucket a
// squared camera distance against fractions of cCinematicCamera::MAX_DISTANCE_TO_CAMERA: 0 near, 1 mid, 2 far.
// Early returns (weak lever, journaled): the PS2 decompile's ret-variable form compiles to a dead mov ecx,2.
int cCinematicDirectorImp::RangeForDistanceSquared(float distSq)
{
    if (distSq < cCinematicCamera::MAX_DISTANCE_TO_CAMERA * 0.6f)
        return 0;
    if (distSq < cCinematicCamera::MAX_DISTANCE_TO_CAMERA * 0.85f)
        return 1;
    return 2;
}

// cCinematicDirectorImp::FindCameraForShot(sCinematicShot *)  (OG 0x0045bdd0, 0x1d2 bytes; PS2 0x00279590) -- the camera
// nearest to the shot's target of those that can film it, now and one and a half seconds on. The two distances choose the
// default zoom.
cCinematicCamera *cCinematicDirectorImp::FindCameraForShot(sCinematicShot *shot)
{
    float nearest = cCinematicCamera::MAX_DISTANCE_TO_CAMERA;
    float nearestAhead = cCinematicCamera::MAX_DISTANCE_TO_CAMERA;
    cAtomPhysics *target = shot->target;
    cCinematicCamera *best = 0;
    for (int i = 0; i < m_numCameras; i++) {
        Vector position = *target->GetPosition();
        cCinematicCamera *camera = m_cameras[i];
        if (camera->CanFilmPosition(position) == 0)
            continue;
        Vector ahead = position;
        if (target->IsMobile(0) != 0) {
            ahead.AddScaled(1.5f, ((cMobilePhysics *)target)->m_vel);
            if (camera->CanFilmPosition(ahead) == 0)
                continue;
        }
        Vector offset = camera->m_position;
        offset -= position;
        float distance = offset.GetLengthSquared();
        if (distance < nearest) {
            nearest = distance;
            best = camera;
            offset = camera->m_position;
            offset -= ahead;
            nearestAhead = offset.GetLengthSquared();
        }
    }
    m_zoomRow = RangeForDistanceSquared(nearest);
    m_zoomCol = RangeForDistanceSquared(nearestAhead);
    return best;
}

// cCinematicDirectorImp::VerifyProposedShot(int,sCinematicShot*)  (OG 0x0045bda0, 0x25 bytes; inlined on PS2) -- a
// shot cuts only when its camera is not the one the viewport is already filming through.
int cCinematicDirectorImp::VerifyProposedShot(int viewport, sCinematicShot *shot)
{
    cCinematicCamera *current = m_viewports[viewport].m_shot.camera;
    if (current && current == shot->camera)
        return 0;
    return 1;
}

// cCinematicDirectorImp::SortShotList()  (OG 0x0045bfb0, 0x5e bytes; inlined on PS2) -- insertion sort of the
// shot pointers, highest _unk04 first.
void cCinematicDirectorImp::SortShotList()
{
    if (m_numShots <= 1)
        return;
    for (int i = 1; i < m_numShots; i++) {
        sCinematicShot *shot = m_shotPtrs[i];
        int j = i;
        while (j > 0 && shot->_unk04 > m_shotPtrs[j - 1]->_unk04) {
            m_shotPtrs[j] = m_shotPtrs[j - 1];
            j--;
        }
        m_shotPtrs[j] = shot;
    }
}

// cCinematicDirectorImp::SelectShot(int)  (OG 0x0045c010, 0xee bytes; PS2 0x002797e0) -- ask the game for the
// candidate shots of a viewport, best first, and cut to the first one that has (or finds) a camera other than
// the current one. With a shot already running only better ones may interrupt it; a type 10 or 8 shot ends
// the search. When nothing is chosen fall back to the object-bound shot.
void cCinematicDirectorImp::SelectShot(int viewport)
{
    m_numShots = m_gameInterface->BuildShotList(viewport, 16, m_shots);
    SortShotList();
    for (int i = 0; i < m_numShots; i++) {
        sCinematicShot *shot = m_shotPtrs[i];
        if (m_shotAdvanced == 1 && shot->_unk04 <= m_viewports[viewport].m_shot._unk04)
            return;
        cCinematicCamera *camera = shot->camera;
        if (!camera)
            camera = FindCameraForShot(shot);
        if (camera) {
            shot->camera = camera;
            SetShotParameters(shot);
            if (VerifyProposedShot(viewport, shot)) {
                m_viewports[viewport].m_shot = *shot;
                m_viewports[viewport].InitializeShot();
                return;
            }
        }
        if (shot->_unk04 == 10 || shot->_unk04 == 8)
            break;
    }
    if (!m_shotAdvanced || m_shotPtrs[0]->_unk04 == 10)
        SelectObjectBoundShot(viewport);
}
