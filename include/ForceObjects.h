// Force Objects.cpp - cContactForceController. PS2 twin Force Objects.cpp / cContactForceController. Anchored by GetObjectSize = `mov eax,0x665c; ret`
// (unique @0x004e6730, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef FORCEOBJECTS_H
#define FORCEOBJECTS_H

#include "BaseForceObjects.h"   // cPassiveForceObject -- each record IS one (its +0x5c..+0x64 triple is
                              // cleared per contact, and SetupContactPoints is called on it)
#include "CollisionSystem.h"   // cCollisionInfo + cAtomPhysics

#include "Object.h"   // cObject -- cContactForceController's base (0x58; ~cObject 0x004a2ed0)

// cForceContact -- one contact-force record (0xcc). CLASS NAME ORACLE-ATTESTED: LR2.MAP's Force Objects.cpp
// carries __vt__13cForceContact, __dt__13cForceContactFv, PreparePhysics/UpdatePhysics__13cForceContactFv
// (PC 0x004fba30 / 0x004fbab0). Base cReactiveForceObject: the global's dynamic initializer (PC 0x004e66c0)
// constructs each record as cPassiveForceObject 0x004cd7c0, then clears +0xbc and stores the cReactiveForceObject vptr
// (0x005368e0) and the cForceContact vptr (0x00536ca4) -- the inline ctor chain.
// Layout by arithmetic: 0x80 records from +0x58 end at 0x6658 = the count, GetObjectSize = 0x665c.
// The destructor stays IMPLICIT (no user-declared ~): the OG teardown resets only the cPassiveForceObject vptr.
struct cForceContact : cReactiveForceObject {
    virtual int IsContact() { return 1; }   // slot 1 (0x00403920, folded)  [inferred] name
    virtual int PreparePhysics();           // slot 2  0x004fba30
    virtual int UpdatePhysics();            // slot 3  0x004fbab0
    Vector normal;             // +0xc0 [inferred name], whole contact normal copied by AddContacts
};                              // 0xcc

// cContactForceController -- the contact-force bank. A cObject (0x58 head; ctor eObjType(14) per the PC
// initializer `push 0eh; call 0x00401410`). ONE GLOBAL INSTANCE, `ContactController`, defined in Object
// Motion.cpp (PS2 .bss 0x3d0670, 0x665c) -- which is why its COMDATs (GetObjectSize 0x004e6730, ??_G 0x004e6740)
// sit in that .obj on PC. Destructor IMPLICIT (LR2.MAP __dt__23cContactForceControllerFv is multidef): the OG
// ??_G inlines it with no own vptr store, then calls ~cObject.
struct cContactForceController : cObject {
    cForceContact        m_records[0x80];   // +0x58 .. +0x6657
    int                  m_count;           // +0x6658  live record count (cap 0x80)

    cContactForceController() : cObject(14, 0, 0), m_count(0) {}

    // slot 20 (new): PS2 GetObjectSize__23cContactForceControllerFv is multidef -> inline.
    virtual int GetObjectSize() { return 0x665c; }   // 0x004e6730
    // Overrides of cObject slots 9/8 (LR2.MAP PreparePhysics/UpdatePhysics__23cContactForceControllerFv,
    // PC rows 0x004fbf50 / 0x004fbf90).
    int  PreparePhysics();  // 0x004fbf50
    int  UpdatePhysics();   // 0x004fbf90
    void ClearAll();       // 0x004fbe50  clear the active-contact count @+0x6658
    // 0x004fbe60 (PS2 AddContacts__23cContactForceControllerFP14cCollisionInfoi)
    void AddContacts(cCollisionInfo *info, int count);
};

extern cContactForceController ContactController;   // 0x0067dd40 (PS2 .bss 0x3d0670) -- Object Motion.cpp

#endif // FORCEOBJECTS_H
