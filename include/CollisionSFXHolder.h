#ifndef COLLISIONSFXHOLDER_H
#define COLLISIONSFXHOLDER_H
#include "LayoutCheck.h"

#include "Object.h"

struct cSoundEffect;
struct Vector;

struct cCollisionSFXManager : cObject {
    cCollisionSFXManager(sInitCObject *init);    // 0x0043c9d0 (PS2 0x00369670)
    virtual int GetObjectSize() { return 0xdc; }                         // 0x0043ca00
    void InitialiseObject();                     // 0x0043ca10 (PS2 0x003696f0)
    void ShutDownObject();                       // 0x0043cc80
    int UpdateObject(float dt);                  // slot 6, 0x004047a0 (folded)
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void StartCollSFX(int id, Vector *at, float volume); // 0x0043ccc0
    float CalculateImpactVolume(float volume);   // 0x0043cd30

    // [inferred] The PC and PAL constructors clear the count at +0x58. PAL
    // InitialiseObject fills the array at +0x5c with effects from SfxGetSound.
    // Its 32-pointer capacity is inferred from GetObjectSize() == 0xdc.
    int m_soundCount;
    cSoundEffect *m_sounds[32];
};

LR2_CHECK(sizeof(cCollisionSFXManager) == 0xdc);

// This compiland's pooled floats (.rdata), read from memory by StartCollSFX.

#endif // COLLISIONSFXHOLDER_H
