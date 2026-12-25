// Explosion Manager.cpp -- types only this compiland uses.

#ifndef LR2_EXPLOSIONMANAGER_H
#define LR2_EXPLOSIONMANAGER_H

#include "Explosion.h"

// Explosion Effects.cpp's two small effects; the manager only allocates and initialises them. LR2.MAP names both.
struct cExplosionCampFire : cExplosionRenderer {
    cExplosionCampFire() {}
    virtual void Initialise();
    virtual int  Update();
    virtual void Render();
    virtual void Shutdown();
};
struct cExplosionSparks : cExplosionRenderer {
    cExplosionSparks() {}
    virtual void Initialise();
    virtual int  Update();
    virtual void Render();
    virtual void Shutdown();
};

#endif // LR2_EXPLOSIONMANAGER_H
