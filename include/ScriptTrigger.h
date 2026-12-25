#ifndef LR2_SCRIPTTRIGGER_H
#define LR2_SCRIPTTRIGGER_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)
#include "Maths.h"    // Vector
#include "FileName.h" // sFileName

struct cEventList;

// Script Trigger.cpp — cScriptTrigger object-registry factory (PS2 twin Script Trigger.cpp / cRegisterScriptTrigger). cRegisterScriptTrigger::MakeGameObj
// correlated to the PS2 factory by unique object size 0x188. Backend base.
#include "InitCObject.h"   // sInitCObject (0x34)

// The spawn descriptor (PS2 __ct__14cScriptTriggerFP18sInitScriptTrigger). Offsets from the ctor 0x0047e8d0;
// field names [inferred] from the members they seed.
struct sInitScriptTrigger : sInitCObject {
    Vector    pos;            // +0x34  -> m_pos
    float     radius;         // +0x40  -> m_radiusSq (squared)
    sFileName onEnterName;    // +0x44  -> m_onEnterName
    sFileName fallbackName;   // +0xc4  -> m_fallbackName
    int       enabled;        // +0x144 -> m_enabled
};
LR2_CHECK((unsigned)&((sInitScriptTrigger *)0)->enabled == 0x144);

// cEventList::Destroy(sFileName&) — a STATIC event-list member (__cdecl, no this) that removes the named
// event-list from the global registry. Declared-only view; the matcher masks the reloc. (PS2
// Destroy__10cEventListFR9sFileName; PC 0x0047f910.)

// Real cObject derivation (03.12.2026). Own data read off the ctor 0x0047e8d0 (copies from sInitScriptTrigger
// +0x34..+0x144) and the bodies below; names [inferred]. sizeof 0x188 = MakeGameObj's new(0x188).
struct cScriptTrigger : cObject {
    Vector      m_pos;             // +0x58  init+0x34
    float       m_radiusSq;        // +0x64  init+0x40 squared (ctor clears m_enabled when < 0.1)
    sFileName   m_onEnterName;     // +0x68  init+0x44
    cEventList *m_onEnter;         // +0xe8  EventListCreate(m_onEnterName) in InitialiseObject
    sFileName   m_fallbackName;    // +0xec  init+0xc4
    cEventList *m_fallback;        // +0x16c EventListCreate(m_fallbackName)
    cEventList *m_activeList;      // +0x170 the list Activate fired (ctor 0)
    int         m_fired;           // +0x174 Activate sets 1 (ctor 0)
    int         m_enabled;         // +0x178 init+0x144; 0 when the on-enter list has no valid trigger object
    int         m_showMarker;      // +0x17c Render draws the debug marker only when non-zero (ctor 0)
    float       m_restTime;        // +0x180 UpdateObject 0x0047eb83: time since the event ended [inferred]
    int         m_f184;            // +0x184 not touched by any body
    cScriptTrigger(sInitScriptTrigger *init);   // 0x0047e8d0 (PS2 0x002d5e60)
    // 0x0047e9d0 (slot 4; PS2 InitialiseObject__14cScriptTriggerFv 0x2d6070) -- unless flagged out
    // (+0x8 bit 23), create the on-enter (+0x68 -> +0xe8) and fallback (+0xec -> +0x16c) event lists; then
    // the cObject base init; then three bitfield updates on the flags word at +0x8.
    int  UpdateObject(float dt);  // 0x0047eab0 (PS2 0x002d61e0)
    void InitialiseObject();
    void ShutDownObject();       // 0x0047ea80 (slot 7): base teardown + destroy the two named event-lists
    void Activate();             // 0x0047ec70 (PS2 0x2d6420): activate the on-enter / fallback event list
    // 0x0047ed20 (PS2 Render__14cScriptTriggerFv 0x2d64f0) -- debug marker draw: only when the trigger has a
    // marker object (+0x17c) and the manager's flag bits 3/4 are both clear, take the trigger object's world
    // position, raise it by 3.0f, push it into the manager's marker object (+0x7c) at +0x10, and submit that
    // object to the renderer's draw list with the depth key from cRenderer::GetZOrder.
    void Render();               // 0x0047ed20
};
LR2_CHECK(sizeof(cScriptTrigger) == 0x188);
#include "ClassRegistration.h"   // cClassRegistration
struct cRegisterScriptTrigger : cClassRegistration {
    cRegisterScriptTrigger() : cClassRegistration((char *)"cScriptTrigger") {}
    virtual void *MakeGameObj(int version, void *initData);   // 0x47ee00  new(0x188) + cScriptTrigger ctor
};
extern cRegisterScriptTrigger gRegisterScriptTrigger;   // 0x00572d20


// Registration pointer(s) the link pass calls GetVersionNum (vtable slot 2) through. NAMES ATTESTED:
// LR2.MAP .sdata of this compiland; the PC slot holds the registration object whose ctor registers
// the class named in the comment.
struct cClassRegistration;
extern cClassRegistration *pRegisterScriptTrigger;   // 0x0054868c  (Script Trigger.cpp, "cScriptTrigger")

#endif // LR2_SCRIPTTRIGGER_H