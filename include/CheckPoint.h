#ifndef LR2_CHECKPOINT_H
#define LR2_CHECKPOINT_H
#include "LayoutCheck.h"
#include "MostRacers.h"

#include "LegoBricks.h"   // cGeneralStatic spine -- the real base InitialiseObject (0x004a3de0)
#include "Maths.h"
#include "InitGeneralStatic.h"

#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)

// CheckPoint.cpp — the race checkpoint / lap-counting system (cCheckPoint / cCheckPointSupervisor /
// cCheckPointObjectInfo). PS2 oracle: CheckPoint.cpp. PC cluster ~0x004bb910-0x004bcf60. Registration:
// cCheckPointSupervisor obj vtable 0x005361d0 (size 0x368), cCheckPoint obj vtable 0x0053617c (size 0x180).
// Checkpoint id lives at cCheckPoint+0xb8; the supervisor keeps a checkpoint pointer array @+0x68.

struct cCheckPoint;
// PAL 0x264850 and PC 0x4bbf60 copy these descriptor fields.
struct sInitCheckPointSupervisor : sInitCObject {
    int lapCheckPoint;   // +0x34 [inferred] lap-line checkpoint id
    int numCheckPoints; // +0x38 [inferred] course checkpoint count
};
struct cGeneralMobile;


#include "Application.h"   // cApplication::GetApp() @0x0049a760 -- the canonical static getter

// (cCPPositionSource retired 2026-12-11: the +0x54 object is cObject::m_physics, and slot 5 is cAtomPhysics::GetPosition.)

struct cLapTimerManager;
struct cLapTimer;
struct cModel;

// cCheckPointObjectInfo -- the per-racer checkpoint/lap record the supervisor keeps for each registered
// object (0x44 bytes). Field layout from the PC ctor/ResetInfo/IncrementLap/RegisterObject bodies
// (03.12.2026). [names inferred unless noted]
struct cCheckPointObjectInfo {
    cGeneralMobile *m_mobile;      // +0x00  the tracked racer
    Vector m_lastPos;              // +0x04  stored racer position used by the crossing test
    int    m_lastCheckPoint;       // +0x10  ID of the most recently crossed checkpoint
    int    m_nextCheckPoint;       // +0x14  selected outgoing checkpoint ID
    float  m_nextDistance;         // +0x18  distance to that checkpoint (zero on crossing)
    Vector m_toCheckPoint;         // +0x1c  displacement from racer to checkpoint centre
    int    m_dirNormalised;        // +0x28  m_toCheckPoint is a unit vector already (GetCPDir) [inferred]
    int    m_lap;                  // +0x2c  lap count (IncrementLap)
    int    m_numLaps;              // +0x30  RegisterObject copies the supervisor's +0x60
    float  m_lapPosition;          // +0x34  fractional position along the lap
    int    m_flags;                // +0x38  1 = checkpoint reached, 2 = first line, 4 = crossed, 8 = lap counted
    int    m_i3c;                  // +0x3c  race position, one-based; zero before the first ranking pass
    cLapTimer *m_timer;            // +0x40  owning lap timer (RegisterObject: cLapTimerManager::GetLapTimer)
    cCheckPointObjectInfo(cGeneralMobile *mobile = 0, int idx = 0);   // 0x004bca20 (PS2 0x2648f0)
    ~cCheckPointObjectInfo();      // 0x00479030 (ICF-folded empty stub)
    // [inferred] name and inline form (body in CheckPoint.cpp): RegisterObject 0x004bc5f7 and ChangeRegisteredObject
    // 0x004bc6cb hold the same store, test and position read; the first copies the stored pointer before it uses it.
    inline void SetMobile(cGeneralMobile *mobile);
    // Names [inferred], in place in cLegoRacer::UpdateObject 0x00448fc0 (PS2 0x00289650 makes a 0/1 value of each test).
    int HasReachedCheckPoint() const { if (m_flags & 1) return 1; return 0; }
    int IsFirstLine() const { if (m_flags & 2) return 1; return 0; }
    int HasCrossedLine() const { if (m_flags & 4) return 1; return 0; }
    int HasCountedLap() const { if (m_flags & 8) return 1; return 0; }
    int IsOnLastLap() const { if (m_lap == m_numLaps) return 1; return 0; }
    int HasFinished() const { if (m_lap > m_numLaps) return 1; return 0; }
    // [inferred] name and inline form: cCheckPointSupervisor::UpdateObject 0x004bc225 stores the 0 before it reads the laps.
    void ClearFlags() { m_flags = 0; }
    Vector &GetCPDir();                         // 0x004bca80 (PS2 0x00265940)
    void IncrementLap(int lapLimit, int wrap);  // 0x004bcba0 (PS2 IncrementLap__21cCheckPointObjectInfoFii)
    void ResetInfo();                           // 0x004bcb10 (PS2 0x002659d0)
};
LR2_CHECK((unsigned)&((cCheckPointObjectInfo *)0)->m_timer == 0x40);
LR2_CHECK(sizeof(cCheckPointObjectInfo) == 0x44);

// A real cObject subclass (03.12.2026; size 0x368 = GetObjectSize). The out-of-line dtor makes the
// compiler emit the vtable restore (0x005361d0) and the reverse m_objects[] element-dtor loop.
struct cCheckPointSupervisor : cObject {
    cLapTimerManager *m_lapTimers;              // +0x58  built by InitialiseObject outside the editor
    int   m_systemReset;                        // +0x5c  ResetCheckPointSystem raises it
    int   m_numLaps;                            // +0x60  copied into each record's +0x30; GetLapTimer arg
    int   m_wrapLaps;                           // +0x64  passed to IncrementLap
    // [inferred], in place in cGameManager::LoadTrack 0x00409c56, which works out the second argument first.
    void SetLaps(int numLaps, int wrapLaps) { m_numLaps = numLaps; m_wrapLaps = wrapLaps; }
    // +0x68: count of registered checkpoints, immediately followed by the checkpoint pointers -- ids are
    // 1-BASED and RegisterCheckPoint writes [this + 0x68 + id*4], i.e. m_checkPoints[id - 1].
    int   m_numCheckPoints;                     // +0x68
    cCheckPoint *m_checkPoints[50];             // +0x6c
    int   m_lapCheckPoint;                      // +0x134 id of the lap-line checkpoint (CalculateLapLinePos)
    int   m_numObjects;                         // +0x138 registered records
    int   m_numRacers;                          // +0x13c RegisterObject(flag != 0) count
    cCheckPointObjectInfo m_objects[MOST_RACERS]; // +0x140 (stride 0x44)
    int   m_numFinished;                        // +0x360 records past their lap limit
    int   _unk364;                              // +0x364
    cCheckPointSupervisor(sInitCheckPointSupervisor &init);   // 0x004bbf60
    virtual ~cCheckPointSupervisor();           // ??_G 0x004bc000 compiler-generated; 0x004bc020 (vtable 0x005361d0)
    // 0x004bc050 (slot 4; PS2 InitialiseObject__21cCheckPointSupervisorFv 0x264a20) -- outside the
    // editor, build the lap-timer manager into +0x58 from an sInitCObject descriptor; then the cObject
    // base init; then (again outside the editor) run the sub-object own InitialiseObject.
    void InitialiseObject();
    virtual int  GetObjectSize() { return 0x368; }                       // 0x004bbff0  return 0x368
    void ShutDownObject();                      // 0x004bc110 (slot 7) editor-gated sub-obj shutdown + base + sub-obj delete
    void RegisterCheckPoint(cCheckPoint *cp);   // 0x004bc580  checkpoints[cp->id] = cp
    // [inferred] The record of a registered object, or 0 (inlined in cHUD::StartHUD 0x0042f490).
    cCheckPointObjectInfo *GetObjectInfo(cGeneralMobile *mobile)
    {
        for (int i = 0; i < m_numObjects; i++)
            if (m_objects[i].m_mobile == mobile)
                return &m_objects[i];
        return 0;
    }
    cCheckPointObjectInfo *RegisterObject(cGeneralMobile *obj, int flag);  // 0x004bc5a0  find-or-append the object's info record
    void ResetCheckPointSystem();               // 0x004bc160 (PS2 0x264c50) reset every object-info record + flags
    static int VisualisationOn;                 // PAL map names this class static
    virtual int UpdateObject(float dt);             // 0x004bc1c0  UpdateObject(float), cObject virtual slot 6
    void ResetTimers();                         // 0x004bc700  clear each registered object's timer fields
    // 0x004bc860 (PS2 VisualiseCPLinks__21cCheckPointSupervisorFv @0x2655b0) -- editor-only debug
    // draw: a yellow cylinder from each checkpoint to each of its (up to 4) linked checkpoints.
    void VisualiseCPLinks();
    // Lap-line interpolant between two checkpoints. PS2 CalculateLapLinePos__21cCheckPointSupervisorFiifi.
    float CalculateLapLinePos(int from, int to, float t, int flag);   // 0x004bc7a0
    void StartTimers();                         // 0x004bc760  un-pause each registered object's timer
    void ChangeRegisteredObject(cGeneralMobile *from, cGeneralMobile *to);  // 0x004bc690
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    int  ReInitialisable() { return 0; }                        // PS2 0x00265b30
    void UnRegisterObject(cGeneralMobile *);                            // LR2.MAP, unused; return type [inferred]
};

LR2_CHECK((unsigned)&((cCheckPointSupervisor *)0)->m_objects == 0x140);
LR2_CHECK(sizeof(cCheckPointSupervisor) == 0x368 + MORE_RACERS * 0x44);

// cCheckPoint -- a cGeneralStatic (0xb4) subclass, size 0x180 (GetObjectSize). [names inferred]
// Course descriptor and runtime object copy this polygon as one value (PC 0x004bb9f0).
// The PAL constructor copies ten vertices between the vertex count and the plane normal.
struct sCheckPointPolygon {             // [inferred]
    int vertexCount;
    Vector vertices[10];
    Vector normal;
    Vector centre;
};
LR2_CHECK(sizeof(sCheckPointPolygon) == 0x94);

struct sInitCheckPoint : sInitGeneralStatic {
    int id;                             // +0xdc
    int links[4];                       // +0xe0
    float linkWeights[4];               // +0xf0
    float linePos;                      // +0x100
    sCheckPointPolygon polygon;         // +0x104
    float radius;                       // +0x198
};
// A check point record as version 0 stored it, and the size the converter brings it up to.
// Struct and member names [inferred]; the sizes are the converter's 0x3c and 0xfc.
struct sInitCheckPointV0 : sInitCObject {
    int field34;
    int field38;
};
struct sInitCheckPointV1 : sInitCheckPointV0 {
    String24 linkNames[8];              // +0x3c
};
LR2_CHECK(sizeof(sInitCheckPointV1) == 0xfc);
LR2_CHECK((unsigned)&((sInitCheckPoint *)0)->polygon == 0x104);
LR2_CHECK(sizeof(sInitCheckPoint) == 0x19c);

struct cCheckPoint : cGeneralStatic {
    cCheckPointSupervisor *m_supervisor;         // +0xb4  owning supervisor, resolved from the course descriptor
    int    m_id;                                // +0xb8  1-based id (RegisterCheckPoint)
    int    m_links[4];                          // +0xbc  linked checkpoint ids (0 = none)
    float  m_linkWeights[4];                    // +0xcc  per-link decay (CalculateLapLinePos)
    float  m_linePos;                           // +0xdc  position along the lap line
    // Weight of the link to checkpoint `id`. Name and inline form [inferred] from CalculateLapLinePos 0x004bc7a0
    // (PS2 0x002654b0 has the same scan inlined).
    float GetLinkWeight(int id) const
    {
        int i;
        for (i = 0; i < 4; i++)
            if (m_links[i] == id)
                break;
        return m_linkWeights[i];
    }
    sCheckPointPolygon m_polygon;               // +0xe0
    float  m_radius;                            // +0x174
    cModel *m_savedModel;                       // +0x178 render model saved at init, restored at shutdown
    cModel *m_savedModel2;                      // +0x17c
    cCheckPoint(sInitCheckPoint &init);         // 0x004bb9f0
    virtual int GetObjectSize() { return sizeof(cCheckPoint); }                       // 0x004bbb00  return 0x180
    virtual void InitialiseObject();                    // 0x004bbb10  (vtable slot 4): base init + flags + helper
    virtual void ShutDownObject();                      // 0x004bbb50  restore the saved render model, tail-call teardown
    int DoObjectToCPCheck(const cCheckPointObjectInfo *info, float dt, float &distanceSquared); // 0x004bbb70
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    int  ReInitialisable() { return 1; }                        // PS2 0x00265bc0
};
LR2_CHECK((unsigned)&((cCheckPoint *)0)->m_id == 0xb8);
LR2_CHECK((unsigned)&((cCheckPoint *)0)->m_linePos == 0xdc);
LR2_CHECK((unsigned)&((cCheckPoint *)0)->m_polygon.vertices == 0xe4);
LR2_CHECK((unsigned)&((cCheckPoint *)0)->m_polygon.normal == 0x15c);
LR2_CHECK((unsigned)&((cCheckPoint *)0)->m_radius == 0x174);
LR2_CHECK(sizeof(cCheckPoint) == 0x180);

#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// BOTH registries in this TU derive from cClassRegistration. Each file-scope initializer runs the base
// ctor with its class name and then overwrites the base vtable with its own. The two ctor declarations
// were added together (37l) because CheckPoint.h has TWO includers -- src/checkpoint and src/racer -- so
// one header edit re-gates both dirs and a second edit would cost the same again.
struct cRegisterCheckPoint : cClassRegistration {
    cRegisterCheckPoint();                                     // 0x004bccc0  initializer; "cCheckPoint"
                                                               // @0x0054a424, obj @0x0067a008, vt 0x00536238
    void *MakeGameObj(int version, void *initData);            // 0x004bcce0  new(0x180) + cCheckPoint ctor
    int   ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int avail);   // 0x004bcd10
};

struct cRegisterCheckPointSupervisor : cClassRegistration {
    cRegisterCheckPointSupervisor();            // 0x004bcc20 [DECLARED-ONLY as of 37l; initialiser not yet
                                                //  decoded -- expected at FACTORY-0x20, NOT yet confirmed]
    int GetVersionNum();                        // 0x004ba110  return 3
    void *MakeGameObj(int version, void *initData);           // 0x004bcc40  new(0x368) + supervisor ctor
    int   ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int avail);   // 0x004bcc70
};

// The registries' compiler-emitted vtables: address claims only (reloc_target_check); no slots read.
extern int cRegisterCheckPoint_vt;             // 0x00536238
extern int cRegisterCheckPointSupervisor_vt;   // 0x00536228

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterCheckPoint;   // 0x0054a3e0  (CheckPoint.cpp)
extern cClassRegistration *pRegisterCheckPointSupervisor;   // 0x0054a3dc  (CheckPoint.cpp)

#endif // LR2_CHECKPOINT_H
