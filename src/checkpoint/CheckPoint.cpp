// CheckPoint.cpp — race checkpoint / lap-counting (PC reconstruction). PS2 oracle: CheckPoint.cpp.
// See include/CheckPoint.h for layout/anchors. Backend: base.

#include "Application.h"
// Local extern (same name+type mangles identically; avoids pulling PoolConstants.h into this TU).
#include "LegoBricks.h"   // cGeneralStatic spine -- the real base teardown @0x004bcef0
#include "CheckPoint.h"
#include "Maths.h"     // Vector — the tracked position @+0x4 and the zeroed delta @+0x1c
#include "VisualizationObjects.h"   // vizSetColour/vizAddCylinder + cRGBA (Visualization Objects.cpp)
#include <math.h>          // sqrt
#include <stdio.h>         // sprintf
#include "LapTimer.h"   // cLapTimer::NewLap (called on the object's owning timer @+0x40)
#include "GenMobile.h"  // cGeneralMobile : cObject, cMobilePhysics (GetPosition = secondary slot 5)
#include "CollisionSystem.h"
#include "LayerMask.h"
#include "RenderObject.h"   // cRenderObject::m_model (+0x08)
#include "MathsConstants.h"
#include <iterator>      // std::size



// 0x004bb9f0 (PAL 0x00264280). Course IDs are one-based; RegisterCheckPoint uses the supplied ID.
cCheckPoint::cCheckPoint(sInitCheckPoint &init)
    : cGeneralStatic(9, &init), m_id(init.id), m_linePos(init.linePos),
      m_polygon(init.polygon), m_radius(init.radius), m_savedModel(0), m_savedModel2(0)
{
    for (int i = 3; i >= 0; --i)
        m_links[i] = init.links[i];
    for (int j = 3; j >= 0; --j)
        m_linkWeights[j] = init.linkWeights[j];

    cLayerMask layer(init.GetLayer());
    m_supervisor = static_cast<cCheckPointSupervisor *>(cObject::GetcObject(init.owner, 1, &layer));
    m_supervisor->RegisterCheckPoint(this);
}

// cRegisterCheckPoint::MakeGameObj(int, void*)  (OG 0x004bcce0, 0x25 bytes) — allocate a cCheckPoint and
// construct it from the init data; null on allocation failure.
void *cRegisterCheckPoint::MakeGameObj(int /*version*/, void *initData)
{
    return new cCheckPoint(*(sInitCheckPoint *)initData);
}

// 0x004bbf60 (PAL 0x00264850). The eight record constructors are compiler-generated.
cCheckPointSupervisor::cCheckPointSupervisor(sInitCheckPointSupervisor &init)
    : cObject(9, &init, 0), m_lapTimers(0), m_systemReset(1),
      m_numLaps(1), m_wrapLaps(0), m_numCheckPoints(init.numCheckPoints),
      m_lapCheckPoint(init.lapCheckPoint), m_numObjects(0), m_numRacers(0),
      m_numFinished(0), _unk364(0)
{
    for (int i = 0; i < 50; ++i)
        m_checkPoints[i] = 0;
}

// cRegisterCheckPointSupervisor::MakeGameObj(int, void*)  (OG 0x004bcc40) — allocate + construct a
// cCheckPointSupervisor.
void *cRegisterCheckPointSupervisor::MakeGameObj(int /*version*/, void *initData)
{
    return new cCheckPointSupervisor(*(sInitCheckPointSupervisor *)initData);
}

// cCheckPointSupervisor::ShutDownObject()  (OG 0x004bc110, 0x41 bytes; PS2 0x00264bb0, vtable slot 7) — outside
// the editor, shut the sub-object @+0x58 down (its own ShutDownObject, vtable slot 7); always run the cObject
// base teardown; then (still outside the editor, if the sub-object still exists) delete it via its scalar-
// deleting-dtor (vtable slot 0). The editor keeps the sub-object alive, so both actions are GetApp()->IsEditor() gated.
void cCheckPointSupervisor::ShutDownObject()
{
    if (cApplication::GetApp()->IsEditor() == 0) {
        m_lapTimers->ShutDownObject();                    // ShutDownObject (vtable slot 7)
    }
    cObject::ShutDownObject();
    if (cApplication::GetApp()->IsEditor() == 0)
        delete m_lapTimers;                         // virtual ??_G (slot 0), null-checked
}

inline void cCheckPointObjectInfo::SetMobile(cGeneralMobile *mobile)
{
    m_mobile = mobile;
    if (mobile != 0)
        m_lastPos = *m_mobile->GetPosition();
}

cCheckPointObjectInfo *cCheckPointSupervisor::RegisterObject(cGeneralMobile *obj, int flag)
{
    int found = 1;
    cCheckPointObjectInfo *rec = GetObjectInfo(obj);
    if (rec == 0) {
        rec = &m_objects[m_numObjects];
        found = 0;
    }
    rec->SetMobile(obj);
    rec->m_lastCheckPoint = 0;
    rec->m_lap = 0;
    rec->m_numLaps = m_numLaps;
    rec->m_lapPosition = 0;
    int nx = m_numLaps;
    int cellY = nx / 2 + 1;
    if (cellY >= 5)
        cellY = 5;
    if (nx >= 9)
        nx = 9;
    if (found && rec->m_timer != 0) {           // port: the next race on this track can have more laps
        rec->m_timer->m_maxLaps = nx;
        rec->m_timer->m_maxBest = cellY;
    }
    if (!found) {
        rec->m_i3c = 0;
        rec->m_timer = m_lapTimers->GetLapTimer(9, 5);      // port: room for the most, see above
        if (rec->m_timer != 0) {
            rec->m_timer->m_maxLaps = nx;
            rec->m_timer->m_maxBest = cellY;
        }
        m_numObjects = m_numObjects + 1;
        if (flag != 0)
            m_numRacers = m_numRacers + 1;
    }
    return rec;
}

// cCheckPointSupervisor::~cCheckPointSupervisor()  (OG 0x004bc020, 0x2e bytes) — restore the vtable
// (0x005361d0) @+0, destroy the embedded cCheckPointObjectInfo[8] array @+0x140 (stride 0x44, ending at
// +0x360) in REVERSE order — each element dtor is ICF-folded to the shared empty stub 0x00479030 — then
// tail-call the cObject base dtor 0x004a2ed0. The element dtor is declared-only so the loop survives and
// emits a per-element `mov ecx,esi; call`. VC6 keeps the body out-of-line for the ??_G thunk.
// The vtable store and the element-dtor loop are compiler-emitted from the real class (03.12.2026).
cCheckPointSupervisor::~cCheckPointSupervisor()
{
}

// cCheckPointSupervisor::RegisterCheckPoint(cCheckPoint*)  (OG 0x004bc580, 0x11 bytes)
// Slot the checkpoint into the supervisor's pointer array @+0x68, indexed by the checkpoint's id (@+0xb8).
void cCheckPointSupervisor::RegisterCheckPoint(cCheckPoint *cp)
{
    m_checkPoints[cp->m_id - 1] = cp;           // ids are 1-based
}

// cCheckPointSupervisor::ResetCheckPointSystem()  (OG 0x004bc160, 0x55 bytes; PS2 0x00264c50) — reset every
// registered racer's checkpoint-info record (the cCheckPointObjectInfo[] array @+0x140, stride 0x44, count
// @+0x138) via ResetInfo(), then clear the current-index field @+0x360 and raise the "system reset" flag
// @+0x5c. The OG tail-duplicates the two trailing stores across both the count<=0 skip and the loop-exit.
void cCheckPointSupervisor::ResetCheckPointSystem()
{
    for (int i = 0; i < m_numObjects; i++)
        m_objects[i].ResetInfo();
    m_numFinished = 0;
    m_systemReset = 1;
}

// cCheckPointSupervisor::ResetTimers()  (OG 0x004bc700, 0x52 bytes) — walk the registered-object array
// (count @+0x138, timer sub-object @element+0x40 from +0x180, stride 0x44), zero each timer's lap/split
// fields, and pause it (+0x58 = 1 if not already paused).
void cCheckPointSupervisor::ResetTimers()
{
    for (int i = 0; i < m_numObjects; i++) {
        cLapTimer *info = m_objects[i].m_timer;
        if (info != 0) {
            info->ClearTimes();
            info->Hold();
        }
    }
}

// cCheckPointSupervisor::StartTimers()  (OG 0x004bc760, 0x39 bytes) — un-pause each registered object's
// timer (+0x58 = 0 where it was paused).
void cCheckPointSupervisor::StartTimers()
{
    for (int i = 0; i < m_numObjects; i++) {
        cLapTimer *info = m_objects[i].m_timer;
        if (info != 0 && info->m_held != 0)
            info->m_held = 0;
    }
}

// cCheckPointSupervisor::ChangeRegisteredObject(cGeneralMobile*, cGeneralMobile*)  (OG 0x004bc690, 0x66 bytes)
// Find `from` in the registered-object array (base @+0x140, stride 0x44, count @+0x138); replace its slot
// with `to`, then refresh the cached position (element +4/+8/+0xc) from to->field58's slot-5 accessor.
void cCheckPointSupervisor::ChangeRegisteredObject(cGeneralMobile *from, cGeneralMobile *to)
{
    cCheckPointObjectInfo *info = GetObjectInfo(from);
    if (info != 0)
        info->SetMobile(to);
}

// 0x004bbb10 (PAL 0x002644a0). InitialiseObject, engine slot 4.
void cCheckPoint::InitialiseObject()
{
    cGeneralStatic::InitialiseObject();
    m_State.SetFlags13_20(5);
    m_savedModel = m_renderObject->m_model;
    m_savedModel2 = m_savedModel;
    cCollisionSystem::EnableCollisions(GetCollisionObject());
}

// 0x004bbb50 (PAL 0x00264500). ShutDownObject, engine slot 7.
void cCheckPoint::ShutDownObject()
{
    m_renderObject->m_model = m_savedModel;
    cGeneralStatic::ShutDownObject();
}

// [inferred] The dot product of the plane and edge tests, four sites in DoObjectToCPCheck. The products are float locals and the
// first sum stands in brackets, as in Vector::DotProduct. z is added by a statement of its own: retail keeps the component on the
// FPU stack for it (fld st(0) at 0x004bbca2), which one expression does not give.
static inline float Dot(const Vector &a, const Vector &b)
{
    float dx = a.x * b.x;
    float dy = a.y * b.y;
    float dz = a.z * b.z;
    float sum = (dx + dy);
    sum += dz;
    return sum;
}

// [inferred] Retail calls Vector::operator-= and Vector::Dot out of line for this first test only, which VC6 does
// when they sit inside another inline (its calls get a small share of the inline budget).
static inline float DistanceSquared(const Vector &a, const Vector &b)
{
    Vector offset = a;
    offset -= b;
    return offset.Dot(offset);
}

// 0x004bbb70 (PAL 0x00264510). Also reports distance when the radius test misses.
int cCheckPoint::DoObjectToCPCheck(const cCheckPointObjectInfo *info, float, float &distanceSquared)
{
    cGeneralMobile *mobile = info->m_mobile;
    const float distance = DistanceSquared(*mobile->m_physics->GetPosition(), m_polygon.centre);
    distanceSquared = distance;
    if (distance > m_radius * m_radius)
        return 0;

    Vector previousPosition;
    previousPosition = info->m_lastPos;
    Vector current;
    current = *mobile->m_physics->GetPosition();
    Vector gap;
    gap = m_polygon.centre;
    gap -= previousPosition;
    const float from = Dot(gap, m_polygon.normal);
    gap = m_polygon.centre;
    gap -= current;
    const float to = Dot(gap, m_polygon.normal);
    Vector point;
    if (from == 0.0f) {
        if (to == 0.0f) {
            point = previousPosition;
            point += current;
            point *= 0.5f;
        } else {
            point = previousPosition;
        }
    } else if (to == 0.0f) {
        point = current;
    } else {
        if (((from >= 0.0f || to <= 0.0f) && (from <= 0.0f || to >= 0.0f)))
            return 0;
        Vector travel;
        travel = current;
        travel -= previousPosition;
        const float fraction = from / Dot(travel, m_polygon.normal);
        point = previousPosition;
        point.AddScaled(fraction, travel);
    }

    const int vertexCount = m_polygon.vertexCount;
    const Vector *vertex = m_polygon.vertices;
    const Vector *previous = &vertex[vertexCount - 1];
    for (int i = 0; i < vertexCount; ++i, ++vertex) {
        Vector a;
        a = *previous;
        a -= point;
        Vector b;
        b = *vertex;
        b -= point;
        Vector normal;
        normal.CrossProduct(a, b);
        if (Dot(normal, m_polygon.normal) < 0.0f)
            return 0;
        previous = vertex;
    }
    return 1;
}

int cCheckPointSupervisor::VisualisationOn;   // 0x0067a068

// 0x004bc1c0 (PAL 0x00264cc0) cCheckPointSupervisor::UpdateObject(float).
// Use the base class's current slot-6 declaration so the engine dispatches here.
int cCheckPointSupervisor::UpdateObject(float dt)
{
    static int RacePositions[MOST_RACERS];    // 0x0067a048  PAL RacePositions$1040
    if (m_numCheckPoints == 0)
        return 0;
    if (VisualisationOn)
        VisualiseCPLinks();

    if (!m_systemReset) {
        m_numFinished = 0;
        int firstActive = 0;
        cCheckPointObjectInfo *info = m_objects;
        for (int i = 0; i < m_numObjects; ++i, ++info) {
            info->ClearFlags();
            if (info->HasFinished()) {
                ++m_numFinished;
                const int finishedRank = info->m_i3c;
                if (finishedRank >= firstActive)
                    firstActive = finishedRank;
                continue;
            }

            int rank = info->m_i3c;
            if (rank == 0)
                rank = i + 1;
            RacePositions[rank - 1] = i;
            const int from = info->m_lastCheckPoint;
            const int *links;
            int linkCount;
            if (from == 0) {
                links = &m_lapCheckPoint;
                linkCount = 1;
            } else {
                links = m_checkPoints[from - 1]->m_links;
                linkCount = 4;
            }

            int crossed = 0;
            int next = 0;
            float nearestSquared = 1.0e12f;
            for (int link = 0; link < linkCount; ++link, ++links) {
                if (*links != 0) {
                    cCheckPoint *candidate = m_checkPoints[*links - 1];
                    float distanceSquared;
                    if (candidate->DoObjectToCPCheck(info, dt, distanceSquared) == 0) {
                        if (distanceSquared >= 1.0e12f)
                            distanceSquared = 1.0e12f;
                        if (distanceSquared < nearestSquared) {
                            nearestSquared = distanceSquared;
                            next = *links;
                        }
                    } else {
                        info->m_lastCheckPoint = *links;
                        crossed = 1;
                        info->m_flags |= 1;
                        next = *links;
                        nearestSquared = 0.0f;
                        break;
                    }
                }
            }

            info->m_nextCheckPoint = next;
            info->m_nextDistance = sqrtf(nearestSquared);
            Vector &direction = info->m_toCheckPoint;
            direction = m_checkPoints[next - 1]->m_polygon.centre;
            const Vector &position = *info->m_mobile->GetPosition();
            direction -= position;
            info->m_dirNormalised = 0;
            info->m_lapPosition = CalculateLapLinePos(from, next, info->m_nextDistance, crossed);
            if (crossed && next == m_lapCheckPoint)
                info->IncrementLap(m_numLaps, m_wrapLaps);
        }

        if (m_numRacers > 0) {
            for (int place = firstActive; place <= m_numRacers - 1; ++place) {
                int *positions = &RacePositions[place];
                if (place == m_numRacers - 1) {
                    m_objects[RacePositions[place]].m_i3c = m_numRacers;
                    break;
                }
                const int b = positions[1];
                const int a = positions[0];
                const cCheckPointObjectInfo &challenger = m_objects[b];
                const cCheckPointObjectInfo &leader = m_objects[a];
                if ((float)challenger.m_lap + challenger.m_lapPosition > (float)leader.m_lap + leader.m_lapPosition) {
                    positions[0] = b;
                    positions[1] = a;
                }
                m_objects[positions[0]].m_i3c = place + 1;
            }
        }

        if (m_numRacers != 0) {
            for (int id = 1; id <= m_numCheckPoints; ++id) {
                cCheckPoint *cp = m_checkPoints[id - 1];
                cp->m_renderObject->m_model = cp->m_savedModel;
            }
            if (m_objects[0].m_lap <= m_numLaps) {
                const int last = m_objects[0].m_lastCheckPoint;
                const int *links;
                int linkCount;
                if (last == 0) {
                    links = &m_lapCheckPoint;
                    linkCount = 1;
                } else {
                    links = m_checkPoints[last - 1]->m_links;
                    linkCount = 4;
                }
                for (int link = 0; link < linkCount; ++link, ++links) {
                    if (*links != 0) {
                        cCheckPoint *cp = m_checkPoints[*links - 1];
                        cp->m_renderObject->m_model = cp->m_savedModel2;
                    }
                }
            }
        }
    }

    cCheckPointObjectInfo *snapshot = m_objects;
    for (int obj = 0; obj < m_numObjects; ++obj, ++snapshot) {
        if (snapshot->m_mobile)
            snapshot->m_lastPos = *snapshot->m_mobile->GetPosition();
    }
    m_systemReset = 0;
    return 1;
}

// cRegisterCheckPointSupervisor::GetVersionNum()  (OG 0x004ba110, 6B) — the init-data format version.
int cRegisterCheckPointSupervisor::GetVersionNum()
{
    return 3;
}

// cCheckPointObjectInfo::IncrementLap(int, int)  (OG 0x004bcba0, 0x67 bytes; PS2 0x265a70) — advance this
// racer's lap: if it has not started a lap yet (lap@+0x2c < 1) flag "first line" (bit 2); otherwise flag
// "crossed" (bit 4) and, if the owning cLapTimer (@+0x40) reports a real new lap, flag "counted" (bit 8).
// Then bump the lap count; once past the limit, wrap back to 1 (`wrap`) or latch the timer's finished flag
// (@+0x40 +0x58). Body-confirmed == PS2 IncrementLap.
void cCheckPointObjectInfo::IncrementLap(int lapLimit, int wrap)
{
    int lap = m_lap;
    if (lap > 0) {
        m_flags |= 4;
        if (m_timer->NewLap() != 0)
            m_flags |= 8;
    } else {
        m_flags |= 2;
    }

    if (++m_lap > lapLimit) {
        if (wrap != 0) {
            m_lap = 1;
            return;
        }
        m_timer->Hold();
    }
}

// cCheckPointObjectInfo::cCheckPointObjectInfo(cGeneralMobile*, int)  (OG 0x004bca20, 0x60 bytes) -- a per-racer
// timing record: store the racer index(+0x10) and mobile(+0), zero the lap/timing fields, and (if the mobile
// exists) seed the last-checkpoint position(+0x4..+0xc) from its current position (cMobilePosSource@+0x58->GetPos).
cCheckPointObjectInfo::cCheckPointObjectInfo(cGeneralMobile *mobile, int idx)
    : m_mobile(mobile), m_lastCheckPoint(idx), m_nextCheckPoint(0), m_nextDistance(0),
      m_toCheckPoint(0, 0, 0), m_dirNormalised(0), m_lap(0), m_lapPosition(0), m_flags(0), m_i3c(0), m_timer(0)
{
    if (mobile != 0 && m_mobile != 0) {
        m_lastPos = *static_cast<cMobilePhysics *>(m_mobile)->GetPosition();
    }
}

// Empty (LR2.MAP); the linker folded it into 0x00479030.
cCheckPointObjectInfo::~cCheckPointObjectInfo()
{
}

// cCheckPointObjectInfo::ResetInfo()  (OG 0x004bcb10, 0x8c bytes; PS2 0x002659d0) — re-seed this racer's
// checkpoint record: snapshot the tracked mobile's current world position into +0x4 (embedded position
// source @mobile+0x58, vtable slot 5), then clear the progress fields — +0x10, the delta Vector @+0x1c,
// +0x18, lap count @+0x2c, +0x34, +0x3c — and, if the record owns a lap timer (@+0x40), clear that
// timer's six accumulators too. Body-confirmed vs PS2 0x2659d0.
void cCheckPointObjectInfo::ResetInfo()
{
    cGeneralMobile *mobile = m_mobile;
    if (mobile != 0)
        m_lastPos = *static_cast<cMobilePhysics *>(m_mobile)->GetPosition();

    m_lastCheckPoint = 0;

    // The +0x1c delta is cleared as a whole Vector built on the stack, not three scalar stores: the OG
    // writes three zero slots then copies them through a register (the separate-temp assign lever).
    Vector zero;
    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    m_toCheckPoint = zero;

    m_nextDistance = 0;
    m_lap = 0;
    m_lapPosition = 0;
    m_i3c = 0;

    cLapTimer *timer = m_timer;
    if (timer != 0) {
        timer->ClearTimes();
    }
}

// cCheckPointSupervisor::CalculateLapLinePos(int, int, float, int)  (OG 0x004bc7a0, 0xb3 bytes; PS2
// 0x2654b0 CalculateLapLinePos__21cCheckPointSupervisorFiifi) -- where along the lap line an object sits.
// With `from` == 0 there is no previous checkpoint, so the answer is just the clamped decay
// 1 - t*0.0001. Otherwise start from the `to` checkpoint's own line position (+0xdc), force it to 1.0
// when `to` is the lap checkpoint (+0x134), and -- unless `flag` suppresses it -- interpolate back
// towards the `from` checkpoint's line position by the clamped weight taken from that checkpoint's
// per-link table: find `to` among its up-to-4 links (+0xbc) and use the matching float at +0xcc.
// BODY-CONFIRMED vs the PS2 twin: same branch structure, same +0xbc link scan bounded at 4, same +0xcc
// weight table, same clamps, same lerp. The twin also pins the constant -- it prints the multiplier as
// 0.0001, which is gRepeatWidthThreshold @0x0052fb5c (bits 0x38d1b717), already in PoolConstants.
// NOTE the PC RETURNS EARLY on the clamped-zero path where the twin assigns and falls through.
float cCheckPointSupervisor::CalculateLapLinePos(int from, int to, float t, int flag)
{
    float r;
    if (from == 0) {
        r = 1.0f - t * 0.0001f;
        if (r < 0.0f)
            r = 0.0f;
    } else {
        r = m_checkPoints[to - 1]->m_linePos;
        if (!flag) {
            if (to == m_lapCheckPoint)
                r = 1.0f;
            cCheckPoint *cp = m_checkPoints[from - 1];
            float start = cp->m_linePos;
            float s = 1.0f - cp->GetLinkWeight(to) * t;
            if (s < 0.0f)
                s = 0.0f;
            r = (r - start) * s + start;
        }
    }
    return r;
}

// cCheckPointSupervisor::VisualiseCPLinks()  (OG 0x004bc860, 0x1c0; PS2 0x002655b0) -- in the editor, draw a yellow
// cylinder three units above the ground from every check point to each of its (up to four) links. Links shorter than
// 0.1 are skipped.
void cCheckPointSupervisor::VisualiseCPLinks()
{
    if (m_numCheckPoints != 0) {
        if (cApplication::GetApp()->IsEditor() != 0) {
            vizSetColour(cRGBA(255, 255, 0, 255));

            for (int i = 1; i <= m_numCheckPoints; i++) {
                cCheckPoint *cp = m_checkPoints[i - 1];
                Vector from = *cp->m_physics->GetPosition();
                from += Vector(0.0f, 3.0f, 0.0f);

                for (int k = 0; k < 4; k++) {
                    int id = cp->m_links[k];
                    if (id != 0 && id <= m_numCheckPoints) {
                        Vector to = *m_checkPoints[id - 1]->m_physics->GetPosition();
                        to += Vector(0.0f, 3.0f, 0.0f);

                        Vector diff = from;
                        diff -= to;
                        float distSq = diff.GetLengthSquared();
                        if (distSq >= 0.01f) {
                            to -= from;
                            to.Normalise();
                            vizAddCylinder(from, to, 0.2f, (float)sqrt(distSq));
                        }
                    }
                }
            }
        }
    }
}

// The runtime-filled 24-byte name buffer at 0x00553888 -- .data, NOT an .rdata literal (a read shows
// non-printable bytes at rest). cRaceManager::InitialiseObject 0x0040ba40 passes the same buffer.

// cCheckPointSupervisor::InitialiseObject()  (OG 0x004bc050, 0xbd bytes; PS2 0x264a20, vtable slot 4) --
// outside the editor, build the lap-timer manager into +0x58 from an sInitCObject descriptor and mark it
// with flag 0x400000; then the cObject base init; then, again outside the editor, run the sub-object's own
// InitialiseObject (its vtable slot 4).
//
// SIZE 0xbd RE-DERIVED AND CONFIRMED CORRECT: `ret` at 0x004bc10c, three `90` bytes, next function
// ShutDownObject at the 16-byte-aligned 0x004bc110.
//
// THE `sub esp,0x64` DECOMPOSES EXACTLY: two 24-byte String24 temporaries plus the 0x34-byte sInitCObject.
// Unlike cRaceManager::InitialiseObject 0x0040ba40 (deferred at 13m) there is NO extra copy here -- the
// descriptor is built in place and its address passed straight to the ctor, which is what makes this the
// cheaper member of the pair to do first.
//
// ARGUMENT EVALUATION ORDER IS WHY THE CTOR TAKES (ctl, name, owner) IN THAT ORDER: MSVC evaluates
// arguments RIGHT-TO-LEFT, so the OG builds the `owner` String24 (from the 0x00553888 buffer) FIRST and the
// `name` String24 ("Lap Timer Manager") SECOND; the member initialisers then run in DECLARATION order,
// giving the head store followed by the two `rep movsd` copies -- name first, owner second. That is exactly
// the OG's sequence, and it is why sInitCObject is declared {ctl, name, owner} rather than any other order.
//
// THE EDITOR GATE IS TESTED TWICE, not cached: the OG calls GetApp()->IsEditor() once before building the
// manager and again after the base init. Both calls are re-issued, matching the twin.
void cCheckPointSupervisor::InitialiseObject()
{
    if (!m_State.flag23) {
        if (cApplication::GetApp()->IsEditor() == 0) {
            sInitCObject init(0, String24("Lap Timer Manager"), String24(""));
            m_lapTimers = new cLapTimerManager(&init);
            m_lapTimers->m_State.SetFlag22(1);
        }
    }
    cObject::InitialiseObject();                    // cObject::InitialiseObject 0x004a2f10
    if (cApplication::GetApp()->IsEditor() == 0)
        m_lapTimers->InitialiseObject();                    // InitialiseObject (vtable slot 4)
}

// cRegisterCheckPoint::cRegisterCheckPoint()  (OG 0x004bccc0, 0x1a bytes; `ret` at 0x004bccd9, then SIX
// `90` before cRegisterCheckPoint::MakeGameObj at 0x004bcce0 -- the +0x20 spacing.)
// ORACLE: LR2.MAP 4502 places gRegisterCheckPoint in `CheckPoint.cpp`, this TU; the .bss line at 23830
// gives the object 0x1c bytes, exactly sizeof(cClassRegistration).
//
// The seventeenth instance of the 0x1a registration idiom, and the EIGHTH in the absolute-addressing
// encoding: `b9 <imm32>` receiver (5B) + `c7 05 <abs32> <imm32>` store (10B). 5+5+5+10+1 == 0x1a.
// The call displacement is FORWARD and TINY (0x004bcccf + 0x531 == 0x004bd200): this TU sits immediately
// below cClassRegistration's own ctor in the image. Direction and magnitude both carry no meaning.
//
// The pushed literal is at 0x0054a424 and READS "cCheckPoint".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// Corroboration independent of the codegen: MakeGameObj at +0x20 opens `push 0x180` (imm32 form), the
// cCheckPoint object size the already-byte-matched factory 0x004bcce0 records.
//
// The SIBLING REGISTRY in this same TU is written directly below (37m).

inline cRegisterCheckPoint::cRegisterCheckPoint()
    : cClassRegistration("cCheckPoint")
{
}

cRegisterCheckPoint gRegisterCheckPoint;    // 0x0067a008
cClassRegistration *pRegisterCheckPoint = &gRegisterCheckPoint;   // 0x0054a3e0

// cRegisterCheckPointSupervisor::cRegisterCheckPointSupervisor()  (OG 0x004bcc20, 0x1a bytes; `ret` at
// 0x004bcc39, then SIX `90` before cRegisterCheckPointSupervisor::MakeGameObj at 0x004bcc40 -- the +0x20
// spacing, CONFIRMED FROM THE BYTES, not assumed from the rule.)
// ORACLE: LR2.MAP 4456 places gRegisterCheckPointSupervisor in `CheckPoint.cpp`, this TU; the .bss line at
// 23829 gives the object 0x1c bytes, exactly sizeof(cClassRegistration).
//
// The eighteenth instance of the 0x1a registration idiom and the NINTH in the absolute-addressing encoding:
// `b9 <imm32>` receiver (5B) + `c7 05 <abs32> <imm32>` store (10B). 5+5+5+10+1 == 0x1a.
// The call displacement is forward and tiny (0x004bcc2f + 0x5d1 == 0x004bd200), like its sibling's.
//
// The pushed literal is at 0x0054a3f8 and READS "cCheckPointSupervisor".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// THE RUNTIME OBJECT ADDRESS IS 0x0067a028, TAKEN FROM `mov ecx,<imm32>` -- NOT from the .bss line. Note it
// is gRegisterCheckPoint (0x0067a008) + 0x20, NOT + 0x1c: the two registry objects in this TU are adjacent
// but PADDED apart, so adjacency does not let you compute one from the other.
//
// **THE VTABLE STORED HERE IS 0x00536228 -- the REGISTRY's own, distinct from cRegisterCheckPoint's
// 0x00536238 and from the PRODUCT class cCheckPointSupervisor's 0x005361d0 recorded in the header.
// SLOTS OF NONE OF THEM WERE READ.**
//
// Corroboration independent of the codegen: MakeGameObj at +0x20 opens `push 0x368` (imm32 form; far outside
// the sign-extended `6a imm8` range), the cCheckPointSupervisor size the byte-matched factory 0x004bcc40
// records.

inline cRegisterCheckPointSupervisor::cRegisterCheckPointSupervisor()
    : cClassRegistration("cCheckPointSupervisor")
{
}

cRegisterCheckPointSupervisor gRegisterCheckPointSupervisor;    // 0x0067a028
cClassRegistration *pRegisterCheckPointSupervisor = &gRegisterCheckPointSupervisor;   // 0x0054a3dc

// cCheckPointObjectInfo::GetCPDir()  (OG 0x004bca80, 0x84; PS2 0x00265940) -- the direction to the next
// checkpoint: m_toCheckPoint, normalised by its known length on first use.
Vector &cCheckPointObjectInfo::GetCPDir()
{
    if (!m_dirNormalised) {
        if (m_nextDistance > 0.001f) {
            float scale = 1.0f / m_nextDistance;
            Vector &dir = m_toCheckPoint;
            dir.x *= scale;
            dir.y *= scale;
            dir.z *= scale;
        } else {
            m_toCheckPoint = Vector(0.0f, 0.0f, 1.0f);
        }
        m_dirNormalised = 1;
    }
    return m_toCheckPoint;
}

// cRegisterCheckPointSupervisor::ConvertInitDataToNewFormat(void*,unsigned int&,int,unsigned int)
// (OG 0x004bcc70, 0x35; PS2 0x00265d30) -- records older than version 2 carry no supervisor name.
int cRegisterCheckPointSupervisor::ConvertInitDataToNewFormat(void *data, unsigned int &, int version, unsigned int)
{
    if (version < 2) {
        sInitCObject *init = (sInitCObject *)data;
        snprintf(init->name.d, std::size(init->name.d), "CP Supervisor %i", init->GetLayer());
        return 1;
    }
    return 0;
}

// cRegisterCheckPoint::ConvertInitDataToNewFormat(void*,unsigned int&,int,unsigned int)
// (OG 0x004bcd10, 0x69; PS2 0x00265c20) -- version 0 records get eight empty names appended.
int cRegisterCheckPoint::ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int avail)
{
    if (version == 0 && size == sizeof(sInitCheckPointV0) && avail >= sizeof(sInitCheckPointV1)) {
        sInitCheckPointV1 *init = (sInitCheckPointV1 *)data;
        for (int i = 0; i < 8; i++)
            init->linkNames[i] = String24();
        size = sizeof(sInitCheckPointV1);
        return 1;
    }
    return 0;
}
