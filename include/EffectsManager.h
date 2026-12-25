// Effects Manager.cpp — cEffectsManager (top-level in-race effects manager). PC vtable 0x00532c88, size 0x8c.
// Owns 13 sub-effects at fixed offsets +0x58..+0x88 (see effects-manager-family memory). UpdateObject ticks
// each: the cEffectRenderer subclasses via their virtual slot 1 (Update); the others via a direct Update call.

#ifndef EFFECTSMANAGER_H
#define EFFECTSMANAGER_H

#include "Object.h"

// The cEffectRenderer sub-effects, driven through their virtuals.
struct cEffectCarSmoke;
struct cEffectSparkles;
struct cEffectDustPuffs;
struct cEffectFlares;
struct cEffectFlameTrails;

// The non-cEffectRenderer sub-effects, ticked/rendered/torn down via direct (non-virtual) calls.
#include "Wind.h"   // cEffectWind spine (Update @0x0047b260)
struct cEffectCameraShaker;
struct cEffectSkidmarks;   // the three trails: include/Skidmark.h (owner Skidmark.cpp)
struct cEffectCorkFurrow;
struct cEffectIceCracks;
struct cExplosionManager;  // include/Explosion.h (owner Explosion Manager.cpp)
struct cEffectGeyser;      // include/Geyser.h (owner Geyser.cpp)
struct cFireWorkManager;   // include/FireWorks.h (owner FireWorks.cpp)

// A real cObject subclass (PS2 InitialiseObject__15cEffectsManagerFv calls InitialiseObject__7cObjectFv on
// `this` and tests the cObject control word): the four overrides fill the cObject slots 4/6/7/12, named
// objSlotN after the spine convention (Object.h: the real names are the base's non-virtual views).
// PS2 ctor arg type. cGameManager::CreateInGameManagers 0x00408c1c builds the 13 dwords of the sInitCObject part and copies
// them once: nothing is added. Converting ctor [inferred], as in sInitSecondaryManager.
struct sInitEffectsManager : sInitCObject {
    sInitEffectsManager(const sInitCObject &base) : sInitCObject(base) {}
};
struct cEffectsManager : cObject {
    cEffectsManager(sInitEffectsManager *init);   // 0x00470c80
    cEffectCarSmoke *carSmoke;            // +0x58
    cEffectWind   *wind;                // +0x5c
    cEffectSparkles *sparkles;            // +0x60
    cExplosionManager *explosion;          // +0x64
    cEffectCameraShaker *camShaker;     // +0x68
    cEffectSkidmarks *skidmarks;         // +0x6c
    cEffectCorkFurrow *corkFurrow;        // +0x70
    cEffectIceCracks *iceCracks;           // +0x74
    cEffectDustPuffs *dustPuffs;           // +0x78 (torn down via slot 4; not ticked in UpdateObject)
    cEffectGeyser *geyser;              // +0x7c
    cFireWorkManager *firework;            // +0x80
    cEffectFlares *flares;              // +0x84
    cEffectFlameTrails *flameTrails;         // +0x88

    cExplosionManager *GetExplosionManager() { return explosion; }   // [inferred] 0x00496130

    virtual void InitialiseObject();                  // InitialiseObject, slot 4 (0x00470ce0)
    virtual int  UpdateObject(float dt);          // UpdateObject(float), slot 6 (0x00471080)
    virtual void ShutDownObject();                  // ShutDownObject, slot 7 (0x00470f50)
    virtual void Render();                 // Render, slot 12 (0x00471100)
    virtual ~cEffectsManager();               // slot 0 dtor (0x00470cd0), ??_G (0x00470cb0)
};

// The in-race effects-manager singleton (one definition; was six per-TU `char *` spellings until 03.12.2026).
// g_effectsManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

#endif // EFFECTSMANAGER_H
