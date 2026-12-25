#ifndef LR2_WORLD_H
#define LR2_WORLD_H

// World.cpp — cWorld, the engine world object (LR2.MAP: cWorld::InitialiseObject 0x219b60, cWorld::~cWorld
// 0x219cb0, cWorld::__vt 0x39adf0, all World.cpp). PC vtable 0x00534b18 (confirmed sibling #4133).
//
// LAYOUT (PS2-attested): cObject (0x58) + the world file name. The PS2 cLegoWorld ctor 0x26a340 shows the
// inlined cWorld part: cObject(0x100 = eObjType(1)), the 0x80-byte name copy into +0x58, the cWorld vptr;
// ~cWorld 0x219cb0 restores that vptr and chains ~cObject with no member teardown, and
// cWorld::InitialiseObject opens a cFile on +0x58. So cWorld owns exactly +0x58..+0xd8.
//
// PC vtable 0x00534b18 vs cObject's: only slot 4 (InitialiseObject = 0x004e63b0) is overridden.

#include "Object.h"     // cObject spine (vptr, 0x58 bytes) + eObjType
#include "FileName.h"   // sFileName (0x80-byte path buffer)
#include "String24.h"   // String24

// The fixed 0x20-byte head of one object record in a world file, as cWorld::InitialiseObject reads it in ONE
// Read(.., 0x20, ..) (PS2 0x219b60: one 0x20 read into a local whose +0x04 is a String24, then the 4-byte data
// size, then the data). Same head as sWorldObjectRecord +0x00..+0x1f (LoadWorld.h). Name and fields [inferred].
struct sWorldObjectHeader {
    int      m_00;          // +0x00  (not read)
    String24 m_className;   // +0x04  cClassRegister key
    int      m_1c;          // +0x1c  (not read)
};

struct cWorld : cObject {
    // Inline (no ctor symbol in LR2.MAP); every world is eObjType(1) (=> m_objType 0x100). The name is a
    // MEMBER initialiser, so it is copied before the cWorld vptr store -- exactly the OG order
    // (MSVC6 constructs members before installing the class's own vptr).
    cWorld(sFileName &name) : cObject(1, 0, 0), m_fileName(name) {}
    virtual ~cWorld() {}            // PS2 0x00219cb0, inline (LR2.MAP multidef)
    virtual void InitialiseObject();         // slot 4 = cWorld::InitialiseObject PC 0x004e63b0

    sFileName m_fileName;            // +0x58  the world file (cWorld::InitialiseObject / cLegoWorld read it)
};                                   // 0xd8

#endif // LR2_WORLD_H
