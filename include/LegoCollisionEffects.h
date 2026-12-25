#ifndef LR2_LEGOCOLLISIONEFFECTS_H
#define LR2_LEGOCOLLISIONEFFECTS_H

#include "MobilePhysics.h"    // cAtomPhysics
#include "BGRA.h"
#include "Random.h"           // cRandomWrapper
#include "GameControl.h"      // gTheGameManager
#include "EffectsManager.h"   // cEffectsManager::dustPuffs
#include "DustPuffs.h"        // cEffectDustPuffs::MakeDustParticle

// cLegoCollisionEffects -- the dust a hard knock throws up; the cars' bricks, the wheels and the figures share one object.
// The class, gLegoCollisionEffects and gpLegoCollisionEffects are PS2 names (LR2.MAP, Minifigs.cpp). It HOLDS a cAtomPhysics:
// the object is 0x5c bytes, the map has a destructor for the class but no vtable, and the PC stores only cAtomPhysics's.
struct cLegoCollisionEffects {
    cAtomPhysics m_physics;   // +0x00 [inferred] name

    // [inferred] name. The PS2 has this body in place in all three CollisionEffectCallBacks (0x00291830, 0x00294220, 0x00354100);
    // VC6 calls the copy at 0x004403f0, because the colour is an object passed by value.
    // The clamp to both ends after the early return is the PS2's (it tests the 10 twice); VC6 drops the second test.
    void MakeCollisionDust(const Vector &pos, float impulse, cBGRA colour, float magnitude)
    {
        if (impulse < 10.0f)
            return;
        if (impulse < 10.0f)
            impulse = 10.0f;
        else if (impulse > 30.0f)
            impulse = 30.0f;
        float minSize = 0.4f;
        float maxSize = 1.0f;
        float size = minSize + (maxSize - minSize) * ((impulse - 10.0f) / 20.0f)
                                   * (0.6f + cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.8f));
        if (magnitude > 0.5f)
            magnitude = 0.5f;
        colour *= 0.4f * magnitude;
        Vector dust = pos;
        dust.x += cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.5f) - 0.25f;
        dust.z += cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(0.5f) - 0.25f;
        dust.y += 0.5f * size;
        gTheGameManager.m_effectsMgr->dustPuffs->MakeDustParticle(dust, colour, size, 0.0f);
    }
};
extern cLegoCollisionEffects gLegoCollisionEffects;     // 0x0056f638
extern cLegoCollisionEffects *gpLegoCollisionEffects;   // 0x005430f8

#endif // LR2_LEGOCOLLISIONEFFECTS_H
