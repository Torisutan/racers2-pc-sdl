// NPC Text.cpp — cNPCTextManager ctor/dtor cluster (PC reconstruction).
// Isolated from the flat-struct leaf TU (NPCText.cpp) because these three functions need the REAL
// polymorphic cObject-derived layout: the ctor inlines the cObject base ctor and resets the vtable,
// and the dtor tail-calls the base dtor. Modeling the class as `cNPCTextManager : cObject` here keeps
// the 8 flat-struct leaf goldens untouched. Byte-match target. Backend sp5/8966 /O2.

#include "NPCText.h"   // cNPCTextManager : cObject spine definition (ctor/dtor bodies below)

// cNPCTextManager::cNPCTextManager(sInitNPCTextManager* init)  (OG FUN_0045f9e0, 0x0045f9e0, 0x3c bytes)
// Construct with object type tag 9, then null the text state.
// 20w: the three field stores live in the MEM-INITIALIZER LIST, not the body -- the OG runs
// `call <cObject ctor>; mov [esi+0x58],0; mov [esi+0x5c],-1; mov [esi+0x6c],0; mov [esi],0x532628`,
// so all three precede the vptr store (20r's rule). Init-list order follows DECLARATION order, which
// here already matches the OG's store order.
cNPCTextManager::cNPCTextManager(sInitNPCTextManager *init)
    : cObject(9, (sInitCObject *)init, 0)
    , renderer(0)
    , npcType(-1)
    , field6c(0)
{
}

// cNPCTextManager::~cNPCTextManager()  (OG FUN_0045fa50, 0x0045fa50, 0xb bytes)
// Trivial: reset the vtable and tail-call the base destructor.
cNPCTextManager::~cNPCTextManager()
{
}
