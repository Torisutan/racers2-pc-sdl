#ifndef LR2_ACTORFACTORY_H
#define LR2_ACTORFACTORY_H

#include "Skeleton.h"   // cSkeleton + sInitSkeleton (Berg / Boss-Mech actors)
#include "Minifigs.h"   // cLegoMiniFig (Sparky / Alien Queen / Rocket Racer / Sanister actors)

// Actor Factory.cpp — cActorFactory: singleton that creates/deletes the special boss/racer actor models
// (NewBossMech/NewSparky/NewAlienQueen/… + DeleteActor). PS2 oracle: Actor Factory.cpp. Declared-only here
// (cross-TU callee); the definitions live in the Actor Factory.cpp TU (not yet reconstructed).
struct sInitLegoMiniFig;   // oracle-ATTESTED type (LR2.MAP:1237 __ct__16sInitLegoMiniFigFP10cLegoRaceriiiiRC8String24,
                                        // LR2.MAP:5074 __ct__12cLegoMiniFigFR16sInitLegoMiniFig). Defined in Minifigs.h
                                        // (included above); the New* fill its head/face/torso/legs part ids.
extern sInitLegoMiniFig g_sparkyInit;      // 0x00572780  [name: LR2.MAP `InitSparky`, Actor Factory.cpp]
extern sInitLegoMiniFig g_rocketRacerInit;   // 0x00572a60: the Rocket-Racer spawn descriptor, an Actor Factory.cpp static
extern sInitLegoMiniFig g_sanisterInit;      // 0x005727e8  [inferred, after InitSparky]
extern sInitLegoMiniFig g_alienQueenInit;    // 0x00572ac8  [inferred, after InitSparky]
struct cSkeleton;   // impl-0047c090: NewActor returns the actor model (stored into cScriptActor+0x00,
                    // the same slot SetSkeleton writes). [inferred] return type -- TODO.
extern sInitSkeleton g_bergInit;   // 0x00572850 (the Berg actor's spawn descriptor)

struct cActorFactory {
    // The six {actor, refcount} pairs, in NewActor/DeleteActor id order (PS2 New*__13cActorFactoryFv: each
    // caches `new cLegoMiniFig(init)` (0x198) or `new cSkeleton(init)` (0x2a4) into its pair and bumps the
    // count; DeleteActor ShutDownObject()s and deletes it when the count drops to 0). Member names
    // [inferred] from the attested New* method names; offsets/types measured on both builds.
    cLegoMiniFig *m_sparky;          // +0x00  NewSparky
    int           m_sparkyRefs;      // +0x04
    cSkeleton    *m_bossMech;        // +0x08  NewBossMech
    int           m_bossRefs;        // +0x0c
    cLegoMiniFig *m_alienQueen;      // +0x10  NewAlienQueen
    int           m_alienQueenRefs;  // +0x14
    cLegoMiniFig *m_rocketRacer;     // +0x18  NewRocketRacer
    int           m_rocketRefs;      // +0x1c
    cSkeleton    *m_berg;            // +0x20  NewBerg
    int           m_refCount;        // +0x24
    cLegoMiniFig *m_sanister;        // +0x28  NewSanister
    int           m_sanisterRefs;    // +0x2c

    cActorFactory();                   // 0x0047b5e0 (PS2 __ct__13cActorFactoryFv @0x344f00)
    static cActorFactory *Instance();   // 0x0047b590 (PS2 Instance__13cActorFactory 0x344e60) — local-static singleton
    cSkeleton *NewBerg();              // 0x0047bdf0 (PS2 NewBerg__13cActorFactoryFv) — lazily create + refcount
    cSkeleton *NewBossMech();          // 0x0047b8f0 (PS2 NewBossMech__13cActorFactoryFv @0x345320)
    cSkeleton *NewSparky();             // 0x0047b7d0 (PS2 NewSparky__13cActorFactoryFv @0x345200 --
                                        // LR2.MAP:5705 symbol row + LR2.MAP:18706 .text row, size 0x120,
                                        // owner Actor Factory.cpp) -- caches PAIR 1: the lazy-create test
                                        // is `83 3e 00` cmp [esi],0 @0x0047b7d6 (the actor at this+0x00)
                                        // and the refcount++ is `8b 46 04`/`40`/`89 46 04`
                                        // @0x0047b8d7/.../0x0047b8dd (this+0x04), the same pair
                                        // DeleteActor `case 0` walks
                                        // (src/actorfactory/ActorFactory.cpp:51 DELACTOR(0x00)).
                                        // NULLARY: its single epilogue ends in a BARE ret (`c3`
                                        // @0x0047b8e7), so NO stack args. Like its twin NewRocketRacer
                                        // below it returns the actor's MODEL at actor+0x64
                                        // (`8b 41 64` @0x0047b8e0), NOT the actor; the `cSkeleton *`
                                        // spelling is that same byte+header inference [inferred], TODO.
    cSkeleton *NewRocketRacer();        // 0x0047bae0 (PS2 NewRocketRacer__13cActorFactoryFv @0x3454f0) -- caches pair 3
                                        // (this+0x18/+0x1c). Returns the actor's MODEL at actor+0x64, NOT the actor; the
                                        // `cSkeleton *` spelling is a byte+header inference [inferred], TODO oracle.
    cSkeleton *NewAlienQueen();         // 0x0047b990 (PS2 NewAlienQueen__13cActorFactoryFv @0x3453e0)
    cSkeleton *NewSanister();           // 0x0047be70 (PS2 NewSanister__13cActorFactoryFv @0x3456b0)
    cSkeleton *NewActor(int actorId);   // 0x0047b610 (PS2 NewActor__13cActorFactoryFi @0x344f40) --
                                        // dispatches on (actorId-1) over six creators 0x0047b7d0..
                                        // 0x0047be70, 0 for an out-of-range id; `ret 4`
    void DeleteActor(int actorId);      // 0x0047b670 (PS2 DeleteActor__13cActorFactoryFi) [REIMPL base — jump-table matcher-artifact floor]
};

#endif // LR2_ACTORFACTORY_H
