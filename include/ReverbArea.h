#ifndef LR2_REVERBAREA_H
#define LR2_REVERBAREA_H
#include "LayoutCheck.h"

// cReverbArea.cpp — cReverbArea game object (PS2 twin cReverbArea.cpp / cRegisterReverbArea).
// cObject-derived (grand-base cObject, size 0x58); object size 0x8c. Registered into the engine object
// system; the ctor names the object via a String24 default-name copy. Backend base.
//
// ⚠ t540: the ctor FUN_00501b40 / MakeGameObj FUN_00501d80 pair that used to be described here as a
// "PC cluster (factory tail)" of cReverbArea is NOT cReverbArea. Those classes were split out to
// include/SpotLightLinker.h at t1295 [renamed-from] — this header no longer declares them.
// The real cReverbArea trio is ctor 0x0043ce00, scalar-deleting dtor 0x0043ce60 and factory
// 0x0043ced0 (PS2 0x00357800), all on vtable 0x00531188 — and all three are still UNNAMED.

#include "Object.h"     // cObject spine base (0x58, polymorphic; ctor FUN_004a2e20, eObjType FUN_00401410)
#include "String24.h"   // String24 name buffer (ctor-from-const-char* = FUN_004a2130)
#include "Maths.h"

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem — cReverbInit::ShutDownObject resets the reverb

#include "InitCObject.h"
#include "LayerMask.h"

struct cReverbGateway;
// The cReverbArea the gateway is registered with (looked up by the descriptor's owner name).

// sInitReverbGateway -- the gateway's spawn descriptor, as cRegisterReverbGateway::MakeGameObj reads it
// (PC 0x0043cf40, PS2 0x00357280). Type and field names [inferred]; offsets measured from both bodies.
struct sInitReverbGateway : sInitCObject {
    Vector     position;   // +0x34
    Quaternion orient;     // +0x40  -> Matrix: column 0 = width axis, 1 = height axis, 2 = -normal
    float      width;      // +0x50
    float      height;     // +0x54
    int        mode;       // +0x58
};

// Both gateway factories lay out the rectangle in this order. Field names are [inferred].
struct cReverbGateway : cObject {
    // Inlined into cRegisterReverbGateway::MakeGameObj on both platforms (PS2 0x00357280: cObject ctor, vptr,
    // then this body). The vptr store follows the three mem-initialisers (PC 0x0043cfbc).
    inline cReverbGateway(sInitReverbGateway *init);
    virtual ~cReverbGateway();
    int Contains(const Vector &pos);
    int IsCrossed(const Vector &from, const Vector &delta, const Vector &to, float &side); // 0x0043d2d0

    Vector m_position;          // +0x58
    Vector m_corners[4];        // +0x64
    Vector m_normal;            // +0x94
    int m_mode;                 // +0xa0
    float m_maxDistanceSquared; // +0xa4
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    int  UpdateObject(float dt);                   // PS2 0x003577f0
};
LR2_CHECK(sizeof(cReverbGateway) == 0xa8);

// cReverbInit — a small reverb-init game object in cReverbArea.cpp (PC vtable 0x005312a8, object size 0x58).
// ShutDownObject restores the reverb-state field and resets the sound-system reverb (vtable slot 10).
// cReverbArea -- one reverb zone (cObject subclass, size 0x8c; ctor 0x0043ce00, vtable 0x00531188). Only the
// fields this TU reads are modelled. [names inferred]
// sInitReverbArea -- the area's spawn descriptor (PS2 MakeGameObj__19cRegisterReverbAreaFiPv copies +0x34..+0x40
// straight into +0x58..+0x64). Type and field names [inferred].
struct sInitReverbArea : sInitCObject {
    float reverbParamA;    // +0x34
    float reverbParamB;    // +0x38
    int   reverbType;      // +0x3c
    int   belowTerrain;    // +0x40
};

struct cReverbArea : cObject {
    cReverbArea(sInitReverbArea *init);   // 0x0043ce00 (PS2 inlines it into MakeGameObj; PC calls it)
    // Inline (defined in cReverbArea.cpp): its body is expanded into the scalar deleting dtor 0x0043ce60.
    virtual ~cReverbArea();
    float m_reverbParamA;   // +0x58  pushed to the sound system (MasterSetReverb arg 1) on entry
    float m_reverbParamB;   // +0x5c  MasterSetReverb arg 2
    int  m_reverbType;      // +0x60  becomes the manager's current reverb type on entry
    int m_belowTerrain;          // +0x64  compared with the support-point test in GetReverbArea
    int m_numGateways;           // +0x68
    cReverbGateway *m_gateways[8]; // +0x6c  filled by cRegisterReverbGateway::MakeGameObj

    int Contains(const Vector &pos, int belowTerrain);
    int IsCrossed(const Vector &from, const Vector &delta, const Vector &to, float &side);
};
LR2_CHECK(sizeof(cReverbArea) == 0x8c);
LR2_CHECK((unsigned)&((cReverbArea *)0)->m_reverbType == 0x60);

// cReverbGateway's inline ctor (declared above) -- defined after cReverbArea, which it registers with.
inline cReverbGateway::cReverbGateway(sInitReverbGateway *init)
    : cObject(9, init, 0), m_position(init->position), m_mode(init->mode), m_maxDistanceSquared(-1.0f)
{
    Matrix m;
    m = init->orient;
    Vector side;
    m.GetColumn(0, side);
    side *= init->width * 0.5f;
    Vector up;
    m.GetColumn(1, up);
    float halfHeight = init->height * 0.5f;
    up *= halfHeight;
    m.GetColumn(2, m_normal);
    m_normal *= -1.0f;
    m_corners[0] = m_position;
    m_corners[0] += up;
    m_corners[1] = m_corners[0];
    m_corners[0] -= side;
    m_corners[1] += side;
    m_corners[2] = m_position;
    m_corners[2] -= up;
    m_corners[3] = m_corners[2];
    m_corners[2] += side;
    m_corners[3] -= side;
    Vector reach = m_corners[0];
    reach -= m_position;
    reach *= 1.5f;
    m_maxDistanceSquared = reach.GetLengthSquared() + 5.0f;
    if (init->owner.d[0] != 0) {
        unsigned char layer = init->GetLayer();
        cLayerMask mask(layer);
        cReverbArea *area = (cReverbArea *)cObject::GetcObject(init->owner, 1, &mask);
        area->m_gateways[area->m_numGateways] = this;
        area->m_numGateways++;
    }
}

struct cCamera;

// cReverbAreaManager -- the reverb-area manager game object. PS2 ctor cReverbAreaManager(sInitCObject*)
// 0x00356500 + its own vtable (0x003a04d0) => a real cObject subclass; the PC singleton is g_reverbState
// @0x005544bc (formerly typed through a narrower `cReverbHost` view, retired 03.12.2026). Field layout from
// the PC bodies in src/reverb/cReverbArea.cpp. ListenerHasCutToNewPosition flags that the audio listener
// teleported (+0xb4) so the next update re-picks the reverb area without interpolating. [names inferred]
struct cReverbAreaManager : cObject {
    int          m_numAreas;          // +0x58  GetReverbArea loop bound (re-read every iteration)
    cReverbArea *m_areas[8];          // +0x5c
    float        m_defaultParamA;     // +0x7c  float bits (SetDefaultsAndInitialise b); LeaveArea pushes it
    float        m_defaultParamB;     // +0x80  float bits (SetDefaultsAndInitialise c)
    int          m_defaultType;       // +0x84  SetDefaultsAndInitialise a / g_reverbValue
    int          m_curType;           // +0x88  current reverb type (GetReverbType; cReverbInit restores it)
    cReverbArea *m_listenerArea[2];   // +0x8c  area each listener is in (0 = none)
    Vector       m_listenerPos[2];    // +0x94  where each listener was at the last update [inferred]
    cCamera     *m_listeners[2];      // +0xac  world cameras (SetDefaultsAndInitialise snapshots them)
    int          m_listenerCut;       // +0xb4
    int          m_gatewayCount;      // +0xb8  reset to 8
    // ORACLE-ATTESTED, RE-HOMED HERE AT t545 from the invented `cReverbHost::SetReverbParams(int,int,int)`.
    // LR2.MAP: `cReverbAreaManager::SetDefaultsAndInitialise(int,float,float)` @ PS2 0x00356610, 0xa4, and
    // the mangled form `SetDefaultsAndInitialise__18cReverbAreaManagerFiff` fixes the parameter types
    // directly -- `Fiff` is (int, float, float). FIVE STRANDS, the strongest being a ONE-TO-ONE CALL
    // PAIRING: the LR2.MAP call tree has exactly one edge into it, from `InitialiseObject__11cReverbInitFv`,
    // and on PC cReverbInit::InitialiseObject (0x0043dd60) calls 0x0043d7b0 with ecx = g_reverbState, i.e.
    // the receiver is MEASURABLY the manager global @0x005544bc. Also: ret 0xc = 3 stack args; ratio
    // 0x7b/0xa4 = 0.75; and the body sets the three defaults AND THEN initialises (camera snapshot + four
    // flags), which is what the oracle name says and what `SetReverbParams` did not.
    void SetDefaultsAndInitialise(int a, float b, float c);   // 0x0043d7b0 (PS2 0x00356610)
    void ListenerHasCutToNewPosition();   // 0x0043dc30 (PS2 0x356e10)
    cReverbAreaManager(sInitCObject *init);   // 0x0043d720 (PS2 0x356500)
    int  UpdateObject(float dt);            // 0x0043d8d0 (slot 6)
    int  CameraHasJumped(int slot, Vector pos); // 0x0043d870: moved more than two units since the last update
    void Reset();                         // 0x0043d750 (PS2 0x3565b0)
    int  IsOutsideAllAreas(void *cam);    // 0x0043d830 (PS2 0x3566c0)
    void EnterPauseMode();                // 0x0043dba0 (PS2 0x356c10)
    void EnterArea(int slot, void *area); // 0x0043dad0 (PS2 0x356af0)
    void LeaveArea(int slot, int force);  // 0x0043db30 (PS2 0x356b80)
    void ExitPauseMode();                 // 0x0043dbc0 (PS2 0x356c50)
    void SetReverbArea(int slot, void *pos);   // 0x0043dbf0 (PS2 0x356d10)
    // PARAMETER TYPE IS THE ORACLE'S: LR2.MAP demangles
    // GetReverbArea__18cReverbAreaManagerFRC6Vector = (const Vector&). It was written `void *pos` until
    // 2026-09-03 -- and a wrong parameter type is a DIFFERENT MANGLED SYMBOL. A reference emits the same
    // address push as the pointer did, so the one call site (SetReverbArea) only needed a cast. The
    // RETURN type stays unattested (the map demangles parameters only) and is evidenced by the body:
    // the matching area, or 0.
    // ⚠ SetReverbArea below still takes `void *pos` while its own oracle line reads (int, const Vector&).
    // NOT changed here: it is a byte-DONE row, so retyping it would change its mangled label and force a
    // re-bless. Recorded as a separate task.
    void *GetReverbArea(const Vector &pos);    // 0x0043dc40 (PS2 0x356e20)
};
LR2_CHECK((unsigned)&((cReverbAreaManager *)0)->m_areas == 0x5c);
LR2_CHECK((unsigned)&((cReverbAreaManager *)0)->m_curType == 0x88);
LR2_CHECK((unsigned)&((cReverbAreaManager *)0)->m_listeners == 0xac);
LR2_CHECK((unsigned)&((cReverbAreaManager *)0)->m_listenerCut == 0xb4);
// g_reverbState: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
// The init params object @cReverbInit+0x44 (fields +0x4c/+0x50/+0x54 fed to SetReverbParams).
// t545: f50/f54 retyped int -> float to match the oracle's `Fiff`. This is REQUIRED for byte-neutrality,
// not cosmetic: if the callee takes floats while these stay int, the call site gains an int-to-float
// CONVERSION that the OG does not have.
struct sReverbParams : sInitCObject { int f34[6]; int f4c; float f50; float f54; };
LR2_CHECK((unsigned)&((sReverbParams *)0)->f4c == 0x4c);
// A real cObject subclass with no own fields (MakeGameObj allocates 0x58). Its inline ctor, inlined into
// cRegisterReverbInit::MakeGameObj, makes the compiler emit the vtable store (vtable 0x005312a8).
struct cReverbInit : cObject {
    cReverbInit(sInitCObject *init) : cObject(0xa, init, 0) {}
    void ShutDownObject();       // 0x0043dda0 (slot 7) base + restore reverb state + reset the sound reverb
    void InitialiseObject();     // 0x0043dd60 (slot 4) base + push this->0x44 params into the reverb-area manager
};

// t1295: the cSpotLightLinker / sInitSpotLightLinker / cRegisterSpotLightLinker block that
// used to sit here MOVED TO include/SpotLightLinker.h [renamed-from]. t540 proved by vtable
// that those classes belong to the SpotLightLinker.cpp compiland; it corrected their NAMES
// but left them declared in this header and defined in src/reverb/ReverbArea.cpp [renamed-from]
// (that file is cReverbArea.cpp from t1296).
// Nothing in this header refers to them any more.

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterReverbInit;   // 0x00542268  (cReverbArea.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterReverbInit_vt;      // 0x00531298

// Registration pointer(s) the link pass calls GetVersionNum (vtable slot 2) through. NAMES ATTESTED:
// LR2.MAP .sdata of this compiland; the PC slot holds the registration object whose ctor registers
// the class named in the comment.
extern cClassRegistration *pRegisterReverbArea;   // 0x00542260  (cReverbArea.cpp, "cReverbArea")
extern cClassRegistration *pRegisterReverbGateway;   // 0x00542264  (cReverbArea.cpp, "cReverbGateway")

#endif // LR2_REVERBAREA_H
