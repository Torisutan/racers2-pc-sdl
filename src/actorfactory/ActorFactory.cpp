// Actor Factory.cpp — cActorFactory. PS2 twin Actor Factory.cpp / cActorFactory. Backend base.

#include "ActorFactory.h"
#include "LegoMechRacer.h"   // MechInitSkel
#include "Bodyparts.h"   // cBodypartManager + gBodypartMgr (0x00554494)
#include "Maths.h"      // Vector -- the value type NewRocketRacer stages
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "MiniFigConstants.h"

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)

// The Berg actor's descriptor (LR2.MAP InitBerg).
sInitSkeleton g_bergInit = sInitSkeleton(   // 0x00572850
    sInitGeneralMobile(
        sInitCObject(2),
        sInitMobilePhysics(
            sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 5.0f, 0.3f, 0),
            100.0f, MatDiag(0.01f, 0.01f, 0.01f)),
        "game data\\animation\\theberg\\theberg.md2", 1),
    "game data\\animation\\theberg\\theberg.bsb",
    "game data\\animation\\martian\\martian.skn");

// cActorFactory::NewBerg()  (OG 0x0047bdf0, 0x4d; PS2 NewBerg__13cActorFactoryFv) -- lazily construct the Berg
// actor (@+0x20) on first request: new(0x2a4) + ctor(g_bergInit), run its slot-4 init, set flag 0x400000; then
// bump the refcount (+0x24) and return the actor.
cSkeleton *cActorFactory::NewBerg()
{
    if (m_berg == 0) {
        m_berg = new cSkeleton(g_bergInit);
        m_berg->InitialiseObject();   // InitialiseObject (vtable slot 4)
        m_berg->m_State.SetFlag22(1);
    }
    m_refCount++;
    return m_berg;
}

// Slot-0 (??_G scalar-deleting dtor) + slot-7 (ShutDownObject) view of a factory actor, for the teardown vcalls.
void cActorFactory::DeleteActor(int actorId)
{
    switch (actorId) {
    case 1:
        if (--m_sparkyRefs == 0) {
            m_sparky->ShutDownObject();   // ShutDownObject (vtable slot 7)
            delete m_sparky;
            m_sparky = 0;
        }
        return;
    case 4:
        if (--m_rocketRefs == 0) {
            m_rocketRacer->ShutDownObject();
            delete m_rocketRacer;
            m_rocketRacer = 0;
        }
        return;
    case 3:
        if (--m_alienQueenRefs == 0) {
            m_alienQueen->ShutDownObject();
            delete m_alienQueen;
            m_alienQueen = 0;
        }
        return;
    case 2:
        if (--m_bossRefs == 0) {
            m_bossMech->ShutDownObject();
            delete m_bossMech;
            m_bossMech = 0;
        }
        return;
    case 5:
        if (--m_refCount == 0) {
            m_berg->ShutDownObject();
            delete m_berg;
            m_berg = 0;
        }
        return;
    case 6:
        if (--m_sanisterRefs == 0) {
            m_sanister->ShutDownObject();
            delete m_sanister;
            m_sanister = 0;
        }
        return;
    }
}

// cActorFactory::NewBossMech()  (OG 0x0047b8f0, 0x65 bytes; PS2 0x00345320) — hand out the shared
// Boss-Mech actor, creating it on first use: allocate 0x2a4 bytes, construct it from the spawn descriptor
// @0x0056e2a0, set the "actor" flag bit 0x400000 @+0x8, run its slot-4 initialise, then set bit 1 of the
// same word if it is not already set. Either way bump the refcount @+0xc and return the actor.
// Body-confirmed vs PS2 0x345320 -- every flag offset shows the expected PS2->PC +4 layout shift
// (PS2 byte +6 bit 6 / byte +4 bit 1 == PC dword +8 bits 0x400000 / 0x2).
cSkeleton *cActorFactory::NewBossMech()
{
    if (m_bossMech == 0) {
        m_bossMech = new cSkeleton(MechInitSkel);
        m_bossMech->m_State.SetFlag22(1);
        m_bossMech->InitialiseObject();   // InitialiseObject
        m_bossMech->m_State.SetFlag1(1);
    }
    m_bossRefs = m_bossRefs + 1;
    return m_bossMech;
}

// cActorFactory::cActorFactory()  (OG 0x0047b5e0, 0x28 bytes; PS2 0x00344f00) -- no actor created yet.
cActorFactory::cActorFactory()
{
    m_sparky = 0;
    m_sparkyRefs = 0;
    m_bossMech = 0;
    m_bossRefs = 0;
    m_alienQueen = 0;
    m_alienQueenRefs = 0;
    m_rocketRacer = 0;
    m_rocketRefs = 0;
    m_berg = 0;
    m_refCount = 0;
    m_sanister = 0;
    m_sanisterRefs = 0;
}

// cActorFactory::NewActor(int)  (OG 0x0047b610, 0x46 bytes + jump table; PS2 0x00344f40) -- create or share the
// actor with this id.
cSkeleton *cActorFactory::NewActor(int actorId)
{
    switch (actorId) {
    case 2:
        return NewBossMech();
    case 1:
        return NewSparky();
    case 3:
        return NewAlienQueen();
    case 4:
        return NewRocketRacer();
    case 5:
        return NewBerg();
    case 6:
        return NewSanister();
    }
    return 0;
}

// cActorFactory::Instance()  (OG 0x0047b590, 0x33 bytes; PS2 Instance__13cActorFactory 0x344e60) --
// the MSVC local-static singleton: test the once-flag byte @0x00572778, and on the first call set it,
// construct the object @0x00572748 and hand its destructor to atexit; then return its address either
// way. Bare `ret` and no `this` -- a static member, matching include/ActorFactory.h:30.
cActorFactory *cActorFactory::Instance()
{
    static cActorFactory instance;
    return &instance;
}

sInitLegoMiniFig g_rocketRacerInit(0, 6, 0, 0, 0, NoName);   // 0x00572a60

// cActorFactory::NewRocketRacer()  (OG 0x0047bae0, 0x11e bytes; PS2 0x003454f0) -- hand out the shared Rocket Racer,
// creating him on first use: look up his body parts, build the figure at the origin and return its skeleton.
cSkeleton *cActorFactory::NewRocketRacer()
{
    if (m_rocketRacer == 0) {
        cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;
        int partId;
        g_rocketRacerInit.head = mgr->GetHeadID((char *)"rocket racer", partId);
        g_rocketRacerInit.face = g_rocketRacerInit.head;
        g_rocketRacerInit.torso = mgr->GetTorsoID((char *)"rocket racer", partId);
        g_rocketRacerInit.legs = mgr->GetLegsID((char *)"rocket racer");
        m_rocketRacer = new cLegoMiniFig(g_rocketRacerInit);
        m_rocketRacer->m_State.SetFlag22(1);
        m_rocketRacer->SetStartPosition(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f));
        m_rocketRacer->InitialiseObject();   // InitialiseObject
    }
    m_rocketRefs++;
    return m_rocketRacer->skeleton;
}

sInitLegoMiniFig g_sparkyInit(0, 6, 0, 0, 0, NoName);   // 0x00572780

// cActorFactory::NewSparky()  (OG 0x0047b7d0, 0x118 bytes; PS2 0x00345200) -- hand out the shared Sparky, creating him
// on first use.
cSkeleton *cActorFactory::NewSparky()
{
    if (m_sparky == 0) {
        cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;
        int partId;
        int headId = mgr->GetHeadID((char *)"sparky", partId);
        g_sparkyInit.head = headId;
        g_sparkyInit.face = headId;
        g_sparkyInit.torso = mgr->GetTorsoID((char *)"sparky", partId);
        g_sparkyInit.legs = mgr->GetLegsID((char *)"sparky");
        m_sparky = new cLegoMiniFig(g_sparkyInit);
        m_sparky->m_State.SetFlag22(1);
        m_sparky->SetStartPosition(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f));
        m_sparky->InitialiseObject();   // InitialiseObject
    }
    m_sparkyRefs++;
    return m_sparky->skeleton;
}

sInitLegoMiniFig g_alienQueenInit(0, 6, 0, 0, 0, NoName);   // 0x00572ac8

// cActorFactory::NewAlienQueen()  (OG 0x0047b990, 0x112 bytes; PS2 0x003453e0) -- hand out the shared Alien Queen,
// creating it on first use. She has no separate face part.
cSkeleton *cActorFactory::NewAlienQueen()
{
    if (m_alienQueen == 0) {
        cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;
        int partId;
        g_alienQueenInit.head = mgr->GetHeadID((char *)"rigel", partId);
        g_alienQueenInit.torso = mgr->GetTorsoID((char *)"rigel", partId);
        g_alienQueenInit.face = -1;
        m_alienQueen = new cLegoMiniFig(g_alienQueenInit);
        m_alienQueen->m_State.SetFlag22(1);
        m_alienQueen->SetStartPosition(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f));
        m_alienQueen->InitialiseObject();
    }
    m_alienQueenRefs++;
    return m_alienQueen->skeleton;
}

sInitLegoMiniFig g_sanisterInit(0, 6, 0, 0, 0, NoName);   // 0x005727e8

// cActorFactory::NewSanister()  (OG 0x0047be70, 0x11e bytes; PS2 0x003456b0) -- hand out the shared Sam Sanister,
// creating him on first use.
cSkeleton *cActorFactory::NewSanister()
{
    if (m_sanister == 0) {
        cBodypartManager *mgr = gTheGameManager.m_bodypartMgr;
        int partId;
        g_sanisterInit.head = mgr->GetHeadID((char *)"sam sanister", partId);
        g_sanisterInit.face = g_sanisterInit.head;
        g_sanisterInit.torso = mgr->GetTorsoID((char *)"sam sanister", partId);
        g_sanisterInit.legs = mgr->GetLegsID((char *)"sam sanister");
        m_sanister = new cLegoMiniFig(g_sanisterInit);
        m_sanister->m_State.SetFlag22(1);
        m_sanister->SetStartPosition(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f));
        m_sanister->InitialiseObject();
    }
    m_sanisterRefs++;
    return m_sanister->skeleton;
}
