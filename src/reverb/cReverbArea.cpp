// cReverbArea.cpp — cReverbArea game object (ctor) + object-registry factory. PS2 twin cReverbArea.cpp.
// Backend base.

#include "ReverbArea.h"
#include "Terrain2.h"
#include "LayerMask.h"
#include "Maths.h"      // Vector -- GetReverbArea's oracle parameter type, and its two out-Vectors
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "Camera.h"

static int g_reverbValue = 1;   // 0x0054225c

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new

// t1295 DEPARTURE NOTE [renamed-from]: cSpotLightLinker::cSpotLightLinker(sInitSpotLightLinker*)
// (0x00501b40) and cRegisterSpotLightLinker::MakeGameObj(int,void*) (0x00501d80) USED TO BE DEFINED
// HERE and now live in src/spotlightlinker/SpotLightLinker.cpp. t540 proved by vtable that they are
// cSpotLightLinker, not cReverbArea, and corrected the names — but left them in this file, so the
// ledger's `owner` read SpotLightLinker.cpp while its `src` read ReverbArea.cpp [renamed-from]
// for 755 ticks (this file was renamed to cReverbArea.cpp at t1296).
// They never belonged here: every other body in this TU sits at 0x0043d***, ~0xc4000 away.
// This note is a HISTORICAL reference, not a claim on those addresses.

// (the cRegisterSpotLightLinker factory that used to sit here left with the ctor above — see the
// t1295 departure note. The real cRegisterReverbArea::MakeGameObj (PS2 0x00357800) is the PC body
// at 0x0043ced0, which allocates 0x8c and calls the cReverbArea ctor at 0x0043ce00 instead; it is
// IDENTIFIED and unnamed, and is this TU's real open question.)
#include "ClassRegistration.h"   // cClassRegistration -- the shared base of every cRegisterX factory
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// cRegisterReverbInit -- the object-registry factory for cReverbInit. ORACLE-ATTESTED: LR2.MAP lists
// `gRegisterReverbInit` as a file-scope object in cReverbArea.cpp alongside __vt__19cRegisterReverbInit and
// MakeGameObj__19cRegisterReverbInitFiPv.
struct cRegisterReverbInit : cClassRegistration {
    cRegisterReverbInit();   // file-scope global's ctor, inlined into this .cpp's $E init
    void *MakeGameObj(int version, void *initData);   // 0x0043dd20 (PS2 MakeGameObj__19cRegisterReverbInitFiPv)
};


// The file-scope object `gRegisterReverbInit` @0x0056cd98 and its DYNAMIC INITIALIZER (OG 0x0043dd00,
// 0x1a bytes, ends 0x0043dd19 then SIX `90`), reached through the 5-byte jump thunk at 0x0043dcf0 (with
// ELEVEN `90` between them). Identical shape to SplineSkeleton.cpp's RegisterSplineSkeleton pair and
// WeaponPickups.cpp's RegisterWeaponPickup pair, both already byte-matched.
//
// The initializer runs the cClassRegistration base ctor (0x004bd200) with the registry name -- the literal
// the OG pushes lives at 0x00542288 and reads "cReverbInit" -- then overwrites the base vtable with this
// class's own, 0x00531298. `push <name>` comes BEFORE `mov ecx,<global>`: argument first, receiver second.
inline cRegisterReverbInit::cRegisterReverbInit()
    : cClassRegistration((char *)"cReverbInit")
{
}

cRegisterReverbInit gRegisterReverbInit;   // 0x0056cd98
cClassRegistration *pRegisterReverbInit = &gRegisterReverbInit;   // 0x00542268

// cRegisterReverbGateway -- the factory for cReverbGateway (LR2.MAP MakeGameObj__22cRegisterReverbGatewayFiPv,
// cReverbArea.cpp). TU-local like cRegisterReverbInit.
struct cRegisterReverbGateway : cClassRegistration {
    cRegisterReverbGateway() : cClassRegistration((char *)"cReverbGateway") {}
    void *MakeGameObj(int version, void *initData);   // 0x0043cf40 (PS2 0x00357280)
};

// cReverbArea::cReverbArea(sInitReverbArea*)  (OG 0x0043ce00, 0x5b bytes, ret 4; PS2 inlines it into
// MakeGameObj__19cRegisterReverbAreaFiPv 0x00357800) -- copy the four descriptor fields, no gateways yet, and
// append the area to the reverb-area manager's list. The field copies precede the vptr store on PC, so they
// are mem-initialisers.
cReverbArea::cReverbArea(sInitReverbArea *init)
    : cObject(9, init, 0), m_reverbParamA(init->reverbParamA), m_reverbParamB(init->reverbParamB),
      m_reverbType(init->reverbType), m_belowTerrain(init->belowTerrain), m_numGateways(0)
{
    cReverbAreaManager *mgr = gTheGameManager.m_reverbAreaMgr;
    mgr->m_areas[mgr->m_numAreas] = this;
    mgr->m_numAreas++;
}

// cReverbArea::~cReverbArea() / cReverbGateway::~cReverbGateway()  (PS2 __dt__11cReverbAreaFv 0x00356fe0,
// __dt__14cReverbGatewayFv 0x00357730) -- a dying area or gateway resets the reverb-area manager (PS2 inlines
// cReverbAreaManager::Reset; the PC calls it). Inline: the PC has no standalone body, only the scalar deleting
// destructors 0x0043ce60 / 0x0043d290 that expand them.
inline cReverbArea::~cReverbArea()
{
    gTheGameManager.m_reverbAreaMgr->Reset();
}

inline cReverbGateway::~cReverbGateway()
{
    gTheGameManager.m_reverbAreaMgr->Reset();
}

// PS2 0x003577f0
int cReverbGateway::UpdateObject(float dt)
{
    return 1;
}

// cRegisterReverbArea -- the factory for cReverbArea (LR2.MAP MakeGameObj__19cRegisterReverbAreaFiPv,
// cReverbArea.cpp). TU-local like its two siblings.
struct cRegisterReverbArea : cClassRegistration {
    cRegisterReverbArea() : cClassRegistration((char *)"cReverbArea") {}
    void *MakeGameObj(int version, void *initData);   // 0x0043ced0 (PS2 0x00357800)
};
cRegisterReverbArea gRegisterReverbArea;          // 0x0056cd58
cClassRegistration *pRegisterReverbArea = &gRegisterReverbArea;   // 0x00542260

// cRegisterReverbArea::MakeGameObj(int, void*)  (OG 0x0043ced0, 0x38 bytes, ret 8; PS2 0x00357800) -- force
// control bit 2 on in the descriptor (as the gateway factory does), then allocate 0x8c and construct the area.
// [inferred] The descriptor's twin of cObject's control-word setter SetSleepingUpdate: the same bit and the same "store
// only on change" test. Both factories expand it, and without it the gateway's constructor has too much inline
// budget left. It stands here because a new inline in InitCObject.h reaches nearly every file.
static inline void SetSleepingUpdate(sInitCObject &init, int sleep)
{
    if (init.control.m_bit2 != (unsigned int)sleep)
        init.control.m_bit2 = sleep;
}
void *cRegisterReverbArea::MakeGameObj(int version, void *initData)
{
    sInitReverbArea *init = (sInitReverbArea *)initData;
    SetSleepingUpdate(*init, 1);
    return new cReverbArea(init);
}
cRegisterReverbGateway gRegisterReverbGateway;    // 0x0056cd38
cClassRegistration *pRegisterReverbGateway = &gRegisterReverbGateway;   // 0x00542264


// cRegisterReverbGateway::MakeGameObj(int, void*)  (OG 0x0043cf40, 0x288 bytes, ret 8; PS2 0x00357280) --
// force control bit 2 on in the descriptor, then allocate 0xa8 and run the inline cReverbGateway ctor. Its
// Vector *=/+=/-= calls past VC6's inline budget are what emit the out-of-line copies 0x0043d1d0/200/230.
void *cRegisterReverbGateway::MakeGameObj(int version, void *initData)
{
    sInitReverbGateway *init = (sInitReverbGateway *)initData;
    SetSleepingUpdate(*init, 1);
    return new cReverbGateway(init);
}

// cRegisterReverbInit::MakeGameObj(int, void*)  (OG 0x0043dd20, 0x3b bytes, ends 0x0043dd5b then FOUR `90`;
// PS2 MakeGameObj__19cRegisterReverbInitFiPv) -- allocate a cReverbInit (0x58 = the cObject base size, this
// class adds no fields of its own) and construct it from the init data; null on alloc fail. Same shape as
// cRegisterReverbArea::MakeGameObj above, EXCEPT that cReverbInit's own ctor is INLINED here rather than
// called: the cObject base ctor runs and the derived vtable store follows it in the same body.
//
// **THE eObjType TEMPORARY IS BUILT DIRECTLY IN THE OUTGOING ARGUMENT SLOT** -- `push 0` (arg3) / `push eax`
// (arg2) / `push ecx` (a bare slot RESERVATION for arg1, the pushed value is garbage) / `mov ecx,esp` /
// `push 0xa` / `call 0x00401410`. That is the shape Object.h's declared-only eObjType copy ctor exists to
// produce, and cObject's ctor then cleans all twelve bytes on return (`ret 0xc`), which is why the epilogue
// is a bare `pop esi`.
//
// The type tag is eObjType(0xa) = 0xa00, and the derived vtable 0x005312a8 is stored AFTER the base ctor.
// `ret 8` = two arguments; the `version` one is DEAD, exactly as in the cRegisterReverbArea twin.
void *cRegisterReverbInit::MakeGameObj(int version, void *initData)
{
    return new cReverbInit((sInitCObject *)initData);
}

// cReverbInit::ShutDownObject()  (OG 0x0043dda0, 0x30 bytes; PS2 0x00357220, vtable slot 7) — run the cObject
// base teardown (using the entry `this`, so no frame is set up), restore the saved reverb value into the
// reverb-state object (@+0x88) if it exists, then reset the sound-system reverb (vtable slot 10, args 0,0).
void cReverbInit::ShutDownObject()
{
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
    if (gTheGameManager.m_reverbAreaMgr != 0)
        gTheGameManager.m_reverbAreaMgr->m_curType = g_reverbValue;
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->MasterSetReverb(0, 0);
}

// cReverbInit::InitialiseObject()  (OG 0x0043dd60, 0x33 bytes; PS2 0x003571a0, vtable slot 4) — run the cObject
// base init, then push the three reverb params from the init object (@+0x44, fields +0x4c/+0x50/+0x54) into the
// reverb-area manager and un-pause it.
void cReverbInit::InitialiseObject()
{
    cObject::InitialiseObject();          // cObject::InitialiseObject 0x004a2f10 (real base init)
    sReverbParams *a = (sReverbParams *)m_objInit;   // the spawn descriptor is the reverb-init record
    gTheGameManager.m_reverbAreaMgr->SetDefaultsAndInitialise(a->f4c, a->f50, a->f54);
    gTheGameManager.m_reverbAreaMgr->LeaveArea(0, 1);   // 0x0043db30 attested LeaveArea (PS2 0x356b80)
}

// cReverbAreaManager::ListenerHasCutToNewPosition()  (OG 0x0043dc30, 0x0b bytes; PS2 0x356e10) -- flag that the
// audio listener cut to a new position (+0xb4=1) so the next update re-picks the reverb area without interpolating.
void cReverbAreaManager::ListenerHasCutToNewPosition()
{
    m_listenerCut = 1;
}

// cReverbAreaManager::cReverbAreaManager(sInitCObject*)  (OG 0x0043d720, 0x2e bytes; PS2 0x356500) -- the
// cObject base ctor (tag 0x0d, no atomics), the manager's own vptr, then Reset().
cReverbAreaManager::cReverbAreaManager(sInitCObject *init)
    : cObject(13, init, 0)
{
    Reset();
}

// cReverbAreaManager::Reset()  (OG 0x0043d750, 0x52 bytes; PS2 0x3565b0) -- reset the manager to no-area/default
// reverb: clear the active flag(+0x58) and blend accumulators(+0x7c/+0x80), seed the target reverb(+0x84) from the
// default value, clear both camera slots(+0xac) and their area records(+0x8c), then re-arm (+0x88=default, +0xb4=1
// listener-cut, +0xb8=8 default gateway count). == PS2.
void cReverbAreaManager::Reset()
{
    m_numAreas = 0;
    m_defaultParamA = 0;
    m_defaultParamB = 0;
    m_defaultType = g_reverbValue;
    for (int i = 0; i < 2; i++) {
        m_listenerArea[i] = 0;
        m_listeners[i] = 0;
    }
    m_curType = g_reverbValue;
    m_listenerCut = 1;
    m_gatewayCount = 8;
}

// cReverbAreaManager::IsOutsideAllAreas(cCamera*)  (OG 0x0043d830, 0x3d bytes; PS2 0x3566c0) -- find the given
// camera among the (up to 2) active listener slots(+0xac); if it isn't registered, or its matched area record
// (+0x8c[slot]) is 0, the listener is outside every reverb area. Returns true when outside.
int cReverbAreaManager::IsOutsideAllAreas(void *cam)
{
    int i = 0;
    cCamera **p = m_listeners;
    while (true) {
        if (*p == 0)
            return false;
        if (*p == (cCamera *)cam)
            break;
        i++;
        p++;
        if (i >= 2)
            return false;
    }
    return m_listenerArea[i] == 0;
}

// cReverbAreaManager::EnterPauseMode()  (OG 0x0043dba0, 0x20 bytes; PS2 0x356c10) -- entering pause: mark the
// reverb as at its target (+0x88=1) and mute/reset the sound-system reverb (vtable slot 10, args 0,0). == PS2.
void cReverbAreaManager::EnterPauseMode()
{
    m_curType = 1;
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->MasterSetReverb(0, 0);
}

// The race-data block @0x0053e3c0 -- canonical gpRaceData (ORACLE-ATTESTED: LR2.MAP .sdata 003A16E8, Game
// Control.cpp; derivation in include/GameData.h). Both functions below used to reach it through a raw
// `*(int *)(*(char **)0x0053e3c0)`, which in the standalone build reads an UNMAPPED address (fixed iter 17).
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

// cReverbAreaManager::EnterArea(int, cReverbArea*)  (OG 0x0043dad0, 0x53 bytes; PS2 0x356af0) -- register that
// listener `slot` entered reverb `area`. If it is a change, store it; then only for the primary listener (slot 0)
// and when not paused (raceContext mode != 1) adopt the area's reverb: cache its blend key (+0x88 = area->0x60)
// and push its params (area->0x58/0x5c) to the sound system (ResetReverb, vtable slot 10). == PS2.
void cReverbAreaManager::EnterArea(int slot, void *area)
{
    cReverbArea *a = (cReverbArea *)area;
    if (m_listenerArea[slot] != a) {
        m_listenerArea[slot] = a;
        if (slot == 0 && gpRaceData->m_mode != 1) {
            m_curType = a->m_reverbType;
            cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
            cReverbArea *a0 = m_listenerArea[0];
            ss->MasterSetReverb(a0->m_reverbParamA, a0->m_reverbParamB);
        }
    }
}

// cReverbAreaManager::LeaveArea(int, int)  (OG 0x0043db30, 0x60 bytes; PS2 0x356b80) -- listener `slot` left its
// reverb area (or `force` clears it). If there was an area (or forced), clear the slot record(+0x8c[slot]); then
// (forced, or the primary listener when not paused) revert to the default reverb: +0x88=+0x84 and push the neutral
// params (+0x7c/+0x80) to the sound system (ResetReverb, vtable slot 10). Twin of EnterArea. == PS2.
void cReverbAreaManager::LeaveArea(int slot, int force)
{
    if (force != 0 || m_listenerArea[slot] != 0) {
        m_listenerArea[slot] = 0;
        if (force != 0 || (slot == 0 && gpRaceData->m_mode != 1)) {
            m_curType = m_defaultType;
            cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
            ss->MasterSetReverb(m_defaultParamA, m_defaultParamB);
        }
    }
}

// cReverbAreaManager::ExitPauseMode()  (OG 0x0043dbc0, 0x27 bytes; PS2 0x356c50) -- leaving pause: if the primary
// listener is in an area, clear the stale record and re-enter it (re-applying its reverb); otherwise revert to the
// default reverb by force-leaving. On PS2 both paths are inlined; the PC build calls EnterArea/LeaveArea. == PS2.
void cReverbAreaManager::ExitPauseMode()
{
    cReverbArea *area = m_listenerArea[0];
    if (area != 0) {
        m_listenerArea[0] = 0;
        EnterArea(0, area);
    } else {
        LeaveArea(0, 1);
    }
}

// cReverbAreaManager::SetReverbArea(int, const Vector&)  (OG 0x0043dbf0, 0x40 bytes; PS2 0x356d10) -- resolve the
// reverb area containing `pos`; if none, leave the listener's current area, otherwise enter the resolved area. On
// PS2 EnterArea/LeaveArea are inlined; the PC build calls them. == PS2.
void cReverbAreaManager::SetReverbArea(int slot, void *pos)
{
    // GetReverbArea takes the oracle's `const Vector&`; `pos` is still the untyped parameter this
    // function was banked with, so the cast bridges them. Codegen-neutral -- both push the same address.
    void *area = GetReverbArea(*(const Vector *)pos);
    if (area == 0)
        LeaveArea(slot, 0);
    else
        EnterArea(slot, area);
}

// cSoundInterface::GetReverbType()  (OG 0x0043dcd0, 0x16 bytes; PS2 0x356fb0) -- the current reverb type: the live
// reverb-state object's value(+0x88) if it exists, otherwise the default. Lives in cReverbArea.cpp. == PS2.
int cSoundInterface::GetReverbType()
{
    if (gTheGameManager.m_reverbAreaMgr != 0)
        return gTheGameManager.m_reverbAreaMgr->m_curType;
    return g_reverbValue;
}

// The global object list (cObjectList singleton) — local view for SetReverbParams's snapshot loop.
#include "ObjectList.h"   // cObjectList: GetpObjList 0x004a2dd0 + the filtered GetNumWorldCameras
                         // 0x004ab1c0 / GetWorldCamera 0x004ab220 (see the note there -- they
                         // ignore `this` by design)

// cReverbAreaManager::SetDefaultsAndInitialise(int,float,float)  (OG 0x0043d7b0, 0x7b; PS2 0x00356610, 0xa4) —
// RENAMED AND RE-CLASSED t545 from the invented `cReverbHost::SetReverbParams(int,int,int)`; see the
// block comment on the declaration in include/ReverbArea.h for the five strands. —
// store the three params (@+0x84/+0x7c/+0x80), snapshot every object in the global list into the array @+0xac,
// then seed the reverb state (@+0x8c/+0x90 = 0, @+0xb8 = 8, @+0xb4 = 1).
void cReverbAreaManager::SetDefaultsAndInitialise(int a, float b, float c)
{
    // Float members copied by float assignment: VC6 moves them as plain dwords (no x87), as the OG does.
    m_defaultType = a;
    m_defaultParamA = b;
    m_defaultParamB = c;
    int count = cObjectList::GetpObjList()->GetNumWorldCameras();
    int i;
    for (i = 0; i < count; i++)
        m_listeners[i] = (cCamera *)cObjectList::GetpObjList()->GetWorldCamera(i);
    for (i = 0; i < 2; i++)
        m_listenerArea[i] = 0;
    m_gatewayCount = 8;
    m_listenerCut = 1;
}

// A CAST-ONLY view for GetReverbArea's undeclared race-data callee.
// 0x004c4200 -- a __thiscall on the object behind gpRaceData+0x48 (the pointer the body has just
// null-checked), taking the query point and TWO out-Vectors. Positional: the oracle names nothing at this
// address, and only the SECOND out-parameter is read here (its .y), so even its role is half-observed.
// cReverbAreaManager::CameraHasJumped(int, Vector)  (OG 0x0043d870)
int cReverbAreaManager::CameraHasJumped(int slot, Vector pos)
{
    const Vector &last = m_listenerPos[slot];
    float dx = pos.x - last.x;
    float dy = pos.y - last.y;
    float dz = pos.z - last.z;
    if (dx * dx + dy * dy + dz * dz > 4.0f)
        return 1;
    return 0;
}

// cReverbAreaManager::UpdateObject(float)  (OG 0x0043d8d0): follows each listener through the gateways. A
// listener that jumped is looked up by position instead.
int cReverbAreaManager::UpdateObject(float dt)
{
    if (gTheGameManager.m_gameMode < 3)
        return 0;
    if (m_gatewayCount > 0) {
        m_gatewayCount--;
        if (m_gatewayCount != 0)
            return 1;
        m_listenerCut = 1;
    }

    int numCameras = cObjectList::GetpObjList()->GetNumWorldCameras();
    for (int i = 0; i < numCameras; i++) {
        cCamera *camera = (cCamera *)cObjectList::GetpObjList()->GetWorldCamera(i);
        const Vector &cameraPos = *camera->GetPosition();
        Vector pos = cameraPos;
        if (m_listenerCut == 0 && !CameraHasJumped(i, cameraPos)) {
            Vector delta = pos;
            delta.x -= m_listenerPos[i].x;
            delta.y -= m_listenerPos[i].y;
            delta.z -= m_listenerPos[i].z;
            int   crossed = 0;
            int   area = -1;
            float side = 0.0f;
            if (m_listenerArea[i] != 0) {
                crossed = m_listenerArea[i]->IsCrossed(m_listenerPos[i], delta, pos, side);
            } else {
                for (area = 0; area < m_numAreas; area++) {
                    if (m_areas[area]->IsCrossed(m_listenerPos[i], delta, pos, side)) {
                        crossed = 1;
                        break;
                    }
                }
            }
            if (crossed) {
                if (side > 0.0f) {
                    if (area >= 0)
                        EnterArea(i, m_areas[area]);
                } else {
                    LeaveArea(i, 0);
                }
            }
        } else {
            SetReverbArea(i, &pos);
        }
        m_listenerPos[i] = pos;
    }
    m_listenerCut = 0;
    return 1;
}

// cReverbAreaManager::GetReverbArea(const Vector&)  (OG 0x0043dc40, 0x84 bytes; PS2
// GetReverbArea__18cReverbAreaManagerFRC6Vector 0x356e20) -- find the reverb area containing `pos`.
// A flag is computed first: when the race-data object at gpRaceData+0x48 exists, it is asked for two
// bounding points and the flag records whether the query point sits BELOW the first one's y. Each area in
// the list @+0x5c is then asked, with that flag, whether it claims the point; the first that says yes is
// returned, otherwise 0.
//
// **THE LOOP LIMIT @+0x58 IS RE-READ AT THE BOTTOM OF EVERY ITERATION** (`mov eax,[ebx+0x58]` after the
// call), so it must NOT be hoisted into a local. The walk keeps BOTH a pointer and an index -- the
// pointer advances by 4 each turn, but the successful return re-indexes (`[ebx+esi*4+0x5c]`).
// The frame is `sub esp,0x18` = exactly the two out-Vectors.
void *cReverbAreaManager::GetReverbArea(const Vector &pos)
{
    Vector lo, hi;
    int    below;

    // BOTH false paths converge on ONE `xor ebp,ebp` in the OG, with the true path setting 1 and
    // jumping over it -- the if/ELSE shape. Pre-initialising `below = 0` and overwriting it conditionally
    // emits the zero early instead and loses the merge.
    void *rd = (void *)gpRaceData->m_terrain;
    if (rd != 0) {
        ((cTerrain2 *)rd)->GetSupportPoint(pos, lo, hi);
        if (pos.y < lo.y)
            below = 1;
        else
            below = 0;
    } else {
        below = 0;
    }

    void *area = 0;
    for (int i = 0; i < m_numAreas; i++) {
        if (m_areas[i]->Contains(pos, below)) {
            area = m_areas[i];
            break;
        }
    }
    return area;
}

// [inferred] Same helper as in CheckPoint.cpp and WeaponSlizer.cpp; the PS2 twins build this difference in memory in the same way.
static inline float DistanceSquared(const Vector &a, const Vector &b)
{
    Vector offset = a;
    offset -= b;
    float distance = offset.GetLengthSquared();
    return distance;
}

// cReverbGateway::IsCrossed (OG 0x0043d2d0, 0x2f2 bytes; PS2 0x00356260) -- does the step from `from` to `to` go
// through the rectangle? `side` receives the signed distance `from` had to the plane: positive = entering.
int cReverbGateway::IsCrossed(const Vector &from, const Vector &delta, const Vector &to, float &side)
{
    if (m_mode == 1)
        return 0;

    if (DistanceSquared(from, m_position) > m_maxDistanceSquared)
        return 0;

    Vector fromOffset;
    fromOffset = m_position;
    fromOffset -= from;
    float fromDistance = fromOffset.Dot(m_normal);
    side = fromDistance;
    Vector toOffset;
    toOffset = m_position;
    toOffset -= to;
    float toDistance = toOffset.Dot(m_normal);
    if (toDistance == 0.0f)
        return 0;

    Vector hit;
    if (fromDistance == 0.0f) {
        hit = from;
        side = -toDistance;
    } else if ((fromDistance < 0.0f && toDistance > 0.0f) || (fromDistance > 0.0f && toDistance < 0.0f)) {
        float t = fromDistance / delta.Dot(m_normal);
        hit = from;
        hit.AddScaled(t, delta);
    } else {
        return 0;
    }

    // Inside the rectangle = on the same side of all four edges.
    const Vector *current = m_corners;
    const Vector *previous = &m_corners[3];
    for (int i = 0; i < 4; i++, current++) {
        Vector a;
        a = *previous;
        a -= hit;
        Vector b;
        b = *current;
        b -= hit;
        Vector cross;
        cross.CrossProduct(a, b);
        if (cross.Dot(m_normal) < 0.0f)
            return 0;
        previous = current;
    }
    return 1;
}

// cReverbGateway::Contains (OG 0x0043d5d0). PAL GetReverbArea (0x00356e20) inlines both Contains methods.
int cReverbGateway::Contains(const Vector &pos)
{
    if (m_mode == 2)
        return 1;
    Vector delta = m_position;
    delta.x -= pos.x;
    delta.y -= pos.y;
    delta.z -= pos.z;
    if (delta.x * m_normal.x + delta.y * m_normal.y + delta.z * m_normal.z < 0.0f)
        return 1;
    return 0;
}

// cReverbArea::Contains (OG 0x0043d660). The point must be on the area's side of the terrain.
int cReverbArea::Contains(const Vector &pos, int belowTerrain)
{
    if (m_belowTerrain != belowTerrain)
        return 0;
    if (m_numGateways == 0)
        return 0;
    for (int i = 0; i < m_numGateways; ++i) {
        if (!m_gateways[i]->Contains(pos))
            return 0;
    }
    return 1;
}

// cReverbArea::IsCrossed (OG 0x0043d6c0). PAL cReverbAreaManager::UpdateObject (0x00356710) inlines this walk.
int cReverbArea::IsCrossed(const Vector &from, const Vector &delta, const Vector &to, float &side)
{
    for (int i = 0; i < m_numGateways; ++i) {
        if (m_gateways[i]->IsCrossed(from, delta, to, side))
            return 1;
    }
    return 0;
}
