// AI System.cpp — cAISupervisor / cAIQuad / cAISection / cKillBox (race-line AI navigation objects). PS2 twin
// AI System.cpp. Each anchored by its unique GetObjectSize = `mov eax,<size>; ret` (single vtable ref -> no ICF
// fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef AISYSTEM_H
#define AISYSTEM_H
#include "LayoutCheck.h"

#include "ControlData.h"
#include "Renderer.h"   // cRenderer spine + the attested singleton gpRenderer (0x00549dfc)

#include "RenderObject.h"   // cRenderObject spine (ShutDown 0x004a9b40 / Initialise 0x004a9880)

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

void operator delete(void *p);                   // 0x004a41b0

#include "String24.h"   // String24 value type + its const char* ctor (0x004a2130)
#include "ClassRegistration.h"   // cClassRegistration -- the attested base of every cRegisterX factory
struct cGeneralMobile;
// The global object registry. The OG sets the receiver with `mov ecx,0x0067a1cc` -- the immediate
// ITSELF -- so this is an OBJECT AT that address, not a pointer to one. Uniquely named: the canonical
// cClassRegister lives in LoadWorld.h and redefining that name here would trip the dup-type ratchet.
// The object-registry singleton @0x0067a1cc is cClassRegister (include/LoadWorld.h); LR2.MAP attests
// cClassRegister::ObjectFactory (ClassRegister.cpp) as the ONLY class with that method name. This header's
// cAIClassRegister view duplicated BOTH the object and the method (alias collapse 2026-07-30).
#include "LoadWorld.h"   // cClassRegister + g_classRegister @0x0067a1cc (no cycle: LoadWorld.h pulls only LayerMask/String24/Object) // 0x004bd1b0

// The AI-object type name the init record carries (a global name buffer @0x00553888).


// cAIQuad::ShutDownObject callees — uniquely-named declared-only views (stay clear of the dup-type ratchet;
// cRenderer/cRenderObject/cApplication are owned by their own headers). All reloc-masked.
#include "Application.h"   // cApplication::GetApp() @0x0049a760 -- the canonical static getter
extern short g_AIQuadMaterial;   // 0x00679bc4 (PS2 uGpffff9908) shared quad material handle (16-bit, movsx)
extern short g_AIQuadTexture;    // 0x00679c44 (PS2 uGpffff990c) shared quad texture handle (16-bit, movsx)

// The spawn record of a cAISupervisor: what its ctor and InitialiseObject copy. Field names [inferred],
// after the members they fill.
struct sInitAISupervisor : sInitCObject {
    int m_i864;                      // +0x34
    int m_i460;                      // +0x38
    int m_i45c;                      // +0x3c
    int m_i58;                       // +0x40
};
struct cGeneralMobile;
struct cAISection;
struct Vector;   // Maths.h — only referenced (incomplete type suffices for the reference parameter below)
// cAIObject -- the AI base that cCarAIObject and cBonusAIObject both derive from. PROMOTED here
// 2026-08-01 from a .cpp-LOCAL definition in src/bonusgame/BonusgameAI.cpp; a second copy was
// briefly added to CarAI.h before the dup ratchet caught it. The class and this method's placement
// on it are ATTESTED, not inferred: the twins of BOTH consumers mangle the call as
// FindQuadrant__9cAIObjectFRC6VectorRC6VectorRC6Vector while passing the DERIVED object's `this`.
// LAYOUT ADDED 30.11.2026 (AI System.cpp raw cleanup) from cAISupervisor::GetAIObject (owner @+0x58) and
// ChangeRegisteredObject (re-point the owner, clear 32 three-dword entries @+0x74..+0x1f3 and the count
// @+0x1f4). The cObject base is attested by the chain cBonusAIObject : cLegoAIObject : cAIObject : cObject
// (BonusAIObject.h). Member names [inferred].
// `c` RETYPED 02.12.2026 (Car AI.cpp raw cleanup): cCarAIObject::UseStealth reads c->+4->+8, i.e.
// cAtomPhysics::m_owner then cObject::m_State.m_flags, and UpdateLockedState compares c against the
// tracked percept body @+0x284 (itself dispatched through cAtomPhysics-style slot 5 GetPos). a/b untouched.
struct sAITargetSlot {
    float m_distance;                           // +0x00  UseThunderball compares it with 4096.0f [inferred]
    float m_cosAngle;                           // +0x04  cos of the angle between our forward axis and the
                                                //        target (PerceiveEnvironment 0x004b6fa0; 0 when level)
    cAtomPhysics *c;                            // +0x08  the perceived physics body [inferred]
};
// +0x5c..+0x73 ADDED 02.12.2026 (Car AI.cpp raw cleanup). +0x60 is the supervisor that registered the
// object (cAISupervisor::RegisterObject stores `this` there); +0x68/+0x6c are the (section, node) pair
// handed to cAISupervisor::FindWhereIAm / FindNextPoint / IsPointInFront. Names [inferred].
struct cAISupervisor;
// __declspec(novtable) (17.12.2026, ai-base-ctor-inline / carai-novtable-bases): the PC exe holds vtables only
// for the four leaf AI classes (Berg 0x00531f30, Bonus 0x00531fd4, Car 0x00532180, Mech 0x0053226c) and none
// for cAIObject or cLegoAIObject, while PS2 has __vt__9cAIObject / __vt__13cLegoAIObject. The PC ctors
// (0x00453480/0x00455ca0/0x00459910) call ClearData with no base vptr stored first, and the Car dtor stores
// only its own vptr, where the PS2 dtor stores all three. The category stays a plain int down the chain,
// so the eObjType tag is built once in cObject's argument slot (same as the DONE `cObject(9, init, 0)` callers).
struct __declspec(novtable) cAIObject : cObject {
    // The AI-family bases pass their object category and spawn descriptor through to cObject.
    // This inline constructor is used by cLegoAIObject's base chain; no separate PC body is present.
    cAIObject(int type, sInitCObject *init);
    cGeneralMobile *m_mobile;                   // +0x58  the mobile this AI drives (GetAIObject's key)
    cControlData    m_control;                  // +0x5c  PAL Mech factory calls ClearData here
    cAISupervisor  *m_supervisor;               // +0x60
    int             _unk64;                     // +0x64  not touched by any reconstructed body yet
    cAISection     *m_section;                  // +0x68  current racing-line section
    int             m_sectionNode;              // +0x6c  node index within m_section
    float           m_perceptionRange;          // +0x70  Mech ResetObject sets 1400; ExaminePerception compares half this range
    sAITargetSlot   m_targets[32];              // +0x74..+0x1f3
    int             m_numTargets;               // +0x1f4
    // Both virtuals appear immediately after the cObject slots in the PAL cAIObject table.
    virtual void ResetObject();                 // slot 20
    virtual int GetObjectSize();                // slot 21
    // 0x004b73d0 -- classify `to` into one of four quadrants of the (axes, up) frame.
    int FindQuadrant(const Vector &axes, const Vector &to, const Vector &up);
    // 0x004b7250 (PS2 ApproxCollisionPredict__9cAIObjectFR6Vectorf) -- NAMED 2026-08-01 from the
    // cCarAIObject::DoCheckpointInteraction twin. Cheap time-to-impact estimate against a target at
    // `at` with the given radius; the caller clamps the result to 1.0 and treats <0.8 as 'will miss'.
    float ApproxCollisionPredict(Vector &at, float radius);
    // 0x004b6fa0 (PS2 PerceiveEnvironment__9cAIObjectFv, 0x2ac bytes). Full percept
    // sweep; cCarAIObject::UpdateObject drives it once every 250 frames.
    void PerceiveEnvironment();
};

// PS2 inlines this into every factory (cRegisterCarAIObject::MakeGameObj 0x281500): cObject ctor, the
// cAIObject vptr, then ClearData on the controller block, before the derived vptrs.
inline cAIObject::cAIObject(int type, sInitCObject *init)
    : cObject(type, init, 0)
{
}

// LAYOUT ADDED 30.11.2026 (AI System.cpp raw cleanup), sizeof 0x90c (GetObjectSize). Offsets from
// InitialiseObject 0x004b6060 / RegisterAISection / RecurseDistToSection / GetAIObject. Section ids are
// 1-BASED: section `id` lives at m_sections[id - 1] (the PC spells it both `+0x58 + id*4` and
// `+0x5c + (id-1)*4`). Names [inferred].
struct cAISupervisor : cObject {
    int         m_i58;                           // +0x58  section count from init+0x40 (FindWhereIAm)
    cAISection *m_sections[0x100];               // +0x5c..+0x45b
    int         m_i45c;                          // +0x45c init+0x3c
    int         m_i460;                          // +0x460 init+0x38
    char        _pad464[0x864 - 0x464];          // +0x464
    int         m_i864;                          // +0x864 init+0x34
    float       m_scores[8];                     // +0x868 AdvanceSection per-link score scratch (pre-filled -1.0f) [name inferred]
    int         m_i888;                          // +0x888 cleared by InitialiseObject
    cAIObject  *m_objects[0x20];                 // +0x88c registered AI objects (RegisterObject)

    // [inferred] name: a section from its id, which counts from 1.
    cAISection *GetSection(int id) const { return m_sections[id - 1]; }

    cAISupervisor(sInitAISupervisor &init);      // 0x004b5ff0
    virtual int  GetObjectSize() { return 0x90c; }                        // 0x004b6050 (PS2 cAISupervisor::GetObjectSize) -- return 0x90c
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void InitialiseObject();                     // 0x004b6060  copy init fields + zero the two arrays
    int  UpdateObject(float dt);                 // slot 6, 0x004047a0 (folded)
    void RegisterAISection(void *sec);           // 0x004b60c0  sections[sec->f5c] = sec
    void *GetAIObject(cGeneralMobile *mobile);   // 0x004b61f0  objects[]@+0x88c (32) whose +0x58 == mobile
    void SetAIObjectSleeping(cGeneralMobile *mobile, int sleeping);        // 0x00489970 [DONE base — empty stub]
    void ChangeRegisteredObject(cGeneralMobile *from, cGeneralMobile *to); // 0x004b61b0 [DONE base]
    void FindWhereIAm(cAISection **sec, int *idx, const Vector &pos);      // 0x004b6930 [declared-only; PS2 sig FindWhereIAm(cAISection**,int*,const Vector&)]
    // 0x004b6a60 (PS2 IsPointInFront__13cAISupervisorFP10cAISectioniP10cAISectioniii) -- NAMED
    // 2026-08-01 from the cCarAIObject::CheckpointTest twin. Is the (sec,idx) point ahead of
    // (fromSec,fromIdx) along the racing line, searching in the given direction?
    int  IsPointInFront(cAISection *fromSec, int fromIdx, cAISection *sec, int idx,
                        int backwards, int flag);
    // Depth-limited walk from `cur` to `target` over the section link graph; returns the hop count, or
    // 10000 when unreachable/too deep. PS2 RecurseDistToSection(cAISection*,cAISection*,int,int) 0x2c4510.
    int  RecurseDistToSection(cAISection *cur, cAISection *target, int dist, int depth);  // 0x004b66f0
    // Link depth (<= 5) from `cur` to a section that names `target` in its forward / backward link list;
    // 9 when not found. PS2 RecurseIPIFForward/Backward__13cAISupervisorFP10cAISectionT1i 0x2c4af0 / 0x2c4be0.
    int  RecurseIPIFForward(cAISection *cur, cAISection *target, int depth);   // 0x004b6b30
    int  RecurseIPIFBackward(cAISection *cur, cAISection *target, int depth);  // 0x004b6bc0
    // 0x004b6450 (PS2 AdvanceSection__13cAISupervisorFRP10cAISectionRC6VectorR6VectoriiP14cGeneralMobile
    // @0x2c4160). Pick the next section to advance into: score each live link of *sec and write the
    // winner back through it. `ret 0x18` = six stack args, which pins the signature.
    void AdvanceSection(cAISection *&sec, const Vector &a, Vector &dir, int mode, int flag,
                        cGeneralMobile *mobile);   // 0x004b6450
    // 0x004b60d0 (PS2 RegisterObject__14cAISupervisorFP14cGeneralMobile8String24i 0x002c3c80).
    // `ret 0x20` = 4 + 24 + 4, which confirms the String24 is passed BY VALUE.
    void *RegisterObject(cGeneralMobile *mobile, String24 name, int flag);
    // 0x004b6230 (PS2 FindNextPoint__13cAISupervisorFRP10cAISectionRiRK6VectorR6VectoriiP14cGeneralMobile
    // @0x2c3f10) [declared-only]. CALLED BY-ADDRESS ATTESTATION: exactly five call sites on each side,
    // one of them 0x0045642e inside cCarAIObject::UpdateObject. The callee ends `ret 0x1C` = SEVEN dwords,
    // which pins this arity (its sibling GetAverageCurve ends ret 0x24 for nine).
    void FindNextPoint(cAISection **sec, int *idx, const Vector &pos, Vector &dir,
                       int reverse, int rage, cGeneralMobile *mobile);
    // PC 0x004b67f0, PAL 0x002c46a0. The last Vector is passed by value.
    void GetAverageCurve(cAISection **sec, int *idx, const Vector &pos, int forwards,
                         Vector &dir, int advanceMode, Vector heading);
};
LR2_CHECK(offsetof(cAISupervisor, m_objects) == 0x88c);
LR2_CHECK(sizeof(cAISupervisor) == 0x90c);
LR2_CHECK(offsetof(cAIObject, m_numTargets) == 0x1f4);
LR2_CHECK(offsetof(cAIObject, m_section) == 0x68);
LR2_CHECK(offsetof(cAIObject, m_targets) == 0x74);
// cRegisterAISupervisor — object-registry factory for cAISupervisor (PS2 cRegisterAISupervisor, AI System.cpp).
// The cClassRegistration BASE is proved by the file-scope initialiser at 0x004b6c60, which sets ecx to the
// global 0x00679c28, calls cClassRegistration::cClassRegistration 0x004bd200 with the string "cAISupervisor",
// then stores the registry vtable 0x00535e68 at +0. Adding the base did NOT disturb MakeGameObj (re-matched
// byte-identical afterwards) -- it reads no member and so never touches the layout.
struct cRegisterAISupervisor : cClassRegistration {
    cRegisterAISupervisor();                          // 0x004b6c60  the file-scope initializer
    int   GetVersionNum() { return 3; }               // folded onto 0x004ba110 (PS2 multidef)
    void *MakeGameObj(int version, void *initData);   // 0x004b6c80  new(0x90c) + cAISupervisor ctor
    int   ConvertInitDataToNewFormat(void *data, unsigned int &size, int version,
                                     unsigned int avail);   // 0x004b6cb0  slot 3
};

// cKillSphereSupervisor — AI System.cpp game object (size 0x258); ctor 0x004b5460, factory 0x004b6f70.
// Holds two fixed 0x40-slot pointer arrays: spheres[]@+0x58, boxes[]@+0x158.
struct cKillSphere;
struct cKillBox;
struct cKillSphereSupervisor : cObject {
    // 30.11.2026: real members (were reached as this+0x58 / this+0x158).
    cKillSphere *m_spheres[0x40];     // +0x58
    cKillBox    *m_boxes[0x40];       // +0x158

    cKillSphereSupervisor(sInitCObject &init);  // 0x004b5460 (PS2 0x002c2da0)
    void InitialiseObject();          // 0x004b5490  zero both slot arrays + base init
    void ShutDownObject();            // 0x004b54c0  shut down every live entry (slot 7) + base teardown
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void AddSphere(void *s);          // 0x004b5510  store into first empty spheres[] slot
    void AddBox(void *b);             // 0x004b5540  store into first empty boxes[] slot
    void RemoveSphere(void *s);       // 0x004b5570  clear matching spheres[] slot
    void RemoveBox(void *b);          // 0x004b5590  clear matching boxes[] slot
    int  TestPosition(const Vector &pos);  // 0x004b55c0  is pos inside any live sphere or box?
};
// The cClassRegistration BASE is proved by the file-scope initialiser at 0x004b6f50: it pushes the string
// at 0x0054a288 ("cKillSphereSupervisor"), sets ecx to the global 0x00679be8, calls 0x004bd200, and stores
// the registry vtable 0x00535f60 at +0. Oracle attests __vt__29cRegisterKillSphereSupervisor.
struct cRegisterKillSphereSupervisor : cClassRegistration {
    cRegisterKillSphereSupervisor();                  // 0x004b6f50  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004b6f70  new(0x258) + cKillSphereSupervisor ctor
};

// cRegisterKillSphere / cRegisterKillBox -- object-registry factories for cKillSphere / cKillBox (PS2
// cRegisterKillSphere / cRegisterKillBox, AI System.cpp). NEW STRUCTS: the oracle attests both classes
// (__vt__19cRegisterKillSphere, __vt__16cRegisterKillBox, and both MakeGameObj symbols), but neither was
// declared here before. Only the ctor is declared -- MakeGameObj 0x004b6df0 / 0x004b6ea0 are rowed
// IDENTIFIED with no src, i.e. not yet reconstructed, so declaring them would overstate what exists.
struct cRegisterKillSphere : cClassRegistration {
    cRegisterKillSphere();                            // 0x004b6dd0  "cKillSphere" / 0x00679bc8 / vt 0x00535e98
    void *MakeGameObj(int version, void *initData);   // 0x004b6df0  vtable slot 1
};
struct cRegisterKillBox : cClassRegistration {
    cRegisterKillBox();                               // 0x004b6e80  "cKillBox" / 0x00679b88 / vt 0x00535efc
    void *MakeGameObj(int version, void *initData);   // 0x004b6ea0  vtable slot 1
};

// cKillSphere — a kill-volume game object. On ShutDownObject (outside the editor) it finds the supervisor by
// name and unregisters itself. cObject::GetcObject(name, mode, layer) resolves a named object (0x004a37f0).
#include "String24.h"   // 24-byte name buffer + its const-char* ctor (the supervisor's lookup name)
#include "Maths.h"   // Vector -- cKillSphere / cKillBox embed their centre
#include "SplinePoint.h"   // sSplinePoint -- cAIQuad corners
// 30.11.2026: cObject base + the fields TestPosition / UpdateObject / PointInBox read (centre @+0x58 on
// both; sphere radius @+0x64 (drawn) and radius^2 @+0x68 (tested); box half-extents @+0x70..+0x78 and
// the editor-only corner buffer @+0x80, sizeof 0x84 per GetObjectSize). Names [inferred].
struct sInitKillSphere : sInitCObject {     // [inferred]
    Vector centre;                   // +0x34
    float  radius;                   // +0x40
};
struct cKillSphere : cObject {
    cKillSphere(sInitKillSphere *init)
        : cObject(9, init, 0)
    {
        m_centre = init->centre;
        m_radius = init->radius;
        m_radiusSq = m_radius * m_radius;
        m_layer = init->control.m_layer;
    }
    Vector m_centre;                 // +0x58
    float  m_radius;                 // +0x64  drawn by UpdateObject
    float  m_radiusSq;               // +0x68  tested by cKillSphereSupervisor::TestPosition
    unsigned char m_layer;           // +0x6c

    // 0x004b5020 (slot 4; PS2 InitialiseObject__11cKillSphereFv 0x002c2820). The MIRROR of ShutDownObject:
    // outside the editor it REGISTERS with the supervisor (AddSphere) and sets the active bit; inside the
    // editor it clears that bit instead. Both paths then run the cObject base init.
    void InitialiseObject();
    void ShutDownObject();       // 0x004b50a0 (slot 7) base + (non-editor) unregister from the kill-sphere supervisor
    // 0x004b50f0 (slot 6; PS2 UpdateObject__11cKillSphereFf 0x002c2990). EDITOR-ONLY: draws the kill volume
    // as a translucent sphere. Does nothing at all in a retail run -- returns 0 either way.
    int  UpdateObject(float dt);
};

#include "MemorySystem.h"   // cMemorySystem::GetMemorySys / FreeMemory — cKillBox::ShutDownObject (editor buffer free)
// cRegisterAIQuad — object-registry factory for cAIQuad (PS2 cRegisterAIQuad, AI System.cpp).
// Base proved by the initialiser at 0x004b6d70: string 0x00549890 ("cAIQuad"), global 0x00679ba8,
// call 0x004bd200, registry vtable 0x00535e88 stored at +0.
struct cRegisterAIQuad : cClassRegistration {
    cRegisterAIQuad();                                // 0x004b6d70  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004b6d90  new(0xc0) + cAIQuad ctor
};
// cAIQuad — AI nav quad (cObject-derived, vtable 0x00535dc0, registered "cAIQuad"@0x549890, ctor 0x004b57f0).
struct sInitAIQuad : sInitCObject {
    Vector corners[4];                   // +0x34 [inferred]
    Vector direction;                    // +0x64 [inferred]
    char   _pad70[0x96 - 0x70];
    short  speed;                        // +0x96  percent; InitialiseObject turns an old 1 into 100 [inferred]
};
// 30.11.2026: real cObject base, so ~cAIQuad() is the compiler's (vptr restore + tail-jump to ~cObject),
// replacing the hand-written RealDtor. The 0x58..0xc0 span is not modelled yet.
struct cModel;
struct cAIQuad : cObject {
    // LAYOUT 10.12.2026 from MakeModel 0x004b5a60: the editor debug-quad model it fills (+0x58) and the four
    // corner positions it copies into the vertex buffer (+0x5c/+0x68/+0x74/+0x80). sizeof 0xc0 = GetObjectSize.
    cModel *m_model;                     // +0x58 [name inferred]
    sSplinePoint m_corners[4];           // +0x5c [name inferred]
    Vector  m_direction;                 // +0x8c  copied from init +0x64 [inferred]
    char    _pad98[0xc0 - 0x98];
    cAIQuad(sInitAIQuad *init);          // 0x004b57f0 (LR2.MAP takes the record by pointer)
    void  InitialiseObject();            // 0x004b5880 (PS2 0x002c3390, slot 4)
    virtual int   GetObjectSize() { return 0xc0; }               // 0x004b5850 (PS2 cAIQuad::GetObjectSize) -- return 0xc0
    virtual ~cAIQuad();                  // ??_G 0x004b5860 compiler-generated; 0x004b5a50  (virtual via cObject: vtable 0x535dc0 restore + jmp 0x4a2ed0)
    void  ShutDownObject();              // 0x004b59f0 (slot 7) editor-gated render-object teardown + base shutdown
    void  MakeModel();                   // 0x004b5a60 (PS2 MakeModel__7cAIQuadFv 0x002C3620) build the editor debug quad model
};
LR2_CHECK(sizeof(cAIQuad) == 0xc0);
struct sInitAISection;
// 30.11.2026: cObject base + the section header (id @+0x5c, used 1-based by cAISupervisor::m_sections;
// up to 8 forward link ids @+0x60 (0 terminates), 8 more @+0x80 -- RecurseDistToSection / AdvanceSection).
// sizeof 0x1c8 per GetObjectSize; the rest is not modelled yet. Names [inferred].
struct cAISection : cObject {
    void *m_obj58;                   // +0x58  InitialiseObject: GetcObject(init name)
    int   m_id;                      // +0x5c  1-based section id
    int   m_links[8];                // +0x60
    int   m_links2[8];               // +0x80
    // +0xa0.. ADDED 02.12.2026 (Car AI.cpp raw cleanup): cCarAIObject::IAmStuckHelpMe / UpdateObject index
    // a node record at +0xa8 + idx*0x24. PAL InitialiseObject 0x002c3200 copies eight 36-byte records,
    // with two 16-bit fields at the end of each. Names [inferred].
    short   m_sA0;                   // +0xa0  copied from init +0x78 (PS2 halfword copy) [meaning TODO]
    short   m_sA2;                   // +0xa2  copied from init +0x7a
    float   m_fA4;                   // +0xa4  read as a float by cCarAIObject::UpdateObject [meaning TODO]
    struct sAINode {
        Vector pos;                  // +0x00
        Vector dir;                  // +0x0c
        float  leftWidth;            // +0x18  [inferred] DecideWhereToGo divides signed offset by side width
        float  rightWidth;           // +0x1c  [inferred] when running forwards, negative offset uses this side
        unsigned short slowdown;     // +0x20  [inferred] percent used to lower the corner speed limits
        unsigned short _unk22;       // +0x22
    } m_nodes[8];                    // +0xa8..+0x1c7

    // [inferred] name and inline form: the links in use, the list ends at the first 0.
    int GetNumLinks() const
    {
        int n;
        for (n = 0; n < 8; n++)
            if (m_links[n] == 0)
                break;
        return n;
    }

    // [inferred] name: the same over the links backwards.
    int GetNumLinks2() const
    {
        int n;
        for (n = 0; n < 8; n++)
            if (m_links2[n] == 0)
                break;
        return n;
    }

    cAISection(sInitAISection &init);            // 0x004b5680
    virtual int GetObjectSize() { return 0x1c8; }                         // 0x004b56d0 (PS2 cAISection::GetObjectSize) -- return 0x1c8
    // 0x004b56e0, 0xee bytes (re-derived 06.12.2026): ends at the `c3` at 0x004b57cd. The `jmp` at
    // 0x004b57d0 is the separate static-initializer thunk row (-> 0x004b57e0), not part of this body.
    void InitialiseObject();                     // 0x004b56e0
};
// sInitAISection -- the spawn block cAISection::InitialiseObject copies from (m_objInit). Offsets from
// PS2 InitialiseObject__10cAISectionFv 0x2c3200 / PC 0x004b56e0. Names [inferred].
struct sInitAISection : sInitCObject {
    int   id;                        // +0x34
    int   links[8];                  // +0x38
    int   links2[8];                 // +0x58
    short sA0;                       // +0x78
    short sA2;                       // +0x7a
    float fA4;                       // +0x7c
    cAISection::sAINode nodes[8];    // +0x80
};
LR2_CHECK(offsetof(sInitAISection, nodes) == 0x80);
LR2_CHECK(offsetof(cAISection, m_nodes) == 0xa8);
LR2_CHECK(sizeof(cAISection::sAINode) == 0x24);
LR2_CHECK(sizeof(cAISection) == 0x1c8);
// cRegisterAISection -- object-registry factory for cAISection (PS2 cRegisterAISection, AI System.cpp).
// Anchored 2026-08-05 by the Tier B sweep: PC 0x004b6d20, PS2 0x002c59a0.
// Base proved by the initialiser at 0x004b6d00: string 0x0054a264 ("cAISection"), global 0x00679c08,
// call 0x004bd200, registry vtable 0x00535e78 stored at +0.
struct cRegisterAISection : cClassRegistration {
    cRegisterAISection();                             // 0x004b6d00  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004b6d20
};
struct sInitKillBox : sInitCObject {        // [inferred]
    Vector centre;                   // +0x34
    Vector size;                     // +0x40
};
struct cKillBox : cObject {
    cKillBox(sInitKillBox *init)
        : cObject(9, init, 0), m_corners(0)
    {
        m_centre = init->centre;
        m_size = init->size;
        m_layer = init->control.m_layer;
    }
    Vector  m_centre;                // +0x58
    Vector  m_size;                  // +0x64  full extent [inferred]
    Vector  m_halfExtent;            // +0x70  |d| must be below each component (PointInBox)
    unsigned char m_layer;           // +0x7c
    Vector *m_corners;               // +0x80  editor-only corner buffer (UpdateObject draws, ShutDownObject frees)
    void InitialiseObject();   // 0x004b5150 (PS2 0x002c2a20, slot 4)
    virtual int GetObjectSize() { return 0x84; }       // 0x004b6f30 (PS2 cKillBox::GetObjectSize)      -- return 0x84
    void ShutDownObject();       // 0x004b52b0 (slot 7) base + (non-editor) RemoveBox + (editor) free the @+0x80 buffer
    // 0x004b5330 (slot 6; PS2 UpdateObject__8cKillBoxFf 0x002c2d00). EDITOR-ONLY, the exact twin of
    // cKillSphere::UpdateObject: same guards, same colour, but draws the @+0x80 corner buffer as a mesh.
    // That +0x80 buffer is the same one ShutDownObject frees in the editor -- it exists only in editor runs.
    int  UpdateObject(float dt);
    // The per-box AABB test the supervisor delegates to. Declared-only (masked reloc call): the PC build
    // keeps it out of line, while the PS2 build INLINES it into TestPosition__21cKillSphereSupervisor.
    // NAME ATTESTED (t235): inlining removes the ADDRESS, not the NAME -- the oracle's ADDRESS-LESS
    // symbol list carries `PointInBox__8cKillBoxFRC6Vector`. The old `TestPosition` was borrowed from
    // the SIBLING class cKillSphereSupervisor (0x004b55c0), which keeps it.
    int  PointInBox(const Vector &pos);     // 0x004b53a0  |dx|<+0x70 && |dy|<+0x74 && |dz|<+0x78
};
LR2_CHECK(sizeof(cKillBox) == 0x84);
LR2_CHECK(offsetof(cKillSphere, m_radiusSq) == 0x68);
LR2_CHECK(sizeof(cKillSphereSupervisor) == 0x258);

// Compiler-emitted vtables of this TU: address claims only (reloc_target_check maps ??_7Cls@@6B@ to them);
// no code reads them.
extern int cAIQuad_vt;                        // 0x00535dc0
extern int cRegisterAISupervisor_vt;          // 0x00535e68
extern int cRegisterAISection_vt;             // 0x00535e78
extern int cRegisterAIQuad_vt;                // 0x00535e88
extern int cRegisterKillSphere_vt;            // 0x00535e98
extern int cRegisterKillBox_vt;               // 0x00535efc
extern int cRegisterKillSphereSupervisor_vt;  // 0x00535f60

// cKillBox::UpdateObject's editor box mesh: 12 triangles over the 8 corners (PS2 .data 0x0037e320, 72 B).

#endif // AISYSTEM_H
